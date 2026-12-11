#include "core/types.h"
#include "linux/LinuxConfigStore.h"
#include "linux/LinuxPaths.h"
#include "linux/LinuxUiModels.h"
#include "linux/LinuxUpdateChecker.h"
#include "shared/config.h"
#include "shared/update_checker.h"

#include <gio/gio.h>
#include <gtk/gtk.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <memory>
#include <string>
#include <system_error>
#include <thread>
#include <vector>

#ifndef ZZHUYIN_VERSION_STRING
#define ZZHUYIN_VERSION_STRING "0.3.7"
#endif

namespace {

using zzhuyin::CandidateOrientation;
using zzhuyin::CharsetFilterConfig;
using zzhuyin::ConfigSerializer;
using zzhuyin::KeyboardLayout;
using zzhuyin::PersistedConfig;
using zzhuyin::linux_ibus::BuildKeyboardPreviewRows;
using zzhuyin::linux_ibus::CurrentLinuxEnv;
using zzhuyin::linux_ibus::DictionaryResolution;
using zzhuyin::linux_ibus::LoadDefaultConfig;
using zzhuyin::linux_ibus::PreviewKeySpec;
using zzhuyin::linux_ibus::ResolveConfigFilePath;
using zzhuyin::linux_ibus::ResolveDictionary;
using zzhuyin::linux_ibus::ResolveUserDataDir;
using zzhuyin::linux_ibus::SaveDefaultConfig;

struct SetupUiState {
    GtkWindow* window = nullptr;
    PersistedConfig cfg{};
    bool syncing = false;

    // General tab
    GtkDropDown* default_mode_dd = nullptr;
    GtkDropDown* orientation_dd = nullptr;
    GtkCheckButton* assoc_cb = nullptr;
    GtkWidget* assoc_page_key_row = nullptr;
    GtkDropDown* assoc_page_key_dd = nullptr;
    GtkCheckButton* simplified_cb = nullptr;
    GtkCheckButton* ignore_caps_cb = nullptr;
    GtkLabel* charset_summary_lbl = nullptr;

    // Appearance tab
    GtkDropDown* appearance_style_dd = nullptr;
    GtkWidget* theme_mode_row = nullptr;
    GtkDropDown* theme_mode_dd = nullptr;
    GtkWidget* cand_font_row = nullptr;
    GtkDropDown* cand_font_dd = nullptr;
    std::vector<std::string> cand_font_values;
    GtkWidget* custom_colors_row = nullptr;
    GtkWidget* custom_text_color_btn = nullptr;
    GtkWidget* custom_bg_color_btn = nullptr;
    GtkWidget* custom_sel_bg_color_btn = nullptr;
    GtkWidget* reset_custom_btn = nullptr;
    GtkDrawingArea* cand_preview_area = nullptr;

    // Advanced tab
    GtkCheckButton* lshift_cb = nullptr;
    GtkCheckButton* rshift_cb = nullptr;
    GtkCheckButton* punc_cb = nullptr;
    GtkCheckButton* beep_cb = nullptr;

    // Keyboard tab
    GtkDropDown* layout_dd = nullptr;
    GtkDrawingArea* preview_area = nullptr;

    // Config & Dictionary tab
    GtkLabel* dict_status_lbl = nullptr;
    GtkLabel* cfg_path_lbl = nullptr;

    // About tab
    GtkButton* check_update_btn = nullptr;
    GtkLabel* update_status_lbl = nullptr;
    bool checking_update = false;
    std::shared_ptr<std::atomic<bool>> alive = std::make_shared<std::atomic<bool>>(true);
};

guint LayoutToIndex(KeyboardLayout layout) {
    switch (layout) {
        case KeyboardLayout::Standard: return 0;
        case KeyboardLayout::Eten:     return 1;
        case KeyboardLayout::Ibm:      return 2;
        case KeyboardLayout::GinYieh:  return 3;
    }
    return 0;
}

KeyboardLayout IndexToLayout(guint idx) {
    switch (idx) {
        case 0:  return KeyboardLayout::Standard;
        case 1:  return KeyboardLayout::Eten;
        case 2:  return KeyboardLayout::Ibm;
        case 3:  return KeyboardLayout::GinYieh;
        default: return KeyboardLayout::Standard;
    }
}

std::string FormatCharsetSummary(const CharsetFilterConfig& cf) {
    std::string s = cf.output_big5_only ? "BIG5" : "Unicode";
    if (!cf.output_big5_only) {
        if (cf.include_ext_a) s += " + Ext-A";
        if (cf.include_ext_b) s += " + Ext-B";
        if (cf.include_hkscs) s += " + HKSCS";
        if (cf.allow_cns) s += " + CNS11643";
    }
    return "目前字元集：" + s;
}

std::string FormatDictionarySummary() {
    const DictionaryResolution res = ResolveDictionary(CurrentLinuxEnv());
    if (!res.found) {
        return "目前字典：未找到字典檔案（請安裝套件字庫或放置 zzhuyin.zdict 至使用者資料夾）";
    }
    std::string kind = res.is_imechlex ? "IMTCPH.IMD" : "zzhuyin.zdict";
    return "目前字典（" + kind + "）：\n" + res.main_path.string();
}

GdkRGBA RgbHexToGdkRgba(uint32_t rgb) {
    GdkRGBA c{};
    c.red = static_cast<float>((rgb >> 16) & 0xFFu) / 255.0f;
    c.green = static_cast<float>((rgb >> 8) & 0xFFu) / 255.0f;
    c.blue = static_cast<float>(rgb & 0xFFu) / 255.0f;
    c.alpha = 1.0f;
    return c;
}

uint32_t GdkRgbaToRgbHex(const GdkRGBA& c) {
    const uint32_t r = static_cast<uint32_t>(std::clamp(static_cast<int>(std::lround(c.red * 255.0f)), 0, 255));
    const uint32_t g = static_cast<uint32_t>(std::clamp(static_cast<int>(std::lround(c.green * 255.0f)), 0, 255));
    const uint32_t b = static_cast<uint32_t>(std::clamp(static_cast<int>(std::lround(c.blue * 255.0f)), 0, 255));
    return (r << 16) | (g << 8) | b;
}

G_GNUC_BEGIN_IGNORE_DEPRECATIONS
void SetColorBtnRgb(GtkWidget* btn, uint32_t rgb) {
    if (!btn) return;
    const GdkRGBA c = RgbHexToGdkRgba(rgb);
    gtk_color_chooser_set_rgba(GTK_COLOR_CHOOSER(btn), &c);
}

uint32_t GetColorBtnRgb(GtkWidget* btn, uint32_t fallback) {
    if (!btn) return fallback;
    GdkRGBA c{};
    gtk_color_chooser_get_rgba(GTK_COLOR_CHOOSER(btn), &c);
    return GdkRgbaToRgbHex(c);
}
G_GNUC_END_IGNORE_DEPRECATIONS

void SyncLinuxAppearanceVisibility(SetupUiState* st) {
    if (!st) return;
    const auto style = st->cfg.ui.appearance_style;
    const bool show_theme =
        (style == zzhuyin::AppearanceStyle::ZZhuyin || style == zzhuyin::AppearanceStyle::YahooKeyKey);
    const bool show_custom = (style == zzhuyin::AppearanceStyle::Custom);
    if (st->theme_mode_row) gtk_widget_set_visible(st->theme_mode_row, show_theme ? TRUE : FALSE);
    if (st->cand_font_row) gtk_widget_set_visible(st->cand_font_row, TRUE);
    if (st->custom_colors_row) gtk_widget_set_visible(st->custom_colors_row, show_custom ? TRUE : FALSE);
    if (st->reset_custom_btn) gtk_widget_set_visible(st->reset_custom_btn, show_custom ? TRUE : FALSE);
}

void SyncUiFromConfig(SetupUiState* st) {
    if (!st) return;
    st->syncing = true;

    gtk_drop_down_set_selected(st->default_mode_dd, st->cfg.engine.default_native_mode ? 0 : 1);
    gtk_drop_down_set_selected(
        st->orientation_dd,
        st->cfg.engine.orientation == CandidateOrientation::Vertical ? 0 : 1);
    gtk_check_button_set_active(st->assoc_cb, st->cfg.engine.prompt_associate_phrase ? TRUE : FALSE);
    if (st->assoc_page_key_dd) {
        const guint key_idx = static_cast<guint>(std::clamp(static_cast<int>(st->cfg.engine.associate_page_key), 0, 2));
        gtk_drop_down_set_selected(st->assoc_page_key_dd, key_idx);
    }
    if (st->assoc_page_key_row) {
        gtk_widget_set_visible(st->assoc_page_key_row, st->cfg.engine.prompt_associate_phrase ? TRUE : FALSE);
    }
    gtk_check_button_set_active(st->simplified_cb, st->cfg.engine.output_simplified ? TRUE : FALSE);
    gtk_check_button_set_active(st->ignore_caps_cb, st->cfg.engine.ignore_capslock ? TRUE : FALSE);
    gtk_label_set_text(st->charset_summary_lbl, FormatCharsetSummary(st->cfg.engine.charset_filter).c_str());

    if (st->cand_font_dd) {
        guint fam_idx = 0;
        if (!st->cfg.ui.font_family.empty()) {
            bool found = false;
            for (size_t i = 1; i < st->cand_font_values.size(); ++i) {
                if (st->cand_font_values[i] == st->cfg.ui.font_family) {
                    fam_idx = static_cast<guint>(i);
                    found = true;
                    break;
                }
            }
            if (!found) {
                GListModel* model = gtk_drop_down_get_model(st->cand_font_dd);
                if (GTK_IS_STRING_LIST(model)) {
                    gtk_string_list_append(GTK_STRING_LIST(model), st->cfg.ui.font_family.c_str());
                    st->cand_font_values.push_back(st->cfg.ui.font_family);
                    fam_idx = static_cast<guint>(st->cand_font_values.size() - 1);
                }
            }
        }
        gtk_drop_down_set_selected(st->cand_font_dd, fam_idx);
    }
    if (st->appearance_style_dd) {
        gtk_drop_down_set_selected(
            st->appearance_style_dd,
            static_cast<guint>(std::clamp(static_cast<int>(st->cfg.ui.appearance_style), 0, 3)));
    }
    if (st->theme_mode_dd) {
        gtk_drop_down_set_selected(
            st->theme_mode_dd,
            static_cast<guint>(std::clamp(static_cast<int>(st->cfg.ui.theme_mode), 0, 2)));
    }
    SetColorBtnRgb(st->custom_text_color_btn, st->cfg.ui.custom_text_rgb);
    SetColorBtnRgb(st->custom_bg_color_btn, st->cfg.ui.custom_bg_rgb);
    SetColorBtnRgb(st->custom_sel_bg_color_btn, st->cfg.ui.custom_sel_bg_rgb);
    SyncLinuxAppearanceVisibility(st);
    if (st->cand_preview_area) {
        gtk_widget_queue_draw(GTK_WIDGET(st->cand_preview_area));
    }

    gtk_check_button_set_active(st->lshift_cb, st->cfg.engine.left_shift_toggle_mode ? TRUE : FALSE);
    gtk_check_button_set_active(st->rshift_cb, st->cfg.engine.right_shift_toggle_mode ? TRUE : FALSE);
    gtk_check_button_set_active(st->punc_cb, st->cfg.engine.enable_punctuation_input ? TRUE : FALSE);
    gtk_check_button_set_active(st->beep_cb, st->cfg.engine.enable_warning_beep ? TRUE : FALSE);

    gtk_drop_down_set_selected(st->layout_dd, LayoutToIndex(st->cfg.engine.layout));
    if (st->preview_area) {
        gtk_widget_queue_draw(GTK_WIDGET(st->preview_area));
    }

    st->syncing = false;
}

void ReadConfigFromUi(SetupUiState* st) {
    if (!st || st->syncing) return;

    st->cfg.engine.default_native_mode = (gtk_drop_down_get_selected(st->default_mode_dd) == 0);
    st->cfg.engine.orientation = (gtk_drop_down_get_selected(st->orientation_dd) == 0)
        ? CandidateOrientation::Vertical
        : CandidateOrientation::Horizontal;
    st->cfg.engine.prompt_associate_phrase = gtk_check_button_get_active(st->assoc_cb) != FALSE;
    if (st->assoc_page_key_dd) {
        const guint key_idx = gtk_drop_down_get_selected(st->assoc_page_key_dd);
        st->cfg.engine.associate_page_key = static_cast<zzhuyin::AssociatePageKey>(
            std::min<guint>(key_idx, 2));
    }
    if (st->assoc_page_key_row) {
        gtk_widget_set_visible(st->assoc_page_key_row, st->cfg.engine.prompt_associate_phrase ? TRUE : FALSE);
    }
    st->cfg.engine.output_simplified = gtk_check_button_get_active(st->simplified_cb) != FALSE;
    st->cfg.engine.ignore_capslock = gtk_check_button_get_active(st->ignore_caps_cb) != FALSE;

    st->cfg.engine.left_shift_toggle_mode = gtk_check_button_get_active(st->lshift_cb) != FALSE;
    st->cfg.engine.right_shift_toggle_mode = gtk_check_button_get_active(st->rshift_cb) != FALSE;
    st->cfg.engine.enable_punctuation_input = gtk_check_button_get_active(st->punc_cb) != FALSE;
    st->cfg.engine.enable_warning_beep = gtk_check_button_get_active(st->beep_cb) != FALSE;

    st->cfg.engine.layout = IndexToLayout(gtk_drop_down_get_selected(st->layout_dd));

    if (st->cand_font_dd) {
        const guint fam_idx = gtk_drop_down_get_selected(st->cand_font_dd);
        if (fam_idx < st->cand_font_values.size()) {
            st->cfg.ui.font_family = st->cand_font_values[fam_idx];
        } else {
            st->cfg.ui.font_family.clear();
        }
    }
    if (st->appearance_style_dd) {
        st->cfg.ui.appearance_style = static_cast<zzhuyin::AppearanceStyle>(
            std::min<guint>(gtk_drop_down_get_selected(st->appearance_style_dd), 3));
    }
    if (st->theme_mode_dd) {
        st->cfg.ui.theme_mode = static_cast<zzhuyin::ThemeMode>(
            std::min<guint>(gtk_drop_down_get_selected(st->theme_mode_dd), 2));
        st->cfg.ui.dark_theme = (st->cfg.ui.theme_mode == zzhuyin::ThemeMode::Dark);
    }
    st->cfg.ui.custom_text_rgb   = GetColorBtnRgb(st->custom_text_color_btn, zzhuyin::UiConfig::kDefaultCustomTextRgb);
    st->cfg.ui.custom_bg_rgb     = GetColorBtnRgb(st->custom_bg_color_btn, zzhuyin::UiConfig::kDefaultCustomBgRgb);
    st->cfg.ui.custom_sel_bg_rgb = GetColorBtnRgb(st->custom_sel_bg_color_btn, zzhuyin::UiConfig::kDefaultCustomSelBgRgb);
    SyncLinuxAppearanceVisibility(st);
}

void OnWidgetChanged(GtkWidget* widget, gpointer user_data) {
    (void)widget;
    SetupUiState* st = static_cast<SetupUiState*>(user_data);
    ReadConfigFromUi(st);
    if (st && st->preview_area) {
        gtk_widget_queue_draw(GTK_WIDGET(st->preview_area));
    }
}

void OnDropDownChanged(GObject* object, GParamSpec* pspec, gpointer user_data) {
    (void)object;
    (void)pspec;
    SetupUiState* st = static_cast<SetupUiState*>(user_data);
    ReadConfigFromUi(st);
    if (st && st->preview_area) {
        gtk_widget_queue_draw(GTK_WIDGET(st->preview_area));
    }
    if (st && st->cand_preview_area) {
        gtk_widget_queue_draw(GTK_WIDGET(st->cand_preview_area));
    }
}

void OnCandColorChanged(GtkColorButton* btn, gpointer user_data) {
    (void)btn;
    SetupUiState* st = static_cast<SetupUiState*>(user_data);
    ReadConfigFromUi(st);
    if (st && st->cand_preview_area) {
        gtk_widget_queue_draw(GTK_WIDGET(st->cand_preview_area));
    }
}

void OnResetCustomAppearance(GtkButton* btn, gpointer user_data) {
    (void)btn;
    SetupUiState* st = static_cast<SetupUiState*>(user_data);
    if (!st) return;
    st->cfg.ui.ResetCandidateAppearance();
    SyncUiFromConfig(st);
}

void RoundedRect(cairo_t* cr, double x, double y, double w, double h, double r);
bool IsDarkThemeWidget(GtkWidget* widget);

void DrawCandidatePreview(GtkDrawingArea* area,
                          cairo_t* cr,
                          int width,
                          int height,
                          gpointer user_data) {
    SetupUiState* st = static_cast<SetupUiState*>(user_data);
    bool is_dark = IsDarkThemeWidget(GTK_WIDGET(area));
    if (st) {
        if (st->cfg.ui.theme_mode == zzhuyin::ThemeMode::Dark) is_dark = true;
        else if (st->cfg.ui.theme_mode == zzhuyin::ThemeMode::Light) is_dark = false;
    }

    const double card_w = std::min(static_cast<double>(width), 230.0);
    PangoLayout* pango = pango_cairo_create_layout(cr);
    const std::string font_desc_str =
        (st && !st->cfg.ui.font_family.empty()) ? (st->cfg.ui.font_family + " 11") : "Sans 11";
    PangoFontDescription* item_font = pango_font_description_from_string(font_desc_str.c_str());

    const zzhuyin::UiConfig ui = st ? st->cfg.ui : zzhuyin::UiConfig{};
    const auto rc_colors = zzhuyin::ResolveCandidateColors(ui, is_dark);

    const double cy = 2.0;
    const double ch = std::max(40.0, height - 4.0);
    RoundedRect(cr, 0.5, cy + 0.5, card_w - 1.0, ch - 1.0, 6.0);
    cairo_set_source_rgb(
        cr,
        ((rc_colors.bg_rgb >> 16) & 0xFFu) / 255.0,
        ((rc_colors.bg_rgb >> 8) & 0xFFu) / 255.0,
        (rc_colors.bg_rgb & 0xFFu) / 255.0);
    cairo_fill_preserve(cr);
    cairo_set_source_rgb(
        cr,
        ((rc_colors.border_rgb >> 16) & 0xFFu) / 255.0,
        ((rc_colors.border_rgb >> 8) & 0xFFu) / 255.0,
        (rc_colors.border_rgb & 0xFFu) / 255.0);
    cairo_set_line_width(cr, 1.0);
    cairo_stroke(cr);

    const char* samples[] = {"1. 繁", "2. 體", "3. 简", "4. 体"};
    const double pad = 6.0;
    const double cell_w = (card_w - pad * 2.0) * 0.5;
    const double cell_h = (ch - pad * 2.0) * 0.5;
    pango_layout_set_font_description(pango, item_font);
    for (int i = 0; i < 4; ++i) {
        const double cx = pad + (i % 2) * cell_w;
        const double ry = cy + pad + (i / 2) * cell_h;
        if (i == 0) {
            RoundedRect(cr, cx, ry, cell_w - 2.0, cell_h - 2.0, 4.0);
            cairo_set_source_rgb(
                cr,
                ((rc_colors.sel_bg_rgb >> 16) & 0xFFu) / 255.0,
                ((rc_colors.sel_bg_rgb >> 8) & 0xFFu) / 255.0,
                (rc_colors.sel_bg_rgb & 0xFFu) / 255.0);
            cairo_fill(cr);
            cairo_set_source_rgb(
                cr,
                ((rc_colors.sel_text_rgb >> 16) & 0xFFu) / 255.0,
                ((rc_colors.sel_text_rgb >> 8) & 0xFFu) / 255.0,
                (rc_colors.sel_text_rgb & 0xFFu) / 255.0);
        } else {
            cairo_set_source_rgb(
                cr,
                ((rc_colors.text_rgb >> 16) & 0xFFu) / 255.0,
                ((rc_colors.text_rgb >> 8) & 0xFFu) / 255.0,
                (rc_colors.text_rgb & 0xFFu) / 255.0);
        }
        pango_layout_set_text(pango, samples[i], -1);
        int tw = 0, th = 0;
        pango_layout_get_pixel_size(pango, &tw, &th);
        cairo_move_to(cr, cx + 5.0, ry + std::max(0.0, (cell_h - th) * 0.5));
        pango_cairo_show_layout(cr, pango);
    }

    pango_font_description_free(item_font);
    g_object_unref(pango);
}

void RoundedRect(cairo_t* cr, double x, double y, double w, double h, double r) {
    constexpr double kPi = 3.14159265358979323846;
    cairo_new_sub_path(cr);
    cairo_arc(cr, x + w - r, y + r, r, -kPi / 2.0, 0.0);
    cairo_arc(cr, x + w - r, y + h - r, r, 0.0, kPi / 2.0);
    cairo_arc(cr, x + r, y + h - r, r, kPi / 2.0, kPi);
    cairo_arc(cr, x + r, y + r, r, kPi, 3.0 * kPi / 2.0);
    cairo_close_path(cr);
}

bool IsDarkThemeWidget(GtkWidget* widget) {
    GdkRGBA fg{};
    G_GNUC_BEGIN_IGNORE_DEPRECATIONS
    GtkStyleContext* ctx = gtk_widget_get_style_context(widget);
    gtk_style_context_get_color(ctx, &fg);
    G_GNUC_END_IGNORE_DEPRECATIONS
    return (fg.red + fg.green + fg.blue) > 1.5;
}

void DrawKeyboardPreview(GtkDrawingArea* area,
                         cairo_t* cr,
                         int width,
                         int height,
                         gpointer user_data) {
    SetupUiState* st = static_cast<SetupUiState*>(user_data);
    const KeyboardLayout layout = st ? st->cfg.engine.layout : KeyboardLayout::Standard;
    const bool dark = IsDarkThemeWidget(GTK_WIDGET(area));

    const double bg_r = dark ? 0.14 : 0.95;
    const double bg_g = dark ? 0.14 : 0.95;
    const double bg_b = dark ? 0.14 : 0.95;

    const double key_r = dark ? 0.22 : 1.00;
    const double key_g = dark ? 0.22 : 1.00;
    const double key_b = dark ? 0.22 : 1.00;

    const double mut_r = dark ? 0.18 : 0.92;
    const double mut_g = dark ? 0.18 : 0.92;
    const double mut_b = dark ? 0.18 : 0.92;

    const double brd_r = dark ? 0.35 : 0.72;
    const double brd_g = dark ? 0.35 : 0.72;
    const double brd_b = dark ? 0.35 : 0.72;

    const double en_r = dark ? 0.65 : 0.43;
    const double en_g = dark ? 0.65 : 0.43;
    const double en_b = dark ? 0.65 : 0.43;

    const double bpm_r = dark ? 0.37 : 0.06;
    const double bpm_g = dark ? 0.92 : 0.46;
    const double bpm_b = dark ? 0.83 : 0.43;

    const double tone_r = dark ? 0.98 : 0.76;
    const double tone_g = dark ? 0.75 : 0.25;
    const double tone_b = dark ? 0.14 : 0.05;

    RoundedRect(cr, 0.5, 0.5, width - 1.0, height - 1.0, 6.0);
    cairo_set_source_rgb(cr, bg_r, bg_g, bg_b);
    cairo_fill_preserve(cr);
    cairo_set_source_rgb(cr, brd_r, brd_g, brd_b);
    cairo_set_line_width(cr, 1.0);
    cairo_stroke(cr);

    const auto rows = BuildKeyboardPreviewRows(layout);
    constexpr double kPad = 8.0;
    constexpr double kGap = 3.0;
    const double avail_w = width - kPad * 2.0;
    const double avail_h = height - kPad * 2.0;
    const double row_h = std::floor((avail_h - kGap * 4.0) / 5.0);

    PangoLayout* pango = pango_cairo_create_layout(cr);
    PangoFontDescription* en_font = pango_font_description_from_string("Sans 7.5");
    PangoFontDescription* bpm_font = pango_font_description_from_string("Sans Bold 9");
    PangoFontDescription* tone_font = pango_font_description_from_string("Sans Bold 7.5");

    for (size_t r = 0; r < rows.size(); ++r) {
        const auto& row = rows[r];
        double total_units = 0.0;
        for (const auto& k : row) {
            total_units += k.width_units;
        }
        const double total_gap = kGap * static_cast<double>(row.size() - 1);
        const double unit_w = (avail_w - total_gap) / total_units;
        const double y = kPad + static_cast<double>(r) * (row_h + kGap);
        double x = kPad;

        for (const auto& k : row) {
            const double kw = k.width_units * unit_w;
            const bool mapped = !k.bopomofo_utf8.empty();

            RoundedRect(cr, x, y, kw, row_h, 4.0);
            if (mapped) {
                cairo_set_source_rgb(cr, key_r, key_g, key_b);
            } else {
                cairo_set_source_rgb(cr, mut_r, mut_g, mut_b);
            }
            cairo_fill_preserve(cr);
            cairo_set_source_rgb(cr, brd_r, brd_g, brd_b);
            cairo_set_line_width(cr, 0.8);
            cairo_stroke(cr);

            pango_layout_set_font_description(pango, en_font);
            pango_layout_set_text(pango, k.key_label.c_str(), -1);
            cairo_set_source_rgb(cr, en_r, en_g, en_b);
            cairo_move_to(cr, x + 3.5, y + 2.0);
            pango_cairo_show_layout(cr, pango);

            if (mapped) {
                pango_layout_set_font_description(
                    pango,
                    (k.is_tone && k.bopomofo_utf8.size() > 3) ? tone_font : bpm_font);
                pango_layout_set_text(pango, k.bopomofo_utf8.c_str(), -1);
                int tw = 0;
                int th = 0;
                pango_layout_get_pixel_size(pango, &tw, &th);
                if (k.is_tone) {
                    cairo_set_source_rgb(cr, tone_r, tone_g, tone_b);
                } else {
                    cairo_set_source_rgb(cr, bpm_r, bpm_g, bpm_b);
                }
                cairo_move_to(
                    cr,
                    std::max(x + 2.0, x + kw - tw - 3.5),
                    std::max(y + 8.0, y + row_h - th - 2.0));
                pango_cairo_show_layout(cr, pango);
            }

            x += kw + kGap;
        }
    }

    pango_font_description_free(en_font);
    pango_font_description_free(bpm_font);
    pango_font_description_free(tone_font);
    g_object_unref(pango);
}

struct CharsetDialogData {
    SetupUiState* st = nullptr;
    GtkWindow* dlg = nullptr;
    GtkCheckButton* big5_cb = nullptr;
    GtkCheckButton* ext_a_cb = nullptr;
    GtkCheckButton* ext_b_cb = nullptr;
    GtkCheckButton* hkscs_cb = nullptr;
    GtkCheckButton* cns_cb = nullptr;
};

void OnCharsetBig5Toggled(GtkCheckButton* btn, gpointer user_data) {
    CharsetDialogData* d = static_cast<CharsetDialogData*>(user_data);
    const gboolean big5 = gtk_check_button_get_active(btn);
    const gboolean sensitive = !big5;
    gtk_widget_set_sensitive(GTK_WIDGET(d->ext_a_cb), sensitive);
    gtk_widget_set_sensitive(GTK_WIDGET(d->ext_b_cb), sensitive);
    gtk_widget_set_sensitive(GTK_WIDGET(d->hkscs_cb), sensitive);
    gtk_widget_set_sensitive(GTK_WIDGET(d->cns_cb), sensitive);
}

void OnCharsetOk(GtkButton* btn, gpointer user_data) {
    (void)btn;
    CharsetDialogData* d = static_cast<CharsetDialogData*>(user_data);
    CharsetFilterConfig& cf = d->st->cfg.engine.charset_filter;
    cf.output_big5_only = gtk_check_button_get_active(d->big5_cb) != FALSE;
    cf.include_ext_a = gtk_check_button_get_active(d->ext_a_cb) != FALSE;
    cf.include_ext_b = gtk_check_button_get_active(d->ext_b_cb) != FALSE;
    cf.include_hkscs = gtk_check_button_get_active(d->hkscs_cb) != FALSE;
    cf.allow_cns = gtk_check_button_get_active(d->cns_cb) != FALSE;
    gtk_label_set_text(d->st->charset_summary_lbl, FormatCharsetSummary(cf).c_str());
    gtk_window_close(d->dlg);
}

void OnCharsetCancel(GtkButton* btn, gpointer user_data) {
    (void)btn;
    CharsetDialogData* d = static_cast<CharsetDialogData*>(user_data);
    gtk_window_close(d->dlg);
}

void OnOpenCharsetDialog(GtkButton* btn, gpointer user_data) {
    (void)btn;
    SetupUiState* st = static_cast<SetupUiState*>(user_data);

    GtkWindow* dlg = GTK_WINDOW(gtk_window_new());
    gtk_window_set_title(dlg, "字元集設定");
    gtk_window_set_transient_for(dlg, st->window);
    gtk_window_set_modal(dlg, TRUE);
    gtk_window_set_resizable(dlg, FALSE);

    GtkBox* root = GTK_BOX(gtk_box_new(GTK_ORIENTATION_VERTICAL, 10));
    gtk_widget_set_margin_top(GTK_WIDGET(root), 16);
    gtk_widget_set_margin_bottom(GTK_WIDGET(root), 16);
    gtk_widget_set_margin_start(GTK_WIDGET(root), 16);
    gtk_widget_set_margin_end(GTK_WIDGET(root), 16);
    gtk_window_set_child(dlg, GTK_WIDGET(root));

    CharsetDialogData* data = new CharsetDialogData{};
    data->st = st;
    data->dlg = dlg;
    data->big5_cb = GTK_CHECK_BUTTON(gtk_check_button_new_with_label("僅輸出 BIG5 常見繁體字"));
    data->ext_a_cb = GTK_CHECK_BUTTON(gtk_check_button_new_with_label("包含 Unicode CJK Ext-A 罕用字"));
    data->ext_b_cb = GTK_CHECK_BUTTON(gtk_check_button_new_with_label("包含 Unicode CJK Ext-B 超大字集"));
    data->hkscs_cb = GTK_CHECK_BUTTON(gtk_check_button_new_with_label("包含香港增補字集 (HKSCS)"));
    data->cns_cb = GTK_CHECK_BUTTON(gtk_check_button_new_with_label("允許台灣標準字元集 (CNS11643)"));

    const CharsetFilterConfig& cf = st->cfg.engine.charset_filter;
    gtk_check_button_set_active(data->big5_cb, cf.output_big5_only ? TRUE : FALSE);
    gtk_check_button_set_active(data->ext_a_cb, cf.include_ext_a ? TRUE : FALSE);
    gtk_check_button_set_active(data->ext_b_cb, cf.include_ext_b ? TRUE : FALSE);
    gtk_check_button_set_active(data->hkscs_cb, cf.include_hkscs ? TRUE : FALSE);
    gtk_check_button_set_active(data->cns_cb, cf.allow_cns ? TRUE : FALSE);
    OnCharsetBig5Toggled(data->big5_cb, data);

    g_signal_connect(data->big5_cb, "toggled", G_CALLBACK(OnCharsetBig5Toggled), data);

    gtk_box_append(root, GTK_WIDGET(data->big5_cb));
    gtk_box_append(root, GTK_WIDGET(data->ext_a_cb));
    gtk_box_append(root, GTK_WIDGET(data->ext_b_cb));
    gtk_box_append(root, GTK_WIDGET(data->hkscs_cb));
    gtk_box_append(root, GTK_WIDGET(data->cns_cb));

    GtkBox* btn_row = GTK_BOX(gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8));
    gtk_widget_set_halign(GTK_WIDGET(btn_row), GTK_ALIGN_END);
    gtk_widget_set_margin_top(GTK_WIDGET(btn_row), 8);

    GtkButton* cancel_btn = GTK_BUTTON(gtk_button_new_with_label("取消"));
    GtkButton* ok_btn = GTK_BUTTON(gtk_button_new_with_label("確定"));
    gtk_widget_add_css_class(GTK_WIDGET(ok_btn), "suggested-action");
    g_signal_connect(cancel_btn, "clicked", G_CALLBACK(OnCharsetCancel), data);
    g_signal_connect(ok_btn, "clicked", G_CALLBACK(OnCharsetOk), data);
    gtk_box_append(btn_row, GTK_WIDGET(cancel_btn));
    gtk_box_append(btn_row, GTK_WIDGET(ok_btn));
    gtk_box_append(root, GTK_WIDGET(btn_row));

    g_object_set_data_full(
        G_OBJECT(dlg),
        "zzhuyin-charset-data",
        data,
        [](gpointer p) { delete static_cast<CharsetDialogData*>(p); });

    gtk_window_present(dlg);
}

void OnRestoreDefaults(GtkButton* btn, gpointer user_data) {
    (void)btn;
    SetupUiState* st = static_cast<SetupUiState*>(user_data);
    st->cfg = PersistedConfig{};
    SyncUiFromConfig(st);
}

void ShowInfoMessage(GtkWindow* parent, const char* title, const char* body) {
    GtkWindow* dlg = GTK_WINDOW(gtk_window_new());
    gtk_window_set_title(dlg, title);
    gtk_window_set_transient_for(dlg, parent);
    gtk_window_set_modal(dlg, TRUE);
    gtk_window_set_resizable(dlg, FALSE);

    GtkBox* box = GTK_BOX(gtk_box_new(GTK_ORIENTATION_VERTICAL, 12));
    gtk_widget_set_margin_top(GTK_WIDGET(box), 16);
    gtk_widget_set_margin_bottom(GTK_WIDGET(box), 16);
    gtk_widget_set_margin_start(GTK_WIDGET(box), 16);
    gtk_widget_set_margin_end(GTK_WIDGET(box), 16);

    GtkLabel* lbl = GTK_LABEL(gtk_label_new(body));
    gtk_label_set_wrap(lbl, TRUE);
    gtk_box_append(box, GTK_WIDGET(lbl));

    GtkButton* ok = GTK_BUTTON(gtk_button_new_with_label("確定"));
    gtk_widget_set_halign(GTK_WIDGET(ok), GTK_ALIGN_END);
    g_signal_connect_swapped(ok, "clicked", G_CALLBACK(gtk_window_close), dlg);
    gtk_box_append(box, GTK_WIDGET(ok));

    gtk_window_set_child(dlg, GTK_WIDGET(box));
    gtk_window_present(dlg);
}

G_GNUC_BEGIN_IGNORE_DEPRECATIONS
struct FileDialogContext {
    SetupUiState* st = nullptr;
    GtkFileChooserNative* chooser = nullptr;
    bool is_export = false;
};

void OnFileChooserResponse(GtkNativeDialog* dialog, gint response_id, gpointer user_data) {
    FileDialogContext* ctx = static_cast<FileDialogContext*>(user_data);
    if (response_id == GTK_RESPONSE_ACCEPT) {
        GFile* file = gtk_file_chooser_get_file(GTK_FILE_CHOOSER(dialog));
        if (file) {
            char* raw_path = g_file_get_path(file);
            if (raw_path) {
                const std::filesystem::path p(raw_path);
                if (ctx->is_export) {
                    ReadConfigFromUi(ctx->st);
                    if (ConfigSerializer::ExportYamlFile(ctx->st->cfg, p)) {
                        ShowInfoMessage(ctx->st->window, "匯出成功", "已匯出 YAML 設定檔。");
                    } else {
                        ShowInfoMessage(ctx->st->window, "匯出失敗", "無法寫入指定的 YAML 檔案。");
                    }
                } else {
                    PersistedConfig imported{};
                    if (ConfigSerializer::ImportYamlFile(p, imported)) {
                        ctx->st->cfg = imported;
                        SyncUiFromConfig(ctx->st);
                        ShowInfoMessage(
                            ctx->st->window,
                            "匯入成功",
                            "已載入 YAML 設定檔，請點選「確定」或「套用」儲存並生效。");
                    } else {
                        ShowInfoMessage(ctx->st->window, "匯入失敗", "YAML 檔案格式無效或無法讀取。");
                    }
                }
                g_free(raw_path);
            }
            g_object_unref(file);
        }
    }
    gtk_native_dialog_destroy(dialog);
    g_object_unref(ctx->chooser);
    delete ctx;
}

void OpenYamlDialog(SetupUiState* st, bool is_export) {
    GtkFileChooserNative* chooser = gtk_file_chooser_native_new(
        is_export ? "匯出 Z注音 設定檔" : "匯入 Z注音 設定檔",
        st->window,
        is_export ? GTK_FILE_CHOOSER_ACTION_SAVE : GTK_FILE_CHOOSER_ACTION_OPEN,
        is_export ? "匯出" : "匯入",
        "取消");

    GtkFileFilter* filter = gtk_file_filter_new();
    gtk_file_filter_set_name(filter, "YAML 設定檔 (*.yaml, *.yml)");
    gtk_file_filter_add_pattern(filter, "*.yaml");
    gtk_file_filter_add_pattern(filter, "*.yml");
    gtk_file_chooser_add_filter(GTK_FILE_CHOOSER(chooser), filter);
    g_object_unref(filter);

    if (is_export) {
        gtk_file_chooser_set_current_name(GTK_FILE_CHOOSER(chooser), "zzhuyin-config.yaml");
    }

    FileDialogContext* ctx = new FileDialogContext{st, chooser, is_export};
    g_signal_connect(chooser, "response", G_CALLBACK(OnFileChooserResponse), ctx);
    gtk_native_dialog_show(GTK_NATIVE_DIALOG(chooser));
}
G_GNUC_END_IGNORE_DEPRECATIONS

void OnExportYaml(GtkButton* btn, gpointer user_data) {
    (void)btn;
    OpenYamlDialog(static_cast<SetupUiState*>(user_data), true);
}

void OnImportYaml(GtkButton* btn, gpointer user_data) {
    (void)btn;
    OpenYamlDialog(static_cast<SetupUiState*>(user_data), false);
}

void OnOpenUserDataDir(GtkButton* btn, gpointer user_data) {
    (void)btn;
    SetupUiState* st = static_cast<SetupUiState*>(user_data);
    const auto dir = ResolveUserDataDir(CurrentLinuxEnv());
    if (dir.empty()) {
        return;
    }

    std::error_code ec;
    std::filesystem::create_directories(dir, ec);

    GError* err = nullptr;
    char* uri = g_filename_to_uri(dir.c_str(), nullptr, &err);
    if (uri) {
        g_app_info_launch_default_for_uri(uri, nullptr, &err);
        g_free(uri);
    }
    if (err) {
        ShowInfoMessage(st->window, "使用者字庫資料夾", dir.c_str());
        g_error_free(err);
    }
}

void OnApplyClicked(GtkButton* btn, gpointer user_data) {
    (void)btn;
    SetupUiState* st = static_cast<SetupUiState*>(user_data);
    ReadConfigFromUi(st);
    if (!SaveDefaultConfig(st->cfg)) {
        ShowInfoMessage(st->window, "儲存失敗", "無法寫入 ~/.config/zzhuyin/config.yaml。");
    }
}

void OnOkClicked(GtkButton* btn, gpointer user_data) {
    (void)btn;
    SetupUiState* st = static_cast<SetupUiState*>(user_data);
    ReadConfigFromUi(st);
    if (SaveDefaultConfig(st->cfg)) {
        gtk_window_close(st->window);
    } else {
        ShowInfoMessage(st->window, "儲存失敗", "無法寫入 ~/.config/zzhuyin/config.yaml。");
    }
}

void OnCancelClicked(GtkButton* btn, gpointer user_data) {
    (void)btn;
    SetupUiState* st = static_cast<SetupUiState*>(user_data);
    gtk_window_close(st->window);
}

struct UpdateCheckIdleContext {
    SetupUiState* st = nullptr;
    std::shared_ptr<std::atomic<bool>> alive;
    zzhuyin::linux_ibus::LinuxUpdateCheckResult result{};
};

gboolean OnUpdateCheckCompletedIdle(gpointer user_data) {
    std::unique_ptr<UpdateCheckIdleContext> ctx(static_cast<UpdateCheckIdleContext*>(user_data));
    if (!ctx || !ctx->alive || !ctx->alive->load() || !ctx->st) {
        return G_SOURCE_REMOVE;
    }

    SetupUiState* st = ctx->st;
    st->checking_update = false;
    if (st->check_update_btn) {
        gtk_widget_set_sensitive(GTK_WIDGET(st->check_update_btn), TRUE);
    }

    const auto& res = ctx->result;
    if (res.status == zzhuyin::linux_ibus::LinuxUpdateCheckStatus::UpdateAvailable) {
        const std::string latest_disp = zzhuyin::FormatDisplayVersion(res.latest_version);
        const std::string msg = "發現新版本：" + latest_disp + "，已開啟更新頁面";
        if (st->update_status_lbl) {
            gtk_label_set_text(st->update_status_lbl, msg.c_str());
        }
        zzhuyin::linux_ibus::OpenReleasePageInBrowser(res.release_url);
    } else if (res.status == zzhuyin::linux_ibus::LinuxUpdateCheckStatus::UpToDate) {
        const std::string cur_disp = zzhuyin::FormatDisplayVersion(res.current_version);
        const std::string status = "目前已是最新版本 (" + cur_disp + ")";
        if (st->update_status_lbl) {
            gtk_label_set_text(st->update_status_lbl, status.c_str());
        }
        ShowInfoMessage(st->window, "Z注音 檢查更新", (status + "。").c_str());
    } else {
        if (st->update_status_lbl) {
            gtk_label_set_text(st->update_status_lbl, "檢查更新失敗，請稍後再試");
        }
        ShowInfoMessage(st->window, "Z注音 檢查更新", "無法檢查更新，請確認網路連線或稍後再試。");
    }
    return G_SOURCE_REMOVE;
}

void OnCheckUpdateClicked(GtkButton* btn, gpointer user_data) {
    (void)btn;
    SetupUiState* st = static_cast<SetupUiState*>(user_data);
    if (!st || st->checking_update) {
        return;
    }
    st->checking_update = true;
    if (st->check_update_btn) {
        gtk_widget_set_sensitive(GTK_WIDGET(st->check_update_btn), FALSE);
    }
    if (st->update_status_lbl) {
        gtk_label_set_text(st->update_status_lbl, "正在檢查更新...");
    }

    auto alive = st->alive;
    std::thread([st, alive]() {
        auto* ctx = new UpdateCheckIdleContext{};
        ctx->st = st;
        ctx->alive = alive;
        ctx->result = zzhuyin::linux_ibus::CheckForUpdatesSync(ZZHUYIN_VERSION_STRING);
        g_idle_add(OnUpdateCheckCompletedIdle, ctx);
    }).detach();
}

GtkWidget* MakePageBox() {
    GtkWidget* box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_widget_set_margin_top(box, 16);
    gtk_widget_set_margin_bottom(box, 16);
    gtk_widget_set_margin_start(box, 16);
    gtk_widget_set_margin_end(box, 16);
    return box;
}

GtkWidget* MakeLabeledRow(const char* label_text, GtkWidget* control) {
    GtkWidget* row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
    GtkWidget* lbl = gtk_label_new(label_text);
    gtk_widget_set_size_request(lbl, 150, -1);
    gtk_label_set_xalign(GTK_LABEL(lbl), 0.0f);
    gtk_widget_set_hexpand(control, TRUE);
    gtk_box_append(GTK_BOX(row), lbl);
    gtk_box_append(GTK_BOX(row), control);
    return row;
}

void ActivateApp(GtkApplication* app, gpointer user_data) {
    (void)user_data;

    GtkWindow* existing = gtk_application_get_active_window(app);
    if (existing) {
        gtk_window_present(existing);
        return;
    }

    SetupUiState* st = new SetupUiState{};
    st->cfg = LoadDefaultConfig();

    GtkWindow* win = GTK_WINDOW(gtk_application_window_new(app));
    st->window = win;
    gtk_window_set_title(win, "Z注音 (ZZhuyin) 設定");
    gtk_window_set_default_size(win, 580, 480);

    GtkBox* outer = GTK_BOX(gtk_box_new(GTK_ORIENTATION_VERTICAL, 10));
    gtk_widget_set_margin_top(GTK_WIDGET(outer), 10);
    gtk_widget_set_margin_bottom(GTK_WIDGET(outer), 10);
    gtk_widget_set_margin_start(GTK_WIDGET(outer), 10);
    gtk_widget_set_margin_end(GTK_WIDGET(outer), 10);
    gtk_window_set_child(win, GTK_WIDGET(outer));

    GtkNotebook* notebook = GTK_NOTEBOOK(gtk_notebook_new());
    gtk_widget_set_vexpand(GTK_WIDGET(notebook), TRUE);
    gtk_box_append(outer, GTK_WIDGET(notebook));

    // Tab 1: General
    {
        GtkWidget* page = MakePageBox();
        const char* mode_items[] = {"中文模式", "英文模式", nullptr};
        st->default_mode_dd = GTK_DROP_DOWN(gtk_drop_down_new_from_strings(mode_items));
        const char* orient_items[] = {"直排（垂直）", "橫排（水平）", nullptr};
        st->orientation_dd = GTK_DROP_DOWN(gtk_drop_down_new_from_strings(orient_items));

        st->assoc_cb = GTK_CHECK_BUTTON(gtk_check_button_new_with_label("輸入後提示相關字詞 (Shift+1~9)"));
        const char* assoc_key_items[] = {"Space", "Enter", "Tab", nullptr};
        st->assoc_page_key_dd = GTK_DROP_DOWN(gtk_drop_down_new_from_strings(assoc_key_items));
        st->assoc_page_key_row = MakeLabeledRow("相關字詞換頁鍵：", GTK_WIDGET(st->assoc_page_key_dd));
        gtk_widget_set_margin_start(st->assoc_page_key_row, 20);
        st->simplified_cb = GTK_CHECK_BUTTON(gtk_check_button_new_with_label("輸出簡體中文 (t2s)"));
        st->ignore_caps_cb = GTK_CHECK_BUTTON(gtk_check_button_new_with_label("忽略 Caps Lock 狀態（中文模式不受大寫鎖定影響）"));

        GtkBox* charset_row = GTK_BOX(gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10));
        st->charset_summary_lbl = GTK_LABEL(gtk_label_new(""));
        gtk_label_set_xalign(st->charset_summary_lbl, 0.0f);
        gtk_widget_set_hexpand(GTK_WIDGET(st->charset_summary_lbl), TRUE);
        GtkButton* charset_btn = GTK_BUTTON(gtk_button_new_with_label("字元集設定..."));
        g_signal_connect(charset_btn, "clicked", G_CALLBACK(OnOpenCharsetDialog), st);
        gtk_box_append(charset_row, GTK_WIDGET(st->charset_summary_lbl));
        gtk_box_append(charset_row, GTK_WIDGET(charset_btn));

        GtkLabel* theme_note = GTK_LABEL(gtk_label_new(
            "提示：Linux IBus 候選字窗之字級與深淺外觀由桌面 IBus 面板統一繪製；\n"
            "設定檔仍完整保留 UiConfig 欄位以支援與 Windows / macOS 雙向匯出入。"));
        gtk_label_set_xalign(theme_note, 0.0f);
        gtk_label_set_wrap(theme_note, TRUE);
        gtk_widget_add_css_class(GTK_WIDGET(theme_note), "dim-label");
        gtk_widget_set_margin_top(GTK_WIDGET(theme_note), 8);

        gtk_box_append(GTK_BOX(page), MakeLabeledRow("預設輸入模式：", GTK_WIDGET(st->default_mode_dd)));
        gtk_box_append(GTK_BOX(page), MakeLabeledRow("候選字窗方向：", GTK_WIDGET(st->orientation_dd)));
        gtk_box_append(GTK_BOX(page), GTK_WIDGET(st->assoc_cb));
        gtk_box_append(GTK_BOX(page), st->assoc_page_key_row);
        gtk_box_append(GTK_BOX(page), GTK_WIDGET(st->simplified_cb));
        gtk_box_append(GTK_BOX(page), GTK_WIDGET(st->ignore_caps_cb));
        gtk_box_append(GTK_BOX(page), GTK_WIDGET(charset_row));
        gtk_box_append(GTK_BOX(page), GTK_WIDGET(theme_note));

        g_signal_connect(st->default_mode_dd, "notify::selected", G_CALLBACK(OnDropDownChanged), st);
        g_signal_connect(st->orientation_dd, "notify::selected", G_CALLBACK(OnDropDownChanged), st);
        g_signal_connect(st->assoc_cb, "toggled", G_CALLBACK(OnWidgetChanged), st);
        g_signal_connect(st->assoc_page_key_dd, "notify::selected", G_CALLBACK(OnDropDownChanged), st);
        g_signal_connect(st->simplified_cb, "toggled", G_CALLBACK(OnWidgetChanged), st);
        g_signal_connect(st->ignore_caps_cb, "toggled", G_CALLBACK(OnWidgetChanged), st);

        gtk_notebook_append_page(notebook, page, gtk_label_new("一般"));
    }

    // Tab 1: Appearance (外觀)
    {
        GtkWidget* page = MakePageBox();

        GtkStringList* font_list = gtk_string_list_new(nullptr);
        st->cand_font_values.clear();
        st->cand_font_values.emplace_back("");
        gtk_string_list_append(font_list, "系統預設");
        {
            PangoContext* pctx = gtk_widget_get_pango_context(GTK_WIDGET(win));
            if (pctx) {
                PangoFontFamily** families = nullptr;
                int n_families = 0;
                pango_context_list_families(pctx, &families, &n_families);
                std::vector<std::string> names;
                names.reserve(static_cast<size_t>(std::max(0, n_families)));
                for (int i = 0; i < n_families; ++i) {
                    const char* nm = pango_font_family_get_name(families[i]);
                    if (nm && *nm) names.emplace_back(nm);
                }
                g_free(families);
                std::sort(names.begin(), names.end());
                names.erase(std::unique(names.begin(), names.end()), names.end());
                for (const auto& nm : names) {
                    st->cand_font_values.push_back(nm);
                    gtk_string_list_append(font_list, nm.c_str());
                }
            }
        }
        st->cand_font_dd = GTK_DROP_DOWN(gtk_drop_down_new(G_LIST_MODEL(font_list), nullptr));
        gtk_drop_down_set_enable_search(st->cand_font_dd, TRUE);
        g_signal_connect(st->cand_font_dd, "notify::selected", G_CALLBACK(OnDropDownChanged), st);
        st->cand_font_row = MakeLabeledRow("字型名稱：", GTK_WIDGET(st->cand_font_dd));
        gtk_box_append(GTK_BOX(page), st->cand_font_row);

        const char* style_items[] = {"Z注音(預設)", "Windows", "Yahoo Key Key", "自訂", nullptr};
        st->appearance_style_dd = GTK_DROP_DOWN(gtk_drop_down_new_from_strings(style_items));
        g_signal_connect(st->appearance_style_dd, "notify::selected", G_CALLBACK(OnDropDownChanged), st);
        gtk_box_append(GTK_BOX(page), MakeLabeledRow("外觀樣式：", GTK_WIDGET(st->appearance_style_dd)));

        const char* theme_items[] = {"跟隨系統 (System)", "淺色主題 (Light)", "深色主題 (Dark)", nullptr};
        st->theme_mode_dd = GTK_DROP_DOWN(gtk_drop_down_new_from_strings(theme_items));
        g_signal_connect(st->theme_mode_dd, "notify::selected", G_CALLBACK(OnDropDownChanged), st);
        st->theme_mode_row = MakeLabeledRow("外觀主題：", GTK_WIDGET(st->theme_mode_dd));
        gtk_box_append(GTK_BOX(page), st->theme_mode_row);

        G_GNUC_BEGIN_IGNORE_DEPRECATIONS
        st->custom_text_color_btn = gtk_color_button_new();
        st->custom_bg_color_btn = gtk_color_button_new();
        st->custom_sel_bg_color_btn = gtk_color_button_new();
        G_GNUC_END_IGNORE_DEPRECATIONS
        g_signal_connect(st->custom_text_color_btn, "color-set", G_CALLBACK(OnCandColorChanged), st);
        g_signal_connect(st->custom_bg_color_btn, "color-set", G_CALLBACK(OnCandColorChanged), st);
        g_signal_connect(st->custom_sel_bg_color_btn, "color-set", G_CALLBACK(OnCandColorChanged), st);

        GtkBox* colors_row = GTK_BOX(gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10));
        gtk_box_append(colors_row, gtk_label_new("文字顏色："));
        gtk_box_append(colors_row, st->custom_text_color_btn);
        GtkWidget* bg_lbl = gtk_label_new("背景顏色：");
        gtk_widget_set_margin_start(bg_lbl, 8);
        gtk_box_append(colors_row, bg_lbl);
        gtk_box_append(colors_row, st->custom_bg_color_btn);
        GtkWidget* sel_lbl = gtk_label_new("選擇顏色：");
        gtk_widget_set_margin_start(sel_lbl, 8);
        gtk_box_append(colors_row, sel_lbl);
        gtk_box_append(colors_row, st->custom_sel_bg_color_btn);
        st->custom_colors_row = GTK_WIDGET(colors_row);
        gtk_box_append(GTK_BOX(page), st->custom_colors_row);

        GtkWidget* preview_lbl = gtk_label_new("即時預覽：");
        gtk_label_set_xalign(GTK_LABEL(preview_lbl), 0.0f);
        gtk_widget_set_margin_top(preview_lbl, 8);
        gtk_box_append(GTK_BOX(page), preview_lbl);

        GtkBox* preview_row = GTK_BOX(gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 16));
        st->cand_preview_area = GTK_DRAWING_AREA(gtk_drawing_area_new());
        gtk_drawing_area_set_content_width(st->cand_preview_area, 236);
        gtk_drawing_area_set_content_height(st->cand_preview_area, 96);
        gtk_drawing_area_set_draw_func(st->cand_preview_area, DrawCandidatePreview, st, nullptr);
        gtk_box_append(preview_row, GTK_WIDGET(st->cand_preview_area));

        st->reset_custom_btn = gtk_button_new_with_label("恢復預設");
        gtk_widget_set_valign(st->reset_custom_btn, GTK_ALIGN_CENTER);
        g_signal_connect(st->reset_custom_btn, "clicked", G_CALLBACK(OnResetCustomAppearance), st);
        gtk_box_append(preview_row, st->reset_custom_btn);

        gtk_box_append(GTK_BOX(page), GTK_WIDGET(preview_row));

        gtk_notebook_append_page(notebook, page, gtk_label_new("外觀"));
    }

    // Tab 2: Advanced
    {
        GtkWidget* page = MakePageBox();
        st->lshift_cb = GTK_CHECK_BUTTON(gtk_check_button_new_with_label("短按左 Shift 鍵切換中 / 英文模式"));
        st->rshift_cb = GTK_CHECK_BUTTON(gtk_check_button_new_with_label("短按右 Shift 鍵切換中 / 英文模式"));
        st->punc_cb = GTK_CHECK_BUTTON(gtk_check_button_new_with_label("啟用中文標點符號輸入與快捷鍵"));
        st->beep_cb = GTK_CHECK_BUTTON(gtk_check_button_new_with_label("輸入不合法注音組合時發出警告提示音"));

        GtkButton* reset_btn = GTK_BUTTON(gtk_button_new_with_label("還原預設值"));
        gtk_widget_set_halign(GTK_WIDGET(reset_btn), GTK_ALIGN_START);
        gtk_widget_set_margin_top(GTK_WIDGET(reset_btn), 12);
        g_signal_connect(reset_btn, "clicked", G_CALLBACK(OnRestoreDefaults), st);

        gtk_box_append(GTK_BOX(page), GTK_WIDGET(st->lshift_cb));
        gtk_box_append(GTK_BOX(page), GTK_WIDGET(st->rshift_cb));
        gtk_box_append(GTK_BOX(page), GTK_WIDGET(st->punc_cb));
        gtk_box_append(GTK_BOX(page), GTK_WIDGET(st->beep_cb));
        gtk_box_append(GTK_BOX(page), GTK_WIDGET(reset_btn));

        g_signal_connect(st->lshift_cb, "toggled", G_CALLBACK(OnWidgetChanged), st);
        g_signal_connect(st->rshift_cb, "toggled", G_CALLBACK(OnWidgetChanged), st);
        g_signal_connect(st->punc_cb, "toggled", G_CALLBACK(OnWidgetChanged), st);
        g_signal_connect(st->beep_cb, "toggled", G_CALLBACK(OnWidgetChanged), st);

        gtk_notebook_append_page(notebook, page, gtk_label_new("進階"));
    }

    // Tab 3: Keyboard
    {
        GtkWidget* page = MakePageBox();
        const char* layout_items[] = {
            "標準大千 (Standard)",
            "倚天 (ETen)",
            "IBM",
            "精業 (Gin-Yieh)",
            nullptr,
        };
        st->layout_dd = GTK_DROP_DOWN(gtk_drop_down_new_from_strings(layout_items));
        g_signal_connect(st->layout_dd, "notify::selected", G_CALLBACK(OnDropDownChanged), st);

        st->preview_area = GTK_DRAWING_AREA(gtk_drawing_area_new());
        gtk_drawing_area_set_content_width(st->preview_area, 520);
        gtk_drawing_area_set_content_height(st->preview_area, 215);
        gtk_widget_set_vexpand(GTK_WIDGET(st->preview_area), TRUE);
        gtk_drawing_area_set_draw_func(st->preview_area, DrawKeyboardPreview, st, nullptr);

        gtk_box_append(GTK_BOX(page), MakeLabeledRow("注音鍵盤配置：", GTK_WIDGET(st->layout_dd)));
        gtk_box_append(GTK_BOX(page), GTK_WIDGET(st->preview_area));

        gtk_notebook_append_page(notebook, page, gtk_label_new("鍵盤"));
    }

    // Tab 4: Profiles & Dictionary
    {
        GtkWidget* page = MakePageBox();
        GtkBox* yaml_row = GTK_BOX(gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10));
        GtkButton* export_btn = GTK_BUTTON(gtk_button_new_with_label("匯出設定檔 (.yaml)..."));
        GtkButton* import_btn = GTK_BUTTON(gtk_button_new_with_label("匯入設定檔 (.yaml)..."));
        g_signal_connect(export_btn, "clicked", G_CALLBACK(OnExportYaml), st);
        g_signal_connect(import_btn, "clicked", G_CALLBACK(OnImportYaml), st);
        gtk_box_append(yaml_row, GTK_WIDGET(export_btn));
        gtk_box_append(yaml_row, GTK_WIDGET(import_btn));

        const auto cfg_path = ResolveConfigFilePath(CurrentLinuxEnv());
        const std::string cfg_text = "設定檔位置：" + (cfg_path.empty() ? "(未知)" : cfg_path.string());
        st->cfg_path_lbl = GTK_LABEL(gtk_label_new(cfg_text.c_str()));
        gtk_label_set_xalign(st->cfg_path_lbl, 0.0f);
        gtk_label_set_wrap(st->cfg_path_lbl, TRUE);

        st->dict_status_lbl = GTK_LABEL(gtk_label_new(FormatDictionarySummary().c_str()));
        gtk_label_set_xalign(st->dict_status_lbl, 0.0f);
        gtk_label_set_wrap(st->dict_status_lbl, TRUE);

        GtkButton* open_dir_btn = GTK_BUTTON(gtk_button_new_with_label("開啟使用者字庫資料夾"));
        gtk_widget_set_halign(GTK_WIDGET(open_dir_btn), GTK_ALIGN_START);
        g_signal_connect(open_dir_btn, "clicked", G_CALLBACK(OnOpenUserDataDir), st);

        gtk_box_append(GTK_BOX(page), GTK_WIDGET(yaml_row));
        gtk_box_append(GTK_BOX(page), GTK_WIDGET(st->cfg_path_lbl));
        gtk_box_append(GTK_BOX(page), GTK_WIDGET(st->dict_status_lbl));
        gtk_box_append(GTK_BOX(page), GTK_WIDGET(open_dir_btn));

        gtk_notebook_append_page(notebook, page, gtk_label_new("設定檔與字庫"));
    }

    // Tab 5: About (關於)
    {
        GtkWidget* page = MakePageBox();

        GtkBox* header_row = GTK_BOX(gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 14));
        GtkWidget* icon = gtk_image_new_from_icon_name("zzhuyin");
        gtk_image_set_pixel_size(GTK_IMAGE(icon), 48);
        gtk_widget_set_valign(icon, GTK_ALIGN_START);
        gtk_box_append(header_row, icon);

        GtkBox* title_box = GTK_BOX(gtk_box_new(GTK_ORIENTATION_VERTICAL, 4));
        GtkLabel* title_lbl = GTK_LABEL(gtk_label_new(nullptr));
        gtk_label_set_markup(title_lbl, "<span size='x-large' weight='bold'>Z注音 (ZZhuyin)</span>");
        gtk_label_set_xalign(title_lbl, 0.0f);

        const std::string ver_text =
            "目前版本：" + zzhuyin::FormatDisplayVersion(ZZHUYIN_VERSION_STRING);
        GtkLabel* ver_lbl = GTK_LABEL(gtk_label_new(ver_text.c_str()));
        gtk_label_set_xalign(ver_lbl, 0.0f);

        GtkLabel* sub_lbl = GTK_LABEL(gtk_label_new("經典 Windows 7 風格傳統注音輸入法"));
        gtk_label_set_xalign(sub_lbl, 0.0f);

        gtk_box_append(title_box, GTK_WIDGET(title_lbl));
        gtk_box_append(title_box, GTK_WIDGET(ver_lbl));
        gtk_box_append(title_box, GTK_WIDGET(sub_lbl));
        gtk_box_append(header_row, GTK_WIDGET(title_box));
        gtk_box_append(GTK_BOX(page), GTK_WIDGET(header_row));

        gtk_box_append(GTK_BOX(page), gtk_separator_new(GTK_ORIENTATION_HORIZONTAL));

        GtkLabel* copy_hdr = GTK_LABEL(gtk_label_new(nullptr));
        gtk_label_set_markup(copy_hdr, "<b>版權宣告:</b>");
        gtk_label_set_xalign(copy_hdr, 0.0f);
        gtk_box_append(GTK_BOX(page), GTK_WIDGET(copy_hdr));

        GtkLabel* copy_lbl = GTK_LABEL(gtk_label_new(
            "Copyright © 2026 zack709 / Buglife Corporation\n"
            "授權條款：Apache License 2.0"));
        gtk_label_set_xalign(copy_lbl, 0.0f);
        gtk_box_append(GTK_BOX(page), GTK_WIDGET(copy_lbl));

        GtkLabel* lic_lbl = GTK_LABEL(gtk_label_new(
            "本軟體依 Apache License 2.0 授權條款釋出。\n"
            "您可以自由使用、修改與散佈本軟體（包含商業用途），惟須保留原版權聲明與授權聲明。"));
        gtk_label_set_xalign(lic_lbl, 0.0f);
        gtk_label_set_wrap(lic_lbl, TRUE);
        gtk_widget_add_css_class(GTK_WIDGET(lic_lbl), "dim-label");
        gtk_box_append(GTK_BOX(page), GTK_WIDGET(lic_lbl));

        gtk_box_append(GTK_BOX(page), gtk_separator_new(GTK_ORIENTATION_HORIZONTAL));

        GtkLabel* proj_hdr = GTK_LABEL(gtk_label_new(nullptr));
        gtk_label_set_markup(proj_hdr, "<b>專案資訊:</b>");
        gtk_label_set_xalign(proj_hdr, 0.0f);
        gtk_box_append(GTK_BOX(page), GTK_WIDGET(proj_hdr));

        GtkLabel* proj_lbl = GTK_LABEL(gtk_label_new(
            "專案首頁：https://github.com/BuglifeStudio/ZZhuyin\n"
            "支援平台：Windows (TSF) / macOS (IMK) / Linux (IBus)"));
        gtk_label_set_xalign(proj_lbl, 0.0f);
        gtk_box_append(GTK_BOX(page), GTK_WIDGET(proj_lbl));

        GtkBox* update_row = GTK_BOX(gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12));
        gtk_widget_set_margin_top(GTK_WIDGET(update_row), 6);
        st->check_update_btn = GTK_BUTTON(gtk_button_new_with_label("檢查更新"));
        g_signal_connect(st->check_update_btn, "clicked", G_CALLBACK(OnCheckUpdateClicked), st);

        st->update_status_lbl = GTK_LABEL(gtk_label_new(""));
        gtk_label_set_xalign(st->update_status_lbl, 0.0f);
        gtk_widget_set_hexpand(GTK_WIDGET(st->update_status_lbl), TRUE);
        gtk_widget_add_css_class(GTK_WIDGET(st->update_status_lbl), "dim-label");

        gtk_box_append(update_row, GTK_WIDGET(st->check_update_btn));
        gtk_box_append(update_row, GTK_WIDGET(st->update_status_lbl));
        gtk_box_append(GTK_BOX(page), GTK_WIDGET(update_row));

        gtk_notebook_append_page(notebook, page, gtk_label_new("關於"));
    }

    // Bottom buttons
    {
        GtkBox* btn_row = GTK_BOX(gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8));
        gtk_widget_set_halign(GTK_WIDGET(btn_row), GTK_ALIGN_END);

        GtkButton* cancel_btn = GTK_BUTTON(gtk_button_new_with_label("取消"));
        GtkButton* apply_btn = GTK_BUTTON(gtk_button_new_with_label("套用"));
        GtkButton* ok_btn = GTK_BUTTON(gtk_button_new_with_label("確定"));
        gtk_widget_add_css_class(GTK_WIDGET(ok_btn), "suggested-action");

        g_signal_connect(cancel_btn, "clicked", G_CALLBACK(OnCancelClicked), st);
        g_signal_connect(apply_btn, "clicked", G_CALLBACK(OnApplyClicked), st);
        g_signal_connect(ok_btn, "clicked", G_CALLBACK(OnOkClicked), st);

        gtk_box_append(btn_row, GTK_WIDGET(cancel_btn));
        gtk_box_append(btn_row, GTK_WIDGET(apply_btn));
        gtk_box_append(btn_row, GTK_WIDGET(ok_btn));
        gtk_box_append(outer, GTK_WIDGET(btn_row));
    }

    g_object_set_data_full(
        G_OBJECT(win),
        "zzhuyin-setup-state",
        st,
        [](gpointer p) {
            auto* s = static_cast<SetupUiState*>(p);
            if (s && s->alive) {
                s->alive->store(false);
            }
            delete s;
        });

    SyncUiFromConfig(st);
    gtk_window_present(win);
}

struct NotifyUpdateArgs {
    std::string latest_version;
    std::string release_url;
};

struct NotifyWindowCtx {
    GtkWindow* win = nullptr;
    std::string release_url;
};

void OnNotifyOpenRelease(GtkButton* btn, gpointer user_data) {
    (void)btn;
    auto* ctx = static_cast<NotifyWindowCtx*>(user_data);
    if (ctx) {
        zzhuyin::linux_ibus::OpenReleasePageInBrowser(ctx->release_url);
        if (ctx->win) {
            gtk_window_close(ctx->win);
        }
    }
}

void OnNotifyLater(GtkButton* btn, gpointer user_data) {
    (void)btn;
    auto* ctx = static_cast<NotifyWindowCtx*>(user_data);
    if (ctx && ctx->win) {
        gtk_window_close(ctx->win);
    }
}

void ActivateNotifyApp(GtkApplication* app, gpointer user_data) {
    const auto* args = static_cast<const NotifyUpdateArgs*>(user_data);
    if (!args) {
        return;
    }

    GtkWindow* win = GTK_WINDOW(gtk_application_window_new(app));
    gtk_window_set_title(win, "Z注音 更新通知");
    gtk_window_set_default_size(win, 420, 150);
    gtk_window_set_resizable(win, FALSE);

    GtkBox* outer = GTK_BOX(gtk_box_new(GTK_ORIENTATION_VERTICAL, 14));
    gtk_widget_set_margin_top(GTK_WIDGET(outer), 18);
    gtk_widget_set_margin_bottom(GTK_WIDGET(outer), 16);
    gtk_widget_set_margin_start(GTK_WIDGET(outer), 18);
    gtk_widget_set_margin_end(GTK_WIDGET(outer), 18);
    gtk_window_set_child(win, GTK_WIDGET(outer));

    const std::string msg =
        "發現 Z注音 新版本 " + zzhuyin::FormatDisplayVersion(args->latest_version) +
        "（目前版本：" + zzhuyin::FormatDisplayVersion(ZZHUYIN_VERSION_STRING) + "）。\n\n"
        "是否立即開啟 GitHub Release 頁面下載更新？";
    GtkLabel* lbl = GTK_LABEL(gtk_label_new(msg.c_str()));
    gtk_label_set_xalign(lbl, 0.0f);
    gtk_label_set_wrap(lbl, TRUE);
    gtk_box_append(outer, GTK_WIDGET(lbl));

    GtkBox* btn_row = GTK_BOX(gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8));
    gtk_widget_set_halign(GTK_WIDGET(btn_row), GTK_ALIGN_END);

    auto* ctx = new NotifyWindowCtx{win, args->release_url};
    GtkButton* later_btn = GTK_BUTTON(gtk_button_new_with_label("稍後"));
    GtkButton* open_btn = GTK_BUTTON(gtk_button_new_with_label("開啟下載頁面"));
    gtk_widget_add_css_class(GTK_WIDGET(open_btn), "suggested-action");

    g_signal_connect(later_btn, "clicked", G_CALLBACK(OnNotifyLater), ctx);
    g_signal_connect(open_btn, "clicked", G_CALLBACK(OnNotifyOpenRelease), ctx);

    gtk_box_append(btn_row, GTK_WIDGET(later_btn));
    gtk_box_append(btn_row, GTK_WIDGET(open_btn));
    gtk_box_append(outer, GTK_WIDGET(btn_row));

    g_object_set_data_full(
        G_OBJECT(win),
        "zzhuyin-notify-ctx",
        ctx,
        [](gpointer p) { delete static_cast<NotifyWindowCtx*>(p); });

    gtk_window_present(win);
}

} // namespace

int main(int argc, char* argv[]) {
    for (int i = 1; i + 2 < argc; ++i) {
        if (std::strcmp(argv[i], "--notify-update") == 0) {
            NotifyUpdateArgs notify_args{argv[i + 1], argv[i + 2]};
            GtkApplication* app = gtk_application_new(
                "com.buglife.ibus.zzhuyin.update",
                G_APPLICATION_NON_UNIQUE);
            g_signal_connect(app, "activate", G_CALLBACK(ActivateNotifyApp), &notify_args);
            const int status = g_application_run(G_APPLICATION(app), 1, argv);
            g_object_unref(app);
            return status;
        }
    }

    GtkApplication* app = gtk_application_new(
        "com.buglife.ibus.zzhuyin.setup",
        G_APPLICATION_DEFAULT_FLAGS);
    g_signal_connect(app, "activate", G_CALLBACK(ActivateApp), nullptr);
    const int status = g_application_run(G_APPLICATION(app), argc, argv);
    g_object_unref(app);
    return status;
}
