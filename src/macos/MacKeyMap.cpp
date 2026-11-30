#include "macos/MacKeyMap.h"

namespace zzhuyin::macos {

namespace {

bool IsAsciiLetter(char16_t ch) {
    return (ch >= u'a' && ch <= u'z') || (ch >= u'A' && ch <= u'Z');
}

char16_t NormalizeAsciiCase(char16_t ch, bool shift, bool caps_lock) {
    if (!IsAsciiLetter(ch)) {
        return ch;
    }
    const char16_t lower = (ch >= u'A' && ch <= u'Z')
        ? static_cast<char16_t>(ch + (u'a' - u'A'))
        : ch;
    const bool want_upper = (shift != caps_lock);
    return want_upper ? static_cast<char16_t>(lower - (u'a' - u'A')) : lower;
}

} // namespace

uint16_t MapMacKeyCodeToVk(uint16_t mac_keycode) {
    switch (mac_keycode) {
        // Letters -> uppercase ASCII 'A'..'Z'
        case kvk::kAnsiA: return 'A';
        case kvk::kAnsiB: return 'B';
        case kvk::kAnsiC: return 'C';
        case kvk::kAnsiD: return 'D';
        case kvk::kAnsiE: return 'E';
        case kvk::kAnsiF: return 'F';
        case kvk::kAnsiG: return 'G';
        case kvk::kAnsiH: return 'H';
        case kvk::kAnsiI: return 'I';
        case kvk::kAnsiJ: return 'J';
        case kvk::kAnsiK: return 'K';
        case kvk::kAnsiL: return 'L';
        case kvk::kAnsiM: return 'M';
        case kvk::kAnsiN: return 'N';
        case kvk::kAnsiO: return 'O';
        case kvk::kAnsiP: return 'P';
        case kvk::kAnsiQ: return 'Q';
        case kvk::kAnsiR: return 'R';
        case kvk::kAnsiS: return 'S';
        case kvk::kAnsiT: return 'T';
        case kvk::kAnsiU: return 'U';
        case kvk::kAnsiV: return 'V';
        case kvk::kAnsiW: return 'W';
        case kvk::kAnsiX: return 'X';
        case kvk::kAnsiY: return 'Y';
        case kvk::kAnsiZ: return 'Z';

        // Top-row digits -> ASCII '0'..'9'
        case kvk::kAnsi0: return '0';
        case kvk::kAnsi1: return '1';
        case kvk::kAnsi2: return '2';
        case kvk::kAnsi3: return '3';
        case kvk::kAnsi4: return '4';
        case kvk::kAnsi5: return '5';
        case kvk::kAnsi6: return '6';
        case kvk::kAnsi7: return '7';
        case kvk::kAnsi8: return '8';
        case kvk::kAnsi9: return '9';

        // OEM punctuation
        case kvk::kAnsiSemicolon:    return vk::kOem1;
        case kvk::kAnsiEqual:        return vk::kOemPlus;
        case kvk::kAnsiComma:        return vk::kOemComma;
        case kvk::kAnsiMinus:        return vk::kOemMinus;
        case kvk::kAnsiPeriod:       return vk::kOemPeriod;
        case kvk::kAnsiSlash:        return vk::kOem2;
        case kvk::kAnsiGrave:        return vk::kOem3;
        case kvk::kAnsiLeftBracket:  return vk::kOem4;
        case kvk::kAnsiBackslash:    return vk::kOem5;
        case kvk::kAnsiRightBracket: return vk::kOem6;
        case kvk::kAnsiQuote:        return vk::kOem7;

        // Control & navigation
        case kvk::kDelete:        return vk::kBackspace;
        case kvk::kForwardDelete: return vk::kDelete;
        case kvk::kTab:           return vk::kTab;
        case kvk::kReturn:        return vk::kReturn;
        case kvk::kKeypadEnter:   return vk::kReturn;
        case kvk::kEscape:        return vk::kEscape;
        case kvk::kSpace:         return vk::kSpace;
        case kvk::kPageUp:        return vk::kPageUp;
        case kvk::kPageDown:      return vk::kPageDown;
        case kvk::kLeftArrow:     return vk::kLeft;
        case kvk::kUpArrow:       return vk::kUp;
        case kvk::kRightArrow:    return vk::kRight;
        case kvk::kDownArrow:     return vk::kDown;

        // Modifiers
        case kvk::kShift:        return vk::kLShift;
        case kvk::kRightShift:   return vk::kRShift;
        case kvk::kControl:      return vk::kLControl;
        case kvk::kRightControl: return vk::kRControl;
        case kvk::kOption:
        case kvk::kRightOption:  return vk::kMenu;
        case kvk::kCapsLock:     return vk::kCapital;

        // Numpad (always passes through half-width in ZhuyinEngine)
        case kvk::kKeypad0:        return vk::kNumpad0;
        case kvk::kKeypad1:        return vk::kNumpad0 + 1;
        case kvk::kKeypad2:        return vk::kNumpad0 + 2;
        case kvk::kKeypad3:        return vk::kNumpad0 + 3;
        case kvk::kKeypad4:        return vk::kNumpad0 + 4;
        case kvk::kKeypad5:        return vk::kNumpad0 + 5;
        case kvk::kKeypad6:        return vk::kNumpad0 + 6;
        case kvk::kKeypad7:        return vk::kNumpad0 + 7;
        case kvk::kKeypad8:        return vk::kNumpad0 + 8;
        case kvk::kKeypad9:        return vk::kNumpad9;
        case kvk::kKeypadMultiply: return vk::kMultiply;
        case kvk::kKeypadPlus:     return vk::kAdd;
        case kvk::kKeypadEquals:   return vk::kSeparator;
        case kvk::kKeypadMinus:    return vk::kSubtract;
        case kvk::kKeypadDecimal:  return vk::kDecimal;
        case kvk::kKeypadDivide:   return vk::kDivide;

        default: return 0;
    }
}

std::optional<KeyEvent> TranslateMacKeyInput(const MacKeyInput& input) {
    // Never intercept Command (⌘) key chords; let macOS handle system/app shortcuts.
    if ((input.modifiers & mac_mod::kCommand) != 0) {
        return std::nullopt;
    }

    const uint16_t vk_code = MapMacKeyCodeToVk(input.mac_keycode);
    if (vk_code == 0) {
        return std::nullopt;
    }

    KeyEvent ev{};
    ev.vk_code = vk_code;
    ev.timestamp_ms = input.timestamp_ms;

    if ((input.modifiers & mac_mod::kShift) != 0) {
        ev.modifiers |= mod::kShift;
    }
    if ((input.modifiers & mac_mod::kControl) != 0) {
        ev.modifiers |= mod::kControl;
    }
    if ((input.modifiers & mac_mod::kOption) != 0) {
        ev.modifiers |= mod::kAlt;
    }
    if ((input.modifiers & mac_mod::kCapsLock) != 0) {
        ev.modifiers |= mod::kCapsLock;
    }

    if (input.is_flags_changed) {
        if (vk_code == vk::kLShift || vk_code == vk::kRShift) {
            // In NSEvent flagsChanged:, the Shift flag is set on KeyDown and cleared on KeyUp.
            ev.is_key_up = ((input.modifiers & mac_mod::kShift) == 0);
            return ev;
        }
        // Other modifier-only flagsChanged events (Control/Option/CapsLock) are not tracked as standalone keys.
        return std::nullopt;
    }

    ev.is_key_up = input.is_key_up;
    if (!ev.is_key_up) {
        const bool has_shift = (input.modifiers & mac_mod::kShift) != 0;
        const bool has_caps = (input.modifiers & mac_mod::kCapsLock) != 0;
        ev.unicode_char = NormalizeAsciiCase(input.unicode_char, has_shift, has_caps);
    }

    return ev;
}

} // namespace zzhuyin::macos
