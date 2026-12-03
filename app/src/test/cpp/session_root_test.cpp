// The root a FUSE session serves follows the daemon's own Android user: MediaProvider starts
// every user's daemon on /storage/emulated (vold EmulatedVolume setPath + onVolumeChecking) and
// that user's tree is /storage/emulated/<user>; its FUSE mount is /mnt/user/<user>/emulated.
#include "check.hpp"
#include "fusehide/filters/sensitive_direntplus_cache.hpp"
#include "fusehide/policy/path_policy.hpp"

#include <cstring>

using namespace fusehide;

namespace {
std::optional<std::string> S(std::string v) { return v; }
}  // namespace

TEST(user_zero_session_roots_are_unchanged) {
    for (const char* src : {"/storage/emulated", "/storage/emulated/0", "/data/media/0",
                            "/mnt/user/0/primary", "/mnt/user/0/emulated/0"})
        CHECK_EQ(SessionRootPathForSource(src, 0), std::string("/storage/emulated/0"));
    CHECK_EQ(SessionRootPathForSource("/mnt/media_rw/1A2B-3C4D", 0), std::string("/storage/1A2B-3C4D"));
    CHECK_EQ(SessionRootPathForSource("/storage/1A2B-3C4D", 0), std::string("/storage/1A2B-3C4D"));
    CHECK_EQ(SessionRootPathForSource("/data/media/10", 0), std::string());
    CHECK(ExpectedRootForFuseMount("/storage/emulated", 0) == S("/storage/emulated/0"));
    CHECK(ExpectedRootForFuseMount("/mnt/user/0/emulated", 0) == S("/storage/emulated/0"));
    CHECK(ExpectedRootForFuseMount("/mnt/user/0/1A2B-3C4D", 0) == S("/storage/1A2B-3C4D"));
    CHECK(ExpectedRootForFuseMount("/storage/1A2B-3C4D", 0) == S("/storage/1A2B-3C4D"));
    CHECK(!ExpectedRootForFuseMount("/mnt/user/10/emulated", 0).has_value());
    CHECK(!ExpectedRootForFuseMount("/mnt/user/0/emulated/10", 0).has_value());
    CHECK(!ExpectedRootForFuseMount("/mnt/pass_through/0/emulated", 0).has_value());
}

TEST(work_profile_daemon_serves_its_own_user_root) {
    for (const char* src : {"/storage/emulated", "/storage/emulated/10", "/data/media/10",
                            "/mnt/user/10/primary", "/mnt/user/10/emulated/10"})
        CHECK_EQ(SessionRootPathForSource(src, 10), std::string("/storage/emulated/10"));
    CHECK_EQ(SessionRootPathForSource("/data/media/0", 10), std::string());
    CHECK(ExpectedRootForFuseMount("/storage/emulated", 10) == S("/storage/emulated/10"));
    CHECK(ExpectedRootForFuseMount("/mnt/user/10/emulated", 10) == S("/storage/emulated/10"));
    CHECK(ExpectedRootForFuseMount("/mnt/user/10/1A2B-3C4D", 10) == S("/storage/1A2B-3C4D"));
    CHECK(!ExpectedRootForFuseMount("/mnt/user/0/emulated", 10).has_value());
    CHECK(!ExpectedRootForFuseMount("/mnt/user/0/1A2B-3C4D", 10).has_value());
}

TEST(root_child_inode_is_found_by_the_own_user_name) {
    // two READDIRPLUS records of FUSE_ROOT_ID: "0" (nodeid 7) and "10" (nodeid 9)
    std::vector<char> buf;
    auto add = [&](const char* name, uint64_t nodeid) {
        const size_t len = std::strlen(name), padded = (len + 7) & ~size_t{7};
        std::vector<char> rec(128 + 24 + padded, 0);
        std::memcpy(rec.data(), &nodeid, sizeof(nodeid));
        const uint32_t namelen = static_cast<uint32_t>(len);
        std::memcpy(rec.data() + 128 + 16, &namelen, sizeof(namelen));
        std::memcpy(rec.data() + 152, name, len);
        buf.insert(buf.end(), rec.begin(), rec.end());
    };
    add("0", 7);
    add("10", 9);
    CHECK(FindUserRootDirentplusNodeId(std::span<const char>(buf), "0") == std::optional<uint64_t>(7));
    CHECK(FindUserRootDirentplusNodeId(std::span<const char>(buf), "10") == std::optional<uint64_t>(9));
}
