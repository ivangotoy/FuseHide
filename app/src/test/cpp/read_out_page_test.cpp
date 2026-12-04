// A readdir postfilter reply is a 16-byte fuse_read_out header (offset, again, padding; libfuse
// fuse_kernel.h) followed by fuse_dirent records filling the rest of the reply. The kernel reads
// the records from the reply length and repeats the read while again is set (fuse-bpf backing.c
// fuse_readdir_finalize); MediaProvider sets again when its own filter removed every record.
#include "check.hpp"
#include "fusehide/filters/read_out_page.hpp"

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

using namespace fusehide;

namespace {
constexpr size_t kHeader = 16;

void Put64(std::vector<char>* buf, size_t at, uint64_t value) {
    std::memcpy(buf->data() + at, &value, sizeof(value));
}
void Put32(std::vector<char>* buf, size_t at, uint32_t value) {
    std::memcpy(buf->data() + at, &value, sizeof(value));
}
uint64_t Get64(const std::vector<char>& buf, size_t at) {
    uint64_t value = 0;
    std::memcpy(&value, buf.data() + at, sizeof(value));
    return value;
}
uint32_t Get32(const std::vector<char>& buf, size_t at) {
    uint32_t value = 0;
    std::memcpy(&value, buf.data() + at, sizeof(value));
    return value;
}

// A reply with the given again flag and two 32-byte records named "aaaa" and "bbbb".
std::vector<char> Reply(uint32_t again) {
    std::vector<char> buf(kHeader + 64, 0);
    Put64(&buf, 0, 4096);
    Put32(&buf, 8, again);
    for (size_t i = 0; i < 2; ++i) {
        const size_t at = kHeader + i * 32;
        Put64(&buf, at, 100 + i);
        Put64(&buf, at + 8, 200 + i);
        Put32(&buf, at + 16, 4);
        std::memset(buf.data() + at + 24, i == 0 ? 'a' : 'b', 4);
    }
    return buf;
}
}  // namespace

// Without the listed directory a record could only be matched by name, at any depth: an entry
// Android/data/<pkg>/files/<name> the config never named would be hidden like a root entry <name>.
TEST(a_postfilter_page_of_an_unknown_directory_is_not_filtered_by_name) {
    CHECK(!MayFilterReadOutRecords(0));
    CHECK(MayFilterReadOutRecords(42));
}

TEST(postfilter_payload_is_the_reply_after_the_header) {
    const auto reply = Reply(0);
    CHECK(ReadOutPayloadSize(reply.data(), reply.size()) == 64);
}

TEST(a_filtered_page_with_records_left_keeps_the_header) {
    const auto reply = Reply(0);
    std::vector<char> out;
    BuildFilteredReadOutReply(reply.data(), std::span<const char>(reply.data() + kHeader + 32, 32),
                              1, &out);
    CHECK(out.size() == kHeader + 32);
    CHECK(Get64(out, 0) == 4096);
    CHECK(Get32(out, 8) == 0);
    CHECK(std::memcmp(out.data() + kHeader, reply.data() + kHeader + 32, 32) == 0);
}

TEST(a_page_filtered_to_nothing_asks_for_the_next_read) {
    const auto reply = Reply(0);
    std::vector<char> out;
    BuildFilteredReadOutReply(reply.data(), std::span<const char>(), 2, &out);
    CHECK(out.size() == kHeader);
    CHECK(Get64(out, 0) == 4096);
    CHECK(Get32(out, 8) == 1);
}

TEST(mediaprovider_again_flag_is_kept) {
    const auto reply = Reply(1);
    std::vector<char> out;
    BuildFilteredReadOutReply(reply.data(), std::span<const char>(reply.data() + kHeader + 32, 32),
                              1, &out);
    CHECK(Get32(out, 8) == 1);
}
