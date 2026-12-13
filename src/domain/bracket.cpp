#include "tournament.hpp"

#include <algorithm>
#include <numeric>
#include <random>
#include <utility>
#include <stdexcept>

namespace brackets {

void Tournament::start(Draw draw) {
    prepareBracket(draw, draw == Draw::random);
}

void Tournament::restoreBracket(Draw draw) {
    prepareBracket(draw, false);
}

void Tournament::prepareBracket(Draw draw, bool redraw) {
    if (started()) throw std::invalid_argument("Турнир уже начался.");
    if (participants_.size() < 2) throw std::invalid_argument("Нужно минимум два участника.");
    if (draw == Draw::seeded && format_ == Format::roundRobin)
        throw std::invalid_argument("Посев доступен для турнира на выбывание.");
    if (format_ == Format::groups && participants_.size() < static_cast<std::size_t>(groupCount_ * 2))
        throw std::invalid_argument("В каждой группе должно быть хотя бы два участника.");
    if (redraw) {
        std::mt19937 engine(std::random_device{}());
        std::shuffle(participants_.begin(), participants_.end(), engine);
    }
    draw_ = draw;
    if (format_ == Format::roundRobin) buildRoundRobin();
    else if (format_ == Format::groups) buildGroups();
    else buildKnockout();
}

void Tournament::buildKnockout() {
    std::size_t slots = 2;
    while (slots < participants_.size()) slots *= 2;
    int id = 0;
    for (std::size_t matches = slots / 2; matches > 0; matches /= 2) {
        std::vector<Match>& round = rounds_.emplace_back();
        for (std::size_t i = 0; i < matches; ++i)
            round.emplace_back(id++);
    }
    if (draw_ == Draw::seeded) {
        std::vector<std::size_t> seeds{0, 1};
        for (std::size_t size = 4; size <= slots; size *= 2) {
            std::vector<std::size_t> order;
            for (const std::size_t seed : seeds) {
                order.push_back(seed);
                order.push_back(size - 1 - seed);
            }
            seeds = std::move(order);
        }
        for (std::size_t i = 0; i < rounds_.front().size(); ++i) {
            Match& match = rounds_.front()[i];
            match.first = static_cast<int>(seeds[2 * i]);
            if (seeds[2 * i + 1] < participants_.size()) match.second = static_cast<int>(seeds[2 * i + 1]);
            else advance(0, i, match.first);
        }
        return;
    }
    const std::size_t byes = slots - participants_.size();
    int participant = 0;
    for (std::size_t i = 0; i < rounds_.front().size(); ++i) {
        Match& match = rounds_.front()[i];
        match.first = participant++;
        if (i < byes) advance(0, i, match.first);
        else match.second = participant++;
    }
}

void Tournament::buildRoundRobin() {
    std::vector<int> positions(participants_.size());
    std::iota(positions.begin(), positions.end(), 0);
    int id = 0;
    addLeagueRounds(std::move(positions), -1, id);
}

void Tournament::addLeagueRounds(std::vector<int> positions, int group, int& id) {
    if (positions.size() % 2 != 0) positions.push_back(-1);
    for (std::size_t i = 1; i < positions.size(); ++i) {
        std::vector<Match>& round = rounds_.emplace_back();
        for (std::size_t j = 0; j < positions.size() / 2; ++j) {
            const int first = positions[j], second = positions[positions.size() - 1 - j];
            if (first >= 0 && second >= 0)
                round.emplace_back(id++, first, second, group);
        }
        std::rotate(positions.begin() + 1, positions.end() - 1, positions.end());
    }
}

void Tournament::advance(std::size_t round, std::size_t match, int winner) {
    rounds_[round][match].winner = winner;
    if (format_ == Format::roundRobin || round < groupRounds_ || round + 1 == rounds_.size()) return;
    Match& next = rounds_[round + 1][match / 2];
    if (match % 2 == 0) next.first = winner;
    else next.second = winner;
}

} 
