// Config names arrive through GetStringUTFChars as JNI modified UTF-8: a character above U+FFFF
// is a surrogate pair of two 3-byte sequences. FUSE names are standard UTF-8 (one 4-byte sequence).
#include "check.hpp"
#include "fusehide/jni/modified_utf8.hpp"
#include "fusehide/policy/path_policy.hpp"

using namespace fusehide;

namespace {
// U+1F4C1 FILE FOLDER
const std::string kFolderModified = "\xED\xA0\xBD\xED\xB3\x81";
const std::string kFolderUtf8 = "\xF0\x9F\x93\x81";
}  // namespace

TEST(config_name_with_emoji_matches_the_fuse_name) {
    const std::string config = ConfigStringFromModifiedUtf8(kFolderModified + "Secret");
    CHECK_EQ(config, kFolderUtf8 + "Secret");
    CHECK_EQ(CanonicalizeHiddenEntryNameForMatch(config),
             CanonicalizeHiddenEntryNameForMatch(kFolderUtf8 + "Secret"));
    CHECK(CanonicalizeHiddenEntryNameForMatch(config) != CanonicalizeHiddenEntryNameForMatch("Secret"));
    CHECK_EQ(CanonicalizeRelativeHiddenPathForMatch(ConfigStringFromModifiedUtf8("a/" + kFolderModified)),
             std::string("a/") + kFolderUtf8);
}

TEST(config_strings_round_trip_to_modified_utf8) {
    const std::string modified = "x" + kFolderModified + "\xC3\xA9" + kFolderModified;
    CHECK_EQ(ModifiedUtf8FromConfigString(ConfigStringFromModifiedUtf8(modified)), modified);
    CHECK_EQ(ModifiedUtf8FromConfigString("Download/private"), std::string("Download/private"));
}

TEST(unpaired_or_malformed_sequences_are_kept_as_they_are) {
    CHECK_EQ(ConfigStringFromModifiedUtf8("\xED\xA0\xBD" "x"), std::string("\xED\xA0\xBD" "x"));
    CHECK_EQ(ConfigStringFromModifiedUtf8("\xED\xB3\x81\xED\xA0\xBD"), std::string("\xED\xB3\x81\xED\xA0\xBD"));
    CHECK_EQ(ConfigStringFromModifiedUtf8("\xED\xA0"), std::string("\xED\xA0"));
    CHECK_EQ(ModifiedUtf8FromConfigString("\xF0\x9F"), std::string("\xF0\x9F"));
}
