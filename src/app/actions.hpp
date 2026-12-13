#pragma once

#include "http.hpp"
#include "store.hpp"

namespace board {

bool previewRequest(const http::Form& form);
std::string previewResult(brackets::State& state, const http::Form& form);
int applyChange(brackets::TournamentStore& store, brackets::State& state, const http::Form& form);

} // namespace board
