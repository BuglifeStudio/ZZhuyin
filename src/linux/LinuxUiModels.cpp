#include "linux/LinuxUiModels.h"

#include "core/key_mapper.h"
#include "linux/LinuxUtf8.h"

#include <optional>
#include <utility>

namespace zzhuyin::linux_ibus {

namespace {

std::pair<std::string, bool> ResolveBopomofoGlyph(KeyboardLayout layout, char map_char) {
    if (map_char == 0) {
        return {{}, false};
    }

    const auto mapped = KeyMapper::MapBopomofo(layout, static_cast<char16_t>(map_char));
    if (!mapped.has_value()) {
        return {{}, false};
    }

    char16_t ch = 0;
    bool is_tone = false;
    switch (mapped->slot) {
        case BopomofoSlot::Initial:
            if (mapped->value < kInitialChars.size()) {
                ch = kInitialChars[mapped->value];
            }
            break;
        case BopomofoSlot::Medial:
            if (mapped->value < kMedialChars.size()) {
                ch = kMedialChars[mapped->value];
            }
            break;
        case BopomofoSlot::Final:
            if (mapped->value < kFinalChars.size()) {
                ch = kFinalChars[mapped->value];
            }
            break;
        case BopomofoSlot::Tone:
            is_tone = true;
            if (mapped->value == 1) {
                return {"一聲", true};
            }
            if (mapped->value < kToneChars.size()) {
                ch = kToneChars[mapped->value];
            }
            break;
    }

    if (ch == 0) {
        return {{}, false};
    }
    return {U16ToUtf8(std::u16string(1, ch)), is_tone};
}

} // namespace

std::vector<std::vector<PreviewKeySpec>> BuildKeyboardPreviewRows(KeyboardLayout layout) {
    struct RawKey {
        const char* label;
        char map_char;
        double width_units;
    };

    const std::vector<std::vector<RawKey>> raw_rows = {
        {
            {"`", 0, 1.0}, {"1", '1', 1.0}, {"2", '2', 1.0}, {"3", '3', 1.0}, {"4", '4', 1.0},
            {"5", '5', 1.0}, {"6", '6', 1.0}, {"7", '7', 1.0}, {"8", '8', 1.0}, {"9", '9', 1.0},
            {"0", '0', 1.0}, {"-", '-', 1.0}, {"=", '=', 1.0}, {"⌫", 0, 1.8},
        },
        {
            {"Tab", 0, 1.4}, {"Q", 'q', 1.0}, {"W", 'w', 1.0}, {"E", 'e', 1.0}, {"R", 'r', 1.0},
            {"T", 't', 1.0}, {"Y", 'y', 1.0}, {"U", 'u', 1.0}, {"I", 'i', 1.0}, {"O", 'o', 1.0},
            {"P", 'p', 1.0}, {"[", '[', 1.0}, {"]", ']', 1.0}, {"\\", 0, 1.4},
        },
        {
            {"Caps", 0, 1.7}, {"A", 'a', 1.0}, {"S", 's', 1.0}, {"D", 'd', 1.0}, {"F", 'f', 1.0},
            {"G", 'g', 1.0}, {"H", 'h', 1.0}, {"J", 'j', 1.0}, {"K", 'k', 1.0}, {"L", 'l', 1.0},
            {";", ';', 1.0}, {"'", '\'', 1.0}, {"Enter", 0, 2.1},
        },
        {
            {"Shift", 0, 2.2}, {"Z", 'z', 1.0}, {"X", 'x', 1.0}, {"C", 'c', 1.0}, {"V", 'v', 1.0},
            {"B", 'b', 1.0}, {"N", 'n', 1.0}, {"M", 'm', 1.0}, {",", ',', 1.0}, {".", '.', 1.0},
            {"/", '/', 1.0}, {"Shift", 0, 2.6},
        },
        {
            {"Ctrl", 0, 1.5}, {"Super", 0, 1.3}, {"Alt", 0, 1.5},
            {"Space", ' ', 6.2},
            {"Alt", 0, 1.5}, {"Super", 0, 1.3}, {"Ctrl", 0, 1.5},
        },
    };

    std::vector<std::vector<PreviewKeySpec>> rows;
    rows.reserve(raw_rows.size());
    for (const auto& raw_row : raw_rows) {
        std::vector<PreviewKeySpec> row;
        row.reserve(raw_row.size());
        for (const auto& rk : raw_row) {
            auto [glyph, is_tone] = ResolveBopomofoGlyph(layout, rk.map_char);
            row.push_back(PreviewKeySpec{
                rk.label,
                std::move(glyph),
                is_tone,
                rk.width_units,
            });
        }
        rows.push_back(std::move(row));
    }
    return rows;
}

std::vector<std::vector<SymbolKeySpec>> BuildSymbolKeyboardRows() {
    struct RawSym {
        const char* label;
        uint16_t vk;
        double width_units;
        bool is_esc;
    };

    const std::vector<std::vector<RawSym>> raw_rows = {
        {
            {"`", vk::kOem3, 1.0, false}, {"1", '1', 1.0, false}, {"2", '2', 1.0, false},
            {"3", '3', 1.0, false}, {"4", '4', 1.0, false}, {"5", '5', 1.0, false},
            {"6", '6', 1.0, false}, {"7", '7', 1.0, false}, {"8", '8', 1.0, false},
            {"9", '9', 1.0, false}, {"0", '0', 1.0, false}, {"-", vk::kOemMinus, 1.0, false},
            {"=", vk::kOemPlus, 1.0, false}, {"\\", vk::kOem5, 1.0, false},
        },
        {
            {"Q", 'Q', 1.0, false}, {"W", 'W', 1.0, false}, {"E", 'E', 1.0, false},
            {"R", 'R', 1.0, false}, {"T", 'T', 1.0, false}, {"Y", 'Y', 1.0, false},
            {"U", 'U', 1.0, false}, {"I", 'I', 1.0, false}, {"O", 'O', 1.0, false},
            {"P", 'P', 1.0, false}, {"[", vk::kOem4, 1.0, false}, {"]", vk::kOem6, 1.0, false},
        },
        {
            {"A", 'A', 1.0, false}, {"S", 'S', 1.0, false}, {"D", 'D', 1.0, false},
            {"F", 'F', 1.0, false}, {"G", 'G', 1.0, false}, {"H", 'H', 1.0, false},
            {"J", 'J', 1.0, false}, {"K", 'K', 1.0, false}, {"L", 'L', 1.0, false},
            {";", vk::kOem1, 1.0, false}, {"'", vk::kOem7, 1.0, false},
        },
        {
            {"Z", 'Z', 1.0, false}, {"X", 'X', 1.0, false}, {"C", 'C', 1.0, false},
            {"V", 'V', 1.0, false}, {"B", 'B', 1.0, false}, {"N", 'N', 1.0, false},
            {"M", 'M', 1.0, false}, {",", vk::kOemComma, 1.0, false}, {".", vk::kOemPeriod, 1.0, false},
            {"/", vk::kOem2, 1.0, false}, {"Esc", vk::kEscape, 1.5, true},
        },
    };

    std::vector<std::vector<SymbolKeySpec>> rows;
    rows.reserve(raw_rows.size());
    for (const auto& raw_row : raw_rows) {
        std::vector<SymbolKeySpec> row;
        row.reserve(raw_row.size());
        for (const auto& rs : raw_row) {
            std::string sym_utf8;
            if (!rs.is_esc) {
                if (auto ch = KeyMapper::MapSymbolKeyboard(rs.vk)) {
                    sym_utf8 = U16ToUtf8(std::u16string(1, *ch));
                }
            }
            row.push_back(SymbolKeySpec{
                rs.label,
                std::move(sym_utf8),
                rs.vk,
                rs.width_units,
                rs.is_esc,
            });
        }
        rows.push_back(std::move(row));
    }
    return rows;
}

} // namespace zzhuyin::linux_ibus
