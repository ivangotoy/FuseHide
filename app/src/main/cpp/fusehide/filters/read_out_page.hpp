// Copyright (C) 2026 XiaoTong6666
// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "fusehide/core/state.hpp"

#include <cstddef>
#include <cstring>
#include <span>
#include <vector>

namespace fusehide {

// Whether the records of a readdir postfilter page listing the directory with node id listedDirIno
// (0: unknown) may be filtered by the reply filter. Without the listed directory a record can only
// be matched by its name, which would hide an entry named like a configured root entry at any depth
// of an Android/data or Android/obb listing, a place the config never named. Hidden children are
// still refused by path in the stat that MediaProvider's postfilter makes for each record.
inline bool MayFilterReadOutRecords(uint64_t listedDirIno) {
    return listedDirIno != 0;
}

// A readdir postfilter reply is a fuse_read_out header followed by the fuse_dirent records that
// survived MediaProvider's own filter; they fill the rest of the reply.
inline size_t ReadOutPayloadSize(const char* reply, size_t size) {
    if (reply == nullptr || size < sizeof(fuse_read_out))
        return 0;
    return size - sizeof(fuse_read_out);
}

// The reply for a postfilter page whose records were cut down to payload after removed records
// were filtered out. An empty page is the end of the directory unless again is set, so a page
// filtered to nothing asks the kernel for the next one, as MediaProvider does for its own filter.
inline void BuildFilteredReadOutReply(const char* reply, std::span<const char> payload,
                                      size_t removed, std::vector<char>* out) {
    fuse_read_out header{};
    std::memcpy(&header, reply, sizeof(header));
    if (payload.empty() && removed != 0)
        header.again = 1;
    out->resize(sizeof(header) + payload.size());
    std::memcpy(out->data(), &header, sizeof(header));
    if (!payload.empty())
        std::memcpy(out->data() + sizeof(header), payload.data(), payload.size());
}

}  // namespace fusehide
