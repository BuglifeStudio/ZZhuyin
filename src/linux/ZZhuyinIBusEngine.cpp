#include "linux/ZZhuyinIBusEngine.h"

#include "linux/LinuxConfigStore.h"
#include "linux/LinuxEngineSession.h"
#include "linux/LinuxIpc.h"
#include "linux/LinuxKeyMap.h"
#include "linux/LinuxPanelState.h"
#include "linux/LinuxPaths.h"
#include "linux/LinuxUpdateChecker.h"

#include <gio/gio.h>
#include <gio/gunixsocketaddress.h>

#ifdef ZZHUYIN_HAS_CANBERRA
#include <canberra.h>
#endif

#include <algorithm>
#include <filesystem>
#include <string>
#include <system_error>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

#ifndef ZZHUYIN_VERSION_STRING
#define ZZHUYIN_VERSION_STRING "1.0.0"
#endif

#ifndef ZZHUYIN_IBUS_SETUP_EXEC
#define ZZHUYIN_IBUS_SETUP_EXEC "ibus-setup-zzhuyin"
#endif

#ifndef ZZHUYIN_IBUS_SYMBOL_UI_EXEC
#define ZZHUYIN_IBUS_SYMBOL_UI_EXEC "ibus-zzhuyin-symbol-ui"
#endif

struct _ZZhuyinIBusEngine {
    IBusEngine parent;
    IBusLookupTable* lookup_table;
    IBusPropList* prop_list;
    IBusProperty* prop_input_mode;
    IBusProperty* prop_full_shape;
    IBusProperty* prop_simplified;
    IBusProperty* prop_symbol_kbd;
    IBusProperty* prop_setup;
    zzhuyin::linux_ibus::LinuxEngineSession* session;
};

struct _ZZhuyinIBusEngineClass {
    IBusEngineClass parent_class;
};

G_DEFINE_TYPE(ZZhuyinIBusEngine, zzhuyin_ibus_engine, IBUS_TYPE_ENGINE)

namespace {

using zzhuyin::CandidateOrientation;
using zzhuyin::PersistedConfig;
using zzhuyin::linux_ibus::ComputePanelStatus;
using zzhuyin::linux_ibus::CurrentLinuxEnv;
using zzhuyin::linux_ibus::DispatchIpcRequest;
using zzhuyin::linux_ibus::HandlePropertyActivate;
using zzhuyin::linux_ibus::IpcRequest;
using zzhuyin::linux_ibus::kPropFullShape;
using zzhuyin::linux_ibus::kPropInputMode;
using zzhuyin::linux_ibus::kPropOutputSimplified;
using zzhuyin::linux_ibus::kPropSetup;
using zzhuyin::linux_ibus::kPropSymbolKeyboard;
using zzhuyin::linux_ibus::LinuxEngineOutput;
using zzhuyin::linux_ibus::LinuxEngineSession;
using zzhuyin::linux_ibus::LinuxKeyInput;
using zzhuyin::linux_ibus::LoadDefaultConfig;
using zzhuyin::linux_ibus::PanelStatus;
using zzhuyin::linux_ibus::ParseIpcRequest;
using zzhuyin::linux_ibus::PropertyActionResult;
using zzhuyin::linux_ibus::ResolveConfigDir;
using zzhuyin::linux_ibus::ResolveRuntimeSocketPath;
using zzhuyin::linux_ibus::SaveDefaultConfig;

std::vector<ZZhuyinIBusEngine*> g_active_engines;
ZZhuyinIBusEngine* g_focused_engine = nullptr;
ZZhuyinIBusEngine* g_last_engine = nullptr;
GFileMonitor* g_config_monitor = nullptr;
gulong g_config_monitor_signal = 0;
GSocketService* g_ipc_service = nullptr;
std::filesystem::path g_ipc_socket_path;

#ifdef ZZHUYIN_HAS_CANBERRA
ca_context* g_canberra_ctx = nullptr;

void PlayWarningBell() {
    if (!g_canberra_ctx) {
        if (ca_context_create(&g_canberra_ctx) != CA_SUCCESS) {
            g_canberra_ctx = nullptr;
            return;
        }
    }
    ca_context_play(
        g_canberra_ctx,
        0,
        CA_PROP_EVENT_ID, "bell",
        CA_PROP_EVENT_DESCRIPTION, "ZZhuyin invalid Bopomofo warning",
        nullptr);
}
#else
void PlayWarningBell() {}
#endif

void HideAllUi(ZZhuyinIBusEngine* self) {
    IBusEngine* engine = IBUS_ENGINE(self);
    ibus_engine_hide_preedit_text(engine);
    ibus_engine_hide_lookup_table(engine);
    ibus_engine_hide_auxiliary_text(engine);
}

void LaunchSymbolUi() {
    if (!g_spawn_command_line_async(ZZHUYIN_IBUS_SYMBOL_UI_EXEC, nullptr)) {
        g_spawn_command_line_async("ibus-zzhuyin-symbol-ui", nullptr);
    }
}

void SyncProperties(ZZhuyinIBusEngine* self, bool register_list) {
    if (!self || !self->session || !self->prop_list) {
        return;
    }

    const PanelStatus st = ComputePanelStatus(
        self->session->IsNativeMode(),
        self->session->IsFullShapeMode(),
        self->session->Config().engine.output_simplified,
        self->session->IsSymbolKeyboardActive());

    if (self->prop_input_mode) {
        ibus_property_set_label(self->prop_input_mode, ibus_text_new_from_string(st.mode_label.c_str()));
        ibus_property_set_symbol(self->prop_input_mode, ibus_text_new_from_string(st.mode_symbol.c_str()));
        ibus_property_set_icon(self->prop_input_mode, st.mode_icon.c_str());
    }
    if (self->prop_full_shape) {
        ibus_property_set_label(self->prop_full_shape, ibus_text_new_from_string(st.full_shape_label.c_str()));
        ibus_property_set_state(
            self->prop_full_shape,
            st.full_shape_checked ? PROP_STATE_CHECKED : PROP_STATE_UNCHECKED);
    }
    if (self->prop_simplified) {
        ibus_property_set_label(self->prop_simplified, ibus_text_new_from_string(st.simplified_label.c_str()));
        ibus_property_set_state(
            self->prop_simplified,
            st.simplified_checked ? PROP_STATE_CHECKED : PROP_STATE_UNCHECKED);
    }
    if (self->prop_symbol_kbd) {
        ibus_property_set_label(self->prop_symbol_kbd, ibus_text_new_from_string(st.symbol_kbd_label.c_str()));
        ibus_property_set_state(
            self->prop_symbol_kbd,
            st.symbol_kbd_checked ? PROP_STATE_CHECKED : PROP_STATE_UNCHECKED);
    }
    if (self->prop_setup) {
        ibus_property_set_label(self->prop_setup, ibus_text_new_from_string(st.setup_label.c_str()));
    }

    IBusEngine* engine = IBUS_ENGINE(self);
    if (register_list) {
        ibus_engine_register_properties(engine, self->prop_list);
        return;
    }

    if (self->prop_input_mode) ibus_engine_update_property(engine, self->prop_input_mode);
    if (self->prop_full_shape) ibus_engine_update_property(engine, self->prop_full_shape);
    if (self->prop_simplified) ibus_engine_update_property(engine, self->prop_simplified);
    if (self->prop_symbol_kbd) ibus_engine_update_property(engine, self->prop_symbol_kbd);
}

void ApplyOutput(ZZhuyinIBusEngine* self, const LinuxEngineOutput& out) {
    IBusEngine* engine = IBUS_ENGINE(self);

    if (!out.commit_text.empty()) {
        IBusText* commit = ibus_text_new_from_string(out.commit_text.c_str());
        ibus_engine_commit_text(engine, commit);
    }

    if (!out.composition.empty()) {
        const guint char_len = static_cast<guint>(g_utf8_strlen(out.composition.c_str(), -1));
        IBusText* preedit = ibus_text_new_from_string(out.composition.c_str());
        ibus_text_append_attribute(
            preedit, IBUS_ATTR_TYPE_UNDERLINE, IBUS_ATTR_UNDERLINE_SINGLE, 0, char_len);
        ibus_engine_update_preedit_text_with_mode(
            engine, preedit, char_len, TRUE, IBUS_ENGINE_PREEDIT_COMMIT);
    } else {
        ibus_engine_hide_preedit_text(engine);
    }

    if (out.candidates.active && !out.candidates.page_items.empty() && self->lookup_table) {
        ibus_lookup_table_clear(self->lookup_table);
        ibus_lookup_table_set_page_size(self->lookup_table, 9);

        const IBusOrientation orient =
            (self->session &&
             self->session->Config().engine.orientation == CandidateOrientation::Horizontal)
                ? IBUS_ORIENTATION_HORIZONTAL
                : IBUS_ORIENTATION_VERTICAL;
        ibus_lookup_table_set_orientation(self->lookup_table, orient);
        ibus_lookup_table_set_cursor_visible(
            self->lookup_table, out.candidates.has_selection ? TRUE : FALSE);

        for (size_t i = 0; i < out.candidates.page_items.size(); ++i) {
            const std::string label_str = std::to_string(i + 1);
            IBusText* label = ibus_text_new_from_string(label_str.c_str());
            ibus_lookup_table_append_label(self->lookup_table, label);

            IBusText* cand = ibus_text_new_from_string(out.candidates.page_items[i].c_str());
            ibus_lookup_table_append_candidate(self->lookup_table, cand);
        }

        if (out.candidates.has_selection &&
            out.candidates.selected_index >= out.candidates.page_start) {
            const guint pos = static_cast<guint>(std::min<size_t>(
                out.candidates.selected_index - out.candidates.page_start,
                out.candidates.page_items.size() - 1));
            ibus_lookup_table_set_cursor_pos(self->lookup_table, pos);
        } else {
            ibus_lookup_table_set_cursor_pos(self->lookup_table, 0);
        }

        ibus_engine_update_lookup_table_fast(engine, self->lookup_table, TRUE);
    } else {
        ibus_engine_hide_lookup_table(engine);
    }

    if (!out.candidates.auxiliary_text.empty()) {
        IBusText* aux = ibus_text_new_from_string(out.candidates.auxiliary_text.c_str());
        ibus_engine_update_auxiliary_text(engine, aux, TRUE);
    } else {
        ibus_engine_hide_auxiliary_text(engine);
    }

    if (out.beep) {
        PlayWarningBell();
    }
}

gboolean OnProcessKeyEvent(IBusEngine* engine,
                           guint keyval,
                           guint keycode,
                           guint state) {
    ZZhuyinIBusEngine* self = ZZHUYIN_IBUS_ENGINE(engine);
    if (!self->session) {
        return FALSE;
    }

    LinuxKeyInput input{};
    input.keyval = static_cast<uint32_t>(keyval);
    input.keycode = static_cast<uint32_t>(keycode);
    input.state = static_cast<uint32_t>(state);
    input.timestamp_ms = static_cast<uint64_t>(g_get_monotonic_time() / 1000);

    const bool prev_symbol_active = self->session->IsSymbolKeyboardActive();
    const LinuxEngineOutput out = self->session->ProcessKey(input);
    const bool status_changed =
        out.mode_changed || (out.symbol_keyboard_active != prev_symbol_active);

    if (!out.handled) {
        if (out.mode_changed) {
            HideAllUi(self);
        }
        if (status_changed) {
            SyncProperties(self, false);
        }
        return FALSE;
    }

    ApplyOutput(self, out);
    if (!prev_symbol_active && out.symbol_keyboard_active) {
        LaunchSymbolUi();
    }
    if (status_changed) {
        SyncProperties(self, false);
    }
    return TRUE;
}

void OnReset(IBusEngine* engine) {
    ZZhuyinIBusEngine* self = ZZHUYIN_IBUS_ENGINE(engine);
    if (self->session) {
        self->session->Reset();
    }
    HideAllUi(self);
    IBUS_ENGINE_CLASS(zzhuyin_ibus_engine_parent_class)->reset(engine);
}

void OnEnable(IBusEngine* engine) {
    ZZhuyinIBusEngine* self = ZZHUYIN_IBUS_ENGINE(engine);
    if (self->session) {
        self->session->ApplyConfig(LoadDefaultConfig());
    }
    g_last_engine = self;
    SyncProperties(self, true);
    zzhuyin::linux_ibus::MaybeAutoCheckUpdateOnStartup(
        ZZHUYIN_VERSION_STRING, ZZHUYIN_IBUS_SETUP_EXEC);
    IBUS_ENGINE_CLASS(zzhuyin_ibus_engine_parent_class)->enable(engine);
}

void OnDisable(IBusEngine* engine) {
    ZZhuyinIBusEngine* self = ZZHUYIN_IBUS_ENGINE(engine);
    if (g_focused_engine == self) {
        g_focused_engine = nullptr;
    }
    if (self->session) {
        self->session->Reset();
    }
    HideAllUi(self);
    IBUS_ENGINE_CLASS(zzhuyin_ibus_engine_parent_class)->disable(engine);
}

void OnFocusIn(IBusEngine* engine) {
    ZZhuyinIBusEngine* self = ZZHUYIN_IBUS_ENGINE(engine);
    g_focused_engine = self;
    g_last_engine = self;
    SyncProperties(self, true);
    IBUS_ENGINE_CLASS(zzhuyin_ibus_engine_parent_class)->focus_in(engine);
}

void OnFocusOut(IBusEngine* engine) {
    ZZhuyinIBusEngine* self = ZZHUYIN_IBUS_ENGINE(engine);
    if (g_focused_engine == self) {
        g_focused_engine = nullptr;
    }
    if (self->session) {
        self->session->Reset();
    }
    HideAllUi(self);
    IBUS_ENGINE_CLASS(zzhuyin_ibus_engine_parent_class)->focus_out(engine);
}

void OnPropertyActivate(IBusEngine* engine, const gchar* prop_name, guint prop_state) {
    ZZhuyinIBusEngine* self = ZZHUYIN_IBUS_ENGINE(engine);
    if (!self->session || !prop_name) {
        return;
    }

    const PropertyActionResult res = HandlePropertyActivate(
        *self->session, prop_name, prop_state == PROP_STATE_CHECKED);
    if (!res.handled) {
        return;
    }

    if (res.config_changed) {
        SaveDefaultConfig(self->session->Config());
    }
    if (res.refresh_ui) {
        ApplyOutput(self, res.engine_output);
    }
    if (res.symbol_ui_toggled && res.engine_output.symbol_keyboard_active) {
        LaunchSymbolUi();
    }
    if (res.launch_setup) {
        GError* err = nullptr;
        if (!g_spawn_command_line_async(ZZHUYIN_IBUS_SETUP_EXEC, &err)) {
            if (err) {
                g_warning("ZZhuyin failed to launch setup (%s): %s",
                          ZZHUYIN_IBUS_SETUP_EXEC,
                          err->message);
                g_error_free(err);
            }
            g_spawn_command_line_async("ibus-setup-zzhuyin", nullptr);
        }
    }
    SyncProperties(self, false);
}

void OnSetContentType(IBusEngine* engine, guint purpose, guint hints) {
    (void)hints;
    ZZhuyinIBusEngine* self = ZZHUYIN_IBUS_ENGINE(engine);
    const bool is_password =
        (purpose == IBUS_INPUT_PURPOSE_PASSWORD || purpose == IBUS_INPUT_PURPOSE_PIN);
    if (self->session) {
        self->session->SetPasswordMode(is_password);
    }
    if (is_password) {
        HideAllUi(self);
    }
    IBUS_ENGINE_CLASS(zzhuyin_ibus_engine_parent_class)->set_content_type(engine, purpose, hints);
}

void OnCandidateClicked(IBusEngine* engine, guint index, guint button, guint state) {
    (void)state;
    if (button != 1) {
        return;
    }
    ZZhuyinIBusEngine* self = ZZHUYIN_IBUS_ENGINE(engine);
    if (!self->session) {
        return;
    }
    const LinuxEngineOutput out = self->session->SelectCandidateAtPageOffset(index);
    if (out.handled) {
        ApplyOutput(self, out);
    }
}

void OnPageUp(IBusEngine* engine) {
    ZZhuyinIBusEngine* self = ZZHUYIN_IBUS_ENGINE(engine);
    if (!self->session) {
        return;
    }
    const LinuxEngineOutput out = self->session->PageUp();
    if (out.handled) {
        ApplyOutput(self, out);
    }
}

void OnPageDown(IBusEngine* engine) {
    ZZhuyinIBusEngine* self = ZZHUYIN_IBUS_ENGINE(engine);
    if (!self->session) {
        return;
    }
    const LinuxEngineOutput out = self->session->PageDown();
    if (out.handled) {
        ApplyOutput(self, out);
    }
}

void OnCursorUp(IBusEngine* engine) {
    ZZhuyinIBusEngine* self = ZZHUYIN_IBUS_ENGINE(engine);
    if (!self->session) {
        return;
    }
    const LinuxEngineOutput out = self->session->CursorUp();
    if (out.handled) {
        ApplyOutput(self, out);
    }
}

void OnCursorDown(IBusEngine* engine) {
    ZZhuyinIBusEngine* self = ZZHUYIN_IBUS_ENGINE(engine);
    if (!self->session) {
        return;
    }
    const LinuxEngineOutput out = self->session->CursorDown();
    if (out.handled) {
        ApplyOutput(self, out);
    }
}

void OnDestroy(IBusObject* object) {
    ZZhuyinIBusEngine* self = ZZHUYIN_IBUS_ENGINE(object);
    if (g_focused_engine == self) {
        g_focused_engine = nullptr;
    }
    if (g_last_engine == self) {
        g_last_engine = nullptr;
    }
    auto it = std::remove(g_active_engines.begin(), g_active_engines.end(), self);
    g_active_engines.erase(it, g_active_engines.end());

    delete self->session;
    self->session = nullptr;
    self->prop_input_mode = nullptr;
    self->prop_full_shape = nullptr;
    self->prop_simplified = nullptr;
    self->prop_symbol_kbd = nullptr;
    self->prop_setup = nullptr;
    g_clear_object(&self->prop_list);
    g_clear_object(&self->lookup_table);

    IBUS_OBJECT_CLASS(zzhuyin_ibus_engine_parent_class)->destroy(object);
}

bool MatchesConfigYaml(GFile* file) {
    if (!file) {
        return false;
    }
    char* base = g_file_get_basename(file);
    const bool match = (base != nullptr && g_strcmp0(base, "config.yaml") == 0);
    g_free(base);
    return match;
}

void OnConfigDirectoryChanged(GFileMonitor* monitor,
                              GFile* file,
                              GFile* other_file,
                              GFileMonitorEvent event_type,
                              gpointer user_data) {
    (void)monitor;
    (void)user_data;

    switch (event_type) {
        case G_FILE_MONITOR_EVENT_CREATED:
        case G_FILE_MONITOR_EVENT_CHANGED:
        case G_FILE_MONITOR_EVENT_CHANGES_DONE_HINT:
        case G_FILE_MONITOR_EVENT_MOVED_IN:
        case G_FILE_MONITOR_EVENT_RENAMED:
            break;
        default:
            return;
    }

    if (!MatchesConfigYaml(file) && !MatchesConfigYaml(other_file)) {
        return;
    }

    const PersistedConfig reloaded = LoadDefaultConfig();
    for (ZZhuyinIBusEngine* engine : g_active_engines) {
        if (engine && engine->session) {
            engine->session->ApplyConfig(reloaded);
            SyncProperties(engine, false);
        }
    }
}

gboolean OnIpcIncoming(GSocketService* service,
                       GSocketConnection* connection,
                       GObject* source_object,
                       gpointer user_data) {
    (void)service;
    (void)source_object;
    (void)user_data;

    GInputStream* in = g_io_stream_get_input_stream(G_IO_STREAM(connection));
    GDataInputStream* dis = g_data_input_stream_new(in);
    gsize len = 0;
    GError* err = nullptr;
    char* line = g_data_input_stream_read_line(dis, &len, nullptr, &err);
    if (err) {
        g_error_free(err);
    }

    std::string response;
    if (line) {
        const IpcRequest req = ParseIpcRequest(std::string_view(line, len));
        ZZhuyinIBusEngine* target = g_focused_engine ? g_focused_engine : g_last_engine;
        LinuxEngineOutput out{};
        response = DispatchIpcRequest(req, target ? target->session : nullptr, &out);
        if (target && (out.handled || out.mode_changed)) {
            ApplyOutput(target, out);
            SyncProperties(target, false);
        }
        g_free(line);
    } else {
        response = "ERR empty_request\n";
    }

    GOutputStream* os = g_io_stream_get_output_stream(G_IO_STREAM(connection));
    g_output_stream_write_all(
        os, response.data(), response.size(), nullptr, nullptr, nullptr);
    g_object_unref(dis);
    g_io_stream_close(G_IO_STREAM(connection), nullptr, nullptr);
    return TRUE;
}

} // namespace

static void zzhuyin_ibus_engine_init(ZZhuyinIBusEngine* self) {
    self->lookup_table = ibus_lookup_table_new(9, 0, FALSE, TRUE);
    if (self->lookup_table) {
        g_object_ref_sink(self->lookup_table);
    }
    self->session = LinuxEngineSession::CreateDefault().release();

    self->prop_list = ibus_prop_list_new();
    if (self->prop_list) {
        g_object_ref_sink(self->prop_list);

        const PanelStatus st = ComputePanelStatus(
            self->session ? self->session->IsNativeMode() : true,
            self->session ? self->session->IsFullShapeMode() : false,
            self->session ? self->session->Config().engine.output_simplified : false,
            self->session ? self->session->IsSymbolKeyboardActive() : false);

        self->prop_input_mode = ibus_property_new(
            kPropInputMode,
            PROP_TYPE_NORMAL,
            ibus_text_new_from_string(st.mode_label.c_str()),
            st.mode_icon.c_str(),
            ibus_text_new_from_string("切換中文 / 英文模式"),
            TRUE,
            TRUE,
            PROP_STATE_UNCHECKED,
            nullptr);
        ibus_property_set_symbol(
            self->prop_input_mode, ibus_text_new_from_string(st.mode_symbol.c_str()));

        self->prop_full_shape = ibus_property_new(
            kPropFullShape,
            PROP_TYPE_TOGGLE,
            ibus_text_new_from_string(st.full_shape_label.c_str()),
            nullptr,
            ibus_text_new_from_string("切換半形 / 全形標點與英數"),
            TRUE,
            TRUE,
            st.full_shape_checked ? PROP_STATE_CHECKED : PROP_STATE_UNCHECKED,
            nullptr);

        self->prop_simplified = ibus_property_new(
            kPropOutputSimplified,
            PROP_TYPE_TOGGLE,
            ibus_text_new_from_string(st.simplified_label.c_str()),
            nullptr,
            ibus_text_new_from_string("切換輸出繁體 / 簡體中文"),
            TRUE,
            TRUE,
            st.simplified_checked ? PROP_STATE_CHECKED : PROP_STATE_UNCHECKED,
            nullptr);

        self->prop_symbol_kbd = ibus_property_new(
            kPropSymbolKeyboard,
            PROP_TYPE_TOGGLE,
            ibus_text_new_from_string(st.symbol_kbd_label.c_str()),
            nullptr,
            ibus_text_new_from_string("開啟 / 關閉 47 鍵全形標點符號鍵盤"),
            TRUE,
            TRUE,
            st.symbol_kbd_checked ? PROP_STATE_CHECKED : PROP_STATE_UNCHECKED,
            nullptr);

        self->prop_setup = ibus_property_new(
            kPropSetup,
            PROP_TYPE_NORMAL,
            ibus_text_new_from_string(st.setup_label.c_str()),
            "preferences-system",
            ibus_text_new_from_string("開啟 Z注音 設定視窗"),
            TRUE,
            TRUE,
            PROP_STATE_UNCHECKED,
            nullptr);

        ibus_prop_list_append(self->prop_list, self->prop_input_mode);
        ibus_prop_list_append(self->prop_list, self->prop_full_shape);
        ibus_prop_list_append(self->prop_list, self->prop_simplified);
        ibus_prop_list_append(self->prop_list, self->prop_symbol_kbd);
        ibus_prop_list_append(self->prop_list, self->prop_setup);
    }

    g_active_engines.push_back(self);
}

static void zzhuyin_ibus_engine_class_init(ZZhuyinIBusEngineClass* klass) {
    IBusObjectClass* ibus_object_class = IBUS_OBJECT_CLASS(klass);
    ibus_object_class->destroy = OnDestroy;

    IBusEngineClass* engine_class = IBUS_ENGINE_CLASS(klass);
    engine_class->process_key_event = OnProcessKeyEvent;
    engine_class->reset = OnReset;
    engine_class->enable = OnEnable;
    engine_class->disable = OnDisable;
    engine_class->focus_in = OnFocusIn;
    engine_class->focus_out = OnFocusOut;
    engine_class->set_content_type = OnSetContentType;
    engine_class->property_activate = OnPropertyActivate;
    engine_class->candidate_clicked = OnCandidateClicked;
    engine_class->page_up = OnPageUp;
    engine_class->page_down = OnPageDown;
    engine_class->cursor_up = OnCursorUp;
    engine_class->cursor_down = OnCursorDown;
}

namespace zzhuyin::linux_ibus {

void StartConfigMonitor() {
    if (g_config_monitor != nullptr) {
        return;
    }

    const auto cfg_dir = ResolveConfigDir(CurrentLinuxEnv());
    if (cfg_dir.empty()) {
        return;
    }

    std::error_code ec;
    std::filesystem::create_directories(cfg_dir, ec);

    GFile* dir_file = g_file_new_for_path(cfg_dir.c_str());
    if (!dir_file) {
        return;
    }

    GError* err = nullptr;
    g_config_monitor = g_file_monitor_directory(
        dir_file, G_FILE_MONITOR_WATCH_MOVES, nullptr, &err);
    g_object_unref(dir_file);

    if (err) {
        g_warning("ZZhuyin failed to watch config directory: %s", err->message);
        g_error_free(err);
    }
    if (g_config_monitor) {
        g_config_monitor_signal = g_signal_connect(
            g_config_monitor, "changed", G_CALLBACK(OnConfigDirectoryChanged), nullptr);
    }
}

void StopConfigMonitor() {
    if (g_config_monitor) {
        if (g_config_monitor_signal != 0) {
            g_signal_handler_disconnect(g_config_monitor, g_config_monitor_signal);
            g_config_monitor_signal = 0;
        }
        g_file_monitor_cancel(g_config_monitor);
        g_clear_object(&g_config_monitor);
    }

#ifdef ZZHUYIN_HAS_CANBERRA
    if (g_canberra_ctx) {
        ca_context_destroy(g_canberra_ctx);
        g_canberra_ctx = nullptr;
    }
#endif
}

void StartIpcServer() {
    if (g_ipc_service != nullptr) {
        return;
    }

    g_ipc_socket_path = ResolveRuntimeSocketPath(CurrentLinuxEnv());
    if (g_ipc_socket_path.empty()) {
        return;
    }

    std::error_code ec;
    std::filesystem::create_directories(g_ipc_socket_path.parent_path(), ec);
    ::unlink(g_ipc_socket_path.c_str());

    g_ipc_service = g_socket_service_new();
    if (!g_ipc_service) {
        return;
    }

    GSocketAddress* addr = g_unix_socket_address_new(g_ipc_socket_path.c_str());
    GError* err = nullptr;
    const gboolean added = g_socket_listener_add_address(
        G_SOCKET_LISTENER(g_ipc_service),
        addr,
        G_SOCKET_TYPE_STREAM,
        G_SOCKET_PROTOCOL_DEFAULT,
        nullptr,
        nullptr,
        &err);
    g_object_unref(addr);

    if (!added) {
        if (err) {
            g_warning("ZZhuyin IPC bind failed (%s): %s",
                      g_ipc_socket_path.c_str(),
                      err->message);
            g_error_free(err);
        }
        g_clear_object(&g_ipc_service);
        return;
    }

    ::chmod(g_ipc_socket_path.c_str(), 0600);
    g_signal_connect(g_ipc_service, "incoming", G_CALLBACK(OnIpcIncoming), nullptr);
    g_socket_service_start(g_ipc_service);
}

void StopIpcServer() {
    if (g_ipc_service) {
        g_socket_service_stop(g_ipc_service);
        g_clear_object(&g_ipc_service);
    }
    if (!g_ipc_socket_path.empty()) {
        ::unlink(g_ipc_socket_path.c_str());
        g_ipc_socket_path.clear();
    }
}

} // namespace zzhuyin::linux_ibus
