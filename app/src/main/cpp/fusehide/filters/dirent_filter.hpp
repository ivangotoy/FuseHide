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

#include "fusehide/policy/path_policy.hpp"

namespace fusehide {

struct FilteredDirentMatch {
    std::string name;
    uint64_t ino = 0;
};

// The FUSE nodeid a listing record names (0 when the record carries none). record points at a
// fuse_direntplus (plus) or a fuse_dirent. fuse_dirent.ino is the lower st_ino (libfuse
// fuse_add_direntry_plus) or FUSE_UNKNOWN_INO (MediaProvider's plain readdir), never a nodeid;
// a READDIRPLUS record carries the nodeid at the start of its fuse_entry_out.
inline uint64_t ListingRecordNodeId(const char* record, bool plus) {
    if (!plus)
        return 0;
    uint64_t nodeId = 0;
    std::memcpy(&nodeId, record, sizeof(nodeId));
    return nodeId;
}

class DirentFilter final {
   public:
    static bool BuildFilteredDirentPayload(const char* data, size_t size, uint32_t uid,
                                           uint64_t ino, std::vector<char>* out,
                                           size_t* removedCount, bool requireParentMatch = true);
    static bool BuildFilteredDirentplusPayload(const char* data, size_t size, uint32_t uid,
                                               uint64_t ino, std::vector<char>* out,
                                               size_t* removedCount,
                                               bool requireParentMatch = true);
};

bool AlignDirentName(size_t nameLen, size_t* alignedSize);
bool FuseDirentRecordSize(const fuse_dirent* dirent, size_t available, size_t* recordSize);
bool FuseDirentplusRecordSize(const fuse_dirent* dirent, size_t available, size_t* recordSize);

// READDIRPLUS can install positive dentries into the kernel without ever
// calling fuse_reply_entry(). The dcache is shared by all UIDs, so even
// entries visible to this caller must not be cached if another UID hides them.
// uid is the caller the page goes to (0: unknown); visibleNlink gives a directory's st_nlink
// without the subdirectories a rule hides.
// Return false for non-plus, malformed, or unchanged pages.
using VisibleDirNlinkFn = uint32_t (*)(const CompiledHideRule& rule, const std::string& path,
                                       uint32_t nlink);
bool BuildUncachedSensitiveDirentplusPayload(const char* data, size_t size,
                                             std::string_view parentPath, uint32_t uid,
                                             VisibleDirNlinkFn visibleNlink, std::vector<char>* out,
                                             size_t* uncachedCount);

bool ShouldFilterTrackedHiddenDirentInode(uint32_t uid, uint64_t childIno, std::string_view name,
                                          bool parentPathVerified);
bool ShouldFilterDirentForParentPath(uint32_t uid, std::string_view parentPath, uint64_t childIno,
                                     std::string_view name);
bool BuildFilteredDirentPayloadForParentPath(
    const char* data, size_t size, uint32_t uid, std::string_view parentPath,
    std::vector<char>* out, size_t* removedCount,
    std::vector<FilteredDirentMatch>* removedEntries = nullptr);
bool BuildFilteredDirentplusPayloadForParentPath(
    const char* data, size_t size, uint32_t uid, std::string_view parentPath,
    std::vector<char>* out, size_t* removedCount,
    std::vector<FilteredDirentMatch>* removedEntries = nullptr);

}  // namespace fusehide
