#include "application.hpp"
#include "actions.hpp"
#include "json.hpp"
#include "store.hpp"
#include <fstream>
#include <iterator>
#include <mutex>
#include <stdexcept>
#include <utility>

namespace board {
namespace {

namespace fs = std::filesystem;

const char* assetType(const std::string& path, bool spectators) {
    if (path == "/css/base.css" || path == "/css/operations.css") return "text/css";
    if (path == "/js/shared/dom.js" || path == "/js/viewer.js") return "text/javascript";
    if (spectators || path.compare(0, 4, "/js/") != 0 ||
        path.size() < 7 || path.compare(path.size() - 3, 3, ".js") != 0) return nullptr;
    for (std::size_t i = 4; i + 3 < path.size(); ++i) {
        const char ch = path[i];
        if (!(ch >= 'a' && ch <= 'z') && ch != '-' && ch != '/') return nullptr;
    }
    return "text/javascript";
}

class Application {
public:
    Application(fs::path web, const fs::path& data, const fs::path& legacy, bool spectators)
        : web_(std::move(web)), store_(data, legacy, spectators), spectators_(spectators) {}

    http::Response handle(const http::Request& request) {
        static const std::string json = "application/json; charset=utf-8";
        if (request.method == "GET") {
            if (request.path == "/api/spectator" || (!spectators_ && request.path == "/api/tournaments")) {
                std::lock_guard<std::mutex> lock(storeMutex_);
                const bool admin = request.path == "/api/tournaments";
                std::string body;
                store_.transact(false, [&] {
                    const brackets::State state = store_.load(admin);
                    int selected = 0;
                    for (const brackets::TournamentRecord& tournament : state.tournaments)
                        if (!tournament.archived) { selected = tournament.id; break; }
                    body = serialize(state, selected, !admin);
                });
                return {200, json, std::move(body)};
            }
            if (request.path == "/spectator" || (spectators_ && request.path == "/"))
                return asset("spectator.html", "text/html");
            if (request.path == "/") return asset("index.html", "text/html");
            if (const char* type = assetType(request.path, spectators_))
                return asset(request.path.substr(1), type);
        }
        if (!spectators_ && request.method == "POST" && request.path == "/api/tournaments") {
            try {
                const http::Form form = http::readForm(request.body);
                std::string body;
                const bool preview = previewRequest(form);
                std::lock_guard<std::mutex> lock(storeMutex_);
                store_.transact(!preview, [&] {
                    brackets::State state = store_.load();
                    if (preview) body = previewResult(state, form);
                    else {
                        const int selected = applyChange(store_, state, form);
                        body = serialize(store_.load(), selected);
                    }
                });
                return {200, json, std::move(body)};
            } catch (const std::invalid_argument& error) {
                return {400, json, "{\"error\":" + jsonString(error.what()) + "}"};
            }
        }
        return {404, "text/plain; charset=utf-8", "Страница не найдена."};
    }

private:
    http::Response asset(const std::string& name, const std::string& type) const {
        std::ifstream input(web_ / name, std::ios::binary);
        if (!input) return {404, "text/plain; charset=utf-8", "Файл не найден."};
        return {200, type + "; charset=utf-8",
                std::string(std::istreambuf_iterator<char>(input), {})};
    }

    fs::path web_;
    brackets::TournamentStore store_;
    bool spectators_;
    std::mutex storeMutex_;
};

} // namespace

void run(const fs::path& web, const fs::path& database, const fs::path& legacy, unsigned short port, bool spectators) {
    Application app(web, database, legacy, spectators);
    http::serve(port, spectators, [&](const http::Request& request) { return app.handle(request); });
}

} // namespace board
