// The readdir diagnostics summarise a postfilter reply as fuse_read_out (offset, again, padding)
// followed by fuse_dirent records filling the rest of the reply. The header carries no length, so
// MediaProvider's again flag must not be read as one.
#include "check.hpp"
#include "fusehide/hooks/readdir_wire_diagnostics.hpp"

#include <cstdint>
#include <cstring>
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

// Two 4-character records with cookies 200 and 201.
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

ReaddirWireSummary Inspect(const std::vector<char>& reply, size_t size) {
    return InspectReaddirWire(reply.data(), size, ReaddirWireLayout::ReadOutDirent);
}
}  // namespace

TEST(a_postfilter_reply_is_summarised_from_its_length) {
    for (const uint32_t again : {0u, 1u}) {
        const auto reply = Reply(again);
        const auto summary = Inspect(reply, reply.size());
        CHECK(summary.valid);
        CHECK_EQ(summary.records, size_t{2});
        CHECK_EQ(summary.lastCookie, uint64_t{201});
    }
}

TEST(a_postfilter_reply_with_only_the_header_has_no_records) {
    const auto reply = Reply(1);
    const auto summary = Inspect(reply, kHeader);
    CHECK(summary.valid);
    CHECK_EQ(summary.records, size_t{0});
}

TEST(a_short_or_torn_postfilter_reply_is_not_summarised) {
    const auto reply = Reply(0);
    CHECK(!Inspect(reply, kHeader - 1).valid);
    CHECK(!Inspect(reply, kHeader + 40).valid);
}
