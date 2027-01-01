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

#include "fusehide/core/state.hpp"

namespace fusehide {

class HiddenPathPolicy final {
   public:
    static bool IsTestHiddenUid(uint32_t uid);
    static bool ShouldHideTestPath(uint32_t uid, std::string_view path);
    static bool IsConfiguredHiddenRootEntryName(std::string_view name);
    static bool IsConfiguredHiddenRootEntryName(uint32_t uid, std::string_view name);
    static bool IsHiddenRootEntryName(std::string_view name);
    static bool IsHiddenRootEntryName(uint32_t uid, std::string_view name);
    static bool IsAnyHiddenSubtreePath(std::string_view path);
    static bool IsAnyHiddenSubtreePath(uint32_t uid, std::string_view path);
    static bool IsAnyHiddenSubtreePath(const CompiledHideRule& rule, std::string_view path);
    static bool IsExactHiddenTargetPath(std::string_view path);
    static bool IsExactHiddenTargetPath(uint32_t uid, std::string_view path);
    static bool IsHiddenRootDirectoryPath(std::string_view path);
    static std::string JoinPathComponent(std::string_view parent, std::string_view child);
    static bool ShouldFilterHiddenRootDirent(uint32_t uid, uint64_t ino, std::string_view name,
                                             bool requireParentMatch);
    // lookup(parent, name) names a hidden root entry: parent is a storage root of this session.
    static bool IsHiddenRootEntryLookup(uint32_t uid, uint64_t parent, std::string_view name);
};

// Android user id from a /storage/emulated/<user> name, and the emulated root of a user.
std::optional<uint32_t> AndroidUserIdFromName(std::string_view name);
std::optional<uint32_t> EmulatedUserIdForRoot(std::string_view root);
bool IsEmulatedUserRoot(std::string_view root);
std::string EmulatedRootForUser(uint32_t userId);
// A session's single root-parent slot may be claimed by a public root or by the emulated root of
// the daemon's own user, never by another user's /storage/emulated/<n> seen through it.
bool MayClaimSessionRoot(std::string_view rootPath, uint32_t ownUserId);
// A child of an emulated session's FUSE_ROOT_ID (/storage/emulated) named after an Android user:
// the path it stands for, and whether it is the daemon's own root (only that one is claimed as the
// session's root slot from this lookup). sessionRoot is the root the session registered from its
// source path; another user's child is named only when that is the own /storage/emulated/<user>.
struct EmulatedRootChild {
    std::string path;
    bool ownRoot = false;
};
std::optional<EmulatedRootChild> EmulatedRootChildForName(std::string_view name, uint32_t ownUserId,
                                                          std::string_view sessionRoot);
// The configured root entry names a config reload invalidates under a tracked inode: none unless
// the inode is a user root other than the session's root slot (slotRoot has its own sweep).
std::vector<std::string> ReloadEntryNamesForTrackedRoot(const CompiledHideRule* rule, uint64_t ino,
                                                        std::string_view path, uint64_t slotRoot);
// The storage root a root-slot claim from a lookup stands for: the root of a MediaProvider path
// that names a direct entry of it (/storage/emulated/<user>/<name>), nothing for any other path.
std::optional<std::string> RootPathForRootChildPath(std::string_view childPath);
// Whether a reload sweeps every entry of the user root ino names: it is one and the rule hides
// all there.
bool ReloadSweepsTrackedRoot(const CompiledHideRule* rule, uint64_t ino, std::string_view path,
                             uint64_t slotRoot);
// The visible root a FUSE session serves, from the source path MediaProvider started it on
// (empty when unrecognised), for a daemon serving Android user ownUserId.
std::string SessionRootPathForSource(std::string_view sourcePath, uint32_t ownUserId);
// The visible root a FUSE mountpoint from /proc/self/mountinfo stands for in this daemon.
std::optional<std::string> ExpectedRootForFuseMount(std::string_view mountpoint,
                                                    uint32_t ownUserId);
std::string NormalizeRelativeHiddenPath(std::string_view path);
void CompileHiddenTargetSets(CompiledHideRule& rule);
std::string CanonicalizeHiddenEntryNameForMatch(std::string_view name);
std::string CanonicalizeRelativeHiddenPathForMatch(std::string_view path);
std::optional<std::string> RelativePathForVisibleRoot(std::string_view path);
// path as a vfat or exFAT volume opens it: both drop the dots at the end of a name, so
// Download/private. is Download/private there. Nothing when path is on another file system, where
// such a name is a file of its own, or when it has no such dots.
std::optional<std::string> PathWithoutIgnoredDots(std::string_view path);
// After a rename of fromRelative to toRelative (both relative to the storage root), adds to config
// the hidden targets the rename moved: every root entry name or relative path at or below
// fromRelative, at the same place below toRelative. Returns whether config gained a target.
bool AddRenamedHiddenTargets(HideConfig* config, std::string_view fromRelative,
                             std::string_view toRelative);
bool MatchesRelativeHiddenPathList(std::string_view relativePath, bool exactOnly);
bool IsWildcardRootEntryCandidate(std::string_view name);
bool IsWildcardRootEntryCandidate(std::string_view name, std::string_view rootPath);
bool HideAllForStorageRoot(const CompiledHideRule& rule, std::string_view rootPath);
bool IsWildcardRootEntryCandidate(const CompiledHideRule& rule, std::string_view name,
                                  std::string_view rootPath);
bool ShouldHideWildcardRootEntryByParent(uint64_t parent, uint64_t rootParent,
                                         std::string_view name);
bool IsParentOfExactHiddenTargetPath(uint32_t uid, std::string_view path);
bool IsParentOfExactHiddenTargetPath(std::string_view path);
// Pure rule-snapshot overload. Safe to call while holding SessionTracking::mutex;
// never resolves a UID or touches PackageManager/JNI.
bool IsParentOfExactHiddenTargetPath(const CompiledHideRule& rule, std::string_view path);

struct DirChild {
    std::string_view name;
    bool isDirectory;
};
// st_nlink of directory dirPath as a uid with rule should see it: a directory's link count is 2
// plus its subdirectories, so each hidden subdirectory is taken off (never below 2). A count
// below 2 (file systems that do not count links) is returned unchanged.
uint32_t DirNlinkWithoutHiddenChildren(const CompiledHideRule& rule, std::string_view dirPath,
                                       uint32_t nlink, const std::vector<DirChild>& children);

// How an attr reply for a directory must go out. The kernel caches attrs per inode for every uid,
// so a parent of any rule's hidden target is never cached (uncache), and its st_nlink is reduced
// only for a uid whose own rule hides the target (adjustNlink). A directory reply whose path is not
// known (path null: a pf_setattr reply) is never cached either while any rule hides something, so
// the next stat comes through pf_getattr. anyRule is the union of all rules, uidRule the caller's
// rule; either may be null.
struct DirAttrPlan {
    bool uncache;
    bool adjustNlink;
};
// setattrReply: the reply comes from pf_setattr (pf_getattr is hooked and not running); only such a
// reply is planned without a path.
DirAttrPlan PlanDirAttrReply(const CompiledHideRule* anyRule, const CompiledHideRule* uidRule,
                             const std::string* path, bool isDirectory, bool setattrReply);

// The path a directory attr reply is about: the getattr's tracked path when known, else (a
// pf_setattr reply, whose inode the reply hook does not see) the path of the lower lstat() that
// pf_setattr made right before replying, when it is the same inode (ino, dev).
std::optional<std::string> DirAttrReplyPath(const std::optional<std::string>& trackedPath,
                                            const LowerDirStat& lastLstat, uint64_t ino,
                                            uint64_t dev);

// How a READDIRPLUS record for child path goes out. The kernel stores a record's attrs in the
// child's inode whatever its attr_valid (fuse_direntplus_link), where any uid's statx with
// AT_STATX_DONT_SYNC reads them: a hide-affected child is never cached (uncache), and a directory
// parent of a target the caller's own rule hides carries the reduced st_nlink (adjustNlink).
struct DirentplusRecordPlan {
    bool uncache;
    bool adjustNlink;
};
DirentplusRecordPlan PlanDirentplusRecord(const CompiledHideRule* anyRule,
                                          const CompiledHideRule* uidRule, const std::string& path,
                                          bool isDirectory);

// A tracked path whose cached kernel state must be dropped when the rules change: a hidden
// subtree path, or a parent whose st_nlink counts a hidden target.
bool IsHideAffectedPath(const CompiledHideRule& rule, std::string_view path);

}  // namespace fusehide
