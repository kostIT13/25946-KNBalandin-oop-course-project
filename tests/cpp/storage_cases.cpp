#include "cases.hpp"
#include "store.hpp"

#include <filesystem>
#include <fstream>
#include <random>

namespace tests {
namespace {

namespace fs = std::filesystem;
using namespace brackets;

class TestDirectory {
public:
    TestDirectory() {
        std::random_device random;
        const auto root = fs::temp_directory_path();
        for (int attempt = 0; attempt < 8; ++attempt) {
            path = root / ("tournament-test-" + std::to_string(random()) + "-" + std::to_string(random()));
            if (fs::create_directory(path)) return;
        }
        throw std::runtime_error("Could not create an isolated SQLite test directory");
    }

    ~TestDirectory() {
        std::error_code ignored;
        fs::remove_all(path, ignored);
    }

    TestDirectory(const TestDirectory&) = delete;
    TestDirectory& operator=(const TestDirectory&) = delete;

    fs::path path;
};

} // namespace

void rollback() {
    TestDirectory directory;
    TournamentStore store(directory.path / "rollback.sqlite3", directory.path / "missing.txt");
    rejects([&] {
        store.transact(true, [&] {
            store.createEntry(EntryKind::player, "Player");
            store.log(0, "Tester", "This change must be rolled back");
            store.createEntry(EntryKind::player, "Player");
        });
    });
    store.transact(false, [&] {
        const auto state = store.load();
        CHECK(state.players.empty() && state.events.empty());
    });
    store.transact(true, [&] { store.createEntry(EntryKind::player, "Player"); });
    store.transact(false, [&] { CHECK(store.load().players.size() == 1); });
}

void restartAndReadOnly() {
    TestDirectory directory;
    const auto database = directory.path / "restart.sqlite3";
    const auto legacy = directory.path / "missing.txt";
    int id = 0;
    int teamId = 0;
    int playerId = 0;
    {
        TournamentStore store(database, legacy);
        store.transact(true, [&] {
            const auto captain = store.createEntry(EntryKind::player, "Captain");
            const auto first = store.createEntry(EntryKind::team, "Alpha");
            const auto second = store.createEntry(EntryKind::team, "Beta");
            playerId = captain.catalogId;
            teamId = first.catalogId;
            store.changeRoster(teamId, playerId, true);
            Tournament tournament("Final series", EntryKind::team, Format::knockout, 2, 3);
            tournament.addParticipant(first);
            tournament.addParticipant(second);
            tournament.start();
            tournament.scheduleMatch(0, {"2032-04-04T15:00", "Main hall", 75});
            tournament.saveSeries(0, {{3, 0}, {1, 0}}, "");
            id = store.saveTournament(0, tournament);
            store.archive(id, true);
            store.log(id, "Tester", "Archived");
        });
    }
    TournamentStore store(database, legacy);
    store.transact(false, [&] {
        const auto state = store.load();
        CHECK(state.tournaments.size() == 2 && state.tournaments.back().id == id);
        const auto& record = state.tournaments.back();
        CHECK(record.archived && record.tournament.champion() == 0);
        CHECK(record.tournament.match(0).games.size() == 2);
        CHECK(record.tournament.match(0).schedule.minutes == 75);
        CHECK(state.teams.back().id != teamId);
        CHECK(state.teams[state.teams.size() - 2].members == std::vector<int>{playerId});
        CHECK(state.events.size() == 1 && state.events.front().actor == "Tester");
    });
    TournamentStore viewer(database, legacy, true);
    viewer.transact(false, [&] {
        const auto state = viewer.load(false);
        CHECK(state.tournaments.size() == 1);
        CHECK(state.players.empty() && state.teams.empty() && state.events.empty());
    });
    bool denied = false;
    try {
        viewer.transact(true, [&] { viewer.archive(id, false); });
    } catch (const std::runtime_error&) {
        denied = true;
    }
    CHECK(denied);
}

void importTextOnce() {
    TestDirectory directory;
    const auto legacy = directory.path / "legacy.txt";
    const auto database = directory.path / "legacy.sqlite3";
    {
        std::ofstream file(legacy, std::ios::binary);
        file << "BRACKETS1 1\n\"Старый кубок\" 2 1 1\n\"Север\"\n\"Юг\"\n0 0 2\n";
        CHECK(file);
    }
    {
        TournamentStore store(database, legacy);
        store.transact(false, [&] {
            const auto state = store.load();
            CHECK(state.tournaments.size() == 1);
            const auto& tournament = state.tournaments.front().tournament;
            CHECK(tournament.name() == "Старый кубок" && tournament.champion() == 1);
        });
    }
    {
        std::ofstream file(legacy, std::ios::binary);
        file << "A legacy file that cannot be imported again";
    }
    TournamentStore store(database, legacy);
    store.transact(false, [&] {
        const auto state = store.load();
        CHECK(state.tournaments.size() == 1);
        CHECK(state.tournaments.front().tournament.champion() == 1);
    });
}

} // namespace tests
