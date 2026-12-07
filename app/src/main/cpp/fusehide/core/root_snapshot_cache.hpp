// Copyright (C) 2026 XiaoTong6666
// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "fusehide/core/state.hpp"

#include <dirent.h>

namespace fusehide {

// What a cached root listing was read under: the FUSE session, the generations FuseHide bumps for
// rule, package-set and FUSE root mutations, and the lower directory's identity and change times (a
// root entry created, removed or renamed outside FUSE bumps no generation but changes the
// directory).
struct RootSnapshotStamp {
    SessionToken session;
    uint64_t configGeneration = 0;
    uint64_t packageSetGeneration = 0;
    uint64_t parentGeneration = 0;
    bool dirKnown = false;
    uint64_t dirDev = 0;
    uint64_t dirIno = 0;
    int64_t dirMtimeNs = 0;
    int64_t dirCtimeNs = 0;
};

// Whether a listing cached under cached may be served under live.
inline bool RootSnapshotStampMatches(const RootSnapshotStamp& cached,
                                     const RootSnapshotStamp& live) {
    return cached.configGeneration == live.configGeneration &&
           cached.packageSetGeneration == live.packageSetGeneration &&
           cached.parentGeneration == live.parentGeneration && cached.dirKnown && live.dirKnown &&
           cached.dirDev == live.dirDev && cached.dirIno == live.dirIno &&
           cached.dirMtimeNs == live.dirMtimeNs && cached.dirCtimeNs == live.dirCtimeNs;
}

// The current stamp of the root directory open as dirp (dirp may be null).
RootSnapshotStamp SampleRootSnapshotStamp(DIR* dirp);

// The FUSE Wrapper checks that this is a visible storage-root path. An empty
// path disables caching; nested directories must never be cached here.
template <typename Entries>
std::optional<Entries> LookupRootSnapshotCache(uint32_t uid, std::string_view canonicalRootPath,
                                               const std::shared_ptr<const CompiledHideRule>& rule,
                                               DIR* dirp);

// stamp: SampleRootSnapshotStamp of the directory, taken before the hide rule was resolved and the
// entries were read, so a change that lands meanwhile leaves the stored listing stale (a later
// lookup misses) instead of stamping the old listing with the new state.
template <typename Entries>
void MaybeStoreRootSnapshotCache(uint32_t uid, std::string_view canonicalRootPath,
                                 const std::shared_ptr<const CompiledHideRule>& rule,
                                 const RootSnapshotStamp& stamp, const Entries& entries);

// Root mutations are invalidated only after a successful FUSE reply.
void BumpRootSnapshotParentGeneration(const char* reason);
void TrackPendingRootSnapshotMutation(fuse_req_t req, const char* opName);
std::optional<const char*> TakePendingRootSnapshotMutation(fuse_req_t req);

}  // namespace fusehide
