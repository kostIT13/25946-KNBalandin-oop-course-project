#include "store.hpp"
#include "test_support.hpp"

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>

namespace tests {
namespace {

namespace fs = std::filesystem;
using namespace brackets;

} // namespace

TEST(storage, Rollback) {
    TestDirectory directory;
    TournamentStore store(directory.path / "rollback.sqlite3", directory.path / "missing.txt");
    EXPECT_THROW(store.transact(true, [&] {
        store.createEntry(EntryKind::player, "Player");
        store.log(0, "Tester", "This change must be rolled back");
        store.createEntry(EntryKind::player, "Player");
    }), std::invalid_argument);
    store.transact(false, [&] {
        const State state = store.load();
        ASSERT_TRUE(state.players.empty() && state.events.empty());
    });
    store.transact(true, [&] { store.createEntry(EntryKind::player, "Player"); });
    store.transact(false, [&] { ASSERT_TRUE(store.load().players.size() == 1); });
}

TEST(storage, RestartAndReadOnly) {
    TestDirectory directory;
    const std::filesystem::path database = directory.path / "restart.sqlite3";
    const std::filesystem::path legacy = directory.path / "missing.txt";
    int id = 0;
    int teamId = 0;
    int playerId = 0;
    {
        TournamentStore store(database, legacy);
        store.transact(true, [&] {
            const Participant captain = store.createEntry(EntryKind::player, "Captain");
            const Participant first = store.createEntry(EntryKind::team, "Alpha");
            const Participant second = store.createEntry(EntryKind::team, "Beta");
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
        const State state = store.load();
        ASSERT_TRUE(state.tournaments.size() == 2 && state.tournaments.back().id == id);
        const TournamentRecord& record = state.tournaments.back();
        ASSERT_TRUE(record.archived && record.tournament.champion() == 0);
        ASSERT_TRUE(record.tournament.match(0).games.size() == 2);
        ASSERT_TRUE(record.tournament.match(0).schedule.minutes == 75);
        ASSERT_TRUE(state.teams.back().id != teamId);
        ASSERT_TRUE(state.teams[state.teams.size() - 2].members == std::vector<int>{playerId});
        ASSERT_TRUE(state.events.size() == 1 && state.events.front().actor == "Tester");
    });
    TournamentStore viewer(database, legacy, true);
    viewer.transact(false, [&] {
        const State state = viewer.load(false);
        ASSERT_TRUE(state.tournaments.size() == 1);
        ASSERT_TRUE(state.players.empty() && state.teams.empty() && state.events.empty());
    });
    EXPECT_THROW(viewer.transact(true, [&] { viewer.archive(id, false); }), std::runtime_error);
}

TEST(storage, ImportTextOnce) {
    TestDirectory directory;
    const std::filesystem::path legacy = directory.path / "legacy.txt";
    const std::filesystem::path database = directory.path / "legacy.sqlite3";
    {
        std::ofstream file(legacy, std::ios::binary);
        file << "BRACKETS1 1\n\"Старый кубок\" 2 1 1\n\"Север\"\n\"Юг\"\n0 0 2\n";
        ASSERT_TRUE(file);
    }
    {
        TournamentStore store(database, legacy);
        store.transact(false, [&] {
            const State state = store.load();
            ASSERT_TRUE(state.tournaments.size() == 1);
            const Tournament& tournament = state.tournaments.front().tournament;
            ASSERT_TRUE(tournament.name() == "Старый кубок" && tournament.champion() == 1);
        });
    }
    {
        std::ofstream file(legacy, std::ios::binary);
        file << "A legacy file that cannot be imported again";
    }
    TournamentStore store(database, legacy);
    store.transact(false, [&] {
        const State state = store.load();
        ASSERT_TRUE(state.tournaments.size() == 1);
        ASSERT_TRUE(state.tournaments.front().tournament.champion() == 1);
    });
}

} // namespace tests
