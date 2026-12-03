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

#include <string>
#include <string_view>

namespace fusehide {

// Config strings cross JNI as GetStringUTFChars / NewStringUTF bytes (JNI modified UTF-8).
// The native policy compares them with FUSE names, which are standard UTF-8. They differ for
// characters above U+FFFF (emoji and the like): modified UTF-8 writes the UTF-16 surrogate pair
// as two 3-byte sequences, standard UTF-8 writes one 4-byte sequence. The UTF-8 decoder of the
// policy rejects surrogates, so without this conversion such a character was dropped and the
// rule hid a different name. Bytes that are not a well-formed pair or sequence are kept.
namespace modified_utf8_detail {
inline bool IsCont(unsigned char ch) { return (ch & 0xC0u) == 0x80u; }
}  // namespace modified_utf8_detail

inline std::string ConfigStringFromModifiedUtf8(std::string_view chars) {
    using modified_utf8_detail::IsCont;
    std::string out;
    out.reserve(chars.size());
    const auto* b = reinterpret_cast<const unsigned char*>(chars.data());
    size_t i = 0;
    while (i < chars.size()) {
        if (i + 6 <= chars.size() && b[i] == 0xED && (b[i + 1] & 0xF0u) == 0xA0u && IsCont(b[i + 2]) &&
            b[i + 3] == 0xED && (b[i + 4] & 0xF0u) == 0xB0u && IsCont(b[i + 5])) {
            const unsigned hi = 0xD000u | ((b[i + 1] & 0x3Fu) << 6) | (b[i + 2] & 0x3Fu);
            const unsigned lo = 0xD000u | ((b[i + 4] & 0x3Fu) << 6) | (b[i + 5] & 0x3Fu);
            const unsigned cp = 0x10000u + ((hi - 0xD800u) << 10) + (lo - 0xDC00u);
            out.push_back(static_cast<char>(0xF0u | (cp >> 18)));
            out.push_back(static_cast<char>(0x80u | ((cp >> 12) & 0x3Fu)));
            out.push_back(static_cast<char>(0x80u | ((cp >> 6) & 0x3Fu)));
            out.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
            i += 6;
        } else {
            out.push_back(chars[i++]);
        }
    }
    return out;
}

inline std::string ModifiedUtf8FromConfigString(std::string_view value) {
    using modified_utf8_detail::IsCont;
    std::string out;
    out.reserve(value.size() + value.size() / 2);
    const auto* b = reinterpret_cast<const unsigned char*>(value.data());
    size_t i = 0;
    while (i < value.size()) {
        if (i + 4 <= value.size() && (b[i] & 0xF8u) == 0xF0u && IsCont(b[i + 1]) &&
            IsCont(b[i + 2]) && IsCont(b[i + 3])) {
            const unsigned cp = ((b[i] & 0x07u) << 18) | ((b[i + 1] & 0x3Fu) << 12) |
                                ((b[i + 2] & 0x3Fu) << 6) | (b[i + 3] & 0x3Fu);
            if (cp >= 0x10000u && cp <= 0x10FFFFu) {
                for (const unsigned unit : {0xD800u + ((cp - 0x10000u) >> 10),
                                            0xDC00u + ((cp - 0x10000u) & 0x3FFu)}) {
                    out.push_back(static_cast<char>(0xE0u | (unit >> 12)));
                    out.push_back(static_cast<char>(0x80u | ((unit >> 6) & 0x3Fu)));
                    out.push_back(static_cast<char>(0x80u | (unit & 0x3Fu)));
                }
                i += 4;
                continue;
            }
        }
        out.push_back(value[i++]);
    }
    return out;
}

}  // namespace fusehide
