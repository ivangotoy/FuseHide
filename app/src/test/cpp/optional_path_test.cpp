// Log lines name a path that may be unknown (an empty optional); that must not be read.
#include "check.hpp"
#include "fusehide/core/state.hpp"

using namespace fusehide;

TEST(unknown_path_logs_as_none) {
    CHECK(PathOrNone(std::nullopt) == "(none)");
    CHECK(PathOrNone(std::optional<std::string>("/storage/emulated/0/x")) == "/storage/emulated/0/x");
}
