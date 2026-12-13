#include "tournament.hpp"

#include <algorithm>
#include <tuple>
#include <stdexcept>

namespace brackets {
namespace {

std::tuple<int, int, int> leagueRank(const Standing& row) {
    return {row.points(), row.scored - row.conceded, row.scored};
}

} // namespace

bool Tournament::finished() const {
    if (!started()) return false;
    if (format_ == Format::groups) return rounds_.size() > groupRounds_ && rounds_.back().front().score.has_value();
    if (format_ == Format::knockout) return rounds_.back().front().score.has_value();
    for (const std::vector<Match>& round : rounds_)
        for (const Match& match : round)
            if (!match.score) return false;
    return true;
}

int Tournament::champion() const {
    if (!finished()) return -1;
    if (format_ != Format::roundRobin) return rounds_.back().front().winner;
    const std::vector<Standing> table = standings();
    return table[1].place == 1 ? -1 : table.front().participant;
}

std::vector<Standing> Tournament::matchTotals(bool groupOnly) const {
    std::vector<Standing> table;
    for (std::size_t i = 0; i < participants_.size(); ++i)
        table.push_back({static_cast<int>(i)});
    for (const std::vector<Match>& round : rounds_) {
        for (const Match& match : round) {
            if (!match.score || (groupOnly && match.group < 0)) continue;
            Standing& first = table[match.first];
            Standing& second = table[match.second];
            ++first.played;
            ++second.played;
            first.scored += match.score->first;
            first.conceded += match.score->second;
            second.scored += match.score->second;
            second.conceded += match.score->first;
            if (match.score->first == match.score->second) {
                ++first.draws;
                ++second.draws;
            } else {
                Standing& winner = match.winner == match.first ? first : second;
                Standing& loser = match.winner == match.first ? second : first;
                ++winner.wins;
                ++loser.losses;
                if (match.group < 0 && format_ != Format::roundRobin)
                    loser.place = static_cast<int>(round.size()) + 1;
            }
        }
    }
    return table;
}

std::vector<Standing> Tournament::standings() const {
    std::vector<Standing> table = matchTotals();
    if (format_ != Format::roundRobin) {
        if (finished()) table[rounds_.back().front().winner].place = 1;
        if (format_ == Format::groups && rounds_.size() > groupRounds_) {
            const std::vector<int> seeds = qualifiers();
            for (Standing& item : table)
                if (std::find(seeds.begin(), seeds.end(), item.participant) == seeds.end())
                    item.place = groupCount_ * 2 + 1;
        }
        std::stable_sort(table.begin(), table.end(), [](const Standing& a, const Standing& b) {
            const int openPlace = 33;
            return (a.place ? a.place : openPlace) < (b.place ? b.place : openPlace);
        });
    } else if (started()) {
        std::stable_sort(table.begin(), table.end(), [](const Standing& a, const Standing& b) {
            return leagueRank(a) > leagueRank(b);
        });
        for (std::size_t i = 0; i < table.size(); ++i)
            table[i].place = i && leagueRank(table[i]) == leagueRank(table[i - 1]) ?
                table[i - 1].place : static_cast<int>(i + 1);
    }
    return table;
}

} 
