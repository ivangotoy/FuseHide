// A claim of the session's root slot records the root it stands for before a hide-all refresh
// that waited for the slot runs, since that refresh sweeps the slot's path. User 0 and its clone
// reach each other's tree through one session, so the registered root may be the other user's.
#include "check.hpp"
#include "fusehide/core/root_slot.hpp"

#include <string>

using namespace fusehide;

TEST(a_claim_with_a_waiting_refresh_sweeps_the_root_it_stands_for) {
    uint64_t slotIno = 0;
    std::string slotPath = "/storage/emulated/0";
    bool refreshNeeded = true;
    CHECK(ClaimRootSlot(slotIno, slotPath, refreshNeeded, 7, "/storage/emulated/10"));
    CHECK(slotIno == 7);
    CHECK(slotPath == "/storage/emulated/10");
    CHECK(!refreshNeeded);
}

TEST(a_claim_without_a_root_path_keeps_the_registered_path) {
    uint64_t slotIno = 0;
    std::string slotPath = "/storage/emulated/0";
    bool refreshNeeded = true;
    CHECK(ClaimRootSlot(slotIno, slotPath, refreshNeeded, 7, {}));
    CHECK(slotPath == "/storage/emulated/0");
}

TEST(a_slot_held_by_another_node_is_left_alone) {
    uint64_t slotIno = 5;
    std::string slotPath = "/storage/emulated/0";
    bool refreshNeeded = true;
    CHECK(!ClaimRootSlot(slotIno, slotPath, refreshNeeded, 7, "/storage/emulated/10"));
    CHECK(slotIno == 5);
    CHECK(slotPath == "/storage/emulated/0");
    CHECK(refreshNeeded);
}

TEST(no_refresh_runs_without_a_waiting_one_or_a_path) {
    uint64_t slotIno = 0;
    std::string slotPath;
    bool refreshNeeded = true;
    CHECK(!ClaimRootSlot(slotIno, slotPath, refreshNeeded, 7, {}));
    CHECK(refreshNeeded);
    bool none = false;
    CHECK(!ClaimRootSlot(slotIno, slotPath, none, 7, "/storage/emulated/0"));
    CHECK(slotPath == "/storage/emulated/0");
}
