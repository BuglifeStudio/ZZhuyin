#include "linux/LinuxUtf8.h"
#include "test_runner.h"

#include <string>

TEST(LinuxUtf8RoundTrip) {
    using namespace zzhuyin::linux_ibus;

    // Empty and pure ASCII
    EXPECT_EQ(U16ToUtf8(u""), "");
    EXPECT_EQ(Utf8ToU16(""), u"");
    EXPECT_EQ(U16ToUtf8(u"ZZhuyin 123!"), "ZZhuyin 123!");
    EXPECT_EQ(Utf8ToU16("ZZhuyin 123!"), u"ZZhuyin 123!");

    // 2-byte UTF-8 (Latin-1 / Greek)
    const std::u16string latin = u"\u00E9\u00A3\u03A9";
    const std::string latin_u8 = "\xC3\xA9\xC2\xA3\xCE\xA9";
    EXPECT_EQ(U16ToUtf8(latin), latin_u8);
    EXPECT_EQ(Utf8ToU16(latin_u8), latin);

    // 3-byte BMP CJK & Bopomofo
    const std::u16string zh = u"ㄅㄆㄇㄈ繁體中文，。";
    const std::string zh_u8 = U16ToUtf8(zh);
    EXPECT_EQ(Utf8ToU16(zh_u8), zh);

    // 4-byte supplementary planes (CJK Ext-B U+20000 '𠀀' + Emoji U+1F600)
    const std::u16string ext_b = u"\U00020000\U0001F600";
    const std::string ext_b_u8 = "\xF0\xA0\x80\x80\xF0\x9F\x98\x80";
    EXPECT_EQ(ext_b.size(), static_cast<size_t>(4));
    EXPECT_EQ(U16ToUtf8(ext_b), ext_b_u8);
    EXPECT_EQ(Utf8ToU16(ext_b_u8), ext_b);
}

TEST(LinuxUtf8MalformedInputSafety) {
    using namespace zzhuyin::linux_ibus;

    // Lone high/low UTF-16 surrogates -> U+FFFD
    const std::u16string lone_high{static_cast<char16_t>(0xD800)};
    const std::u16string lone_low{static_cast<char16_t>(0xDC00)};
    EXPECT_EQ(U16ToUtf8(lone_high), "\xEF\xBF\xBD");
    EXPECT_EQ(U16ToUtf8(lone_low), "\xEF\xBF\xBD");

    // Overlong 2-byte NUL (\xC0\x80) -> U+FFFD
    EXPECT_EQ(Utf8ToU16(std::string("\xC0\x80", 2)), u"\uFFFD");

    // UTF-8 encoded surrogate U+D800 (\xED\xA0\x80) -> U+FFFD
    EXPECT_EQ(Utf8ToU16("\xED\xA0\x80"), u"\uFFFD");

    // Out-of-range 4-byte codepoint > U+10FFFF (\xF4\x90\x80\x80) -> U+FFFD
    EXPECT_EQ(Utf8ToU16("\xF4\x90\x80\x80"), u"\uFFFD");

    // Truncated trailing sequence -> U+FFFD without crashing
    EXPECT_EQ(Utf8ToU16("ab\xE4\xB8"), u"ab\uFFFD");
}
