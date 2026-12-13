#pragma once

#include <filesystem>

namespace board {

void run(const std::filesystem::path& web, const std::filesystem::path& database, const std::filesystem::path& legacy, unsigned short port, bool spectators);

} // namespace board
