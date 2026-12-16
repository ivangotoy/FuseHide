// Copyright (C) 2026 XiaoTong6666
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.

#pragma once

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <cerrno>
#include <cstdio>
#include <string>

#include "fusehide/jni/modified_utf8.hpp"

namespace fusehide {

// The debug tab's file operations (debug.Utils) take their paths from GetStringUTFChars, which
// yields JNI modified UTF-8: a character above U+FFFF is a surrogate pair of two 3-byte sequences.
// The kernel names entries by their standard UTF-8 bytes (one 4-byte sequence), so each path is
// converted before the call; unconverted, Create and Mkdir made a different name and Rmdir, Unlink
// and Rename missed the real entry (ENOENT). Each returns 0 or the errno of the call; a null path
// (GetStringUTFChars failed) answers EFAULT, as the call itself did for it.
inline std::string DebugNativePath(const char* modifiedUtf8Path) {
    return ConfigStringFromModifiedUtf8(modifiedUtf8Path);
}

inline int DebugRmdir(const char* path) {
    if (path == nullptr) {
        return EFAULT;
    }
    return rmdir(DebugNativePath(path).c_str()) == 0 ? 0 : errno;
}

inline int DebugUnlink(const char* path) {
    if (path == nullptr) {
        return EFAULT;
    }
    return unlink(DebugNativePath(path).c_str()) == 0 ? 0 : errno;
}

inline int DebugMkdir(const char* path) {
    if (path == nullptr) {
        return EFAULT;
    }
    return mkdir(DebugNativePath(path).c_str(), 0777) == 0 ? 0 : errno;
}

inline int DebugRename(const char* oldPath, const char* newPath) {
    if (oldPath == nullptr || newPath == nullptr) {
        return EFAULT;
    }
    return rename(DebugNativePath(oldPath).c_str(), DebugNativePath(newPath).c_str()) == 0 ? 0
                                                                                           : errno;
}

inline int DebugCreate(const char* path) {
    if (path == nullptr) {
        return EFAULT;
    }
    const int fd = open(DebugNativePath(path).c_str(), O_CREAT | O_EXCL | O_CLOEXEC | O_RDWR, 0666);
    if (fd < 0) {
        return errno;
    }
    close(fd);
    return 0;
}

}  // namespace fusehide
