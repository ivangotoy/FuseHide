// A rename whose source is hidden from the caller refers to a file that does not exist for it:
// ENOENT, and so does a destination inside a hidden subtree (its parent does not exist for the
// caller), as for every other named operation there. With a visible source and a destination
// that is itself a hidden target, stock MediaProvider renameForFuse never answers ENOENT; it
// refuses a rename into the root folder, and its other policy refusals, with EPERM.
#include <cerrno>

#include "check.hpp"
#include "fusehide/core/state.hpp"

using namespace fusehide;
using K = HiddenNamedTargetKind;

TEST(rename_of_a_hidden_source_is_enoent) {
    CHECK_EQ(HiddenRenameErrno(K::Root, K::None), ENOENT);
    CHECK_EQ(HiddenRenameErrno(K::Descendant, K::None), ENOENT);
    CHECK_EQ(HiddenRenameErrno(K::Root, K::Descendant), ENOENT);
}

TEST(rename_onto_a_hidden_target_is_eperm) {
    CHECK_EQ(HiddenRenameErrno(K::None, K::Root), EPERM);
}

TEST(rename_into_a_hidden_subtree_is_enoent) {
    CHECK_EQ(HiddenRenameErrno(K::None, K::Descendant), ENOENT);
}

TEST(rename_between_visible_names_is_not_intercepted) {
    CHECK_EQ(HiddenRenameErrno(K::None, K::None), 0);
}
