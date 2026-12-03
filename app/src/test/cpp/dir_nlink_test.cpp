// A directory's st_nlink is 2 + its subdirectories on ext4/f2fs, and MediaProvider's pf_getattr
// passes the lower lstat() through (FuseDaemon.cpp pf_getattr), so hidden subdirectories must
// not be counted for a uid they are hidden from.
#include "check.hpp"
#include "fusehide/policy/path_policy.hpp"

using namespace fusehide;

namespace {
CompiledHideRule Rule() {
    CompiledHideRule rule;
    rule.hiddenRootEntryNames = {"Secret"};
    rule.hiddenRelativePaths = {"Download/Private"};
    CompileHiddenTargetSets(rule);
    return rule;
}
}  // namespace

TEST(root_nlink_drops_hidden_root_directories) {
    const auto rule = Rule();
    const std::vector<DirChild> root = {
        {"SECRET", true}, {"Download", true}, {"Music", true}, {"a.txt", false}};
    CHECK_EQ(DirNlinkWithoutHiddenChildren(rule, "/storage/emulated/0", 5, root), 4u);
    CHECK_EQ(DirNlinkWithoutHiddenChildren(rule, "/storage/emulated/10", 5, root), 4u);
}

TEST(nested_nlink_drops_hidden_subdirectory) {
    const auto rule = Rule();
    const std::vector<DirChild> download = {{"Private", true}, {"x", true}};
    CHECK_EQ(DirNlinkWithoutHiddenChildren(rule, "/storage/emulated/0/Download", 4, download), 3u);
    const std::vector<DirChild> music = {{"Private", true}};
    CHECK_EQ(DirNlinkWithoutHiddenChildren(rule, "/storage/emulated/0/Music", 3, music), 3u);
}

TEST(files_and_uncounted_link_counts_are_left_alone) {
    const auto rule = Rule();
    const std::vector<DirChild> fileNamedSecret = {{"Secret", false}, {"Music", true}};
    CHECK_EQ(DirNlinkWithoutHiddenChildren(rule, "/storage/emulated/0", 3, fileNamedSecret), 3u);
    const std::vector<DirChild> secret = {{"Secret", true}};
    CHECK_EQ(DirNlinkWithoutHiddenChildren(rule, "/storage/emulated/0", 1, secret), 1u);
    CHECK_EQ(DirNlinkWithoutHiddenChildren(rule, "/storage/emulated/0", 2, secret), 2u);
}

TEST(hide_all_root_keeps_only_exempt_directories) {
    CompiledHideRule rule;
    rule.enableHideAllRootEntries = true;
    rule.hideAllRootEntriesExemptionSet = {"android"};
    const std::vector<DirChild> root = {{"Android", true}, {"DCIM", true}, {"Secret", true}};
    CHECK_EQ(DirNlinkWithoutHiddenChildren(rule, "/storage/emulated/0", 5, root), 3u);
}

TEST(parent_attrs_are_uncached_for_every_uid_and_adjusted_only_for_hidden_uid) {
    const auto rule = Rule();
    const std::string parent = "/storage/emulated/0/Download";
    const auto hiddenUid = PlanDirAttrReply(&rule, &rule, &parent, true, false);
    CHECK(hiddenUid.uncache);
    CHECK(hiddenUid.adjustNlink);
    const auto otherUid = PlanDirAttrReply(&rule, nullptr, &parent, true, false);
    CHECK(otherUid.uncache);
    CHECK(!otherUid.adjustNlink);
    const auto file = PlanDirAttrReply(&rule, &rule, &parent, false, false);
    CHECK(!file.uncache);
    CHECK(!file.adjustNlink);
    const std::string music = "/storage/emulated/0/Music";
    const auto notParent = PlanDirAttrReply(&rule, &rule, &music, true, false);
    CHECK(!notParent.uncache);
    CHECK(!notParent.adjustNlink);
    const std::string root = "/storage/emulated/0";
    CHECK(PlanDirAttrReply(&rule, &rule, &root, true, false).adjustNlink);
}

TEST(directory_reply_without_known_path_is_uncached) {
    const auto rule = Rule();
    const auto setattr = PlanDirAttrReply(&rule, nullptr, nullptr, true, true);
    CHECK(setattr.uncache);
    CHECK(!setattr.adjustNlink);
    CHECK(!PlanDirAttrReply(&rule, nullptr, nullptr, false, true).uncache);
    const CompiledHideRule noTargets;
    CHECK(!PlanDirAttrReply(&noTargets, nullptr, nullptr, true, true).uncache);
    CHECK(!PlanDirAttrReply(nullptr, nullptr, nullptr, true, true).uncache);
}

TEST(rule_reload_drops_hidden_parents_too) {
    const auto rule = Rule();
    CHECK(IsHideAffectedPath(rule, "/storage/emulated/0/Download/Private"));
    CHECK(IsHideAffectedPath(rule, "/storage/emulated/0/Download"));
    CHECK(IsHideAffectedPath(rule, "/storage/emulated/0"));
    CHECK(!IsHideAffectedPath(rule, "/storage/emulated/0/Music"));
}

TEST(pathless_reply_inside_getattr_keeps_its_cache) {
    const auto rule = Rule();
    const auto getattr = PlanDirAttrReply(&rule, &rule, nullptr, true, false);
    CHECK(!getattr.uncache);
    CHECK(!getattr.adjustNlink);
}
