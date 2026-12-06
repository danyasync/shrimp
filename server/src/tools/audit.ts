import { time } from './crypto';
import type { Actor, ToolsEnv } from './types';

export function audit(env: ToolsEnv, a: Actor, event: string, detail = '', id = '', batch = '', count = 1) {
  return env.DB.prepare(
    'INSERT INTO tools_audit(actor_id,actor_name,event,license_id,batch_id,count,detail,created_at) VALUES(?,?,?,?,?,?,?,?)'
  ).bind(a.id, a.username, event, id, batch, count, detail, time());
}
