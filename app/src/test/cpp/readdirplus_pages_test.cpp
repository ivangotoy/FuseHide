// A readdirplus page filtered to nothing is withheld and the next page served under the same
// request, since an empty reply ends the listing. This holds for every readdirplus request.
#include "check.hpp"
#include "fusehide/filters/readdirplus_pages.hpp"

#include <vector>

using namespace fusehide;

TEST(every_readdirplus_request_with_a_buffer_gets_a_continuation) {
    CHECK(OpensReaddirplusContinuation(true, true, 4096));
    CHECK(!OpensReaddirplusContinuation(false, true, 4096));
    CHECK(!OpensReaddirplusContinuation(true, false, 4096));
    CHECK(!OpensReaddirplusContinuation(true, true, 0));
}

TEST(do_readdir_common_opens_a_continuation_only_without_one) {
    CHECK(OpensCommonReaddirplusContinuation(true, false, true, true, 4096));
    CHECK(!OpensCommonReaddirplusContinuation(true, true, true, true, 4096));
    CHECK(!OpensCommonReaddirplusContinuation(false, false, true, true, 4096));
    CHECK(!OpensCommonReaddirplusContinuation(true, false, false, true, 4096));
    CHECK(!OpensCommonReaddirplusContinuation(true, false, true, true, 0));
}

TEST(do_readdir_common_sets_the_readdirplus_filter_only_without_its_wrapper) {
    CHECK(SetsCommonReaddirplusFilter(true, false));
    CHECK(!SetsCommonReaddirplusFilter(true, true));
    CHECK(!SetsCommonReaddirplusFilter(false, false));
}

TEST(only_a_page_filtered_to_nothing_is_withheld) {
    CHECK(WithholdsFilteredReaddirplusPage(true, 7, 512, 0, 3, true));
    CHECK(!WithholdsFilteredReaddirplusPage(true, 7, 512, 128, 2, true));
    CHECK(!WithholdsFilteredReaddirplusPage(true, 7, 0, 0, 0, true));
    CHECK(!WithholdsFilteredReaddirplusPage(true, 7, 512, 0, 0, true));
    CHECK(!WithholdsFilteredReaddirplusPage(false, 7, 512, 0, 3, true));
    CHECK(!WithholdsFilteredReaddirplusPage(true, 0, 512, 0, 3, true));
}

TEST(empty_pages_are_skipped_until_a_page_is_replied) {
    std::vector<int64_t> served;
    const bool finished = ServeReaddirplusPages(
        0, 1024,
        [&](int64_t off) -> std::optional<int64_t> {
            served.push_back(off);
            if (off < 30)
                return off + 10;
            return std::nullopt;
        },
        [] { return false; });
    CHECK(finished);
    CHECK((served == std::vector<int64_t>{0, 10, 20, 30}));
}

TEST(the_page_limit_and_the_deadline_stop_the_listing) {
    size_t calls = 0;
    CHECK(!ServeReaddirplusPages(
        0, 4, [&](int64_t off) -> std::optional<int64_t> { return ++calls, off + 1; },
        [] { return false; }));
    CHECK(calls == 4);
    calls = 0;
    CHECK(!ServeReaddirplusPages(
        0, 1024, [&](int64_t off) -> std::optional<int64_t> { return ++calls, off + 1; },
        [] { return true; }));
    CHECK(calls == 1);
}
