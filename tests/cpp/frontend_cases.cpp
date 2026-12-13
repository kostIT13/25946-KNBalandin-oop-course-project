#include "test_paths.hpp"
#include "test_support.hpp"

#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

namespace tests {
namespace {

using Json = nlohmann::json;

Json download(const char* method, Json args) {
    TestDirectory directory;
    const std::filesystem::path input = directory.path / "input.json";
    const std::filesystem::path output = directory.path / "output.json";
    writeJson(input, {{"method", method}, {"arguments", std::move(args)}});
    runProcess(std::filesystem::u8path(paths::node),
               {std::filesystem::u8path(paths::csvDriver), input, output});
    return readJson(output);
}

} // namespace

TEST(frontend, CsvEncodingAndEscaping) {
    const Json rows = Json::array({Json::array({"А;Б", "цитата \"тест\"", "=1+2", -3})});
    const Json result = download("downloadCsv", Json::array({"test.csv", rows}));
    EXPECT_EQ(result.at("download"), "test.csv");
    EXPECT_EQ(result.at("revoked"), "blob:test");
    EXPECT_EQ(result.at("attached"), false);
    EXPECT_EQ(result.at("bytes"), "\xEF\xBB\xBF\"А;Б\";\"цитата \"\"тест\"\"\";\"'=1+2\";\"-3\"\r\n");
}

TEST(frontend, CsvMatchDetails) {
    const Json technical = {{"id", 0}, {"group", 0}, {"first", 0}, {"second", 1}, {"winner", 0},
        {"score", {2, 0}}, {"technical", true}, {"time", "2030-10-10T12:00"},
        {"minutes", 45}, {"venue", "Площадка"}, {"games", Json::array()}};
    const Json series = {{"id", 1}, {"group", 0}, {"first", 0}, {"second", 1}, {"winner", 0},
        {"score", {2, 1}}, {"technical", false}, {"time", ""}, {"venue", ""},
        {"games", {{3, 1}, {1, 3}, {2, 1}}}};
    const Json tournament = {{"id", 8}, {"name", "Кубок"}, {"format", "groups"},
        {"participants", {"Первый", "Второй"}}, {"rounds", Json::array({Json::array({technical, series})})}};
    const Json result = download("exportMatches", Json::array({tournament}));
    EXPECT_EQ(result.at("download"), "tournament-8-matches.csv");
    const std::string csv = result.at("bytes").get<std::string>();
    EXPECT_NE(csv.find("\"Группа A\";\"1\";\"Первый\";\"Второй\";\"2\";\"0\";"
                       "\"Технический результат\";\"2030-10-10T12:00\";\"Площадка\";\"45\""),
              std::string::npos);
    EXPECT_NE(csv.find("\"3:1 / 1:3 / 2:1\""), std::string::npos);
}

} // namespace tests
