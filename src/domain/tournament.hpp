#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace brackets {

enum class EntryKind { legacy, player, team };
enum class Format { knockout, roundRobin, groups };
enum class Draw { ordered, random, seeded };

struct Participant {
    std::string name;
    EntryKind kind = EntryKind::legacy;
    int catalogId = 0;
    bool withdrawn = false;
};

struct Score {
    int first;
    int second;
};

struct Schedule {
    std::string time;
    std::string venue;
    int minutes = 60;
};

struct Match {
    explicit Match(int id, int first = -1, int second = -1, int group = -1)
        : id(id), first(first), second(second), group(group) {}
    int id;
    int first = -1;
    int second = -1;
    int winner = -1; 
    std::optional<Score> score;
    Schedule schedule;
    int group = -1; 
    bool technical = false;
    std::vector<Score> games;
};

struct Standing {
    int participant;
    int place = 0;
    int played = 0;
    int wins = 0;
    int draws = 0;
    int losses = 0;
    int scored = 0;
    int conceded = 0;
    int points() const { return wins * 3 + draws; }
};

class Tournament {
public:
    explicit Tournament(std::string name, EntryKind kind = EntryKind::legacy,
                        Format format = Format::knockout, int groups = 2, int bestOf = 1);

    void addParticipant(Participant participant);
    void removeParticipant(const std::string& name);
    void moveParticipant(const std::string& name, int direction);
    void withdrawParticipant(const std::string& name);
    void replaceParticipant(const std::string& name, Participant replacement);
    void start(Draw draw = Draw::ordered);
    void restoreBracket(Draw draw);
    void recordScore(int matchId, Score score);
    void correctScore(int matchId, Score score, const std::string& confirmation);
    void saveSeries(int matchId, std::vector<Score> games, const std::string& confirmation);
    void forfeit(int matchId, int winner, const std::string& confirmation);
    void restoreScore(int matchId, Score score, bool technical);
    void restoreGames(int matchId, std::vector<Score> games);
    void scheduleMatch(int matchId, Schedule schedule);

    const std::string& name() const { return name_; }
    EntryKind kind() const { return kind_; }
    Format format() const { return format_; }
    Draw draw() const { return draw_; }
    int groupCount() const { return groupCount_; }
    int bestOf() const { return bestOf_; }
    std::size_t groupRounds() const { return groupRounds_; }
    const std::vector<Participant>& participants() const { return participants_; }
    const std::vector<std::vector<Match>>& rounds() const { return rounds_; }
    bool started() const { return !rounds_.empty(); }
    bool finished() const;
    /// Return the sole champion's participant index, or -1 when there is no sole champion.
    int champion() const;
    std::vector<Standing> standings() const;
    std::vector<Standing> groupStandings(int group) const;
    /// Return the confirmation token and dependent match IDs for a proposed result.
    std::pair<std::string, std::vector<int>> resultImpact(int matchId, std::optional<Score> score) const;
    std::optional<Score> seriesScore(const std::vector<Score>& games) const;
    Score forfeitScore(const Match& match, int winner) const;
    const Match& match(int id) const;

private:
    struct MatchPosition {
        std::size_t round;
        std::size_t index;
    };

    void validateParticipant(Participant& participant, const Participant* previous = nullptr) const;
    MatchPosition locate(int matchId) const;
    void validateScore(const Match& match, Score score) const;
    void advance(std::size_t round, std::size_t match, int winner);
    void prepareBracket(Draw draw, bool redraw);
    void buildKnockout();
    void buildRoundRobin();
    void addLeagueRounds(std::vector<int> positions, int group, int& id);
    void buildGroups();
    void buildPlayoff();
    std::vector<int> qualifiers() const;
    std::vector<Standing> matchTotals(bool groupOnly = false) const;
    int groupFor(int participant) const;
    void applyResult(int matchId, std::optional<Score> score, std::vector<Score> games,
                     bool technical, const std::string& confirmation);

    std::string name_;
    EntryKind kind_;
    Format format_;
    int groupCount_;
    int bestOf_;
    std::size_t groupRounds_ = 0;
    Draw draw_ = Draw::ordered;
    std::vector<Participant> participants_;
    std::vector<std::vector<Match>> rounds_;
};

std::string checkedName(std::string name, std::size_t limit);
std::vector<Tournament> loadLegacy(const std::filesystem::path& path);

} 
