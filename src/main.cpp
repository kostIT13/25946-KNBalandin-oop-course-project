#include "application.hpp"
#include <charconv>
#include <iostream>
#include <stdexcept>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

namespace {

namespace fs = std::filesystem;

int number(const std::string& value) {
    int result = 0;
    const std::from_chars_result parsed = std::from_chars(value.data(), value.data() + value.size(), result);
    if (parsed.ec != std::errc{} || parsed.ptr != value.data() + value.size())
        throw std::invalid_argument("Введите целое число.");
    return result;
}

fs::path webDirectory([[maybe_unused]] const fs::path& executable) {
#ifdef _WIN32
    std::wstring path(32768, L'\0');
    const DWORD count = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
    if (count == 0 || count == path.size()) throw std::runtime_error("Cannot locate executable");
    path.resize(count);
    return fs::path(path).parent_path() / "web";
#else
    return fs::absolute(executable).parent_path() / "web";
#endif
}

} 

#ifdef _WIN32
int wmain(int argc, wchar_t** argv) {
#else
int main(int argc, char** argv) {
#endif
    try {
        const int port = argc > 1 ? number(fs::path(argv[1]).u8string()) : 8080;
        const bool spectators = argc == 4 && fs::path(argv[3]) == "--spectators";
        if (port < 1024 || port > 65535 || (argc > 3 && !spectators))
            throw std::invalid_argument("Usage: tournament_server [port 1024-65535] [database-file] [--spectators]");
        fs::path database = argc > 2 ? fs::path(argv[2]) : fs::path("tournaments.sqlite3");
        fs::path legacy = database;
        if (database.extension() == ".txt") database.replace_extension(".sqlite3");
        else legacy.replace_extension(".txt");
        board::run(webDirectory(argv[0]), database, legacy, static_cast<unsigned short>(port), spectators);
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
