#include "linux/LinuxIpc.h"
#include "linux/LinuxPaths.h"
#include "linux/LinuxUiModels.h"

#include <gdk/gdkkeysyms.h>
#include <gtk/gtk.h>

#ifdef ZZHUYIN_HAS_GTK4_LAYER_SHELL
#include <gtk4-layer-shell.h>
#endif

#include <string>

namespace {

using zzhuyin::linux_ibus::BuildSymbolKeyboardRows;
using zzhuyin::linux_ibus::CurrentLinuxEnv;
using zzhuyin::linux_ibus::EncodeIpcRequest;
using zzhuyin::linux_ibus::IpcCommandType;
using zzhuyin::linux_ibus::ResolveRuntimeSocketPath;
using zzhuyin::linux_ibus::SendIpcCommand;
using zzhuyin::linux_ibus::SymbolKeySpec;

struct SymbolButtonPayload {
    GtkWindow* window = nullptr;
    std::string symbol_utf8;
    bool is_esc = false;
    bool* handled_close = nullptr;
};

void SendSymbolCommand(const std::string& line) {
    if (line.empty()) {
        return;
    }
    const auto sock = ResolveRuntimeSocketPath(CurrentLinuxEnv());
    SendIpcCommand(sock, line);
}

void CloseSymbolKeyboardWithCancel(GtkWindow* win, bool* handled_close) {
    if (handled_close && !*handled_close) {
        *handled_close = true;
        SendSymbolCommand(EncodeIpcRequest({IpcCommandType::SetSymbolKeyboard, {}, false}));
    }
    gtk_window_close(win);
}

void OnSymbolButtonClicked(GtkButton* btn, gpointer user_data) {
    (void)btn;
    SymbolButtonPayload* p = static_cast<SymbolButtonPayload*>(user_data);
    if (!p || !p->window) {
        return;
    }

    if (p->is_esc) {
        CloseSymbolKeyboardWithCancel(p->window, p->handled_close);
        return;
    }

    if (p->handled_close) {
        *p->handled_close = true;
    }
    SendSymbolCommand(EncodeIpcRequest({IpcCommandType::CommitSymbol, p->symbol_utf8, false}));
    gtk_window_close(p->window);
}

gboolean OnKeyPressed(GtkEventControllerKey* ctrl,
                      guint keyval,
                      guint keycode,
                      GdkModifierType state,
                      gpointer user_data) {
    (void)ctrl;
    (void)keycode;
    (void)state;
    GtkWindow* win = GTK_WINDOW(user_data);
    if (keyval == GDK_KEY_Escape) {
        bool* handled_close = static_cast<bool*>(g_object_get_data(G_OBJECT(win), "zzhuyin-handled-close"));
        CloseSymbolKeyboardWithCancel(win, handled_close);
        return TRUE;
    }
    return FALSE;
}

gboolean OnCloseRequest(GtkWindow* win, gpointer user_data) {
    (void)win;
    bool* handled_close = static_cast<bool*>(user_data);
    if (handled_close && !*handled_close) {
        *handled_close = true;
        SendSymbolCommand(EncodeIpcRequest({IpcCommandType::SetSymbolKeyboard, {}, false}));
    }
    return FALSE;
}

void ActivateSymbolUi(GtkApplication* app, gpointer user_data) {
    (void)user_data;

    GtkWindow* existing = gtk_application_get_active_window(app);
    if (existing) {
        gtk_window_present(existing);
        return;
    }

    const char* css =
        ".zzhuyin-sym-key {"
        "  min-width: 34px;"
        "  min-height: 34px;"
        "  padding: 2px 4px;"
        "}"
        ".zzhuyin-sym-hint {"
        "  font-size: 9px;"
        "  opacity: 0.65;"
        "}"
        ".zzhuyin-sym-glyph {"
        "  font-size: 14px;"
        "  font-weight: 600;"
        "}";

    GtkCssProvider* provider = gtk_css_provider_new();
    G_GNUC_BEGIN_IGNORE_DEPRECATIONS
    gtk_css_provider_load_from_data(provider, css, -1);
    G_GNUC_END_IGNORE_DEPRECATIONS
    gtk_style_context_add_provider_for_display(
        gdk_display_get_default(),
        GTK_STYLE_PROVIDER(provider),
        GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    g_object_unref(provider);

    GtkWindow* win = GTK_WINDOW(gtk_application_window_new(app));
    gtk_window_set_title(win, "Z注音 標點符號鍵盤");
    gtk_window_set_resizable(win, FALSE);

#ifdef ZZHUYIN_HAS_GTK4_LAYER_SHELL
    if (gtk_layer_is_supported()) {
        gtk_layer_init_for_window(win);
        gtk_layer_set_layer(win, GTK_LAYER_SHELL_LAYER_OVERLAY);
        gtk_layer_set_keyboard_mode(win, GTK_LAYER_SHELL_KEYBOARD_MODE_NONE);
        gtk_layer_set_anchor(win, GTK_LAYER_SHELL_EDGE_BOTTOM, TRUE);
        gtk_layer_set_margin(win, GTK_LAYER_SHELL_EDGE_BOTTOM, 36);
    }
#endif

    bool* handled_close = new bool(false);
    g_object_set_data_full(
        G_OBJECT(win),
        "zzhuyin-handled-close",
        handled_close,
        [](gpointer p) { delete static_cast<bool*>(p); });
    g_signal_connect(win, "close-request", G_CALLBACK(OnCloseRequest), handled_close);

    GtkEventController* key_ctrl = gtk_event_controller_key_new();
    g_signal_connect(key_ctrl, "key-pressed", G_CALLBACK(OnKeyPressed), win);
    gtk_widget_add_controller(GTK_WIDGET(win), key_ctrl);

    GtkBox* root = GTK_BOX(gtk_box_new(GTK_ORIENTATION_VERTICAL, 4));
    gtk_widget_set_margin_top(GTK_WIDGET(root), 8);
    gtk_widget_set_margin_bottom(GTK_WIDGET(root), 8);
    gtk_widget_set_margin_start(GTK_WIDGET(root), 8);
    gtk_widget_set_margin_end(GTK_WIDGET(root), 8);
    gtk_window_set_child(win, GTK_WIDGET(root));

    const auto rows = BuildSymbolKeyboardRows();
    for (const auto& row : rows) {
        GtkBox* hbox = GTK_BOX(gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4));
        for (const SymbolKeySpec& spec : row) {
            GtkButton* btn = GTK_BUTTON(gtk_button_new());
            gtk_widget_add_css_class(GTK_WIDGET(btn), "zzhuyin-sym-key");

            if (spec.is_esc) {
                GtkLabel* lbl = GTK_LABEL(gtk_label_new("Esc"));
                gtk_button_set_child(btn, GTK_WIDGET(lbl));
                gtk_widget_set_tooltip_text(GTK_WIDGET(btn), "關閉符號鍵盤");
            } else {
                GtkBox* vbox = GTK_BOX(gtk_box_new(GTK_ORIENTATION_VERTICAL, 0));
                GtkLabel* hint = GTK_LABEL(gtk_label_new(spec.key_label.c_str()));
                gtk_label_set_xalign(hint, 0.0f);
                gtk_widget_add_css_class(GTK_WIDGET(hint), "zzhuyin-sym-hint");

                GtkLabel* glyph = GTK_LABEL(gtk_label_new(spec.symbol_utf8.c_str()));
                gtk_widget_add_css_class(GTK_WIDGET(glyph), "zzhuyin-sym-glyph");

                gtk_box_append(vbox, GTK_WIDGET(hint));
                gtk_box_append(vbox, GTK_WIDGET(glyph));
                gtk_button_set_child(btn, GTK_WIDGET(vbox));

                const std::string tip = spec.key_label + " → " + spec.symbol_utf8;
                gtk_widget_set_tooltip_text(GTK_WIDGET(btn), tip.c_str());
            }

            SymbolButtonPayload* payload =
                new SymbolButtonPayload{win, spec.symbol_utf8, spec.is_esc, handled_close};
            g_signal_connect_data(
                btn,
                "clicked",
                G_CALLBACK(OnSymbolButtonClicked),
                payload,
                [](gpointer p, GClosure*) { delete static_cast<SymbolButtonPayload*>(p); },
                static_cast<GConnectFlags>(0));

            gtk_box_append(hbox, GTK_WIDGET(btn));
        }
        gtk_box_append(root, GTK_WIDGET(hbox));
    }

    gtk_window_present(win);
}

} // namespace

int main(int argc, char* argv[]) {
    GtkApplication* app = gtk_application_new(
        "com.buglife.ibus.zzhuyin.symbol_ui",
        G_APPLICATION_DEFAULT_FLAGS);
    g_signal_connect(app, "activate", G_CALLBACK(ActivateSymbolUi), nullptr);
    const int status = g_application_run(G_APPLICATION(app), argc, argv);
    g_object_unref(app);
    return status;
}
