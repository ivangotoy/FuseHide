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
};

// Android user id from a /storage/emulated/<user> name, and the emulated root of a user.
std::optional<uint32_t> AndroidUserIdFromName(std::string_view name);
std::optional<uint32_t> EmulatedUserIdForRoot(std::string_view root);
bool IsEmulatedUserRoot(std::string_view root);
std::string EmulatedRootForUser(uint32_t userId);
// A session's single root-parent slot may be claimed by a public root or by the emulated root of
// the daemon's own user, never by another user's /storage/emulated/<n> seen through it.
bool MayClaimSessionRoot(std::string_view rootPath, uint32_t ownUserId);
// The visible root a FUSE session serves, from the source path MediaProvider started it on
// (empty when unrecognised), for a daemon serving Android user ownUserId.
std::string SessionRootPathForSource(std::string_view sourcePath, uint32_t ownUserId);
// The visible root a FUSE mountpoint from /proc/self/mountinfo stands for in this daemon.
std::optional<std::string> ExpectedRootForFuseMount(std::string_view mountpoint, uint32_t ownUserId);
std::string NormalizeRelativeHiddenPath(std::string_view path);
void CompileHiddenTargetSets(CompiledHideRule& rule);
std::string CanonicalizeHiddenEntryNameForMatch(std::string_view name);
std::string CanonicalizeRelativeHiddenPathForMatch(std::string_view path);
std::optional<std::string> RelativePathForVisibleRoot(std::string_view path);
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

}  // namespace fusehide
