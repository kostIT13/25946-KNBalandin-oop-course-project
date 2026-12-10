#pragma once

#include "http.hpp"
#include "store.hpp"

namespace board {

bool previewRequest(const http::Form& form);
/// Return JSON describing which saved results a proposed edit would invalidate.
std::string previewResult(brackets::State& state, const http::Form& form);
/// Apply a form action inside the caller's transaction and return the selected tournament ID.
int applyChange(brackets::TournamentStore& store, brackets::State& state, const http::Form& form);

} // namespace board
