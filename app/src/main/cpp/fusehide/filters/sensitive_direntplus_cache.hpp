// Copyright (C) 2026 XiaoTong6666
// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "fusehide/policy/path_policy.hpp"

#include <sys/stat.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace fusehide {

// The directory root of an emulated-storage FUSE Session is inode 1, while
// the visible /storage/emulated/<user> directory is its child named <user>. Extract that
// child's *kernel nodeid* only from a verified READDIRPLUS page for inode 1.
// The nodeid is NOT the backing stat.st_ino (and never FUSE_ROOT_ID itself).
inline std::optional<uint64_t> FindUserRootDirentplusNodeId(std::span<const char> input,
                                                            std::string_view userName) {
    constexpr size_t kEntryOut = 128;
    constexpr size_t kDirentHeader = 24;
    constexpr size_t kHeader = kEntryOut + kDirentHeader;
    if (input.empty())
        return std::nullopt;
    size_t at = 0;
    std::optional<uint64_t> found;
    while (at < input.size()) {
        const size_t remaining = input.size() - at;
        if (remaining < kHeader)
            return std::nullopt;
        uint32_t len = 0;
        std::memcpy(&len, input.data() + at + kEntryOut + 16, sizeof(len));
        if (len == 0 || len > 255 || len > remaining - kHeader)
            return std::nullopt;
        const size_t padded = (static_cast<size_t>(len) + 7) & ~size_t{7};
        if (padded > remaining - kHeader)
            return std::nullopt;
        const std::string_view name(input.data() + at + kHeader, len);
        if (name.find('/') != std::string_view::npos || name.find('\0') != std::string_view::npos)
            return std::nullopt;
        if (name == userName) {
            uint64_t nodeid = 0;
            std::memcpy(&nodeid, input.data() + at, sizeof(nodeid));
            if (nodeid <= 1 || found.has_value())
                return std::nullopt;
            found = nodeid;
        }
        at += kHeader + padded;
    }
    return at == input.size() ? found : std::nullopt;
}

// How one READDIRPLUS record goes out: uncache zeroes its entry/attr validity, nlink is the
// st_nlink it carries (the record's own value when unchanged).
struct DirentplusRecordEdit {
    bool uncache;
    uint32_t nlink;
};

// FUSE UAPI: fuse_direntplus = fuse_entry_out (128 bytes) + fuse_dirent.
// entry_valid/attr_valid and their nsec portions begin at offsets 16/24/32/36; the record's
// fuse_attr starts at 40, so its mode is at 100 and its nlink at 104.
// Called only for known READDIRPLUS buffers; never try to classify arbitrary
// reply_buf bytes as direntplus. First validate the entire payload.
// planRecord(name, mode, nlink) returns the DirentplusRecordEdit for each record.
template <typename PlanRecord>
bool CopyUncachedSensitiveDirentplus(std::span<const char> input, std::vector<char>* output,
                                     size_t* changed, PlanRecord&& planRecord) {
    constexpr size_t kEntryOut = 128;
    constexpr size_t kDirentHeader = 24;
    constexpr size_t kHeader = kEntryOut + kDirentHeader;
    constexpr size_t kValidityOffset = 16;
    constexpr size_t kValiditySize = 24;
    constexpr size_t kModeOffset = 100;
    constexpr size_t kNlinkOffset = 104;
    static_assert(kValidityOffset + kValiditySize <= kEntryOut);
    static_assert(kNlinkOffset + sizeof(uint32_t) <= kEntryOut);
    if (input.empty() || output == nullptr || changed == nullptr)
        return false;

    struct PlannedEdit {
        size_t record;
        DirentplusRecordEdit edit;
        bool nlinkChanged;
    };
    std::vector<PlannedEdit> edits;
    size_t at = 0;
    while (at < input.size()) {
        const size_t remaining = input.size() - at;
        if (remaining < kHeader)
            return false;
        uint32_t len = 0;
        std::memcpy(&len, input.data() + at + kEntryOut + 16, sizeof(len));
        if (len == 0 || len > 255 || len > remaining - kHeader)
            return false;
        const size_t padded = (static_cast<size_t>(len) + 7) & ~size_t{7};
        if (padded > remaining - kHeader)
            return false;
        const std::string_view name(input.data() + at + kHeader, len);
        if (name.find('/') != std::string_view::npos || name.find('\0') != std::string_view::npos)
            return false;
        uint32_t mode = 0;
        uint32_t nlink = 0;
        std::memcpy(&mode, input.data() + at + kModeOffset, sizeof(mode));
        std::memcpy(&nlink, input.data() + at + kNlinkOffset, sizeof(nlink));
        const DirentplusRecordEdit edit = planRecord(name, mode, nlink);
        if (edit.uncache || edit.nlink != nlink)
            edits.push_back({at, edit, edit.nlink != nlink});
        at += kHeader + padded;
    }
    if (at != input.size() || edits.empty())
        return false;

    output->assign(input.begin(), input.end());
    for (const PlannedEdit& planned : edits) {
        if (planned.edit.uncache)
            std::memset(output->data() + planned.record + kValidityOffset, 0, kValiditySize);
        if (planned.nlinkChanged)
            std::memcpy(output->data() + planned.record + kNlinkOffset, &planned.edit.nlink,
                        sizeof(planned.edit.nlink));
    }
    *changed = edits.size();
    return true;
}

// The READDIRPLUS page of directory parentPath as it goes out to a caller whose rule is uidRule
// (null: nothing hidden from the caller); anyRule is the union of all rules.
// visibleNlink(rule, childPath, nlink) is the st_nlink of directory childPath without the
// subdirectories rule hides. Returns false when nothing changes.
template <typename VisibleNlink>
bool RewriteSensitiveDirentplusPage(std::span<const char> page, std::string_view parentPath,
                                    const CompiledHideRule* anyRule,
                                    const CompiledHideRule* uidRule, VisibleNlink&& visibleNlink,
                                    std::vector<char>* out, size_t* changed) {
    if (anyRule == nullptr || parentPath.empty())
        return false;
    return CopyUncachedSensitiveDirentplus(
        page, out, changed, [&](std::string_view name, uint32_t mode, uint32_t nlink) {
            const std::string path = HiddenPathPolicy::JoinPathComponent(parentPath, name);
            const DirentplusRecordPlan plan =
                PlanDirentplusRecord(anyRule, uidRule, path, S_ISDIR(mode));
            const uint32_t sent = plan.adjustNlink && uidRule != nullptr
                                      ? visibleNlink(*uidRule, path, nlink)
                                      : nlink;
            return DirentplusRecordEdit{plan.uncache, sent};
        });
}

}  // namespace fusehide
