#pragma once

#include "store.hpp"

namespace board {

std::string jsonString(const std::string& value);
std::string serialize(const brackets::State& state, int selected, bool spectators = false);

} // namespace board
