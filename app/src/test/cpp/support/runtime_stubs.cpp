// Definitions the policy sources link against. They stand in for MediaProvider runtime state:
// no tracked inodes, no per-uid rule. Tests call the pure functions that take a rule or a string.
#include "fusehide/core/state.hpp"

extern "C" int __android_log_write(int, const char*, const char*) { return 0; }
extern "C" int __android_log_print(int, const char*, const char*, ...) { return 0; }

namespace fusehide {
std::atomic<int> gSuspiciousDirectLogCount{0};
const std::shared_ptr<const CompiledHideRule>& BorrowHideRuleForUid(uint32_t) {
    static const std::shared_ptr<const CompiledHideRule> none;
    return none;
}
std::shared_ptr<const CompiledHideRule> RuleForAnyPackage() { return nullptr; }
uint64_t CurrentRootParentInode() { return 0; }
std::optional<std::string> LookupTrackedPathForInode(uint64_t) { return std::nullopt; }
}  // namespace fusehide
