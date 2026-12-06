import { canonicalKey, hash, keyHash, now, random } from './crypto';
import { ApiError, bearer, device, form, integer, reply, requireValue } from './protocol';
import type { AdminLicense, Env, License } from './types';

export const adminColumns =
  'id,key_hint,duration_days,created_at,activated_at,expires_at,revoked,reset_after,revoked_at,revocation_reason,last_seen_at';

export function adminFields(l: AdminLicense, t: number): Record<string, string | number> {
  return {
    id: l.id,
    key_hint: l.key_hint,
    duration_days: l.duration_days,
    created_at: l.created_at,
    activated_at: l.activated_at ?? 0,
    expires_at: l.expires_at ?? 0,
    revoked: l.revoked,
    reset_after: l.reset_after,
    revoked_at: l.revoked_at ?? 0,
    reason: encodeURIComponent(l.revocation_reason),
    last_seen_at: l.last_seen_at ?? 0,
    status: l.revoked
      ? 'revoked'
      : l.expires_at !== null && l.expires_at <= t
        ? 'expired'
        : l.activated_at !== null
          ? 'active'
          : 'new'
  };
}

export async function lookup(f: URLSearchParams, env: Env) {
  const id = f.get('id'),
    key = f.get('key');
  requireValue(Boolean(id) !== Boolean(key));
  const rows = id
    ? await env.DB.prepare(`SELECT ${adminColumns} FROM licenses WHERE id LIKE ? LIMIT 2`)
        .bind((requireValue(/^[a-f0-9-]{8,36}$/.test(id)), id + '%'))
        .all<AdminLicense>()
    : await env.DB.prepare(`SELECT ${adminColumns} FROM licenses WHERE key_hash=?`)
        .bind(await keyHash(canonicalKey(key!), env))
        .all<AdminLicense>();
  requireValue(rows.results.length > 0, 'not_found', 404);
  requireValue(rows.results.length === 1, 'ambiguous_id', 409);
  return rows.results[0];
}

export async function listKeys(req: Request, env: Env, t: number) {
  const f = await form(req),
    state = f.get('status') ?? 'all',
    search = (f.get('search') ?? '').trim();
  const page = integer(f.get('page') ?? '1', 1, 1000000),
    limit = integer(f.get('limit') ?? '20', 1, 50);
  const filters: Record<string, string> = {
    all: '1=1',
    new: 'revoked=0 AND activated_at IS NULL',
    active: 'revoked=0 AND activated_at IS NOT NULL AND expires_at>?',
    expired: 'revoked=0 AND expires_at<=?',
    revoked: 'revoked=1',
    activated: 'activated_at IS NOT NULL'
  };
  requireValue(Object.hasOwn(filters, state));
  requireValue(search.length <= 100 && !/[\x00-\x1f\x7f]/.test(search));
  let where = filters[state];
  const values: (string | number)[] = state === 'active' || state === 'expired' ? [t] : [];
  if (search) {
    let key = '';
    try {
      key = canonicalKey(search);
    } catch {}
    if (key) {
      where += ' AND key_hash=?';
      values.push(await keyHash(key, env));
    } else {
      requireValue(/^[a-zA-Z0-9*-]+$/.test(search));
      where += ' AND (instr(lower(id),lower(?))>0 OR instr(lower(key_hint),lower(?))>0)';
      values.push(search, search);
    }
  }
  const results = await env.DB.batch([
    env.DB.prepare('SELECT COUNT(*) AS total FROM licenses WHERE ' + where).bind(...values),
    env.DB.prepare(
      `SELECT ${adminColumns} FROM licenses WHERE ${where} ORDER BY created_at DESC,id DESC LIMIT ? OFFSET ?`
    ).bind(...values, limit, (page - 1) * limit)
  ]);
  const rows = results[1].results as AdminLicense[];
  const total = (results[0].results as { total: number }[])[0].total;
  const fields: Record<string, string | number> = { page, limit, total, count: rows.length, server_time: t };
  rows.forEach((l, i) => {
    for (const [k, v] of Object.entries(adminFields(l, t))) fields[`row${i}.${k}`] = v;
  });
  return reply(200, 'licenses', fields);
}

export async function session(req: Request, env: Env): Promise<License> {
  const token = await hash(bearer(req)),
    d = device(req),
    t = now();
  const l = await env.DB.prepare(
    `SELECT l.id,l.expires_at,l.generation,l.device_hash,l.reset_after,l.revoked,s.expires_at AS session_expires
    FROM sessions s JOIN licenses l ON l.id=s.license_id WHERE s.token_hash=? AND s.device_hash=? AND l.device_hash=s.device_hash AND l.generation=s.generation`
  )
    .bind(token, d)
    .first<License & { revoked: number; session_expires: number }>();
  requireValue(l && !l.revoked, 'license_required', 401);
  requireValue(l.expires_at > t, 'expired', 403);
  requireValue(l.session_expires > t, 'license_required', 401);
  return l;
}

export async function activate(req: Request, env: Env) {
  const f = await form(req),
    key = canonicalKey(f.get('key') ?? ''),
    d = device(req),
    t = now();
  const hashed = await keyHash(key, env);
  const l = await env.DB.prepare(
    `UPDATE licenses SET last_seen_at=?,device_hash=COALESCE(device_hash,?),activated_at=COALESCE(activated_at,?),expires_at=COALESCE(expires_at,?+duration_days*86400)
    WHERE key_hash=? AND revoked=0 AND (expires_at IS NULL OR expires_at>?) AND (device_hash IS NULL OR device_hash=?)
    RETURNING id,expires_at,generation,device_hash,reset_after`
  )
    .bind(t, d, t, t, hashed, t, d)
    .first<License>();
  if (!l) {
    const exists = await env.DB.prepare('SELECT revoked,expires_at,device_hash FROM licenses WHERE key_hash=?')
      .bind(hashed)
      .first<{ revoked: number; expires_at: number; device_hash: string }>();
    throw new ApiError(
      403,
      !exists
        ? 'invalid_key'
        : exists.revoked
          ? 'revoked'
          : exists.expires_at && exists.expires_at <= t
            ? 'expired'
            : 'device_mismatch'
    );
  }
  const token = random(),
    until = Math.min(t + 900, l.expires_at);
  const stored = await env.DB.prepare(
    `INSERT INTO sessions(token_hash,license_id,generation,device_hash,expires_at)
    SELECT ?,id,generation,device_hash,? FROM licenses WHERE id=? AND revoked=0 AND expires_at>? AND generation=? AND device_hash=?`
  )
    .bind(await hash(token), until, l.id, t, l.generation, d)
    .run();
  requireValue(stored.meta.changes === 1, 'license_required', 401);
  return reply(200, 'valid', {
    token,
    expires: l.expires_at,
    session_expires: until,
    server_time: t,
    server_time_ms: Date.now()
  });
}
