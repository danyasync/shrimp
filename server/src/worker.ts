import { now } from './api/crypto';
import { ApiError, reply } from './api/protocol';
import { route } from './api/routes';
import type { Env } from './api/types';
import { failureResponse, reportFailure } from './observability';

export default {
  async fetch(req: Request, env: Env, ctx: ExecutionContext) {
    if (new URL(req.url).protocol !== 'https:') return reply(400, 'https_required');

    let response: Response;
    try {
      response = await route(req, env);
      if (
        response.status === 200 &&
        req.method === 'POST' &&
        ['/v1/activate', '/admin/keys'].includes(new URL(req.url).pathname)
      ) {
        ctx.waitUntil(
          env.DB.batch([
            env.DB.prepare(
              'DELETE FROM sessions WHERE token_hash IN (SELECT token_hash FROM sessions WHERE expires_at<=? LIMIT 1000)'
            ).bind(now()),
            env.DB.prepare('DELETE FROM audit WHERE id IN (SELECT id FROM audit WHERE created_at<? LIMIT 1000)').bind(
              now() - 90 * 86400
            )
          ]).catch((error) => {
            reportFailure(req, error, 'maintenance_failed');
          })
        );
      }
    } catch (error) {
      response = error instanceof ApiError ? reply(error.status, error.code) : reply(503, 'service_unavailable');
      if (response.status >= 500) response = failureResponse(req, response, error, 'api_request_failed');
    }
    response.headers.set('Strict-Transport-Security', 'max-age=31536000');
    return response;
  }
};
