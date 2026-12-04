// A readdirplus page whose records are all filtered out must not reach the kernel empty: an empty
// reply ends the listing (fs/fuse/readdir.c). WrappedPfReaddirplus (WrappedDoReaddirCommon where
// pf_readdirplus is not intercepted) serves such a request page by page under one continuation
// frame, and WrappedReplyBuf withholds a page filtered to nothing.
#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>

namespace fusehide {

// A readdirplus request is served under a continuation frame whenever MediaProvider can be asked
// for another page of it.
inline bool OpensReaddirplusContinuation(bool hasFileInfo, bool hasRequest, size_t size) {
    return hasFileInfo && hasRequest && size != 0;
}

// do_readdir_common serves a readdirplus request under its own continuation frame when no
// pf_readdirplus wrapper opened one for it, as where only do_readdir_common is intercepted: there
// the reply filter's automatic fallback can filter a page to nothing.
inline bool OpensCommonReaddirplusContinuation(bool plus, bool frameOpenForRequest,
                                               bool hasFileInfo, bool hasRequest, size_t size) {
    return plus && !frameOpenForRequest &&
           OpensReaddirplusContinuation(hasFileInfo, hasRequest, size);
}

// The filtered reply of a readdirplus page is withheld (and the next page served) when the filter
// removed every record of a non-empty page.
// do_readdir_common entered for a readdirplus request without pf_readdirplus's wrapper (only
// do_readdir_common is intercepted) sets the readdirplus filter context itself, so its records go
// through the same reply filter (listed directory, path rules, visible st_nlink) as under
// WrappedPfReaddirplus.
inline bool SetsCommonReaddirplusFilter(bool plus, bool readdirplusFilterSet) {
    return plus && !readdirplusFilterSet;
}

inline bool WithholdsFilteredReaddirplusPage(bool readdirplus, uint64_t listedIno, size_t inputSize,
                                             size_t outputSize, size_t removedCount,
                                             bool filtered) {
    return readdirplus && listedIno != 0 && inputSize != 0 && outputSize == 0 &&
           removedCount != 0 && filtered;
}

// Serves pages from offset off until one is replied. servePage(off) returns the offset of the next
// page when it withheld an empty page, nothing when it replied. Returns false when maxPages or
// expired() stopped it before a reply.
template <typename ServePage, typename Expired>
bool ServeReaddirplusPages(int64_t off, size_t maxPages, ServePage&& servePage, Expired&& expired) {
    for (size_t page = 0; page < maxPages; ++page) {
        const std::optional<int64_t> next = servePage(off);
        if (!next)
            return true;
        off = *next;
        if (expired())
            break;
    }
    return false;
}

}  // namespace fusehide
