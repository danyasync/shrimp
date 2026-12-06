CREATE TABLE launcher_releases (
    version TEXT PRIMARY KEY,
    version_sort TEXT NOT NULL UNIQUE,
    sha256 TEXT NOT NULL,
    signature TEXT NOT NULL,
    size INTEGER NOT NULL CHECK (size BETWEEN 1 AND 67108864),
    object_key TEXT NOT NULL UNIQUE,
    created_at INTEGER NOT NULL
);
