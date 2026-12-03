// The READDIRPLUS record offsets sensitive_direntplus_cache.hpp writes (validity at 16, mode at
// 100, nlink at 104 of the 128-byte fuse_entry_out), checked against the kernel UAPI header when
// the host has one. Own translation unit: the project's state.hpp declares its own fuse_dirent.
#include "check.hpp"

#if __has_include(<linux/fuse.h>)
#include <linux/fuse.h>

#include <cstddef>

static_assert(sizeof(fuse_entry_out) == 128);
static_assert(offsetof(fuse_entry_out, entry_valid) == 16);
static_assert(offsetof(fuse_entry_out, attr) + offsetof(fuse_attr, mode) == 100);
static_assert(offsetof(fuse_entry_out, attr) + offsetof(fuse_attr, nlink) == 104);
static_assert(offsetof(fuse_dirent, namelen) == 16);
static_assert(offsetof(fuse_dirent, name) == 24);

TEST(direntplus_record_offsets_match_the_uapi_header) {
    CHECK(true);
}
#endif
