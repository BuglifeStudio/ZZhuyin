#include "core/key_mapper.h"
#include "linux/LinuxUiModels.h"
#include "linux/LinuxUtf8.h"
#include "test_runner.h"

#include <string>
#include <vector>

namespace {

const zzhuyin::linux_ibus::PreviewKeySpec* FindPreviewKey(
    const std::vector<std::vector<zzhuyin::linux_ibus::PreviewKeySpec>>& rows,
    const std::string& label) {
    for (const auto& row : rows) {
        for (const auto& k : row) {
            if (k.key_label == label) {
                return &k;
            }
        }
    }
    return nullptr;
}

} // namespace

TEST(LinuxUiKeyboardPreviewAllLayouts) {
    using namespace zzhuyin;
    using namespace zzhuyin::linux_ibus;

    const KeyboardLayout layouts[] = {
        KeyboardLayout::Standard,
        KeyboardLayout::Eten,
        KeyboardLayout::Ibm,
        KeyboardLayout::GinYieh,
    };

    for (KeyboardLayout layout : layouts) {
        const auto rows = BuildKeyboardPreviewRows(layout);
        EXPECT_EQ(rows.size(), static_cast<size_t>(5));
        for (const auto& row : rows) {
            EXPECT_FALSE(row.empty());
            for (const auto& key : row) {
                EXPECT_TRUE(key.width_units > 0.0);
                EXPECT_FALSE(key.key_label.empty());
            }
        }
        // Bottom row uses Linux "Super" label
        EXPECT_TRUE(FindPreviewKey(rows, "Super") != nullptr);
    }

    // Standard Daqian checks
    const auto std_rows = BuildKeyboardPreviewRows(KeyboardLayout::Standard);
    const auto* std_1 = FindPreviewKey(std_rows, "1");
    const auto* std_space = FindPreviewKey(std_rows, "Space");
    const auto* std_6 = FindPreviewKey(std_rows, "6");
    EXPECT_TRUE(std_1 != nullptr && std_space != nullptr && std_6 != nullptr);
    EXPECT_EQ(std_1->bopomofo_utf8, U16ToUtf8(u"ㄅ"));
    EXPECT_FALSE(std_1->is_tone);
    EXPECT_EQ(std_space->bopomofo_utf8, "一聲");
    EXPECT_TRUE(std_space->is_tone);
    EXPECT_EQ(std_6->bopomofo_utf8, U16ToUtf8(u"ˊ"));
    EXPECT_TRUE(std_6->is_tone);

    // ETen: 'B' -> ㄅ
    const auto eten_rows = BuildKeyboardPreviewRows(KeyboardLayout::Eten);
    const auto* eten_b = FindPreviewKey(eten_rows, "B");
    EXPECT_TRUE(eten_b != nullptr);
    EXPECT_EQ(eten_b->bopomofo_utf8, U16ToUtf8(u"ㄅ"));

    // IBM: '1' -> ㄅ
    const auto ibm_rows = BuildKeyboardPreviewRows(KeyboardLayout::Ibm);
    const auto* ibm_1 = FindPreviewKey(ibm_rows, "1");
    EXPECT_TRUE(ibm_1 != nullptr);
    EXPECT_EQ(ibm_1->bopomofo_utf8, U16ToUtf8(u"ㄅ"));

    // Gin-Yieh: '2' -> ㄅ
    const auto gy_rows = BuildKeyboardPreviewRows(KeyboardLayout::GinYieh);
    const auto* gy_2 = FindPreviewKey(gy_rows, "2");
    EXPECT_TRUE(gy_2 != nullptr);
    EXPECT_EQ(gy_2->bopomofo_utf8, U16ToUtf8(u"ㄅ"));
}

TEST(LinuxUiSymbolKeyboardLayout47Keys) {
    using namespace zzhuyin;
    using namespace zzhuyin::linux_ibus;

    const auto rows = BuildSymbolKeyboardRows();
    EXPECT_EQ(rows.size(), static_cast<size_t>(4));

    size_t symbol_count = 0;
    size_t esc_count = 0;
    for (const auto& row : rows) {
        for (const auto& spec : row) {
            EXPECT_FALSE(spec.key_label.empty());
            EXPECT_TRUE(spec.width_units > 0.0);
            if (spec.is_esc) {
                ++esc_count;
                EXPECT_EQ(spec.vk_code, vk::kEscape);
                EXPECT_TRUE(spec.symbol_utf8.empty());
            } else {
                ++symbol_count;
                const auto mapped = KeyMapper::MapSymbolKeyboard(spec.vk_code);
                EXPECT_TRUE(mapped.has_value());
                EXPECT_EQ(spec.symbol_utf8, U16ToUtf8(std::u16string(1, *mapped)));
            }
        }
    }

    EXPECT_EQ(symbol_count, static_cast<size_t>(47));
    EXPECT_EQ(esc_count, static_cast<size_t>(1));
}
