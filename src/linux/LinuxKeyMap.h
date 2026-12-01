#pragma once

#include "core/types.h"

#include <cstdint>
#include <optional>

namespace zzhuyin::linux_ibus {

// Portable XKB / IBus keysym constants (matches <ibuskeysyms.h> / <X11/keysymdef.h>)
// kept independent of <ibus.h> so tests can compile and run on any platform.
namespace xkb {
inline constexpr uint32_t kBackSpace   = 0xff08;
inline constexpr uint32_t kTab         = 0xff09;
inline constexpr uint32_t kReturn      = 0xff0d;
inline constexpr uint32_t kEscape      = 0xff1b;
inline constexpr uint32_t kDelete      = 0xffff;
inline constexpr uint32_t kIsoLeftTab  = 0xfe20;

inline constexpr uint32_t kHome        = 0xff50;
inline constexpr uint32_t kLeft        = 0xff51;
inline constexpr uint32_t kUp          = 0xff52;
inline constexpr uint32_t kRight       = 0xff53;
inline constexpr uint32_t kDown        = 0xff54;
inline constexpr uint32_t kPageUp      = 0xff55;
inline constexpr uint32_t kPageDown    = 0xff56;
inline constexpr uint32_t kEnd         = 0xff57;

inline constexpr uint32_t kKpSpace     = 0xff80;
inline constexpr uint32_t kKpTab       = 0xff89;
inline constexpr uint32_t kKpEnter     = 0xff8d;
inline constexpr uint32_t kKpLeft      = 0xff96;
inline constexpr uint32_t kKpUp        = 0xff97;
inline constexpr uint32_t kKpRight     = 0xff98;
inline constexpr uint32_t kKpDown      = 0xff99;
inline constexpr uint32_t kKpPageUp    = 0xff9a;
inline constexpr uint32_t kKpPageDown  = 0xff9b;
inline constexpr uint32_t kKpDelete    = 0xff9f;
inline constexpr uint32_t kKpMultiply  = 0xffaa;
inline constexpr uint32_t kKpAdd       = 0xffab;
inline constexpr uint32_t kKpSeparator = 0xffac;
inline constexpr uint32_t kKpSubtract  = 0xffad;
inline constexpr uint32_t kKpDecimal   = 0xffae;
inline constexpr uint32_t kKpDivide    = 0xffaf;
inline constexpr uint32_t kKp0         = 0xffb0;
inline constexpr uint32_t kKp1         = 0xffb1;
inline constexpr uint32_t kKp2         = 0xffb2;
inline constexpr uint32_t kKp3         = 0xffb3;
inline constexpr uint32_t kKp4         = 0xffb4;
inline constexpr uint32_t kKp5         = 0xffb5;
inline constexpr uint32_t kKp6         = 0xffb6;
inline constexpr uint32_t kKp7         = 0xffb7;
inline constexpr uint32_t kKp8         = 0xffb8;
inline constexpr uint32_t kKp9         = 0xffb9;
inline constexpr uint32_t kKpEqual     = 0xffbd;

inline constexpr uint32_t kShiftL      = 0xffe1;
inline constexpr uint32_t kShiftR      = 0xffe2;
inline constexpr uint32_t kControlL    = 0xffe3;
inline constexpr uint32_t kControlR    = 0xffe4;
inline constexpr uint32_t kCapsLock    = 0xffe5;
inline constexpr uint32_t kShiftLock   = 0xffe6;
inline constexpr uint32_t kMetaL       = 0xffe7;
inline constexpr uint32_t kMetaR       = 0xffe8;
inline constexpr uint32_t kAltL        = 0xffe9;
inline constexpr uint32_t kAltR        = 0xffea;
inline constexpr uint32_t kSuperL      = 0xffeb;
inline constexpr uint32_t kSuperR      = 0xffec;
inline constexpr uint32_t kHyperL      = 0xffed;
inline constexpr uint32_t kHyperR      = 0xffee;
} // namespace xkb

// Portable IBusModifierType bitmasks (matches <ibus/ibustypes.h>).
namespace ibus_mod {
inline constexpr uint32_t kShiftMask   = 1u << 0;
inline constexpr uint32_t kLockMask    = 1u << 1; // CapsLock
inline constexpr uint32_t kControlMask = 1u << 2;
inline constexpr uint32_t kMod1Mask    = 1u << 3; // Alt
inline constexpr uint32_t kMod2Mask    = 1u << 4; // NumLock (ignored)
inline constexpr uint32_t kMod4Mask    = 1u << 6; // Super
inline constexpr uint32_t kSuperMask   = 1u << 26;
inline constexpr uint32_t kHyperMask   = 1u << 27;
inline constexpr uint32_t kMetaMask    = 1u << 28;
inline constexpr uint32_t kReleaseMask = 1u << 30;
} // namespace ibus_mod

struct LinuxKeyInput {
    uint32_t keyval = 0;
    uint32_t keycode = 0;
    uint32_t state = 0;
    uint64_t timestamp_ms = 0;
};

// Maps an XKB/IBus keysym to zzhuyin::vk::* (or uppercase ASCII 'A'..'Z' / '0'..'9').
uint16_t MapXkbKeyvalToVk(uint32_t keyval);

// Returns true when Super/Meta/Hyper desktop shortcuts are active or pressed.
bool IsSystemShortcutEvent(const LinuxKeyInput& input);

// Translates a raw IBus key event into a platform-independent zzhuyin::KeyEvent.
// Returns std::nullopt for system shortcuts or unmapped keysyms.
std::optional<KeyEvent> TranslateLinuxKeyInput(const LinuxKeyInput& input);

} // namespace zzhuyin::linux_ibus
