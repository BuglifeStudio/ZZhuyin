#include "tsf/lang_bar.h"

#include "tsf/guids.h"

#include <oleauto.h>
#include <olectl.h>
#include <cstring>

namespace zzhuyin::tsf {

extern void DllAddRef();
extern void DllRelease();

namespace {

constexpr DWORD kLangBarSinkCookie    = 0x5A5A0001;
constexpr UINT  kMenuOpenSettings     = 501;
constexpr UINT  kMenuOutputScript     = 502;
constexpr UINT  kMenuOutputTrad       = 503;
constexpr UINT  kMenuOutputSimplified = 504;
constexpr UINT  kMenuToggleFullShape  = 505;

bool IsSimplified(const LangBarCallbacks& cb) {
    if (cb.is_simplified) {
        return cb.is_simplified();
    }
    if (cb.get_config) {
        return cb.get_config().engine.output_simplified;
    }
    return false;
}

bool HandleMenuCommand(UINT cmd, const LangBarCallbacks& cb) {
    if (cmd == kMenuOpenSettings) {
        if (cb.open_settings) {
            cb.open_settings();
        }
    } else if (cmd == kMenuToggleFullShape) {
        if (cb.toggle_full_shape) {
            cb.toggle_full_shape();
            return true;
        }
    } else if (cmd == kMenuOutputTrad || cmd == kMenuOutputSimplified) {
        if (cb.update_config) {
            PersistedConfig cfg = cb.get_config ? cb.get_config() : PersistedConfig{};
            cfg.engine.output_simplified = (cmd == kMenuOutputSimplified);
            cb.update_config(cfg);
            return true;
        }
    }
    return false;
}

bool ShowRightClickPopup(
    POINT pt, const RECT* prcArea, const LangBarCallbacks& cb) {
    HMENU menu = CreatePopupMenu();
    if (!menu) return false;

    const PersistedConfig cfg = cb.get_config ? cb.get_config() : PersistedConfig{};
    const bool is_simplified = cfg.engine.output_simplified;
    const bool is_full_shape = cb.is_full_shape ? cb.is_full_shape() : false;

    bool has_top_items = false;
    if (cb.toggle_full_shape) {
        AppendMenuW(
            menu,
            MF_STRING | (is_full_shape ? MF_CHECKED : MF_UNCHECKED),
            kMenuToggleFullShape,
            L"全形模式 (Shift+Space)");
        has_top_items = true;
    }

    if (HMENU script_submenu = CreatePopupMenu()) {
        AppendMenuW(
            script_submenu,
            MF_STRING | (!is_simplified ? MF_CHECKED : MF_UNCHECKED),
            kMenuOutputTrad,
            L"繁體");
        AppendMenuW(
            script_submenu,
            MF_STRING | (is_simplified ? MF_CHECKED : MF_UNCHECKED),
            kMenuOutputSimplified,
            L"簡體");
        if (AppendMenuW(
                menu,
                MF_POPUP,
                reinterpret_cast<UINT_PTR>(script_submenu),
                L"輸出字種")) {
            has_top_items = true;
        } else {
            DestroyMenu(script_submenu);
        }
    }

    if (cb.open_settings) {
        if (has_top_items) {
            AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
        }
        AppendMenuW(menu, MF_STRING, kMenuOpenSettings, L"設定值");
    }

    bool updated = false;
    // A temporary hidden window is required so TrackPopupMenuEx dismisses cleanly on click-away
    HWND helper = CreateWindowExW(
        WS_EX_TOOLWINDOW, L"STATIC", L"", WS_POPUP,
        0, 0, 0, 0, nullptr, nullptr, nullptr, nullptr);
    if (helper) {
        SetForegroundWindow(helper);
        if (pt.x == 0 && pt.y == 0) {
            GetCursorPos(&pt);
        }

        // Anchor menu cleanly above the taskbar / icon instead of overlapping the tray icon
        int x = prcArea ? prcArea->left : pt.x;
        int y = prcArea ? (prcArea->top - 6) : (pt.y - 24);
        HMONITOR mon = MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST);
        MONITORINFO mi{};
        mi.cbSize = sizeof(mi);
        if (GetMonitorInfoW(mon, &mi) && y > mi.rcWork.bottom - 4) {
            y = mi.rcWork.bottom - 4;
        }

        const UINT cmd = static_cast<UINT>(TrackPopupMenuEx(
            menu,
            TPM_LEFTALIGN | TPM_BOTTOMALIGN | TPM_RETURNCMD | TPM_NONOTIFY | TPM_RIGHTBUTTON,
            x, y, helper, nullptr));
        PostMessageW(helper, WM_NULL, 0, 0);
        DestroyWindow(helper);

        updated = HandleMenuCommand(cmd, cb);
    }
    DestroyMenu(menu);
    return updated;
}

} // namespace

LangBarButton::LangBarButton(LangBarCallbacks callbacks)
    : cb_(std::move(callbacks)) {
    DllAddRef();
}

LangBarButton::~LangBarButton() {
    if (sink_) {
        sink_->Release();
        sink_ = nullptr;
    }
    DllRelease();
}

STDMETHODIMP LangBarButton::QueryInterface(REFIID riid, void** ppvObj) {
    if (!ppvObj) return E_INVALIDARG;
    *ppvObj = nullptr;
    if (IsEqualIID(riid, IID_IUnknown) ||
        IsEqualIID(riid, IID_ITfLangBarItem) ||
        IsEqualIID(riid, IID_ITfLangBarItemButton)) {
        *ppvObj = static_cast<ITfLangBarItemButton*>(this);
    } else if (IsEqualIID(riid, IID_ITfSource)) {
        *ppvObj = static_cast<ITfSource*>(this);
    } else {
        return E_NOINTERFACE;
    }
    AddRef();
    return S_OK;
}

STDMETHODIMP_(ULONG) LangBarButton::AddRef() {
    return static_cast<ULONG>(++ref_count_);
}

STDMETHODIMP_(ULONG) LangBarButton::Release() {
    const long count = --ref_count_;
    if (count == 0) {
        delete this;
    }
    return static_cast<ULONG>(count);
}

STDMETHODIMP LangBarButton::GetInfo(TF_LANGBARITEMINFO* pInfo) {
    if (!pInfo) return E_INVALIDARG;
    pInfo->clsidService = kClsidTextService;
    pInfo->guidItem     = kGuidLbiInputMode;
    pInfo->dwStyle      = TF_LBI_STYLE_BTN_BUTTON | TF_LBI_STYLE_SHOWNINTRAY;
    pInfo->ulSort       = 0;
    wcsncpy_s(pInfo->szDescription, L"Z注音", _TRUNCATE);
    return S_OK;
}

STDMETHODIMP LangBarButton::GetStatus(DWORD* pdwStatus) {
    if (!pdwStatus) return E_INVALIDARG;
    *pdwStatus = 0;
    return S_OK;
}

STDMETHODIMP LangBarButton::Show(BOOL /*fShow*/) {
    return E_NOTIMPL;
}

STDMETHODIMP LangBarButton::GetTooltipString(BSTR* pbstrToolTip) {
    if (!pbstrToolTip) return E_INVALIDARG;
    const bool native = cb_.is_native ? cb_.is_native() : true;
    const bool full   = cb_.is_full_shape ? cb_.is_full_shape() : false;
    const bool simp   = IsSimplified(cb_);
    const wchar_t* tip = nullptr;
    if (!native) {
        tip = full ? L"Z注音（英文 / 全形）" : L"Z注音（英文 / 半形）";
    } else if (simp) {
        tip = full ? L"Z注音（簡體中文 / 全形）" : L"Z注音（簡體中文 / 半形）";
    } else {
        tip = full ? L"Z注音（繁體中文 / 全形）" : L"Z注音（繁體中文 / 半形）";
    }
    *pbstrToolTip = SysAllocString(tip);
    return *pbstrToolTip ? S_OK : E_OUTOFMEMORY;
}

STDMETHODIMP LangBarButton::OnClick(TfLBIClick click, POINT pt, const RECT* prcArea) {
    if (click == TF_LBI_CLK_LEFT && cb_.toggle_native) {
        cb_.toggle_native();
        NotifyUpdate();
    } else if (click == TF_LBI_CLK_RIGHT) {
        if (ShowRightClickPopup(pt, prcArea, cb_)) {
            NotifyUpdate();
        }
    }
    return S_OK;
}

STDMETHODIMP LangBarButton::InitMenu(ITfMenu* pMenu) {
    if (!pMenu) return E_INVALIDARG;

    const PersistedConfig cfg = cb_.get_config ? cb_.get_config() : PersistedConfig{};
    const bool is_simplified = cfg.engine.output_simplified;
    const bool is_full_shape = cb_.is_full_shape ? cb_.is_full_shape() : false;

    if (cb_.toggle_full_shape) {
        constexpr wchar_t kFullShapeText[] = L"全形模式 (Shift+Space)";
        pMenu->AddMenuItem(
            kMenuToggleFullShape,
            is_full_shape ? TF_LBMENUF_CHECKED : 0,
            nullptr, nullptr,
            kFullShapeText, static_cast<ULONG>(wcslen(kFullShapeText)), nullptr);
    }

    constexpr wchar_t kOutputScriptText[] = L"輸出字種";
    ITfMenu* sub_menu = nullptr;
    if (SUCCEEDED(pMenu->AddMenuItem(
            kMenuOutputScript, TF_LBMENUF_SUBMENU, nullptr, nullptr,
            kOutputScriptText, static_cast<ULONG>(wcslen(kOutputScriptText)),
            &sub_menu)) && sub_menu) {
        constexpr wchar_t kTradText[] = L"繁體";
        constexpr wchar_t kSimpText[] = L"簡體";
        sub_menu->AddMenuItem(
            kMenuOutputTrad,
            !is_simplified ? TF_LBMENUF_CHECKED : 0,
            nullptr, nullptr,
            kTradText, static_cast<ULONG>(wcslen(kTradText)), nullptr);
        sub_menu->AddMenuItem(
            kMenuOutputSimplified,
            is_simplified ? TF_LBMENUF_CHECKED : 0,
            nullptr, nullptr,
            kSimpText, static_cast<ULONG>(wcslen(kSimpText)), nullptr);
        sub_menu->Release();
    }

    pMenu->AddMenuItem(0, TF_LBMENUF_SEPARATOR, nullptr, nullptr, nullptr, 0, nullptr);

    constexpr wchar_t kSettingsText[] = L"設定值";
    pMenu->AddMenuItem(
        kMenuOpenSettings, 0, nullptr, nullptr,
        kSettingsText, static_cast<ULONG>(wcslen(kSettingsText)), nullptr);
    return S_OK;
}

STDMETHODIMP LangBarButton::OnMenuSelect(UINT wID) {
    if (HandleMenuCommand(wID, cb_)) {
        NotifyUpdate();
    }
    return S_OK;
}

HICON LangBarButton::RenderModeIcon(bool is_native, bool is_full_shape, bool is_simplified) {
    constexpr int kSize = 64;

    BITMAPV5HEADER bi{};
    bi.bV5Size        = sizeof(bi);
    bi.bV5Width       = kSize;
    bi.bV5Height      = -kSize; // top-down
    bi.bV5Planes      = 1;
    bi.bV5BitCount    = 32;
    bi.bV5Compression = BI_BITFIELDS;
    bi.bV5RedMask     = 0x00FF0000;
    bi.bV5GreenMask   = 0x0000FF00;
    bi.bV5BlueMask    = 0x000000FF;
    bi.bV5AlphaMask   = 0xFF000000;

    void* bits = nullptr;
    HDC screen_dc = GetDC(nullptr);
    HDC mem_dc = CreateCompatibleDC(screen_dc);
    HBITMAP color_bmp = CreateDIBSection(
        screen_dc, reinterpret_cast<BITMAPINFO*>(&bi), DIB_RGB_COLORS, &bits, nullptr, 0);
    ReleaseDC(nullptr, screen_dc);

    if (!color_bmp || !bits) {
        if (color_bmp) DeleteObject(color_bmp);
        if (mem_dc) DeleteDC(mem_dc);
        return nullptr;
    }

    // Mode keycap tile silhouettes (clearly separated from the deep-teal "Z" brand profile icon):
    // - Traditional Chinese: Teal / Ice-Ivory with "ㄅ"
    // - Simplified Chinese:  Warm Terracotta / Cream with "簡"
    // - English (Half-shape): Light Slate with dark "英"
    // - English (Full-shape): Inverted Deep Slate with bright Amber rim & cream "英" + corner dot
    auto* pixels = static_cast<uint32_t*>(bits);
    const bool simplified_native = is_native && is_simplified;
    const bool english_full_shape = !is_native && is_full_shape;

    uint32_t outer_border = 0;
    uint32_t inner_rim    = 0;
    uint32_t inner_bg     = 0;
    if (english_full_shape) {
        outer_border = 0xFF92400Eu; // Deep Amber-Brown
        inner_rim    = 0xFFF59E0Bu; // Bright Amber Gold
        inner_bg     = 0xFF1E293Bu; // Deep Slate-800 (inverted dark fill)
    } else if (!is_native) {
        outer_border = 0xFF334155u; // Dark Slate
        inner_rim    = 0xFFCBD5E1u; // Cool Rim
        inner_bg     = 0xFFF1F5F9u; // Light Slate
    } else if (simplified_native) {
        outer_border = 0xFF7C2D12u; // Deep Terracotta
        inner_rim    = 0xFFFED7AAu; // Warm Apricot
        inner_bg     = 0xFFFFF7EDu; // Warm Cream
    } else {
        outer_border = 0xFF134E4Au; // Deep Teal
        inner_rim    = 0xFF99F6E4u; // Soft Mint
        inner_bg     = 0xFFF0FDFAu; // Crisp Ice-Ivory
    }

    const int outer_thickness = 4;
    const int rim_thickness = english_full_shape ? 4 : 2;
    for (int y = 0; y < kSize; ++y) {
        for (int x = 0; x < kSize; ++x) {
            uint32_t col = inner_bg;
            if (x < outer_thickness || x >= kSize - outer_thickness ||
                y < outer_thickness || y >= kSize - outer_thickness) {
                col = outer_border;
            } else if (x < outer_thickness + rim_thickness ||
                       x >= kSize - outer_thickness - rim_thickness ||
                       y < outer_thickness + rim_thickness ||
                       y >= kSize - outer_thickness - rim_thickness) {
                col = inner_rim;
            }
            pixels[y * kSize + x] = col;
        }
    }

    HGDIOBJ old_bmp = SelectObject(mem_dc, color_bmp);

    LOGFONTW lf{};
    lf.lfHeight = -46;
    lf.lfWeight = FW_BOLD;
    lf.lfCharSet = DEFAULT_CHARSET;
    lf.lfQuality = ANTIALIASED_QUALITY;
    wcsncpy_s(lf.lfFaceName, L"Microsoft JhengHei UI", _TRUNCATE);
    HFONT font = CreateFontIndirectW(&lf);
    HGDIOBJ old_font = SelectObject(mem_dc, font);

    SetBkMode(mem_dc, TRANSPARENT);

    const wchar_t* glyph = !is_native ? L"英" : (simplified_native ? L"簡" : L"ㄅ");
    RECT rc{0, -2, kSize, kSize - 2};

    // Main bold glyph (high-contrast strokes for crisp HiDPI taskbar downsampling):
    // - Traditional: Deep Teal
    // - Simplified:  Deep Terracotta
    // - English Half: Deep Charcoal Slate
    // - English Full: Warm Cream-White on Deep Slate
    const COLORREF glyph_color = english_full_shape
        ? RGB(254, 243, 199)
        : (!is_native
            ? RGB(30, 41, 59)
            : (simplified_native ? RGB(154, 52, 18) : RGB(13, 94, 88)));
    SetTextColor(mem_dc, glyph_color);
    DrawTextW(mem_dc, glyph, 1, &rc, DT_SINGLELINE | DT_CENTER | DT_VCENTER);

    // Contrasting corner badge at bottom-right inside the tile when Full-Shape is active
    if (is_full_shape) {
        const uint32_t dot_color = simplified_native ? 0xFF0D9488u : 0xFFF59E0Bu;
        const int dot_start = kSize - 18;
        const int dot_end   = kSize - 6;
        for (int y = dot_start; y < dot_end; ++y) {
            for (int x = dot_start; x < dot_end; ++x) {
                pixels[y * kSize + x] = dot_color;
            }
        }
    }

    for (int i = 0; i < kSize * kSize; ++i) {
        pixels[i] |= 0xFF000000u;
    }

    SelectObject(mem_dc, old_font);
    DeleteObject(font);
    SelectObject(mem_dc, old_bmp);
    DeleteDC(mem_dc);

    HBITMAP mask_bmp = CreateBitmap(kSize, kSize, 1, 1, nullptr);
    ICONINFO ii{};
    ii.fIcon = TRUE;
    ii.hbmMask = mask_bmp;
    ii.hbmColor = color_bmp;
    HICON icon = CreateIconIndirect(&ii);

    DeleteObject(mask_bmp);
    DeleteObject(color_bmp);
    return icon;
}

STDMETHODIMP LangBarButton::GetIcon(HICON* phIcon) {
    if (!phIcon) return E_INVALIDARG;
    const bool native = cb_.is_native ? cb_.is_native() : true;
    const bool full   = cb_.is_full_shape ? cb_.is_full_shape() : false;
    const bool simp   = IsSimplified(cb_);
    *phIcon = RenderModeIcon(native, full, simp);
    return *phIcon ? S_OK : E_FAIL;
}

STDMETHODIMP LangBarButton::GetText(BSTR* pbstrText) {
    if (!pbstrText) return E_INVALIDARG;
    const bool native = cb_.is_native ? cb_.is_native() : true;
    const bool full   = cb_.is_full_shape ? cb_.is_full_shape() : false;
    const bool simp   = IsSimplified(cb_);
    const wchar_t* text = !native ? (full ? L"英全" : L"英") : (simp ? L"簡" : L"ㄅ");
    *pbstrText = SysAllocString(text);
    return *pbstrText ? S_OK : E_OUTOFMEMORY;
}

STDMETHODIMP LangBarButton::AdviseSink(REFIID riid, IUnknown* punk, DWORD* pdwCookie) {
    if (!punk || !pdwCookie) return E_INVALIDARG;
    if (!IsEqualIID(riid, IID_ITfLangBarItemSink)) return CONNECT_E_CANNOTCONNECT;
    if (sink_) return CONNECT_E_ADVISELIMIT;

    const HRESULT hr = punk->QueryInterface(IID_ITfLangBarItemSink, reinterpret_cast<void**>(&sink_));
    if (FAILED(hr)) return hr;

    sink_cookie_ = kLangBarSinkCookie;
    *pdwCookie = sink_cookie_;
    return S_OK;
}

STDMETHODIMP LangBarButton::UnadviseSink(DWORD dwCookie) {
    if (dwCookie != sink_cookie_ || !sink_) {
        return CONNECT_E_NOCONNECTION;
    }
    sink_->Release();
    sink_ = nullptr;
    sink_cookie_ = 0;
    return S_OK;
}

void LangBarButton::NotifyUpdate() {
    if (sink_) {
        sink_->OnUpdate(TF_LBI_ICON | TF_LBI_TEXT | TF_LBI_STATUS);
    }
}

} // namespace zzhuyin::tsf
