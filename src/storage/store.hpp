#pragma once

#include "tournament.hpp"

#include <functional>
#include <memory>

struct sqlite3;

namespace brackets {

struct Player {
    int id;
    std::string name;
};

struct Team {
    int id;
    std::string name;
    std::vector<int> members;
};

/// Database identity and archive state paired with a reconstructed tournament.
struct TournamentRecord {
    int id;
    Tournament tournament;
    bool archived = false;
};

struct AuditEvent {
    int tournament;
    std::string time;
    std::string actor;
    std::string summary;
};

/// Snapshot consumed by the application layer and serialized for the web interface.
struct State {
    std::vector<Player> players;
    std::vector<Team> teams;
    std::vector<TournamentRecord> tournaments;
    std::vector<AuditEvent> events;
};

/** Owns one SQLite connection and persists tournament state and directory records. */
class TournamentStore {
public:
    /// Open the database, upgrading or importing organizer databases when required.
    TournamentStore(const std::filesystem::path& database, const std::filesystem::path& legacy, bool readOnly = false);

    /// Run an operation in a transaction and roll it back if the operation throws.
    void transact(bool write, const std::function<void()>& operation);
    /// Load organizer state or a spectator projection filtered to active tournaments.
    State load(bool admin = true) const;
    Participant createEntry(EntryKind kind, std::string name);
    void changeRoster(int team, int player, bool add);
    /// Insert a tournament when id is zero, or replace its persisted state within the caller's transaction.
    int saveTournament(int id, const Tournament& tournament);
    void archive(int id, bool archived);
    void log(int tournament, const std::string& actor, const std::string& summary);

private:
    struct CloseDatabase {
        void operator()(sqlite3* db) const;
    };

    std::unique_ptr<sqlite3, CloseDatabase> db_;
};

} // namespace brackets
