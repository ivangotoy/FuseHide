// A filtered root listing is stored in the root snapshot cache only when it was read in the live
// session, for a root path, is a real listing (a first entry with a name: not empty, not
// MediaProvider's error result) and no rule, package-set or root generation moved while it was
// read. Anything else would serve a listing that no longer matches what the caller may see.
#include "check.hpp"
#include "fusehide/core/root_snapshot_cache.hpp"

using namespace fusehide;
using mediaprovider::fuse::DirectoryEntry;

namespace {
int gSessionObject = 0;

RootSnapshotStamp Stamp() {
    RootSnapshotStamp stamp;
    stamp.session = SessionToken{&gSessionObject, 4};
    stamp.configGeneration = 3;
    stamp.packageSetGeneration = 5;
    stamp.parentGeneration = 7;
    return stamp;
}

DirectoryEntries Shared(std::initializer_list<const char*> names) {
    DirectoryEntries entries;
    for (const char* name : names)
        entries.push_back(std::make_shared<DirectoryEntry>(name, 4));
    return entries;
}

ValueDirectoryEntries Values(std::initializer_list<const char*> names) {
    ValueDirectoryEntries entries;
    for (const char* name : names)
        entries.emplace_back(name, 4);
    return entries;
}
}  // namespace

TEST(a_named_root_listing_is_cacheable_in_both_abis) {
    CHECK(RootSnapshotListingCacheable(Shared({"DCIM", "Download"})));
    CHECK(RootSnapshotListingCacheable(Values({"DCIM", "Download"})));
}

TEST(an_empty_root_listing_is_not_stored) {
    CHECK(!RootSnapshotListingCacheable(Shared({})));
    CHECK(!RootSnapshotListingCacheable(Values({})));
}

TEST(an_error_result_is_not_stored) {
    CHECK(!RootSnapshotListingCacheable(Shared({""})));
    CHECK(!RootSnapshotListingCacheable(Values({""})));
    DirectoryEntries nullFirst;
    nullFirst.push_back(nullptr);
    CHECK(!RootSnapshotListingCacheable(nullFirst));
}

TEST(a_listing_read_in_the_live_session_for_a_root_is_admitted) {
    CHECK(RootSnapshotStoreAdmitted(Stamp(), Stamp().session, "/storage/emulated/0", true));
}

TEST(a_listing_read_in_another_or_no_session_is_not_admitted) {
    CHECK(!RootSnapshotStoreAdmitted(Stamp(), SessionToken{&gSessionObject, 5},
                                     "/storage/emulated/0", true));
    CHECK(!RootSnapshotStoreAdmitted(Stamp(), SessionToken{}, "/storage/emulated/0", true));
    auto unknown = Stamp();
    unknown.session = SessionToken{};
    CHECK(!RootSnapshotStoreAdmitted(unknown, SessionToken{}, "/storage/emulated/0", true));
}

TEST(no_path_or_an_uncacheable_listing_is_not_admitted) {
    CHECK(!RootSnapshotStoreAdmitted(Stamp(), Stamp().session, "", true));
    CHECK(!RootSnapshotStoreAdmitted(Stamp(), Stamp().session, "/storage/emulated/0", false));
}

TEST(a_generation_moved_during_the_read_leaves_the_listing_unstored) {
    CHECK(RootSnapshotGenerationsUnchanged(Stamp(), 3, 5, 7));
    CHECK(!RootSnapshotGenerationsUnchanged(Stamp(), 4, 5, 7));
    CHECK(!RootSnapshotGenerationsUnchanged(Stamp(), 3, 6, 7));
    CHECK(!RootSnapshotGenerationsUnchanged(Stamp(), 3, 5, 8));
}
