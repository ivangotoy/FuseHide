// The automatic reply_buf fallback runs when the primary listing filter removed nothing. It judges
// records against the listed directory when the request names it: under a verified directory
// outside every hidden subtree the path rules decide and a stale inode mark (a node id reused
// after its node died, release builds have no NodeDeleted hook) hides nothing; inside a hidden
// subtree, and where the directory is unknown, marks still hide. The legacy name-only match of
// configured root entries is unchanged.
#include "check.hpp"
#include "fusehide/core/state.hpp"
#include "fusehide/filters/listing_scope.hpp"
#include "fusehide/policy/path_policy.hpp"
#include "runtime_stubs.hpp"

#include <memory>

using namespace fusehide;

namespace {
constexpr uint32_t kUid = 10123;
constexpr uint64_t kPictures = 42;
constexpr uint64_t kInsideHidden = 43;
constexpr uint64_t kUntracked = 99;

hosttest::StubRuntime Runtime() {
    auto rule = std::make_shared<CompiledHideRule>();
    rule->hiddenRootEntryNames = {"Secret"};
    rule->hiddenRelativePaths = {"Pictures/private"};
    CompileHiddenTargetSets(*rule);
    return hosttest::StubRuntime(rule, {{kPictures, "/storage/emulated/0/Pictures"},
                                        {kInsideHidden, "/storage/emulated/0/Secret/sub"}});
}

bool AutoFallbackFollowsMarks(uint64_t filterIno) {
    return ListingFollowsInodeMarks(
        false, ListingParentJudgedByPath(kUid, AutoFallbackListedDir(filterIno)));
}
}  // namespace

TEST(a_stale_mark_hides_nothing_in_a_verified_visible_directory) {
    const auto runtime = Runtime();
    CHECK(!AutoFallbackFollowsMarks(kPictures));
}

TEST(marks_still_hide_inside_a_hidden_subtree_and_without_a_known_directory) {
    const auto runtime = Runtime();
    CHECK(AutoFallbackFollowsMarks(kInsideHidden));
    CHECK(AutoFallbackFollowsMarks(kUntracked));
    CHECK(AutoFallbackFollowsMarks(0));
}

TEST(the_automatic_fallback_judges_a_nested_target_by_the_listed_directory) {
    const auto runtime = Runtime();
    CHECK(HiddenPathPolicy::ShouldFilterHiddenRootDirent(kUid, AutoFallbackListedDir(kPictures),
                                                         "private", false));
    CHECK(!HiddenPathPolicy::ShouldFilterHiddenRootDirent(kUid, AutoFallbackListedDir(kPictures),
                                                          "public", false));
}

TEST(the_name_only_root_entry_match_still_applies_at_any_depth) {
    const auto runtime = Runtime();
    CHECK(HiddenPathPolicy::ShouldFilterHiddenRootDirent(kUid, AutoFallbackListedDir(kPictures),
                                                         "Secret", false));
    CHECK(HiddenPathPolicy::ShouldFilterHiddenRootDirent(kUid, AutoFallbackListedDir(0), "Secret",
                                                         false));
}
