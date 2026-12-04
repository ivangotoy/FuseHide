// FUSE_ROOT_ID of an emulated session is /storage/emulated and its children are user trees. A
// profile that shares media with its parent (a clone) is served by the parent's MediaProvider in a
// second session on the same source path, so its tree /storage/emulated/<clone> is reached through
// lookup(1, "<clone>"), and user 0 and its clone may reach each other's tree. That child gets its
// path; only the daemon's own root is claimed as the session's root slot from this lookup.
#include "check.hpp"
#include "fusehide/policy/path_policy.hpp"
#include "runtime_stubs.hpp"

#include <memory>

using namespace fusehide;

namespace {
constexpr std::string_view kOwnRoot = "/storage/emulated/0";
}  // namespace

TEST(the_own_user_child_is_the_own_root_and_may_claim_it) {
    const auto child = EmulatedRootChildForName("0", 0, kOwnRoot);
    CHECK(child.has_value());
    CHECK(child.has_value() && child->path == "/storage/emulated/0");
    CHECK(child.has_value() && child->ownRoot);
}

TEST(another_user_child_is_that_users_root_without_claiming_the_slot) {
    const auto child = EmulatedRootChildForName("10", 0, kOwnRoot);
    CHECK(child.has_value());
    CHECK(child.has_value() && child->path == "/storage/emulated/10");
    CHECK(child.has_value() && !child->ownRoot);
    CHECK(!MayClaimSessionRoot("/storage/emulated/10", 0));
}

TEST(a_child_that_is_not_a_user_id_is_not_a_root) {
    for (const char* name : {"obb", "010", "", "1234567", "1a", "-1"}) {
        CHECK(!EmulatedRootChildForName(name, 0, kOwnRoot).has_value());
    }
}

// Another user's name is mapped only when the session serves /storage/emulated: under an
// unrecognised or public source FUSE_ROOT_ID is not /storage/emulated.
TEST(another_user_child_is_mapped_only_in_an_emulated_session) {
    CHECK(!EmulatedRootChildForName("10", 0, "").has_value());
    CHECK(!EmulatedRootChildForName("10", 0, "/storage/1A2B-3C4D").has_value());
    CHECK(EmulatedRootChildForName("0", 0, "").has_value());
}

// With the clone root tracked, a listing of it is filtered by path like the own root: a configured
// root entry is a target there, a deeper entry with the same name is not.
TEST(a_tracked_clone_root_hides_its_configured_root_entry_by_path) {
    auto rule = std::make_shared<CompiledHideRule>();
    rule->hiddenRootEntryNames = {"Secret"};
    CompileHiddenTargetSets(*rule);
    const hosttest::StubRuntime runtime(
        rule, {{5, "/storage/emulated/10"}, {6, "/storage/emulated/10/Download"}});
    CHECK(HiddenPathPolicy::ShouldFilterHiddenRootDirent(10123, 5, "Secret", true));
    CHECK(!HiddenPathPolicy::ShouldFilterHiddenRootDirent(10123, 6, "Secret", true));
}
