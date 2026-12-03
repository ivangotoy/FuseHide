// A FUSE node id is the address of MediaProvider's node. NodeTracker::NodeDeleted, the only hook
// that sees a node die, is an empty inline function in release builds (node-inl.h,
// kEnableInodeTracking), so without it a hidden mark outlives its node and the address is reused
// by an unrelated node. When MediaProvider then names that node id under a path no rule hides, the
// mark is stale and must go; with the hook a mark is dropped at node destruction instead.
#include "check.hpp"
#include "fusehide/core/state.hpp"

using namespace fusehide;

TEST(reply_under_a_visible_path_refutes_a_mark_without_node_deleted) {
    CHECK(MarkRefutedByReply(false, true, false));
}

TEST(reply_under_a_hidden_path_keeps_the_mark) {
    CHECK(!MarkRefutedByReply(false, true, true));
}

TEST(with_node_deleted_hooked_marks_are_not_refuted_by_replies) {
    CHECK(!MarkRefutedByReply(true, true, false));
}

TEST(an_unmarked_node_has_nothing_to_refute) {
    CHECK(!MarkRefutedByReply(false, false, false));
}
