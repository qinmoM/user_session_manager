PRAGMA foreign_keys = ON;

CREATE TABLE users (
    id            INTEGER PRIMARY KEY AUTOINCREMENT,
    email         TEXT NOT NULL
                  CHECK (length(CAST(email AS BLOB)) BETWEEN 1 AND 254),
    password_hash TEXT NOT NULL
                  CHECK (length(password_hash) BETWEEN 1 AND 255),
    created_at    INTEGER NOT NULL,
    update_at     INTEGER NOT NULL
) STRICT;

CREATE UNIQUE INDEX uk_email ON users (email);

CREATE TABLE user_sessions (
    id             INTEGER PRIMARY KEY AUTOINCREMENT,
    user_id        INTEGER NOT NULL,
    token_hash     BLOB NOT NULL CHECK (length(token_hash) = 32),
    created_at     INTEGER NOT NULL,
    last_active_at INTEGER NOT NULL,
    expires_at     INTEGER NOT NULL,
    revoked_at     INTEGER DEFAULT NULL,

    CONSTRAINT fk_session_user
        FOREIGN KEY (user_id) REFERENCES users (id) ON DELETE CASCADE
) STRICT;

CREATE UNIQUE INDEX uk_token_hash ON user_sessions (token_hash);
CREATE INDEX idx_user_expiry ON user_sessions (user_id, expires_at);