import { actor, login, owner, root, userCreate } from './accounts';
import { audit } from './audit';
import { canonical, equal, keyHash, newPassword, open, password, random, seal, sha, time } from './crypto';
import { columns, copies, display, find, generate, revealBatch } from './licenses';
import { ToolsError, bearer, check, form, line, number, reply, rowsReply } from './protocol';
import type { Actor, Row, ToolsEnv, User } from './types';
import { failureResponse } from '../observability';

async function route(req: Request, env: ToolsEnv, path: string): Promise<Response> {
  if (path.startsWith('/admin/tools/')) {
    await root(req, env);
    const a: Actor = { id: '', username: 'Owner CLI', role: 'owner', generation: 0, expires_at: 0 };
    if (path === '/admin/tools/users' && req.method === 'POST') return userCreate(await form(req), env, a);
    if (path === '/admin/tools/import' && req.method === 'POST') {
      const f = await form(req),
        id = f.get('id') ?? '',
        key = canonical(f.get('key') ?? '');
      const row = await env.DB.prepare('SELECT id,key_encrypted FROM licenses WHERE id=? AND key_hash=?')
        .bind(id, await keyHash(key, env))
        .first<{ id: string; key_encrypted: string }>();
      check(row, 'not_found', 404);
      if (!row.key_encrypted)
        await env.DB.batch([
          env.DB.prepare("UPDATE licenses SET key_encrypted=? WHERE id=? AND key_encrypted=''").bind(
            await seal(id, key, env),
            id
          ),
          audit(env, a, 'key_archived', 'Imported existing owner archive', id)
        ]);
      return reply('imported');
    }
    throw new ToolsError(404, 'not_found');
  }
  if (path === '/tools/login' && req.method === 'POST') return login(req, env);
  const a = await actor(req, env),
    t = time();
  if (path === '/tools/me' && req.method === 'GET')
    return reply('authenticated', { username: a.username, role: a.role, user_id: a.id, expires: a.expires_at });
  if (path === '/tools/logout' && req.method === 'POST') {
    await env.DB.batch([
      env.DB.prepare('DELETE FROM tools_sessions WHERE token_hash=?').bind(await sha(bearer(req))),
      audit(env, a, 'logout')
    ]);
    return reply('signed_out');
  }
  if (path === '/tools/stats' && req.method === 'GET') {
    const s = await env.DB.prepare(
      "SELECT COUNT(*) AS total,SUM(CASE WHEN revoked=0 AND activated_at IS NULL THEN 1 ELSE 0 END) AS fresh,SUM(CASE WHEN revoked=0 AND expires_at>? THEN 1 ELSE 0 END) AS active,SUM(CASE WHEN revoked=0 AND expires_at<=? THEN 1 ELSE 0 END) AS expired,SUM(revoked) AS revoked FROM licenses WHERE (?='owner' OR tools_creator=?)"
    )
      .bind(t, t, a.role, a.id)
      .first<Row>();
    return reply('stats', Object.fromEntries(Object.entries(s ?? {}).map(([k, v]) => [k, Number(v ?? 0)])));
  }
  if (path === '/tools/keys/search' && req.method === 'POST') return find(req, env, a);
  if (path === '/tools/keys/create' && req.method === 'POST') return generate(await form(req), env, a);
  if (path === '/tools/keys/bulk' && req.method === 'POST') {
    const f = await form(req),
      ids = [...new Set((f.get('ids') ?? '').split(','))],
      action = f.get('action'),
      reason = line(f.get('reason'), 160, true);
    check(
      ids.length > 0 &&
        ids.length <= 25 &&
        ids.every((id) => /^[a-f0-9-]{36}$/.test(id)) &&
        (action === 'extend' || action === 'revoke')
    );
    const marks = ids.map(() => '?').join(','),
      rows = await env.DB.prepare('SELECT id,tools_creator FROM licenses WHERE id IN (' + marks + ')')
        .bind(...ids)
        .all<{ id: string; tools_creator: string }>();
    check(rows.results.length === ids.length, 'not_found', 404);
    check(a.role === 'owner' || rows.results.every((r) => r.tools_creator === a.id), 'forbidden', 403);
    const days = action === 'extend' ? number(f.get('days'), 1, 36500) : 0;
    const valid = 'id IN (' + marks + ') AND revoked=0' + (action === 'extend' ? ' AND duration_days+?<=36500' : '');
    const params: (string | number)[] = action === 'extend' ? [...ids, days] : ids;
    const guarded = 'id IN (' + marks + ') AND (SELECT COUNT(*) FROM licenses WHERE ' + valid + ')=?',
      guardParams = [...ids, ...params, ids.length];
    const detail = action === 'extend' ? '+' + days + ' days — ' + reason : reason,
      statements: D1PreparedStatement[] = [];
    if (action === 'revoke')
      statements.push(
        env.DB.prepare('DELETE FROM sessions WHERE license_id IN (SELECT id FROM licenses WHERE ' + guarded + ')').bind(
          ...guardParams
        )
      );
    statements.push(
      env.DB.prepare(
        'INSERT INTO tools_audit(actor_id,actor_name,event,license_id,count,detail,created_at) SELECT ?,?,?,id,1,?,? FROM licenses WHERE ' +
          guarded
      ).bind(a.id, a.username, action, detail, t, ...guardParams)
    );
    const targets = 'WITH targets AS MATERIALIZED (SELECT id FROM licenses WHERE ' + valid + ') ';
    if (action === 'revoke')
      statements.push(
        env.DB.prepare(
          targets +
            'UPDATE licenses SET revoked=1,generation=generation+1,revoked_at=COALESCE(revoked_at,?),revocation_reason=? WHERE id IN (SELECT id FROM targets) AND (SELECT COUNT(*) FROM targets)=?'
        ).bind(...params, t, reason, ids.length)
      );
    else
      statements.push(
        env.DB.prepare(
          targets +
            'UPDATE licenses SET duration_days=duration_days+?,expires_at=CASE WHEN activated_at IS NULL THEN NULL ELSE MAX(COALESCE(expires_at,?),?)+? END WHERE id IN (SELECT id FROM targets) AND (SELECT COUNT(*) FROM targets)=?'
        ).bind(...params, days, t, t, days * 86400, ids.length)
      );
    const result = await env.DB.batch(statements);
    check(result[result.length - 1].meta.changes === ids.length, 'invalid_status', 409);
    return reply('updated', { changed: ids.length });
  }
  if (path === '/tools/keys/copy' && req.method === 'POST') {
    const f = await form(req),
      batch = f.get('batch');
    if (batch) return revealBatch(batch, env, a);
    const ids = (f.get('ids') ?? '').split(',');
    check(ids.length > 0 && ids.length <= 100 && ids.every((id) => /^[a-f0-9-]{36}$/.test(id)));
    check(ids.length <= 90);
    const result = await env.DB.prepare(
      'SELECT id,key_encrypted,tools_creator FROM licenses WHERE id IN (' +
        ids.map(() => '?').join(',') +
        ') ORDER BY id'
    )
      .bind(...ids)
      .all<{ id: string; key_encrypted: string; tools_creator: string }>();
    check(result.results.length === new Set(ids).size, 'not_found', 404);
    check(a.role === 'owner' || result.results.every((r) => r.tools_creator === a.id), 'forbidden', 403);
    const rows: Row[] = [];
    for (const row of result.results) rows.push({ id: row.id, key: await open(row.id, row.key_encrypted, env) });
    await copies(ids, env, a);
    return rowsReply('keys', rows);
  }
  const keyRoute = path.match(/^\/tools\/keys\/([a-f0-9-]{36})\/(info|revoke|extend|assign|reset)$/);
  if (keyRoute && req.method === (keyRoute[2] === 'info' ? 'GET' : 'POST')) {
    const id = keyRoute[1],
      action = keyRoute[2];
    const access = await env.DB.prepare('SELECT tools_creator FROM licenses WHERE id=?')
      .bind(id)
      .first<{ tools_creator: string }>();
    check(access, 'not_found', 404);
    check(a.role === 'owner' || access.tools_creator === a.id, 'forbidden', 403);
    if (action === 'info') {
      const row = await env.DB.prepare(
        'SELECT ' + columns + ' FROM licenses l LEFT JOIN tools_users u ON u.id=l.tools_creator WHERE l.id=?'
      )
        .bind(id)
        .first<Row>();
      check(row, 'not_found', 404);
      return rowsReply('licenses', [display(row, t)]);
    }
    const f = await form(req),
      reason = line(f.get('reason'), 160, true);
    check(await env.DB.prepare('SELECT id FROM licenses WHERE id=?').bind(id).first(), 'not_found', 404);
    let statement: D1PreparedStatement;
    let detail = reason;
    if (action === 'revoke')
      statement = env.DB.prepare(
        'UPDATE licenses SET revoked=1,generation=generation+1,revoked_at=COALESCE(revoked_at,?),revocation_reason=? WHERE id=?'
      ).bind(t, reason, id);
    else if (action === 'reset')
      statement = env.DB.prepare(
        'UPDATE licenses SET device_hash=NULL,generation=generation+1,reset_after=0 WHERE id=? AND revoked=0'
      ).bind(id);
    else if (action === 'assign') {
      const recipient = line(f.get('recipient'), 120, true);
      statement = env.DB.prepare('UPDATE licenses SET recipient=?,assigned_at=?,assigned_by=? WHERE id=?').bind(
        recipient,
        t,
        a.username,
        id
      );
      detail = recipient + ' — ' + reason;
    } else {
      const days = number(f.get('days'), 1, 36500);
      detail = '+' + days + ' days — ' + reason;
      statement = env.DB.prepare(
        'UPDATE licenses SET duration_days=duration_days+?,expires_at=CASE WHEN activated_at IS NULL THEN NULL ELSE MAX(COALESCE(expires_at,?),?)+? END WHERE id=? AND revoked=0 AND duration_days+?<=36500'
      ).bind(days, t, t, days * 86400, id, days);
    }
    if (action === 'extend' || action === 'reset') {
      const row = await env.DB.prepare('SELECT revoked,duration_days FROM licenses WHERE id=?')
        .bind(id)
        .first<{ revoked: number; duration_days: number }>();
      check(
        row && !row.revoked && (action !== 'extend' || row.duration_days + number(f.get('days'), 1, 36500) <= 36500),
        'invalid_status',
        409
      );
    }
    const eligible =
      action === 'extend'
        ? 'id=? AND revoked=0 AND duration_days+?<=36500'
        : action === 'reset'
          ? 'id=? AND revoked=0'
          : 'id=?';
    const eligibility: (string | number)[] = action === 'extend' ? [id, number(f.get('days'), 1, 36500)] : [id];
    const statements: D1PreparedStatement[] = [];
    if (action === 'revoke' || action === 'reset')
      statements.push(
        env.DB.prepare(
          'DELETE FROM sessions WHERE license_id IN (SELECT id FROM licenses WHERE ' + eligible + ')'
        ).bind(...eligibility)
      );
    statements.push(
      env.DB.prepare(
        'INSERT INTO tools_audit(actor_id,actor_name,event,license_id,count,detail,created_at) SELECT ?,?,?,id,1,?,? FROM licenses WHERE ' +
          eligible
      ).bind(a.id, a.username, action, detail, t, ...eligibility),
      statement
    );
    const result = await env.DB.batch(statements);
    check(result[result.length - 1].meta.changes === 1, 'invalid_status', 409);
    return reply('updated');
  }
  if (path === '/tools/history' && req.method === 'POST') {
    const f = await form(req),
      page = number(f.get('page') ?? '1', 1, 1000000),
      q = line(f.get('search'), 160),
      id = line(f.get('id'), 36);
    const where =
      "(?='owner' OR actor_id=? OR license_id IN (SELECT id FROM licenses WHERE tools_creator=?)) AND (?='' OR license_id=?) AND (?='' OR instr(lower(actor_name),lower(?))>0 OR instr(lower(detail),lower(?))>0 OR instr(lower(license_id),lower(?))>0 OR instr(lower(event),lower(?))>0)";
    const params = [a.role, a.id, a.id, id, id, q, q, q, q, q];
    const result = await env.DB.batch([
      env.DB.prepare('SELECT COUNT(*) AS total FROM tools_audit WHERE ' + where).bind(...params),
      env.DB.prepare(
        'SELECT * FROM tools_audit WHERE ' + where + ' ORDER BY created_at DESC,id DESC LIMIT 25 OFFSET ?'
      ).bind(...params, (page - 1) * 25)
    ]);
    return rowsReply('history', result[1].results as Row[], {
      page,
      total: Number((result[0].results[0] as { total: number }).total),
      limit: 25
    });
  }
  if (path === '/tools/users' && req.method === 'GET') {
    owner(a);
    const result = await env.DB.prepare(
      "SELECT u.id,u.username,u.role,u.disabled,u.created_at,u.last_login,(SELECT COALESCE(SUM(count),0) FROM tools_audit WHERE actor_id=u.id AND event='issued') AS issued,(SELECT COALESCE(SUM(count),0) FROM tools_audit WHERE actor_id=u.id AND event='keys_copied') AS copied,(SELECT COUNT(*) FROM tools_audit WHERE actor_id=u.id AND event='revoke') AS revoked FROM tools_users u WHERE u.deleted_at IS NULL ORDER BY u.created_at,u.id LIMIT 1000"
    ).all<Row>();
    return rowsReply('users', result.results);
  }
  if (path === '/tools/users' && req.method === 'POST') {
    owner(a);
    return userCreate(await form(req), env, a);
  }
  const userRoute = path.match(/^\/tools\/users\/([a-f0-9-]{36})\/(disable|enable|password|delete)$/);
  if (userRoute && req.method === 'POST') {
    owner(a);
    const id = userRoute[1],
      action = userRoute[2],
      f = await form(req);
    check(id !== a.id, 'use_account_settings', 409);
    const u = await env.DB.prepare('SELECT id,username FROM tools_users WHERE id=? AND deleted_at IS NULL')
      .bind(id)
      .first<{ id: string; username: string }>();
    check(u, 'not_found', 404);
    let statement: D1PreparedStatement;
    if (action === 'password') {
      const salt = random();
      statement = env.DB.prepare(
        'UPDATE tools_users SET password_salt=?,password_hash=?,generation=generation+1 WHERE id=? AND deleted_at IS NULL'
      ).bind(salt, await newPassword(f.get('password') ?? '', salt, env), id);
    } else if (action === 'delete')
      statement = env.DB.prepare(
        "UPDATE tools_users SET disabled=1,deleted_at=?,password_hash='',password_salt='',generation=generation+1 WHERE id=? AND deleted_at IS NULL"
      ).bind(t, id);
    else
      statement = env.DB.prepare(
        'UPDATE tools_users SET disabled=?,generation=generation+1 WHERE id=? AND deleted_at IS NULL'
      ).bind(action === 'disable' ? 1 : 0, id);
    await env.DB.batch([
      statement,
      env.DB.prepare('DELETE FROM tools_sessions WHERE user_id=?').bind(id),
      audit(env, a, 'user_' + action, u.username)
    ]);
    return reply('updated');
  }
  if (path === '/tools/password' && req.method === 'POST') {
    const f = await form(req),
      u = await env.DB.prepare(
        'SELECT * FROM tools_users WHERE id=? AND generation=? AND disabled=0 AND deleted_at IS NULL'
      )
        .bind(a.id, a.generation)
        .first<User>();
    check(u, 'unauthorized', 401);
    check(
      equal(await password(f.get('old_password') ?? '', u.password_salt, env), u.password_hash),
      'invalid_credentials',
      401
    );
    const salt = random(),
      digest = await newPassword(f.get('password') ?? '', salt, env),
      changed = 'id=? AND generation=? AND password_hash=? AND disabled=0 AND deleted_at IS NULL',
      updated = [a.id, a.generation + 1, digest];
    const result = await env.DB.batch([
      env.DB.prepare(
        'UPDATE tools_users SET password_salt=?,password_hash=?,generation=generation+1 WHERE ' + changed
      ).bind(salt, digest, a.id, a.generation, u.password_hash),
      env.DB.prepare(
        'DELETE FROM tools_sessions WHERE user_id=? AND EXISTS (SELECT 1 FROM tools_users WHERE ' + changed + ')'
      ).bind(a.id, ...updated),
      env.DB.prepare(
        "INSERT INTO tools_audit(actor_id,actor_name,event,created_at) SELECT ?,?,'password_changed',? FROM tools_users WHERE " +
          changed
      ).bind(a.id, a.username, t, ...updated)
    ]);
    check(result[0].meta.changes === 1, 'unauthorized', 401);
    return reply('signed_out');
  }
  throw new ToolsError(404, 'not_found');
}

export async function toolsRoute(req: Request, env: ToolsEnv): Promise<Response | null> {
  const path = new URL(req.url).pathname;
  if (!path.startsWith('/tools/') && !path.startsWith('/admin/tools/')) return null;
  try {
    return await route(req, env, path);
  } catch (error) {
    const response =
      error instanceof ToolsError ? reply(error.code, {}, error.status) : reply('tools_unavailable', {}, 503);
    return response.status >= 500 ? failureResponse(req, response, error, 'tools_request_failed') : response;
  }
}
