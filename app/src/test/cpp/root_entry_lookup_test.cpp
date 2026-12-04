// A session holds one root slot, but user 0 and its clone may reach each other's tree through it
// (MediaProvider isAppCloneUserPair cross-user access). A lookup of a configured root entry is
// hidden in the tree that holds the slot and in a tracked user root that does not.
#include "check.hpp"
#include "fusehide/policy/path_policy.hpp"
#include "runtime_stubs.hpp"

#include <memory>

using namespace fusehide;

namespace {
constexpr uint32_t kUid = 10123;
constexpr uint64_t kOwnRoot = 3;
constexpr uint64_t kCloneRoot = 5;
constexpr uint64_t kCloneDownload = 6;
constexpr uint64_t kUntracked = 9;

hosttest::StubRuntime Runtime() {
    auto rule = std::make_shared<CompiledHideRule>();
    rule->hiddenRootEntryNames = {"Secret"};
    CompileHiddenTargetSets(*rule);
    return hosttest::StubRuntime(rule,
                                 {{kOwnRoot, "/storage/emulated/0"},
                                  {kCloneRoot, "/storage/emulated/10"},
                                  {kCloneDownload, "/storage/emulated/10/Download"}},
                                 kOwnRoot);
}
}  // namespace

TEST(a_root_entry_lookup_in_the_slot_root_is_hidden) {
    const auto runtime = Runtime();
    CHECK(HiddenPathPolicy::IsHiddenRootEntryLookup(kUid, kOwnRoot, "Secret"));
    CHECK(!HiddenPathPolicy::IsHiddenRootEntryLookup(kUid, kOwnRoot, "Music"));
}

TEST(a_root_entry_lookup_in_another_tracked_user_root_is_hidden) {
    const auto runtime = Runtime();
    CHECK(HiddenPathPolicy::IsHiddenRootEntryLookup(kUid, kCloneRoot, "Secret"));
    CHECK(!HiddenPathPolicy::IsHiddenRootEntryLookup(kUid, kCloneRoot, "Music"));
}

TEST(a_same_name_lookup_below_a_user_root_is_not_a_root_entry) {
    const auto runtime = Runtime();
    CHECK(!HiddenPathPolicy::IsHiddenRootEntryLookup(kUid, kCloneDownload, "Secret"));
    CHECK(!HiddenPathPolicy::IsHiddenRootEntryLookup(kUid, kUntracked, "Secret"));
}
