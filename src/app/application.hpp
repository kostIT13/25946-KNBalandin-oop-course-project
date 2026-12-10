#pragma once

#include <filesystem>

namespace board {

/// Start the blocking HTTP listener in organizer or read-only spectator mode.
void run(const std::filesystem::path& web, const std::filesystem::path& database,
         const std::filesystem::path& legacy, unsigned short port, bool spectators);

} // namespace board
