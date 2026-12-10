#include "tournament.hpp"

#include <utility>
#include <stdexcept>

namespace brackets {

void Tournament::scheduleMatch(int matchId, Schedule schedule) {
    const auto [round, index] = locate(matchId);
    auto& match = rounds_[round][index];
    if (match.winner >= 0 && !match.score)
        throw std::invalid_argument("Проход без игры не требует расписания.");
    if (schedule.minutes < 1 || schedule.minutes > 1440)
        throw std::invalid_argument("Укажите длительность от 1 до 1440 минут.");
    if (!schedule.time.empty()) {
        const auto invalid = [] { throw std::invalid_argument("Введите корректные дату и время."); };
        const auto& time = schedule.time;
        if (time.size() != 16 || time[4] != '-' || time[7] != '-' || time[10] != 'T' || time[13] != ':')
            invalid();
        const auto digits = [&](std::size_t start, std::size_t count) {
            int value = 0;
            for (auto i = start; i < start + count; ++i) {
                if (time[i] < '0' || time[i] > '9') invalid();
                value = value * 10 + time[i] - '0';
            }
            return value;
        };
        const int year = digits(0, 4), month = digits(5, 2), day = digits(8, 2);
        const bool leap = year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
        const int days[] = {31, leap ? 29 : 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
        if (year == 0 || month < 1 || month > 12 || day < 1 || day > days[month - 1] ||
            digits(11, 2) > 23 || digits(14, 2) > 59) invalid();
    }
    if (schedule.venue.find_first_not_of(" \t") == std::string::npos) schedule.venue.clear();
    else schedule.venue = checkedName(std::move(schedule.venue), 70);
    match.schedule = std::move(schedule);
}

} // namespace brackets
