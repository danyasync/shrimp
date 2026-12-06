import { audit } from './audit';
import { canonical, keyHash, makeKey, open, seal, time } from './crypto';
import { check, form, line, number, rowsReply } from './protocol';
import type { Actor, Row, ToolsEnv } from './types';

export const columns =
  "l.id,l.key_hint,l.duration_days,l.created_at,l.activated_at,l.expires_at,l.last_seen_at,l.revoked,l.revoked_at,l.revocation_reason,l.reset_after,l.recipient,l.issue_reason,l.assigned_at,l.assigned_by,l.tools_batch,l.tools_creator,substr(COALESCE(l.device_hash,''),1,12) AS device,CASE WHEN l.key_encrypted<>'' THEN 1 ELSE 0 END AS archived,COALESCE(u.username,'Owner CLI') AS created_by";

export function display(row: Row, t: number): Row {
  return {
    ...row,
    status: row.revoked
      ? 'revoked'
      : row.expires_at && Number(row.expires_at) <= t
        ? 'expired'
        : row.activated_at
          ? 'active'
          : 'new'
  };
}

export async function find(req: Request, env: ToolsEnv, a: Actor) {
  const f = await form(req),
    q = line(f.get('search'), 160),
    state = f.get('status') ?? 'all',
    page = number(f.get('page') ?? '1', 1, 1000000),
    limit = number(f.get('limit') ?? '25', 1, 100),
    t = time();
  const states: Record<string, string> = {
    all: '1=1',
    new: 'l.revoked=0 AND l.activated_at IS NULL',
    active: 'l.revoked=0 AND l.expires_at>' + t,
    expired: 'l.revoked=0 AND l.expires_at<=' + t,
    revoked: 'l.revoked=1'
  };
  check(Object.hasOwn(states, state));
  let where = states[state];
  const params: (string | number)[] = [];
  if (a.role !== 'owner') {
    where += ' AND l.tools_creator=?';
    params.push(a.id);
  }
  if (q) {
    let key = '';
    try {
      key = canonical(q);
    } catch {}
    if (key) {
      where += ' AND l.key_hash=?';
      params.push(await keyHash(key, env));
    } else {
      where +=
        ' AND (instr(lower(l.id),lower(?))>0 OR instr(lower(l.key_hint),lower(?))>0 OR l.tools_creator IN (SELECT id FROM tools_users WHERE instr(lower(username),lower(?))>0))';
      params.push(q, q, q);
    }
  }
  const batch = line(f.get('batch'), 36);
  if (batch) {
    where += ' AND l.tools_batch=?';
    params.push(batch);
  }
  const result = await env.DB.batch([
    env.DB.prepare('SELECT COUNT(*) AS total FROM licenses l WHERE ' + where).bind(...params),
    env.DB.prepare(
      'SELECT ' +
        columns +
        ' FROM licenses l LEFT JOIN tools_users u ON u.id=l.tools_creator WHERE ' +
        where +
        ' ORDER BY l.created_at DESC,l.id DESC LIMIT ? OFFSET ?'
    ).bind(...params, limit, (page - 1) * limit)
  ]);
  return rowsReply(
    'licenses',
    (result[1].results as Row[]).map((r) => display(r, t)),
    { page, limit, total: Number((result[0].results[0] as { total: number }).total), server_time: t }
  );
}

export async function generate(f: URLSearchParams, env: ToolsEnv, a: Actor) {
  const days = number(f.get('days'), 1, 36500),
    count = number(f.get('count'), 1, 100),
    reason = line(f.get('reason'), 160, true),
    recipient = line(f.get('recipient'), 120),
    batch = f.get('batch') ?? '';
  check(/^[a-f0-9-]{36}$/.test(batch));
  const previous = await env.DB.prepare('SELECT actor_id FROM tools_batches WHERE id=?')
    .bind(batch)
    .first<{ actor_id: string }>();
  if (previous) {
    check(previous.actor_id === a.id, 'forbidden', 403);
    return revealBatch(batch, env, a, false);
  }
  const t = time(),
    values: (string | number)[][] = [];
  for (let i = 0; i < count; i++) {
    const id = crypto.randomUUID(),
      key = makeKey();
    values.push([
      id,
      await keyHash(key, env),
      days,
      t,
      key.slice(0, 4) + '-****-****-' + key.slice(-4),
      batch,
      a.id,
      recipient,
      reason,
      await seal(id, key, env)
    ]);
  }
  const statements = [
    env.DB.prepare(
      'INSERT INTO tools_batches(id,actor_id,created_at,duration_days,count,reason,recipient) VALUES(?,?,?,?,?,?,?)'
    ).bind(batch, a.id, t, days, count, reason, recipient)
  ];
  for (let i = 0; i < values.length; i += 10) {
    const chunk = values.slice(i, i + 10);
    statements.push(
      env.DB.prepare(
        'INSERT INTO licenses(id,key_hash,duration_days,created_at,key_hint,tools_batch,tools_creator,recipient,issue_reason,key_encrypted) VALUES ' +
          chunk.map(() => '(?,?,?,?,?,?,?,?,?,?)').join(',')
      ).bind(...chunk.flat())
    );
  }
  statements.push(audit(env, a, 'issued', reason, '', batch, count));
  await env.DB.batch(statements);
  return revealBatch(batch, env, a, false);
}

export async function revealBatch(batch: string, env: ToolsEnv, a: Actor, record = true) {
  const result = await env.DB.prepare(
    "SELECT id,key_encrypted FROM licenses WHERE tools_batch=? AND (?='owner' OR tools_creator=?) ORDER BY id LIMIT 100"
  )
    .bind(batch, a.role, a.id)
    .all<{ id: string; key_encrypted: string }>();
  check(result.results.length, 'not_found', 404);
  const rows: Row[] = [];
  for (const row of result.results) rows.push({ id: row.id, key: await open(row.id, row.key_encrypted, env) });
  if (record)
    await copies(
      result.results.map((r) => r.id),
      env,
      a,
      batch
    );
  return rowsReply('keys', rows, { batch });
}

export async function copies(ids: string[], env: ToolsEnv, a: Actor, batch = '') {
  const statements = [
    audit(env, a, 'keys_copied', batch ? 'Batch copied' : 'Selected keys copied', '', batch, ids.length)
  ];
  for (let i = 0; i < ids.length; i += 80) {
    const chunk = ids.slice(i, i + 80);
    statements.push(
      env.DB.prepare(
        "INSERT INTO tools_audit(actor_id,actor_name,event,license_id,batch_id,count,created_at) SELECT ?,?,'key_copied',id,?,1,? FROM licenses WHERE id IN (" +
          chunk.map(() => '?').join(',') +
          ')'
      ).bind(a.id, a.username, batch, time(), ...chunk)
    );
  }
  await env.DB.batch(statements);
}
