CREATE TABLE players (id INTEGER PRIMARY KEY, name TEXT NOT NULL UNIQUE);
CREATE TABLE teams (id INTEGER PRIMARY KEY, name TEXT NOT NULL UNIQUE);
CREATE TABLE team_members (
    team_id INTEGER NOT NULL REFERENCES teams(id),
    player_id INTEGER NOT NULL REFERENCES players(id),
    PRIMARY KEY (team_id, player_id)
);
CREATE TABLE tournaments (
    id INTEGER PRIMARY KEY,
    name TEXT NOT NULL,
    kind INTEGER NOT NULL CHECK (kind IN (0,1,2)),
    started INTEGER NOT NULL CHECK (started IN (0,1)),
    format INTEGER NOT NULL DEFAULT 0 CHECK (format IN (0,1)),
    draw INTEGER NOT NULL DEFAULT 0 CHECK (draw IN (0,1,2))
);
CREATE TABLE tournament_entries (
    tournament_id INTEGER NOT NULL REFERENCES tournaments(id),
    position INTEGER NOT NULL,
    name TEXT NOT NULL,
    player_id INTEGER REFERENCES players(id),
    team_id INTEGER REFERENCES teams(id),
    PRIMARY KEY (tournament_id, position)
);
CREATE TABLE match_scores (
    tournament_id INTEGER NOT NULL REFERENCES tournaments(id),
    match_id INTEGER NOT NULL,
    first_score INTEGER NOT NULL,
    second_score INTEGER NOT NULL,
    PRIMARY KEY (tournament_id, match_id)
);
CREATE TABLE match_schedule (
    tournament_id INTEGER NOT NULL REFERENCES tournaments(id),
    match_id INTEGER NOT NULL,
    starts_at TEXT NOT NULL,
    venue TEXT NOT NULL,
    PRIMARY KEY (tournament_id, match_id)
);
INSERT INTO tournaments VALUES (5, 'Старый финал', 0, 1, 0, 0);
INSERT INTO tournament_entries VALUES (5, 0, 'Север', NULL, NULL), (5, 1, 'Юг', NULL, NULL);
INSERT INTO match_scores VALUES (5, 0, 2, 4);
INSERT INTO match_schedule VALUES (5, 0, '2030-07-14T10:00', 'Старый зал');
PRAGMA user_version=2;
