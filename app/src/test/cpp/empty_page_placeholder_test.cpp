// A readdirplus page filtered to nothing for a request without a continuation frame goes out as
// one "." record with a zeroed fuse_entry_out and the last removed record's cookie, so the
// listing continues and no removed record reaches the kernel.
#include "check.hpp"
#include "fusehide/filters/empty_page_placeholder.hpp"

#include <algorithm>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>

using namespace fusehide;

namespace {

void AppendDirentplus(std::vector<char>* page, uint64_t nodeId, uint64_t off,
                      std::string_view name) {
    std::vector<char> record(128 + 24 + ((name.size() + 7) & ~size_t(7)), 0);
    std::memcpy(record.data(), &nodeId, sizeof(nodeId));
    std::memcpy(record.data() + 128, &nodeId, sizeof(nodeId));
    std::memcpy(record.data() + 128 + 8, &off, sizeof(off));
    const uint32_t nameLen = static_cast<uint32_t>(name.size());
    std::memcpy(record.data() + 128 + 16, &nameLen, sizeof(nameLen));
    std::memcpy(record.data() + 128 + 24, name.data(), name.size());
    page->insert(page->end(), record.begin(), record.end());
}

bool Contains(const std::vector<char>& page, std::string_view text) {
    return std::search(page.begin(), page.end(), text.begin(), text.end()) != page.end();
}

std::vector<char> HiddenOnlyPage() {
    std::vector<char> page;
    AppendDirentplus(&page, 0x7001, 5, "SecretAlpha");
    AppendDirentplus(&page, 0x7002, 9, "SecretBeta");
    return page;
}

}  // namespace

TEST(an_emptied_page_without_a_frame_becomes_one_dot_record) {
    const auto input = HiddenOnlyPage();
    const auto out = EmptiedReaddirplusPagePlaceholder(input, 0, 2, false);
    CHECK(out.has_value());
    if (!out)
        return;
    CHECK(out->size() == 128 + 24 + 8);
    CHECK(std::all_of(out->begin(), out->begin() + 128, [](char c) { return c == 0; }));
    uint64_t ino = 1, off = 0;
    uint32_t nameLen = 0;
    std::memcpy(&ino, out->data() + 128, sizeof(ino));
    std::memcpy(&off, out->data() + 128 + 8, sizeof(off));
    std::memcpy(&nameLen, out->data() + 128 + 16, sizeof(nameLen));
    CHECK(ino == 0);
    CHECK(off == 9);
    CHECK(nameLen == 1);
    CHECK((*out)[128 + 24] == '.');
    CHECK(!Contains(*out, "Secret"));
    CHECK(!Contains(*out, "Alpha"));
    CHECK(!Contains(*out, "Beta"));
}

TEST(a_page_that_arrived_empty_stays_empty) {
    CHECK(!EmptiedReaddirplusPagePlaceholder({}, 0, 0, false).has_value());
    CHECK(!EmptiedReaddirplusPagePlaceholder({}, 0, 1, false).has_value());
}

TEST(a_frame_serves_the_next_page_instead) {
    const auto input = HiddenOnlyPage();
    CHECK(!EmptiedReaddirplusPagePlaceholder(input, 0, 2, true).has_value());
}

TEST(only_a_page_filtered_to_nothing_is_replaced) {
    const auto input = HiddenOnlyPage();
    CHECK(!EmptiedReaddirplusPagePlaceholder(input, 160, 1, false).has_value());
    CHECK(!EmptiedReaddirplusPagePlaceholder(input, 0, 0, false).has_value());
    const std::vector<char> torn(input.begin(), input.begin() + 100);
    CHECK(!EmptiedReaddirplusPagePlaceholder(torn, 0, 1, false).has_value());
}
