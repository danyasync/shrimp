type FailureContext = 'api_request_failed' | 'tools_request_failed' | 'maintenance_failed';

const staticRoutes = new Set([
  '/health',
  '/v1/launcher/latest',
  '/v1/activate',
  '/v1/session',
  '/v1/reset',
  '/admin/keys',
  '/admin/keys/search',
  '/admin/keys/lookup',
  '/admin/launcher',
  '/admin/releases',
  '/admin/tools/users',
  '/admin/tools/import',
  '/tools/login',
  '/tools/me',
  '/tools/logout',
  '/tools/stats',
  '/tools/keys/search',
  '/tools/keys/create',
  '/tools/keys/bulk',
  '/tools/keys/copy',
  '/tools/history',
  '/tools/users',
  '/tools/password'
]);

const dynamicRoutes = [
  /^\/v1\/launcher\/\d+\.\d+\.\d+\/exe$/,
  /^\/v1\/releases\/\d+\.\d+\.\d+\/(manifest|module)$/,
  /^\/admin\/keys\/[a-f0-9-]{36}\/(revoke|reset|info)$/,
  /^\/tools\/keys\/[a-f0-9-]{36}\/(info|revoke|extend|assign|reset)$/,
  /^\/tools\/users\/[a-f0-9-]{36}\/(disable|enable|password|delete)$/
];

function routeName(request: Request) {
  const path = new URL(request.url).pathname;
  if (staticRoutes.has(path)) return path;
  if (!dynamicRoutes.some((pattern) => pattern.test(path))) return 'unmatched';
  return path.replace(/[a-f0-9-]{36}/g, ':id').replace(/\d+\.\d+\.\d+/g, ':version');
}

function errorDetails(failure: unknown) {
  if (!(failure instanceof Error)) return { type: 'ApplicationError', codes: [], frames: [] };

  const type =
    /^(Error|TypeError|RangeError|SyntaxError|ReferenceError|URIError|DOMException|ApiError|ToolsError)$/.test(
      failure.name
    )
      ? failure.name
      : 'Error';
  const errors = [failure, failure.cause].filter((value): value is Error => value instanceof Error);
  const codes = new Set<string>();
  const frames = new Set<string>();

  for (const error of errors) {
    if (error.message === 'service_unavailable' || error.message === 'tools_unavailable') codes.add(error.message);
    const code = error.message.match(
      /\b(D1_ERROR|D1_EXEC_ERROR|D1_TYPE_ERROR|R2_ERROR|SQLITE_BUSY|SQLITE_LOCKED|SQLITE_READONLY|SQLITE_FULL|SQLITE_CONSTRAINT|SQLITE_CORRUPT|SQLITE_IOERR|SQLITE_ERROR)\b/
    );
    if (code) codes.add(code[1]);

    for (const line of (error.stack ?? '').split('\n').slice(1)) {
      const location = line.match(
        /(?:^|[\s/\\(])((?:worker|routes|accounts|licenses|protocol|crypto|audit|observability)\.(?:m?js|ts):\d+:\d+)\)?$/
      );
      if (location && frames.size < 8) frames.add(location[1]);
    }
  }

  return { type, codes: [...codes], frames: [...frames] };
}

export function reportFailure(request: Request, failure: unknown, context: FailureContext): string {
  let requestId = '';
  try {
    requestId = crypto.randomUUID();
    const ray = request.headers.get('CF-Ray') ?? '';
    console.error({
      event: context,
      request_id: requestId,
      cloudflare_ray: /^[a-f0-9]{16,32}(?:-[A-Z]{3})?$/i.test(ray) ? ray : undefined,
      method: /^(GET|HEAD|POST|PUT|PATCH|DELETE|OPTIONS)$/.test(request.method) ? request.method : 'OTHER',
      route: routeName(request),
      error: errorDetails(failure)
    });
  } catch {
    return requestId;
  }
  return requestId;
}

export function failureResponse(
  request: Request,
  response: Response,
  failure: unknown,
  context: FailureContext
): Response {
  const requestId = reportFailure(request, failure, context);
  if (requestId) response.headers.set('X-Request-ID', requestId);
  return response;
}
