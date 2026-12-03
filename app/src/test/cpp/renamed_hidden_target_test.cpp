// Hidden targets are paths. Renaming a hidden target, or a directory above one, moves it to a path
// no rule names, and every app could then see it. After such a rename the target must also be
// hidden at its new path; the old path stays hidden (it may be reused).
#include <algorithm>

#include "check.hpp"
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
