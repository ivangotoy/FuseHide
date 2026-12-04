// Copyright (C) 2026 XiaoTong6666
// SPDX-License-Identifier: Apache-2.0
//
// A session's root slot holds the node id of the visible storage root the session serves and that
// root's path. A hide-all refresh that had to wait for the slot sweeps the slot's path, so a claim
// records the root it stands for before that refresh runs: user 0 and its clone reach each other's
// tree through one session, and the registered root may be the other user's.
#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace fusehide {

// Claims the slot for ino when it is free, or confirms it when ino already holds it, and then
// records rootPath (when given) as the slot's path. Returns whether a refresh that waited for the
// slot must run now; it then sweeps slotPath.
inline bool ClaimRootSlot(uint64_t& slotIno, std::string& slotPath, bool& refreshNeeded,
                          uint64_t ino, std::string_view rootPath) {
    if (ino == 0)
        return false;
    if (slotIno == 0)
        slotIno = ino;
    if (slotIno != ino)
        return false;
    if (!rootPath.empty())
        slotPath.assign(rootPath);
    if (slotPath.empty() || !refreshNeeded)
        return false;
    refreshNeeded = false;
    return true;
}

}  // namespace fusehide
