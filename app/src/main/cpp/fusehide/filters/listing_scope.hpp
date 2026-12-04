// Copyright (C) 2026 XiaoTong6666
// SPDX-License-Identifier: Apache-2.0
//
// Which directory a listing page's records are judged against. Without the NodeDeleted hook a
// node id is a reusable address and an inode mark can outlive its node (ListingFollowsInodeMarks),
// so records of a listing whose directory path MediaProvider verified are judged by the path
// rules, not by marks. The automatic reply_buf fallback runs when the primary filter removed
// nothing; it judges by the same directory when the request names it.
#pragma once

#include "fusehide/core/state.hpp"
#include "fusehide/policy/path_policy.hpp"

#include <cstdint>

namespace fusehide {

// The listed directory the automatic fallback filters with: the request's, when known (0 = none).
inline uint64_t AutoFallbackListedDir(uint64_t filterIno) {
    return filterIno;
}

// Whether the path rules judge the records of listedDir instead of inode marks: its path is one
// MediaProvider verified and is not inside a subtree hidden from uid (every record there is
// hidden, so marks keep hiding them).
inline bool ListingParentJudgedByPath(uint32_t uid, uint64_t listedDir) {
    if (listedDir == 0)
        return false;
    const auto path = LookupVerifiedTrackedPathForInode(listedDir);
    return path.has_value() && !HiddenPathPolicy::IsAnyHiddenSubtreePath(uid, *path);
}

}  // namespace fusehide
