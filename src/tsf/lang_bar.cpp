#include "tsf/lang_bar.h"

#include "tsf/guids.h"

#include <oleauto.h>
#include <olectl.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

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

float SdfRoundedRect(float px, float py, float cx, float cy, float half_w, float half_h, float r) {
    const float qx = std::fabs(px - cx) - (half_w - r);
    const float qy = std::fabs(py - cy) - (half_h - r);
    const float ox = std::max(qx, 0.0f);
    const float oy = std::max(qy, 0.0f);
    return std::sqrt(ox * ox + oy * oy) + std::min(std::max(qx, qy), 0.0f) - r;
}

float SdfCircle(float px, float py, float cx, float cy, float r) {
    const float dx = px - cx;
    const float dy = py - cy;
    return std::sqrt(dx * dx + dy * dy) - r;
}

struct RgbaF {
    float r = 0.0f;
    float g = 0.0f;
    float b = 0.0f;
    float a = 0.0f;
};

RgbaF UnpackRgb(uint32_t rgb, float alpha = 1.0f) {
    return RgbaF{
        static_cast<float>((rgb >> 16) & 0xFFu) / 255.0f,
        static_cast<float>((rgb >> 8) & 0xFFu) / 255.0f,
        static_cast<float>(rgb & 0xFFu) / 255.0f,
        alpha,
    };
}

RgbaF LerpRgb(const RgbaF& a, const RgbaF& b, float t) {
    const float ct = std::clamp(t, 0.0f, 1.0f);
    return RgbaF{
        a.r + (b.r - a.r) * ct,
        a.g + (b.g - a.g) * ct,
        a.b + (b.b - a.b) * ct,
        a.a + (b.a - a.a) * ct,
    };
}

// Porter-Duff Source-Over in straight-alpha float space
void BlendOver(RgbaF& dst, const RgbaF& src, float coverage) {
    const float sa = std::clamp(src.a * coverage, 0.0f, 1.0f);
    if (sa <= 0.0f) return;
    const float out_a = sa + dst.a * (1.0f - sa);
    if (out_a <= 0.0f) {
        dst = RgbaF{};
        return;
    }
    dst.r = (src.r * sa + dst.r * dst.a * (1.0f - sa)) / out_a;
    dst.g = (src.g * sa + dst.g * dst.a * (1.0f - sa)) / out_a;
    dst.b = (src.b * sa + dst.b * dst.a * (1.0f - sa)) / out_a;
    dst.a = out_a;
}

uint32_t PackPremulBgra(const RgbaF& c) {
    const float a = std::clamp(c.a, 0.0f, 1.0f);
    const uint32_t ua = static_cast<uint32_t>(std::lround(a * 255.0f));
    const uint32_t ur = static_cast<uint32_t>(std::lround(std::clamp(c.r * a, 0.0f, 1.0f) * 255.0f));
    const uint32_t ug = static_cast<uint32_t>(std::lround(std::clamp(c.g * a, 0.0f, 1.0f) * 255.0f));
    const uint32_t ub = static_cast<uint32_t>(std::lround(std::clamp(c.b * a, 0.0f, 1.0f) * 255.0f));
    return (ua << 24) | (ur << 16) | (ug << 8) | ub;
}

std::vector<float> RenderSupersampledGlyphMask(HDC screen_dc, const wchar_t* glyph, int out_size) {
    constexpr int kSupersample = 2;
    const int hi_size = out_size * kSupersample;

    BITMAPV5HEADER bi{};
    bi.bV5Size        = sizeof(bi);
    bi.bV5Width       = hi_size;
    bi.bV5Height      = -hi_size;
    bi.bV5Planes      = 1;
    bi.bV5BitCount    = 32;
    bi.bV5Compression = BI_RGB;

    void* hi_bits = nullptr;
    HDC mem_dc = CreateCompatibleDC(screen_dc);
    HBITMAP bmp = CreateDIBSection(
        screen_dc, reinterpret_cast<BITMAPINFO*>(&bi), DIB_RGB_COLORS, &hi_bits, nullptr, 0);

    std::vector<float> mask(static_cast<size_t>(out_size * out_size), 0.0f);
    if (!bmp || !hi_bits || !mem_dc) {
        if (bmp) DeleteObject(bmp);
        if (mem_dc) DeleteDC(mem_dc);
        return mask;
    }

    std::memset(hi_bits, 0, static_cast<size_t>(hi_size * hi_size) * sizeof(uint32_t));
    HGDIOBJ old_bmp = SelectObject(mem_dc, bmp);

    LOGFONTW lf{};
    lf.lfHeight = -static_cast<LONG>(std::lround(hi_size * 0.72));
    lf.lfWeight = FW_BOLD;
    lf.lfCharSet = DEFAULT_CHARSET;
    lf.lfQuality = ANTIALIASED_QUALITY;
    wcsncpy_s(lf.lfFaceName, L"Microsoft JhengHei UI", _TRUNCATE);
    HFONT font = CreateFontIndirectW(&lf);
    HGDIOBJ old_font = SelectObject(mem_dc, font);

    SetBkMode(mem_dc, TRANSPARENT);
    SetTextColor(mem_dc, RGB(255, 255, 255));
    const int y_nudge = -static_cast<int>(std::lround(hi_size * 0.025));
    RECT rc{0, y_nudge, hi_size, hi_size + y_nudge};
    DrawTextW(mem_dc, glyph, 1, &rc, DT_SINGLELINE | DT_CENTER | DT_VCENTER);
    GdiFlush();

    const auto* src = static_cast<const uint32_t*>(hi_bits);
    for (int y = 0; y < out_size; ++y) {
        for (int x = 0; x < out_size; ++x) {
            uint32_t sum = 0;
            for (int sy = 0; sy < kSupersample; ++sy) {
                const int row = (y * kSupersample + sy) * hi_size;
                for (int sx = 0; sx < kSupersample; ++sx) {
                    const uint32_t px = src[row + x * kSupersample + sx];
                    sum += (px >> 8) & 0xFFu;
                }
            }
            mask[static_cast<size_t>(y * out_size + x)] =
                static_cast<float>(sum) / (255.0f * static_cast<float>(kSupersample * kSupersample));
        }
    }

    SelectObject(mem_dc, old_font);
    DeleteObject(font);
    SelectObject(mem_dc, old_bmp);
    DeleteObject(bmp);
    DeleteDC(mem_dc);
    return mask;
}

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
    constexpr int kSize = 128;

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
    HBITMAP color_bmp = CreateDIBSection(
        screen_dc, reinterpret_cast<BITMAPINFO*>(&bi), DIB_RGB_COLORS, &bits, nullptr, 0);

    if (!color_bmp || !bits) {
        if (color_bmp) DeleteObject(color_bmp);
        ReleaseDC(nullptr, screen_dc);
        return nullptr;
    }

    // HD 128x128 anti-aliased rounded-keycap mode tiles:
    // - Traditional Chinese: Deep Teal / Soft Mint / Ice-Ivory with "ㄅ"
    // - Simplified Chinese:  Deep Terracotta / Apricot / Warm Cream with "簡"
    // - English (Half-shape): Slate / Cool Silver / Light Slate with "英"
    // - English (Full-shape): Deep Amber / Gold Rim / Deep Slate with Cream "英" + circular badge
    const bool simplified_native = is_native && is_simplified;
    const bool english_full_shape = !is_native && is_full_shape;

    RgbaF outer_border{};
    RgbaF inner_rim{};
    RgbaF face_top{};
    RgbaF face_bottom{};
    RgbaF glyph_color{};
    RgbaF shadow_color{};
    if (english_full_shape) {
        outer_border = UnpackRgb(0x92400Eu);
        inner_rim    = UnpackRgb(0xF59E0Bu);
        face_top     = UnpackRgb(0x334155u);
        face_bottom  = UnpackRgb(0x0F172Au);
        glyph_color  = UnpackRgb(0xFEF3C7u);
        shadow_color = UnpackRgb(0x020617u, 0.35f);
    } else if (!is_native) {
        outer_border = UnpackRgb(0x334155u);
        inner_rim    = UnpackRgb(0xCBD5E1u);
        face_top     = UnpackRgb(0xF8FAFCu);
        face_bottom  = UnpackRgb(0xE2E8F0u);
        glyph_color  = UnpackRgb(0x1E293Bu);
        shadow_color = UnpackRgb(0x0F172Au, 0.14f);
    } else if (simplified_native) {
        outer_border = UnpackRgb(0x7C2D12u);
        inner_rim    = UnpackRgb(0xFED7AAu);
        face_top     = UnpackRgb(0xFFFBF5u);
        face_bottom  = UnpackRgb(0xFFEDD5u);
        glyph_color  = UnpackRgb(0x9A3412u);
        shadow_color = UnpackRgb(0x7C2D12u, 0.16f);
    } else {
        outer_border = UnpackRgb(0x134E4Au);
        inner_rim    = UnpackRgb(0x99F6E4u);
        face_top     = UnpackRgb(0xF7FFFDu);
        face_bottom  = UnpackRgb(0xCCFBF1u);
        glyph_color  = UnpackRgb(0x0D5E58u);
        shadow_color = UnpackRgb(0x134E4Au, 0.16f);
    }

    const wchar_t* glyph = !is_native ? L"英" : (simplified_native ? L"簡" : L"ㄅ");
    const std::vector<float> glyph_mask = RenderSupersampledGlyphMask(screen_dc, glyph, kSize);
    ReleaseDC(nullptr, screen_dc);

    auto* pixels = static_cast<uint32_t*>(bits);
    constexpr float kCenter = kSize * 0.5f;
    constexpr float kOuterHalf = 62.0f;
    constexpr float kOuterRad  = 24.0f;
    constexpr float kRimHalf   = 56.0f;
    constexpr float kRimRad    = 19.0f;
    const float face_half      = english_full_shape ? 49.0f : 51.0f;
    const float face_rad       = english_full_shape ? 14.0f : 15.0f;

    const RgbaF dot_color = UnpackRgb(simplified_native ? 0x0D9488u : 0xF59E0Bu);
    const RgbaF dot_ring  = english_full_shape ? UnpackRgb(0x0F172Au) : face_top;
    constexpr float kDotCx = 99.5f;
    constexpr float kDotCy = 99.5f;
    constexpr float kDotRadius = 12.5f;
    constexpr float kDotRingRadius = 15.8f;

    for (int y = 0; y < kSize; ++y) {
        const float py = static_cast<float>(y) + 0.5f;
        const float grad_t = std::clamp((py - 12.0f) / (static_cast<float>(kSize) - 24.0f), 0.0f, 1.0f);
        const RgbaF face_col = LerpRgb(face_top, face_bottom, grad_t);

        for (int x = 0; x < kSize; ++x) {
            const float px = static_cast<float>(x) + 0.5f;
            RgbaF dst{};

            // 1. Outer rounded keycap border (smooth anti-aliased silhouette)
            const float d_outer = SdfRoundedRect(px, py, kCenter, kCenter, kOuterHalf, kOuterHalf, kOuterRad);
            const float cov_outer = std::clamp(0.5f - d_outer, 0.0f, 1.0f);
            if (cov_outer <= 0.0f) {
                pixels[y * kSize + x] = 0;
                continue;
            }
            BlendOver(dst, outer_border, cov_outer);

            // 2. Inner highlight rim
            const float d_rim = SdfRoundedRect(px, py, kCenter, kCenter, kRimHalf, kRimHalf, kRimRad);
            const float cov_rim = std::clamp(0.5f - d_rim, 0.0f, 1.0f);
            if (cov_rim > 0.0f) {
                BlendOver(dst, inner_rim, cov_rim);
            }

            // 3. Inner keycap face with subtle top-to-bottom depth gradient
            const float d_face = SdfRoundedRect(px, py, kCenter, kCenter, face_half, face_half, face_rad);
            const float cov_face = std::clamp(0.5f - d_face, 0.0f, 1.0f);
            if (cov_face > 0.0f) {
                BlendOver(dst, face_col, cov_face);
            }

            // 4. Subtle glyph drop shadow + 2x supersampled glyph
            if (y >= 2) {
                const float cov_sh = glyph_mask[static_cast<size_t>((y - 2) * kSize + x)];
                if (cov_sh > 0.0f) {
                    BlendOver(dst, shadow_color, cov_sh);
                }
            }
            const float cov_glyph = glyph_mask[static_cast<size_t>(y * kSize + x)];
            if (cov_glyph > 0.0f) {
                BlendOver(dst, glyph_color, cov_glyph);
            }

            // 5. Crisp anti-aliased circular Full-Shape badge with contrasting halo ring
            if (is_full_shape) {
                const float d_ring = SdfCircle(px, py, kDotCx, kDotCy, kDotRingRadius);
                const float cov_ring = std::clamp(0.5f - d_ring, 0.0f, 1.0f);
                if (cov_ring > 0.0f) {
                    BlendOver(dst, dot_ring, cov_ring);
                }
                const float d_dot = SdfCircle(px, py, kDotCx, kDotCy, kDotRadius);
                const float cov_dot = std::clamp(0.5f - d_dot, 0.0f, 1.0f);
                if (cov_dot > 0.0f) {
                    BlendOver(dst, dot_color, cov_dot);
                }
            }

            pixels[y * kSize + x] = PackPremulBgra(dst);
        }
    }

    // All-zero monochrome mask so Windows uses the 32-bit DIB's alpha channel exclusively
    std::vector<uint8_t> mask_bits(static_cast<size_t>((kSize / 8) * kSize), 0);
    HBITMAP mask_bmp = CreateBitmap(kSize, kSize, 1, 1, mask_bits.data());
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
