PRAGMA foreign_keys = ON;

CREATE TABLE licenses (
    id TEXT PRIMARY KEY,
    key_hash TEXT NOT NULL UNIQUE,
    duration_days INTEGER NOT NULL CHECK (duration_days BETWEEN 1 AND 36500),
    created_at INTEGER NOT NULL,
    activated_at INTEGER,
    expires_at INTEGER,
    device_hash TEXT,
    revoked INTEGER NOT NULL DEFAULT 0 CHECK (revoked IN (0, 1)),
    generation INTEGER NOT NULL DEFAULT 0,
    reset_after INTEGER NOT NULL DEFAULT 0
);

CREATE TABLE sessions (
    token_hash TEXT PRIMARY KEY,
    license_id TEXT NOT NULL REFERENCES licenses (id) ON DELETE CASCADE,
    generation INTEGER NOT NULL,
    device_hash TEXT NOT NULL,
    expires_at INTEGER NOT NULL
);

CREATE INDEX sessions_expiry ON sessions (expires_at);

CREATE INDEX sessions_license ON sessions (license_id);

CREATE TABLE releases (
    version TEXT PRIMARY KEY,
    game_build INTEGER NOT NULL,
    sha256 TEXT NOT NULL,
    size INTEGER NOT NULL CHECK (
        size > 0
        AND size <= 67108864
    ),
    object_key TEXT NOT NULL UNIQUE,
    created_at INTEGER NOT NULL
);

CREATE TABLE audit (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    event TEXT NOT NULL,
    license_id TEXT,
    created_at INTEGER NOT NULL
);
