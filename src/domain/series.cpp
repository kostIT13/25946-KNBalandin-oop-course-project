#include "tournament.hpp"

#include <stdexcept>
#include <utility>

namespace brackets {

std::optional<Score> Tournament::seriesScore(const std::vector<Score>& games) const {
    const int target = bestOf_ / 2 + 1;
    Score wins{};
    for (const Score& game : games) {
        if (wins.first == target || wins.second == target)
            throw std::invalid_argument("После победы в серии дополнительные игры не учитываются.");
        if (game.first < 0 || game.second < 0 || game.first > 999 || game.second > 999 || game.first == game.second)
            throw std::invalid_argument("Укажите счёт каждой сыгранной игры от 0 до 999 без ничьих.");
        if (game.first > game.second) ++wins.first;
        else ++wins.second;
    }
    if (wins.first == target || wins.second == target) return wins;
    return std::nullopt;
}

void Tournament::saveSeries(int matchId, std::vector<Score> games, const std::string& confirmation) {
    if (bestOf_ == 1 || match(matchId).group >= 0 || format_ == Format::roundRobin)
        throw std::invalid_argument("Серии доступны только в матчах на выбывание с таким регламентом.");
    const std::optional<Score> score = seriesScore(games);
    applyResult(matchId, score, std::move(games), false, confirmation);
}

void Tournament::restoreGames(int matchId, std::vector<Score> games) {
    const MatchPosition position = locate(matchId);
    rounds_[position.round][position.index].games = std::move(games);
}

} 
