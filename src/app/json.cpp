#include "json.hpp"
#include <sstream>

namespace board {

using brackets::EntryKind;
using brackets::Format;
using brackets::State;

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

namespace {

const char* kindName(EntryKind kind) {
    if (kind == EntryKind::player) return "player";
    if (kind == EntryKind::team) return "team";
    return "legacy";
}

const char* formatName(Format format) {
    if (format == Format::groups) return "groups";
    if (format == Format::roundRobin) return "round_robin";
    return "knockout";
}

void writeStandings(std::ostringstream& json, const std::vector<brackets::Standing>& table) {
    json << '[';
    for (std::size_t i = 0; i < table.size(); ++i) {
        if (i > 0) json << ',';
        const brackets::Standing& row = table[i];
        json << "{\"participant\":" << row.participant << ",\"place\":" << row.place
             << ",\"played\":" << row.played << ",\"wins\":" << row.wins
             << ",\"draws\":" << row.draws << ",\"losses\":" << row.losses
             << ",\"scored\":" << row.scored << ",\"conceded\":" << row.conceded
             << ",\"points\":" << row.points() << '}';
    }
    json << ']';
}

} 

std::string serialize(const State& state, int selected, bool spectators) {
    std::ostringstream json;
    json << "{\"selected\":" << selected << ",\"players\":[";
    for (std::size_t i = 0; i < state.players.size(); ++i) {
        if (i > 0) json << ',';
        const brackets::Player& player = state.players[i];
        json << "{\"id\":" << player.id << ",\"name\":" << jsonString(player.name) << '}';
    }
    json << "],\"teams\":[";
    for (std::size_t i = 0; i < state.teams.size(); ++i) {
        if (i > 0) json << ',';
        const brackets::Team& team = state.teams[i];
        json << "{\"id\":" << team.id << ",\"name\":" << jsonString(team.name) << ",\"members\":[";
        for (std::size_t j = 0; j < team.members.size(); ++j) {
            if (j > 0) json << ',';
            json << team.members[j];
        }
        json << "]}";
    }
    json << "],\"events\":[";
    for (std::size_t i = 0; i < state.events.size(); ++i) {
        if (i > 0) json << ',';
        const brackets::AuditEvent& event = state.events[i];
        json << "{\"id\":" << event.tournament << ",\"time\":" << jsonString(event.time)
             << ",\"actor\":" << jsonString(event.actor) << ",\"summary\":" << jsonString(event.summary) << '}';
    }
    json << "],\"tournaments\":[";
    for (std::size_t i = 0; i < state.tournaments.size(); ++i) {
        if (i > 0) json << ',';
        const brackets::TournamentRecord& record = state.tournaments[i];
        const brackets::Tournament& tournament = record.tournament;
        json << "{\"id\":" << record.id << ",\"name\":" << jsonString(tournament.name())
             << ",\"kind\":" << jsonString(kindName(tournament.kind()))
             << ",\"format\":" << jsonString(formatName(tournament.format()))
             << ",\"archived\":" << (record.archived ? "true" : "false")
             << ",\"bestOf\":" << tournament.bestOf()
             << ",\"groupCount\":" << tournament.groupCount()
             << ",\"groupRounds\":" << tournament.groupRounds()
             << ",\"finished\":" << (tournament.finished() ? "true" : "false")
             << ",\"champion\":" << tournament.champion() << ",\"participants\":[";
        const std::vector<brackets::Participant>& players = tournament.participants();
        for (std::size_t j = 0; j < players.size(); ++j) {
            if (j > 0) json << ',';
            json << jsonString(players[j].name);
        }
        json << "],\"entries\":[";
        for (std::size_t j = 0; j < players.size(); ++j) {
            if (j > 0) json << ',';
            json << "{\"kind\":" << jsonString(kindName(players[j].kind))
                 << ",\"id\":" << (spectators ? 0 : players[j].catalogId)
                 << ",\"withdrawn\":" << (players[j].withdrawn ? "true" : "false") << '}';
        }
        json << "],\"standings\":";
        writeStandings(json, tournament.standings());
        json << ",\"groups\":[";
        for (int group = 0; group < tournament.groupCount(); ++group) {
            if (group > 0) json << ',';
            writeStandings(json, tournament.groupStandings(group));
        }
        json << "],\"rounds\":[";
        const std::vector<std::vector<brackets::Match>>& rounds = tournament.rounds();
        for (std::size_t j = 0; j < rounds.size(); ++j) {
            if (j > 0) json << ',';
            json << '[';
            for (std::size_t k = 0; k < rounds[j].size(); ++k) {
                if (k > 0) json << ',';
                const brackets::Match& match = rounds[j][k];
                json << "{\"id\":" << match.id << ",\"first\":" << match.first
                     << ",\"second\":" << match.second << ",\"winner\":" << match.winner
                     << ",\"score\":";
                if (match.score) json << '[' << match.score->first << ',' << match.score->second << ']';
                else json << "null";
                json << ",\"time\":" << jsonString(match.schedule.time)
                     << ",\"venue\":" << jsonString(match.schedule.venue)
                     << ",\"minutes\":" << match.schedule.minutes << ",\"group\":" << match.group
                     << ",\"technical\":" << (match.technical ? "true" : "false")
                     << ",\"games\":[";
                for (std::size_t g = 0; g < match.games.size(); ++g) {
                    if (g > 0) json << ',';
                    json << '[' << match.games[g].first << ',' << match.games[g].second << ']';
                }
                json << "]}";
            }
            json << ']';
        }
        json << "]}";
    }
    json << "]}";
    return json.str();
}

} 
