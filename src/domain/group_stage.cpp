#include "tournament.hpp"

#include <algorithm>
#include <tuple>

namespace brackets {
namespace {

std::tuple<int, int, int, int> groupRank(const Standing& item) {
    return {item.points(), item.scored - item.conceded, item.scored, -item.participant};
}

} // namespace

int Tournament::groupFor(int participant) const {
    const int group = participant % groupCount_;
    return draw_ == Draw::seeded && (participant / groupCount_) % 2 != 0 ? groupCount_ - 1 - group : group;
}

void Tournament::buildGroups() {
    std::vector<std::vector<int>> groups(groupCount_);
    for (int i = 0; i < static_cast<int>(participants_.size()); ++i)
        groups[groupFor(i)].push_back(i);
    int id = 0;
    for (int group = 0; group < groupCount_; ++group) addLeagueRounds(std::move(groups[group]), group, id);
    groupRounds_ = rounds_.size();
}

std::vector<Standing> Tournament::groupStandings(int group) const {
    if (group < 0 || group >= groupCount_ || !started()) return {};
    std::vector<Standing> table = matchTotals(true);
    table.erase(std::remove_if(table.begin(), table.end(),
        [&](const Standing& item) { return groupFor(item.participant) != group; }), table.end());
    std::sort(table.begin(), table.end(), [](const Standing& a, const Standing& b) { return groupRank(a) > groupRank(b); });
    for (std::size_t i = 0; i < table.size(); ++i) table[i].place = static_cast<int>(i + 1);
    return table;
}

std::vector<int> Tournament::qualifiers() const {
    std::vector<int> seeds;
    for (std::size_t round = 0; round < groupRounds_; ++round)
        for (const Match& match : rounds_[round])
            if (!match.score) return seeds;
    std::vector<std::vector<Standing>> tables;
    for (int group = 0; group < groupCount_; ++group) tables.push_back(groupStandings(group));
    for (int half = 0; half < 2; ++half) {
        for (int group = half; group < groupCount_; group += 2) {
            seeds.push_back(tables[group][0].participant);
            seeds.push_back(tables[group ^ 1][1].participant);
        }
    }
    return seeds;
}

void Tournament::buildPlayoff() {
    if (rounds_.size() != groupRounds_) return;
    const std::vector<int> seeds = qualifiers();
    if (seeds.empty()) return;
    int id = rounds_.back().back().id + 1;
    for (std::size_t count = seeds.size() / 2; count > 0; count /= 2) {
        std::vector<Match>& round = rounds_.emplace_back();
        for (std::size_t i = 0; i < count; ++i) {
            if (rounds_.size() == groupRounds_ + 1) round.emplace_back(id++, seeds[i * 2], seeds[i * 2 + 1]);
            else round.emplace_back(id++);
        }
    }
}

} 
