// Matching rules the hide policy depends on (behaviour of the upstream code at the fork point).
#include "check.hpp"
#include "fusehide/policy/path_policy.hpp"

using namespace fusehide;

TEST(normalize_relative_path_trims_and_collapses_slashes) {
    CHECK_EQ(NormalizeRelativeHiddenPath("/Download//private/"), std::string("Download/private"));
    CHECK_EQ(NormalizeRelativeHiddenPath("a"), std::string("a"));
    CHECK_EQ(NormalizeRelativeHiddenPath("///"), std::string(""));
}

TEST(canonical_names_fold_ascii_case_and_drop_ignorables) {
    CHECK_EQ(CanonicalizeHiddenEntryNameForMatch("MT2"), std::string("mt2"));
    CHECK_EQ(CanonicalizeHiddenEntryNameForMatch("s\xE2\x80\x8Bu"), std::string("su"));  // U+200B
    CHECK_EQ(CanonicalizeRelativeHiddenPathForMatch("/Download//Private/"),
             std::string("download/private"));
}

TEST(primary_storage_root_is_recognised) {
    CHECK(VisibleStorageRootForPath("/storage/emulated/0") == std::optional<std::string_view>("/storage/emulated/0"));
    CHECK(VisibleStorageRootForPath("/storage/emulated/0/Download") == std::optional<std::string_view>("/storage/emulated/0"));
    CHECK(!VisibleStorageRootForPath("/storage/emulated/01").has_value());
    CHECK(VisibleStorageRootForPath("/storage/1A2B-3C4D/x") == std::optional<std::string_view>("/storage/1A2B-3C4D"));
    CHECK(!VisibleStorageRootForPath("/storage/self/primary").has_value());
    CHECK(!VisibleStorageRootForPath("/storage/emulated").has_value());
}

TEST(relative_path_for_visible_root) {
    CHECK(RelativePathForVisibleRoot("/storage/emulated/0/Download//x/") == std::optional<std::string>("Download/x"));
    CHECK(!RelativePathForVisibleRoot("/data/media/0/Download").has_value());
}
