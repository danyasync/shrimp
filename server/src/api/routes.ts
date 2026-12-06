import { enc, hash, keyHash, licenseKey, now, unhex } from './crypto';
import { activate, adminColumns, adminFields, listKeys, lookup, session } from './licenses';
import { bearer, form, integer, reply, requireValue } from './protocol';
import type { AdminLicense, Env, Launcher, Release } from './types';
import { toolsRoute } from '../tools/routes';
import { launcherPublicKey } from '../update_trust';

async function admin(req: Request, env: Env) {
  const a = await hash(bearer(req)),
    b = await hash(env.ADMIN_TOKEN);
  let diff = 0;
  for (let i = 0; i < a.length; ++i) diff |= a.charCodeAt(i) ^ b.charCodeAt(i);
  requireValue(diff === 0, 'unauthorized', 401);
}

export async function route(req: Request, env: Env) {
  const url = new URL(req.url),
    path = url.pathname,
    t = now();
  if (path === '/health' && req.method === 'GET') return reply(200, 'ready');
  requireValue(env.ADMIN_TOKEN?.length === 64 && env.KEY_PEPPER?.length === 64, 'service_unavailable', 503);
  const permitted = await env.API_RATE.limit({ key: req.headers.get('CF-Connecting-IP') ?? 'local' });
  requireValue(permitted.success, 'rate_limited', 429);
  const toolsResponse = await toolsRoute(req, env);
  if (toolsResponse) return toolsResponse;
  if (path === '/v1/launcher/latest' && req.method === 'GET') {
    const r = await env.DB.prepare(
      'SELECT * FROM launcher_releases ORDER BY version_sort DESC LIMIT 1'
    ).first<Launcher>();
    if (!r) return reply(200, 'current');
    return reply(200, 'launcher', { version: r.version, sha256: r.sha256, size: r.size, signature: r.signature });
  }
  const launcherRoute = path.match(/^\/v1\/launcher\/(\d+\.\d+\.\d+)\/exe$/);
  if (launcherRoute && req.method === 'GET') {
    const r = await env.DB.prepare('SELECT * FROM launcher_releases WHERE version=?')
      .bind(launcherRoute[1])
      .first<Launcher>();
    requireValue(r, 'release_unavailable', 404);
    const object = await env.RELEASES.get(r.object_key);
    requireValue(object && object.size === r.size, 'release_unavailable', 503);
    return new Response(object.body, {
      headers: {
        'Content-Type': 'application/octet-stream',
        'Content-Length': String(r.size),
        'Cache-Control': 'no-store',
        'X-Content-Type-Options': 'nosniff'
      }
    });
  }
  if (path === '/v1/activate' && req.method === 'POST') return activate(req, env);
  if (path === '/v1/session' && req.method === 'POST') {
    const l = await session(req, env),
      until = Math.min(t + 900, l.expires_at);
    const updated = await env.DB.batch([
      env.DB.prepare(
        `UPDATE sessions SET expires_at=? WHERE token_hash=? AND generation=? AND EXISTS
      (SELECT 1 FROM licenses WHERE id=? AND generation=? AND revoked=0 AND expires_at>? AND device_hash=?)`
      ).bind(until, await hash(bearer(req)), l.generation, l.id, l.generation, t, l.device_hash),
      env.DB.prepare(
        'UPDATE licenses SET last_seen_at=MAX(COALESCE(last_seen_at,0),?) WHERE id=? AND generation=? AND revoked=0 AND expires_at>?'
      ).bind(t, l.id, l.generation, t)
    ]);
    requireValue(updated[0].meta.changes === 1, 'license_required', 401);
    return reply(200, 'valid', {
      expires: l.expires_at,
      session_expires: until,
      server_time: t,
      server_time_ms: Date.now()
    });
  }
  if (path === '/v1/reset' && req.method === 'POST') {
    const l = await session(req, env);
    requireValue(l.reset_after <= t, 'reset_cooldown', 409);
    const r = await env.DB.batch([
      env.DB.prepare(
        'UPDATE licenses SET device_hash=NULL,generation=generation+1,reset_after=? WHERE id=? AND generation=? AND revoked=0 AND expires_at>? AND reset_after<=?'
      ).bind(t + 30 * 86400, l.id, l.generation, t, t),
      env.DB.prepare('DELETE FROM sessions WHERE license_id=? AND generation<?').bind(l.id, l.generation + 1),
      env.DB.prepare("INSERT INTO audit(event,license_id,created_at) VALUES('device_reset',?,?)").bind(l.id, t)
    ]);
    requireValue(r[0].meta.changes === 1, 'license_required', 401);
    return reply(200, 'reset');
  }
  const releaseRoute = path.match(/^\/v1\/releases\/(\d+\.\d+\.\d+)\/(manifest|module)$/);
  if (releaseRoute && req.method === 'GET') {
    await session(req, env);
    const r = await env.DB.prepare('SELECT * FROM releases WHERE version=?').bind(releaseRoute[1]).first<Release>();
    requireValue(r, 'release_unavailable', 404);
    if (releaseRoute[2] === 'manifest')
      return reply(200, 'release', { version: r.version, sha256: r.sha256, size: r.size, game_build: r.game_build });
    const object = await env.RELEASES.get(r.object_key);
    requireValue(object && object.size === r.size, 'release_unavailable', 503);
    return new Response(object.body, {
      headers: {
        'Content-Type': 'application/octet-stream',
        'Content-Length': String(r.size),
        'Cache-Control': 'private, no-store',
        'X-Content-Type-Options': 'nosniff'
      }
    });
  }
  if (path.startsWith('/admin/')) {
    await admin(req, env);
    if (path === '/admin/keys/search' && req.method === 'POST') return listKeys(req, env, t);
    if (path === '/admin/keys/lookup' && req.method === 'POST')
      return reply(200, 'license', adminFields(await lookup(await form(req), env), t));
    if (path === '/admin/keys' && req.method === 'POST') {
      const f = await form(req),
        days = integer(f.get('days'), 1, 36500),
        count = integer(f.get('count'), 1, 100);
      const keys = [] as { id: string; key: string }[],
        statements = [] as D1PreparedStatement[],
        rows = [] as (string | number)[][];
      for (let i = 0; i < count; ++i) {
        const id = crypto.randomUUID(),
          key = licenseKey();
        keys.push({ id, key });
        rows.push([id, await keyHash(key, env), days, t, key.slice(0, 4) + '-****-****-' + key.slice(-4)]);
      }
      for (let i = 0; i < rows.length; i += 20) {
        const chunk = rows.slice(i, i + 20);
        statements.push(
          env.DB.prepare(
            'INSERT INTO licenses(id,key_hash,duration_days,created_at,key_hint) VALUES ' +
              chunk.map(() => '(?,?,?,?,?)').join(',')
          ).bind(...chunk.flat())
        );
      }
      statements.push(env.DB.prepare('INSERT INTO audit(event,created_at) VALUES(?,?)').bind('issue_' + count, t));
      await env.DB.batch(statements);
      return reply(200, 'created', {
        created_at: t,
        days,
        count,
        ...Object.fromEntries(keys.map((k, i) => ['key' + (i + 1), k.id + ' ' + k.key]))
      });
    }
    const idRoute = path.match(/^\/admin\/keys\/([a-f0-9-]{36})\/(revoke|reset|info)$/);
    if (idRoute && req.method === (idRoute[2] === 'info' ? 'GET' : 'POST')) {
      const id = idRoute[1],
        action = idRoute[2];
      if (action === 'info') {
        const l = await env.DB.prepare(`SELECT ${adminColumns} FROM licenses WHERE id=?`)
          .bind(id)
          .first<AdminLicense>();
        requireValue(l, 'not_found', 404);
        return reply(200, 'license', adminFields(l, t));
      }
      let reason = '';
      if (action === 'revoke') {
        reason = ((await form(req)).get('reason') ?? '').trim();
        requireValue(
          reason.length > 0 &&
            reason.length <= 160 &&
            !/[\x00-\x1f\x7f-\x9f\u200b-\u200f\u2028-\u202e\u2060-\u206f\ufeff]/.test(reason),
          'invalid_reason'
        );
      }
      requireValue(await env.DB.prepare('SELECT id FROM licenses WHERE id=?').bind(id).first(), 'not_found', 404);
      const update =
        action === 'revoke'
          ? env.DB.prepare(
              'UPDATE licenses SET revoked=1,generation=generation+1,revoked_at=COALESCE(revoked_at,?),revocation_reason=? WHERE id=?'
            ).bind(t, reason, id)
          : env.DB.prepare(
              'UPDATE licenses SET device_hash=NULL,generation=generation+1,reset_after=0 WHERE id=?'
            ).bind(id);
      const r = await env.DB.batch([
        update,
        env.DB.prepare('DELETE FROM sessions WHERE license_id=?').bind(id),
        env.DB.prepare('INSERT INTO audit(event,license_id,created_at,detail) VALUES(?,?,?,?)').bind(
          'admin_' + action,
          id,
          t,
          reason
        )
      ]);
      requireValue(r[0].meta.changes === 1, 'not_found', 404);
      return reply(200, action);
    }
    if (path === '/admin/launcher' && req.method === 'PUT') {
      const version = req.headers.get('X-Stellar-Version') ?? '',
        sha = req.headers.get('X-Stellar-Sha256') ?? '',
        signature = req.headers.get('X-Stellar-Signature') ?? '';
      requireValue(
        /^(0|[1-9]\d{0,5})\.(0|[1-9]\d{0,5})\.(0|[1-9]\d{0,5})$/.test(version) &&
          /^[a-f0-9]{64}$/.test(sha) &&
          /^[a-f0-9]{128}$/.test(signature)
      );
      const size = integer(req.headers.get('Content-Length'), 1, 67108864);
      requireValue(req.body);
      const pub = await crypto.subtle.importKey(
        'raw',
        unhex(launcherPublicKey),
        { name: 'ECDSA', namedCurve: 'P-256' },
        false,
        ['verify']
      );
      requireValue(
        await crypto.subtle.verify(
          { name: 'ECDSA', hash: 'SHA-256' },
          pub,
          unhex(signature),
          enc.encode(`STELLAR-LAUNCHER-1\n${version}\n${size}\n${sha}\n`)
        ),
        'invalid_signature'
      );
      requireValue(
        await env.DB.prepare('SELECT version FROM releases WHERE version=?').bind(version).first(),
        'module_required',
        409
      );
      const old = await env.DB.prepare('SELECT * FROM launcher_releases WHERE version=?')
        .bind(version)
        .first<Launcher>();
      if (old) {
        requireValue(old.sha256 === sha && old.size === size, 'version_exists', 409);
        return reply(200, 'published');
      }
      const key = 'launcher/' + version + '/' + sha;
      const stored = await env.RELEASES.put(key, req.body, { sha256: sha });
      requireValue(stored && stored.size === size, 'invalid_upload');
      await env.DB.prepare(
        'INSERT INTO launcher_releases(version,version_sort,sha256,signature,size,object_key,created_at) VALUES(?,?,?,?,?,?,?)'
      )
        .bind(
          version,
          version
            .split('.')
            .map((n) => n.padStart(6, '0'))
            .join('.'),
          sha,
          signature,
          size,
          key,
          t
        )
        .run();
      return reply(200, 'published');
    }
    if (path === '/admin/releases' && req.method === 'PUT') {
      const version = req.headers.get('X-Stellar-Version') ?? '',
        sha = req.headers.get('X-Stellar-Sha256') ?? '';
      requireValue(/^\d+\.\d+\.\d+$/.test(version) && /^[a-f0-9]{64}$/.test(sha));
      const size = integer(req.headers.get('Content-Length'), 1, 67108864),
        build = integer(req.headers.get('X-Stellar-Game-Build'), 1, 2147483647);
      requireValue(req.body);
      const old = await env.DB.prepare('SELECT * FROM releases WHERE version=?').bind(version).first<Release>();
      if (old) {
        requireValue(old.sha256 === sha && old.size === size && old.game_build === build, 'version_exists', 409);
        return reply(200, 'published');
      }
      const key = 'releases/' + version + '/' + sha;
      const stored = await env.RELEASES.put(key, req.body, { sha256: sha });
      requireValue(stored && stored.size === size, 'invalid_upload', 400);
      await env.DB.prepare(
        'INSERT INTO releases(version,game_build,sha256,size,object_key,created_at) VALUES(?,?,?,?,?,?)'
      )
        .bind(version, build, sha, size, key, t)
        .run();
      return reply(200, 'published');
    }
  }
  return reply(404, 'not_found');
}
