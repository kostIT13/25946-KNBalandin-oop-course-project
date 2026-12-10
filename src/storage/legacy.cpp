#include "tournament.hpp"

#include <fstream>
#include <iomanip>
#include <stdexcept>
#include <utility>

namespace brackets {

std::vector<Tournament> loadLegacy(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary);
    std::string version;
    int total = 0;
    if (!(input >> version >> total) || version != "BRACKETS1" || total < 0 || total > 100)
        throw std::runtime_error("Cannot read tournament data file");
    std::vector<Tournament> tournaments;
    for (int i = 0; i < total; ++i) {
        std::string title;
        int size = 0, started = 0, scores = 0;
        if (!(input >> std::quoted(title) >> size >> started >> scores) ||
            size < 0 || size > 32 || started < 0 || started > 1 || scores < 0 || scores > 31)
            throw std::runtime_error("Invalid tournament data");
        auto& tournament = tournaments.emplace_back(std::move(title));
        for (int j = 0; j < size; ++j) {
            std::string name;
            if (!(input >> std::quoted(name))) throw std::runtime_error("Invalid participant data");
            tournament.addParticipant({std::move(name)});
        }
        if (started) tournament.start();
        for (int j = 0; j < scores; ++j) {
            int id = 0;
            Score score{};
            if (!(input >> id >> score.first >> score.second))
                throw std::runtime_error("Invalid match data");
            tournament.recordScore(id, score);
        }
    }
    input >> std::ws;
    if (!input.eof()) throw std::runtime_error("Unexpected trailing tournament data");
    return tournaments;
}

} // namespace brackets
