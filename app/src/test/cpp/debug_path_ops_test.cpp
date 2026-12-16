// The debug tab's file operations (jni_entry.cpp debug.Utils) get their paths from
// GetStringUTFChars as JNI modified UTF-8. These cases drive the operations on a directory under
// TMPDIR with such a path and check the entry names the kernel holds, byte by byte.
#include <dirent.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <cerrno>
#include <cstdlib>
#include <set>
#include <string>

#include "check.hpp"
#include "fusehide/jni/debug_path_ops.hpp"

using namespace fusehide;

namespace {
// U+1F4C1 FILE FOLDER as GetStringUTFChars yields it (surrogate pair) and as a file name holds it
const std::string kFolderModified = "\xED\xA0\xBD\xED\xB3\x81";
const std::string kFolderUtf8 = "\xF0\x9F\x93\x81";

std::string MakeTempDir() {
    const char* base = std::getenv("TMPDIR");
    std::string dir =
        std::string(base != nullptr && *base != '\0' ? base : "/tmp") + "/fusehide-debug-XXXXXX";
    return mkdtemp(dir.data()) != nullptr ? dir : std::string();
}

std::set<std::string> Names(const std::string& dir) {
    std::set<std::string> out;
    DIR* d = opendir(dir.c_str());
    if (d == nullptr) {
        return out;
    }
    while (const dirent* e = readdir(d)) {
        const std::string name = e->d_name;
        if (name != "." && name != "..") {
            out.insert(name);
        }
    }
    closedir(d);
    return out;
}

void RemoveAll(const std::string& dir) {
    for (const std::string& name : Names(dir)) {
        const std::string p = dir + "/" + name;
        if (unlink(p.c_str()) != 0) {
            rmdir(p.c_str());
        }
    }
    rmdir(dir.c_str());
}
}  // namespace

TEST(debug_mkdir_and_create_name_the_entry_in_standard_utf8) {
    const std::string dir = MakeTempDir();
    CHECK(!dir.empty());
    CHECK_EQ(DebugMkdir((dir + "/" + kFolderModified + "d").c_str()), 0);
    CHECK_EQ(DebugCreate((dir + "/" + kFolderModified + "f").c_str()), 0);
    CHECK_EQ(Names(dir), (std::set<std::string>{kFolderUtf8 + "d", kFolderUtf8 + "f"}));
    struct stat st {};
    CHECK(stat((dir + "/" + kFolderUtf8 + "d").c_str(), &st) == 0 && S_ISDIR(st.st_mode));
    CHECK(stat((dir + "/" + kFolderUtf8 + "f").c_str(), &st) == 0 && S_ISREG(st.st_mode));
    RemoveAll(dir);
}

TEST(debug_rmdir_unlink_rename_reach_the_real_entry) {
    const std::string dir = MakeTempDir();
    CHECK(!dir.empty());
    CHECK(mkdir((dir + "/" + kFolderUtf8 + "r").c_str(), 0700) == 0);
    const int fd = open((dir + "/" + kFolderUtf8 + "u").c_str(), O_CREAT | O_EXCL | O_WRONLY, 0600);
    CHECK(fd >= 0);
    if (fd >= 0) {
        close(fd);
    }
    CHECK_EQ(DebugRename((dir + "/" + kFolderModified + "u").c_str(),
                         (dir + "/" + kFolderModified + "v").c_str()),
             0);
    CHECK_EQ(Names(dir), (std::set<std::string>{kFolderUtf8 + "r", kFolderUtf8 + "v"}));
    CHECK_EQ(DebugUnlink((dir + "/" + kFolderModified + "v").c_str()), 0);
    CHECK_EQ(DebugRmdir((dir + "/" + kFolderModified + "r").c_str()), 0);
    CHECK(Names(dir).empty());
    RemoveAll(dir);
}

TEST(debug_ops_answer_the_errno_and_efault_for_a_null_path) {
    const std::string dir = MakeTempDir();
    CHECK(!dir.empty());
    const std::string missing = dir + "/missing";
    CHECK_EQ(DebugRmdir(missing.c_str()), ENOENT);
    CHECK_EQ(DebugUnlink(missing.c_str()), ENOENT);
    CHECK_EQ(DebugRename(missing.c_str(), (dir + "/other").c_str()), ENOENT);
    CHECK_EQ(DebugCreate((dir + "/plain").c_str()), 0);
    CHECK_EQ(DebugCreate((dir + "/plain").c_str()), EEXIST);
    CHECK_EQ(DebugMkdir((dir + "/plain").c_str()), EEXIST);
    CHECK_EQ(DebugRmdir(nullptr), EFAULT);
    CHECK_EQ(DebugUnlink(nullptr), EFAULT);
    CHECK_EQ(DebugMkdir(nullptr), EFAULT);
    CHECK_EQ(DebugCreate(nullptr), EFAULT);
    CHECK_EQ(DebugRename(nullptr, missing.c_str()), EFAULT);
    CHECK_EQ(DebugRename(missing.c_str(), nullptr), EFAULT);
    RemoveAll(dir);
}
