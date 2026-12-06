export interface Env {
  DB: D1Database;
  RELEASES: R2Bucket;
  API_RATE: { limit(input: { key: string }): Promise<{ success: boolean }> };
  ADMIN_TOKEN: string;
  KEY_PEPPER: string;
  TOOLS_VAULT_KEY?: string;
}

export type License = { id: string; expires_at: number; generation: number; device_hash: string; reset_after: number };

export type Release = { version: string; sha256: string; size: number; game_build: number; object_key: string };

export type Launcher = { version: string; sha256: string; size: number; signature: string; object_key: string };

export type AdminLicense = {
  id: string;
  key_hint: string;
  duration_days: number;
  created_at: number;
  activated_at: number | null;
  expires_at: number | null;
  revoked: number;
  reset_after: number;
  revoked_at: number | null;
  revocation_reason: string;
  last_seen_at: number | null;
};
