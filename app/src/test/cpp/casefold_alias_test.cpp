// The lower filesystem of emulated storage folds names with full Unicode case folding
// (fs/unicode: NFD + CaseFolding.txt status C and F), so these spellings open the same
// directory entry as their ASCII form and must match the same hide rule.
#include "check.hpp"
#include "fusehide/policy/path_policy.hpp"

using namespace fusehide;

TEST(casefold_aliases_of_ascii_names_match_the_hidden_name) {
    CHECK_EQ(CanonicalizeHiddenEntryNameForMatch("\xC5\xBFu"), std::string("su"));           // U+017F
    CHECK_EQ(CanonicalizeHiddenEntryNameForMatch("\xC5\xBF\xE2\x80\x8BU"), std::string("su")); // + U+200B
    CHECK_EQ(CanonicalizeHiddenEntryNameForMatch("\xE2\x84\xAA" "ey"), std::string("key"));  // U+212A
    CHECK_EQ(CanonicalizeHiddenEntryNameForMatch("\xEF\xAC\x86uff"), std::string("stuff"));  // U+FB06
    CHECK_EQ(CanonicalizeHiddenEntryNameForMatch("\xEF\xAC\x81le"), std::string("file"));    // U+FB01
    CHECK_EQ(CanonicalizeHiddenEntryNameForMatch("gro\xC3\x9F"), std::string("gross"));      // U+00DF
    CHECK_EQ(CanonicalizeHiddenEntryNameForMatch("GRO\xE1\xBA\x9E"), std::string("gross"));  // U+1E9E
    CHECK_EQ(CanonicalizeRelativeHiddenPathForMatch("Download/\xC5\xBF" "ecret/"),
             std::string("download/secret"));
}

TEST(names_without_aliases_are_unchanged) {
    CHECK_EQ(CanonicalizeHiddenEntryNameForMatch("caf\xC3\xA9"), std::string("caf\xC3\xA9"));
    CHECK_EQ(CanonicalizeHiddenEntryNameForMatch("\xF0\x9F\x93\x81" "A"), std::string("\xF0\x9F\x93\x81" "a"));
    CHECK_EQ(CanonicalizeHiddenEntryNameForMatch("Su"), std::string("su"));
}
