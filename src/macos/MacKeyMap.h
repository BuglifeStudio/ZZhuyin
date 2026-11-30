#pragma once

#include "core/types.h"

#include <cstdint>
#include <optional>

namespace zzhuyin::macos {

// Portable Carbon HIToolbox virtual keycode subset (values from Events.h).
namespace kvk {
inline constexpr uint16_t kAnsiA            = 0x00;
inline constexpr uint16_t kAnsiS            = 0x01;
inline constexpr uint16_t kAnsiD            = 0x02;
inline constexpr uint16_t kAnsiF            = 0x03;
inline constexpr uint16_t kAnsiH            = 0x04;
inline constexpr uint16_t kAnsiG            = 0x05;
inline constexpr uint16_t kAnsiZ            = 0x06;
inline constexpr uint16_t kAnsiX            = 0x07;
inline constexpr uint16_t kAnsiC            = 0x08;
inline constexpr uint16_t kAnsiV            = 0x09;
inline constexpr uint16_t kAnsiB            = 0x0B;
inline constexpr uint16_t kAnsiQ            = 0x0C;
inline constexpr uint16_t kAnsiW            = 0x0D;
inline constexpr uint16_t kAnsiE            = 0x0E;
inline constexpr uint16_t kAnsiR            = 0x0F;
inline constexpr uint16_t kAnsiY            = 0x10;
inline constexpr uint16_t kAnsiT            = 0x11;
inline constexpr uint16_t kAnsi1            = 0x12;
inline constexpr uint16_t kAnsi2            = 0x13;
inline constexpr uint16_t kAnsi3            = 0x14;
inline constexpr uint16_t kAnsi4            = 0x15;
inline constexpr uint16_t kAnsi6            = 0x16;
inline constexpr uint16_t kAnsi5            = 0x17;
inline constexpr uint16_t kAnsiEqual        = 0x18;
inline constexpr uint16_t kAnsi9            = 0x19;
inline constexpr uint16_t kAnsi7            = 0x1A;
inline constexpr uint16_t kAnsiMinus        = 0x1B;
inline constexpr uint16_t kAnsi8            = 0x1C;
inline constexpr uint16_t kAnsi0            = 0x1D;
inline constexpr uint16_t kAnsiRightBracket = 0x1E;
inline constexpr uint16_t kAnsiO            = 0x1F;
inline constexpr uint16_t kAnsiU            = 0x20;
inline constexpr uint16_t kAnsiLeftBracket  = 0x21;
inline constexpr uint16_t kAnsiI            = 0x22;
inline constexpr uint16_t kAnsiP            = 0x23;
inline constexpr uint16_t kReturn           = 0x24;
inline constexpr uint16_t kAnsiL            = 0x25;
inline constexpr uint16_t kAnsiJ            = 0x26;
inline constexpr uint16_t kAnsiQuote        = 0x27;
inline constexpr uint16_t kAnsiK            = 0x28;
inline constexpr uint16_t kAnsiSemicolon    = 0x29;
inline constexpr uint16_t kAnsiBackslash    = 0x2A;
inline constexpr uint16_t kAnsiComma        = 0x2B;
inline constexpr uint16_t kAnsiSlash        = 0x2C;
inline constexpr uint16_t kAnsiN            = 0x2D;
inline constexpr uint16_t kAnsiM            = 0x2E;
inline constexpr uint16_t kAnsiPeriod       = 0x2F;
inline constexpr uint16_t kTab              = 0x30;
inline constexpr uint16_t kSpace            = 0x31;
inline constexpr uint16_t kAnsiGrave        = 0x32;
inline constexpr uint16_t kDelete           = 0x33; // Backspace on Mac keyboards
inline constexpr uint16_t kEscape           = 0x35;
inline constexpr uint16_t kRightCommand     = 0x36;
inline constexpr uint16_t kCommand          = 0x37;
inline constexpr uint16_t kShift            = 0x38;
inline constexpr uint16_t kCapsLock         = 0x39;
inline constexpr uint16_t kOption           = 0x3A;
inline constexpr uint16_t kControl          = 0x3B;
inline constexpr uint16_t kRightShift       = 0x3C;
inline constexpr uint16_t kRightOption      = 0x3D;
inline constexpr uint16_t kRightControl     = 0x3E;

inline constexpr uint16_t kKeypadDecimal    = 0x41;
inline constexpr uint16_t kKeypadMultiply   = 0x43;
inline constexpr uint16_t kKeypadPlus       = 0x45;
inline constexpr uint16_t kKeypadClear      = 0x47;
inline constexpr uint16_t kKeypadDivide     = 0x4B;
inline constexpr uint16_t kKeypadEnter      = 0x4C;
inline constexpr uint16_t kKeypadMinus      = 0x4E;
inline constexpr uint16_t kKeypadEquals     = 0x51;
inline constexpr uint16_t kKeypad0          = 0x52;
inline constexpr uint16_t kKeypad1          = 0x53;
inline constexpr uint16_t kKeypad2          = 0x54;
inline constexpr uint16_t kKeypad3          = 0x55;
inline constexpr uint16_t kKeypad4          = 0x56;
inline constexpr uint16_t kKeypad5          = 0x57;
inline constexpr uint16_t kKeypad6          = 0x58;
inline constexpr uint16_t kKeypad7          = 0x59;
inline constexpr uint16_t kKeypad8          = 0x5B;
inline constexpr uint16_t kKeypad9          = 0x5C;

inline constexpr uint16_t kPageUp           = 0x74;
inline constexpr uint16_t kForwardDelete    = 0x75;
inline constexpr uint16_t kPageDown         = 0x79;
inline constexpr uint16_t kLeftArrow        = 0x7B;
inline constexpr uint16_t kRightArrow       = 0x7C;
inline constexpr uint16_t kDownArrow        = 0x7D;
inline constexpr uint16_t kUpArrow          = 0x7E;
} // namespace kvk

namespace mac_mod {
inline constexpr uint32_t kShift    = 1u << 0;
inline constexpr uint32_t kControl  = 1u << 1;
inline constexpr uint32_t kOption   = 1u << 2;
inline constexpr uint32_t kCommand  = 1u << 3;
inline constexpr uint32_t kCapsLock = 1u << 4;
} // namespace mac_mod

struct MacKeyInput {
    uint16_t mac_keycode = 0;
    uint32_t modifiers = 0;       // bitmask of mac_mod::*
    char16_t unicode_char = 0;    // from characters or charactersIgnoringModifiers
    bool is_flags_changed = false;
    bool is_key_up = false;       // for keyUp; for flagsChanged inferred from modifier flags
    uint64_t timestamp_ms = 0;
};

// Maps a macOS Carbon virtual keycode to zzhuyin::vk::* (or ASCII 'A'..'Z'/'0'..'9').
uint16_t MapMacKeyCodeToVk(uint16_t mac_keycode);

// Converts a normalized MacKeyInput into a zzhuyin::KeyEvent.
// Returns std::nullopt when the event should bypass the engine immediately
// (e.g., Command-modified shortcuts or unrelated modifier flags).
std::optional<KeyEvent> TranslateMacKeyInput(const MacKeyInput& input);

} // namespace zzhuyin::macos
