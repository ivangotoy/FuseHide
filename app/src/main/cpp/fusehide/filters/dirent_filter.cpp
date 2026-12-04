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

#include "fusehide/filters/dirent_filter.hpp"
#include "fusehide/filters/listing_scope.hpp"
#include "fusehide/filters/sensitive_direntplus_cache.hpp"

namespace fusehide {

bool AlignDirentName(size_t nameLen, size_t* alignedSize) {
    // Mirror the FUSE UAPI's 64-bit record alignment, but check the addition before applying it:
    // https://android.googlesource.com/kernel/common/+/2837d873ec71152d7599676357d34f94764f061b/include/uapi/linux/fuse.h#1062
    constexpr size_t kAlignment = sizeof(uint64_t);
    if (alignedSize == nullptr || nameLen > SIZE_MAX - (kAlignment - 1)) {
        return false;
    }
    *alignedSize = (nameLen + kAlignment - 1) & ~(kAlignment - 1);
    return true;
}

bool FuseDirentRecordSize(const fuse_dirent* dirent, size_t available, size_t* recordSize) {
    constexpr size_t kHeaderSize = offsetof(fuse_dirent, name);
    if (dirent == nullptr || recordSize == nullptr || available < kHeaderSize ||
        dirent->namelen > available - kHeaderSize) {
        return false;
    }
    size_t alignedNameSize = 0;
    if (!AlignDirentName(dirent->namelen, &alignedNameSize) ||
        alignedNameSize > available - kHeaderSize) {
        return false;
    }
    *recordSize = kHeaderSize + alignedNameSize;
    return true;
}

bool FuseDirentplusRecordSize(const fuse_dirent* dirent, size_t available, size_t* recordSize) {
    constexpr size_t kHeaderSize = kFuseEntryOutWireSize + offsetof(fuse_dirent, name);
    if (dirent == nullptr || recordSize == nullptr || available < kHeaderSize ||
        dirent->namelen > available - kHeaderSize) {
        return false;
    }
    size_t alignedNameSize = 0;
    if (!AlignDirentName(dirent->namelen, &alignedNameSize) ||
        alignedNameSize > available - kHeaderSize) {
        return false;
    }
    *recordSize = kHeaderSize + alignedNameSize;
    return true;
}

bool BuildUncachedSensitiveDirentplusPayload(const char* data, size_t size,
                                             std::string_view parentPath, uint32_t uid,
                                             VisibleDirNlinkFn visibleNlink, std::vector<char>* out,
                                             size_t* uncachedCount) {
    if (data == nullptr || size == 0 || parentPath.empty() || out == nullptr ||
        uncachedCount == nullptr || visibleNlink == nullptr) {
        return false;
    }
    const auto anyRule = RuleForAnyPackage();
    if (!anyRule)
        return false;
    std::shared_ptr<const CompiledHideRule> uidRule;
    if (uid != 0 && HiddenPathPolicy::IsTestHiddenUid(uid))
        uidRule = BorrowHideRuleForUid(uid);

    // a hidden target's parent too: its cached attrs would carry the hidden st_nlink
    return RewriteSensitiveDirentplusPage(std::span<const char>(data, size), parentPath,
                                          anyRule.get(), uidRule.get(), visibleNlink, out,
                                          uncachedCount);
}

bool ShouldFilterTrackedHiddenDirentInode(uint32_t uid, uint64_t childIno, std::string_view name,
                                          bool parentPathVerified) {
    if (!HiddenPathPolicy::IsTestHiddenUid(uid) || childIno == 0) {
        return false;
    }
    // A listing record's node may be a new node at a reused address that still carries a dead
    // node's mark; without NodeDeleted nothing drops that mark first (MarkRefutedByReply).
    if (!ListingFollowsInodeMarks(gOriginalNodeDeleted.get() != nullptr, parentPathVerified)) {
        return false;
    }
    if (!IsTrackedHiddenSubtreeInode(uid, childIno)) {
        return false;
    }
    DebugLogPrint(4, "FUSE", "filter dirent by tracked inode uid=%u child=%s name=%s",
                  static_cast<unsigned>(uid), InodePath(childIno).c_str(),
                  DebugPreview(name).c_str());
    return true;
}

bool ShouldFilterDirentForParentPath(uint32_t uid, std::string_view parentPath, uint64_t childIno,
                                     std::string_view name) {
    if (!HiddenPathPolicy::IsTestHiddenUid(uid)) {
        return false;
    }
    // Prefer exact inode matches when a hidden child inode is already known, then fall back to
    // exact path matching for the recovered visible parent directory. That parent is the last one
    // seen, not a verified path of this listing.
    if (ShouldFilterTrackedHiddenDirentInode(uid, childIno, name, false)) {
        return true;
    }
    const std::string childPath = HiddenPathPolicy::JoinPathComponent(parentPath, name);
    return HiddenPathPolicy::IsExactHiddenTargetPath(uid, childPath);
}

bool DirentFilter::BuildFilteredDirentPayload(const char* data, size_t size, uint32_t uid,
                                              uint64_t ino, std::vector<char>* out,
                                              size_t* removedCount, bool requireParentMatch) {
    if (data == nullptr || size == 0 || out == nullptr || removedCount == nullptr) {
        return false;
    }

    out->clear();
    out->reserve(size);
    size_t offset = 0;
    size_t removed = 0;
    const bool parentPathVerified = ListingParentJudgedByPath(uid, ino);
    while (offset <= size && size - offset >= offsetof(fuse_dirent, name)) {
        const auto* dirent = reinterpret_cast<const fuse_dirent*>(data + offset);
        size_t recordSize = 0;
        if (!FuseDirentRecordSize(dirent, size - offset, &recordSize)) {
            return false;
        }
        const std::string_view name(dirent->name, dirent->namelen);
        if (ShouldFilterTrackedHiddenDirentInode(uid, ListingRecordNodeId(data + offset, false),
                                                 name, parentPathVerified) ||
            HiddenPathPolicy::ShouldFilterHiddenRootDirent(uid, ino, name, requireParentMatch)) {
            removed++;
        } else {
            out->insert(out->end(), data + offset, data + offset + recordSize);
        }
        offset += recordSize;
    }
    if (offset != size) {
        return false;
    }
    *removedCount = removed;
    return removed != 0;
}

bool BuildFilteredDirentPayloadForParentPath(const char* data, size_t size, uint32_t uid,
                                             std::string_view parentPath, std::vector<char>* out,
                                             size_t* removedCount,
                                             std::vector<FilteredDirentMatch>* removedEntries) {
    if (data == nullptr || size == 0 || out == nullptr || removedCount == nullptr ||
        parentPath.empty()) {
        return false;
    }

    out->clear();
    out->reserve(size);
    size_t offset = 0;
    size_t removed = 0;
    while (offset <= size && size - offset >= offsetof(fuse_dirent, name)) {
        const auto* dirent = reinterpret_cast<const fuse_dirent*>(data + offset);
        size_t recordSize = 0;
        if (!FuseDirentRecordSize(dirent, size - offset, &recordSize)) {
            return false;
        }
        const std::string_view name(dirent->name, dirent->namelen);
        if (ShouldFilterDirentForParentPath(uid, parentPath,
                                            ListingRecordNodeId(data + offset, false), name)) {
            removed++;
            if (removedEntries != nullptr) {
                removedEntries->push_back(FilteredDirentMatch{
                    std::string(name), ListingRecordNodeId(data + offset, false)});
            }
        } else {
            out->insert(out->end(), data + offset, data + offset + recordSize);
        }
        offset += recordSize;
    }
    if (offset != size) {
        return false;
    }
    *removedCount = removed;
    return removed != 0;
}

bool DirentFilter::BuildFilteredDirentplusPayload(const char* data, size_t size, uint32_t uid,
                                                  uint64_t ino, std::vector<char>* out,
                                                  size_t* removedCount, bool requireParentMatch) {
    if (data == nullptr || size == 0 || out == nullptr || removedCount == nullptr) {
        return false;
    }

    out->clear();
    out->reserve(size);
    size_t offset = 0;
    size_t removed = 0;
    const bool parentPathVerified = ListingParentJudgedByPath(uid, ino);
    constexpr size_t kHeaderSize = kFuseEntryOutWireSize + offsetof(fuse_dirent, name);
    while (offset <= size && size - offset >= kHeaderSize) {
        const auto* dirent =
            reinterpret_cast<const fuse_dirent*>(data + offset + kFuseEntryOutWireSize);
        size_t recordSize = 0;
        if (!FuseDirentplusRecordSize(dirent, size - offset, &recordSize)) {
            return false;
        }
        const std::string_view name(dirent->name, dirent->namelen);
        if (ShouldFilterTrackedHiddenDirentInode(uid, ListingRecordNodeId(data + offset, true),
                                                 name, parentPathVerified) ||
            HiddenPathPolicy::ShouldFilterHiddenRootDirent(uid, ino, name, requireParentMatch)) {
            removed++;
        } else {
            out->insert(out->end(), data + offset, data + offset + recordSize);
        }
        offset += recordSize;
    }
    if (offset != size) {
        return false;
    }
    *removedCount = removed;
    return removed != 0;
}

bool BuildFilteredDirentplusPayloadForParentPath(const char* data, size_t size, uint32_t uid,
                                                 std::string_view parentPath,
                                                 std::vector<char>* out, size_t* removedCount,
                                                 std::vector<FilteredDirentMatch>* removedEntries) {
    if (data == nullptr || size == 0 || out == nullptr || removedCount == nullptr ||
        parentPath.empty()) {
        return false;
    }

    out->clear();
    out->reserve(size);
    size_t offset = 0;
    size_t removed = 0;
    constexpr size_t kHeaderSize = kFuseEntryOutWireSize + offsetof(fuse_dirent, name);
    while (offset <= size && size - offset >= kHeaderSize) {
        const auto* dirent =
            reinterpret_cast<const fuse_dirent*>(data + offset + kFuseEntryOutWireSize);
        size_t recordSize = 0;
        if (!FuseDirentplusRecordSize(dirent, size - offset, &recordSize)) {
            return false;
        }
        const std::string_view name(dirent->name, dirent->namelen);
        if (ShouldFilterDirentForParentPath(uid, parentPath,
                                            ListingRecordNodeId(data + offset, true), name)) {
            removed++;
            if (removedEntries != nullptr) {
                removedEntries->push_back(FilteredDirentMatch{
                    std::string(name), ListingRecordNodeId(data + offset, true)});
            }
        } else {
            out->insert(out->end(), data + offset, data + offset + recordSize);
        }
        offset += recordSize;
    }
    if (offset != size) {
        return false;
    }
    *removedCount = removed;
    return removed != 0;
}

}  // namespace fusehide
