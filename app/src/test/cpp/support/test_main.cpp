#include "check.hpp"

namespace hosttest {
std::vector<Case>& Registry() {
    static std::vector<Case> cases;
    return cases;
}
}  // namespace hosttest

int main() {
    int passed = 0;
    int failed = 0;
    for (const auto& c : hosttest::Registry()) {
        int failures = 0;
        c.fn(&failures);
        std::printf("%s %s\n", failures == 0 ? "PASS" : "FAIL", c.name);
        (failures == 0 ? passed : failed)++;
    }
    std::printf("passed %d failed %d skipped 0\n", passed, failed);
    return failed == 0 ? 0 : 1;
}
