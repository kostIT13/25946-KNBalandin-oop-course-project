#pragma once

#include "store.hpp"

namespace board {

std::vector<std::string> scheduleConflicts(const brackets::State& state,
    const brackets::TournamentRecord& source, int matchId);

} // namespace board
