export interface ToolsEnv {
  DB: D1Database;
  KEY_PEPPER: string;
  ADMIN_TOKEN: string;
  TOOLS_VAULT_KEY?: string;
}

export type Actor = { id: string; username: string; role: string; generation: number; expires_at: number };

export type User = Actor & {
  password_salt: string;
  password_hash: string;
  disabled: number;
  created_at: number;
  last_login: number | null;
};

export type Row = Record<string, string | number | null>;
