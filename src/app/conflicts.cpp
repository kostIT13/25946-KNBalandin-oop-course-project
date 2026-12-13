#include "conflicts.hpp"

#include <cstdint>

namespace board {
namespace {

std::int64_t minutesAt(const std::string& time) {
    const int year = std::stoi(time.substr(0, 4));
    const int month = std::stoi(time.substr(5, 2));
    const int before[] = {0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334};
    const std::int64_t previous = static_cast<std::int64_t>(year - 1);
    std::int64_t days = previous * 365 + previous / 4 - previous / 100 + previous / 400;
    days += before[month - 1] + std::stoi(time.substr(8, 2)) - 1;
    if (month > 2 && year % 4 == 0 && (year % 100 != 0 || year % 400 == 0)) ++days;
    return days * 1440 + std::stoi(time.substr(11, 2)) * 60 + std::stoi(time.substr(14, 2));
}

std::string venueKey(const std::string& name) {
    std::string result;
    for (std::size_t i = 0; i < name.size(); ++i) {
        const unsigned char first = static_cast<unsigned char>(name[i]);
        const int second = i + 1 < name.size() ? static_cast<unsigned char>(name[i + 1]) : 0;
        if (first == 0xD0 && second >= 0x90 && second <= 0xAF) {
            result += second < 0xA0 ? "\xD0" : "\xD1";
            result += static_cast<char>(second < 0xA0 ? second + 0x20 : second - 0x20);
            ++i;
        } else if (first == 0xD0 && second == 0x81) {
            result += "\xD1\x91";
            ++i;
        } else {
            result += static_cast<char>(first >= 'A' && first <= 'Z' ? first + ('a' - 'A') : first);
        }
    }
    return result;
}

} 

std::vector<std::string> scheduleConflicts(const brackets::State& state,
    const brackets::TournamentRecord& source, int matchId) {
    const brackets::Match& match = source.tournament.match(matchId);
    if (match.schedule.time.empty()) return {};
    const std::int64_t start = minutesAt(match.schedule.time);
    const std::string venue = venueKey(match.schedule.venue);
    std::vector<std::string> conflicts;
    for (const brackets::TournamentRecord& tournament : state.tournaments) {
        if (tournament.archived) continue;
        for (const std::vector<brackets::Match>& round : tournament.tournament.rounds()) {
            for (const brackets::Match& other : round) {
                if ((source.id == tournament.id && match.id == other.id) || other.schedule.time.empty()) continue;
                const std::int64_t otherStart = minutesAt(other.schedule.time);
                if (start + match.schedule.minutes <= otherStart || otherStart + other.schedule.minutes <= start) continue;
                const bool sameVenue = !venue.empty() && venue == venueKey(other.schedule.venue);
                std::string shared;
                for (int first : {match.first, match.second}) {
                    if (first < 0) continue;
                    const brackets::Participant& entry = source.tournament.participants()[first];
                    for (int second : {other.first, other.second}) {
                        if (second < 0) continue;
                        const brackets::Participant& competing = tournament.tournament.participants()[second];
                        if ((source.id == tournament.id && first == second) ||
                            (entry.catalogId && entry.kind == competing.kind && entry.catalogId == competing.catalogId))
                            shared = entry.name;
                    }
                }
                if (sameVenue || !shared.empty()) {
                    const std::string cause = shared.empty() ? "занята площадка " + match.schedule.venue : "занят участник " + shared;
                    conflicts.push_back(tournament.tournament.name() + ", матч " + std::to_string(other.id + 1) + " — " + cause);
                    if (conflicts.size() == 5) return conflicts;
                }
            }
        }
    }
    return conflicts;
}

} 
