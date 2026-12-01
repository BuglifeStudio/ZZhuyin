#include "linux/LinuxPanelState.h"

#include "linux/LinuxTextConverter.h"

namespace zzhuyin::linux_ibus {

PanelStatus ComputePanelStatus(bool native_mode,
                               bool full_shape,
                               bool output_simplified,
                               bool symbol_keyboard_active) {
    PanelStatus st{};

    if (!native_mode) {
        st.mode_symbol = "英";
        st.mode_label = "英文";
        st.mode_icon = "zzhuyin-en";
    } else if (output_simplified) {
        st.mode_symbol = "简";
        st.mode_label = "中文（简体）";
        st.mode_icon = "zzhuyin-simp";
    } else {
        st.mode_symbol = "ㄅ";
        st.mode_label = "中文（繁體）";
        st.mode_icon = "zzhuyin-trad";
    }

    st.full_shape_label = full_shape ? "全形" : "半形";
    st.full_shape_checked = full_shape;

    st.simplified_label = "輸出簡體中文";
    st.simplified_checked = output_simplified;

    st.symbol_kbd_label = "全形標點符號鍵盤 (Ctrl+Alt+,)";
    st.symbol_kbd_checked = symbol_keyboard_active;

    st.setup_label = "Z注音 設定...";
    return st;
}

PropertyActionResult HandlePropertyActivate(LinuxEngineSession& session,
                                            std::string_view prop_name,
                                            bool prop_checked) {
    PropertyActionResult res{};

    if (prop_name == kPropInputMode) {
        session.SetNativeMode(!session.IsNativeMode());
        res.handled = true;
        res.refresh_ui = true;
        res.engine_output.mode_changed = true;
        return res;
    }

    if (prop_name == kPropFullShape) {
        session.SetFullShapeMode(prop_checked);
        res.handled = true;
        return res;
    }

    if (prop_name == kPropOutputSimplified) {
        PersistedConfig cfg = session.Config();
        cfg.engine.output_simplified = prop_checked;
        session.ApplyConfig(cfg);
        res.handled = true;
        res.config_changed = true;
        return res;
    }

    if (prop_name == kPropSymbolKeyboard) {
        session.SetSymbolKeyboardActive(prop_checked);
        res.handled = true;
        res.symbol_ui_toggled = true;
        res.refresh_ui = true;
        res.engine_output.handled = true;
        res.engine_output.symbol_keyboard_active = session.IsSymbolKeyboardActive();
        if (res.engine_output.symbol_keyboard_active) {
            constexpr std::string_view kBanner = "符號鍵盤模式：按對應鍵輸入，Esc 關閉";
            if (session.Config().engine.output_simplified) {
                LinuxTextConverter conv;
                res.engine_output.candidates.auxiliary_text = conv.ToSimplifiedUtf8(kBanner);
            } else {
                res.engine_output.candidates.auxiliary_text = std::string(kBanner);
            }
        }
        return res;
    }

    if (prop_name == kPropSetup) {
        res.handled = true;
        res.launch_setup = true;
        return res;
    }

    return res;
}

} // namespace zzhuyin::linux_ibus
