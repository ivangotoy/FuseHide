// The inode-to-path table of a session is capped. A user root that does not hold the session's
// root slot (user 0 and its clone reach each other's tree through one session) is known only by
// its tracked path, so a full table must still take a visible storage root, or the configured
// root entries under it are not matched.
#include "check.hpp"
#include "fusehide/core/inode_path_tracking.hpp"

#include <map>
#include <unordered_map>

using namespace fusehide::inode_tracking;

namespace {
constexpr size_t kCap = 2;

UpdateKind Add(std::unordered_map<uint64_t, std::string>& forward,
               std::map<std::string, uint64_t, std::less<>>& reverse,
               std::unordered_set<uint64_t>& trusted, uint64_t ino, std::string_view path,
               bool visibleRoot) {
    const bool allowNew = MayTrackNewPath(visibleRoot, forward.size(), kCap);
    return Observe(forward, reverse, trusted, ino, path, false, allowNew, [](uint64_t) {}).kind;
}
}  // namespace

TEST(a_full_table_still_tracks_a_visible_root) {
    std::unordered_map<uint64_t, std::string> forward;
    std::map<std::string, uint64_t, std::less<>> reverse;
    std::unordered_set<uint64_t> trusted;
    CHECK(Add(forward, reverse, trusted, 11, "/storage/emulated/0/Secret/a", false) ==
          UpdateKind::Added);
    CHECK(Add(forward, reverse, trusted, 12, "/storage/emulated/0/Secret/b", false) ==
          UpdateKind::Added);
    CHECK(Add(forward, reverse, trusted, 13, "/storage/emulated/0/Secret/c", false) ==
          UpdateKind::Ignored);
    CHECK(Add(forward, reverse, trusted, 20, "/storage/emulated/10", true) == UpdateKind::Added);
    CHECK(forward.count(20) == 1 && forward[20] == "/storage/emulated/10");
}

TEST(other_paths_stop_at_the_cap) {
    CHECK(MayTrackNewPath(false, kCap - 1, kCap));
    CHECK(!MayTrackNewPath(false, kCap, kCap));
    CHECK(MayTrackNewPath(true, kCap, kCap));
}
