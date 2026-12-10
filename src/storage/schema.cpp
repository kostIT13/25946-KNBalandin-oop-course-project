#include "sqlite.hpp"

namespace brackets {
namespace {

constexpr const char* schema = R"sql(
    CREATE TABLE players (
        id INTEGER PRIMARY KEY,
        name TEXT NOT NULL UNIQUE
    );
    CREATE TABLE teams (
        id INTEGER PRIMARY KEY,
        name TEXT NOT NULL UNIQUE
    );
    CREATE TABLE team_members (
        team_id INTEGER NOT NULL REFERENCES teams(id),
        player_id INTEGER NOT NULL REFERENCES players(id),
        PRIMARY KEY (team_id, player_id)
    );
    CREATE TABLE tournaments (
        id INTEGER PRIMARY KEY,
        name TEXT NOT NULL,
        kind INTEGER NOT NULL CHECK (kind IN (0, 1, 2)),
        started INTEGER NOT NULL CHECK (started IN (0, 1))
    );
    CREATE TABLE tournament_entries (
        tournament_id INTEGER NOT NULL REFERENCES tournaments(id),
        position INTEGER NOT NULL CHECK (position BETWEEN 0 AND 31),
        name TEXT NOT NULL,
        player_id INTEGER REFERENCES players(id),
        team_id INTEGER REFERENCES teams(id),
        CHECK (player_id IS NULL OR team_id IS NULL),
        UNIQUE (tournament_id, name),
        PRIMARY KEY (tournament_id, position)
    );
    CREATE TABLE match_scores (
        tournament_id INTEGER NOT NULL REFERENCES tournaments(id),
        match_id INTEGER NOT NULL CHECK (match_id BETWEEN 0 AND 30),
        first_score INTEGER NOT NULL CHECK (first_score BETWEEN 0 AND 999),
        second_score INTEGER NOT NULL CHECK (second_score BETWEEN 0 AND 999),
        CHECK (first_score <> second_score),
        PRIMARY KEY (tournament_id, match_id)
    );
    PRAGMA user_version = 1;
)sql";

constexpr const char* scheduleSchema = R"sql(
    ALTER TABLE tournaments ADD COLUMN format INTEGER NOT NULL DEFAULT 0 CHECK (format IN (0, 1));
    ALTER TABLE tournaments ADD COLUMN draw INTEGER NOT NULL DEFAULT 0 CHECK (draw IN (0, 1, 2));
    ALTER TABLE match_scores RENAME TO old_match_scores;
    CREATE TABLE match_scores (
        tournament_id INTEGER NOT NULL REFERENCES tournaments(id),
        match_id INTEGER NOT NULL CHECK (match_id BETWEEN 0 AND 495),
        first_score INTEGER NOT NULL CHECK (first_score BETWEEN 0 AND 999),
        second_score INTEGER NOT NULL CHECK (second_score BETWEEN 0 AND 999),
        PRIMARY KEY (tournament_id, match_id)
    );
    INSERT INTO match_scores SELECT * FROM old_match_scores;
    DROP TABLE old_match_scores;
    CREATE TABLE match_schedule (
        tournament_id INTEGER NOT NULL REFERENCES tournaments(id),
        match_id INTEGER NOT NULL CHECK (match_id BETWEEN 0 AND 495),
        starts_at TEXT NOT NULL,
        venue TEXT NOT NULL,
        PRIMARY KEY (tournament_id, match_id)
    );
    PRAGMA user_version = 2;
)sql";

constexpr const char* operationsSchema = R"sql(
    ALTER TABLE tournaments ADD COLUMN group_count INTEGER NOT NULL DEFAULT 0 CHECK (group_count IN (0,2,4,8));
    ALTER TABLE tournaments ADD COLUMN best_of INTEGER NOT NULL DEFAULT 1 CHECK (best_of IN (1,3,5));
    ALTER TABLE tournaments ADD COLUMN archived INTEGER NOT NULL DEFAULT 0 CHECK (archived IN (0,1));
    ALTER TABLE tournament_entries ADD COLUMN withdrawn INTEGER NOT NULL DEFAULT 0 CHECK (withdrawn IN (0,1));
    ALTER TABLE match_scores ADD COLUMN technical INTEGER NOT NULL DEFAULT 0 CHECK (technical IN (0,1));
    ALTER TABLE match_schedule ADD COLUMN duration INTEGER NOT NULL DEFAULT 60 CHECK (duration BETWEEN 1 AND 1440);
    CREATE TABLE match_games (
        tournament_id INTEGER NOT NULL REFERENCES tournaments(id),
        match_id INTEGER NOT NULL CHECK (match_id BETWEEN 0 AND 495),
        position INTEGER NOT NULL CHECK (position BETWEEN 0 AND 4),
        first_score INTEGER NOT NULL CHECK (first_score BETWEEN 0 AND 999),
        second_score INTEGER NOT NULL CHECK (second_score BETWEEN 0 AND 999),
        CHECK (first_score <> second_score),
        PRIMARY KEY (tournament_id, match_id, position)
    );
    CREATE TABLE audit_log (
        id INTEGER PRIMARY KEY,
        tournament_id INTEGER REFERENCES tournaments(id),
        occurred_at TEXT NOT NULL DEFAULT (strftime('%Y-%m-%dT%H:%M:%SZ','now')),
        actor TEXT NOT NULL,
        summary TEXT NOT NULL
    );
    PRAGMA user_version=3;
)sql";

} // namespace

void upgradeSchema(sqlite3* db, int version) {
    if (version == 0) execute(db, schema);
    if (version < 2) execute(db, scheduleSchema);
    if (version < 3) execute(db, operationsSchema);
}

} // namespace brackets
