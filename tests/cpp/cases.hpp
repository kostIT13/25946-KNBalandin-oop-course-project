#pragma once

#include "tournament.hpp"

#include <stdexcept>
#include <string>

namespace tests {

inline void check(bool passed, const char* expression, const char* file, int line) {
    if (!passed)
        throw std::runtime_error(std::string(file) + ":" + std::to_string(line) + ": " + expression);
}

template <typename Operation>
void rejects(Operation operation) {
    try {
        operation();
    } catch (const std::invalid_argument&) {
        return;
    }
    throw std::runtime_error("Expected std::invalid_argument");
}

inline void addPlayers(brackets::Tournament& tournament, int count) {
    for (int i = 0; i < count; ++i)
        tournament.addParticipant({"Player " + std::to_string(i), brackets::EntryKind::player, i + 1});
}

void admissionAndReplacement();
void knockoutBracketsAndByes();
void correctionRequiresCurrentConfirmation();
void leaguePairsAndStandings();
void groupsReseedPlayoffs();
void seriesAndForfeits();
void scheduleValidation();
void rollback();
void restartAndReadOnly();
void importTextOnce();

} // namespace tests

#define CHECK(expression) tests::check(static_cast<bool>(expression), #expression, __FILE__, __LINE__)
