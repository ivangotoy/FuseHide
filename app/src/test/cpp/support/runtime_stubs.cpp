// Definitions the policy sources link against. They stand in for MediaProvider runtime state:
// no tracked inodes, no per-uid rule, unless a test sets them through hosttest::StubRuntime.
#include "runtime_stubs.hpp"

extern "C" int __android_log_write(int, const char*, const char*) {
    return 0;
}
extern "C" int __android_log_print(int, const char*, const char*, ...) {
    return 0;
}

namespace {
std::shared_ptr<const fusehide::CompiledHideRule> gStubRule;
std::unordered_map<uint64_t, std::string> gStubTrackedPaths;
std::unordered_set<uint64_t> gStubInferredPaths;
uint64_t gStubRootParent = 0;
}  // namespace

namespace hosttest {
StubRuntime::StubRuntime(std::shared_ptr<const fusehide::CompiledHideRule> rule,
                         std::unordered_map<uint64_t, std::string> trackedPaths,
                         uint64_t rootParent, std::unordered_set<uint64_t> inferredPaths) {
    gStubRule = std::move(rule);
    gStubTrackedPaths = std::move(trackedPaths);
    gStubRootParent = rootParent;
    gStubInferredPaths = std::move(inferredPaths);
}
StubRuntime::~StubRuntime() {
    gStubRule.reset();
    gStubTrackedPaths.clear();
    gStubRootParent = 0;
    gStubInferredPaths.clear();
}
}  // namespace hosttest

namespace fusehide {
std::atomic<int> gSuspiciousDirectLogCount{0};
std::atomic<uint64_t> gHideConfigGeneration{1};
std::atomic<uint64_t> gUidPackageSetGeneration{1};
// One live FUSE session for the whole test run.
SessionToken CurrentSessionToken() {
    static int session;
    return {&session, 1};
}
uint64_t EffectiveHideRuleFingerprint(const std::shared_ptr<const CompiledHideRule>& rule) {
    return rule ? rule->fingerprint : 0;
}
bool CompiledHideRulesSemanticallyEqual(const std::shared_ptr<const CompiledHideRule>& lhs,
                                        const std::shared_ptr<const CompiledHideRule>& rhs) {
    return lhs == rhs;
}
const std::shared_ptr<const CompiledHideRule>& BorrowHideRuleForUid(uint32_t) {
    return gStubRule;
}
std::shared_ptr<const CompiledHideRule> RuleForAnyPackage() {
    return gStubRule;
}
uint64_t CurrentRootParentInode() {
    return gStubRootParent;
}
// Every stub path counts as one MediaProvider verified, except the inferred ones.
std::optional<std::string> LookupVerifiedTrackedPathForInode(uint64_t ino) {
    const auto it = gStubTrackedPaths.find(ino);
    if (it == gStubTrackedPaths.end() || gStubInferredPaths.contains(ino)) {
        return std::nullopt;
    }
    return it->second;
}
std::optional<std::string> LookupTrackedPathForInode(uint64_t ino) {
    const auto it = gStubTrackedPaths.find(ino);
    if (it == gStubTrackedPaths.end()) {
        return std::nullopt;
    }
    return it->second;
}
}  // namespace fusehide
