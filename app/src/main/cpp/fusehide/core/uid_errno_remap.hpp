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

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <string>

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
};

// Returns the errno to report in place of err (0 = keep err) and uses up one pending remap.
// requestTargets/count name the targets of the request being answered (count 0 = unknown).
// *erase tells the caller to drop the state.
inline int ConsumeUidErrRemap(UidErrRemapState& state, std::chrono::steady_clock::time_point now,
                              const RemapTarget* requestTargets, size_t count, bool* erase) {
    (void)requestTargets;
    (void)count;
    int baseline = 0;
    if (state.expiresAt >= now && state.baselineErr > 0 && state.pendingCount > 0) {
        baseline = state.baselineErr;
        state.pendingCount--;
    }
    *erase = state.pendingCount == 0 || state.expiresAt < now;
    return baseline;
}

}  // namespace fusehide
