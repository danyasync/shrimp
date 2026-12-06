export function reply(status: number, code: string, fields: Record<string, string | number> = {}) {
  return new Response(
    'STELLAR-1\ncode=' +
      code +
      '\n' +
      Object.entries(fields)
        .map(([k, v]) => k + '=' + v + '\n')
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

export class ApiError extends Error {
  constructor(
    public status: number,
    public code: string
  ) {
    super(code);
    this.name = 'ApiError';
  }
}

export function requireValue(ok: unknown, code = 'invalid_request', status = 400): asserts ok {
  if (!ok) throw new ApiError(status, code);
}

export function integer(s: string | null, min: number, max: number) {
  requireValue(s && /^\d+$/.test(s));
  const n = Number(s);
  requireValue(Number.isSafeInteger(n) && n >= min && n <= max);
  return n;
}

export function bearer(req: Request) {
  const s = req.headers.get('Authorization') ?? '';
  requireValue(/^Bearer [a-f0-9]{64}$/.test(s), 'unauthorized', 401);
  return s.slice(7);
}

export async function form(req: Request) {
  requireValue(req.headers.get('Content-Type')?.split(';')[0] === 'application/x-www-form-urlencoded');
  const reader = req.body?.getReader();
  requireValue(reader);
  let text = '',
    length = 0;
  const decoder = new TextDecoder();
  try {
    for (;;) {
      const r = await reader.read();
      if (r.done) break;
      length += r.value.length;
      requireValue(length <= 4096);
      text += decoder.decode(r.value, { stream: true });
    }
    text += decoder.decode();
  } finally {
    await reader.cancel().catch(() => {});
  }
  const result = new URLSearchParams(text);
  for (const k of result.keys()) requireValue(result.getAll(k).length === 1);
  return result;
}

export function device(req: Request) {
  const v = req.headers.get('X-Stellar-Device') ?? '';
  requireValue(/^[a-f0-9]{64}$/.test(v));
  return v;
}
