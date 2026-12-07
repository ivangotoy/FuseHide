// Under hide-all, an entry or inode invalidation of a root entry is redirected to a sweep of that
// root. The session's root sweep lists only the root that holds the root slot; user 0 and its
// clone reach each other's tree through one session, so the other user's root needs a sweep of
// its own node, or the redirect drops the invalidation.
#include "check.hpp"
#include "fusehide/core/invalidation_admission.hpp"

using namespace fusehide;

TEST(the_slot_root_is_covered_by_the_root_sweep) {
    CHECK(HideAllSweepFor("/storage/emulated/0", "/storage/emulated/0", true) ==
          HideAllRootSweep::Slot);
}

TEST(another_tracked_user_root_gets_a_sweep_of_its_own) {
    CHECK(HideAllSweepFor("/storage/emulated/10", "/storage/emulated/0", true) ==
          HideAllRootSweep::TrackedRoot);
    CHECK(HideAllSweepFor("/storage/emulated/0", "/storage/emulated/10", true) ==
          HideAllRootSweep::TrackedRoot);
    // no root registered yet: a tracked root is swept by its own node
    CHECK(HideAllSweepFor("/storage/emulated/10", "", true) == HideAllRootSweep::TrackedRoot);
}

TEST(an_untracked_root_keeps_the_root_sweep) {
    CHECK(HideAllSweepFor("/storage/emulated/10", "/storage/emulated/0", false) ==
          HideAllRootSweep::Slot);
}
