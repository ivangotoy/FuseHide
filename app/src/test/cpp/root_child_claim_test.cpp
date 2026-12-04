// A lookup whose MediaProvider path names a direct entry of a storage root claims the session's
// root slot for the lookup's parent (WrappedShouldNotCache). The claim must carry that root's own
// path: user 0 and its clone reach each other's tree through one session, and a slot labelled
// with the registered /storage/emulated/<own> would make a hide-all reload sweep list the other
// user's tree.
#include "check.hpp"
#include "fusehide/policy/path_policy.hpp"

using namespace fusehide;

TEST(a_root_child_lookup_names_the_root_it_claims) {
    CHECK(RootPathForRootChildPath("/storage/emulated/10/Secret") ==
          std::optional<std::string>("/storage/emulated/10"));
    CHECK(RootPathForRootChildPath("/storage/emulated/0/Music") ==
          std::optional<std::string>("/storage/emulated/0"));
    CHECK(RootPathForRootChildPath("/storage/1A2B-3C4D/DCIM") ==
          std::optional<std::string>("/storage/1A2B-3C4D"));
}

TEST(other_paths_name_no_root) {
    CHECK(!RootPathForRootChildPath("/storage/emulated/10").has_value());
    CHECK(!RootPathForRootChildPath("/storage/emulated/10/").has_value());
    CHECK(!RootPathForRootChildPath("/storage/emulated/10/Download/Secret").has_value());
    CHECK(!RootPathForRootChildPath("/data/media/10/Secret").has_value());
}
