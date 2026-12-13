#include "test_paths.hpp"
#include "test_support.hpp"

#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

namespace tests {
namespace {

namespace fs = std::filesystem;
using Json = nlohmann::json;

Json get(const char* name, const char* route) {
    return {{"name", name}, {"route", route}};
}

Json post(const char* name, Json form) {
    return {{"name", name}, {"route", "/api/tournaments"}, {"form", std::move(form)}};
}

Json reference(const char* name, const char* key) {
    return {{"from", name}, {"key", key}};
}

Json session(std::vector<Json> requests, bool spectators = false) {
    return {{"spectators", spectators}, {"requests", std::move(requests)}};
}

Json capture(std::vector<Json> sessions, const char* initial = "empty",
             bool inspectDatabase = false) {
    TestDirectory directory;
    const std::filesystem::path input = directory.path / "scenario.json";
    const std::filesystem::path output = directory.path / "responses.json";
    writeJson(input, {{"sessions", std::move(sessions)}, {"initial", initial},
                      {"inspect_database", inspectDatabase}});
    runProcess(fs::u8path(paths::python),
               {"-B", fs::u8path(paths::httpDriver), fs::u8path(paths::server), input, output});
    return readJson(output);
}

const Json& response(const Json& capture, const char* name, int expectedStatus = 200) {
    const Json& result = capture.at(name);
    EXPECT_EQ(result.at("status"), expectedStatus) << name << ": " << result.at("body");
    return result.at("body");
}

} // namespace

TEST(http, OrganizerWorkflow) {
    const Json records = capture({
        session({
            get("index", "/"), get("script", "/js/app.js"), get("css", "/css/base.css"),
            post("playerA", {{"action", "create_player"}, {"name", "Альфа"}}),
            post("playerB", {{"action", "create_player"}, {"name", "Бета"}}),
            post("team", {{"action", "create_team"}, {"name", "Новая команда"}}),
            post("roster", {{"action", "roster_add"}, {"team", 1}, {"player", 1}}),
            post("replaced", {{"action", "roster_replace"}, {"team", 1}, {"player", 1}, {"replacement", 2}}),
            post("draft", {{"action", "create"}, {"name", "Тестовый кубок"}, {"best_of", 3}}),
            post("entryA", {{"action", "enroll"}, {"id", 1}, {"kind", "player"}, {"entry", 1}}),
            post("entryB", {{"action", "enroll"}, {"id", 1}, {"kind", "player"}, {"entry", 2}}),
            post("start", {{"action", "start"}, {"id", 1}}),
            post("plainScore", {{"action", "score"}, {"id", 1}, {"match", 0}, {"first", 2}, {"second", 0}}),
            post("firstGame", {{"action", "series"}, {"id", 1}, {"match", 0}, {"games", "4:1"}}),
            post("preview", {{"action", "preview_result"}, {"intent", "series"}, {"id", 1},
                             {"match", 0}, {"games", "4:1,2:0"}}),
            post("completed", {{"action", "series"}, {"id", 1}, {"match", 0}, {"games", "4:1,2:0"},
                               {"confirmation", reference("preview", "confirmation")}, {"actor", "Анна"}}),
            post("archive", {{"action", "archive"}, {"id", 1}}),
            post("copy", {{"action", "copy"}, {"id", 1}, {"name", "Копия"}}),
        }),
        session({get("restart", "/api/tournaments")})
    });
    EXPECT_NE(response(records, "index").get<std::string>().find("/js/app.js"), std::string::npos);
    for (const char* name : {"script", "css", "playerA", "playerB", "team", "roster", "draft", "entryA",
                             "entryB", "start", "firstGame", "preview", "archive"}) response(records, name);
    response(records, "plainScore", 400);
    const Json& team = response(records, "replaced").at("teams").at(0);
    EXPECT_EQ(team.at("members"), Json::array({2}));
    const Json& completed = response(records, "completed");
    const Json& tournament = completed.at("tournaments").at(0);
    EXPECT_EQ(tournament.at("finished"), true);
    EXPECT_EQ(tournament.at("rounds").at(0).at(0).at("games"), Json({{4, 1}, {2, 0}}));
    EXPECT_EQ(completed.at("events").at(0).at("actor"), "Анна");
    const Json& copyResult = response(records, "copy");
    const Json& copy = copyResult.at("tournaments").at(1);
    EXPECT_EQ(copy.at("id"), copyResult.at("selected"));
    EXPECT_EQ(copy.at("participants"), Json::array({"Альфа", "Бета"}));
    EXPECT_EQ(copy.at("bestOf"), 3);
    EXPECT_TRUE(copy.at("rounds").empty());
    const Json& original = response(records, "restart").at("tournaments").at(0);
    EXPECT_EQ(original.at("archived"), true);
    EXPECT_EQ(original.at("finished"), true);
}

TEST(http, ConflictingSchedule) {
    const Json records = capture({
        session({
            post("create", {{"action", "create"}, {"name", "League"}, {"format", "round_robin"}}),
            post("addA", {{"action", "add"}, {"id", 1}, {"name", "Первый"}}),
            post("addB", {{"action", "add"}, {"id", 1}, {"name", "Второй"}}),
            post("addC", {{"action", "add"}, {"id", 1}, {"name", "Третий"}}),
            post("start", {{"action", "start"}, {"id", 1}}),
            post("assigned", {{"action", "schedule"}, {"id", 1}, {"match", 0}, {"venue", "Зал"},
                              {"time", "2035-09-10T12:00"}, {"minutes", 45}}),
            post("overlap", {{"action", "schedule"}, {"id", 1}, {"match", 1}, {"venue", "Другой зал"},
                             {"time", "2035-09-10T12:30"}, {"minutes", 45}}),
            post("override", {{"action", "schedule"}, {"id", 1}, {"match", 1}, {"venue", "Другой зал"},
                              {"time", "2035-09-10T12:30"}, {"minutes", 45},
                              {"override", reference("overlap", "error")}}),
            post("adjacent", {{"action", "schedule"}, {"id", 1}, {"match", 1}, {"venue", "ЗАЛ"},
                              {"time", "2035-09-10T12:45"}, {"minutes", 45}}),
        })
    });
    for (const char* name : {"create", "addA", "addB", "addC", "start", "assigned", "override", "adjacent"})
        response(records, name);
    EXPECT_NE(response(records, "overlap", 400).at("error").get<std::string>().find("занят участник"),
              std::string::npos);
}

TEST(http, SpectatorRoutes) {
    const Json records = capture({
        session({get("organizer", "/"), post("player", {{"action", "create_player"}, {"name", "Справочная запись"}})}),
        session({get("viewer", "/"), get("script", "/js/viewer.js"), get("deniedRead", "/api/tournaments"),
                 post("deniedWrite", {{"action", "create"}}), get("public", "/api/spectator")}, true)
    }, "demo");
    EXPECT_NE(response(records, "organizer").get<std::string>().find("/js/app.js"), std::string::npos);
    response(records, "player");
    EXPECT_NE(response(records, "viewer").get<std::string>().find("Страница зрителя"), std::string::npos);
    response(records, "script");
    response(records, "deniedRead", 404);
    response(records, "deniedWrite", 405);
    const Json& state = response(records, "public");
    EXPECT_FALSE(state.at("tournaments").empty());
    EXPECT_TRUE(state.at("players").empty());
    EXPECT_TRUE(state.at("events").empty());
}

TEST(http, MigrationFromV2) {
    const Json records = capture({session({get("snapshot", "/api/tournaments")})}, "v2", true);
    const Json& tournaments = response(records, "snapshot").at("tournaments");
    ASSERT_EQ(tournaments.size(), 1);
    const Json& tournament = tournaments.at(0);
    EXPECT_EQ(tournament.at("name"), "Старый финал");
    EXPECT_EQ(tournament.at("champion"), 1);
    const Json& match = tournament.at("rounds").at(0).at(0);
    EXPECT_EQ(match.at("minutes"), 60);
    EXPECT_EQ(match.at("venue"), "Старый зал");
    const Json& database = records.at("database");
    EXPECT_EQ(database.at("version"), 3);
    EXPECT_EQ(database.at("integrity"), "ok");
    EXPECT_TRUE(database.at("foreign_keys").empty());
}

} // namespace tests
