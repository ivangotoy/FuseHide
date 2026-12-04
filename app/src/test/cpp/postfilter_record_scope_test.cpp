// A readdir postfilter page is filtered only with the listed directory's node id known
// (MayFilterReadOutRecords), and then with requireParentMatch set (fuse_reply_hooks.cpp: it is
// filterIno != 0). A record is removed only when the listed directory's path joined with the
// record's name is a configured target, so a same-name entry deeper in Android/data stays listed.
#include "check.hpp"
#include "fusehide/filters/read_out_page.hpp"
#include "fusehide/policy/path_policy.hpp"
#include "runtime_stubs.hpp"

#include <memory>

using namespace fusehide;

namespace {
constexpr uint32_t kUid = 10123;
constexpr uint64_t kDataDir = 7;
constexpr uint64_t kAppFilesDir = 42;
constexpr uint64_t kUntrackedDir = 99;

hosttest::StubRuntime Runtime() {
    auto rule = std::make_shared<CompiledHideRule>();
    rule->hiddenRootEntryNames = {"Secret"};
    rule->hiddenRelativePaths = {"Android/data/com.example.hidden"};
    CompileHiddenTargetSets(*rule);
    return hosttest::StubRuntime(
        rule, {{kDataDir, "/storage/emulated/0/Android/data"},
               {kAppFilesDir, "/storage/emulated/0/Android/data/com.example.app/files"}});
}
}  // namespace

TEST(a_configured_direct_entry_of_android_data_is_removed_from_its_listing) {
    const auto runtime = Runtime();
    CHECK(MayFilterReadOutRecords(kDataDir));
    CHECK(HiddenPathPolicy::ShouldFilterHiddenRootDirent(kUid, kDataDir, "com.example.hidden",
                                                         kDataDir != 0));
}

TEST(a_deeper_entry_named_like_a_root_entry_stays_listed) {
    const auto runtime = Runtime();
    CHECK(MayFilterReadOutRecords(kAppFilesDir));
    CHECK(!HiddenPathPolicy::ShouldFilterHiddenRootDirent(kUid, kAppFilesDir, "Secret",
                                                          kAppFilesDir != 0));
}

TEST(a_listing_whose_path_is_not_tracked_removes_nothing_by_name) {
    const auto runtime = Runtime();
    CHECK(!HiddenPathPolicy::ShouldFilterHiddenRootDirent(kUid, kUntrackedDir, "Secret",
                                                          kUntrackedDir != 0));
}

// The name-only form (no listed directory) would remove that deeper entry, which is why a
// postfilter page of an unknown directory is not filtered at all.
TEST(the_name_only_form_cannot_tell_depth_and_is_not_used_for_postfilter_pages) {
    const auto runtime = Runtime();
    CHECK(HiddenPathPolicy::ShouldFilterHiddenRootDirent(kUid, 0, "Secret", false));
    CHECK(!MayFilterReadOutRecords(0));
}
