ALTER TABLE licenses
ADD COLUMN key_hint TEXT NOT NULL DEFAULT '';

ALTER TABLE licenses
ADD COLUMN revoked_at INTEGER;

ALTER TABLE licenses
ADD COLUMN revocation_reason TEXT NOT NULL DEFAULT '';

ALTER TABLE licenses
ADD COLUMN last_seen_at INTEGER;

ALTER TABLE audit
ADD COLUMN detail TEXT NOT NULL DEFAULT '';

CREATE INDEX licenses_created ON licenses (created_at DESC, id DESC);

CREATE INDEX licenses_activated ON licenses (activated_at DESC);
