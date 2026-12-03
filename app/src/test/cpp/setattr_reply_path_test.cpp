// pf_setattr replies fuse_reply_attr with the lower lstat() of the directory, and the kernel keeps
// those attrs in the inode, where statx(AT_STATX_DONT_SYNC) reads them. The reply hook learns the
// directory's path from the lstat() pf_setattr made just before replying, so a hidden target's
// parent gets the visible st_nlink there too.
#include "check.hpp"
#include "fusehide/policy/path_policy.hpp"

using namespace fusehide;

TEST(setattr_reply_takes_the_path_of_the_same_lower_inode) {
    const LowerDirStat last{"/storage/emulated/0/Download", 42, 7};
    const auto path = DirAttrReplyPath(std::nullopt, last, 42, 7);
    CHECK(path.has_value());
    if (!path)
        return;
    CHECK(*path == "/storage/emulated/0/Download");
    CompiledHideRule rule;
    rule.hiddenRelativePaths = {"Download/Private"};
    CompileHiddenTargetSets(rule);
    const auto plan = PlanDirAttrReply(&rule, &rule, &*path, true, true);
    CHECK(plan.uncache);
    CHECK(plan.adjustNlink);
}

TEST(setattr_reply_ignores_another_inodes_lstat) {
    const LowerDirStat last{"/storage/emulated/0/Download", 42, 7};
    CHECK(!DirAttrReplyPath(std::nullopt, last, 43, 7).has_value());
    CHECK(!DirAttrReplyPath(std::nullopt, last, 42, 8).has_value());
    CHECK(!DirAttrReplyPath(std::nullopt, LowerDirStat{}, 0, 0).has_value());
}

TEST(getattr_reply_keeps_its_tracked_path) {
    const LowerDirStat last{"/storage/emulated/0/Music", 42, 7};
    const auto path = DirAttrReplyPath(std::string("/storage/emulated/0/Download"), last, 42, 7);
    CHECK(path.has_value());
    if (!path)
        return;
    CHECK(*path == "/storage/emulated/0/Download");
}
