import { requireValue } from './protocol';
import type { Env } from './types';

const alphabet = 'ABCDEFGHJKLMNPQRSTUVWXYZ23456789';

export function licenseKey() {
  const raw = Array.from(crypto.getRandomValues(new Uint8Array(16)), (n) => alphabet[n & 31]).join('');
  return raw.match(/.{4}/g)!.join('-');
}

export function canonicalKey(key: string) {
  if (/^STELLAR-[a-f0-9]{64}$/.test(key)) return key;
  const raw = key.replace(/[- \t\r\n]/g, '').toUpperCase();
  requireValue(/^[A-HJ-NP-Z2-9]{16}$/.test(raw), 'invalid_key', 403);
  return raw.match(/.{4}/g)!.join('-');
}

export const unhex = (s: string) => Uint8Array.from(s.match(/../g)!, (n) => parseInt(n, 16));

export const enc = new TextEncoder();

export const now = () => Math.floor(Date.now() / 1000);

const hex = (a: ArrayBuffer) => [...new Uint8Array(a)].map((n) => n.toString(16).padStart(2, '0')).join('');

export const random = () => hex(crypto.getRandomValues(new Uint8Array(32)).buffer);

export const hash = async (s: string) => hex(await crypto.subtle.digest('SHA-256', enc.encode(s)));

export async function keyHash(key: string, env: Env) {
  const k = await crypto.subtle.importKey('raw', enc.encode(env.KEY_PEPPER), { name: 'HMAC', hash: 'SHA-256' }, false, [
    'sign'
  ]);
  return hex(await crypto.subtle.sign('HMAC', k, enc.encode(key)));
}
