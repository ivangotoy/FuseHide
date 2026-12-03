// vold names: a public volume mounts at /storage/<fsUuid> (vfat/exFAT XXXX-XXXX) or, without a
// UUID, at /storage/public:<major>,<minor> (PublicVolume.cpp:51,119-133). An adopted volume's
// emulated storage is /storage/<36-char fsUuid>/<user> (EmulatedVolume.cpp main:57-63).
#include "check.hpp"
#include "fusehide/policy/path_policy.hpp"

using namespace fusehide;

namespace {
bool Root(std::string_view path, std::string_view root) {
    return VisibleStorageRootForPath(path) == std::optional<std::string_view>(root);
}
constexpr const char* kUuid = "3e1f6a52-0b6d-4c1e-9f2a-7d5b8c9e0a11";
}  // namespace

TEST(uuid_less_public_volume_is_recognised) {
    CHECK(Root("/storage/public:179,65", "/storage/public:179,65"));
    CHECK(Root("/storage/public:8,1/DCIM", "/storage/public:8,1"));
    for (const char* p : {"/storage/public:179", "/storage/public:179,", "/storage/public:,65",
                          "/storage/public:179,65x", "/storage/public:a,1", "/storage/public"}) {
        if (VisibleStorageRootForPath(p).has_value()) {
            std::fprintf(stderr, "unexpected root for %s\n", p);
            CHECK(false);
        }
    }
}

TEST(adopted_storage_user_tree_is_an_emulated_user_root) {
    const std::string base = std::string("/storage/") + kUuid;
    CHECK(Root(base + "/0/DCIM", base + "/0"));
    CHECK(Root(base + "/10", base + "/10"));
    CHECK(EmulatedUserIdForRoot(base + "/10") == std::optional<uint32_t>(10));
    CompiledHideRule rule;
    rule.enableHideAllRootEntries = true;
    CHECK(HideAllForStorageRoot(rule, base + "/0"));
    // a non-user child keeps the released 36-character public-volume reading
    CHECK(Root(base + "/DCIM", base));
}
