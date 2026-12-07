// A hidden lookup arms a short per-uid errno remap, so that a create of the hidden name does
// not answer EEXIST. It must not rewrite replies about other names: stat("/sdcard/su") followed
// by rmdir of a non-empty visible directory answered EPERM instead of ENOTEMPTY.
#include <cerrno>

#include "check.hpp"
#include "fusehide/core/uid_errno_remap.hpp"

using namespace fusehide;
using Clock = std::chrono::steady_clock;

namespace {
UidErrRemapState Armed(Clock::time_point now, RemapTarget armed) {
    UidErrRemapState state;
    state.baselineErr = EPERM;
    state.expiresAt = now + std::chrono::seconds(2);
    state.pendingCount = 1;
    state.armed = std::move(armed);
    return state;
}
}  // namespace

TEST(remap_skips_a_reply_about_another_name) {
    const auto now = Clock::now();
    auto state = Armed(now, {7, "su"});
    const RemapTarget other[] = {{42, "probe"}};
    bool erase = false;
    CHECK_EQ(ConsumeUidErrRemap(state, now, other, 1, &erase), 0);
    CHECK_EQ(state.pendingCount, 1u);  // still armed for the hidden name
    CHECK(!erase);
    const RemapTarget sameNameOtherParent[] = {{8, "su"}};
    CHECK_EQ(ConsumeUidErrRemap(state, now, sameNameOtherParent, 1, &erase), 0);
}

TEST(remap_applies_to_the_hidden_name) {
    const auto now = Clock::now();
    auto state = Armed(now, {7, "su"});
    const RemapTarget same[] = {{7, "su"}};
    bool erase = false;
    CHECK_EQ(ConsumeUidErrRemap(state, now, same, 1, &erase), EPERM);
    CHECK(erase);
    auto renamed = Armed(now, {7, "su"});
    const RemapTarget renameTargets[] = {{42, "x"}, {7, "su"}};
    CHECK_EQ(ConsumeUidErrRemap(renamed, now, renameTargets, 2, &erase), EPERM);
}

TEST(remap_keeps_its_fallback_when_a_side_is_unknown) {
    const auto now = Clock::now();
    auto unknownRequest = Armed(now, {7, "su"});
    bool erase = false;
    CHECK_EQ(ConsumeUidErrRemap(unknownRequest, now, nullptr, 0, &erase), EPERM);
    auto unnamedArm = Armed(now, {});
    const RemapTarget other[] = {{42, "probe"}};
    CHECK_EQ(ConsumeUidErrRemap(unnamedArm, now, other, 1, &erase), EPERM);
}

TEST(remap_expires) {
    const auto now = Clock::now();
    auto state = Armed(now, {7, "su"});
    const RemapTarget same[] = {{7, "su"}};
    bool erase = false;
    CHECK_EQ(ConsumeUidErrRemap(state, now + std::chrono::seconds(3), same, 1, &erase), 0);
    CHECK(erase);
}

TEST(remap_keeps_every_pending_armed_name) {
    const auto now = Clock::now();
    UidErrRemapState state;
    state.baselineErr = EPERM;
    state.expiresAt = now + std::chrono::seconds(2);
    state.pendingCount = 1;
    ArmUidErrRemapTarget(state, {7, "su"}, 0);
    state.pendingCount = 2;
    ArmUidErrRemapTarget(state, {7, "daemonsu"}, 1);
    const RemapTarget first[] = {{7, "su"}};
    bool erase = false;
    CHECK_EQ(ConsumeUidErrRemap(state, now, first, 1, &erase), EPERM);
    state.pendingCount = 3;
    ArmUidErrRemapTarget(state, {}, 2);  // an arm without a name covers any target
    const RemapTarget other[] = {{42, "probe"}};
    CHECK_EQ(ConsumeUidErrRemap(state, now, other, 1, &erase), EPERM);
}

// An arm after the window has passed starts a new window: the passed window's arms (here one
// without a name, which covers any target) are no longer pending and rewrite nothing in it.
TEST(an_arm_after_the_window_passed_drops_the_passed_arms) {
    const auto now = Clock::now();
    UidErrRemapState state;
    ArmUidErrRemap(state, ENOENT, now, {});
    const auto later = now + std::chrono::seconds(10);
    ArmUidErrRemap(state, EPERM, later, {7, "su"});
    CHECK_EQ(state.pendingCount, 1u);
    CHECK(state.earlierArmed.empty());
    const RemapTarget other[] = {{42, "probe"}};
    bool erase = false;
    CHECK_EQ(ConsumeUidErrRemap(state, later, other, 1, &erase), 0);
    const RemapTarget same[] = {{7, "su"}};
    CHECK_EQ(ConsumeUidErrRemap(state, later, same, 1, &erase), EPERM);
    CHECK(erase);
}

TEST(arms_within_the_window_add_up) {
    const auto now = Clock::now();
    UidErrRemapState state;
    ArmUidErrRemap(state, EPERM, now, {7, "su"});
    ArmUidErrRemap(state, EPERM, now + std::chrono::seconds(1), {7, "daemonsu"});
    CHECK_EQ(state.pendingCount, 2u);
    const RemapTarget first[] = {{7, "su"}};
    bool erase = false;
    CHECK_EQ(ConsumeUidErrRemap(state, now + std::chrono::seconds(1), first, 1, &erase), EPERM);
    CHECK(!erase);
}
