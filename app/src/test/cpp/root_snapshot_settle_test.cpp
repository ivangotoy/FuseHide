// A root listing is stored with the stamp sampled before the read and served while the live stamp
// matches. File times move in coarse steps (two seconds for the mtime on FAT), so a root entry
// created or removed right after the stamp can leave it unchanged and the stale listing served. A
// root that changed in the last two seconds is therefore read again instead of served from cache.
// These cases drive the real stamp, store and lookup on a directory under TMPDIR.
#include <dirent.h>
#include <fcntl.h>
#include <unistd.h>

#include <chrono>
#include <cstdlib>
#include <string>
#include <thread>

#include "check.hpp"
#include "fusehide/core/root_snapshot_cache.hpp"

using namespace fusehide;

namespace {
std::string MakeRoot() {
    const char* base = std::getenv("TMPDIR");
    std::string root =
        std::string(base != nullptr && *base != '\0' ? base : "/tmp") + "/fusehide-root-XXXXXX";
    return mkdtemp(root.data()) != nullptr ? root : std::string();
}

// Stores a listing of root read under a fresh stamp, then looks it up as the next read would.
bool ServedFromCache(uint32_t uid, const std::string& root) {
    DIR* dirp = opendir(root.c_str());
    if (dirp == nullptr) {
        return false;
    }
    const auto rule = std::make_shared<const CompiledHideRule>();
    const RootSnapshotStamp stamp = SampleRootSnapshotStamp(dirp);
    MaybeStoreRootSnapshotCache(
        uid, root, rule, stamp,
        DirectoryEntries{std::make_shared<mediaprovider::fuse::DirectoryEntry>("Download", 4)});
    const bool served =
        LookupRootSnapshotCache<DirectoryEntries>(uid, root, rule, dirp).has_value();
    closedir(dirp);
    return served;
}
}  // namespace

TEST(a_root_listing_read_right_after_the_root_changed_is_not_served_from_cache) {
    const std::string root = MakeRoot();
    CHECK(!root.empty());
    if (root.empty()) {
        return;
    }
    const std::string entry = root + "/Download";
    const int fd = open(entry.c_str(), O_CREAT | O_WRONLY, 0600);
    CHECK(fd >= 0);
    if (fd >= 0) {
        close(fd);
    }
    CHECK(!ServedFromCache(10123, root));
    unlink(entry.c_str());
    rmdir(root.c_str());
}

TEST(a_root_listing_of_a_settled_root_is_served_from_cache) {
    const std::string root = MakeRoot();
    CHECK(!root.empty());
    if (root.empty()) {
        return;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(2200));
    CHECK(ServedFromCache(10124, root));
    rmdir(root.c_str());
}
