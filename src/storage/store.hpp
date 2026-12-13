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

struct State {
    std::vector<Player> players;
    std::vector<Team> teams;
    std::vector<TournamentRecord> tournaments;
    std::vector<AuditEvent> events;
};

class TournamentStore {
public:
    TournamentStore(const std::filesystem::path& database, const std::filesystem::path& legacy, bool readOnly = false);

    void transact(bool write, const std::function<void()>& operation);
    State load(bool admin = true) const;
    Participant createEntry(EntryKind kind, std::string name);
    void changeRoster(int team, int player, bool add);
    int saveTournament(int id, const Tournament& tournament);
    void archive(int id, bool archived);
    void log(int tournament, const std::string& actor, const std::string& summary);

private:
    struct CloseDatabase {
        void operator()(sqlite3* db) const;
    };

    std::unique_ptr<sqlite3, CloseDatabase> db_;
};

} 
