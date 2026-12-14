#pragma once

#include "core/types.h"
#include "shared/config.h"

#include <windows.h>
#include <functional>
#include <string>
#include <vector>

namespace zzhuyin::tsf {

class CandidateWindow {
public:
    CandidateWindow() = default;
    ~CandidateWindow();

    CandidateWindow(const CandidateWindow&) = delete;
    CandidateWindow& operator=(const CandidateWindow&) = delete;

    bool Create(HINSTANCE hInst, HWND owner_hwnd = nullptr);
    void Destroy();

    void SetOrientation(zzhuyin::CandidateOrientation orientation);
    void SetFontSizePt(int font_size_pt);
    void SetFontFamily(const std::string& font_family_utf8);
    void SetColors(
        uint32_t light_bg_rgb,
        uint32_t light_text_rgb,
        uint32_t dark_bg_rgb,
        uint32_t dark_text_rgb);
    void SetAppearance(
        zzhuyin::AppearanceStyle style,
        uint32_t custom_bg_rgb,
        uint32_t custom_text_rgb,
        uint32_t custom_sel_bg_rgb);
    void SetDarkTheme(bool dark);

    void Update(const CandidateView& view, const RECT& caret_rect, HWND owner_hwnd = nullptr);
    void Hide();

    void SetSelectCallback(std::function<void(size_t page_offset)> cb) {
        on_select_ = std::move(cb);
    }

private:
    static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
    LRESULT HandleMessage(UINT msg, WPARAM wParam, LPARAM lParam);

    bool EnsureWindowForOwner(HWND owner_hwnd);
    void Paint(HDC hdc);
    void RebuildFont();
    SIZE ComputeLayout();
    void PositionNearCaret(const RECT& caret_rect, SIZE win_size);
    int Scale(int px) const;
    std::wstring FormatPrefixText(size_t index) const;
    std::wstring FormatWordText(size_t index) const;
    std::wstring FormatFooterText() const;

    HINSTANCE hInst_ = nullptr;
    HWND hwnd_ = nullptr;
    HWND owner_hwnd_ = nullptr;
    HFONT font_ = nullptr;
    UINT dpi_ = 96;
    int font_size_pt_ = 12;
    std::wstring font_family_;
    uint32_t light_bg_rgb_   = zzhuyin::UiConfig::kDefaultLightBgRgb;
    uint32_t light_text_rgb_ = zzhuyin::UiConfig::kDefaultLightTextRgb;
    uint32_t dark_bg_rgb_    = zzhuyin::UiConfig::kDefaultDarkBgRgb;
    uint32_t dark_text_rgb_  = zzhuyin::UiConfig::kDefaultDarkTextRgb;
    zzhuyin::AppearanceStyle appearance_style_ = zzhuyin::AppearanceStyle::ZZhuyin;
    uint32_t custom_bg_rgb_     = zzhuyin::UiConfig::kDefaultCustomBgRgb;
    uint32_t custom_text_rgb_   = zzhuyin::UiConfig::kDefaultCustomTextRgb;
    uint32_t custom_sel_bg_rgb_ = zzhuyin::UiConfig::kDefaultCustomSelBgRgb;
    bool dark_theme_ = false;
    zzhuyin::CandidateOrientation orientation_ = zzhuyin::CandidateOrientation::Vertical;

    CandidateView view_{};
    std::vector<RECT> item_rects_;
    RECT footer_rect_{};
    int prefix_column_width_ = 0;
    int prefix_gap_ = 0;
    int hover_index_ = -1;
    bool tracking_mouse_ = false;

    std::function<void(size_t)> on_select_;
};

} // namespace zzhuyin::tsf
