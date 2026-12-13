#include "tournament.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <set>
#include <stdexcept>

namespace tests {

using namespace brackets;

namespace {

void addPlayers(Tournament& tournament, int count) {
    for (int i = 0; i < count; ++i)
        tournament.addParticipant({"Player " + std::to_string(i), EntryKind::player, i + 1});
}

} // namespace

TEST(domain, AdmissionAndReplacement) {
    Tournament cup("  Кубок  ", EntryKind::player);
    EXPECT_EQ(cup.name(), "Кубок");
    EXPECT_THROW(cup.addParticipant({"Team", EntryKind::team, 1}), std::invalid_argument);
    EXPECT_THROW(cup.addParticipant({"Bad\nname", EntryKind::player, 1}), std::invalid_argument);
    addPlayers(cup, 32);
    EXPECT_THROW(cup.addParticipant({"Extra", EntryKind::player, 33}), std::invalid_argument);
    EXPECT_THROW(cup.replaceParticipant("Player 1", {"Player 2", EntryKind::player, 3}), std::invalid_argument);
    ASSERT_EQ(cup.participants().size(), 32U);
    EXPECT_EQ(cup.participants()[1].name, "Player 1");
    cup.replaceParticipant("Player 1", {"New", EntryKind::player, 33});
    EXPECT_EQ(cup.participants()[1].catalogId, 33);
    cup.start();
    EXPECT_THROW(cup.removeParticipant("New"), std::invalid_argument);
    cup.withdrawParticipant("New");
    ASSERT_TRUE(cup.participants()[1].withdrawn);
}

TEST(domain, KnockoutBracketsAndByes) {
    for (const Draw draw : {Draw::ordered, Draw::seeded}) {
        for (int count = 2; count <= 32; ++count) {
            SCOPED_TRACE(::testing::Message() << "entries=" << count << ", draw=" << static_cast<int>(draw));
            Tournament cup("Cup", EntryKind::player);
            addPlayers(cup, count);
            cup.start(draw);
            const std::vector<std::vector<Match>>& rounds = cup.rounds();
            if (draw == Draw::seeded && count > 2) {
                const std::vector<Match>& first = rounds.front();
                ASSERT_TRUE(first.front().first == 0);
                const std::vector<Match>::const_iterator second = std::find_if(first.begin() + first.size() / 2, first.end(),
                    [](const Match& match) { return match.first == 1 || match.second == 1; });
                ASSERT_TRUE(second != first.end());
            }
            int played = 0;
            for (const std::vector<Match>& round : rounds) {
                for (const Match& match : round) {
                    if (match.winner >= 0) continue;
                    ASSERT_TRUE(match.first >= 0 && match.second >= 0);
                    cup.recordScore(match.id, {2, 0});
                    ++played;
                }
            }
            EXPECT_EQ(played, count - 1);
            ASSERT_TRUE(cup.finished() && cup.champion() >= 0);
            EXPECT_EQ(cup.standings().front().place, 1);
        }
    }
}

TEST(domain, CorrectionRequiresCurrentConfirmation) {
    Tournament cup("Cup");
    addPlayers(cup, 4);
    cup.start();
    EXPECT_THROW(cup.recordScore(0, {1, 1}), std::invalid_argument);
    cup.recordScore(0, {2, 0});
    cup.recordScore(1, {0, 3});
    cup.scheduleMatch(2, {"2032-02-29T11:00", "Arena", 40});
    const std::string old = cup.resultImpact(0, Score{0, 2}).first;
    cup.recordScore(2, {3, 0});
    EXPECT_THROW(cup.correctScore(0, {0, 2}, old), std::invalid_argument);
    ASSERT_TRUE(cup.finished() && cup.champion() == 0);
    cup.correctScore(0, {4, 0}, cup.resultImpact(0, Score{4, 0}).first);
    ASSERT_TRUE(cup.match(2).score && cup.match(2).score->first == 3);
    const std::pair<std::string, std::vector<int>> impact = cup.resultImpact(0, Score{0, 2});
    EXPECT_EQ(impact.second, std::vector<int>{2});
    cup.correctScore(0, {0, 2}, impact.first);
    ASSERT_TRUE(!cup.finished());
    ASSERT_TRUE(!cup.match(2).score && cup.match(2).first == 1 && cup.match(2).second == 3);
    EXPECT_EQ(cup.match(2).schedule.venue, "Arena");
}

TEST(domain, LeaguePairsAndStandings) {
    for (const int count : {3, 32}) {
        SCOPED_TRACE(::testing::Message() << "entries=" << count);
        Tournament league("League", EntryKind::player, Format::roundRobin);
        addPlayers(league, count);
        league.start(Draw::random);
        std::set<std::pair<int, int>> pairs;
        std::set<int> ids;
        for (const std::vector<Match>& round : league.rounds()) {
            std::set<int> players;
            for (const Match& match : round) {
                ASSERT_TRUE(players.insert(match.first).second && players.insert(match.second).second);
                ASSERT_TRUE(pairs.insert(std::minmax(match.first, match.second)).second);
                ASSERT_TRUE(ids.insert(match.id).second);
                league.recordScore(match.id, {1, 1});
            }
        }
        EXPECT_EQ(pairs.size(), static_cast<std::size_t>(count * (count - 1) / 2));
        ASSERT_TRUE(league.finished() && league.champion() == -1);
        for (const Standing& row : league.standings())
            ASSERT_TRUE(row.place == 1 && row.points() == count - 1);
    }
    Tournament league("Tie-break", EntryKind::player, Format::roundRobin);
    addPlayers(league, 3);
    league.start();
    for (int id = 0; id < 3; ++id) {
        const Match& match = league.match(id);
        const int difference = 4 - match.first;
        const bool firstWins = (match.first + 1) % 3 == match.second;
        league.recordScore(id, firstWins ? Score{difference, 0} : Score{0, difference});
    }
    const std::vector<Standing> table = league.standings();
    ASSERT_TRUE(table[0].points() == 3 && table[1].points() == 3 && table[2].points() == 3);
    ASSERT_TRUE(table[0].scored - table[0].conceded > table[1].scored - table[1].conceded);
}

TEST(domain, GroupsReseedPlayoffs) {
    Tournament incomplete("Incomplete groups", EntryKind::player, Format::groups, 4);
    addPlayers(incomplete, 7);
    EXPECT_THROW(incomplete.start(Draw::random), std::invalid_argument);
    EXPECT_FALSE(incomplete.started());
    EXPECT_EQ(incomplete.draw(), Draw::ordered);
    for (std::size_t i = 0; i < incomplete.participants().size(); ++i)
        EXPECT_EQ(incomplete.participants()[i].name, "Player " + std::to_string(i));

    Tournament cup("Groups", EntryKind::player, Format::groups, 2);
    addPlayers(cup, 6);
    cup.start();
    ASSERT_TRUE(cup.groupStandings(0).size() == 3 && cup.groupStandings(1).size() == 3);
    std::vector<int> fixtures;
    for (const std::vector<Match>& round : cup.rounds())
        for (const Match& match : round) fixtures.push_back(match.id);
    ASSERT_EQ(fixtures.size(), 6U);
    int decisive = -1;
    for (const int id : fixtures) {
        const Match match = cup.match(id);
        if (std::minmax(match.first, match.second) == std::minmax(0, 2)) decisive = id;
        cup.recordScore(id, match.first < match.second ? Score{2, 0} : Score{0, 2});
    }
    ASSERT_TRUE(decisive >= 0 && cup.rounds().size() == cup.groupRounds() + 2);
    ASSERT_TRUE(cup.match(6).first == 0 && cup.match(6).second == 3);
    cup.recordScore(6, {2, 1});
    cup.recordScore(7, {3, 0});
    cup.recordScore(8, {0, 1});
    cup.scheduleMatch(8, {"2032-04-04T15:00", "Main hall", 75});
    const Score newScore = cup.match(decisive).first == 2 ? Score{4, 0} : Score{0, 4};
    const std::pair<std::string, std::vector<int>> impact = cup.resultImpact(decisive, newScore);
    EXPECT_EQ(impact.second.size(), 3U);
    cup.correctScore(decisive, newScore, impact.first);
    ASSERT_TRUE(cup.match(6).first == 2 && cup.match(6).second == 3);
    ASSERT_TRUE(!cup.match(6).score && !cup.match(8).score);
    EXPECT_EQ(cup.match(8).schedule.minutes, 75);
}

TEST(domain, SeriesAndForfeits) {
    for (const int bestOf : {3, 5}) {
        Tournament cup("Series", EntryKind::player, Format::knockout, 2, bestOf);
        addPlayers(cup, 2);
        cup.start();
        EXPECT_THROW(cup.recordScore(0, {2, 0}), std::invalid_argument);
        EXPECT_THROW(cup.saveSeries(0, {{2, 2}}, ""), std::invalid_argument);
        cup.saveSeries(0, {{5, 3}}, "");
        ASSERT_TRUE(!cup.finished() && cup.match(0).games.size() == 1);
        const int wins = bestOf / 2 + 1;
        const Score technical = cup.forfeitScore(cup.match(0), 1);
        cup.forfeit(0, 1, cup.resultImpact(0, technical).first);
        ASSERT_TRUE(cup.finished() && cup.champion() == 1);
        ASSERT_TRUE(cup.match(0).technical && cup.match(0).games.empty());
        ASSERT_TRUE(cup.match(0).score->second == wins);
        const std::vector<Score> games(wins, {2, 0});
        cup.saveSeries(0, games, cup.resultImpact(0, Score{wins, 0}).first);
        ASSERT_TRUE(cup.champion() == 0 && !cup.match(0).technical);
        std::vector<Score> tooMany = games;
        tooMany.push_back({2, 0});
        EXPECT_THROW(cup.saveSeries(0, tooMany, ""), std::invalid_argument);
    }
}

TEST(domain, ScheduleValidation) {
    Tournament cup("Schedule");
    addPlayers(cup, 3);
    cup.start();
    EXPECT_THROW(cup.scheduleMatch(0, {"2032-02-29T10:00", "Hall", 60}), std::invalid_argument);
    EXPECT_THROW(cup.scheduleMatch(1, {"2031-02-29T10:00", "Hall", 60}), std::invalid_argument);
    EXPECT_THROW(cup.scheduleMatch(1, {"2032-02-29T24:00", "Hall", 60}), std::invalid_argument);
    EXPECT_THROW(cup.scheduleMatch(1, {"2032-02-29T10:00", "Hall", 0}), std::invalid_argument);
    cup.scheduleMatch(1, {"2032-02-29T10:00", "  Hall  ", 60});
    ASSERT_TRUE(cup.match(1).schedule.venue == "Hall");
    cup.scheduleMatch(1, {"", "", 60});
    ASSERT_TRUE(cup.match(1).schedule.time.empty() && cup.match(1).schedule.venue.empty());
}

} // namespace tests
