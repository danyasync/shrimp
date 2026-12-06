CREATE TABLE tools_users (
    id TEXT PRIMARY KEY,
    username TEXT NOT NULL UNIQUE COLLATE NOCASE,
    password_salt TEXT NOT NULL,
    password_hash TEXT NOT NULL,
    role TEXT NOT NULL CHECK (role IN ('owner', 'manager')),
    disabled INTEGER NOT NULL DEFAULT 0,
    generation INTEGER NOT NULL DEFAULT 0,
    created_at INTEGER NOT NULL,
    last_login INTEGER
);

CREATE TABLE tools_sessions (
    token_hash TEXT PRIMARY KEY,
    user_id TEXT NOT NULL REFERENCES tools_users (id) ON DELETE CASCADE,
    generation INTEGER NOT NULL,
    expires_at INTEGER NOT NULL
);

CREATE INDEX tools_sessions_expiry ON tools_sessions (expires_at);

CREATE TABLE tools_login_limits (
    id TEXT PRIMARY KEY,
    attempts INTEGER NOT NULL,
    reset_at INTEGER NOT NULL
);

CREATE TABLE tools_batches (
    id TEXT PRIMARY KEY,
    actor_id TEXT NOT NULL,
    created_at INTEGER NOT NULL,
    duration_days INTEGER NOT NULL,
    count INTEGER NOT NULL,
    reason TEXT NOT NULL,
    recipient TEXT NOT NULL
);

ALTER TABLE licenses
ADD COLUMN tools_batch TEXT NOT NULL DEFAULT '';

ALTER TABLE licenses
ADD COLUMN tools_creator TEXT NOT NULL DEFAULT '';

ALTER TABLE licenses
ADD COLUMN recipient TEXT NOT NULL DEFAULT '';

ALTER TABLE licenses
ADD COLUMN issue_reason TEXT NOT NULL DEFAULT '';

ALTER TABLE licenses
ADD COLUMN assigned_at INTEGER;

ALTER TABLE licenses
ADD COLUMN assigned_by TEXT NOT NULL DEFAULT '';

ALTER TABLE licenses
ADD COLUMN key_encrypted TEXT NOT NULL DEFAULT '';

CREATE INDEX licenses_tools_batch ON licenses (tools_batch);

CREATE TABLE tools_audit (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    actor_id TEXT NOT NULL DEFAULT '',
    actor_name TEXT NOT NULL,
    event TEXT NOT NULL,
    license_id TEXT NOT NULL DEFAULT '',
    batch_id TEXT NOT NULL DEFAULT '',
    count INTEGER NOT NULL DEFAULT 1,
    detail TEXT NOT NULL DEFAULT '',
    created_at INTEGER NOT NULL
);

CREATE INDEX tools_audit_created ON tools_audit (created_at DESC, id DESC);

CREATE INDEX tools_audit_license ON tools_audit (license_id, id DESC);

INSERT INTO
    tools_audit (actor_name, event, license_id, detail, created_at)
SELECT
    CASE
        WHEN event = 'device_reset' THEN 'License holder'
        ELSE 'Owner CLI'
    END,
    event,
    COALESCE(license_id, ''),
    detail,
    created_at
FROM
    audit;

CREATE TRIGGER tools_legacy_audit
AFTER INSERT ON audit
BEGIN
    INSERT INTO tools_audit (actor_name, event, license_id, detail, created_at)
    VALUES (
        CASE
            WHEN NEW.event = 'device_reset' THEN 'License holder'
            ELSE 'Owner CLI'
        END,
        NEW.event,
        COALESCE(NEW.license_id, ''),
        NEW.detail,
        NEW.created_at
    );
END;

CREATE TRIGGER tools_activation
AFTER UPDATE OF activated_at ON licenses
WHEN OLD.activated_at IS NULL
    AND NEW.activated_at IS NOT NULL
BEGIN
    INSERT INTO tools_audit (actor_name, event, license_id, detail, created_at)
    VALUES (
        'License holder',
        'activated',
        NEW.id,
        'Device: ' || substr(COALESCE(NEW.device_hash, ''), 1, 12),
        NEW.activated_at
    );
END;

CREATE TRIGGER tools_device_link
AFTER UPDATE OF device_hash ON licenses
WHEN OLD.activated_at IS NOT NULL
    AND OLD.device_hash IS NULL
    AND NEW.device_hash IS NOT NULL
BEGIN
    INSERT INTO tools_audit (actor_name, event, license_id, detail, created_at)
    VALUES (
        'License holder',
        'device_linked',
        NEW.id,
        'Device: ' || substr(NEW.device_hash, 1, 12),
        NEW.last_seen_at
    );
END;
