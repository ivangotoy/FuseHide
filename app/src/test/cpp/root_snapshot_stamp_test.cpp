// The filtered root listing is cached per uid and served while nothing changed. FuseHide bumps
// generations for rule changes and for root mutations it sees through FUSE; a root entry created,
// removed or renamed outside FUSE (MediaProvider's own lower-fs writes, a root shell on the lower
// path) bumps none, so the lower directory's identity and change times must also match.
#include "check.hpp"
#include "fusehide/core/root_snapshot_cache.hpp"

using namespace fusehide;

namespace {
RootSnapshotStamp Stamp() {
    RootSnapshotStamp stamp;
    stamp.configGeneration = 3;
    stamp.packageSetGeneration = 5;
    stamp.parentGeneration = 7;
    stamp.dirKnown = true;
    stamp.dirDev = 0x10;
    stamp.dirIno = 0x20;
    stamp.dirMtimeNs = 1000;
    stamp.dirCtimeNs = 1000;
    return stamp;
}
}  // namespace

TEST(unchanged_root_serves_the_cached_listing) {
    CHECK(RootSnapshotStampMatches(Stamp(), Stamp()));
}

TEST(a_generation_bump_invalidates) {
    auto live = Stamp();
    live.parentGeneration++;
    CHECK(!RootSnapshotStampMatches(Stamp(), live));
}

TEST(a_root_change_outside_fuse_invalidates) {
    auto live = Stamp();
    live.dirMtimeNs = 2000;
    CHECK(!RootSnapshotStampMatches(Stamp(), live));
    live = Stamp();
    live.dirCtimeNs = 2000;
    CHECK(!RootSnapshotStampMatches(Stamp(), live));
}

TEST(another_directory_invalidates) {
    auto live = Stamp();
    live.dirIno = 0x21;
    CHECK(!RootSnapshotStampMatches(Stamp(), live));
    live = Stamp();
    live.dirDev = 0x11;
    CHECK(!RootSnapshotStampMatches(Stamp(), live));
}

TEST(an_unknown_directory_state_is_never_served_from_cache) {
    auto cached = Stamp();
    cached.dirKnown = false;
    CHECK(!RootSnapshotStampMatches(cached, Stamp()));
    auto live = Stamp();
    live.dirKnown = false;
    CHECK(!RootSnapshotStampMatches(Stamp(), live));
}
