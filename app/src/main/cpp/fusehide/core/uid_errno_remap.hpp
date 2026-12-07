// Copyright (C) 2026 XiaoTong6666
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.

#pragma once

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace fusehide {

// Per-uid errno remap armed by a hidden lookup: for a short window, an existence-leaking errno
// in a reply to that uid is reported as the baseline errno instead.
// A named FUSE target: the parent inode and the child name. An empty name means unknown.
struct RemapTarget {
    uint64_t parent = 0;
    std::string name;
};

struct UidErrRemapState {
    int baselineErr = 0;
    std::chrono::steady_clock::time_point expiresAt{};
    uint32_t pendingCount = 0;
    // the hidden lookup that armed the remap (empty name when the arming site has none)
    RemapTarget armed;
    // earlier armed names still pending in the same window (at most pendingCount of them)
    std::vector<RemapTarget> earlierArmed;
};

// Records a new arming target; keep = how many earlier arms are still pending.
inline void ArmUidErrRemapTarget(UidErrRemapState& state, RemapTarget target, size_t keep) {
    if (keep > 0)
        state.earlierArmed.push_back(std::move(state.armed));
    while (state.earlierArmed.size() > keep)
        state.earlierArmed.erase(state.earlierArmed.begin());
    state.armed = std::move(target);
}

// Arms one more remap of baselineErr for target at now. A window that has already passed is not
// extended: its arms are no longer pending, so the state starts over before the new arm.
inline void ArmUidErrRemap(UidErrRemapState& state, int baselineErr,
                           std::chrono::steady_clock::time_point now, RemapTarget target) {
    if (state.expiresAt < now)
        state = UidErrRemapState{};
    state.baselineErr = baselineErr;
    state.expiresAt = now + std::chrono::seconds(2);
    state.pendingCount = std::min<uint32_t>(state.pendingCount + 1, 8);
    ArmUidErrRemapTarget(state, std::move(target), state.pendingCount - 1);
}

// Returns the errno to report in place of err (0 = keep err) and uses up one pending remap.
// requestTargets/count name the targets of the request being answered (count 0 = unknown).
// *erase tells the caller to drop the state.
inline int ConsumeUidErrRemap(UidErrRemapState& state, std::chrono::steady_clock::time_point now,
                              const RemapTarget* requestTargets, size_t count, bool* erase) {
    // A reply about other names than the armed one is not the hidden name's leak: leave it, and
    // the remap, alone. Either side unknown keeps the uid-wide fallback.
    const auto matches = [&](const RemapTarget& armed) {
        if (armed.name.empty())
            return true;
        for (size_t i = 0; i < count; ++i) {
            if (requestTargets[i].parent == armed.parent && requestTargets[i].name == armed.name)
                return true;
        }
        return false;
    };
    bool aboutArmedName = count == 0 || matches(state.armed);
    for (const auto& earlier : state.earlierArmed) {
        aboutArmedName = aboutArmedName || matches(earlier);
    }
    int baseline = 0;
    if (aboutArmedName && state.expiresAt >= now && state.baselineErr > 0 &&
        state.pendingCount > 0) {
        baseline = state.baselineErr;
        state.pendingCount--;
    }
    *erase = state.pendingCount == 0 || state.expiresAt < now;
    return baseline;
}

}  // namespace fusehide
