// Public volumes are mounted at /storage/<fsUuid>. vfat and exFAT give XXXX-XXXX; volumes formatted
// with other file systems give a 16-hex-digit serial or a full 36-character UUID.
#include "check.hpp"
#include "fusehide/policy/path_policy.hpp"
#include "runtime_stubs.hpp"

#include <memory>

using namespace fusehide;

namespace {
bool Root(std::string_view path, std::string_view root) {
    return VisibleStorageRootForPath(path) == std::optional<std::string_view>(root);
}
}  // namespace

TEST(public_volume_names_of_other_file_systems_are_recognised) {
    CHECK(Root("/storage/1A2B-3C4D/Download", "/storage/1A2B-3C4D"));
    CHECK(Root("/storage/0123456789ABCDEF", "/storage/0123456789ABCDEF"));
    CHECK(Root("/storage/0123456789abcdef/x", "/storage/0123456789abcdef"));
    CHECK(Root("/storage/3e1f6a52-0b6d-4c1e-9f2a-7d5b8c9e0a11/DCIM",
               "/storage/3e1f6a52-0b6d-4c1e-9f2a-7d5b8c9e0a11"));
}

TEST(non_volume_storage_entries_stay_unrecognised) {
    for (const char* path :
         {"/storage/emulated", "/storage/emulated/0x", "/storage/self/primary", "/storage/1A2B-3C4",
          "/storage/1A2B-3C4D5", "/storage/-1A2B3C4D", "/storage/1A2B--3C4D", "/storage/1A2B-3C4G",
          "/storage/1A2B3C4D", "/storage/0123456789ABCDEF0",
          "/storage/3e1f6a52-0b6d-4c1e-9f2a-7d5b8c9e0a1",
          "/storage/3e1f6a520b6d-4c1e-9f2a-7d5b8c9e0a11", "/storage/"}) {
        if (VisibleStorageRootForPath(path).has_value()) {
            std::fprintf(stderr, "unexpected root for %s\n", path);
            CHECK(false);
        }
    }
}

// vfat (fs/fat/namei_vfat.c vfat_striptail_len) and exFAT (fs/exfat/namei.c exfat_striptail_len)
// drop the dots at the end of a name; f2fs and ext4 under emulated storage keep them.
TEST(a_hidden_name_with_dots_at_its_end_is_hidden_on_a_card_only) {
    constexpr uint32_t kUid = 10123;
    constexpr uint64_t kCard = 3, kCardDownload = 4, kPhone = 5;
    auto rule = std::make_shared<CompiledHideRule>();
    rule->hiddenRootEntryNames = {"Secret"};
    rule->hiddenRelativePaths = {"Download/private"};
    CompileHiddenTargetSets(*rule);
    const hosttest::StubRuntime runtime(rule,
                                        {{kCard, "/storage/1A2B-3C4D"},
                                         {kCardDownload, "/storage/1A2B-3C4D/Download"},
                                         {kPhone, "/storage/emulated/0"}},
                                        kCard);
    const std::string card = "/storage/1A2B-3C4D/", phone = "/storage/emulated/0/";
    for (const char* name : {"Download/private", "Download/private.", "Download/PRIVATE...",
                             "Download./private", "Download../private./", "Secret", "Secret."}) {
        CHECK(HiddenPathPolicy::IsExactHiddenTargetPath(kUid, card + name));
        CHECK(HiddenPathPolicy::IsAnyHiddenSubtreePath(kUid, card + name));
    }
    CHECK(HiddenPathPolicy::IsAnyHiddenSubtreePath(kUid, card + "Download/private./a.txt"));
    CHECK(HiddenPathPolicy::IsAnyHiddenSubtreePath(kUid, card + "Secret./a.txt"));
    CHECK(IsParentOfExactHiddenTargetPath(kUid, card + "Download."));
    CHECK(HiddenPathPolicy::IsHiddenRootEntryLookup(kUid, kCard, "Secret."));
    CHECK(HiddenPathPolicy::ShouldFilterHiddenRootDirent(kUid, kCardDownload, "private.", false));
    for (const char* name : {"Download/private.txt", "Download/.private", "Download/...",
                             "Secret.txt", "..", "Download/../private", "Download/privat."}) {
        CHECK(!HiddenPathPolicy::IsAnyHiddenSubtreePath(kUid, card + name));
    }
    for (const char* name : {"Download/private.", "Download./private", "Secret."}) {
        CHECK(!HiddenPathPolicy::IsAnyHiddenSubtreePath(kUid, phone + name));
        CHECK(!HiddenPathPolicy::IsExactHiddenTargetPath(kUid, phone + name));
    }
    CHECK(!IsParentOfExactHiddenTargetPath(kUid, phone + "Download."));
}

// NTFS, ext4 and f2fs drives keep the dots: private. is another file there
TEST(a_hidden_name_with_dots_at_its_end_stays_visible_on_other_file_systems) {
    constexpr uint64_t kDrive = 3;
    auto rule = std::make_shared<CompiledHideRule>();
    rule->hiddenRootEntryNames = {"Secret"};
    rule->hiddenRelativePaths = {"Download/private"};
    CompileHiddenTargetSets(*rule);
    for (const std::string drive :
         {"/storage/0123456789ABCDEF", "/storage/3e1f6a52-0b6d-4c1e-9f2a-7d5b8c9e0a11"}) {
        const hosttest::StubRuntime runtime(rule, {{kDrive, drive}}, kDrive);
        CHECK(HiddenPathPolicy::IsAnyHiddenSubtreePath(10123, drive + "/Download/private"));
        CHECK(!HiddenPathPolicy::IsAnyHiddenSubtreePath(10123, drive + "/Download/private."));
        CHECK(HiddenPathPolicy::IsHiddenRootEntryLookup(10123, kDrive, "Secret"));
        CHECK(!HiddenPathPolicy::IsHiddenRootEntryLookup(10123, kDrive, "Secret."));
    }
    // vold's name for a card without a serial
    const hosttest::StubRuntime runtime(rule, {});
    CHECK(HiddenPathPolicy::IsExactHiddenTargetPath(10123,
                                                    "/storage/public:179,1/Download/private."));
}

TEST(a_target_written_with_a_dot_at_its_end_still_matches_itself) {
    auto rule = std::make_shared<CompiledHideRule>();
    rule->hiddenRelativePaths = {"Download/odd."};
    CompileHiddenTargetSets(*rule);
    const hosttest::StubRuntime runtime(rule, {});
    CHECK(HiddenPathPolicy::IsExactHiddenTargetPath(10123, "/storage/emulated/0/Download/odd."));
    CHECK(HiddenPathPolicy::IsExactHiddenTargetPath(10123, "/storage/1A2B-3C4D/Download/odd."));
}
