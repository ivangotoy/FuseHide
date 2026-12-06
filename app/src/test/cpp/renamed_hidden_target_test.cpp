// Hidden targets are paths. Renaming a hidden target, or a directory above one, moves it to a path
// no rule names, and every app could then see it. After such a rename the target must also be
// hidden at its new path; the old path stays hidden (it may be reused).
#include <algorithm>

#include "check.hpp"
#include "fusehide/core/renamed_hidden_targets.hpp"
#include "fusehide/core/state.hpp"
#include "fusehide/policy/path_policy.hpp"

using namespace fusehide;

namespace {
bool Has(const std::vector<std::string>& list, const std::string& value) {
    return std::find(list.begin(), list.end(), value) != list.end();
}

HideConfig Config() {
    HideConfig config;
    config.hiddenRootEntryNames = {"Stash"};
    config.hiddenRelativePaths = {"Projects/notes/secret", "Other/kept"};
    PackageHideRule rule;
    rule.packageName = "com.example.reader";
    rule.hiddenRelativePaths = {"Projects/notes/plan"};
    config.packageRules.push_back(rule);
    return config;
}
}  // namespace

TEST(renaming_an_ancestor_moves_the_targets_below_it) {
    HideConfig config = Config();
    CHECK(AddRenamedHiddenTargets(&config, "Projects", "Archive/Projects2"));
    CHECK(Has(config.hiddenRelativePaths, "Archive/Projects2/notes/secret"));
    CHECK(Has(config.hiddenRelativePaths, "Projects/notes/secret"));
    CHECK(Has(config.packageRules[0].hiddenRelativePaths, "Archive/Projects2/notes/plan"));
    CHECK(!Has(config.hiddenRelativePaths, "Archive/Projects2/kept"));
}

TEST(renaming_the_target_itself_moves_it) {
    HideConfig config = Config();
    CHECK(AddRenamedHiddenTargets(&config, "Stash", "Download/Stash2"));
    CHECK(Has(config.hiddenRelativePaths, "Download/Stash2"));
    CHECK(Has(config.hiddenRootEntryNames, "Stash"));
}

TEST(matching_ignores_case_and_extra_slashes) {
    HideConfig config = Config();
    CHECK(AddRenamedHiddenTargets(&config, "/projects//NOTES/", "Moved"));
    CHECK(Has(config.hiddenRelativePaths, "Moved/secret"));
}

TEST(a_rename_that_moves_no_target_changes_nothing) {
    HideConfig config = Config();
    const auto before = config.hiddenRelativePaths;
    CHECK(!AddRenamedHiddenTargets(&config, "Projects/other", "Elsewhere"));
    CHECK(!AddRenamedHiddenTargets(&config, "Proj", "Elsewhere"));
    CHECK(config.hiddenRelativePaths == before);
}

TEST(a_repeated_rename_adds_each_target_once) {
    HideConfig config = Config();
    CHECK(AddRenamedHiddenTargets(&config, "Projects", "P2"));
    const auto once = config.hiddenRelativePaths.size();
    CHECK(!AddRenamedHiddenTargets(&config, "Projects", "P2"));
    CHECK_EQ(config.hiddenRelativePaths.size(), once);
}

TEST(a_rename_that_moves_no_target_leaves_every_rule_untouched) {
    HideConfig config = Config();
    const auto names = config.hiddenRootEntryNames;
    const auto paths = config.hiddenRelativePaths;
    const auto rulePaths = config.packageRules[0].hiddenRelativePaths;
    CHECK(!AddRenamedHiddenTargets(&config, "Other/kept2", "Elsewhere"));
    CHECK(config.hiddenRootEntryNames == names);
    CHECK(config.hiddenRelativePaths == paths);
    CHECK(config.packageRules[0].hiddenRelativePaths == rulePaths);
}

namespace {
// What the compiled config held before RenamedHiddenTargets: every recorded move replayed in order.
HideConfig Replay(const HideConfig& applied,
                  const std::vector<std::pair<std::string, std::string>>& moves) {
    HideConfig moved = applied;
    for (const auto& [from, to] : moves) {
        AddRenamedHiddenTargets(&moved, from, to);
    }
    return moved;
}

bool SameTargets(const HideConfig& a, const HideConfig& b) {
    if (a.hiddenRootEntryNames != b.hiddenRootEntryNames ||
        a.hiddenRelativePaths != b.hiddenRelativePaths ||
        a.packageRules.size() != b.packageRules.size())
        return false;
    for (size_t i = 0; i < a.packageRules.size(); ++i) {
        if (a.packageRules[i].hiddenRootEntryNames != b.packageRules[i].hiddenRootEntryNames ||
            a.packageRules[i].hiddenRelativePaths != b.packageRules[i].hiddenRelativePaths)
            return false;
    }
    return true;
}
}  // namespace

TEST(moves_applied_one_at_a_time_equal_a_replay_of_every_move) {
    auto applied = std::make_shared<const HideConfig>(Config());
    RenamedHiddenTargets renamed;
    std::vector<std::pair<std::string, std::string>> recorded;
    const std::vector<std::pair<std::string, std::string>> renames = {
        {"Projects", "P2"},           {"P2/notes", "N3"},        {"Elsewhere", "Nowhere"},
        {"Stash", "Download/Stash2"}, {"Projects", "P2"},        {"N3/secret", "N3/secret.1"},
        {"N3/secret", "N3/secret.2"}, {"Download", "Downloads"}, {"/n3//PLAN", "Plan.old"},
    };
    for (const auto& [from, to] : renames) {
        HideConfig probe = Replay(*applied, recorded);
        const bool moves = AddRenamedHiddenTargets(&probe, from, to);
        CHECK_EQ(renamed.Add(applied, from, to), moves);
        if (moves)
            recorded.emplace_back(from, to);
        CHECK(SameTargets(renamed.Apply(applied), Replay(*applied, recorded)));
    }
    CHECK(recorded.size() >= 6);

    // A newly applied config gets every recorded move replayed, and later moves build on it.
    HideConfig next = Config();
    next.hiddenRelativePaths.push_back("Projects/drafts");
    applied = std::make_shared<const HideConfig>(next);
    CHECK(SameTargets(renamed.Apply(applied), Replay(*applied, recorded)));
    CHECK(Has(renamed.Apply(applied).hiddenRelativePaths, "P2/drafts"));
    CHECK(renamed.Add(applied, "P2/drafts", "D4"));
    recorded.emplace_back("P2/drafts", "D4");
    CHECK(SameTargets(renamed.Apply(applied), Replay(*applied, recorded)));
}
