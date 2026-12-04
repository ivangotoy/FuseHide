// The status reports complete MediaProvider hook coverage only when hiding cannot be bypassed by a
// missing hook. Without the named-target mutation interceptors, an app can mkdir, create or rename
// onto a hidden name (and learn from EEXIST that it exists), so they are part of complete coverage.
#include "check.hpp"
#include "fusehide/hooks/callback_coverage.hpp"

using namespace fusehide;

namespace {
Arm64HookCoverage Full() {
    Arm64HookCoverage hooks;
    hooks.callbacks.fill(true);
    hooks.replyAttr = hooks.replyEntry = hooks.replyBuf = hooks.replyErr = true;
    hooks.notifyEntry = hooks.notifyInode = hooks.sessionDestroy = true;
    hooks.mutations.fill(true);
    return hooks;
}
}  // namespace

TEST(all_hooks_installed_is_complete) {
    CHECK(HasCompleteArm64HookCoverage(Full()));
    CHECK(HasArm64AuxiliaryHookCoverage(Full()));
}

TEST(a_missing_mutation_hook_is_not_complete) {
    for (size_t i = 0; i < Full().mutations.size(); ++i) {
        auto hooks = Full();
        hooks.mutations[i] = false;
        CHECK(!HasCompleteArm64HookCoverage(hooks));
        CHECK(!HasArm64AuxiliaryHookCoverage(hooks));
    }
}
