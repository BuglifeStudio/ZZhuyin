#pragma once

#include <string>
#include <string_view>

namespace zzhuyin::linux_ibus {

// Converts UTF-16 text to UTF-8, handling supplementary planes (surrogate pairs)
// and replacing lone surrogates with U+FFFD.
std::string U16ToUtf8(std::u16string_view u16);

// Converts UTF-8 text to UTF-16, handling 1-4 byte sequences and replacing
// invalid/overlong/surrogate UTF-8 sequences with U+FFFD.
std::u16string Utf8ToU16(std::string_view utf8);

} // namespace zzhuyin::linux_ibus
