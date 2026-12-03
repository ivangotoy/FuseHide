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

// A casefolded lower filesystem (fs/unicode: NFD, then CaseFolding.txt status C and F) treats
// these code points as their ASCII fold, so "ſu" opens the same entry as "su". This is the
// complete set of code points whose NFD + full case fold is ASCII only (computed over every code
// point; all are in Unicode 12.1). Folding them before the ASCII case fold keeps a hidden ASCII
// name from being reached through such a spelling. Other non-ASCII folds are not covered.
struct CasefoldAsciiAlias {
    std::string_view utf8;
    std::string_view ascii;
};

inline constexpr CasefoldAsciiAlias kCasefoldAsciiAliases[] = {
    {"\xC3\x9F", "ss"},       // U+00DF LATIN SMALL LETTER SHARP S
    {"\xC5\xBF", "s"},        // U+017F LATIN SMALL LETTER LONG S
    {"\xCD\xBE", ";"},        // U+037E GREEK QUESTION MARK
    {"\xE1\xBA\x9E", "ss"},   // U+1E9E LATIN CAPITAL LETTER SHARP S
    {"\xE1\xBF\xAF", "`"},    // U+1FEF GREEK VARIA
    {"\xE2\x84\xAA", "k"},    // U+212A KELVIN SIGN
    {"\xEF\xAC\x80", "ff"},   // U+FB00 LATIN SMALL LIGATURE FF
    {"\xEF\xAC\x81", "fi"},   // U+FB01 LATIN SMALL LIGATURE FI
    {"\xEF\xAC\x82", "fl"},   // U+FB02 LATIN SMALL LIGATURE FL
    {"\xEF\xAC\x83", "ffi"},  // U+FB03 LATIN SMALL LIGATURE FFI
    {"\xEF\xAC\x84", "ffl"},  // U+FB04 LATIN SMALL LIGATURE FFL
    {"\xEF\xAC\x85", "st"},   // U+FB05 LATIN SMALL LIGATURE LONG S T
    {"\xEF\xAC\x86", "st"},   // U+FB06 LATIN SMALL LIGATURE ST
};

inline bool HasCasefoldAsciiAlias(std::string_view value) {
    for (const auto& alias : kCasefoldAsciiAliases) {
        if (value.find(alias.utf8) != std::string_view::npos)
            return true;
    }
    return false;
}

// Replaces every alias above by its ASCII fold; all other bytes are kept as they are.
inline std::string FoldCasefoldAsciiAliases(std::string_view value) {
    std::string out;
    out.reserve(value.size());
    size_t i = 0;
    while (i < value.size()) {
        bool replaced = false;
        if (static_cast<unsigned char>(value[i]) >= 0x80u) {
            for (const auto& alias : kCasefoldAsciiAliases) {
                if (value.substr(i, alias.utf8.size()) == alias.utf8) {
                    out.append(alias.ascii);
                    i += alias.utf8.size();
                    replaced = true;
                    break;
                }
            }
        }
        if (!replaced)
            out.push_back(value[i++]);
    }
    return out;
}

}  // namespace fusehide
