// A hidden relative path of one component ("x", "/x", per-app "|x") names a root entry, so the
// compiled rule must treat it as the root name "x": the root listing filter, the root invalidation
// and the name-based root wrappers key on the rule's root names.
#include "check.hpp"
#include "fusehide/policy/path_policy.hpp"

using namespace fusehide;

namespace {
CompiledHideRule Compiled(std::vector<std::string> rootNames, std::vector<std::string> relative) {
    CompiledHideRule rule;
    rule.hiddenRootEntryNames = std::move(rootNames);
    rule.hiddenRelativePaths = std::move(relative);
    CompileHiddenTargetSets(rule);
    return rule;
}
}  // namespace

TEST(one_component_relative_path_counts_as_a_root_name) {
    for (const char* path : {"Secret", "/Secret/", "secret"}) {
        const auto rule = Compiled({}, {path});
        CHECK(IsParentOfExactHiddenTargetPath(rule, "/storage/emulated/0"));
        CHECK(IsParentOfExactHiddenTargetPath(rule, "/storage/1A2B-3C4D"));
        CHECK(rule.hiddenRootEntryNameSet.count("secret") == 1);
        CHECK(rule.hiddenRootEntryNames.size() == 1);
    }
}

TEST(nested_relative_path_does_not_add_a_root_name) {
    const auto rule = Compiled({}, {"Download/Secret"});
    CHECK(!IsParentOfExactHiddenTargetPath(rule, "/storage/emulated/0"));
    CHECK(rule.hiddenRootEntryNameSet.empty());
    CHECK(rule.hiddenRootEntryNames.empty());
}

TEST(root_name_given_both_ways_is_listed_once) {
    const auto rule = Compiled({"Secret"}, {"secret"});
    CHECK(rule.hiddenRootEntryNames.size() == 1);
    CHECK(rule.hiddenRootEntryNameSet.size() == 1);
}
