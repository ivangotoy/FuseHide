// The automatic reply_buf fallback runs when the primary listing filter removed nothing. It judges
// records against the listed directory when the request names it: under a verified directory
// outside every hidden subtree the path rules decide and a stale inode mark (a node id reused
// after its node died, release builds have no NodeDeleted hook) hides nothing; inside a hidden
// subtree, and where the directory is unknown, marks still hide. The name-only match of configured
// root entry names applies only where the listed directory is unknown (no path MediaProvider
// verified); in a known directory only an entry at a configured path is removed, and a storage
// root of every kind hides its configured root entries by path.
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
constexpr uint64_t kInferred = 44;
constexpr uint64_t kOwnRoot = 1;
constexpr uint64_t kOtherUserRoot = 2;
constexpr uint64_t kPublicRoot = 3;
constexpr uint64_t kAdoptedRoot = 4;

hosttest::StubRuntime Runtime() {
    auto rule = std::make_shared<CompiledHideRule>();
    rule->hiddenRootEntryNames = {"Secret"};
    rule->hiddenRelativePaths = {"Pictures/private"};
    CompileHiddenTargetSets(*rule);
    return hosttest::StubRuntime(
        rule,
        {{kPictures, "/storage/emulated/0/Pictures"},
         {kInsideHidden, "/storage/emulated/0/Secret/sub"},
         {kInferred, "/storage/emulated/0/Pictures"},
         {kOwnRoot, "/storage/emulated/0"},
         {kOtherUserRoot, "/storage/emulated/10"},
         {kPublicRoot, "/storage/1A2B-3C4D"},
         {kAdoptedRoot, "/storage/0123abcd-4567-89ab-cdef-0123456789ab/0"}},
        0, {kInferred});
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

TEST(the_name_only_root_entry_match_applies_only_where_the_listed_directory_is_unknown) {
    const auto runtime = Runtime();
    CHECK(!HiddenPathPolicy::ShouldFilterHiddenRootDirent(kUid, AutoFallbackListedDir(kPictures),
                                                          "Secret", false));
    CHECK(HiddenPathPolicy::ShouldFilterHiddenRootDirent(kUid, AutoFallbackListedDir(0), "Secret",
                                                         false));
    CHECK(HiddenPathPolicy::ShouldFilterHiddenRootDirent(kUid, AutoFallbackListedDir(kUntracked),
                                                         "Secret", false));
    // A path only inferred from a parent and a name is not a known directory.
    CHECK(HiddenPathPolicy::ShouldFilterHiddenRootDirent(kUid, AutoFallbackListedDir(kInferred),
                                                         "Secret", false));
}

TEST(configured_root_entries_stay_hidden_in_every_kind_of_root_listing) {
    const auto runtime = Runtime();
    for (const uint64_t root : {kOwnRoot, kOtherUserRoot, kPublicRoot, kAdoptedRoot}) {
        CHECK(HiddenPathPolicy::ShouldFilterHiddenRootDirent(kUid, AutoFallbackListedDir(root),
                                                             "Secret", false));
        CHECK(HiddenPathPolicy::ShouldFilterHiddenRootDirent(kUid, AutoFallbackListedDir(root),
                                                             "SECRET", false));
        CHECK(!HiddenPathPolicy::ShouldFilterHiddenRootDirent(kUid, AutoFallbackListedDir(root),
                                                              "Public", false));
    }
}
