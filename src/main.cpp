#include "http.hpp"
#include "tournament.hpp"

#include <charconv>
#include <fstream>
#include <iostream>
#include <iterator>
#include <sstream>
#include <stdexcept>
#include <utility>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

namespace {

namespace fs = std::filesystem;
using brackets::Tournament;

int number(const std::string& value) {
    int result = 0;
    const auto parsed = std::from_chars(value.data(), value.data() + value.size(), result);
    if (parsed.ec != std::errc{} || parsed.ptr != value.data() + value.size())
        throw std::invalid_argument("Введите целое число.");
    return result;
}

std::string field(const http::Form& form, const std::string& key) {
    const auto found = form.find(key);
    if (found == form.end()) throw std::invalid_argument("Заполните все поля.");
    return found->second;
}

std::string jsonString(const std::string& value) {
    std::string result = "\"";
    for (unsigned char ch : value) {
        if (ch == '"' || ch == '\\') {
            result += '\\';
            result += static_cast<char>(ch);
        } else if (ch < 32) {
            constexpr char digits[] = "0123456789abcdef";
            result += "\\u00";
            result += digits[ch >> 4];
            result += digits[ch & 15];
        } else {
            result += static_cast<char>(ch);
        }
    }
    result += '"';
    return result;
}

std::string serialize(const std::vector<Tournament>& tournaments, int selected) {
    std::ostringstream json;
    json << "{\"selected\":" << selected << ",\"tournaments\":[";
    for (std::size_t i = 0; i < tournaments.size(); ++i) {
        if (i > 0) json << ',';
        const auto& tournament = tournaments[i];
        json << "{\"name\":" << jsonString(tournament.name())
             << ",\"champion\":" << tournament.champion() << ",\"participants\":[";
        const auto& players = tournament.participants();
        for (std::size_t j = 0; j < players.size(); ++j) {
            if (j > 0) json << ',';
            json << jsonString(players[j].name);
        }
        json << "],\"rounds\":[";
        const auto& rounds = tournament.rounds();
        for (std::size_t j = 0; j < rounds.size(); ++j) {
            if (j > 0) json << ',';
            json << '[';
            for (std::size_t k = 0; k < rounds[j].size(); ++k) {
                if (k > 0) json << ',';
                const auto& match = rounds[j][k];
                json << "{\"id\":" << match.id << ",\"first\":" << match.first
                     << ",\"second\":" << match.second << ",\"winner\":" << match.winner
                     << ",\"score\":";
                if (match.score) json << '[' << match.score->first << ',' << match.score->second << ']';
                else json << "null";
                json << '}';
            }
            json << ']';
        }
        json << "]}";
    }
    json << "]}";
    return json.str();
}

class Application {
public:
    Application(fs::path web, fs::path data)
        : web_(std::move(web)), store_(std::move(data)), tournaments_(store_.load()) {}

    http::Response handle(const http::Request& request) {
        static const std::string json = "application/json; charset=utf-8";
        if (request.method == "GET") {
            if (request.path == "/api/tournaments") return {200, json, serialize(tournaments_, 0)};
            if (request.path == "/") return asset("index.html", "text/html");
            if (request.path == "/styles.css") return asset("styles.css", "text/css");
            if (request.path == "/app.js") return asset("app.js", "text/javascript");
        }
        if (request.method == "POST" && request.path == "/api/tournaments") {
            try {
                auto next = tournaments_;
                const int selected = change(next, http::readForm(request.body));
                store_.save(next);
                tournaments_ = std::move(next);
                return {200, json, serialize(tournaments_, selected)};
            } catch (const std::invalid_argument& error) {
                return {400, json, "{\"error\":" + jsonString(error.what()) + "}"};
            }
        }
        return {404, "text/plain; charset=utf-8", "Страница не найдена."};
    }

private:
    static int change(std::vector<Tournament>& tournaments, const http::Form& form) {
        const auto action = field(form, "action");
        if (action == "create") {
            if (tournaments.size() >= 100) throw std::invalid_argument("Достигнут лимит турниров.");
            tournaments.emplace_back(field(form, "name"));
            return static_cast<int>(tournaments.size() - 1);
        }
        const int id = number(field(form, "id"));
        if (id < 0 || static_cast<std::size_t>(id) >= tournaments.size())
            throw std::invalid_argument("Турнир не найден.");
        auto& tournament = tournaments[id];
        if (action == "add") tournament.addParticipant(field(form, "name"));
        else if (action == "remove") tournament.removeParticipant(field(form, "name"));
        else if (action == "start") tournament.start();
        else if (action == "score")
            tournament.recordScore(number(field(form, "match")),
                {number(field(form, "first")), number(field(form, "second"))});
        else throw std::invalid_argument("Неизвестное действие.");
        return id;
    }

    http::Response asset(const char* name, const std::string& type) const {
        std::ifstream input(web_ / name, std::ios::binary);
        if (!input) throw std::runtime_error(std::string("Missing web asset: ") + name);
        return {200, type + "; charset=utf-8",
                std::string(std::istreambuf_iterator<char>(input), {})};
    }

    fs::path web_;
    brackets::TournamentStore store_;
    std::vector<Tournament> tournaments_;
};

fs::path webDirectory([[maybe_unused]] const char* executable) {
#ifdef _WIN32
    std::wstring path(32768, L'\0');
    const auto count = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
    if (count == 0 || count == path.size()) throw std::runtime_error("Cannot locate executable");
    path.resize(count);
    return fs::path(path).parent_path() / "web";
#else
    return fs::absolute(executable).parent_path() / "web";
#endif
}

} // namespace

int main(int argc, char** argv) {
    try {
        const int port = argc > 1 ? number(argv[1]) : 8080;
        if (port < 1024 || port > 65535 || argc > 3)
            throw std::invalid_argument("Usage: tournament_server [port 1024-65535] [data-file]");
        Application app(webDirectory(argv[0]), argc > 2 ? fs::u8path(argv[2]) : fs::path("tournaments.txt"));
        http::serve(static_cast<unsigned short>(port),
                    [&](const http::Request& request) { return app.handle(request); });
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
