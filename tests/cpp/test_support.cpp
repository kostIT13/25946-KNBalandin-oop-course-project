#include "test_support.hpp"

#include <cerrno>
#include <fstream>
#include <nlohmann/json.hpp>
#include <random>
#include <stdexcept>
#include <string>
#include <system_error>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <spawn.h>
#include <sys/wait.h>
extern char** environ;
#endif

namespace tests {
namespace fs = std::filesystem;

TestDirectory::TestDirectory() {
    std::random_device random;
    const fs::path root = fs::temp_directory_path();
    for (int attempt = 0; attempt < 8; ++attempt) {
        path = root / ("tournament-test-" + std::to_string(random()) + "-" + std::to_string(random()));
        if (fs::create_directory(path)) return;
    }
    throw std::runtime_error("Could not create an isolated test directory");
}

TestDirectory::~TestDirectory() {
    std::error_code ignored;
    fs::remove_all(path, ignored);
}

#ifdef _WIN32
namespace {

std::wstring quoteArgument(const std::wstring& argument) {
    std::wstring result = L"\"";
    std::size_t backslashes = 0;
    for (wchar_t character : argument) {
        if (character == L'\\') {
            ++backslashes;
            continue;
        }
        result.append(character == L'"' ? 2 * backslashes + 1 : backslashes, L'\\');
        result += character;
        backslashes = 0;
    }
    result.append(2 * backslashes, L'\\');
    return result + L'"';
}

} // namespace
#endif

void runProcess(const fs::path& executable, const std::vector<fs::path>& arguments) {
#ifdef _WIN32
    std::wstring command = quoteArgument(executable.native());
    for (const fs::path& argument : arguments) command += L" " + quoteArgument(argument.native());
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process{};
    if (!CreateProcessW(executable.c_str(), command.data(), nullptr, nullptr, FALSE, 0,
                        nullptr, nullptr, &startup, &process))
        throw std::system_error(GetLastError(), std::system_category(), "CreateProcessW");
    CloseHandle(process.hThread);
    const DWORD state = WaitForSingleObject(process.hProcess, INFINITE);
    DWORD status = 0;
    const bool finished = state == WAIT_OBJECT_0 && GetExitCodeProcess(process.hProcess, &status);
    const DWORD error = GetLastError();
    CloseHandle(process.hProcess);
    if (!finished) throw std::system_error(error, std::system_category(), "Waiting for test helper");
    const bool success = status == 0;
#else
    std::vector<std::string> strings{executable.native()};
    for (const fs::path& argument : arguments) strings.push_back(argument.native());
    std::vector<char*> argv;
    for (std::string& argument : strings) argv.push_back(argument.data());
    argv.push_back(nullptr);
    pid_t pid;
    const int launch = posix_spawn(&pid, executable.c_str(), nullptr, nullptr, argv.data(), environ);
    if (launch != 0) throw std::system_error(launch, std::generic_category(), "posix_spawn");
    int status;
    while (waitpid(pid, &status, 0) == -1) {
        if (errno != EINTR) throw std::system_error(errno, std::generic_category(), "waitpid");
    }
    const bool success = WIFEXITED(status) && WEXITSTATUS(status) == 0;
#endif
    if (!success) throw std::runtime_error("Test helper failed: " + executable.filename().u8string());
}

nlohmann::json readJson(const fs::path& file) {
    std::ifstream stream(file, std::ios::binary);
    if (!stream) throw std::runtime_error("Cannot read " + file.u8string());
    return nlohmann::json::parse(stream);
}

void writeJson(const fs::path& file, const nlohmann::json& data) {
    std::ofstream stream(file, std::ios::binary);
    stream << data.dump();
    stream.close();
    if (!stream) throw std::runtime_error("Cannot write " + file.u8string());
}

} // namespace tests
