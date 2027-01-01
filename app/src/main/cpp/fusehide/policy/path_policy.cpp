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

#include "fusehide/policy/path_policy.hpp"

#include "fusehide/policy/casefold_alias.hpp"

#include <algorithm>
#include <cctype>
#include <initializer_list>

namespace fusehide {

namespace {

// True when value is hex-digit groups of the given lengths joined by single dashes.
bool IsHexGroups(std::string_view value, std::initializer_list<size_t> groups) {
    size_t pos = 0;
    for (const size_t length : groups) {
        if (pos != 0) {
            if (pos >= value.size() || value[pos] != '-')
                return false;
            ++pos;
        }
        for (const size_t end = pos + length; pos < end; ++pos) {
            if (pos >= value.size() || !std::isxdigit(static_cast<unsigned char>(value[pos])))
                return false;
        }
    }
    return pos == value.size();
}

// vold's id of a public volume without a filesystem UUID: public:<major>,<minor>.
bool IsVoldPublicId(std::string_view value) {
    constexpr std::string_view prefix = "public:";
    if (!value.starts_with(prefix))
        return false;
    value.remove_prefix(prefix.size());
    const size_t comma = value.find(',');
    if (comma == std::string_view::npos || comma == 0 || comma + 1 == value.size())
        return false;
    for (size_t i = 0; i < value.size(); ++i) {
        if (i != comma && (value[i] < '0' || value[i] > '9'))
            return false;
    }
    return true;
}

}  // namespace

std::optional<uint32_t> AndroidUserIdFromName(std::string_view name) {
    // UserHandle ids: decimal, no sign, no leading zero (UserManager caps them near 21474).
    if (name.empty() || name.size() > 6 || (name.size() > 1 && name[0] == '0'))
        return std::nullopt;
    uint32_t value = 0;
    for (const char ch : name) {
        if (ch < '0' || ch > '9')
            return std::nullopt;
        value = value * 10 + static_cast<uint32_t>(ch - '0');
    }
    return value;
}

std::optional<uint32_t> EmulatedUserIdForRoot(std::string_view root) {
    // /storage/emulated/<user>, or an adopted volume's /storage/<36-char fsUuid>/<user>
    constexpr std::string_view prefix = "/storage/";
    if (!root.starts_with(prefix))
        return std::nullopt;
    const std::string_view rest = root.substr(prefix.size());
    const size_t slash = rest.find('/');
    if (slash == std::string_view::npos)
        return std::nullopt;
    const std::string_view volume = rest.substr(0, slash);
    if (volume != "emulated" && !IsHexGroups(volume, {8, 4, 4, 4, 12}))
        return std::nullopt;
    return AndroidUserIdFromName(rest.substr(slash + 1));
}

bool IsEmulatedUserRoot(std::string_view root) {
    return EmulatedUserIdForRoot(root).has_value();
}

std::string EmulatedRootForUser(uint32_t userId) {
    return "/storage/emulated/" + std::to_string(userId);
}

bool MayClaimSessionRoot(std::string_view rootPath, uint32_t ownUserId) {
    const auto user = EmulatedUserIdForRoot(rootPath);
    return !user || *user == ownUserId;
}

std::optional<EmulatedRootChild> EmulatedRootChildForName(std::string_view name, uint32_t ownUserId,
                                                          std::string_view sessionRoot) {
    const std::string canonical = CanonicalizeHiddenEntryNameForMatch(name);
    if (canonical == std::to_string(ownUserId))
        return EmulatedRootChild{EmulatedRootForUser(ownUserId), true};
    // A clone profile's volume is served in a second session of this daemon on the same
    // /storage/emulated source; its tree is another user's child of FUSE_ROOT_ID.
    if (sessionRoot != EmulatedRootForUser(ownUserId))
        return std::nullopt;
    const auto user = AndroidUserIdFromName(canonical);
    if (!user)
        return std::nullopt;
    return EmulatedRootChild{EmulatedRootForUser(*user), false};
}

namespace {
bool IsUserRootOutsideSlot(const CompiledHideRule* rule, uint64_t ino, std::string_view path,
                           uint64_t slotRoot) {
    if (rule == nullptr || ino == 0 || ino == slotRoot || !IsEmulatedUserRoot(path))
        return false;
    const auto root = VisibleStorageRootForPath(path);
    return root && *root == path;
}
}  // namespace

std::vector<std::string> ReloadEntryNamesForTrackedRoot(const CompiledHideRule* rule, uint64_t ino,
                                                        std::string_view path, uint64_t slotRoot) {
    if (!IsUserRootOutsideSlot(rule, ino, path, slotRoot))
        return {};
    return rule->hiddenRootEntryNames;
}

bool ReloadSweepsTrackedRoot(const CompiledHideRule* rule, uint64_t ino, std::string_view path,
                             uint64_t slotRoot) {
    return IsUserRootOutsideSlot(rule, ino, path, slotRoot) && HideAllForStorageRoot(*rule, path);
}

std::optional<std::string> RootPathForRootChildPath(std::string_view childPath) {
    const auto root = VisibleStorageRootForPath(childPath);
    if (!root || childPath.size() <= root->size() + 1 || childPath[root->size()] != '/' ||
        childPath.find('/', root->size() + 1) != std::string_view::npos)
        return std::nullopt;
    return std::string(*root);
}

std::string SessionRootPathForSource(std::string_view sourcePath, uint32_t ownUserId) {
    const std::string user = std::to_string(ownUserId);
    const std::string ownRoot = EmulatedRootForUser(ownUserId);
    if (sourcePath == "/storage/emulated" || sourcePath == ownRoot ||
        sourcePath == "/data/media/" + user || sourcePath == "/mnt/user/" + user + "/primary" ||
        sourcePath == "/mnt/user/" + user + "/emulated/" + user)
        return ownRoot;
    if (sourcePath.starts_with("/mnt/media_rw/"))
        return "/storage/" + std::string(sourcePath.substr(sizeof("/mnt/media_rw/") - 1));
    if (sourcePath.starts_with("/storage/"))
        return std::string(sourcePath);
    return {};
}

std::optional<std::string> ExpectedRootForFuseMount(std::string_view path, uint32_t ownUserId) {
    // Each user's mounts are served by that user's own daemon: count only this one's.
    const std::string userMounts = "/mnt/user/" + std::to_string(ownUserId) + "/";
    if (path == "/storage/emulated" || path == userMounts + "emulated")
        return EmulatedRootForUser(ownUserId);
    if (const auto root = VisibleStorageRootForPath(path); root && *root == path)
        return MayClaimSessionRoot(*root, ownUserId) ? std::optional<std::string>(*root)
                                                     : std::nullopt;
    if (path.starts_with(userMounts)) {
        const std::string storageRoot = "/storage/" + std::string(path.substr(userMounts.size()));
        if (const auto root = VisibleStorageRootForPath(storageRoot);
            root && *root == storageRoot && MayClaimSessionRoot(storageRoot, ownUserId))
            return storageRoot;
    }
    return std::nullopt;
}

std::optional<std::string_view> VisibleStorageRootForPath(std::string_view path) {
    // Every Android user's emulated tree: /storage/emulated/<user> (one FUSE daemon per user).
    constexpr std::string_view emulated = "/storage/emulated/";
    if (path.starts_with(emulated)) {
        const size_t nameEnd = std::min(path.find('/', emulated.size()), path.size());
        if (AndroidUserIdFromName(path.substr(emulated.size(), nameEnd - emulated.size())))
            return path.substr(0, nameEnd);
        return std::nullopt;
    }

    // Public volumes (vold PublicVolume: vfat/exFAT only) mount at /storage/<fsUuid>, XXXX-XXXX, or
    // without a UUID at /storage/public:<major>,<minor>. An adopted volume's emulated storage is
    // /storage/<8-4-4-4-12 fsUuid>/<user>. A 16-hex-digit serial or a 36-character UUID without a
    // user child are OEM public-volume shapes stock vold does not produce; they stay recognised.
    constexpr std::string_view prefix = "/storage/";
    if (!path.starts_with(prefix))
        return std::nullopt;
    const size_t nameEnd = std::min(path.find('/', prefix.size()), path.size());
    const std::string_view volume = path.substr(prefix.size(), nameEnd - prefix.size());
    if (IsHexGroups(volume, {8, 4, 4, 4, 12}) && nameEnd < path.size()) {
        const size_t userEnd = std::min(path.find('/', nameEnd + 1), path.size());
        if (AndroidUserIdFromName(path.substr(nameEnd + 1, userEnd - nameEnd - 1)))
            return path.substr(0, userEnd);
    }
    if (IsHexGroups(volume, {4, 4}) || IsHexGroups(volume, {16}) ||
        IsHexGroups(volume, {8, 4, 4, 4, 12}) || IsVoldPublicId(volume))
        return path.substr(0, nameEnd);
    return std::nullopt;
}

namespace {

void FoldAsciiForMatch(std::string* value) {
    if (value == nullptr) {
        return;
    }
    if (HasCasefoldAsciiAlias(*value))
        *value = FoldCasefoldAsciiAliases(*value);
    for (char& ch : *value) {
        const auto byte = static_cast<unsigned char>(ch);
        if (byte < 0x80u) {
            ch = static_cast<char>(std::tolower(byte));
        }
    }
}

std::optional<std::string_view> RelativePathViewForVisibleRoot(std::string_view path) {
    const auto root = VisibleStorageRootForPath(path);
    if (!root)
        return std::nullopt;
    return path.size() == root->size() ? std::string_view() : path.substr(root->size() + 1);
}

}  // namespace

std::string NormalizeRelativeHiddenPath(std::string_view path) {
    size_t begin = 0;
    size_t end = path.size();
    while (begin < end && path[begin] == '/') {
        begin++;
    }
    while (end > begin && path[end - 1] == '/') {
        end--;
    }

    bool needsCollapse = false;
    for (size_t i = begin + 1; i < end; ++i) {
        if (path[i] == '/' && path[i - 1] == '/') {
            needsCollapse = true;
            break;
        }
    }
    if (!needsCollapse) {
        return std::string(path.substr(begin, end - begin));
    }

    std::string normalized(path.substr(begin, end - begin));
    char* data = normalized.data();
    size_t writePos = 0;
    bool previousSlash = false;
    for (size_t readPos = 0; readPos < normalized.size(); ++readPos) {
        const char ch = data[readPos];
        if (ch == '/') {
            if (previousSlash) {
                continue;
            }
            previousSlash = true;
        } else {
            previousSlash = false;
        }
        data[writePos++] = ch;
    }
    normalized.resize(writePos);
    return normalized;
}

std::string CanonicalizeHiddenEntryNameForMatch(std::string_view name) {
    std::string canonical(name);
    UnicodePolicy::RewriteString(canonical);
    FoldAsciiForMatch(&canonical);
    return canonical;
}

std::string CanonicalizeRelativeHiddenPathForMatch(std::string_view path) {
    std::string canonical(path);
    UnicodePolicy::RewriteString(canonical);
    canonical = NormalizeRelativeHiddenPath(canonical);
    if (canonical.empty()) {
        return canonical;
    }
    FoldAsciiForMatch(&canonical);
    return canonical;
}

// Fills the canonical lookup sets of rule from its hiddenRootEntryNames and hiddenRelativePaths;
// a one-component relative path is added to the root names.
void CompileHiddenTargetSets(CompiledHideRule& rule) {
    for (const auto& rootEntryName : rule.hiddenRootEntryNames) {
        const std::string canonicalRootEntryName =
            CanonicalizeHiddenEntryNameForMatch(rootEntryName);
        if (!canonicalRootEntryName.empty()) {
            rule.hiddenRootEntryNameSet.insert(canonicalRootEntryName);
        }
    }
    for (const auto& hiddenRelativePath : rule.hiddenRelativePaths) {
        const std::string canonicalHiddenRelativePath =
            CanonicalizeRelativeHiddenPathForMatch(hiddenRelativePath);
        if (canonicalHiddenRelativePath.empty()) {
            continue;
        }
        rule.normalizedHiddenRelativePathExactSet.insert(canonicalHiddenRelativePath);
        rule.normalizedHiddenRelativePathPrefixes.push_back(canonicalHiddenRelativePath + "/");
        const size_t slash = canonicalHiddenRelativePath.find('/');
        const std::string_view firstComponent =
            slash == std::string::npos
                ? std::string_view(canonicalHiddenRelativePath)
                : std::string_view(canonicalHiddenRelativePath).substr(0, slash);
        if (!firstComponent.empty()) {
            rule.hiddenRelativePathFirstComponentSet.emplace(firstComponent);
        }
        // One component names a root entry: hide it as that root name too, so the root listing,
        // root invalidation and name-based root checks cover it like a configured root name.
        if (slash == std::string::npos &&
            rule.hiddenRootEntryNameSet.insert(canonicalHiddenRelativePath).second) {
            rule.hiddenRootEntryNames.push_back(NormalizeRelativeHiddenPath(hiddenRelativePath));
        }
        const size_t lastSlash = canonicalHiddenRelativePath.rfind('/');
        if (lastSlash != std::string::npos) {
            rule.exactHiddenTargetParentRelativePathSet.emplace(
                canonicalHiddenRelativePath.substr(0, lastSlash));
        }
    }
}

namespace {
// A volume stock vold mounts is vfat or exFAT. A 16-digit serial or a full UUID is another file
// system (NTFS, ext4, f2fs), which keeps the dots.
bool IsDotDroppingRoot(std::string_view root) {
    constexpr std::string_view prefix = "/storage/";
    if (!root.starts_with(prefix))
        return false;
    root.remove_prefix(prefix.size());
    return IsHexGroups(root, {4, 4}) || IsVoldPublicId(root);
}

std::string_view WithoutTrailingDots(std::string_view name) {
    while (name.ends_with('.'))
        name.remove_suffix(1);
    return name;
}
}  // namespace

std::optional<std::string> PathWithoutIgnoredDots(std::string_view path) {
    if (!path.ends_with('.') && path.find("./") == std::string_view::npos)
        return std::nullopt;
    const auto root = VisibleStorageRootForPath(path);
    if (!root || !IsDotDroppingRoot(*root))
        return std::nullopt;
    std::string out(*root);
    for (size_t begin = root->size(); begin < path.size();) {
        const size_t end = std::min(path.find('/', begin + 1), path.size());
        const auto name = WithoutTrailingDots(path.substr(begin + 1, end - begin - 1));
        // only dots: no entry of such a volume
        if (name.empty() && end > begin + 1)
            return std::nullopt;
        out += '/';
        out += name;
        begin = end;
    }
    return out == path ? std::nullopt : std::optional<std::string>(std::move(out));
}

std::optional<std::string> RelativePathForVisibleRoot(std::string_view path) {
    const auto relativePath = RelativePathViewForVisibleRoot(path);
    if (!relativePath.has_value()) {
        return std::nullopt;
    }
    return NormalizeRelativeHiddenPath(*relativePath);
}

namespace {
std::vector<std::string_view> RelativePathComponents(std::string_view path) {
    std::vector<std::string_view> components;
    size_t begin = 0;
    while (begin < path.size()) {
        size_t end = path.find('/', begin);
        if (end == std::string_view::npos)
            end = path.size();
        if (end > begin)
            components.push_back(path.substr(begin, end - begin));
        begin = end + 1;
    }
    return components;
}

// Adds to paths, once each, the targets of sources at or below fromCanonical (fromDepth
// components) moved below toNormalized.
bool AddMovedTargets(const std::vector<std::string>& sources, std::vector<std::string>* paths,
                     std::string_view fromCanonical, size_t fromDepth,
                     std::string_view toNormalized) {
    std::vector<std::string> moved;
    for (const auto& source : sources) {
        const std::string canonical = CanonicalizeRelativeHiddenPathForMatch(source);
        const bool atOrBelow = canonical == fromCanonical ||
                               (canonical.size() > fromCanonical.size() &&
                                canonical.compare(0, fromCanonical.size(), fromCanonical) == 0 &&
                                canonical[fromCanonical.size()] == '/');
        if (!atOrBelow)
            continue;
        const std::string normalized = NormalizeRelativeHiddenPath(source);
        const auto components = RelativePathComponents(normalized);
        if (components.size() < fromDepth)
            continue;
        std::string target(toNormalized);
        for (size_t i = fromDepth; i < components.size(); ++i) {
            target += '/';
            target.append(components[i]);
        }
        moved.push_back(std::move(target));
    }
    bool changed = false;
    for (auto& target : moved) {
        const std::string canonical = CanonicalizeRelativeHiddenPathForMatch(target);
        const bool present = std::any_of(paths->begin(), paths->end(), [&](const auto& path) {
            return CanonicalizeRelativeHiddenPathForMatch(path) == canonical;
        });
        if (!present) {
            paths->push_back(std::move(target));
            changed = true;
        }
    }
    return changed;
}

// A rule's root entry names and relative paths are both targets; moved ones go to relativePaths
// (a one-component path is compiled as a root entry name).
bool AddMovedRuleTargets(const std::vector<std::string>& rootEntryNames,
                         std::vector<std::string>* relativePaths, std::string_view fromCanonical,
                         size_t fromDepth, std::string_view toNormalized) {
    std::vector<std::string> sources = rootEntryNames;
    sources.insert(sources.end(), relativePaths->begin(), relativePaths->end());
    return AddMovedTargets(sources, relativePaths, fromCanonical, fromDepth, toNormalized);
}
}  // namespace

bool AddRenamedHiddenTargets(HideConfig* config, std::string_view fromRelative,
                             std::string_view toRelative) {
    const std::string fromCanonical = CanonicalizeRelativeHiddenPathForMatch(fromRelative);
    const std::string toNormalized = NormalizeRelativeHiddenPath(toRelative);
    if (config == nullptr || fromCanonical.empty() || toNormalized.empty() ||
        CanonicalizeRelativeHiddenPathForMatch(toNormalized) == fromCanonical)
        return false;
    const size_t fromDepth = RelativePathComponents(fromCanonical).size();
    bool changed = AddMovedRuleTargets(config->hiddenRootEntryNames, &config->hiddenRelativePaths,
                                       fromCanonical, fromDepth, toNormalized);
    for (auto& rule : config->packageRules) {
        changed |= AddMovedRuleTargets(rule.hiddenRootEntryNames, &rule.hiddenRelativePaths,
                                       fromCanonical, fromDepth, toNormalized);
    }
    return changed;
}

// Subtree checks are hot enough that the compiled rule keeps both exact and prefix forms ready,
// leaving this helper to normalize only the runtime path being tested.
bool MatchesRelativeHiddenPathList(const CompiledHideRule& rule, std::string_view relativePath,
                                   bool exactOnly) {
    const std::string normalized = CanonicalizeRelativeHiddenPathForMatch(relativePath);
    if (normalized.empty()) {
        return false;
    }
    if (rule.normalizedHiddenRelativePathExactSet.find(normalized) !=
        rule.normalizedHiddenRelativePathExactSet.end()) {
        return true;
    }
    if (!exactOnly) {
        for (const auto& prefix : rule.normalizedHiddenRelativePathPrefixes) {
            if (normalized.size() > prefix.size() &&
                normalized.compare(0, prefix.size(), prefix) == 0) {
                return true;
            }
        }
    }
    return false;
}

bool MatchesRelativeHiddenPathList(std::string_view relativePath, bool exactOnly) {
    const auto rule = RuleForAnyPackage();
    return rule != nullptr && MatchesRelativeHiddenPathList(*rule, relativePath, exactOnly);
}

bool HideAllForStorageRoot(const CompiledHideRule& rule, std::string_view rootPath) {
    return IsEmulatedUserRoot(rootPath) ? rule.enableHideAllRootEntries
                                        : rule.enableHideAllPublicRootEntries;
}

bool IsWildcardRootEntryCandidate(const CompiledHideRule& rule, std::string_view name,
                                  std::string_view rootPath) {
    if (name.empty() || name == "." || name == "..") {
        return false;
    }
    if (name.find('/') != std::string_view::npos) {
        return false;
    }
    const auto& exemptions = IsEmulatedUserRoot(rootPath)
                                 ? rule.hideAllRootEntriesExemptionSet
                                 : rule.hideAllPublicRootEntriesExemptionSet;
    return exemptions.find(CanonicalizeHiddenEntryNameForMatch(name)) == exemptions.end();
}

bool IsWildcardRootEntryCandidate(std::string_view name) {
    const auto rule = RuleForAnyPackage();
    return rule != nullptr && IsWildcardRootEntryCandidate(*rule, name, kVisibleStorageRoots[0]);
}

bool IsWildcardRootEntryCandidate(std::string_view name, std::string_view rootPath) {
    const auto rule = RuleForAnyPackage();
    return rule != nullptr && IsWildcardRootEntryCandidate(*rule, name, rootPath);
}

bool ShouldHideWildcardRootEntryByParent(uint64_t parent, uint64_t rootParent,
                                         std::string_view name) {
    const auto rule = RuleForAnyPackage();
    const auto rootPath = LookupTrackedPathForInode(rootParent);
    return rule != nullptr && rootPath && HideAllForStorageRoot(*rule, *rootPath) &&
           rootParent != 0 && parent == rootParent &&
           IsWildcardRootEntryCandidate(*rule, name, *rootPath);
}

namespace {

// Fold runtime names the same way the device's case-insensitive compare path does so root entry
// lookup, stat/open, and descendant filtering agree on the same hidden target.
bool IsConfiguredHiddenRootEntryNameForRule(const CompiledHideRule& rule, std::string_view name) {
    return rule.hiddenRootEntryNameSet.find(CanonicalizeHiddenEntryNameForMatch(name)) !=
           rule.hiddenRootEntryNameSet.end();
}

bool IsHiddenRootEntryNameForRule(const CompiledHideRule& rule, std::string_view name,
                                  std::string_view rootPath) {
    return IsConfiguredHiddenRootEntryNameForRule(rule, name) ||
           (name.ends_with('.') && IsDotDroppingRoot(rootPath) &&
            IsConfiguredHiddenRootEntryNameForRule(rule, WithoutTrailingDots(name))) ||
           (HideAllForStorageRoot(rule, rootPath) &&
            IsWildcardRootEntryCandidate(rule, name, rootPath));
}

bool IsAnyHiddenSubtreePathAsWritten(const CompiledHideRule& rule, std::string_view path) {
    if (const auto relativePath = RelativePathViewForVisibleRoot(path);
        relativePath.has_value() && MatchesRelativeHiddenPathList(rule, *relativePath, false)) {
        return true;
    }
    if (const auto rootPath = VisibleStorageRootForPath(path);
        rootPath.has_value() && path.size() > rootPath->size()) {
        const auto root = *rootPath;
        const size_t componentStart = root.size() + 1;
        const size_t slashPos = path.find('/', componentStart);
        const size_t componentEnd = slashPos == std::string_view::npos ? path.size() : slashPos;
        if (componentEnd <= componentStart) {
            return false;
        }

        const std::string_view rootEntry =
            path.substr(componentStart, componentEnd - componentStart);
        if (IsHiddenRootEntryNameForRule(rule, rootEntry, root)) {
            return true;
        }
    }
    return false;
}

bool IsAnyHiddenSubtreePathForRule(const CompiledHideRule& rule, std::string_view path) {
    if (IsAnyHiddenSubtreePathAsWritten(rule, path))
        return true;
    const auto opened = PathWithoutIgnoredDots(path);
    return opened && IsAnyHiddenSubtreePathAsWritten(rule, *opened);
}

bool IsExactHiddenTargetPathAsWritten(const CompiledHideRule& rule, std::string_view path) {
    if (const auto relativePath = RelativePathViewForVisibleRoot(path);
        relativePath.has_value() && MatchesRelativeHiddenPathList(rule, *relativePath, true)) {
        return true;
    }
    if (const auto rootPath = VisibleStorageRootForPath(path);
        rootPath.has_value() && path.size() > rootPath->size()) {
        const auto root = *rootPath;
        const size_t componentStart = root.size() + 1;
        const size_t slashPos = path.find('/', componentStart);
        if (slashPos != std::string_view::npos) {
            return false;
        }

        const std::string_view rootEntry = path.substr(componentStart);
        if (IsHiddenRootEntryNameForRule(rule, rootEntry, root)) {
            return true;
        }
    }
    return false;
}

bool IsExactHiddenTargetPathForRule(const CompiledHideRule& rule, std::string_view path) {
    if (IsExactHiddenTargetPathAsWritten(rule, path))
        return true;
    const auto opened = PathWithoutIgnoredDots(path);
    return opened && IsExactHiddenTargetPathAsWritten(rule, *opened);
}

bool IsParentOfExactHiddenTargetPathAsWritten(const CompiledHideRule& rule, std::string_view path) {
    // Root targets and nested relative targets need different list filtering keys. Root-level
    // targets can be recognized by child name alone under /storage/emulated/0, but nested targets
    // need the exact visible parent path so reply_buf can rebuild parentPath + childName.
    if (const auto root = VisibleStorageRootForPath(path); root && path == *root)
        return !rule.hiddenRootEntryNames.empty() || HideAllForStorageRoot(rule, *root);

    const auto relativePath = RelativePathViewForVisibleRoot(path);
    if (!relativePath.has_value()) {
        return false;
    }
    return rule.exactHiddenTargetParentRelativePathSet.find(CanonicalizeRelativeHiddenPathForMatch(
               *relativePath)) != rule.exactHiddenTargetParentRelativePathSet.end();
}

bool IsParentOfExactHiddenTargetPathForRule(const CompiledHideRule& rule, std::string_view path) {
    if (IsParentOfExactHiddenTargetPathAsWritten(rule, path))
        return true;
    const auto opened = PathWithoutIgnoredDots(path);
    return opened && IsParentOfExactHiddenTargetPathAsWritten(rule, *opened);
}

}  // namespace

uint32_t DirNlinkWithoutHiddenChildren(const CompiledHideRule& rule, std::string_view dirPath,
                                       uint32_t nlink, const std::vector<DirChild>& children) {
    if (nlink < 2)
        return nlink;
    uint32_t hidden = 0;
    for (const auto& child : children) {
        if (child.isDirectory &&
            IsExactHiddenTargetPathForRule(
                rule, HiddenPathPolicy::JoinPathComponent(dirPath, child.name)))
            ++hidden;
    }
    return nlink - std::min(hidden, nlink - 2);
}

DirAttrPlan PlanDirAttrReply(const CompiledHideRule* anyRule, const CompiledHideRule* uidRule,
                             const std::string* path, bool isDirectory, bool setattrReply) {
    if (!isDirectory)
        return {false, false};
    if (path == nullptr)
        return {setattrReply && anyRule != nullptr &&
                    (anyRule->enableHideAllRootEntries || anyRule->enableHideAllPublicRootEntries ||
                     !anyRule->hiddenRootEntryNames.empty() ||
                     !anyRule->exactHiddenTargetParentRelativePathSet.empty()),
                false};
    if (anyRule == nullptr || !IsParentOfExactHiddenTargetPathForRule(*anyRule, *path))
        return {false, false};
    return {true, uidRule != nullptr && IsParentOfExactHiddenTargetPathForRule(*uidRule, *path)};
}

bool IsHideAffectedPath(const CompiledHideRule& rule, std::string_view path) {
    return IsAnyHiddenSubtreePathForRule(rule, path) ||
           IsParentOfExactHiddenTargetPathForRule(rule, path);
}

std::optional<std::string> DirAttrReplyPath(const std::optional<std::string>& trackedPath,
                                            const LowerDirStat& lastLstat, uint64_t ino,
                                            uint64_t dev) {
    if (trackedPath.has_value())
        return trackedPath;
    if (lastLstat.path.empty() || lastLstat.ino != ino || lastLstat.dev != dev)
        return std::nullopt;
    return lastLstat.path;
}

DirentplusRecordPlan PlanDirentplusRecord(const CompiledHideRule* anyRule,
                                          const CompiledHideRule* uidRule, const std::string& path,
                                          bool isDirectory) {
    if (anyRule == nullptr)
        return {false, false};
    // the same nlink decision as an attr reply for that directory, so the two never disagree
    return {IsHideAffectedPath(*anyRule, path),
            PlanDirAttrReply(anyRule, uidRule, &path, isDirectory, false).adjustNlink};
}

bool HiddenPathPolicy::IsConfiguredHiddenRootEntryName(std::string_view name) {
    const auto rule = RuleForAnyPackage();
    return rule != nullptr && IsConfiguredHiddenRootEntryNameForRule(*rule, name);
}

bool HiddenPathPolicy::IsConfiguredHiddenRootEntryName(uint32_t uid, std::string_view name) {
    const auto& rule = BorrowHideRuleForUid(uid);
    return rule != nullptr && IsConfiguredHiddenRootEntryNameForRule(*rule, name);
}

bool HiddenPathPolicy::IsHiddenRootEntryName(std::string_view name) {
    const auto rule = RuleForAnyPackage();
    const auto rootPath = LookupTrackedPathForInode(CurrentRootParentInode());
    return rule != nullptr &&
           IsHiddenRootEntryNameForRule(*rule, name,
                                        rootPath.value_or(std::string(kVisibleStorageRoots[0])));
}

bool HiddenPathPolicy::IsHiddenRootEntryName(uint32_t uid, std::string_view name) {
    const auto& rule = BorrowHideRuleForUid(uid);
    const auto rootPath = LookupTrackedPathForInode(CurrentRootParentInode());
    return rule != nullptr &&
           IsHiddenRootEntryNameForRule(*rule, name,
                                        rootPath.value_or(std::string(kVisibleStorageRoots[0])));
}

bool HiddenPathPolicy::IsAnyHiddenSubtreePath(std::string_view path) {
    const auto rule = RuleForAnyPackage();
    return rule != nullptr && IsAnyHiddenSubtreePathForRule(*rule, path);
}

bool HiddenPathPolicy::IsAnyHiddenSubtreePath(uint32_t uid, std::string_view path) {
    const auto& rule = BorrowHideRuleForUid(uid);
    return rule != nullptr && IsAnyHiddenSubtreePathForRule(*rule, path);
}

bool HiddenPathPolicy::IsAnyHiddenSubtreePath(const CompiledHideRule& rule, std::string_view path) {
    return IsAnyHiddenSubtreePathForRule(rule, path);
}

bool HiddenPathPolicy::IsExactHiddenTargetPath(std::string_view path) {
    const auto rule = RuleForAnyPackage();
    return rule != nullptr && IsExactHiddenTargetPathForRule(*rule, path);
}

bool HiddenPathPolicy::IsExactHiddenTargetPath(uint32_t uid, std::string_view path) {
    const auto& rule = BorrowHideRuleForUid(uid);
    return rule != nullptr && IsExactHiddenTargetPathForRule(*rule, path);
}

bool HiddenPathPolicy::IsHiddenRootDirectoryPath(std::string_view path) {
    const auto root = VisibleStorageRootForPath(path);
    return root.has_value() && *root == path;
}

bool IsParentOfExactHiddenTargetPath(uint32_t uid, std::string_view path) {
    const auto& rule = BorrowHideRuleForUid(uid);
    return rule != nullptr && IsParentOfExactHiddenTargetPathForRule(*rule, path);
}

bool IsParentOfExactHiddenTargetPath(std::string_view path) {
    const auto rule = RuleForAnyPackage();
    return rule != nullptr && IsParentOfExactHiddenTargetPathForRule(*rule, path);
}

bool IsParentOfExactHiddenTargetPath(const CompiledHideRule& rule, std::string_view path) {
    return IsParentOfExactHiddenTargetPathForRule(rule, path);
}

std::string HiddenPathPolicy::JoinPathComponent(std::string_view parent, std::string_view child) {
    std::string joined(parent);
    if (joined.empty() || joined.back() != '/') {
        joined.push_back('/');
    }
    joined.append(child.data(), child.size());
    return joined;
}

bool HiddenPathPolicy::IsHiddenRootEntryLookup(uint32_t uid, uint64_t parent,
                                               std::string_view name) {
    const uint64_t rootParent = CurrentRootParentInode();
    if (rootParent != 0 && parent == rootParent)
        return IsHiddenRootEntryName(uid, name);
    // User 0 and its clone reach each other's tree through one session; only one of the two
    // roots holds the slot, the other is known by its tracked path.
    const auto parentPath = LookupTrackedPathForInode(parent);
    if (!parentPath)
        return false;
    const auto root = VisibleStorageRootForPath(*parentPath);
    return root && *root == *parentPath &&
           IsExactHiddenTargetPath(uid, JoinPathComponent(*parentPath, name));
}

bool HiddenPathPolicy::ShouldFilterHiddenRootDirent(uint32_t uid, uint64_t ino,
                                                    std::string_view name,
                                                    bool requireParentMatch) {
    const auto& rule = BorrowHideRuleForUid(uid);
    if (rule == nullptr) {
        return false;
    }

    if (const auto parentPath = LookupTrackedPathForInode(ino); parentPath.has_value()) {
        const std::string childPath = JoinPathComponent(*parentPath, name);
        if (IsExactHiddenTargetPathForRule(*rule, childPath)) {
            return true;
        }
    }

    if (!requireParentMatch) {
        // A listed directory whose path MediaProvider verified was judged by its path above: a
        // same-named entry deeper in the tree stays listed. Without a verified directory we
        // cannot tell whether this dirent belongs to /storage/emulated/0 or to an exempt subtree
        // such as /storage/emulated/0/Android. Keep the exact-name fallback there only, and do
        // not apply hide-all wildcard filtering here.
        if (LookupVerifiedTrackedPathForInode(ino).has_value()) {
            return false;
        }
        return IsConfiguredHiddenRootEntryNameForRule(*rule, name);
    }
    const auto rootPath = LookupTrackedPathForInode(ino);
    if (!rootPath || !IsHiddenRootEntryNameForRule(*rule, name, *rootPath)) {
        return false;
    }
    const uint64_t rootParent = CurrentRootParentInode();
    return rootParent != 0 && ino == rootParent;
}

}  // namespace fusehide
