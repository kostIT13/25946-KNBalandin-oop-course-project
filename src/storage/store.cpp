#include "store.hpp"

#include "sqlite.hpp"

#include <utility>

namespace brackets {

void TournamentStore::CloseDatabase::operator()(sqlite3* db) const { sqlite3_close(db); }

TournamentStore::TournamentStore(const std::filesystem::path& database,
                                 const std::filesystem::path& legacy, bool readOnly) {
    sqlite3* connection = nullptr;
    const int result = sqlite3_open_v2(database.u8string().c_str(), &connection,
                                      readOnly ? SQLITE_OPEN_READONLY : SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE, nullptr);
    db_.reset(connection);
    if (!connection) throw std::runtime_error("Cannot allocate SQLite connection");
    check(connection, result);
    check(connection, sqlite3_busy_timeout(connection, 3000));
    execute(connection, "PRAGMA foreign_keys = ON");

    transact(!readOnly, [&] {
        int version;
        {
            Statement query(connection, "PRAGMA user_version");
            if (!query.next()) throw std::runtime_error("Cannot read database version");
            version = query.integer(0);
        }
        if (version == 3) return;
        if (readOnly) throw std::runtime_error("Start the organizer server to initialize or upgrade the database");
        if (version < 0 || version > 3) throw std::runtime_error("Unsupported SQLite database version");
        upgradeSchema(connection, version);
        if (version > 0) return;
        if (std::filesystem::exists(legacy)) {
            for (const auto& tournament : loadLegacy(legacy)) saveTournament(0, tournament);
            return;
        }
        Tournament cup("Кубок выходного дня", EntryKind::team);
        for (const char* name : {"Орион", "Север", "Вектор", "Импульс",
                                 "Ракета", "Горизонт", "Феникс", "Атлас"})
            cup.addParticipant(createEntry(EntryKind::team, name));
        cup.start();
        cup.recordScore(0, {3, 1});
        cup.recordScore(1, {0, 2});
        saveTournament(0, cup);
    });
}

void TournamentStore::transact(bool write, const std::function<void()>& operation) {
    auto* db = db_.get();
    execute(db, write ? "BEGIN IMMEDIATE" : "BEGIN");
    try {
        operation();
        execute(db, "COMMIT");
    } catch (...) {
        sqlite3_exec(db, "ROLLBACK", nullptr, nullptr, nullptr);
        throw;
    }
}

State TournamentStore::load(bool admin) const {
    auto* db = db_.get();
    State state;
    if (admin) {
        Statement players(db, "SELECT id, name FROM players ORDER BY id");
        while (players.next()) state.players.push_back({players.integer(0), players.text(1)});

        Statement teams(db, "SELECT id, name FROM teams ORDER BY id");
        while (teams.next()) {
            auto& team = state.teams.emplace_back(Team{teams.integer(0), teams.text(1), {}});
            Statement members(db, "SELECT player_id FROM team_members WHERE team_id=? ORDER BY player_id");
            members.bind(1, team.id);
            while (members.next()) team.members.push_back(members.integer(0));
        }
        Statement events(db, "SELECT tournament_id, occurred_at, actor, summary FROM audit_log ORDER BY id DESC LIMIT 200");
        while (events.next())
            state.events.push_back({events.integer(0), events.text(1), events.text(2), events.text(3)});
    }

    Statement tournaments(db, admin ?
        "SELECT id,name,kind,started,format,draw,group_count,best_of,archived FROM tournaments ORDER BY id" :
        "SELECT id,name,kind,started,format,draw,group_count,best_of,archived FROM tournaments WHERE archived=0 ORDER BY id");
    while (tournaments.next()) {
        const int id = tournaments.integer(0);
        const int groups = tournaments.integer(6);
        Tournament tournament(tournaments.text(1), static_cast<EntryKind>(tournaments.integer(2)),
                              groups ? Format::groups : static_cast<Format>(tournaments.integer(4)),
                              groups, tournaments.integer(7));
        Statement entries(db, "SELECT name, player_id, team_id, withdrawn FROM tournament_entries "
                              "WHERE tournament_id=? ORDER BY position");
        entries.bind(1, id);
        while (entries.next()) {
            const int player = entries.integer(1), team = entries.integer(2);
            const auto kind = player ? EntryKind::player : team ? EntryKind::team : EntryKind::legacy;
            tournament.addParticipant({entries.text(0), kind, player ? player : team, entries.integer(3) != 0});
        }
        if (tournaments.integer(3)) tournament.restoreBracket(static_cast<Draw>(tournaments.integer(5)));
        Statement scores(db, "SELECT match_id, first_score, second_score, technical FROM match_scores "
                             "WHERE tournament_id=? ORDER BY match_id");
        scores.bind(1, id);
        while (scores.next())
            tournament.restoreScore(scores.integer(0), {scores.integer(1), scores.integer(2)}, scores.integer(3) != 0);
        Statement games(db, "SELECT match_id, first_score, second_score FROM match_games "
                            "WHERE tournament_id=? ORDER BY match_id,position");
        games.bind(1, id);
        int matchId = -1;
        std::vector<Score> series;
        while (games.next()) {
            if (matchId >= 0 && games.integer(0) != matchId) {
                tournament.restoreGames(matchId, std::move(series));
                series.clear();
            }
            matchId = games.integer(0);
            series.push_back({games.integer(1), games.integer(2)});
        }
        if (matchId >= 0) tournament.restoreGames(matchId, std::move(series));
        Statement fixtures(db, "SELECT match_id, starts_at, venue, duration FROM match_schedule WHERE tournament_id=?");
        fixtures.bind(1, id);
        while (fixtures.next())
            tournament.scheduleMatch(fixtures.integer(0), {fixtures.text(1), fixtures.text(2), fixtures.integer(3)});
        state.tournaments.push_back({id, std::move(tournament), tournaments.integer(8) != 0});
    }
    return state;
}

Participant TournamentStore::createEntry(EntryKind kind, std::string name) {
    auto* db = db_.get();
    name = checkedName(std::move(name), 40);
    if (kind == EntryKind::legacy) return {std::move(name)};
    const bool player = kind == EntryKind::player;
    Statement existing(db, player ? "SELECT id FROM players WHERE name=?" :
                                    "SELECT id FROM teams WHERE name=?");
    existing.bind(1, name);
    if (existing.next())
        throw std::invalid_argument(player ? "Игрок с таким именем уже есть." :
                                             "Команда с таким названием уже есть.");
    Statement insert(db, player ? "INSERT INTO players(name) VALUES (?)" :
                                  "INSERT INTO teams(name) VALUES (?)");
    insert.bind(1, name);
    insert.run();
    return {std::move(name), kind, static_cast<int>(sqlite3_last_insert_rowid(db))};
}

void TournamentStore::changeRoster(int team, int player, bool add) {
    auto* db = db_.get();
    Statement statement(db, add ? "INSERT OR IGNORE INTO team_members(team_id, player_id) VALUES (?, ?)" :
                                  "DELETE FROM team_members WHERE team_id=? AND player_id=?");
    statement.bind(1, team);
    statement.bind(2, player);
    statement.run();
}

void TournamentStore::archive(int id, bool archived) {
    Statement update(db_.get(), "UPDATE tournaments SET archived=? WHERE id=?");
    update.bind(1, archived);
    update.bind(2, id);
    update.run();
}

void TournamentStore::log(int tournament, const std::string& actor, const std::string& summary) {
    Statement insert(db_.get(), "INSERT INTO audit_log(tournament_id,actor,summary) VALUES (?,?,?)");
    if (tournament) insert.bind(1, tournament);
    else insert.bindNull(1);
    insert.bind(2, actor);
    insert.bind(3, summary);
    insert.run();
}

int TournamentStore::saveTournament(int id, const Tournament& tournament) {
    auto* db = db_.get();
    if (id == 0) {
        Statement insert(db, "INSERT INTO tournaments(name,kind,started,format,draw,group_count,best_of) "
                             "VALUES (?,?,?,?,?,?,?)");
        insert.bind(1, tournament.name());
        insert.bind(2, static_cast<int>(tournament.kind()));
        insert.bind(3, tournament.started());
        insert.bind(4, tournament.format() == Format::roundRobin ? 1 : 0);
        insert.bind(5, static_cast<int>(tournament.draw()));
        insert.bind(6, tournament.groupCount());
        insert.bind(7, tournament.bestOf());
        insert.run();
        id = static_cast<int>(sqlite3_last_insert_rowid(db));
    } else {
        Statement update(db, "UPDATE tournaments SET started=?, draw=? WHERE id=?");
        update.bind(1, tournament.started());
        update.bind(2, static_cast<int>(tournament.draw()));
        update.bind(3, id);
        update.run();
        Statement entries(db, "DELETE FROM tournament_entries WHERE tournament_id=?");
        entries.bind(1, id);
        entries.run();
        Statement scores(db, "DELETE FROM match_scores WHERE tournament_id=?");
        scores.bind(1, id);
        scores.run();
        Statement schedule(db, "DELETE FROM match_schedule WHERE tournament_id=?");
        schedule.bind(1, id);
        schedule.run();
        Statement games(db, "DELETE FROM match_games WHERE tournament_id=?");
        games.bind(1, id);
        games.run();
    }
    int position = 0;
    for (const auto& entry : tournament.participants()) {
        Statement insert(db, "INSERT INTO tournament_entries "
                             "(tournament_id,position,name,player_id,team_id,withdrawn) VALUES (?,?,?,?,?,?)");
        insert.bind(1, id);
        insert.bind(2, position++);
        insert.bind(3, entry.name);
        if (entry.kind == EntryKind::player) insert.bind(4, entry.catalogId);
        else insert.bindNull(4);
        if (entry.kind == EntryKind::team) insert.bind(5, entry.catalogId);
        else insert.bindNull(5);
        insert.bind(6, entry.withdrawn);
        insert.run();
    }
    for (const auto& round : tournament.rounds()) {
        for (const auto& match : round) {
            if (match.score) {
                Statement insert(db, "INSERT INTO match_scores VALUES (?,?,?,?,?)");
                insert.bind(1, id);
                insert.bind(2, match.id);
                insert.bind(3, match.score->first);
                insert.bind(4, match.score->second);
                insert.bind(5, match.technical);
                insert.run();
            }
            int gameNumber = 0;
            for (const auto& game : match.games) {
                Statement insert(db, "INSERT INTO match_games VALUES (?,?,?,?,?)");
                insert.bind(1, id);
                insert.bind(2, match.id);
                insert.bind(3, gameNumber++);
                insert.bind(4, game.first);
                insert.bind(5, game.second);
                insert.run();
            }
            if (!match.schedule.time.empty() || !match.schedule.venue.empty()) {
                Statement insert(db, "INSERT INTO match_schedule VALUES (?,?,?,?,?)");
                insert.bind(1, id);
                insert.bind(2, match.id);
                insert.bind(3, match.schedule.time);
                insert.bind(4, match.schedule.venue);
                insert.bind(5, match.schedule.minutes);
                insert.run();
            }
        }
    }
    return id;
}

} // namespace brackets
