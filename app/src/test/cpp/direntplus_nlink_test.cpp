// A READDIRPLUS record's attrs are stored in the child's inode by the kernel whatever its
// attr_valid (fs/fuse/readdir.c fuse_direntplus_link), and statx(AT_STATX_DONT_SYNC) reads them
// back without a FUSE round trip. A hidden target's parent must therefore carry, in the record,
// the st_nlink the caller is allowed to see.
#include "check.hpp"
#include "fusehide/filters/sensitive_direntplus_cache.hpp"
#include "fusehide/policy/path_policy.hpp"

#include <sys/stat.h>

#include <cstring>
#include <string>
#include <vector>

using namespace fusehide;

namespace {
constexpr size_t kModeAt = 100;
constexpr size_t kNlinkAt = 104;
constexpr size_t kValidityAt = 16;

void AppendRecord(std::vector<char>& page, const std::string& name, uint32_t mode, uint32_t nlink) {
    const size_t at = page.size();
    const size_t padded = (name.size() + 7) & ~size_t{7};
    page.resize(at + 128 + 24 + padded, 0);
    const uint64_t validity = 0x0101010101010101ull;
    std::memcpy(page.data() + at + kValidityAt, &validity, sizeof(validity));
    std::memcpy(page.data() + at + kValidityAt + 8, &validity, sizeof(validity));
    std::memcpy(page.data() + at + kModeAt, &mode, sizeof(mode));
    std::memcpy(page.data() + at + kNlinkAt, &nlink, sizeof(nlink));
    const uint32_t len = static_cast<uint32_t>(name.size());
    std::memcpy(page.data() + at + 128 + 16, &len, sizeof(len));
    std::memcpy(page.data() + at + 128 + 24, name.data(), name.size());
}

uint32_t U32At(const std::vector<char>& page, size_t at) {
    uint32_t value = 0;
    std::memcpy(&value, page.data() + at, sizeof(value));
    return value;
}

uint64_t U64At(const std::vector<char>& page, size_t at) {
    uint64_t value = 0;
    std::memcpy(&value, page.data() + at, sizeof(value));
    return value;
}

CompiledHideRule Rule() {
    CompiledHideRule rule;
    rule.hiddenRelativePaths = {"Download/Private"};
    CompileHiddenTargetSets(rule);
    return rule;
}

// stands in for listing the lower directory: Download holds Private and one visible subdirectory
uint32_t FakeVisibleNlink(const CompiledHideRule& rule, const std::string& path, uint32_t nlink) {
    const std::vector<DirChild> children = {{"Private", true}, {"x", true}};
    return DirNlinkWithoutHiddenChildren(rule, path, nlink, children);
}

constexpr size_t kRecord = 128 + 24 + 8;
}  // namespace

TEST(direntplus_record_plan_adjusts_only_the_hidden_uids_parent) {
    const auto rule = Rule();
    const std::string parent = "/storage/emulated/0/Download";
    CHECK(PlanDirentplusRecord(&rule, &rule, parent, true).uncache);
    CHECK(PlanDirentplusRecord(&rule, &rule, parent, true).adjustNlink);
    CHECK(PlanDirentplusRecord(&rule, nullptr, parent, true).uncache);
    CHECK(!PlanDirentplusRecord(&rule, nullptr, parent, true).adjustNlink);
    CHECK(!PlanDirentplusRecord(&rule, &rule, parent, false).adjustNlink);
    const std::string music = "/storage/emulated/0/Music";
    CHECK(!PlanDirentplusRecord(&rule, &rule, music, true).uncache);
    CHECK(!PlanDirentplusRecord(&rule, &rule, music, true).adjustNlink);
}

TEST(direntplus_page_carries_visible_nlink_of_hidden_targets_parent) {
    const auto rule = Rule();
    std::vector<char> page;
    AppendRecord(page, "Download", S_IFDIR | 0771, 4);
    AppendRecord(page, "Music", S_IFDIR | 0771, 3);
    AppendRecord(page, "a.txt", S_IFREG | 0660, 1);
    std::vector<char> out;
    size_t changed = 0;
    CHECK(RewriteSensitiveDirentplusPage(std::span<const char>(page.data(), page.size()),
                                         "/storage/emulated/0", &rule, &rule, FakeVisibleNlink,
                                         &out, &changed));
    CHECK_EQ(out.size(), page.size());
    CHECK_EQ(changed, 1u);
    CHECK_EQ(U32At(out, kNlinkAt), 3u);
    CHECK_EQ(U64At(out, kValidityAt), 0u);
    CHECK_EQ(U32At(out, kRecord + kNlinkAt), 3u);
    CHECK(U64At(out, kRecord + kValidityAt) != 0u);
    CHECK_EQ(U32At(out, 2 * kRecord + kNlinkAt), 1u);
    CHECK(std::memcmp(out.data() + kRecord, page.data() + kRecord, page.size() - kRecord) == 0);
}

TEST(direntplus_page_for_other_uid_is_uncached_with_real_nlink) {
    const auto rule = Rule();
    std::vector<char> page;
    AppendRecord(page, "Download", S_IFDIR | 0771, 4);
    std::vector<char> out;
    size_t changed = 0;
    CHECK(RewriteSensitiveDirentplusPage(std::span<const char>(page.data(), page.size()),
                                         "/storage/emulated/0", &rule, nullptr, FakeVisibleNlink,
                                         &out, &changed));
    CHECK_EQ(U32At(out, kNlinkAt), 4u);
    CHECK_EQ(U64At(out, kValidityAt), 0u);
}
