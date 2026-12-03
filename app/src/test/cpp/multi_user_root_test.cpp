// Every Android user has its own emulated tree /storage/emulated/<user> (vold EmulatedVolume
// setPath("/storage/emulated") + per-user dirs; one MediaProvider FUSE daemon per user). Rules
// apply there exactly as under /storage/emulated/0, with the emulated (not public-volume)
// hide-all switch and exemptions.
#include "check.hpp"
#include "fusehide/policy/path_policy.hpp"

using namespace fusehide;

namespace {
std::optional<std::string_view> Root(std::string_view p) { return VisibleStorageRootForPath(p); }

CompiledHideRule HideAllEmulatedRule() {
    CompiledHideRule rule;
    rule.enableHideAllRootEntries = true;
    rule.enableHideAllPublicRootEntries = false;
    rule.hideAllRootEntriesExemptionSet = {"android"};
    rule.hideAllPublicRootEntriesExemptionSet = {"dcim"};
    return rule;
}
}  // namespace

TEST(user_zero_root_is_unchanged) {
    CHECK(Root("/storage/emulated/0") == std::optional<std::string_view>("/storage/emulated/0"));
    CHECK(Root("/storage/emulated/0/Download") == std::optional<std::string_view>("/storage/emulated/0"));
    const auto rule = HideAllEmulatedRule();
    CHECK(HideAllForStorageRoot(rule, "/storage/emulated/0"));
    CHECK(!IsWildcardRootEntryCandidate(rule, "Android", "/storage/emulated/0"));
    CHECK(IsWildcardRootEntryCandidate(rule, "DCIM", "/storage/emulated/0"));
}

TEST(other_users_emulated_roots_are_visible_roots) {
    CHECK(Root("/storage/emulated/10") == std::optional<std::string_view>("/storage/emulated/10"));
    CHECK(Root("/storage/emulated/10/Download/x") == std::optional<std::string_view>("/storage/emulated/10"));
    CHECK(Root("/storage/emulated/999") == std::optional<std::string_view>("/storage/emulated/999"));
    CHECK(RelativePathForVisibleRoot("/storage/emulated/10/Download//x/") == std::optional<std::string>("Download/x"));
}

TEST(other_users_roots_use_the_emulated_switch_and_exemptions) {
    const auto rule = HideAllEmulatedRule();
    CHECK(HideAllForStorageRoot(rule, "/storage/emulated/10"));
    CHECK(!IsWildcardRootEntryCandidate(rule, "Android", "/storage/emulated/10"));
    CHECK(IsWildcardRootEntryCandidate(rule, "DCIM", "/storage/emulated/10"));
    CHECK(!HideAllForStorageRoot(rule, "/storage/1A2B-3C4D"));
}

TEST(non_user_emulated_entries_stay_unrecognised) {
    for (const char* p : {"/storage/emulated", "/storage/emulated/", "/storage/emulated/x",
                          "/storage/emulated/10x", "/storage/emulated/01", "/storage/emulated/-1",
                          "/storage/emulated/1234567", "/storage/emulatedx/0"}) {
        if (Root(p).has_value()) {
            std::fprintf(stderr, "unexpected root for %s\n", p);
            CHECK(false);
        }
    }
}

TEST(only_the_own_users_root_claims_the_session_root) {
    CHECK(MayClaimSessionRoot("/storage/emulated/0", 0));
    CHECK(!MayClaimSessionRoot("/storage/emulated/10", 0));
    CHECK(MayClaimSessionRoot("/storage/emulated/10", 10));
    CHECK(!MayClaimSessionRoot("/storage/emulated/0", 10));
    CHECK(MayClaimSessionRoot("/storage/1A2B-3C4D", 0));
    CHECK(MayClaimSessionRoot("/storage/1A2B-3C4D", 10));
}
