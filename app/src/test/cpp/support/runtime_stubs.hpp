// Test control over the runtime stand-ins in runtime_stubs.cpp. By default there is no rule, no
// tracked inode and no root parent; a test that needs them sets them through StubRuntime and they
// are cleared when it goes out of scope.
#pragma once
#include "fusehide/core/state.hpp"

#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>

namespace hosttest {
class StubRuntime {
   public:
    StubRuntime(std::shared_ptr<const fusehide::CompiledHideRule> rule,
                std::unordered_map<uint64_t, std::string> trackedPaths, uint64_t rootParent = 0);
    ~StubRuntime();
    StubRuntime(const StubRuntime&) = delete;
    StubRuntime& operator=(const StubRuntime&) = delete;
};
}  // namespace hosttest
