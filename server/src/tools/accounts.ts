import { audit } from './audit';
import { equal, newPassword, password, random, sha, time } from './crypto';
import { bearer, check, form, reply } from './protocol';
import type { Actor, ToolsEnv, User } from './types';

export async function root(req: Request, env: ToolsEnv) {
  check(equal(await sha(bearer(req)), await sha(env.ADMIN_TOKEN)), 'unauthorized', 401);
}

export async function actor(req: Request, env: ToolsEnv): Promise<Actor> {
  const a = await env.DB.prepare(
    'SELECT u.id,u.username,u.role,u.generation,s.expires_at FROM tools_sessions s JOIN tools_users u ON u.id=s.user_id WHERE s.token_hash=? AND s.expires_at>? AND s.generation=u.generation AND u.disabled=0 AND u.deleted_at IS NULL'
  )
    .bind(await sha(bearer(req)), time())
    .first<Actor>();
  check(a, 'unauthorized', 401);
  return a;
}

export function owner(a: Actor) {
  check(a.role === 'owner' && a.username === 'psycho', 'forbidden', 403);
}

export async function userCreate(f: URLSearchParams, env: ToolsEnv, a: Actor) {
  const username = (f.get('username') ?? '').trim().toLowerCase(),
    role = f.get('role') ?? 'manager';
  check(/^[a-z0-9_][a-z0-9_.-]{2,31}$/.test(username), 'invalid_username');
  check(['owner', 'manager'].includes(role), 'invalid_role');
  check(
    role === 'manager' || (a.id === '' && a.username === 'Owner CLI' && username === 'psycho'),
    'invalid_role',
    403
  );
  check(
    !(await env.DB.prepare('SELECT id FROM tools_users WHERE username=?').bind(username).first()),
    'username_exists',
    409
  );
  const id = crypto.randomUUID(),
    salt = random(),
    hash = await newPassword(f.get('password') ?? '', salt, env);
  await env.DB.batch([
    env.DB.prepare(
      'INSERT INTO tools_users(id,username,password_salt,password_hash,role,created_at) VALUES(?,?,?,?,?,?)'
    ).bind(id, username, salt, hash, role, time()),
    audit(env, a, 'user_created', username + ' / ' + role)
  ]);
  return reply('created', { id, username, role });
}

export async function login(req: Request, env: ToolsEnv) {
  const f = await form(req),
    username = (f.get('username') ?? '').trim().toLowerCase(),
    value = f.get('password') ?? '';
  check(
    /^[a-z0-9_][a-z0-9_.-]{2,31}$/.test(username) && value.length >= 6 && value.length <= 128,
    'invalid_credentials',
    401
  );
  const t = time(),
    ids = await Promise.all(
      ['user:' + username, 'ip:' + (req.headers.get('CF-Connecting-IP') ?? 'local')].map((v) =>
        sha(env.KEY_PEPPER + '\0' + v)
      )
    );
  const attempts = await env.DB.batch([
    ...ids.map((id) =>
      env.DB.prepare(
        'INSERT INTO tools_login_limits(id,attempts,reset_at) VALUES(?,1,?) ON CONFLICT(id) DO UPDATE SET attempts=CASE WHEN reset_at<=? THEN 1 ELSE attempts+1 END,reset_at=CASE WHEN reset_at<=? THEN ? ELSE reset_at END RETURNING attempts'
      ).bind(id, t + 900, t, t, t + 900)
    ),
    env.DB.prepare(
      'DELETE FROM tools_login_limits WHERE id IN (SELECT id FROM tools_login_limits WHERE reset_at<=? LIMIT 1000)'
    ).bind(t)
  ]);
  check(
    Number((attempts[0].results[0] as { attempts: number }).attempts) <= 8 &&
      Number((attempts[1].results[0] as { attempts: number }).attempts) <= 30,
    'login_limited',
    429
  );
  const u = await env.DB.prepare('SELECT * FROM tools_users WHERE username=? AND deleted_at IS NULL')
    .bind(username)
    .first<User>();
  const digest = await password(value, u?.password_salt ?? '0'.repeat(64), env);
  check(u && !u.disabled && equal(digest, u.password_hash), 'invalid_credentials', 401);
  const token = random(),
    tokenHash = await sha(token),
    expires = t + (f.get('remember') === '1' ? 30 * 86400 : 8 * 3600);
  const result = await env.DB.batch([
    env.DB.prepare(
      'INSERT INTO tools_sessions(token_hash,user_id,generation,expires_at) SELECT ?,id,generation,? FROM tools_users WHERE id=? AND generation=? AND disabled=0 AND deleted_at IS NULL'
    ).bind(tokenHash, expires, u.id, u.generation),
    env.DB.prepare(
      'UPDATE tools_users SET last_login=? WHERE id=? AND EXISTS (SELECT 1 FROM tools_sessions WHERE token_hash=?)'
    ).bind(t, u.id, tokenHash),
    env.DB.prepare(
      'DELETE FROM tools_login_limits WHERE id=? AND EXISTS (SELECT 1 FROM tools_sessions WHERE token_hash=?)'
    ).bind(ids[0], tokenHash),
    env.DB.prepare('DELETE FROM tools_sessions WHERE expires_at<=?').bind(t),
    env.DB.prepare(
      "INSERT INTO tools_audit(actor_id,actor_name,event,created_at) SELECT ?,?,'login',? FROM tools_sessions WHERE token_hash=?"
    ).bind(u.id, u.username, t, tokenHash)
  ]);
  check(result[0].meta.changes === 1, 'unauthorized', 401);
  return reply('authenticated', { token, expires, username: u.username, role: u.role, user_id: u.id });
}
