// Copyright (C) 2026 XiaoTong6666
// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "fusehide/core/state.hpp"

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <span>
#include <vector>

namespace fusehide {

// A readdir postfilter reply is a fuse_read_out header followed by the fuse_dirent records that
// survived MediaProvider's own filter.
inline size_t ReadOutPayloadSize(const char* reply, size_t size) {
    if (reply == nullptr || size < sizeof(fuse_read_out))
        return 0;
    fuse_read_out header{};
    std::memcpy(&header, reply, sizeof(header));
    return std::min<size_t>(header.size, size - sizeof(fuse_read_out));
}

// The reply for a postfilter page whose records were cut down to payload after removed records
// were filtered out.
inline void BuildFilteredReadOutReply(const char* reply, std::span<const char> payload,
                                      size_t removed, std::vector<char>* out) {
    (void)removed;
    fuse_read_out header{};
    std::memcpy(&header, reply, sizeof(header));
    header.size = static_cast<uint32_t>(payload.size());
    out->resize(sizeof(header) + payload.size());
    std::memcpy(out->data(), &header, sizeof(header));
    if (!payload.empty())
        std::memcpy(out->data() + sizeof(header), payload.data(), payload.size());
}

}  // namespace fusehide
