// A config reload invalidates the session's root slot by its own sweep. A user root that does not
// hold the slot (user 0 and its clone reach each other's tree through one session) gets an entry
// invalidation for every configured root entry name, so a dentry cached before the reload does
// not keep a newly hidden entry visible.
#include "check.hpp"
#include "fusehide/policy/path_policy.hpp"

using namespace fusehide;

namespace {
CompiledHideRule Rule() {
    CompiledHideRule rule;
    rule.hiddenRootEntryNames = {"Secret"};
    CompileHiddenTargetSets(rule);
    return rule;
}
}  // namespace

TEST(another_user_root_gets_the_configured_root_names_on_reload) {
    const auto rule = Rule();
    const auto names = ReloadEntryNamesForTrackedRoot(&rule, 5, "/storage/emulated/10", 3);
    CHECK(names.size() == 1 && names[0] == "Secret");
}

TEST(another_user_root_is_swept_on_reload_when_the_rule_hides_all_there) {
    auto rule = Rule();
    CHECK(!ReloadSweepsTrackedRoot(&rule, 5, "/storage/emulated/10", 3));
    rule.enableHideAllRootEntries = true;
    CHECK(ReloadSweepsTrackedRoot(&rule, 5, "/storage/emulated/10", 3));
    CHECK(!ReloadSweepsTrackedRoot(&rule, 3, "/storage/emulated/0", 3));
    CHECK(!ReloadSweepsTrackedRoot(&rule, 6, "/storage/emulated/10/Download", 3));
}

TEST(the_slot_root_and_other_inodes_get_no_extra_names) {
    const auto rule = Rule();
    CHECK(ReloadEntryNamesForTrackedRoot(&rule, 3, "/storage/emulated/0", 3).empty());
    CHECK(ReloadEntryNamesForTrackedRoot(&rule, 6, "/storage/emulated/10/Download", 3).empty());
    CHECK(ReloadEntryNamesForTrackedRoot(&rule, 7, "/storage/1A2B-3C4D", 3).empty());
    CHECK(ReloadEntryNamesForTrackedRoot(nullptr, 5, "/storage/emulated/10", 3).empty());
}
