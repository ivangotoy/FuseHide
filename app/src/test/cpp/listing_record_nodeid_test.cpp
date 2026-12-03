// A listing record's fuse_dirent.ino is the lower file system's st_ino (libfuse
// fuse_add_direntry_plus: dirent->ino = e->attr.st_ino), or FUSE_UNKNOWN_INO for MediaProvider's
// plain readdir. The FUSE node id the hidden-inode tracking is keyed by is fuse_entry_out.nodeid
// at the start of a READDIRPLUS record; a plain record carries none.
#include "check.hpp"
#include "fusehide/filters/dirent_filter.hpp"

#include <cstring>
#include <vector>

using namespace fusehide;

namespace {
constexpr uint64_t kNodeId = 0x7a5c001230ull;
constexpr uint64_t kLowerIno = 4242;
constexpr uint64_t kUnknownIno = 0xffffffffull;

std::vector<char> Record(bool plus, uint64_t dirent_ino) {
    std::vector<char> record((plus ? kFuseEntryOutWireSize : 0) + 24 + 8, 0);
    if (plus)
        std::memcpy(record.data(), &kNodeId, sizeof(kNodeId));
    std::memcpy(record.data() + (plus ? kFuseEntryOutWireSize : 0), &dirent_ino,
                sizeof(dirent_ino));
    return record;
}
}  // namespace

TEST(direntplus_record_names_the_fuse_nodeid_not_the_lower_inode) {
    const auto record = Record(true, kLowerIno);
    CHECK_EQ(ListingRecordNodeId(record.data(), true), kNodeId);
}

TEST(plain_dirent_record_names_no_nodeid) {
    CHECK_EQ(ListingRecordNodeId(Record(false, kLowerIno).data(), false), 0u);
    CHECK_EQ(ListingRecordNodeId(Record(false, kUnknownIno).data(), false), 0u);
}
