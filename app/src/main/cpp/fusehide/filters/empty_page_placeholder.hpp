// Copyright (C) 2026 XiaoTong6666
// SPDX-License-Identifier: Apache-2.0
//
// A readdirplus page whose records were all filtered out, for a request no continuation frame
// serves, is sent as one "." record instead of an empty reply: an empty reply ends the listing
// (fs/fuse/readdir.c). The kernel links no dentry for "." or for node id 0 and continues the
// listing from the record's offset, the cookie of the last removed record.
#pragma once

#include "fusehide/filters/readdir_cookie.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <optional>
#include <span>
#include <vector>

namespace fusehide {

// The reply that replaces a readdirplus page filtered from input down to outputSize bytes after
// removedCount records were removed, or nothing when the filtered page is sent as it is: a page
// that kept a record, arrived empty, lost no record or is served by a continuation frame.
inline std::optional<std::vector<char>> EmptiedReaddirplusPagePlaceholder(
    std::span<const char> input, size_t outputSize, size_t removedCount, bool frameOpen) {
    if (frameOpen || input.empty() || outputSize != 0 || removedCount == 0)
        return std::nullopt;
    const auto cookie = LastReaddirplusCookie(input, 0);
    if (!cookie)
        return std::nullopt;
    constexpr size_t kEntryOut = 128;
    constexpr size_t kDirentHeader = 24;
    constexpr uint32_t kDtDir = 4;
    std::vector<char> page(kEntryOut + kDirentHeader + 8, 0);
    const uint64_t off = static_cast<uint64_t>(*cookie);
    const uint32_t nameLen = 1;
    std::memcpy(page.data() + kEntryOut + 8, &off, sizeof(off));
    std::memcpy(page.data() + kEntryOut + 16, &nameLen, sizeof(nameLen));
    std::memcpy(page.data() + kEntryOut + 20, &kDtDir, sizeof(kDtDir));
    page[kEntryOut + kDirentHeader] = '.';
    return page;
}

}  // namespace fusehide
