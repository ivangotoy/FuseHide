// The core hook status counts the package-owned path check as covered without an
// is_package_owned_path hook when MediaProvider has none and its containsMount comparisons run
// through the hooked EqualsIgnoreCase. No strcasecmp hook is installed, so coverage must not wait
// for one: a check that also required it would never be met, and the hook installer would retry
// the missing is_package_owned_path hook on every such MediaProvider.
#include "check.hpp"
#include "fusehide/hooks/callback_coverage.hpp"

using namespace fusehide;

namespace {
bool Covered(bool packageOwnedHooked, bool equalsIgnoreCaseHooked, bool containsMount,
             int* lookups = nullptr) {
    return PackageOwnedCoveredByComparePath(packageOwnedHooked, equalsIgnoreCaseHooked, [&] {
        if (lookups != nullptr)
            ++*lookups;
        return containsMount;
    });
}
}  // namespace

TEST(no_is_package_owned_path_is_covered_by_equals_ignore_case_and_contains_mount) {
    CHECK(Covered(false, true, true));
}

TEST(compare_path_needs_equals_ignore_case_and_contains_mount) {
    CHECK(!Covered(false, false, true));
    CHECK(!Covered(false, true, false));
}

TEST(an_own_is_package_owned_path_hook_is_not_the_compare_path) {
    CHECK(!Covered(true, true, true));
}

TEST(contains_mount_is_looked_up_only_when_it_decides) {
    int lookups = 0;
    Covered(true, true, true, &lookups);
    Covered(false, false, true, &lookups);
    CHECK(lookups == 0);
    Covered(false, true, true, &lookups);
    CHECK(lookups == 1);
}
