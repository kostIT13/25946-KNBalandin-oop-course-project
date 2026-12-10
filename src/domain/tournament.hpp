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

/// An ordered tournament entry with an optional link to the player or team directory.
struct Participant {
    std::string name;
    EntryKind kind = EntryKind::legacy;
    int catalogId = 0;
    bool withdrawn = false;
};

/// The score of a single game or completed match, in entrant order.
struct Score {
    int first;
    int second;
};

/// Fixture details with a local timestamp and a duration in minutes.
struct Schedule {
    std::string time;
    std::string venue;
    int minutes = 60;
};

/// A generated fixture whose entrant indexes refer to the tournament's ordered entries.
struct Match {
    explicit Match(int id, int first = -1, int second = -1, int group = -1)
        : id(id), first(first), second(second), group(group) {}
    int id;
    int first = -1;
    int second = -1;
    int winner = -1; ///< Unset when undecided or drawn.
    std::optional<Score> score;
    Schedule schedule;
    int group = -1; ///< Zero-based group index, or -1 outside the group stage.
    bool technical = false;
    std::vector<Score> games;
};

/// Derived ranking and totals for a participant. A zero place means there is no rank yet.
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

/**
 * Owns entries, generated fixtures, and competition rules for a single tournament.
 *
 * A draft is editable until the draw starts. Result updates may propagate through
 * elimination rounds or rebuild playoffs if the group qualifiers change.
 */
class Tournament {
public:
    explicit Tournament(std::string name, EntryKind kind = EntryKind::legacy,
                        Format format = Format::knockout, int groups = 2, int bestOf = 1);

    void addParticipant(Participant participant);
    void removeParticipant(const std::string& name);
    void moveParticipant(const std::string& name, int direction);
    void withdrawParticipant(const std::string& name);
    /// Validate the replacement before changing the entry at its existing position.
    void replaceParticipant(const std::string& name, Participant replacement);
    /// Generate fixtures, shuffling the stored entry order for a random draw.
    void start(Draw draw = Draw::ordered);
    /// Rebuild fixtures from the persisted order without drawing a second time.
    void restoreBracket(Draw draw);
    void recordScore(int matchId, Score score);
    /// Correct a completed match using the confirmation from resultImpact().
    void correctScore(int matchId, Score score, const std::string& confirmation);
    /// Save a partial or completed playoff series and derive its match score.
    void saveSeries(int matchId, std::vector<Score> games, const std::string& confirmation);
    /// Record a technical win for the given participant index.
    void forfeit(int matchId, int winner, const std::string& confirmation);
    /// Replay one persisted score and reconstruct any dependent fixtures.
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
    void validateParticipant(Participant& participant, const Participant* previous = nullptr) const;
    std::pair<std::size_t, std::size_t> locate(int matchId) const;
    void validateScore(const Match& match, Score score) const;
    void advance(std::size_t round, std::size_t match, int winner);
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

} // namespace brackets
