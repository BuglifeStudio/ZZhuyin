#include "linux/LinuxKeyMap.h"

namespace zzhuyin::linux_ibus {

namespace {

uint16_t MapAsciiKeyvalToVk(uint32_t keyval) {
    if (keyval >= 'a' && keyval <= 'z') {
        return static_cast<uint16_t>(keyval - ('a' - 'A'));
    }
    if ((keyval >= 'A' && keyval <= 'Z') || (keyval >= '0' && keyval <= '9')) {
        return static_cast<uint16_t>(keyval);
    }

    switch (keyval) {
        // Shifted top-row digits on US layout -> preserve '0'..'9' VK for Shift+1..9 associate selection
        case '!': return '1';
        case '@': return '2';
        case '#': return '3';
        case '$': return '4';
        case '%': return '5';
        case '^': return '6';
        case '&': return '7';
        case '*': return '8';
        case '(': return '9';
        case ')': return '0';

        case ' ': return vk::kSpace;

        // Unshifted and shifted OEM punctuation
        case ';':
        case ':': return vk::kOem1;
        case '=':
        case '+': return vk::kOemPlus;
        case ',':
        case '<': return vk::kOemComma;
        case '-':
        case '_': return vk::kOemMinus;
        case '.':
        case '>': return vk::kOemPeriod;
        case '/':
        case '?': return vk::kOem2;
        case '`':
        case '~': return vk::kOem3;
        case '[':
        case '{': return vk::kOem4;
        case '\\':
        case '|': return vk::kOem5;
        case ']':
        case '}': return vk::kOem6;
        case '\'':
        case '"': return vk::kOem7;

        default: return 0;
    }
}

char16_t ResolveUnicodeChar(const LinuxKeyInput& input) {
    if (input.keyval >= 0x20 && input.keyval <= 0x7E) {
        return static_cast<char16_t>(input.keyval);
    }
    if (input.keyval >= xkb::kKp0 && input.keyval <= xkb::kKp9) {
        return static_cast<char16_t>(u'0' + (input.keyval - xkb::kKp0));
    }
    switch (input.keyval) {
        case xkb::kKpMultiply:  return u'*';
        case xkb::kKpAdd:       return u'+';
        case xkb::kKpSeparator: return u',';
        case xkb::kKpSubtract:  return u'-';
        case xkb::kKpDecimal:   return u'.';
        case xkb::kKpDivide:    return u'/';
        case xkb::kKpSpace:     return u' ';
        case xkb::kKpEqual:     return u'=';
        default:                return 0;
    }
}

} // namespace

uint16_t MapXkbKeyvalToVk(uint32_t keyval) {
    if (keyval <= 0x7F) {
        return MapAsciiKeyvalToVk(keyval);
    }

    switch (keyval) {
        // Control & navigation
        case xkb::kBackSpace:  return vk::kBackspace;
        case xkb::kTab:
        case xkb::kIsoLeftTab:
        case xkb::kKpTab:      return vk::kTab;
        case xkb::kReturn:
        case xkb::kKpEnter:    return vk::kReturn;
        case xkb::kEscape:     return vk::kEscape;
        case xkb::kDelete:
        case xkb::kKpDelete:   return vk::kDelete;
        case xkb::kLeft:
        case xkb::kKpLeft:     return vk::kLeft;
        case xkb::kUp:
        case xkb::kKpUp:       return vk::kUp;
        case xkb::kRight:
        case xkb::kKpRight:    return vk::kRight;
        case xkb::kDown:
        case xkb::kKpDown:     return vk::kDown;
        case xkb::kPageUp:
        case xkb::kKpPageUp:   return vk::kPageUp;
        case xkb::kPageDown:
        case xkb::kKpPageDown: return vk::kPageDown;
        case xkb::kKpSpace:    return vk::kSpace;

        // Modifiers
        case xkb::kShiftL:     return vk::kLShift;
        case xkb::kShiftR:     return vk::kRShift;
        case xkb::kControlL:   return vk::kLControl;
        case xkb::kControlR:   return vk::kRControl;
        case xkb::kAltL:
        case xkb::kAltR:       return vk::kMenu;
        case xkb::kCapsLock:
        case xkb::kShiftLock:  return vk::kCapital;

        // Numpad (always passes through half-width in ZhuyinEngine)
        case xkb::kKp0:        return vk::kNumpad0;
        case xkb::kKp1:        return vk::kNumpad0 + 1;
        case xkb::kKp2:        return vk::kNumpad0 + 2;
        case xkb::kKp3:        return vk::kNumpad0 + 3;
        case xkb::kKp4:        return vk::kNumpad0 + 4;
        case xkb::kKp5:        return vk::kNumpad0 + 5;
        case xkb::kKp6:        return vk::kNumpad0 + 6;
        case xkb::kKp7:        return vk::kNumpad0 + 7;
        case xkb::kKp8:        return vk::kNumpad0 + 8;
        case xkb::kKp9:        return vk::kNumpad9;
        case xkb::kKpMultiply: return vk::kMultiply;
        case xkb::kKpAdd:      return vk::kAdd;
        case xkb::kKpSeparator:
        case xkb::kKpEqual:    return vk::kSeparator;
        case xkb::kKpSubtract: return vk::kSubtract;
        case xkb::kKpDecimal:  return vk::kDecimal;
        case xkb::kKpDivide:   return vk::kDivide;

        default:               return 0;
    }
}

bool IsSystemShortcutEvent(const LinuxKeyInput& input) {
    constexpr uint32_t kSystemMasks =
        ibus_mod::kMod4Mask | ibus_mod::kSuperMask |
        ibus_mod::kHyperMask | ibus_mod::kMetaMask;
    if ((input.state & kSystemMasks) != 0) {
        return true;
    }

    switch (input.keyval) {
        case xkb::kSuperL:
        case xkb::kSuperR:
        case xkb::kMetaL:
        case xkb::kMetaR:
        case xkb::kHyperL:
        case xkb::kHyperR:
            return true;
        default:
            return false;
    }
}

std::optional<KeyEvent> TranslateLinuxKeyInput(const LinuxKeyInput& input) {
    if (IsSystemShortcutEvent(input)) {
        return std::nullopt;
    }

    const uint16_t vk_code = MapXkbKeyvalToVk(input.keyval);
    if (vk_code == 0) {
        return std::nullopt;
    }

    KeyEvent ev{};
    ev.vk_code = vk_code;
    ev.timestamp_ms = input.timestamp_ms;
    ev.is_key_up = (input.state & ibus_mod::kReleaseMask) != 0;

    if ((input.state & ibus_mod::kShiftMask) != 0) {
        ev.modifiers |= mod::kShift;
    }
    if ((input.state & ibus_mod::kControlMask) != 0) {
        ev.modifiers |= mod::kControl;
    }
    if ((input.state & ibus_mod::kMod1Mask) != 0) {
        ev.modifiers |= mod::kAlt;
    }
    if ((input.state & ibus_mod::kLockMask) != 0) {
        ev.modifiers |= mod::kCapsLock;
    }

    if (!ev.is_key_up) {
        ev.unicode_char = ResolveUnicodeChar(input);
    }

    return ev;
}

} // namespace zzhuyin::linux_ibus
