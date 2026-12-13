#include "tournament.hpp"

#include <utility>
#include <stdexcept>

namespace brackets {
namespace {

std::string resultSignature(const Match& item) {
    std::string value = std::to_string(item.id) + ":" + std::to_string(item.first) + ":" +
                        std::to_string(item.second);
    if (item.score) value += ":" + std::to_string(item.score->first) + ":" + std::to_string(item.score->second);
    if (item.technical) value += ":T";
    for (const Score& game : item.games)
        value += ":" + std::to_string(game.first) + "/" + std::to_string(game.second);
    return value;
}

} // namespace

void Tournament::validateScore(const Match& match, Score score) const {
    if (score.first < 0 || score.second < 0 || score.first > 999 || score.second > 999)
        throw std::invalid_argument("Введите счёт от 0 до 999.");
    if (format_ != Format::roundRobin && match.group < 0 && score.first == score.second)
        throw std::invalid_argument("Ничья невозможна. Укажите итоговый счёт.");
    if (match.first < 0 || match.second < 0)
        throw std::invalid_argument("Счёт для этого матча сейчас недоступен.");
}

Tournament::MatchPosition Tournament::locate(int matchId) const {
    for (std::size_t round = 0; round < rounds_.size(); ++round) {
        for (std::size_t i = 0; i < rounds_[round].size(); ++i) {
            if (rounds_[round][i].id == matchId) return {round, i};
        }
    }
    throw std::invalid_argument("Матч не найден.");
}

const Match& Tournament::match(int id) const {
    const MatchPosition position = locate(id);
    return rounds_[position.round][position.index];
}

void Tournament::restoreScore(int matchId, Score score, bool technical) {
    const MatchPosition location = locate(matchId);
    const std::size_t round = location.round, index = location.index;
    Match& match = rounds_[round][index];
    validateScore(match, score);
    if (match.score) throw std::invalid_argument("Счёт уже внесён. Откройте редактирование.");
    match.score = score;
    match.technical = technical;
    const int winner = score.first == score.second ? -1 : score.first > score.second ? match.first : match.second;
    advance(round, index, winner);
    if (round < groupRounds_) buildPlayoff();
}

void Tournament::recordScore(int matchId, Score score) {
    if (bestOf_ > 1 && match(matchId).group < 0)
        throw std::invalid_argument("Введите результаты отдельных игр серии.");
    restoreScore(matchId, score, false);
}

void Tournament::correctScore(int matchId, Score score, const std::string& confirmation) {
    const Match& current = match(matchId);
    if (!current.score) throw std::invalid_argument("У матча пока нет результата.");
    if (bestOf_ > 1 && current.group < 0)
        throw std::invalid_argument("Введите результаты отдельных игр серии.");
    applyResult(matchId, score, {}, false, confirmation);
}

std::pair<std::string, std::vector<int>> Tournament::resultImpact(int matchId, std::optional<Score> score) const {
    const MatchPosition location = locate(matchId);
    const std::size_t round = location.round, index = location.index;
    const Match& current = rounds_[round][index];
    if (score) validateScore(current, *score);
    const int winner = !score || score->first == score->second ? -1 :
        score->first > score->second ? current.first : current.second;
    std::string token;
    if (current.score || !current.games.empty()) token = resultSignature(current);
    std::vector<int> affected;
    if (round < groupRounds_ && rounds_.size() > groupRounds_) {
        Tournament changed = *this;
        Match& next = changed.rounds_[round][index];
        next.score = score;
        next.winner = winner;
        if (qualifiers() != changed.qualifiers())
            for (std::size_t r = groupRounds_; r < rounds_.size(); ++r)
                for (const Match& item : rounds_[r]) affected.push_back(item.id);
    } else if (format_ != Format::roundRobin && round >= groupRounds_ && current.winner != winner) {
        std::size_t position = index;
        for (std::size_t next = round + 1; next < rounds_.size(); ++next) {
            position /= 2;
            affected.push_back(rounds_[next][position].id);
        }
    }
    for (int id : affected) {
        const Match& item = match(id);
        if (item.score || !item.games.empty()) token += "," + resultSignature(item);
    }
    return {std::move(token), std::move(affected)};
}

void Tournament::applyResult(int matchId, std::optional<Score> score, std::vector<Score> games,
                             bool technical, const std::string& confirmation) {
    const MatchPosition location = locate(matchId);
    const std::size_t round = location.round, index = location.index;
    Match& current = rounds_[round][index];
    if (current.first < 0 || current.second < 0)
        throw std::invalid_argument("Сначала определите обоих участников матча.");
    const int winner = !score || score->first == score->second ? -1 :
        score->first > score->second ? current.first : current.second;
    const std::pair<std::string, std::vector<int>> impact = resultImpact(matchId, score);
    const std::vector<int>& affected = impact.second;
    if (impact.first != confirmation)
        throw std::invalid_argument("Сетка изменилась. Обновите страницу и проверьте результаты.");
    current.score = score;
    current.games = std::move(games);
    current.technical = technical;
    if (round < groupRounds_) {
        current.winner = winner;
        std::vector<std::pair<int, Schedule>> schedules;
        if (!affected.empty()) {
            for (int id : affected) schedules.emplace_back(id, match(id).schedule);
            rounds_.resize(groupRounds_);
        }
        buildPlayoff();
        if (rounds_.size() > groupRounds_) {
            for (std::pair<int, Schedule>& fixture : schedules)
                scheduleMatch(fixture.first, std::move(fixture.second));
        }
    } else {
        std::size_t position = index;
        for (std::size_t next = round + 1; next <= round + affected.size(); ++next) {
            Match& dependent = rounds_[next][position / 2];
            if (position % 2 == 0) dependent.first = -1;
            else dependent.second = -1;
            dependent.score.reset();
            dependent.games.clear();
            dependent.technical = false;
            dependent.winner = -1;
            position /= 2;
        }
        advance(round, index, winner);
    }
}

Score Tournament::forfeitScore(const Match& current, int winner) const {
    if (winner != current.first && winner != current.second)
        throw std::invalid_argument("Выберите победителя матча.");
    const int wins = current.group >= 0 ? 1 : bestOf_ / 2 + 1;
    return winner == current.first ? Score{wins, 0} : Score{0, wins};
}

void Tournament::forfeit(int matchId, int winner, const std::string& confirmation) {
    applyResult(matchId, forfeitScore(match(matchId), winner), {}, true, confirmation);
}

} 
