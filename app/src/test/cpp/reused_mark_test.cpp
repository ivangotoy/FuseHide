// A FUSE node id is the address of MediaProvider's node. NodeTracker::NodeDeleted, the only hook
// that sees a node die, is an empty inline function in release builds (node-inl.h,
// kEnableInodeTracking), so without it a hidden mark outlives its node and the address is reused
// by an unrelated node. When MediaProvider then names that node id under a path no rule hides, the
// mark is stale and must go, but only when that path is a verified parent path plus the name (an
// inferred parent path can itself be stale). With the hook a mark is dropped at node destruction
// instead. Without the hook a listing under a verified parent path does not follow marks: it
// creates the new node at the reused address and would hide it before anything could refute the
// mark, and the path rules judge its records. A listing without a verified parent path has no
// path to judge by, so marks still hide there.
#include "check.hpp"
#include "fusehide/core/state.hpp"

using namespace fusehide;

TEST(reply_under_a_visible_path_refutes_a_mark_without_node_deleted) {
    CHECK(MarkRefutedByReply(false, true, true, false));
}

TEST(reply_under_a_hidden_path_keeps_the_mark) {
    CHECK(!MarkRefutedByReply(false, true, true, true));
}

TEST(with_node_deleted_hooked_marks_are_not_refuted_by_replies) {
    CHECK(!MarkRefutedByReply(true, true, true, false));
}

TEST(an_unmarked_node_has_nothing_to_refute) {
    CHECK(!MarkRefutedByReply(false, false, true, false));
}

TEST(an_inferred_parent_path_does_not_refute_a_mark) {
    CHECK(!MarkRefutedByReply(false, true, false, false));
}

TEST(listings_under_a_verified_parent_follow_inode_marks_only_with_node_deleted) {
    CHECK(ListingFollowsInodeMarks(true, true));
    CHECK(!ListingFollowsInodeMarks(false, true));
}

TEST(listings_without_a_verified_parent_keep_following_inode_marks) {
    CHECK(ListingFollowsInodeMarks(false, false));
    CHECK(ListingFollowsInodeMarks(true, false));
}
