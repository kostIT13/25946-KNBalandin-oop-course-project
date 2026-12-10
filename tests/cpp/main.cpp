#include "cases.hpp"

#include <iostream>
#include <map>
#include <string>

int main(int argc, char** argv) {
    const std::map<std::string, void (*)()> cases = {
        {"admission_and_replacement", tests::admissionAndReplacement},
        {"knockout_brackets_and_byes", tests::knockoutBracketsAndByes},
        {"correction_requires_current_confirmation", tests::correctionRequiresCurrentConfirmation},
        {"league_pairs_and_standings", tests::leaguePairsAndStandings},
        {"groups_reseed_playoffs", tests::groupsReseedPlayoffs},
        {"series_and_forfeits", tests::seriesAndForfeits},
        {"schedule_validation", tests::scheduleValidation},
        {"rollback", tests::rollback},
        {"restart_and_read_only", tests::restartAndReadOnly},
        {"import_text_once", tests::importTextOnce}
    };
    const auto found = argc == 2 ? cases.find(argv[1]) : cases.end();
    if (found == cases.end()) {
        std::cerr << "Provide the name of a registered test case.\n";
        return 2;
    }
    try {
        found->second();
        std::cout << "PASS " << found->first << '\n';
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "FAIL " << found->first << " — " << error.what() << '\n';
        return 1;
    }
}
