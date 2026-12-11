#pragma once

#include <filesystem>
#include <nlohmann/json_fwd.hpp>
#include <vector>

namespace tests {

class TestDirectory {
public:
    TestDirectory();
    ~TestDirectory();
    TestDirectory(const TestDirectory&) = delete;
    TestDirectory& operator=(const TestDirectory&) = delete;

    std::filesystem::path path;
};

void runProcess(const std::filesystem::path& executable,
                const std::vector<std::filesystem::path>& arguments);
nlohmann::json readJson(const std::filesystem::path& file);
void writeJson(const std::filesystem::path& file, const nlohmann::json& data);

} // namespace tests
