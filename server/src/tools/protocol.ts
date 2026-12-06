import type { Row } from './types';

export class ToolsError extends Error {
  constructor(
    public status: number,
    public code: string
  ) {
    super(code);
    this.name = 'ToolsError';
  }
}

export function check(ok: unknown, code = 'invalid_request', status = 400): asserts ok {
  if (!ok) throw new ToolsError(status, code);
}

export function reply(code: string, fields: Record<string, string | number> = {}, status = 200) {
  return new Response(
    'STELLAR-1\ncode=' +
      code +
      '\n' +
      Object.entries(fields)
        .map(([k, v]) => k + '=' + (typeof v === 'string' ? encodeURIComponent(v) : v) + '\n')
        .join(''),
    {
      status,
      headers: {
        'Content-Type': 'text/plain; charset=utf-8',
        'Cache-Control': 'no-store',
        'X-Content-Type-Options': 'nosniff'
      }
    }
  );
}

export function number(s: string | null, min: number, max: number) {
  check(s && /^\d+$/.test(s));
  const n = Number(s);
  check(Number.isSafeInteger(n) && n >= min && n <= max);
  return n;
}

export function line(s: string | null, max = 160, required = false) {
  const v = (s ?? '').trim();
  check(
    v.length <= max &&
      (!required || v.length > 0) &&
      !/[^\S ]|[\x00-\x1f\x7f-\x9f\u200b-\u200f\u2028-\u202e\u2060-\u206f\ufeff]/u.test(v),
    'invalid_text'
  );
  return v;
}

export async function form(req: Request) {
  check(req.headers.get('Content-Type')?.split(';')[0] === 'application/x-www-form-urlencoded');
  const reader = req.body?.getReader();
  check(reader);
  const decoder = new TextDecoder();
  let text = '',
    length = 0;
  try {
    for (;;) {
      const r = await reader.read();
      if (r.done) break;
      length += r.value.length;
      check(length <= 32768);
      text += decoder.decode(r.value, { stream: true });
    }
    text += decoder.decode();
  } finally {
    await reader.cancel().catch(() => {});
  }
  const f = new URLSearchParams(text);
  for (const k of f.keys()) check(f.getAll(k).length === 1);
  return f;
}

export function bearer(req: Request) {
  const s = req.headers.get('Authorization') ?? '';
  check(/^Bearer [a-f0-9]{64}$/.test(s), 'unauthorized', 401);
  return s.slice(7);
}

export function rowsReply(code: string, rows: Row[], fields: Record<string, string | number> = {}) {
  const result: Record<string, string | number> = { ...fields, count: rows.length };
  rows.forEach((r, i) => {
    for (const [k, v] of Object.entries(r)) result['row' + i + '.' + k] = v ?? 0;
  });
  return reply(code, result);
}
