// A cached root listing carries the stamp sampled before the directory read. A root mutation or a
// rule change that lands during the read then leaves the stored listing behind the live stamp, so
// it is not served; a stamp sampled after the read would make the old listing look current.
#include "check.hpp"
#include "fusehide/core/root_snapshot_cache.hpp"

#include <string>
#include <vector>

using namespace fusehide;

TEST(a_change_during_the_read_leaves_the_listing_behind_the_live_stamp) {
    uint64_t generation = 7;
    auto [stamp, entries] = ReadStampedListing([&] { return generation; },
                                               [&] {
                                                   ++generation;
                                                   return std::vector<std::string>{"Music"};
                                               });
    CHECK(stamp == 7);
    CHECK(stamp != generation);
    CHECK(entries.size() == 1);
}
