#include "tournament.hpp"

#include <algorithm>
#include <fstream>
#include <iomanip>
#include <stdexcept>
#include <utility>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif

namespace brackets {
namespace {

std::string checkedName(std::string name, std::size_t limit) {
    const auto first = name.find_first_not_of(" \t");
    if (first == std::string::npos) throw std::invalid_argument("Введите название или имя.");
    name = name.substr(first, name.find_last_not_of(" \t") - first + 1);
    std::size_t length = 0;
    for (std::size_t i = 0; i < name.size();) {
        const auto lead = static_cast<unsigned char>(name[i++]);
        unsigned value = lead;
        int extra = 0;
        if (lead >= 0xC2 && lead <= 0xDF) { value &= 0x1F; extra = 1; }
        else if (lead >= 0xE0 && lead <= 0xEF) { value &= 0x0F; extra = 2; }
        else if (lead >= 0xF0 && lead <= 0xF4) { value &= 0x07; extra = 3; }
        else if (lead >= 0x80) throw std::invalid_argument("Имя должно быть в кодировке UTF-8.");
        const unsigned minimum[] = {0, 0x80, 0x800, 0x10000};
        for (int j = 0; j < extra; ++j) {
            if (i == name.size() || (static_cast<unsigned char>(name[i]) & 0xC0) != 0x80)
                throw std::invalid_argument("Имя должно быть в кодировке UTF-8.");
            value = (value << 6) | (static_cast<unsigned char>(name[i++]) & 0x3F);
        }
        if (value < minimum[extra] || value > 0x10FFFF || (value >= 0xD800 && value <= 0xDFFF))
            throw std::invalid_argument("Имя должно быть в кодировке UTF-8.");
        if (value < 32 || (value >= 127 && value <= 159))
            throw std::invalid_argument("Удалите управляющие символы из имени.");
        ++length;
    }
    if (length > limit) throw std::invalid_argument("Слишком длинное название или имя.");
    return name;
}

std::vector<Tournament> demo() {
    Tournament cup("Кубок выходного дня");
    for (const char* name : {"Орион", "Север", "Вектор", "Импульс",
                             "Ракета", "Горизонт", "Феникс", "Атлас"})
        cup.addParticipant(name);
    cup.start();
    cup.recordScore(0, {3, 1});
    cup.recordScore(1, {0, 2});
    return {std::move(cup)};
}

} // namespace

Tournament::Tournament(std::string name) : name_(checkedName(std::move(name), 60)) {}

void Tournament::addParticipant(std::string name) {
    if (started()) throw std::invalid_argument("Турнир уже начался.");
    if (participants_.size() == 32) throw std::invalid_argument("Максимум 32 участника.");
    name = checkedName(std::move(name), 40);
    if (std::any_of(participants_.begin(), participants_.end(),
                    [&](const Participant& player) { return player.name == name; }))
        throw std::invalid_argument("Участник с таким именем уже есть.");
    participants_.push_back({std::move(name)});
}

void Tournament::removeParticipant(const std::string& name) {
    if (started()) throw std::invalid_argument("Турнир уже начался.");
    const auto player = std::find_if(participants_.begin(), participants_.end(),
        [&](const Participant& participant) { return participant.name == name; });
    if (player == participants_.end()) throw std::invalid_argument("Участник не найден.");
    participants_.erase(player);
}

void Tournament::start() {
    if (started()) throw std::invalid_argument("Турнир уже начался.");
    if (participants_.size() < 2) throw std::invalid_argument("Нужно минимум два участника.");
    std::size_t slots = 2;
    while (slots < participants_.size()) slots *= 2;
    int id = 0;
    for (std::size_t matches = slots / 2; matches > 0; matches /= 2) {
        auto& round = rounds_.emplace_back();
        for (std::size_t i = 0; i < matches; ++i)
            round.push_back({id++, -1, -1, -1, std::nullopt});
    }
    const auto byes = slots - participants_.size();
    int participant = 0;
    for (std::size_t i = 0; i < rounds_.front().size(); ++i) {
        auto& match = rounds_.front()[i];
        match.first = participant++;
        if (i < byes) advance(0, i, match.first);
        else match.second = participant++;
    }
}

void Tournament::advance(std::size_t round, std::size_t match, int winner) {
    rounds_[round][match].winner = winner;
    if (round + 1 == rounds_.size()) return;
    auto& next = rounds_[round + 1][match / 2];
    if (match % 2 == 0) next.first = winner;
    else next.second = winner;
}

void Tournament::recordScore(int matchId, Score score) {
    if (score.first < 0 || score.second < 0 || score.first > 999 || score.second > 999)
        throw std::invalid_argument("Введите счёт от 0 до 999.");
    if (score.first == score.second)
        throw std::invalid_argument("Ничья невозможна. Укажите итоговый счёт.");
    for (std::size_t round = 0; round < rounds_.size(); ++round) {
        for (std::size_t i = 0; i < rounds_[round].size(); ++i) {
            auto& match = rounds_[round][i];
            if (match.id != matchId) continue;
            if (match.winner >= 0 || match.first < 0 || match.second < 0)
                throw std::invalid_argument("Счёт для этого матча сейчас недоступен.");
            match.score = score;
            advance(round, i, score.first > score.second ? match.first : match.second);
            return;
        }
    }
    throw std::invalid_argument("Матч не найден.");
}

TournamentStore::TournamentStore(std::filesystem::path path) : path_(std::move(path)) {}

std::vector<Tournament> TournamentStore::load() const {
    if (!std::filesystem::exists(path_)) return demo();
    std::ifstream input(path_, std::ios::binary);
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
            tournament.addParticipant(std::move(name));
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

void TournamentStore::save(const std::vector<Tournament>& tournaments) const {
    auto temporary = path_;
    temporary += ".tmp";
    {
        std::ofstream output(temporary, std::ios::binary | std::ios::trunc);
        output << "BRACKETS1 " << tournaments.size() << '\n';
        for (const auto& tournament : tournaments) {
            int scores = 0;
            for (const auto& round : tournament.rounds())
                for (const auto& match : round) scores += match.score.has_value();
            output << std::quoted(tournament.name()) << ' ' << tournament.participants().size()
                   << ' ' << tournament.started() << ' ' << scores << '\n';
            for (const auto& player : tournament.participants())
                output << std::quoted(player.name) << '\n';
            for (const auto& round : tournament.rounds())
                for (const auto& match : round)
                    if (match.score)
                        output << match.id << ' ' << match.score->first << ' ' << match.score->second << '\n';
        }
        output.close();
        if (!output) throw std::runtime_error("Cannot write tournament data file");
    }
#ifdef _WIN32
    if (!MoveFileExW(temporary.c_str(), path_.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
        throw std::runtime_error("Cannot replace tournament data file");
#else
    std::filesystem::rename(temporary, path_);
#endif
}

} // namespace brackets
