PRAGMA journal_mode = WAL;

CREATE TABLE IF NOT EXISTS releases (
        id       INTEGER PRIMARY KEY,
        version  TEXT NOT NULL UNIQUE,
        codename TEXT NOT NULL DEFAULT '',
        channel  TEXT NOT NULL DEFAULT 'stable' CHECK (channel IN ('stable','nightly')),
        released TEXT NOT NULL,
        notes    TEXT NOT NULL DEFAULT ''
);

INSERT OR IGNORE INTO releases (
        version,
        codename,
        channel,
        released,
        notes
)
VALUES (
        '0.4.5',
        '',
        'stable',
        '2026-10-02',
        ''
);
