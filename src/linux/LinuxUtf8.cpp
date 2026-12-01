#include "linux/LinuxUtf8.h"

#include <cstdint>

namespace zzhuyin::linux_ibus {

namespace {

constexpr uint32_t kReplacementChar = 0xFFFD;

void AppendUtf8CodePoint(std::string& out, uint32_t cp) {
    if (cp <= 0x7Fu) {
        out.push_back(static_cast<char>(cp));
    } else if (cp <= 0x7FFu) {
        out.push_back(static_cast<char>(0xC0u | (cp >> 6)));
        out.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
    } else if (cp <= 0xFFFFu) {
        out.push_back(static_cast<char>(0xE0u | (cp >> 12)));
        out.push_back(static_cast<char>(0x80u | ((cp >> 6) & 0x3Fu)));
        out.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
    } else {
        out.push_back(static_cast<char>(0xF0u | (cp >> 18)));
        out.push_back(static_cast<char>(0x80u | ((cp >> 12) & 0x3Fu)));
        out.push_back(static_cast<char>(0x80u | ((cp >> 6) & 0x3Fu)));
        out.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
    }
}

void AppendU16CodePoint(std::u16string& out, uint32_t cp) {
    if (cp <= 0xFFFFu) {
        out.push_back(static_cast<char16_t>(cp));
    } else {
        const uint32_t adj = cp - 0x10000u;
        out.push_back(static_cast<char16_t>(0xD800u + (adj >> 10)));
        out.push_back(static_cast<char16_t>(0xDC00u + (adj & 0x3FFu)));
    }
}

bool IsContinuationByte(uint8_t b) {
    return (b & 0xC0u) == 0x80u;
}

} // namespace

std::string U16ToUtf8(std::u16string_view u16) {
    std::string out;
    out.reserve(u16.size());

    for (size_t i = 0; i < u16.size(); ++i) {
        const uint16_t ch = static_cast<uint16_t>(u16[i]);
        if (ch >= 0xD800u && ch <= 0xDBFFu) {
            if (i + 1 < u16.size()) {
                const uint16_t low = static_cast<uint16_t>(u16[i + 1]);
                if (low >= 0xDC00u && low <= 0xDFFFu) {
                    const uint32_t cp =
                        0x10000u + ((static_cast<uint32_t>(ch - 0xD800u) << 10) |
                                    static_cast<uint32_t>(low - 0xDC00u));
                    AppendUtf8CodePoint(out, cp);
                    ++i;
                    continue;
                }
            }
            AppendUtf8CodePoint(out, kReplacementChar);
        } else if (ch >= 0xDC00u && ch <= 0xDFFFu) {
            AppendUtf8CodePoint(out, kReplacementChar);
        } else {
            AppendUtf8CodePoint(out, ch);
        }
    }

    return out;
}

std::u16string Utf8ToU16(std::string_view utf8) {
    std::u16string out;
    out.reserve(utf8.size());

    size_t i = 0;
    while (i < utf8.size()) {
        const uint8_t b0 = static_cast<uint8_t>(utf8[i]);

        if (b0 <= 0x7Fu) {
            out.push_back(static_cast<char16_t>(b0));
            ++i;
            continue;
        }

        if ((b0 & 0xE0u) == 0xC0u) {
            if (i + 1 >= utf8.size()) {
                AppendU16CodePoint(out, kReplacementChar);
                break;
            }
            const uint8_t b1 = static_cast<uint8_t>(utf8[i + 1]);
            if (!IsContinuationByte(b1)) {
                AppendU16CodePoint(out, kReplacementChar);
                ++i;
                continue;
            }
            const uint32_t cp =
                (static_cast<uint32_t>(b0 & 0x1Fu) << 6) |
                static_cast<uint32_t>(b1 & 0x3Fu);
            AppendU16CodePoint(out, cp >= 0x80u ? cp : kReplacementChar);
            i += 2;
            continue;
        }

        if ((b0 & 0xF0u) == 0xE0u) {
            if (i + 2 >= utf8.size()) {
                AppendU16CodePoint(out, kReplacementChar);
                break;
            }
            const uint8_t b1 = static_cast<uint8_t>(utf8[i + 1]);
            const uint8_t b2 = static_cast<uint8_t>(utf8[i + 2]);
            if (!IsContinuationByte(b1) || !IsContinuationByte(b2)) {
                AppendU16CodePoint(out, kReplacementChar);
                ++i;
                continue;
            }
            const uint32_t cp =
                (static_cast<uint32_t>(b0 & 0x0Fu) << 12) |
                (static_cast<uint32_t>(b1 & 0x3Fu) << 6) |
                static_cast<uint32_t>(b2 & 0x3Fu);
            const bool is_valid = (cp >= 0x800u) && (cp < 0xD800u || cp > 0xDFFFu);
            AppendU16CodePoint(out, is_valid ? cp : kReplacementChar);
            i += 3;
            continue;
        }

        if ((b0 & 0xF8u) == 0xF0u) {
            if (i + 3 >= utf8.size()) {
                AppendU16CodePoint(out, kReplacementChar);
                break;
            }
            const uint8_t b1 = static_cast<uint8_t>(utf8[i + 1]);
            const uint8_t b2 = static_cast<uint8_t>(utf8[i + 2]);
            const uint8_t b3 = static_cast<uint8_t>(utf8[i + 3]);
            if (!IsContinuationByte(b1) || !IsContinuationByte(b2) || !IsContinuationByte(b3)) {
                AppendU16CodePoint(out, kReplacementChar);
                ++i;
                continue;
            }
            const uint32_t cp =
                (static_cast<uint32_t>(b0 & 0x07u) << 18) |
                (static_cast<uint32_t>(b1 & 0x3Fu) << 12) |
                (static_cast<uint32_t>(b2 & 0x3Fu) << 6) |
                static_cast<uint32_t>(b3 & 0x3Fu);
            const bool is_valid = (cp >= 0x10000u && cp <= 0x10FFFFu);
            AppendU16CodePoint(out, is_valid ? cp : kReplacementChar);
            i += 4;
            continue;
        }

        AppendU16CodePoint(out, kReplacementChar);
        ++i;
    }

    return out;
}

} // namespace zzhuyin::linux_ibus
