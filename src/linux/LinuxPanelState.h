#pragma once

#include "linux/LinuxEngineSession.h"

#include <string>
#include <string_view>

namespace zzhuyin::linux_ibus {

inline constexpr const char* kPropInputMode = "InputMode";
inline constexpr const char* kPropFullShape = "FullShape";
inline constexpr const char* kPropOutputSimplified = "OutputSimplified";
inline constexpr const char* kPropSymbolKeyboard = "SymbolKeyboard";
inline constexpr const char* kPropSetup = "Setup";

struct PanelStatus {
    std::string mode_symbol;
    std::string mode_label;
    std::string mode_icon;
    std::string full_shape_label;
    bool full_shape_checked = false;
    std::string simplified_label;
    bool simplified_checked = false;
    std::string symbol_kbd_label;
    bool symbol_kbd_checked = false;
    std::string setup_label;
};

struct PropertyActionResult {
    bool handled = false;
    bool config_changed = false;
    bool launch_setup = false;
    bool symbol_ui_toggled = false;
    bool refresh_ui = false;
    LinuxEngineOutput engine_output;
};

// Computes localized labels, icons, and toggle states for IBusPropList.
PanelStatus ComputePanelStatus(bool native_mode,
                               bool full_shape,
                               bool output_simplified,
                               bool symbol_keyboard_active);

// Applies an IBus panel property activation to the session and returns follow-up actions.
PropertyActionResult HandlePropertyActivate(LinuxEngineSession& session,
                                            std::string_view prop_name,
                                            bool prop_checked);

} // namespace zzhuyin::linux_ibus
