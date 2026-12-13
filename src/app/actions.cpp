#include "actions.hpp"
#include "conflicts.hpp"
#include "json.hpp"
#include <algorithm>
#include <charconv>
#include <sstream>
#include <stdexcept>

namespace board {
namespace {

using namespace brackets;

int number(const std::string& value) {
    int result = 0;
    const std::from_chars_result parsed = std::from_chars(value.data(), value.data() + value.size(), result);
    if (parsed.ec != std::errc{} || parsed.ptr != value.data() + value.size())
        throw std::invalid_argument("Введите целое число.");
    return result;
}

std::string optional(const http::Form& form, const char* key, const char* fallback = "") {
    const http::Form::const_iterator found = form.find(key);
    return found == form.end() ? fallback : found->second;
}

std::string field(const http::Form& form, const char* key) {
    const http::Form::const_iterator found = form.find(key);
    if (found == form.end()) throw std::invalid_argument("Заполните все поля.");
    return found->second;
}

template <typename Record>
Record& findById(std::vector<Record>& records, int id, const char* message) {
    const typename std::vector<Record>::iterator found =
        std::find_if(records.begin(), records.end(), [&](const Record& item) { return item.id == id; });
    if (found == records.end()) throw std::invalid_argument(message);
    return *found;
}

TournamentRecord& tournamentFor(State& state, const http::Form& form) {
    return findById(state.tournaments, number(field(form, "id")), "Турнир не найден.");
}

EntryKind entryKind(const std::string& value) {
    if (value == "player") return EntryKind::player;
    if (value == "team") return EntryKind::team;
    throw std::invalid_argument("Выберите тип участника.");
}

Format tournamentFormat(const std::string& value) {
    if (value == "knockout") return Format::knockout;
    if (value == "round_robin") return Format::roundRobin;
    if (value == "groups") return Format::groups;
    throw std::invalid_argument("Выберите схему турнира.");
}

Draw tournamentDraw(const std::string& value) {
    if (value == "ordered") return Draw::ordered;
    if (value == "random") return Draw::random;
    if (value == "seeded") return Draw::seeded;
    throw std::invalid_argument("Выберите способ распределения участников.");
}

Participant entryFor(State& state, const http::Form& form) {
    const EntryKind kind = entryKind(field(form, "kind"));
    const int entry = number(field(form, "entry"));
    if (kind == EntryKind::player) {
        const Player& player = findById(state.players, entry, "Игрок не найден.");
        return {player.name, kind, player.id};
    }
    const Team& team = findById(state.teams, entry, "Команда не найдена.");
    return {team.name, kind, team.id};
}

Score readScore(const http::Form& form) {
    return {number(field(form, "first")), number(field(form, "second"))};
}

std::vector<Score> readGames(const http::Form& form) {
    std::istringstream input(field(form, "games"));
    std::vector<Score> games;
    for (std::string game; std::getline(input, game, ',');) {
        const std::size_t split = game.find(':');
        if (split == std::string::npos || games.size() == 5)
            throw std::invalid_argument("Проверьте счёт игр серии.");
        games.push_back({number(game.substr(0, split)), number(game.substr(split + 1))});
    }
    return games;
}

int forfeitWinner(const Match& match, const http::Form& form) {
    const std::string side = field(form, "side");
    if (side == "1") return match.first;
    if (side == "2") return match.second;
    throw std::invalid_argument("Выберите победителя матча.");
}

std::string scoreText(const std::optional<Score>& score) {
    return score ? std::to_string(score->first) + ":" + std::to_string(score->second) : "нет результата";
}

int logChange(TournamentStore& store, const std::string& actor, int id, const std::string& summary) {
    store.log(id, actor, summary);
    return id;
}

std::string describeSchedule(const Schedule& item) {
    if (item.time.empty() && item.venue.empty()) return "без назначения";
    return item.time + " " + item.venue + " (" + std::to_string(item.minutes) + " мин)";
}

std::string updateResult(Tournament& tournament, const http::Form& form, const std::string& action) {
    const int id = number(field(form, "match"));
    const Match old = tournament.match(id);
    const std::string confirmation = optional(form, "confirmation");
    const std::vector<Score> games = action == "series" ? readGames(form) : std::vector<Score>{};
    const int winner = action == "forfeit" ? forfeitWinner(old, form) : -1;
    const std::optional<Score> score = action == "series" ? tournament.seriesScore(games) :
                       action == "forfeit" ? tournament.forfeitScore(old, winner) : readScore(form);
    const std::pair<std::string, std::vector<int>> impact = tournament.resultImpact(id, score);
    std::string reset;
    for (int dependent : impact.second) {
        const Match& item = tournament.match(dependent);
        if (item.score || !item.games.empty()) reset += " #" + std::to_string(dependent + 1);
    }
    if (action == "score") tournament.recordScore(id, *score);
    else if (action == "correct_score") tournament.correctScore(id, *score, confirmation);
    else if (action == "series") tournament.saveSeries(id, games, confirmation);
    else tournament.forfeit(id, winner, confirmation);
    const char* label = action == "forfeit" ? "Технический результат" : action == "series" ? "Серия" : "Счёт";
    std::string summary = std::string(label) + " матча №" + std::to_string(id + 1) + " · " +
                   scoreText(old.score) + " → " + scoreText(score);
    if (action == "series") {
        summary += " · игр " + std::to_string(games.size());
        for (const Score& game : games) summary += " " + scoreText(game);
    }
    if (!reset.empty()) summary += " · сброшены матчи" + reset;
    return summary;
}

} 

bool previewRequest(const http::Form& form) {
    return optional(form, "action") == "preview_result";
}

std::string previewResult(State& state, const http::Form& form) {
    const TournamentRecord& record = tournamentFor(state, form);
    if (record.archived) throw std::invalid_argument("Сначала восстановите турнир из архива.");
    const Tournament& tournament = record.tournament;
    const int id = number(field(form, "match"));
    const std::string intent = field(form, "intent");
    const Match& old = tournament.match(id);
    const std::optional<Score> score = intent == "series" ? tournament.seriesScore(readGames(form)) :
        intent == "forfeit" ? tournament.forfeitScore(old, forfeitWinner(old, form)) : readScore(form);
    const std::pair<std::string, std::vector<int>> impact = tournament.resultImpact(id, score);
    std::string body = "{\"confirmation\":" + jsonString(impact.first) + ",\"affected\":[";
    bool first = true;
    for (int dependent : impact.second) {
        const Match& item = tournament.match(dependent);
        if (!item.score && item.games.empty()) continue;
        if (!first) body += ',';
        first = false;
        body += std::to_string(dependent);
    }
    return body + "]}";
}

int applyChange(TournamentStore& store, State& state, const http::Form& form) {
    const std::string action = field(form, "action");
    std::string actor = optional(form, "actor", "Локальный организатор");
    if (actor.empty()) actor = "Локальный организатор";
    actor = checkedName(std::move(actor), 50);
    if (action == "create" || action == "copy") {
        if (state.tournaments.size() >= 100) throw std::invalid_argument("Достигнут лимит турниров.");
        const std::string name = field(form, "name");
        if (action == "copy") {
            const Tournament& original = tournamentFor(state, form).tournament;
            Tournament copy(name, original.kind(), original.format(), original.groupCount(), original.bestOf());
            for (Participant entry : original.participants()) {
                entry.withdrawn = false;
                copy.addParticipant(std::move(entry));
            }
            return logChange(store, actor, store.saveTournament(0, copy), "Скопирован турнир «" + original.name() + "»");
        }
        Tournament tournament(name, entryKind(optional(form, "kind", "player")),
            tournamentFormat(optional(form, "format", "knockout")), number(optional(form, "groups", "2")),
            number(optional(form, "best_of", "1")));
        return logChange(store, actor, store.saveTournament(0, tournament), "Создан турнир «" + tournament.name() + "»");
    }
    if (action == "create_player" || action == "create_team") {
        const Participant entry = store.createEntry(action == "create_player" ? EntryKind::player : EntryKind::team,
                                            field(form, "name"));
        return logChange(store, actor, 0, "Добавлена запись в справочник · " + entry.name);
    }
    if (action == "roster_add" || action == "roster_remove" || action == "roster_replace") {
        const Team& team = findById(state.teams, number(field(form, "team")), "Команда не найдена.");
        const Player& player = findById(state.players, number(field(form, "player")), "Игрок не найден.");
        if (action == "roster_replace") {
            const Player& replacement = findById(state.players, number(field(form, "replacement")), "Игрок не найден.");
            if (std::find(team.members.begin(), team.members.end(), player.id) == team.members.end() ||
                std::find(team.members.begin(), team.members.end(), replacement.id) != team.members.end())
                throw std::invalid_argument("Состав изменился. Обновите список игроков.");
            store.changeRoster(team.id, player.id, false);
            store.changeRoster(team.id, replacement.id, true);
            return logChange(store, actor, 0, team.name + " · замена " + player.name + " → " + replacement.name);
        }
        store.changeRoster(team.id, player.id, action == "roster_add");
        return logChange(store, actor, 0, team.name + (action == "roster_add" ? " · добавлен игрок " : " · убран игрок ") + player.name);
    }
    TournamentRecord& record = tournamentFor(state, form);
    const int id = record.id;
    Tournament& tournament = record.tournament;
    if (action == "archive" || action == "restore") {
        if (action == "archive" && !tournament.finished())
            throw std::invalid_argument("В архив можно перенести завершённый турнир.");
        store.archive(id, action == "archive");
        return logChange(store, actor, id, action == "archive" ? "Турнир отправлен в архив" : "Турнир восстановлен из архива");
    }
    if (record.archived) throw std::invalid_argument("Сначала восстановите турнир из архива.");
    std::string summary;
    if (action == "add" || action == "enroll") {
        Participant entry = action == "add" ? store.createEntry(tournament.kind(), field(form, "name")) : entryFor(state, form);
        summary = "Заявлен участник · " + entry.name;
        tournament.addParticipant(std::move(entry));
    } else if (action == "replace") {
        Participant entry = entryFor(state, form);
        const std::string name = field(form, "name");
        summary = "Замена участника · " + name + " → " + entry.name;
        tournament.replaceParticipant(name, std::move(entry));
    } else if (action == "remove" || action == "withdraw" || action == "move") {
        const std::string name = field(form, "name");
        if (action == "remove") tournament.removeParticipant(name);
        else if (action == "withdraw") tournament.withdrawParticipant(name);
        else tournament.moveParticipant(name, number(field(form, "direction")));
        summary = (action == "move" ? "Изменён посев · " : "Снят участник · ") + name;
    } else if (action == "start") {
        tournament.start(tournamentDraw(optional(form, "draw", "ordered")));
        summary = "Турнир начат";
    } else if (action == "score" || action == "correct_score" || action == "series" || action == "forfeit") {
        summary = updateResult(tournament, form, action);
    } else if (action == "schedule") {
        const int match = number(field(form, "match"));
        const Schedule old = tournament.match(match).schedule;
        tournament.scheduleMatch(match, {field(form, "time"), field(form, "venue"),
            number(optional(form, "minutes", "60"))});
        const std::vector<std::string> conflicts = scheduleConflicts(state, record, match);
        if (!conflicts.empty()) {
            std::string message = "Конфликт расписания: ";
            for (const std::string& conflict : conflicts) message += conflict + ". ";
            if (optional(form, "override") != message) throw std::invalid_argument(message);
        }
        const Schedule& schedule = tournament.match(match).schedule;
        summary = "Расписание матча №" + std::to_string(match + 1) + " · " +
                  describeSchedule(old) + " → " + describeSchedule(schedule);
        if (!conflicts.empty()) summary += " · конфликт подтверждён";
    } else {
        throw std::invalid_argument("Неизвестное действие.");
    }
    store.saveTournament(id, tournament);
    return logChange(store, actor, id, summary);
}

} // namespace board
