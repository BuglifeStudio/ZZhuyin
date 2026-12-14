#include "tsf/candidate_wnd.h"

#include <algorithm>
#include <string>

namespace zzhuyin::tsf {

namespace {

constexpr wchar_t kCandidateWndClass[] = L"ZZhuyinCandidateWnd";
constexpr int kPadXBase      = 10;
constexpr int kPadYBase      = 6;
constexpr int kItemGapBase   = 4;
constexpr int kMinWidthBase  = 140;

std::wstring ToWide(const std::u16string& s) {
    return std::wstring(reinterpret_cast<const wchar_t*>(s.data()), s.size());
}

COLORREF RgbHexToColorRef(uint32_t rgb) {
    return RGB((rgb >> 16) & 0xFFu, (rgb >> 8) & 0xFFu, rgb & 0xFFu);
}

UINT QueryWindowDpi(HWND hwnd) {
    HMODULE user32 = GetModuleHandleW(L"user32.dll");
    if (user32) {
        using GetDpiForWindowFn = UINT(WINAPI*)(HWND);
        auto fn = reinterpret_cast<GetDpiForWindowFn>(GetProcAddress(user32, "GetDpiForWindow"));
        if (fn && hwnd) {
            const UINT dpi = fn(hwnd);
            if (dpi > 0) return dpi;
        }
    }
    return 96;
}

} // namespace

CandidateWindow::~CandidateWindow() {
    Destroy();
}

int CandidateWindow::Scale(int px) const {
    return MulDiv(px, static_cast<int>(dpi_), 96);
}

void CandidateWindow::SetOrientation(zzhuyin::CandidateOrientation orientation) {
    orientation_ = orientation;
}

void CandidateWindow::SetFontSizePt(int font_size_pt) {
    const int clamped = std::clamp(font_size_pt, 9, 28);
    if (clamped != font_size_pt_) {
        font_size_pt_ = clamped;
        if (hwnd_) {
            RebuildFont();
        }
    }
}

void CandidateWindow::SetFontFamily(const std::string& font_family_utf8) {
    std::wstring wide;
    if (!font_family_utf8.empty()) {
        const int needed = MultiByteToWideChar(
            CP_UTF8, 0, font_family_utf8.data(),
            static_cast<int>(font_family_utf8.size()), nullptr, 0);
        if (needed > 0) {
            wide.resize(static_cast<size_t>(needed));
            MultiByteToWideChar(
                CP_UTF8, 0, font_family_utf8.data(),
                static_cast<int>(font_family_utf8.size()), wide.data(), needed);
        }
    }
    if (wide != font_family_) {
        font_family_ = std::move(wide);
        if (hwnd_) {
            RebuildFont();
            if (view_.active) {
                InvalidateRect(hwnd_, nullptr, FALSE);
            }
        }
    }
}

void CandidateWindow::SetColors(
    uint32_t light_bg_rgb,
    uint32_t light_text_rgb,
    uint32_t dark_bg_rgb,
    uint32_t dark_text_rgb) {
    light_bg_rgb_   = light_bg_rgb & 0xFFFFFFu;
    light_text_rgb_ = light_text_rgb & 0xFFFFFFu;
    dark_bg_rgb_    = dark_bg_rgb & 0xFFFFFFu;
    dark_text_rgb_  = dark_text_rgb & 0xFFFFFFu;
    if (hwnd_ && view_.active) {
        InvalidateRect(hwnd_, nullptr, FALSE);
    }
}

void CandidateWindow::SetAppearance(
    zzhuyin::AppearanceStyle style,
    uint32_t custom_bg_rgb,
    uint32_t custom_text_rgb,
    uint32_t custom_sel_bg_rgb) {
    appearance_style_ = style;
    custom_bg_rgb_ = custom_bg_rgb & 0xFFFFFFu;
    custom_text_rgb_ = custom_text_rgb & 0xFFFFFFu;
    custom_sel_bg_rgb_ = custom_sel_bg_rgb & 0xFFFFFFu;
    if (hwnd_ && view_.active) {
        InvalidateRect(hwnd_, nullptr, FALSE);
    }
}

void CandidateWindow::SetDarkTheme(bool dark) {
    if (dark_theme_ != dark) {
        dark_theme_ = dark;
        if (hwnd_ && view_.active) {
            InvalidateRect(hwnd_, nullptr, FALSE);
        }
    }
}

void CandidateWindow::RebuildFont() {
    if (font_) {
        DeleteObject(font_);
        font_ = nullptr;
    }
    LOGFONTW lf{};
    lf.lfHeight = -MulDiv(font_size_pt_, static_cast<int>(dpi_), 72);
    lf.lfWeight = FW_NORMAL;
    lf.lfCharSet = DEFAULT_CHARSET;
    lf.lfQuality = CLEARTYPE_QUALITY;
    const wchar_t* face = font_family_.empty()
        ? L"Microsoft JhengHei UI"
        : font_family_.c_str();
    wcsncpy_s(lf.lfFaceName, face, _TRUNCATE);
    font_ = CreateFontIndirectW(&lf);
}

bool CandidateWindow::Create(HINSTANCE hInst, HWND owner_hwnd) {
    hInst_ = hInst;
    return EnsureWindowForOwner(owner_hwnd);
}

bool CandidateWindow::EnsureWindowForOwner(HWND owner_hwnd) {
    if (!hInst_) {
        return false;
    }

    if (hwnd_ && !IsWindow(hwnd_)) {
        hwnd_ = nullptr;
        owner_hwnd_ = nullptr;
        tracking_mouse_ = false;
    }

    HWND target_owner = nullptr;
    if (owner_hwnd && IsWindow(owner_hwnd) && owner_hwnd != hwnd_) {
        DWORD owner_pid = 0;
        GetWindowThreadProcessId(owner_hwnd, &owner_pid);
        if (owner_pid == GetCurrentProcessId()) {
            target_owner = owner_hwnd;
            HWND root = GetAncestor(owner_hwnd, GA_ROOT);
            if (root && IsWindow(root) && root != hwnd_) {
                DWORD root_pid = 0;
                GetWindowThreadProcessId(root, &root_pid);
                if (root_pid == GetCurrentProcessId()) {
                    target_owner = root;
                }
            }
        }
    }

    if (hwnd_ && owner_hwnd_ == target_owner) {
        return true;
    }

    if (hwnd_) {
        DestroyWindow(hwnd_);
        hwnd_ = nullptr;
        owner_hwnd_ = nullptr;
        tracking_mouse_ = false;
    }

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW | CS_DROPSHADOW;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst_;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = kCandidateWndClass;
    RegisterClassExW(&wc);

    // Passing the host's top-level owner window as hWndParent ensures the popup
    // inherits the host's Windows 10/11 Z-order band (e.g. Start Menu / SearchHost).
    hwnd_ = CreateWindowExW(
        WS_EX_NOACTIVATE | WS_EX_TOPMOST | WS_EX_TOOLWINDOW,
        kCandidateWndClass,
        L"",
        WS_POPUP | WS_BORDER,
        0, 0, 100, 100,
        target_owner, nullptr, hInst_, this);

    if (!hwnd_ && target_owner) {
        target_owner = nullptr;
        hwnd_ = CreateWindowExW(
            WS_EX_NOACTIVATE | WS_EX_TOPMOST | WS_EX_TOOLWINDOW,
            kCandidateWndClass,
            L"",
            WS_POPUP | WS_BORDER,
            0, 0, 100, 100,
            nullptr, nullptr, hInst_, this);
    }

    if (!hwnd_) {
        owner_hwnd_ = nullptr;
        return false;
    }

    owner_hwnd_ = target_owner;
    dpi_ = QueryWindowDpi(hwnd_);
    RebuildFont();
    return true;
}

void CandidateWindow::Destroy() {
    if (hwnd_) {
        DestroyWindow(hwnd_);
        hwnd_ = nullptr;
    }
    owner_hwnd_ = nullptr;
    tracking_mouse_ = false;
    if (font_) {
        DeleteObject(font_);
        font_ = nullptr;
    }
}

void CandidateWindow::Hide() {
    view_.active = false;
    hover_index_ = -1;
    tracking_mouse_ = false;
    if (hwnd_) {
        ShowWindow(hwnd_, SW_HIDE);
    }
}

std::wstring CandidateWindow::FormatPrefixText(size_t index) const {
    if (index >= view_.page_items.size()) return {};
    return view_.is_associate
        ? (L"S+" + std::to_wstring(index + 1) + L".")
        : (std::to_wstring(index + 1) + L".");
}

std::wstring CandidateWindow::FormatWordText(size_t index) const {
    if (index >= view_.page_items.size()) return {};
    return ToWide(view_.page_items[index]);
}

std::wstring CandidateWindow::FormatFooterText() const {
    const size_t cur_page   = (view_.page_start / 9) + 1;
    const size_t total_page = (view_.total_count + 8) / 9;
    return view_.is_associate
        ? (L"相關 " + std::to_wstring(cur_page) + L"/" + std::to_wstring(total_page))
        : (std::to_wstring(cur_page) + L"/" + std::to_wstring(total_page));
}

SIZE CandidateWindow::ComputeLayout() {
    item_rects_.clear();
    footer_rect_ = RECT{};
    prefix_column_width_ = 0;
    prefix_gap_ = Scale(4);

    const int pad_x = Scale(kPadXBase);
    const int pad_y = Scale(kPadYBase);
    const int gap   = Scale(kItemGapBase);

    int line_h = Scale(24);
    std::vector<int> item_widths(view_.page_items.size(), Scale(48));
    int footer_w = Scale(48);

    if (hwnd_ && font_) {
        HDC hdc = GetDC(hwnd_);
        if (hdc) {
            HGDIOBJ old_font = SelectObject(hdc, font_);
            TEXTMETRICW tm{};
            if (GetTextMetricsW(hdc, &tm)) {
                line_h = tm.tmHeight + Scale(8);
            }
            SIZE space_sz{};
            if (GetTextExtentPoint32W(hdc, L" ", 1, &space_sz)) {
                prefix_gap_ = static_cast<int>(space_sz.cx);
            }
            std::vector<int> prefix_widths(view_.page_items.size(), 0);
            std::vector<int> word_widths(view_.page_items.size(), 0);
            int max_prefix_w = 0;
            for (size_t i = 0; i < view_.page_items.size(); ++i) {
                const std::wstring prefix = FormatPrefixText(i);
                const std::wstring word   = FormatWordText(i);
                SIZE psz{};
                if (!prefix.empty() &&
                    GetTextExtentPoint32W(hdc, prefix.c_str(), static_cast<int>(prefix.size()), &psz)) {
                    prefix_widths[i] = static_cast<int>(psz.cx);
                    max_prefix_w = std::max(max_prefix_w, prefix_widths[i]);
                }
                SIZE wsz{};
                if (!word.empty() &&
                    GetTextExtentPoint32W(hdc, word.c_str(), static_cast<int>(word.size()), &wsz)) {
                    word_widths[i] = static_cast<int>(wsz.cx);
                }
            }
            prefix_column_width_ = (orientation_ == zzhuyin::CandidateOrientation::Vertical)
                ? max_prefix_w
                : 0;
            for (size_t i = 0; i < view_.page_items.size(); ++i) {
                const int pw = (orientation_ == zzhuyin::CandidateOrientation::Vertical)
                    ? max_prefix_w
                    : prefix_widths[i];
                item_widths[i] = pw + prefix_gap_ + word_widths[i] + Scale(14);
            }
            const std::wstring footer = FormatFooterText();
            SIZE fsz{};
            if (GetTextExtentPoint32W(hdc, footer.c_str(), static_cast<int>(footer.size()), &fsz)) {
                footer_w = static_cast<int>(fsz.cx) + Scale(12);
            }
            SelectObject(hdc, old_font);
            ReleaseDC(hwnd_, hdc);
        }
    }

    if (orientation_ == zzhuyin::CandidateOrientation::Horizontal) {
        int x = pad_x;
        const int y = pad_y;
        item_rects_.reserve(view_.page_items.size());
        for (size_t i = 0; i < view_.page_items.size(); ++i) {
            item_rects_.push_back(RECT{x, y, x + item_widths[i], y + line_h});
            x += item_widths[i] + gap;
        }
        footer_rect_ = RECT{x, y, x + footer_w, y + line_h};
        const int total_w = x + footer_w + pad_x;
        const int total_h = pad_y * 2 + line_h;
        return SIZE{total_w, total_h};
    }

    // Vertical orientation
    int max_w = std::max(Scale(kMinWidthBase), footer_w + pad_x * 2);
    for (int w : item_widths) {
        max_w = std::max(max_w, w + pad_x * 2);
    }

    int y = pad_y;
    item_rects_.reserve(view_.page_items.size());
    for (size_t i = 0; i < view_.page_items.size(); ++i) {
        item_rects_.push_back(RECT{Scale(4), y, max_w - Scale(4), y + line_h});
        y += line_h;
    }
    const int footer_h = std::max(Scale(18), line_h - Scale(4));
    footer_rect_ = RECT{pad_x, y + Scale(2), max_w - pad_x, y + footer_h};
    return SIZE{max_w, y + footer_h + pad_y};
}

void CandidateWindow::PositionNearCaret(const RECT& caret_rect, SIZE win_size) {
    int x = caret_rect.left;
    int y = caret_rect.bottom + Scale(4);

    HMONITOR mon = MonitorFromRect(&caret_rect, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    if (GetMonitorInfoW(mon, &mi)) {
        const RECT& wa = mi.rcWork;
        if (y + win_size.cy > wa.bottom) {
            y = caret_rect.top - win_size.cy - Scale(4);
        }
        if (x + win_size.cx > wa.right) {
            x = wa.right - win_size.cx;
        }
        if (x < wa.left) x = wa.left;
        if (y < wa.top)  y = wa.top;
    }

    SetWindowPos(
        hwnd_, HWND_TOPMOST,
        x, y, win_size.cx, win_size.cy,
        SWP_NOACTIVATE | SWP_SHOWWINDOW);
}

void CandidateWindow::Update(const CandidateView& view, const RECT& caret_rect, HWND owner_hwnd) {
    view_ = view;
    hover_index_ = -1;
    if (!view_.active || view_.page_items.empty()) {
        Hide();
        return;
    }

    if (!EnsureWindowForOwner(owner_hwnd)) {
        return;
    }

    const UINT new_dpi = QueryWindowDpi(hwnd_);
    if (new_dpi != dpi_) {
        dpi_ = new_dpi;
        RebuildFont();
    }

    const SIZE sz = ComputeLayout();
    PositionNearCaret(caret_rect, sz);
    InvalidateRect(hwnd_, nullptr, FALSE);
    UpdateWindow(hwnd_);
}

void CandidateWindow::Paint(HDC hdc) {
    RECT rc{};
    GetClientRect(hwnd_, &rc);
    const int width = rc.right - rc.left;
    const int height = rc.bottom - rc.top;
    if (width <= 0 || height <= 0) return;

    // Double-buffered painting to eliminate flicker
    HDC mem_dc = CreateCompatibleDC(hdc);
    HBITMAP mem_bmp = CreateCompatibleBitmap(hdc, width, height);
    HGDIOBJ old_bmp = SelectObject(mem_dc, mem_bmp);

    zzhuyin::UiConfig ui{};
    ui.light_bg_rgb     = light_bg_rgb_;
    ui.light_text_rgb   = light_text_rgb_;
    ui.dark_bg_rgb      = dark_bg_rgb_;
    ui.dark_text_rgb    = dark_text_rgb_;
    ui.appearance_style  = appearance_style_;
    ui.custom_bg_rgb     = custom_bg_rgb_;
    ui.custom_text_rgb   = custom_text_rgb_;
    ui.custom_sel_bg_rgb = custom_sel_bg_rgb_;
    const auto rc_colors = zzhuyin::ResolveCandidateColors(ui, dark_theme_, view_.is_associate);

    const COLORREF bg_col       = RgbHexToColorRef(rc_colors.bg_rgb);
    const COLORREF sel_bg_col   = RgbHexToColorRef(rc_colors.sel_bg_rgb);
    const COLORREF sel_text_col = RgbHexToColorRef(rc_colors.sel_text_rgb);
    const COLORREF hov_bg_col   = RgbHexToColorRef(rc_colors.hov_bg_rgb);
    const COLORREF text_col     = RgbHexToColorRef(rc_colors.text_rgb);
    const COLORREF hov_text_col = text_col;
    const COLORREF footer_col   = RgbHexToColorRef(rc_colors.footer_rgb);

    HBRUSH bg_brush = CreateSolidBrush(bg_col);
    FillRect(mem_dc, &rc, bg_brush);
    DeleteObject(bg_brush);

    HGDIOBJ old_font = font_ ? SelectObject(mem_dc, font_) : nullptr;
    SetBkMode(mem_dc, TRANSPARENT);

    const size_t local_sel = (view_.selected_index >= view_.page_start)
                           ? (view_.selected_index - view_.page_start)
                           : 0;

    for (size_t i = 0; i < view_.page_items.size() && i < item_rects_.size(); ++i) {
        const RECT& item_rc = item_rects_[i];
        const bool selected = view_.has_selection && (i == local_sel);
        const bool hovered  = (!selected && static_cast<int>(i) == hover_index_);

        if (selected) {
            HBRUSH sel_brush = CreateSolidBrush(sel_bg_col);
            FillRect(mem_dc, &item_rc, sel_brush);
            DeleteObject(sel_brush);
            SetTextColor(mem_dc, sel_text_col);
        } else if (hovered) {
            HBRUSH hov_brush = CreateSolidBrush(hov_bg_col);
            FillRect(mem_dc, &item_rc, hov_brush);
            DeleteObject(hov_brush);
            SetTextColor(mem_dc, hov_text_col);
        } else {
            SetTextColor(mem_dc, text_col);
        }

        const std::wstring prefix = FormatPrefixText(i);
        const std::wstring word   = FormatWordText(i);
        const int x0 = item_rc.left + Scale(6);

        if (orientation_ == zzhuyin::CandidateOrientation::Vertical) {
            RECT prefix_rc = { x0, item_rc.top, x0 + prefix_column_width_, item_rc.bottom };
            DrawTextW(mem_dc, prefix.c_str(), static_cast<int>(prefix.size()), &prefix_rc,
                      DT_SINGLELINE | DT_VCENTER | DT_RIGHT | DT_NOPREFIX);

            RECT word_rc = { x0 + prefix_column_width_ + prefix_gap_, item_rc.top, item_rc.right, item_rc.bottom };
            DrawTextW(mem_dc, word.c_str(), static_cast<int>(word.size()), &word_rc,
                      DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_NOPREFIX);
        } else {
            SIZE psz{};
            int pw = 0;
            if (!prefix.empty() &&
                GetTextExtentPoint32W(mem_dc, prefix.c_str(), static_cast<int>(prefix.size()), &psz)) {
                pw = static_cast<int>(psz.cx);
            }
            RECT prefix_rc = { x0, item_rc.top, x0 + pw, item_rc.bottom };
            DrawTextW(mem_dc, prefix.c_str(), static_cast<int>(prefix.size()), &prefix_rc,
                      DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_NOPREFIX);

            RECT word_rc = { x0 + pw + prefix_gap_, item_rc.top, item_rc.right, item_rc.bottom };
            DrawTextW(mem_dc, word.c_str(), static_cast<int>(word.size()), &word_rc,
                      DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_NOPREFIX);
        }
    }

    const std::wstring footer = FormatFooterText();
    SetTextColor(mem_dc, footer_col);
    DrawTextW(mem_dc, footer.c_str(), static_cast<int>(footer.size()), &footer_rect_,
              DT_SINGLELINE | DT_VCENTER | DT_RIGHT | DT_NOPREFIX);

    if (old_font) {
        SelectObject(mem_dc, old_font);
    }

    BitBlt(hdc, 0, 0, width, height, mem_dc, 0, 0, SRCCOPY);
    SelectObject(mem_dc, old_bmp);
    DeleteObject(mem_bmp);
    DeleteDC(mem_dc);
}

LRESULT CALLBACK CandidateWindow::WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    CandidateWindow* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
        self = static_cast<CandidateWindow*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        self->hwnd_ = hwnd;
    } else {
        self = reinterpret_cast<CandidateWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }

    if (msg == WM_NCDESTROY) {
        if (self && self->hwnd_ == hwnd) {
            self->hwnd_ = nullptr;
            self->owner_hwnd_ = nullptr;
            self->tracking_mouse_ = false;
        }
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
        return DefWindowProcW(hwnd, msg, wParam, lParam);
    }

    if (self) {
        return self->HandleMessage(msg, wParam, lParam);
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

LRESULT CandidateWindow::HandleMessage(UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_MOUSEACTIVATE:
            return MA_NOACTIVATE;

        case WM_ERASEBKGND:
            return 1; // Handled in double-buffered Paint

        case WM_MOUSEMOVE: {
            if (!tracking_mouse_) {
                TRACKMOUSEEVENT tme{};
                tme.cbSize = sizeof(tme);
                tme.dwFlags = TME_LEAVE;
                tme.hwndTrack = hwnd_;
                TrackMouseEvent(&tme);
                tracking_mouse_ = true;
            }
            const POINT pt{static_cast<short>(LOWORD(lParam)), static_cast<short>(HIWORD(lParam))};
            int new_hover = -1;
            for (size_t i = 0; i < item_rects_.size(); ++i) {
                if (PtInRect(&item_rects_[i], pt)) {
                    new_hover = static_cast<int>(i);
                    break;
                }
            }
            if (new_hover != hover_index_) {
                hover_index_ = new_hover;
                InvalidateRect(hwnd_, nullptr, FALSE);
            }
            return 0;
        }

        case WM_MOUSELEAVE:
            tracking_mouse_ = false;
            if (hover_index_ != -1) {
                hover_index_ = -1;
                InvalidateRect(hwnd_, nullptr, FALSE);
            }
            return 0;

        case WM_LBUTTONDOWN: {
            const POINT pt{static_cast<short>(LOWORD(lParam)), static_cast<short>(HIWORD(lParam))};
            for (size_t i = 0; i < item_rects_.size(); ++i) {
                if (PtInRect(&item_rects_[i], pt)) {
                    if (on_select_) {
                        on_select_(i);
                    }
                    break;
                }
            }
            return 0;
        }

        case WM_PAINT: {
            PAINTSTRUCT ps{};
            HDC hdc = BeginPaint(hwnd_, &ps);
            Paint(hdc);
            EndPaint(hwnd_, &ps);
            return 0;
        }

        default:
            return DefWindowProcW(hwnd_, msg, wParam, lParam);
    }
}

} // namespace zzhuyin::tsf
