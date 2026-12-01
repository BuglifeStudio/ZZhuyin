#pragma once

#include "core/types.h"

#include <cstdint>
#include <string>
#include <vector>

namespace zzhuyin::linux_ibus {

struct PreviewKeySpec {
    std::string key_label;
    std::string bopomofo_utf8;
    bool is_tone = false;
    double width_units = 1.0;
};

struct SymbolKeySpec {
    std::string key_label;
    std::string symbol_utf8;
    uint16_t vk_code = 0;
    double width_units = 1.0;
    bool is_esc = false;
};

// Builds the 5-row US keyboard preview annotated with Bopomofo glyphs for the given layout.
std::vector<std::vector<PreviewKeySpec>> BuildKeyboardPreviewRows(KeyboardLayout layout);

// Builds the 4-row 47-key Win7 symbol soft keyboard (+ Esc key) with UTF-8 glyphs.
std::vector<std::vector<SymbolKeySpec>> BuildSymbolKeyboardRows();

} // namespace zzhuyin::linux_ibus
