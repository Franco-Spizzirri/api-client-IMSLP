PRAGMA foreign_keys = ON;

CREATE TABLE IF NOT EXISTS assets (
    id           INTEGER PRIMARY KEY AUTOINCREMENT,
    asset_uri    TEXT    NOT NULL UNIQUE,
    title        TEXT    NOT NULL,
    entity       TEXT    NOT NULL CHECK (entity IN ('work', 'composer')),
    provider     TEXT    NOT NULL DEFAULT 'imslp',
    meta_payload TEXT    NOT NULL CHECK (json_valid(meta_payload) = 1),
    created_at   TEXT    NOT NULL DEFAULT (datetime('now')),
    updated_at   TEXT    NOT NULL DEFAULT (datetime('now'))
);

CREATE TABLE IF NOT EXISTS assets_history (
    id              INTEGER PRIMARY KEY AUTOINCREMENT,
    asset_id        INTEGER NOT NULL,
    history_payload TEXT    NOT NULL CHECK (json_valid(history_payload) = 1),
    changed_at      TEXT    NOT NULL DEFAULT (datetime('now')),
    FOREIGN KEY (asset_id) REFERENCES assets(id) ON DELETE CASCADE
);

CREATE INDEX IF NOT EXISTS idx_assets_uri ON assets(asset_uri);
CREATE INDEX IF NOT EXISTS idx_history_asset_id ON assets_history(asset_id);
