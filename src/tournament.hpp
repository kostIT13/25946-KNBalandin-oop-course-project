#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace brackets {

struct Participant {
    std::string name;
};

struct Score {
    int first;
    int second;
};

struct Match {
    int id;
    int first = -1;
    int second = -1;
    int winner = -1;
    std::optional<Score> score;
};

class Tournament {
public:
    explicit Tournament(std::string name);

    void addParticipant(std::string name);
    void removeParticipant(const std::string& name);
    void start();
    void recordScore(int matchId, Score score);

    const std::string& name() const { return name_; }
    const std::vector<Participant>& participants() const { return participants_; }
    const std::vector<std::vector<Match>>& rounds() const { return rounds_; }
    bool started() const { return !rounds_.empty(); }
    int champion() const { return started() ? rounds_.back().front().winner : -1; }

private:
    void advance(std::size_t round, std::size_t match, int winner);

    std::string name_;
    std::vector<Participant> participants_;
    std::vector<std::vector<Match>> rounds_;
};

class TournamentStore {
public:
    explicit TournamentStore(std::filesystem::path path);
    std::vector<Tournament> load() const;
    void save(const std::vector<Tournament>& tournaments) const;

private:
    std::filesystem::path path_;
};

} // namespace brackets
