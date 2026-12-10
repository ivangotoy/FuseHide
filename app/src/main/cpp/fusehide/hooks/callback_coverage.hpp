// Copyright (C) 2026 XiaoTong6666
// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <cstddef>
#include <array>

namespace fusehide {

// Required lowlevel operations: lookup, lookup_postfilter, getattr,
// readdir, readdirplus, readdir_postfilter.
inline constexpr size_t kRequiredFUSECallbacks = 6;

constexpr bool HasRequiredFUSECallbackCoverage(size_t installed, size_t required) {
    return required == kRequiredFUSECallbacks && installed == required;
}

// Inline callback replacements alone are insufficient. Reply-path filtering,
// notifications and Session retirement must all be installed before reporting
// a complete ARM64 MediaProvider native hook capability.
struct Arm64HookCoverage {
    std::array<bool, kRequiredFUSECallbacks> callbacks{};
    bool replyAttr = false;
    bool replyEntry = false;
    bool replyBuf = false;
    bool replyErr = false;
    bool notifyEntry = false;
    bool notifyInode = false;
    bool sessionDestroy = false;
    // Named-target protection: mkdir, mknod, create, unlink, rmdir, rename.
    std::array<bool, 6> mutations{};
};

// Session coverage below gates invalidation work (root resolution, waiting for notifications), so
// it does not depend on these interceptors; only the reported coverage requires them.
constexpr bool HasArm64MutationHookCoverage(const Arm64HookCoverage& hooks) {
    for (bool mutation : hooks.mutations) {
        if (!mutation)
            return false;
    }
    return true;
}

constexpr size_t CountArm64FUSECallbacks(const Arm64HookCoverage& hooks) {
    size_t installed = 0;
    for (bool callback : hooks.callbacks)
        installed += callback ? 1 : 0;
    return installed;
}

constexpr bool HasCompleteArm64HookCoverage(const Arm64HookCoverage& hooks) {
    return HasRequiredFUSECallbackCoverage(CountArm64FUSECallbacks(hooks),
                                           kRequiredFUSECallbacks) &&
           hooks.replyAttr && hooks.replyEntry && hooks.replyBuf && hooks.replyErr &&
           hooks.notifyEntry && hooks.notifyInode && hooks.sessionDestroy;
}

// Session callback tables provide the six pf_* interceptors without inline
// patches. They still require the same reply, invalidation and retirement
// hooks as the ARM64 inline backend before reporting complete coverage.
constexpr bool HasArm64AuxiliaryHookCoverage(const Arm64HookCoverage& hooks) {
    return hooks.replyAttr && hooks.replyEntry && hooks.replyBuf && hooks.replyErr &&
           hooks.notifyEntry && hooks.notifyInode && hooks.sessionDestroy;
}

// Without a hook on is_package_owned_path of its own, the package-owned path check counts as
// covered when MediaProvider has no such function to hook and its containsMount helper exists:
// those comparisons run through android::base::EqualsIgnoreCase, which must be hooked. strcasecmp
// is not part of it (MediaProvider orders node children with it, and no hook replaces it).
// containsMountResolvable is only called when the other two allow coverage (a symbol lookup).
template <typename ContainsMountResolvable>
constexpr bool PackageOwnedCoveredByComparePath(bool packageOwnedHooked,
                                                bool equalsIgnoreCaseHooked,
                                                ContainsMountResolvable&& containsMountResolvable) {
    return !packageOwnedHooked && equalsIgnoreCaseHooked && containsMountResolvable();
}

}  // namespace fusehide
