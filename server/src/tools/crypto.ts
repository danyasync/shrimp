import { check } from './protocol';
import type { ToolsEnv } from './types';

export const enc = new TextEncoder(),
  time = () => Math.floor(Date.now() / 1000);

const hex = (b: ArrayBuffer) => Array.from(new Uint8Array(b), (n) => n.toString(16).padStart(2, '0')).join('');

const unhex = (s: string) => Uint8Array.from(s.match(/../g) ?? [], (n) => parseInt(n, 16));

export const random = () => hex(crypto.getRandomValues(new Uint8Array(32)).buffer);

export const sha = async (s: string) => hex(await crypto.subtle.digest('SHA-256', enc.encode(s)));

export function equal(a: string, b: string) {
  let diff = a.length ^ b.length;
  for (let i = 0; i < a.length; i++) diff |= a.charCodeAt(i) ^ (b.charCodeAt(i) ?? 0);
  return diff === 0;
}

export async function password(value: string, salt: string, env: ToolsEnv) {
  check(value.length >= 6 && value.length <= 128, 'invalid_password');
  const material = await crypto.subtle.importKey('raw', enc.encode(value + '\0' + env.KEY_PEPPER), 'PBKDF2', false, [
    'deriveBits'
  ]);
  return hex(
    await crypto.subtle.deriveBits(
      { name: 'PBKDF2', salt: unhex(salt), iterations: 100000, hash: 'SHA-256' },
      material,
      256
    )
  );
}

export async function newPassword(value: string, salt: string, env: ToolsEnv) {
  check(Array.from(value).length >= 15 && value.length <= 128, 'invalid_password');
  return password(value, salt, env);
}

export async function keyHash(key: string, env: ToolsEnv) {
  const k = await crypto.subtle.importKey('raw', enc.encode(env.KEY_PEPPER), { name: 'HMAC', hash: 'SHA-256' }, false, [
    'sign'
  ]);
  return hex(await crypto.subtle.sign('HMAC', k, enc.encode(key)));
}

export function canonical(value: string) {
  if (/^STELLAR-[a-f0-9]{64}$/.test(value)) return value;
  const raw = value.replace(/[- \t\r\n]/g, '').toUpperCase();
  check(/^[A-HJ-NP-Z2-9]{16}$/.test(raw), 'invalid_key');
  return raw.match(/.{4}/g)!.join('-');
}

export function makeKey() {
  const alphabet = 'ABCDEFGHJKLMNPQRSTUVWXYZ23456789';
  return Array.from(crypto.getRandomValues(new Uint8Array(16)), (n) => alphabet[n & 31])
    .join('')
    .match(/.{4}/g)!
    .join('-');
}

async function vault(env: ToolsEnv) {
  check(/^[a-f0-9]{64}$/.test(env.TOOLS_VAULT_KEY ?? ''), 'tools_unavailable', 503);
  return crypto.subtle.importKey('raw', unhex(env.TOOLS_VAULT_KEY!), { name: 'AES-GCM' }, false, [
    'encrypt',
    'decrypt'
  ]);
}

export async function seal(id: string, key: string, env: ToolsEnv) {
  const iv = crypto.getRandomValues(new Uint8Array(12));
  return (
    hex(iv.buffer) +
    ':' +
    hex(
      await crypto.subtle.encrypt(
        { name: 'AES-GCM', iv, additionalData: enc.encode(id) },
        await vault(env),
        enc.encode(key)
      )
    )
  );
}

export async function open(id: string, value: string, env: ToolsEnv) {
  const [iv, data] = value.split(':');
  check(iv?.length === 24 && data, 'key_not_archived', 409);
  return new TextDecoder().decode(
    await crypto.subtle.decrypt(
      { name: 'AES-GCM', iv: unhex(iv), additionalData: enc.encode(id) },
      await vault(env),
      unhex(data)
    )
  );
}
