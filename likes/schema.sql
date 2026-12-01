-- open-field likes: the D1 database's tables (worker.mjs). Times are whole seconds since 1970.

-- One row a like: the pack's id, the voter (the SHA-256 of the secret salt, the pack's id and the network, so that one
-- network's likes of two packs cannot be matched), and the day.
CREATE TABLE IF NOT EXISTS likes (
  pack TEXT NOT NULL,
  voter TEXT NOT NULL,
  at INTEGER NOT NULL,
  PRIMARY KEY (pack, voter)
);

-- One row a like or unlike of the last hour, for the hourly limit; older rows are dropped as the worker goes.
CREATE TABLE IF NOT EXISTS actions (
  voter TEXT NOT NULL,
  at INTEGER NOT NULL
);

CREATE INDEX IF NOT EXISTS actions_voter_at ON actions (voter, at);
