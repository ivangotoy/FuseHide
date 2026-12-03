// Public volumes are mounted at /storage/<fsUuid>. vfat and exFAT give XXXX-XXXX; volumes formatted
// with other file systems give a 16-hex-digit serial or a full 36-character UUID.
#include "check.hpp"
#include "fusehide/policy/path_policy.hpp"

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
    for (const char* path : {"/storage/emulated", "/storage/emulated/0x", "/storage/self/primary",
                             "/storage/1A2B-3C4", "/storage/1A2B-3C4D5", "/storage/-1A2B3C4D",
                             "/storage/1A2B--3C4D", "/storage/1A2B-3C4G", "/storage/1A2B3C4D",
                             "/storage/0123456789ABCDEF0",
                             "/storage/3e1f6a52-0b6d-4c1e-9f2a-7d5b8c9e0a1",
                             "/storage/3e1f6a520b6d-4c1e-9f2a-7d5b8c9e0a11", "/storage/"}) {
        if (VisibleStorageRootForPath(path).has_value()) {
            std::fprintf(stderr, "unexpected root for %s\n", path);
            CHECK(false);
        }
    }
}
