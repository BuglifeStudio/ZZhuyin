#include "tsf/text_service.h"

#include "core/imechlex_dict.h"
#include "core/zdict.h"
#include "tsf/display_attr.h"
#include "tsf/edit_session.h"
#include "tsf/guids.h"
#include "tsf/settings_dlg.h"
#include "tsf/tsf_debug_log.h"
#include "tsf/update_checker_win.h"

#include <inputscope.h>
#include <oleauto.h>
#include <wtsapi32.h>
#include <cwchar>
#include <filesystem>
#include <string>
#include <vector>

namespace zzhuyin::tsf {

extern HINSTANCE g_hInst;
extern void DllAddRef();
extern void DllRelease();

namespace {

const char* SessionEventName(WPARAM event_type) {
    switch (event_type) {
    case WTS_CONSOLE_CONNECT: return "WTS_CONSOLE_CONNECT";
    case WTS_CONSOLE_DISCONNECT: return "WTS_CONSOLE_DISCONNECT";
    case WTS_REMOTE_CONNECT: return "WTS_REMOTE_CONNECT";
    case WTS_REMOTE_DISCONNECT: return "WTS_REMOTE_DISCONNECT";
    case WTS_SESSION_LOCK: return "WTS_SESSION_LOCK";
    case WTS_SESSION_UNLOCK: return "WTS_SESSION_UNLOCK";
    default: return "WTS_OTHER";
    }
}

uint16_t ReadAsyncModifiers() {
    uint16_t m = 0;
    if (GetAsyncKeyState(VK_SHIFT) & 0x8000)   m |= zzhuyin::mod::kShift;
    if (GetAsyncKeyState(VK_CONTROL) & 0x8000) m |= zzhuyin::mod::kControl;
    if (GetAsyncKeyState(VK_MENU) & 0x8000)    m |= zzhuyin::mod::kAlt;
    return m;
}

std::filesystem::path GetModuleDirectory(HINSTANCE hInst) {
    wchar_t buf[MAX_PATH] = {};
    const DWORD len = GetModuleFileNameW(hInst, buf, MAX_PATH);
    if (len == 0 || len >= MAX_PATH) {
        return {};
    }
    return std::filesystem::path(buf).parent_path();
}

std::filesystem::path GetWindowsDirectoryPath() {
    wchar_t buf[MAX_PATH] = {};
    const UINT len = GetWindowsDirectoryW(buf, MAX_PATH);
    if (len == 0 || len >= MAX_PATH) {
        return {};
    }
    return std::filesystem::path(buf);
}

std::filesystem::path GetSystemDirectoryPath() {
    wchar_t buf[MAX_PATH] = {};
    const UINT len = GetSystemDirectoryW(buf, MAX_PATH);
    if (len == 0 || len >= MAX_PATH) {
        return {};
    }
    return std::filesystem::path(buf);
}

std::u16string ConvertToSimplified(const std::u16string& text) {
    if (text.empty()) return text;
    const wchar_t* src = reinterpret_cast<const wchar_t*>(text.data());
    const int src_len = static_cast<int>(text.size());
    const int req = LCMapStringEx(
        L"zh-TW", LCMAP_SIMPLIFIED_CHINESE,
        src, src_len, nullptr, 0, nullptr, nullptr, 0);
    if (req <= 0) return text;

    std::u16string out(static_cast<size_t>(req), u'\0');
    const int written = LCMapStringEx(
        L"zh-TW", LCMAP_SIMPLIFIED_CHINESE,
        src, src_len,
        reinterpret_cast<wchar_t*>(out.data()), req,
        nullptr, nullptr, 0);
    if (written <= 0) return text;
    out.resize(static_cast<size_t>(written));
    return out;
}

zzhuyin::EngineOutput ApplyOutputScript(
    const zzhuyin::EngineOutput& in, bool to_simplified) {
    if (!to_simplified) return in;
    zzhuyin::EngineOutput out = in;
    if (!out.commit_text.empty()) {
        out.commit_text = ConvertToSimplified(out.commit_text);
    }
    if (!out.composition.empty()) {
        out.composition = ConvertToSimplified(out.composition);
    }
    if (out.candidates.active) {
        for (auto& item : out.candidates.page_items) {
            item = ConvertToSimplified(item);
        }
    }
    return out;
}

bool IsPasswordInputScope(InputScope scope) {
    switch (scope) {
    case IS_PASSWORD:
    case IS_NUMERIC_PASSWORD:
    case IS_ALPHANUMERIC_PIN:
    case IS_NUMERIC_PIN:
        return true;
    default:
        return false;
    }
}

bool IsContextInputScopePassword(ITfContext* context, TfClientId client_id) {
    if (!context || client_id == TF_CLIENTID_NULL) return false;
    bool is_password = false;
    auto* session = new (std::nothrow) CallbackEditSession(
        [context, &is_password](TfEditCookie ec) -> HRESULT {
            TF_SELECTION sel{};
            ULONG fetched = 0;
            if (FAILED(context->GetSelection(ec, TF_DEFAULT_SELECTION, 1, &sel, &fetched)) ||
                fetched == 0 || !sel.range) {
                return S_OK;
            }
            ITfReadOnlyProperty* prop = nullptr;
            if (SUCCEEDED(context->GetAppProperty(kGuidPropInputScope, &prop)) && prop) {
                VARIANT var{};
                VariantInit(&var);
                if (SUCCEEDED(prop->GetValue(ec, sel.range, &var)) &&
                    var.vt == VT_UNKNOWN && var.punkVal) {
                    ITfInputScope* input_scope = nullptr;
                    if (SUCCEEDED(var.punkVal->QueryInterface(
                            IID_ITfInputScope, reinterpret_cast<void**>(&input_scope))) &&
                        input_scope) {
                        InputScope* scopes = nullptr;
                        UINT count = 0;
                        if (SUCCEEDED(input_scope->GetInputScopes(&scopes, &count)) && scopes) {
                            for (UINT i = 0; i < count; ++i) {
                                if (IsPasswordInputScope(scopes[i])) {
                                    is_password = true;
                                    break;
                                }
                            }
                            CoTaskMemFree(scopes);
                        }
                        input_scope->Release();
                    }
                }
                VariantClear(&var);
                prop->Release();
            }
            sel.range->Release();
            return S_OK;
        });
    if (!session) return false;
    HRESULT hr_session = E_FAIL;
    context->RequestEditSession(client_id, session, TF_ES_SYNC | TF_ES_READ, &hr_session);
    session->Release();
    return is_password;
}

bool IsContextKeyboardDisabled(ITfContext* context) {
    if (!context) return false;
    ITfCompartmentMgr* comp_mgr = nullptr;
    if (FAILED(context->QueryInterface(
            IID_ITfCompartmentMgr, reinterpret_cast<void**>(&comp_mgr))) || !comp_mgr) {
        return false;
    }
    bool disabled = false;
    ITfCompartment* comp = nullptr;
    if (SUCCEEDED(comp_mgr->GetCompartment(GUID_COMPARTMENT_KEYBOARD_DISABLED, &comp)) && comp) {
        VARIANT var{};
        VariantInit(&var);
        if (SUCCEEDED(comp->GetValue(&var)) && var.vt == VT_I4 && var.lVal != 0) {
            disabled = true;
        }
        VariantClear(&var);
        comp->Release();
    }
    comp_mgr->Release();
    return disabled;
}

bool IsPasswordEditHwnd(HWND hwnd) {
    if (!hwnd || !IsWindow(hwnd)) return false;
    wchar_t cls[64] = {};
    if (GetClassNameW(hwnd, cls, 64) <= 0) return false;
    const bool is_edit =
        (_wcsicmp(cls, L"Edit") == 0) ||
        (_wcsnicmp(cls, L"RichEdit", 8) == 0);
    if (!is_edit) return false;
    const LONG_PTR style = GetWindowLongPtrW(hwnd, GWL_STYLE);
    if ((style & ES_PASSWORD) != 0) return true;
    return SendMessageW(hwnd, EM_GETPASSWORDCHAR, 0, 0) != 0;
}

} // namespace

TextService::TextService() {
    DllAddRef();
}

TextService::~TextService() {
    if (composition_) {
        composition_->Release();
        composition_ = nullptr;
    }
    if (active_context_) {
        active_context_->Release();
        active_context_ = nullptr;
    }
    DllRelease();
}

STDMETHODIMP TextService::QueryInterface(REFIID riid, void** ppvObj) {
    if (!ppvObj) return E_INVALIDARG;
    *ppvObj = nullptr;

    if (IsEqualIID(riid, IID_IUnknown) ||
        IsEqualIID(riid, IID_ITfTextInputProcessor) ||
        IsEqualIID(riid, IID_ITfTextInputProcessorEx)) {
        *ppvObj = static_cast<ITfTextInputProcessorEx*>(this);
    } else if (IsEqualIID(riid, IID_ITfThreadMgrEventSink)) {
        *ppvObj = static_cast<ITfThreadMgrEventSink*>(this);
    } else if (IsEqualIID(riid, IID_ITfKeyEventSink)) {
        *ppvObj = static_cast<ITfKeyEventSink*>(this);
    } else if (IsEqualIID(riid, IID_ITfCompositionSink)) {
        *ppvObj = static_cast<ITfCompositionSink*>(this);
    } else if (IsEqualIID(riid, IID_ITfDisplayAttributeProvider)) {
        *ppvObj = static_cast<ITfDisplayAttributeProvider*>(this);
    } else if (IsEqualIID(riid, IID_ITfCompartmentEventSink)) {
        *ppvObj = static_cast<ITfCompartmentEventSink*>(this);
    } else if (IsEqualIID(riid, IID_ITfFunction) || IsEqualIID(riid, IID_ITfFnConfigure)) {
        *ppvObj = static_cast<ITfFnConfigure*>(this);
    } else {
        return E_NOINTERFACE;
    }

    AddRef();
    return S_OK;
}

STDMETHODIMP_(ULONG) TextService::AddRef() {
    return static_cast<ULONG>(++ref_count_);
}

STDMETHODIMP_(ULONG) TextService::Release() {
    const long count = --ref_count_;
    if (count == 0) {
        delete this;
    }
    return static_cast<ULONG>(count);
}

STDMETHODIMP TextService::Activate(ITfThreadMgr* ptim, TfClientId tid) {
    return ActivateEx(ptim, tid, 0);
}

STDMETHODIMP TextService::ActivateEx(ITfThreadMgr* ptim, TfClientId tid, DWORD dwFlags) {
    if (!ptim) return E_INVALIDARG;

    thread_mgr_ = ptim;
    thread_mgr_->AddRef();
    client_id_ = tid;

    InitDictionary();
    config_ = ConfigStore::Load();
    engine_ = std::make_unique<zzhuyin::ZhuyinEngine>(*dict_, config_.engine);

    InitDisplayAttributeAtom();

    if (!InitThreadMgrEventSink()) {
        Deactivate();
        return E_FAIL;
    }
    if (!InitKeyEventSink()) {
        Deactivate();
        return E_FAIL;
    }

    candidate_wnd_.Create(g_hInst);
    candidate_wnd_.SetOrientation(config_.engine.orientation);
    candidate_wnd_.SetFontSizePt(config_.ui.font_size_pt);
    candidate_wnd_.SetFontFamily(config_.ui.font_family);
    candidate_wnd_.SetColors(
        config_.ui.light_bg_rgb,
        config_.ui.light_text_rgb,
        config_.ui.dark_bg_rgb,
        config_.ui.dark_text_rgb);
    candidate_wnd_.SetAppearance(
        config_.ui.appearance_style,
        config_.ui.custom_bg_rgb,
        config_.ui.custom_text_rgb,
        config_.ui.custom_sel_bg_rgb);
    candidate_wnd_.SetDarkTheme(config_.ui.dark_theme);
    candidate_wnd_.SetSelectCallback([this](size_t page_offset) {
        OnCandidateMouseSelect(page_offset);
    });

    symbol_wnd_.Create(g_hInst);
    symbol_wnd_.SetDarkTheme(config_.ui.dark_theme);
    symbol_wnd_.SetSymbolCallback([this](char16_t sym) {
        OnSymbolMouseSelect(sym);
    });
    symbol_wnd_.SetCloseCallback([this]() {
        OnSymbolKeyboardClose();
    });

    InitOpenCloseCompartment();
    InitLangBar();
    InitUIElementMgr();
    InitSessionNotification();

    // If a document already has focus when ActivateEx is called (common in Start Menu / UWP),
    // bind active_context_ immediately so keystrokes and candidate positioning work on first key.
    RefreshFocusContext();
    if (active_context_) {
        UpdatePasswordMode(active_context_);
    }

    TsfDebugLog::IsEnabled(/*force_refresh=*/true);
    TsfDebugLog::Writef(
        "ActivateEx: flags=0x%lx active_ctx=%d native=%d pwd=%d dis=%d session_notif=%d",
        static_cast<unsigned long>(dwFlags),
        active_context_ ? 1 : 0,
        engine_ ? (engine_->IsNativeMode() ? 1 : 0) : -1,
        in_password_context_ ? 1 : 0,
        in_disabled_context_ ? 1 : 0,
        session_notif_registered_ ? 1 : 0);

    MaybeAutoCheckUpdateOnStartup(dwFlags);

    return S_OK;
}

STDMETHODIMP TextService::Deactivate() {
    TsfDebugLog::Writef("Deactivate");
    UninitSessionNotification();
    DetachContextDisabledSink();
    in_disabled_context_ = false;
    in_password_context_ = false;
    restore_native_after_password_ = false;

    if (active_context_) {
        TerminateComposition(active_context_);
        active_context_->Release();
        active_context_ = nullptr;
    }

    UninitUIElementMgr();
    UninitLangBar();
    UninitOpenCloseCompartment();
    symbol_wnd_.Destroy();
    candidate_wnd_.Destroy();
    UninitKeyEventSink();
    UninitThreadMgrEventSink();

    engine_.reset();

    if (composition_) {
        composition_->Release();
        composition_ = nullptr;
    }
    if (thread_mgr_) {
        thread_mgr_->Release();
        thread_mgr_ = nullptr;
    }
    client_id_ = TF_CLIENTID_NULL;
    return S_OK;
}

bool TextService::InitDictionary() {
    auto safe_exists = [](const std::filesystem::path& p) -> bool {
        if (p.empty()) return false;
        std::error_code ec;
        return std::filesystem::exists(p, ec) && !ec;
    };

    try {
        const auto dll_dir = GetModuleDirectory(g_hInst);
        const auto win_dir = GetWindowsDirectoryPath();
        const auto sys_dir = GetSystemDirectoryPath();

        auto try_load_imd = [&](const std::filesystem::path& imd_path) -> bool {
            if (!safe_exists(imd_path)) return false;
            auto imd = std::make_unique<zzhuyin::ImechlexDictionary>();
            if (!imd->LoadImechlex(imd_path)) return false;

            const std::vector<std::pair<std::filesystem::path, std::filesystem::path>> assoc_candidates = {
                {dll_dir / L"lcptr.tbl", dll_dir / L"lcphrase.tbl"},
                {dll_dir / L".." / L"lcptr.tbl", dll_dir / L".." / L"lcphrase.tbl"},
                {dll_dir / L".." / L"targets" / L"lcptr.tbl", dll_dir / L".." / L"targets" / L"lcphrase.tbl"},
                {sys_dir / L"lcptr.tbl", sys_dir / L"lcphrase.tbl"},
            };
            for (const auto& [ptr_p, phr_p] : assoc_candidates) {
                if (safe_exists(ptr_p) && safe_exists(phr_p)) {
                    if (imd->LoadAssociateTables(ptr_p, phr_p)) break;
                }
            }
            dict_ = std::move(imd);
            return true;
        };

        auto try_load_zdict = [&](const std::filesystem::path& zdict_path) -> bool {
            if (!safe_exists(zdict_path)) return false;
            auto zd = std::make_unique<zzhuyin::ZDictDictionary>();
            if (!zd->Load(zdict_path)) return false;
            dict_ = std::move(zd);
            return true;
        };

        // 1. Local IMTCPH.IMD in DLL directory (AppContainer-safe, no parent traversal first)
        for (const auto& path : {
                dll_dir / L"DICTS" / L"IMTCPH.IMD",
                dll_dir / L"IMTCPH.IMD"}) {
            if (try_load_imd(path)) return true;
        }

        // 2. Local standalone zzhuyin.zdict in DLL directory (standard installed layout)
        for (const auto& path : {
                dll_dir / L"zzhuyin.zdict",
                dll_dir / L"DICTS" / L"zzhuyin.zdict"}) {
            if (try_load_zdict(path)) return true;
        }

        // 3. Parent directory fallbacks (e.g. x86\zzhuyin_tsf.dll sharing ..\zzhuyin.zdict or dev layout)
        for (const auto& path : {
                dll_dir / L".." / L"zzhuyin.zdict",
                dll_dir / L".." / L"DICTS" / L"IMTCPH.IMD",
                dll_dir / L".." / L"targets" / L"DICTS" / L"IMTCPH.IMD"}) {
            if (path.extension() == L".zdict") {
                if (try_load_zdict(path)) return true;
            } else {
                if (try_load_imd(path)) return true;
            }
        }

        // 4. System Windows IME IMTCPH.IMD fallback
        if (try_load_imd(win_dir / L"IME" / L"IMETC10" / L"DICTS" / L"IMTCPH.IMD")) {
            return true;
        }
    } catch (...) {
        // Never allow filesystem or I/O exceptions to escape ActivateEx in AppContainer hosts
    }

    // Fallback to empty dictionary so engine_ always has a valid reference
    dict_ = std::make_unique<zzhuyin::ZDictDictionary>();
    return false;
}

bool TextService::InitDisplayAttributeAtom() {
    ITfCategoryMgr* cat_mgr = nullptr;
    if (FAILED(CoCreateInstance(
            CLSID_TF_CategoryMgr, nullptr, CLSCTX_INPROC_SERVER,
            IID_ITfCategoryMgr, reinterpret_cast<void**>(&cat_mgr)))) {
        return false;
    }
    const HRESULT hr = cat_mgr->RegisterGUID(kGuidDisplayAttributeInput, &display_attr_atom_);
    cat_mgr->Release();
    return SUCCEEDED(hr);
}

bool TextService::InitThreadMgrEventSink() {
    ITfSource* source = nullptr;
    if (FAILED(thread_mgr_->QueryInterface(IID_ITfSource, reinterpret_cast<void**>(&source)))) {
        return false;
    }
    const HRESULT hr = source->AdviseSink(
        IID_ITfThreadMgrEventSink,
        static_cast<ITfThreadMgrEventSink*>(this),
        &thread_mgr_sink_cookie_);
    source->Release();
    return SUCCEEDED(hr);
}

void TextService::UninitThreadMgrEventSink() {
    if (thread_mgr_ && thread_mgr_sink_cookie_ != TF_INVALID_COOKIE) {
        ITfSource* source = nullptr;
        if (SUCCEEDED(thread_mgr_->QueryInterface(IID_ITfSource, reinterpret_cast<void**>(&source)))) {
            source->UnadviseSink(thread_mgr_sink_cookie_);
            source->Release();
        }
        thread_mgr_sink_cookie_ = TF_INVALID_COOKIE;
    }
}

bool TextService::InitKeyEventSink() {
    ITfKeystrokeMgr* ks_mgr = nullptr;
    if (FAILED(thread_mgr_->QueryInterface(IID_ITfKeystrokeMgr, reinterpret_cast<void**>(&ks_mgr)))) {
        return false;
    }
    const HRESULT hr = ks_mgr->AdviseKeyEventSink(
        client_id_, static_cast<ITfKeyEventSink*>(this), TRUE);
    if (SUCCEEDED(hr)) {
        TF_PRESERVEDKEY pk{};
        pk.uVKey = VK_SPACE;
        pk.uModifiers = TF_MOD_CONTROL;
        constexpr wchar_t kDesc[] = L"Toggle Chinese/English";
        ks_mgr->PreserveKey(
            client_id_, kGuidPreservedKeyToggleNative, &pk,
            kDesc, static_cast<ULONG>(wcslen(kDesc)));

        TF_PRESERVEDKEY pk_full{};
        pk_full.uVKey = VK_SPACE;
        pk_full.uModifiers = TF_MOD_SHIFT;
        constexpr wchar_t kFullDesc[] = L"Toggle Full/Half Shape";
        ks_mgr->PreserveKey(
            client_id_, kGuidPreservedKeyToggleFullShape, &pk_full,
            kFullDesc, static_cast<ULONG>(wcslen(kFullDesc)));

        TF_PRESERVEDKEY pk_sym{};
        pk_sym.uVKey = VK_OEM_COMMA;
        pk_sym.uModifiers = TF_MOD_CONTROL | TF_MOD_ALT;
        constexpr wchar_t kSymDesc[] = L"Toggle Symbol Keyboard";
        ks_mgr->PreserveKey(
            client_id_, kGuidPreservedKeySymbolKeyboard, &pk_sym,
            kSymDesc, static_cast<ULONG>(wcslen(kSymDesc)));
    }
    ks_mgr->Release();
    if (SUCCEEDED(hr)) {
        SyncShiftPreservedKeys();
    }
    return SUCCEEDED(hr);
}

void TextService::SyncShiftPreservedKeys() {
    if (!thread_mgr_ || client_id_ == TF_CLIENTID_NULL) return;
    ITfKeystrokeMgr* ks_mgr = nullptr;
    if (FAILED(thread_mgr_->QueryInterface(
            IID_ITfKeystrokeMgr, reinterpret_cast<void**>(&ks_mgr))) || !ks_mgr) {
        return;
    }

    TF_PRESERVEDKEY pk_lshift{};
    pk_lshift.uVKey = VK_SHIFT;
    pk_lshift.uModifiers = TF_MOD_LSHIFT | TF_MOD_ON_KEYUP;

    const bool want_lshift = config_.engine.left_shift_toggle_mode;
    if (want_lshift && !lshift_preserved_) {
        constexpr wchar_t kDesc[] = L"Toggle Chinese/English (Left Shift)";
        if (SUCCEEDED(ks_mgr->PreserveKey(
                client_id_, kGuidPreservedKeyToggleLeftShift, &pk_lshift,
                kDesc, static_cast<ULONG>(wcslen(kDesc))))) {
            lshift_preserved_ = true;
        }
    } else if (!want_lshift && lshift_preserved_) {
        ks_mgr->UnpreserveKey(kGuidPreservedKeyToggleLeftShift, &pk_lshift);
        lshift_preserved_ = false;
    }

    TF_PRESERVEDKEY pk_rshift{};
    pk_rshift.uVKey = VK_SHIFT;
    pk_rshift.uModifiers = TF_MOD_RSHIFT | TF_MOD_ON_KEYUP;

    const bool want_rshift = config_.engine.right_shift_toggle_mode;
    if (want_rshift && !rshift_preserved_) {
        constexpr wchar_t kDesc[] = L"Toggle Chinese/English (Right Shift)";
        if (SUCCEEDED(ks_mgr->PreserveKey(
                client_id_, kGuidPreservedKeyToggleRightShift, &pk_rshift,
                kDesc, static_cast<ULONG>(wcslen(kDesc))))) {
            rshift_preserved_ = true;
        }
    } else if (!want_rshift && rshift_preserved_) {
        ks_mgr->UnpreserveKey(kGuidPreservedKeyToggleRightShift, &pk_rshift);
        rshift_preserved_ = false;
    }

    ks_mgr->Release();
}

void TextService::UninitKeyEventSink() {
    if (thread_mgr_ && client_id_ != TF_CLIENTID_NULL) {
        ITfKeystrokeMgr* ks_mgr = nullptr;
        if (SUCCEEDED(thread_mgr_->QueryInterface(IID_ITfKeystrokeMgr, reinterpret_cast<void**>(&ks_mgr)))) {
            if (lshift_preserved_) {
                TF_PRESERVEDKEY pk_lshift{};
                pk_lshift.uVKey = VK_SHIFT;
                pk_lshift.uModifiers = TF_MOD_LSHIFT | TF_MOD_ON_KEYUP;
                ks_mgr->UnpreserveKey(kGuidPreservedKeyToggleLeftShift, &pk_lshift);
                lshift_preserved_ = false;
            }
            if (rshift_preserved_) {
                TF_PRESERVEDKEY pk_rshift{};
                pk_rshift.uVKey = VK_SHIFT;
                pk_rshift.uModifiers = TF_MOD_RSHIFT | TF_MOD_ON_KEYUP;
                ks_mgr->UnpreserveKey(kGuidPreservedKeyToggleRightShift, &pk_rshift);
                rshift_preserved_ = false;
            }

            TF_PRESERVEDKEY pk{};
            pk.uVKey = VK_SPACE;
            pk.uModifiers = TF_MOD_CONTROL;
            ks_mgr->UnpreserveKey(kGuidPreservedKeyToggleNative, &pk);

            TF_PRESERVEDKEY pk_full{};
            pk_full.uVKey = VK_SPACE;
            pk_full.uModifiers = TF_MOD_SHIFT;
            ks_mgr->UnpreserveKey(kGuidPreservedKeyToggleFullShape, &pk_full);

            TF_PRESERVEDKEY pk_sym{};
            pk_sym.uVKey = VK_OEM_COMMA;
            pk_sym.uModifiers = TF_MOD_CONTROL | TF_MOD_ALT;
            ks_mgr->UnpreserveKey(kGuidPreservedKeySymbolKeyboard, &pk_sym);

            ks_mgr->UnadviseKeyEventSink(client_id_);
            ks_mgr->Release();
        }
    }
}

void TextService::InitOpenCloseCompartment() {
    if (!thread_mgr_ || open_close_comp_) return;

    ITfCompartmentMgr* comp_mgr = nullptr;
    if (FAILED(thread_mgr_->QueryInterface(
            IID_ITfCompartmentMgr, reinterpret_cast<void**>(&comp_mgr))) || !comp_mgr) {
        return;
    }

    if (SUCCEEDED(comp_mgr->GetCompartment(
            GUID_COMPARTMENT_KEYBOARD_OPENCLOSE, &open_close_comp_)) && open_close_comp_) {
        SyncOpenCloseCompartment();

        ITfSource* source = nullptr;
        if (SUCCEEDED(open_close_comp_->QueryInterface(
                IID_ITfSource, reinterpret_cast<void**>(&source))) && source) {
            source->AdviseSink(
                IID_ITfCompartmentEventSink,
                static_cast<ITfCompartmentEventSink*>(this),
                &open_close_sink_cookie_);
            source->Release();
        }
    }
    comp_mgr->Release();
}

void TextService::UninitOpenCloseCompartment() {
    if (!open_close_comp_) return;
    if (open_close_sink_cookie_ != TF_INVALID_COOKIE) {
        ITfSource* source = nullptr;
        if (SUCCEEDED(open_close_comp_->QueryInterface(
                IID_ITfSource, reinterpret_cast<void**>(&source))) && source) {
            source->UnadviseSink(open_close_sink_cookie_);
            source->Release();
        }
        open_close_sink_cookie_ = TF_INVALID_COOKIE;
    }
    open_close_comp_->Release();
    open_close_comp_ = nullptr;
}

void TextService::SyncOpenCloseCompartment() {
    if (!open_close_comp_ || !engine_ || updating_compartment_) return;
    updating_compartment_ = true;
    VARIANT var{};
    var.vt = VT_I4;
    var.lVal = engine_->IsNativeMode() ? 1 : 0;
    open_close_comp_->SetValue(client_id_, &var);
    updating_compartment_ = false;
}

void TextService::RefreshOpenCloseCompartment() {
    if (!open_close_comp_ || !engine_ || updating_compartment_) return;
    VARIANT var{};
    VariantInit(&var);
    const HRESULT hr = open_close_comp_->GetValue(&var);
    if (SUCCEEDED(hr) && var.vt == VT_I4) {
        const bool comp_native = (var.lVal != 0);
        if (in_password_context_) {
            if (comp_native) {
                SyncOpenCloseCompartment();
            }
        } else if (engine_->IsNativeMode() != comp_native) {
            TsfDebugLog::Writef(
                "RefreshOpenCloseCompartment: native %d -> %d",
                engine_->IsNativeMode() ? 1 : 0,
                comp_native ? 1 : 0);
            engine_->SetNativeMode(comp_native);
            candidate_wnd_.Hide();
            EndUIElement();
            if (active_context_) {
                TerminateComposition(active_context_);
            }
            if (lang_bar_btn_) {
                lang_bar_btn_->NotifyUpdate();
            }
        }
    } else if (SUCCEEDED(hr) && var.vt == VT_EMPTY) {
        TsfDebugLog::Writef("RefreshOpenCloseCompartment: VT_EMPTY, re-syncing compartment");
        SyncOpenCloseCompartment();
    }
    VariantClear(&var);
}

void TextService::RefreshFocusContext() {
    if (!thread_mgr_) return;
    ITfDocumentMgr* focus_doc = nullptr;
    ITfContext* top_ctx = nullptr;
    if (SUCCEEDED(thread_mgr_->GetFocus(&focus_doc)) && focus_doc) {
        focus_doc->GetTop(&top_ctx);
        focus_doc->Release();
    }
    if (top_ctx != active_context_) {
        DetachContextDisabledSink();
        if (active_context_) {
            if (composition_) {
                TerminateComposition(active_context_);
            }
            active_context_->Release();
            active_context_ = nullptr;
        }
        active_context_ = top_ctx;
        if (active_context_) {
            AttachContextDisabledSink(active_context_);
        }
    } else if (top_ctx) {
        top_ctx->Release();
    }
}

void TextService::InitSessionNotification() {
    if (session_hwnd_) return;

    constexpr wchar_t kSessionClassName[] = L"ZZhuyinTsfSessionSink";
    WNDCLASSEXW existing{};
    existing.cbSize = sizeof(existing);
    if (!GetClassInfoExW(g_hInst, kSessionClassName, &existing)) {
        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(wc);
        wc.lpfnWndProc = &TextService::SessionWndProc;
        wc.hInstance = g_hInst;
        wc.lpszClassName = kSessionClassName;
        RegisterClassExW(&wc);
    }

    session_hwnd_ = CreateWindowExW(
        0, kSessionClassName, L"", WS_POPUP,
        0, 0, 0, 0, nullptr, nullptr, g_hInst, this);
    if (!session_hwnd_) return;

    wtsapi_module_ = LoadLibraryW(L"wtsapi32.dll");
    if (!wtsapi_module_) return;

    using RegisterFn = BOOL(WINAPI*)(HWND, DWORD);
    auto reg_fn = reinterpret_cast<RegisterFn>(
        GetProcAddress(wtsapi_module_, "WTSRegisterSessionNotification"));
    if (reg_fn && reg_fn(session_hwnd_, NOTIFY_FOR_THIS_SESSION)) {
        session_notif_registered_ = true;
    }
}

void TextService::UninitSessionNotification() {
    if (session_notif_registered_ && session_hwnd_ && wtsapi_module_) {
        using UnregisterFn = BOOL(WINAPI*)(HWND);
        auto unreg_fn = reinterpret_cast<UnregisterFn>(
            GetProcAddress(wtsapi_module_, "WTSUnRegisterSessionNotification"));
        if (unreg_fn) {
            unreg_fn(session_hwnd_);
        }
    }
    session_notif_registered_ = false;
    if (wtsapi_module_) {
        FreeLibrary(wtsapi_module_);
        wtsapi_module_ = nullptr;
    }
    if (session_hwnd_) {
        DestroyWindow(session_hwnd_);
        session_hwnd_ = nullptr;
    }
}

LRESULT CALLBACK TextService::SessionWndProc(
    HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
        if (cs && cs->lpCreateParams) {
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
        }
        return TRUE;
    }
    if (msg == WM_WTSSESSION_CHANGE) {
        auto* self = reinterpret_cast<TextService*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        if (self) {
            self->HandleSessionChange(wParam);
        }
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

void TextService::HandleSessionChange(WPARAM event_type) {
    const bool is_disconnect_or_lock =
        (event_type == WTS_REMOTE_DISCONNECT ||
         event_type == WTS_CONSOLE_DISCONNECT ||
         event_type == WTS_SESSION_LOCK);
    const bool is_connect_or_unlock =
        (event_type == WTS_REMOTE_CONNECT ||
         event_type == WTS_CONSOLE_CONNECT ||
         event_type == WTS_SESSION_UNLOCK);
    if (!is_disconnect_or_lock && !is_connect_or_unlock) {
        return;
    }

    TsfDebugLog::IsEnabled(/*force_refresh=*/true);
    TsfDebugLog::Writef(
        "SessionChange: event=%s(%u) active_ctx=%d comp=%d native=%d pwd=%d",
        SessionEventName(event_type),
        static_cast<unsigned int>(event_type),
        active_context_ ? 1 : 0,
        composition_ ? 1 : 0,
        engine_ ? (engine_->IsNativeMode() ? 1 : 0) : -1,
        in_password_context_ ? 1 : 0);

    if (engine_) {
        engine_->Reset();
        engine_->SetSymbolKeyboardActive(false);
    }
    candidate_wnd_.Hide();
    EndUIElement();
    symbol_wnd_.Hide();

    if (composition_) {
        if (active_context_) {
            TerminateComposition(active_context_);
        }
        if (composition_) {
            composition_->Release();
            composition_ = nullptr;
        }
    }

    if (is_connect_or_unlock) {
        RefreshFocusContext();
        UpdatePasswordMode(active_context_);
        RefreshOpenCloseCompartment();
        if (lang_bar_btn_) {
            lang_bar_btn_->NotifyUpdate();
        }
        TsfDebugLog::Writef(
            "SessionChange(recovered): active_ctx=%d native=%d pwd=%d dis=%d",
            active_context_ ? 1 : 0,
            engine_ ? (engine_->IsNativeMode() ? 1 : 0) : -1,
            in_password_context_ ? 1 : 0,
            in_disabled_context_ ? 1 : 0);
    }
}

STDMETHODIMP TextService::OnChange(REFGUID rguid) {
    if (IsEqualGUID(rguid, GUID_COMPARTMENT_KEYBOARD_DISABLED) ||
        IsEqualGUID(rguid, GUID_COMPARTMENT_EMPTYCONTEXT)) {
        UpdatePasswordMode(active_context_);
        TsfDebugLog::Writef(
            "OnChange(disabled/empty): active_ctx=%d pwd=%d dis=%d native=%d",
            active_context_ ? 1 : 0,
            in_password_context_ ? 1 : 0,
            in_disabled_context_ ? 1 : 0,
            engine_ ? (engine_->IsNativeMode() ? 1 : 0) : -1);
        return S_OK;
    }
    if (updating_compartment_ || !open_close_comp_ || !engine_) {
        return S_OK;
    }
    if (IsEqualGUID(rguid, GUID_COMPARTMENT_KEYBOARD_OPENCLOSE)) {
        VARIANT var{};
        if (SUCCEEDED(open_close_comp_->GetValue(&var)) && var.vt == VT_I4) {
            const bool is_native = (var.lVal != 0);
            TsfDebugLog::Writef(
                "OnChange(OPENCLOSE): comp_native=%d cur_native=%d pwd=%d",
                is_native ? 1 : 0,
                engine_->IsNativeMode() ? 1 : 0,
                in_password_context_ ? 1 : 0);
            if (in_password_context_ && is_native) {
                SyncOpenCloseCompartment();
                return S_OK;
            }
            if (engine_->IsNativeMode() != is_native) {
                engine_->SetNativeMode(is_native);
                candidate_wnd_.Hide();
                EndUIElement();
                if (active_context_) {
                    TerminateComposition(active_context_);
                }
                if (lang_bar_btn_) {
                    lang_bar_btn_->NotifyUpdate();
                }
            }
        }
    }
    return S_OK;
}

void TextService::AttachContextDisabledSink(ITfContext* context) {
    DetachContextDisabledSink();
    if (!context) return;

    ITfCompartmentMgr* comp_mgr = nullptr;
    if (FAILED(context->QueryInterface(
            IID_ITfCompartmentMgr, reinterpret_cast<void**>(&comp_mgr))) || !comp_mgr) {
        return;
    }
    if (SUCCEEDED(comp_mgr->GetCompartment(
            GUID_COMPARTMENT_KEYBOARD_DISABLED, &ctx_disabled_comp_)) && ctx_disabled_comp_) {
        ITfSource* source = nullptr;
        if (SUCCEEDED(ctx_disabled_comp_->QueryInterface(
                IID_ITfSource, reinterpret_cast<void**>(&source))) && source) {
            source->AdviseSink(
                IID_ITfCompartmentEventSink,
                static_cast<ITfCompartmentEventSink*>(this),
                &ctx_disabled_sink_cookie_);
            source->Release();
        }
    }
    comp_mgr->Release();
}

void TextService::DetachContextDisabledSink() {
    if (!ctx_disabled_comp_) return;
    if (ctx_disabled_sink_cookie_ != TF_INVALID_COOKIE) {
        ITfSource* source = nullptr;
        if (SUCCEEDED(ctx_disabled_comp_->QueryInterface(
                IID_ITfSource, reinterpret_cast<void**>(&source))) && source) {
            source->UnadviseSink(ctx_disabled_sink_cookie_);
            source->Release();
        }
        ctx_disabled_sink_cookie_ = TF_INVALID_COOKIE;
    }
    ctx_disabled_comp_->Release();
    ctx_disabled_comp_ = nullptr;
}

bool TextService::IsPasswordContext(ITfContext* context) const {
    if (context && IsContextInputScopePassword(context, client_id_)) {
        return true;
    }

    HWND hwnd = nullptr;
    if (context) {
        ITfContextView* view = nullptr;
        if (SUCCEEDED(context->GetActiveView(&view)) && view) {
            view->GetWnd(&hwnd);
            view->Release();
        }
    }
    if (!hwnd) {
        hwnd = GetFocus();
    }
    return IsPasswordEditHwnd(hwnd);
}

void TextService::UpdatePasswordMode(ITfContext* context) {
    if (!engine_) return;

    // Keep GUID_COMPARTMENT_KEYBOARD_DISABLED separate from password fields:
    // Chromium/Electron briefly focus disabled contexts during focus transitions.
    // Pass keys through without mutating GUID_COMPARTMENT_KEYBOARD_OPENCLOSE to avoid
    // compartment churn back into the host app.
    in_disabled_context_ = (context != nullptr) && IsContextKeyboardDisabled(context);
    if (in_disabled_context_) {
        candidate_wnd_.Hide();
        symbol_wnd_.Hide();
        EndUIElement();
        if (context) {
            TerminateComposition(context);
        }
    }

    const bool is_password = IsPasswordContext(context);
    if (is_password) {
        if (!in_password_context_) {
            in_password_context_ = true;
            restore_native_after_password_ = engine_->IsNativeMode();
        }
        if (engine_->IsNativeMode()) {
            engine_->SetNativeMode(false);
            candidate_wnd_.Hide();
            symbol_wnd_.Hide();
            if (context) {
                TerminateComposition(context);
            }
            SyncOpenCloseCompartment();
            if (lang_bar_btn_) {
                lang_bar_btn_->NotifyUpdate();
            }
        }
    } else if (in_password_context_) {
        in_password_context_ = false;
        if (restore_native_after_password_) {
            restore_native_after_password_ = false;
            if (!engine_->IsNativeMode()) {
                engine_->SetNativeMode(true);
                SyncOpenCloseCompartment();
                if (lang_bar_btn_) {
                    lang_bar_btn_->NotifyUpdate();
                }
            }
        }
    }
}

void TextService::InitLangBar() {
    if (!thread_mgr_ || lang_bar_btn_) return;

    ITfLangBarItemMgr* mgr = nullptr;
    if (FAILED(thread_mgr_->QueryInterface(
            IID_ITfLangBarItemMgr, reinterpret_cast<void**>(&mgr))) || !mgr) {
        return;
    }

    LangBarCallbacks cbs;
    cbs.is_native = [this]() { return engine_ ? engine_->IsNativeMode() : true; };
    cbs.is_full_shape = [this]() { return engine_ ? engine_->IsFullShapeMode() : false; };
    cbs.is_simplified = [this]() { return config_.engine.output_simplified; };
    cbs.get_config = [this]() {
        config_ = ConfigStore::Load();
        return config_;
    };
    cbs.toggle_native = [this]() {
        if (engine_) {
            engine_->SetNativeMode(!engine_->IsNativeMode());
            candidate_wnd_.Hide();
            SyncOpenCloseCompartment();
        }
    };
    cbs.toggle_full_shape = [this]() {
        if (engine_) {
            engine_->SetFullShapeMode(!engine_->IsFullShapeMode());
        }
    };
    cbs.update_config = [this](const PersistedConfig& cfg) {
        ApplyPersistedConfig(cfg);
        ConfigStore::Save(cfg);
    };
    cbs.open_settings = [this]() {
        OpenSettingsDialog();
    };

    lang_bar_btn_ = new (std::nothrow) LangBarButton(std::move(cbs));
    if (lang_bar_btn_) {
        if (FAILED(mgr->AddItem(lang_bar_btn_))) {
            lang_bar_btn_->Release();
            lang_bar_btn_ = nullptr;
        }
    }
    mgr->Release();
}

void TextService::UninitLangBar() {
    if (!lang_bar_btn_) return;
    if (thread_mgr_) {
        ITfLangBarItemMgr* mgr = nullptr;
        if (SUCCEEDED(thread_mgr_->QueryInterface(
                IID_ITfLangBarItemMgr, reinterpret_cast<void**>(&mgr))) && mgr) {
            mgr->RemoveItem(lang_bar_btn_);
            mgr->Release();
        }
    }
    lang_bar_btn_->Release();
    lang_bar_btn_ = nullptr;
}

void TextService::InitUIElementMgr() {
    if (!thread_mgr_) return;

    ITfThreadMgrEx* tm_ex = nullptr;
    if (SUCCEEDED(thread_mgr_->QueryInterface(
            IID_ITfThreadMgrEx, reinterpret_cast<void**>(&tm_ex))) && tm_ex) {
        DWORD flags = 0;
        if (SUCCEEDED(tm_ex->GetActiveFlags(&flags))) {
            uielement_only_ = ((flags & TF_TMF_UIELEMENTENABLEDONLY) != 0);
        }
        tm_ex->Release();
    }

    thread_mgr_->QueryInterface(
        IID_ITfUIElementMgr, reinterpret_cast<void**>(&ui_element_mgr_));
}

void TextService::UninitUIElementMgr() {
    EndUIElement();
    if (candidate_ui_element_) {
        candidate_ui_element_->Release();
        candidate_ui_element_ = nullptr;
    }
    if (ui_element_mgr_) {
        ui_element_mgr_->Release();
        ui_element_mgr_ = nullptr;
    }
}

void TextService::UpdateUIElement(const CandidateView& view, ITfContext* context) {
    if (!ui_element_mgr_) {
        show_own_candidate_ui_ = !uielement_only_;
        return;
    }

    if (!candidate_ui_element_) {
        candidate_ui_element_ = new (std::nothrow) CandidateListUIElement();
        if (!candidate_ui_element_) return;
    }

    ITfDocumentMgr* doc_mgr = nullptr;
    if (context) {
        context->GetDocumentMgr(&doc_mgr);
    }
    candidate_ui_element_->Update(view, doc_mgr);
    if (doc_mgr) {
        doc_mgr->Release();
    }

    if (ui_element_id_ == TF_INVALID_UIELEMENTID) {
        BOOL show_own = uielement_only_ ? FALSE : TRUE;
        if (SUCCEEDED(ui_element_mgr_->BeginUIElement(
                candidate_ui_element_, &show_own, &ui_element_id_))) {
            show_own_candidate_ui_ = (!uielement_only_) && (show_own != FALSE);
        } else {
            ui_element_id_ = TF_INVALID_UIELEMENTID;
            show_own_candidate_ui_ = !uielement_only_;
        }
    }

    if (ui_element_id_ != TF_INVALID_UIELEMENTID) {
        ui_element_mgr_->UpdateUIElement(ui_element_id_);
    }
}

void TextService::EndUIElement() {
    if (ui_element_mgr_ && ui_element_id_ != TF_INVALID_UIELEMENTID) {
        ui_element_mgr_->EndUIElement(ui_element_id_);
    }
    ui_element_id_ = TF_INVALID_UIELEMENTID;
    if (candidate_ui_element_) {
        candidate_ui_element_->SetShown(false);
    }
    show_own_candidate_ui_ = !uielement_only_;
}

HWND TextService::ResolveHostOwnerHwnd(ITfContext* context) const {
    const DWORD cur_pid = GetCurrentProcessId();
    auto normalize = [cur_pid](HWND hwnd) -> HWND {
        if (!hwnd || !IsWindow(hwnd)) return nullptr;
        DWORD pid = 0;
        GetWindowThreadProcessId(hwnd, &pid);
        if (pid != cur_pid) return nullptr;
        HWND root = GetAncestor(hwnd, GA_ROOT);
        if (root && IsWindow(root)) {
            DWORD root_pid = 0;
            GetWindowThreadProcessId(root, &root_pid);
            if (root_pid == cur_pid) {
                return root;
            }
        }
        return hwnd;
    };

    if (context) {
        ITfContextView* view = nullptr;
        if (SUCCEEDED(context->GetActiveView(&view)) && view) {
            HWND view_hwnd = nullptr;
            if (SUCCEEDED(view->GetWnd(&view_hwnd))) {
                if (HWND h = normalize(view_hwnd)) {
                    view->Release();
                    return h;
                }
            }
            view->Release();
        }
    }

    if (HWND h = normalize(GetFocus())) {
        return h;
    }
    if (HWND h = normalize(GetActiveWindow())) {
        return h;
    }
    if (HWND h = normalize(GetForegroundWindow())) {
        return h;
    }
    return nullptr;
}

void TextService::ApplyPersistedConfig(const PersistedConfig& cfg) {
    const bool script_changed =
        (config_.engine.output_simplified != cfg.engine.output_simplified);
    config_ = cfg;
    if (engine_) {
        engine_->SetConfig(cfg.engine);
    }
    SyncShiftPreservedKeys();
    candidate_wnd_.SetOrientation(cfg.engine.orientation);
    candidate_wnd_.SetFontSizePt(cfg.ui.font_size_pt);
    candidate_wnd_.SetFontFamily(cfg.ui.font_family);
    candidate_wnd_.SetColors(
        cfg.ui.light_bg_rgb,
        cfg.ui.light_text_rgb,
        cfg.ui.dark_bg_rgb,
        cfg.ui.dark_text_rgb);
    candidate_wnd_.SetAppearance(
        cfg.ui.appearance_style,
        cfg.ui.custom_bg_rgb,
        cfg.ui.custom_text_rgb,
        cfg.ui.custom_sel_bg_rgb);
    candidate_wnd_.SetDarkTheme(cfg.ui.dark_theme);
    symbol_wnd_.SetDarkTheme(cfg.ui.dark_theme);
    if (script_changed && lang_bar_btn_) {
        lang_bar_btn_->NotifyUpdate();
    }
}

// ITfThreadMgrEventSink
STDMETHODIMP TextService::OnInitDocumentMgr(ITfDocumentMgr* /*pdim*/) { return S_OK; }
STDMETHODIMP TextService::OnUninitDocumentMgr(ITfDocumentMgr* /*pdim*/) { return S_OK; }
STDMETHODIMP TextService::OnPushContext(ITfContext* /*pic*/) { return S_OK; }
STDMETHODIMP TextService::OnPopContext(ITfContext* /*pic*/) { return S_OK; }

STDMETHODIMP TextService::OnSetFocus(ITfDocumentMgr* pdimFocus, ITfDocumentMgr* pdimPrevFocus) {
    if (engine_) {
        engine_->Reset();
        engine_->SetSymbolKeyboardActive(false);
        ApplyPersistedConfig(ConfigStore::Load());
    }
    candidate_wnd_.Hide();
    EndUIElement();
    symbol_wnd_.Hide();

    DetachContextDisabledSink();
    if (active_context_) {
        if (composition_) {
            TerminateComposition(active_context_);
        }
        active_context_->Release();
        active_context_ = nullptr;
    }
    if (pdimFocus) {
        pdimFocus->GetTop(&active_context_);
    }
    AttachContextDisabledSink(active_context_);
    UpdatePasswordMode(active_context_);
    RefreshOpenCloseCompartment();

    TsfDebugLog::Writef(
        "OnSetFocus(doc): pdim=%p prev=%p active_ctx=%d native=%d pwd=%d dis=%d",
        static_cast<void*>(pdimFocus),
        static_cast<void*>(pdimPrevFocus),
        active_context_ ? 1 : 0,
        engine_ ? (engine_->IsNativeMode() ? 1 : 0) : -1,
        in_password_context_ ? 1 : 0,
        in_disabled_context_ ? 1 : 0);
    return S_OK;
}

// ITfKeyEventSink
STDMETHODIMP TextService::OnSetFocus(BOOL fForeground) {
    if (!fForeground) {
        if (engine_) {
            engine_->Reset();
            engine_->SetSymbolKeyboardActive(false);
        }
        candidate_wnd_.Hide();
        EndUIElement();
        symbol_wnd_.Hide();
    } else {
        RefreshFocusContext();
        UpdatePasswordMode(active_context_);
        RefreshOpenCloseCompartment();
    }
    TsfDebugLog::Writef(
        "OnSetFocus(key): fg=%d active_ctx=%d native=%d pwd=%d dis=%d",
        fForeground ? 1 : 0,
        active_context_ ? 1 : 0,
        engine_ ? (engine_->IsNativeMode() ? 1 : 0) : -1,
        in_password_context_ ? 1 : 0,
        in_disabled_context_ ? 1 : 0);
    return S_OK;
}

zzhuyin::KeyEvent TextService::TranslateKeyEvent(
    WPARAM wParam, LPARAM lParam, bool is_key_up) const {
    zzhuyin::KeyEvent ev{};
    ev.is_key_up = is_key_up;
    ev.timestamp_ms = GetTickCount64();

    UINT vk = static_cast<UINT>(wParam & 0xFFFF);
    const UINT scan_code = static_cast<UINT>((lParam >> 16) & 0xFF);
    const bool is_extended = ((lParam & (1LL << 24)) != 0);

    // TSF sends generic VK_SHIFT / VK_CONTROL; resolve Left/Right via scan code
    if (vk == VK_SHIFT) {
        const UINT mapped = MapVirtualKeyW(scan_code, MAPVK_VSC_TO_VK_EX);
        if (mapped == VK_LSHIFT || mapped == VK_RSHIFT) {
            vk = mapped;
        } else if (!is_key_up) {
            if (GetKeyState(VK_LSHIFT) & 0x8000) {
                vk = VK_LSHIFT;
            } else if (GetKeyState(VK_RSHIFT) & 0x8000) {
                vk = VK_RSHIFT;
            }
        }
    } else if (vk == VK_CONTROL) {
        vk = is_extended ? VK_RCONTROL : VK_LCONTROL;
    }

    ev.vk_code = static_cast<uint16_t>(vk);

    BYTE key_state[256] = {};
    if (GetKeyboardState(key_state)) {
        if (key_state[VK_SHIFT]   & 0x80) ev.modifiers |= zzhuyin::mod::kShift;
        if (key_state[VK_CONTROL] & 0x80) ev.modifiers |= zzhuyin::mod::kControl;
        if (key_state[VK_MENU]    & 0x80) ev.modifiers |= zzhuyin::mod::kAlt;
        if ((lParam & (1LL << 29)) != 0)  ev.modifiers |= zzhuyin::mod::kAlt;
        if (key_state[VK_CAPITAL] & 0x01) ev.modifiers |= zzhuyin::mod::kCapsLock;
        if (key_state[VK_KANA]    & 0x01) ev.modifiers |= zzhuyin::mod::kKana;

        if (!is_key_up && vk != VK_MENU) {
            wchar_t ch_buf[4] = {};
            const int res = ToUnicode(
                static_cast<UINT>(wParam & 0xFFFF), scan_code, key_state, ch_buf, 4, 0);
            if (res == 1) {
                ev.unicode_char = static_cast<char16_t>(ch_buf[0]);
            }
        }
    }

    return ev;
}

STDMETHODIMP TextService::OnTestKeyDown(
    ITfContext* pic, WPARAM wParam, LPARAM lParam, BOOL* pfEaten) {
    if (!pfEaten) return E_INVALIDARG;
    if (!engine_) {
        *pfEaten = FALSE;
        return S_OK;
    }
    UpdatePasswordMode(pic ? pic : active_context_);
    if (in_password_context_ || in_disabled_context_) {
        *pfEaten = FALSE;
        return S_OK;
    }
    const auto ev = TranslateKeyEvent(wParam, lParam, /*is_key_up=*/false);
    const bool will_handle = engine_->WillHandleKey(ev);
    if (!will_handle) {
        if (engine_->State() != zzhuyin::EngineState::Idle) {
            zzhuyin::ZhuyinEngine preview = *engine_;
            preview.ProcessKey(ev);
            if (preview.State() != engine_->State()) {
                const auto out = engine_->ProcessKey(ev);
                ApplyOutput(pic ? pic : active_context_, out);
            } else {
                // Keep Shift short-press / interruption tracking in sync even when unhandled
                engine_->ProcessKey(ev);
            }
        } else {
            // Track Shift KeyDown / interruption when Idle (TSF won't call OnKeyDown if *pfEaten == FALSE)
            engine_->ProcessKey(ev);
        }
    }
    *pfEaten = will_handle ? TRUE : FALSE;
    if (TsfDebugLog::IsEnabled()) {
        TsfDebugLog::Writef(
            "OnTestKeyDown: vk=0x%02x mod=0x%02x async=0x%02x native=%d full=%d pwd=%d state=%d eaten=%d pic=%d",
            static_cast<unsigned int>(ev.vk_code),
            static_cast<unsigned int>(ev.modifiers),
            static_cast<unsigned int>(ReadAsyncModifiers()),
            engine_->IsNativeMode() ? 1 : 0,
            engine_->IsFullShapeMode() ? 1 : 0,
            in_password_context_ ? 1 : 0,
            static_cast<int>(engine_->State()),
            *pfEaten ? 1 : 0,
            pic ? 1 : 0);
    }
    return S_OK;
}

STDMETHODIMP TextService::OnKeyDown(
    ITfContext* pic, WPARAM wParam, LPARAM lParam, BOOL* pfEaten) {
    if (!pfEaten) return E_INVALIDARG;
    if (!engine_) {
        *pfEaten = FALSE;
        return S_OK;
    }
    ITfContext* ctx = pic ? pic : active_context_;
    if (!ctx) {
        RefreshFocusContext();
        ctx = active_context_;
    }
    UpdatePasswordMode(ctx);
    if (in_password_context_ || in_disabled_context_) {
        *pfEaten = FALSE;
        return S_OK;
    }
    const auto ev = TranslateKeyEvent(wParam, lParam, /*is_key_up=*/false);
    const auto out = engine_->ProcessKey(ev);
    const bool applied = ApplyOutput(ctx, out);
    *pfEaten = (out.handled && applied) ? TRUE : FALSE;
    if (TsfDebugLog::IsEnabled()) {
        TsfDebugLog::Writef(
            "OnKeyDown: vk=0x%02x mod=0x%02x async=0x%02x native=%d full=%d state=%d handled=%d applied=%d eaten=%d ctx=%d commit=%d comp=%d cand=%d",
            static_cast<unsigned int>(ev.vk_code),
            static_cast<unsigned int>(ev.modifiers),
            static_cast<unsigned int>(ReadAsyncModifiers()),
            engine_->IsNativeMode() ? 1 : 0,
            engine_->IsFullShapeMode() ? 1 : 0,
            static_cast<int>(engine_->State()),
            out.handled ? 1 : 0,
            applied ? 1 : 0,
            *pfEaten ? 1 : 0,
            ctx ? 1 : 0,
            out.commit_text.empty() ? 0 : 1,
            out.composition.empty() ? 0 : 1,
            out.candidates.active ? 1 : 0);
    }
    return S_OK;
}

STDMETHODIMP TextService::OnTestKeyUp(
    ITfContext* /*pic*/, WPARAM wParam, LPARAM lParam, BOOL* pfEaten) {
    if (!pfEaten) return E_INVALIDARG;
    if (!engine_ || in_password_context_ || in_disabled_context_) {
        *pfEaten = FALSE;
        return S_OK;
    }
    const auto ev = TranslateKeyEvent(wParam, lParam, /*is_key_up=*/true);
    const bool will_handle = engine_->WillHandleKey(ev);
    if (!will_handle) {
        // Clear pending Shift state when Shift was held too long or interrupted
        engine_->ProcessKey(ev);
    }
    *pfEaten = will_handle ? TRUE : FALSE;
    return S_OK;
}

STDMETHODIMP TextService::OnKeyUp(
    ITfContext* pic, WPARAM wParam, LPARAM lParam, BOOL* pfEaten) {
    if (!pfEaten) return E_INVALIDARG;
    if (!engine_ || in_password_context_ || in_disabled_context_) {
        *pfEaten = FALSE;
        return S_OK;
    }
    const auto ev = TranslateKeyEvent(wParam, lParam, /*is_key_up=*/true);
    const auto out = engine_->ProcessKey(ev);
    *pfEaten = out.handled ? TRUE : FALSE;
    ApplyOutput(pic ? pic : active_context_, out);
    return S_OK;
}

STDMETHODIMP TextService::OnPreservedKey(
    ITfContext* pic, REFGUID rguid, BOOL* pfEaten) {
    if (!pfEaten) return E_INVALIDARG;
    *pfEaten = FALSE;

    UpdatePasswordMode(pic ? pic : active_context_);
    if (in_password_context_ || in_disabled_context_) {
        return S_OK;
    }

    if ((IsEqualGUID(rguid, kGuidPreservedKeyToggleNative) ||
         (IsEqualGUID(rguid, kGuidPreservedKeyToggleLeftShift) && config_.engine.left_shift_toggle_mode) ||
         (IsEqualGUID(rguid, kGuidPreservedKeyToggleRightShift) && config_.engine.right_shift_toggle_mode)) &&
        engine_) {
        engine_->SetNativeMode(!engine_->IsNativeMode());
        engine_->Reset();
        candidate_wnd_.Hide();
        EndUIElement();
        symbol_wnd_.Hide();
        if (ITfContext* ctx = pic ? pic : active_context_) {
            TerminateComposition(ctx);
        }
        SyncOpenCloseCompartment();
        if (lang_bar_btn_) {
            lang_bar_btn_->NotifyUpdate();
        }
        *pfEaten = TRUE;
    } else if (IsEqualGUID(rguid, kGuidPreservedKeyToggleFullShape) && engine_) {
        engine_->SetFullShapeMode(!engine_->IsFullShapeMode());
        engine_->Reset();
        candidate_wnd_.Hide();
        if (ITfContext* ctx = pic ? pic : active_context_) {
            TerminateComposition(ctx);
        }
        if (lang_bar_btn_) {
            lang_bar_btn_->NotifyUpdate();
        }
        *pfEaten = TRUE;
    } else if (IsEqualGUID(rguid, kGuidPreservedKeySymbolKeyboard) && engine_) {
        if (!engine_->IsNativeMode()) {
            engine_->SetNativeMode(true);
            SyncOpenCloseCompartment();
            if (lang_bar_btn_) lang_bar_btn_->NotifyUpdate();
        }
        zzhuyin::KeyEvent ev{};
        ev.vk_code = zzhuyin::vk::kOemComma;
        ev.modifiers = static_cast<uint16_t>(zzhuyin::mod::kControl | zzhuyin::mod::kAlt);
        const auto out = engine_->ProcessKey(ev);
        ApplyOutput(pic ? pic : active_context_, out);
        *pfEaten = TRUE;
    }
    if (TsfDebugLog::IsEnabled()) {
        TsfDebugLog::Writef(
            "OnPreservedKey: eaten=%d native=%d full=%d pwd=%d state=%d async=0x%02x",
            *pfEaten ? 1 : 0,
            engine_ ? (engine_->IsNativeMode() ? 1 : 0) : -1,
            engine_ ? (engine_->IsFullShapeMode() ? 1 : 0) : -1,
            in_password_context_ ? 1 : 0,
            engine_ ? static_cast<int>(engine_->State()) : -1,
            static_cast<unsigned int>(ReadAsyncModifiers()));
    }
    return S_OK;
}

bool TextService::ApplyOutput(ITfContext* context, const zzhuyin::EngineOutput& out) {
    if (out.beep) {
        MessageBeep(MB_OK);
    }
    if (out.mode_changed) {
        if (context) {
            TerminateComposition(context);
        }
        SyncOpenCloseCompartment();
        if (lang_bar_btn_) {
            lang_bar_btn_->NotifyUpdate();
        }
    }
    if (out.symbol_keyboard_active) {
        if (!symbol_wnd_.IsVisible()) {
            symbol_wnd_.Show(ResolveHostOwnerHwnd(context ? context : active_context_));
        }
    } else {
        if (symbol_wnd_.IsVisible()) {
            symbol_wnd_.Hide();
        }
    }

    if (!context && thread_mgr_) {
        RefreshFocusContext();
        context = active_context_;
    }

    if (!context) {
        if (!out.candidates.active) {
            candidate_wnd_.Hide();
        }
        if (!out.commit_text.empty() || !out.composition.empty()) {
            TsfDebugLog::Writef("ApplyOutput: null context with pending commit/composition");
            if (engine_) {
                engine_->Reset();
            }
            return false;
        }
        return true;
    }

    if (active_context_ != context) {
        if (active_context_) active_context_->Release();
        active_context_ = context;
        active_context_->AddRef();
    }

    const zzhuyin::EngineOutput final_out =
        ApplyOutputScript(out, config_.engine.output_simplified);

    const bool need_edit_session =
        !final_out.commit_text.empty() ||
        !final_out.composition.empty() ||
        (composition_ != nullptr) ||
        final_out.candidates.active;

    if (need_edit_session) {
        auto* session = new (std::nothrow) CallbackEditSession(
            [this, context, final_out](TfEditCookie ec) -> HRESULT {
                return ApplyOutputInEditSession(ec, context, final_out);
            });
        if (!session) {
            return false;
        }
        HRESULT hr_session = S_OK;
        const HRESULT hr = context->RequestEditSession(
            client_id_, session, TF_ES_ASYNCDONTCARE | TF_ES_READWRITE, &hr_session);
        session->Release();
        if (FAILED(hr) || FAILED(hr_session)) {
            TsfDebugLog::Writef(
                "ApplyOutput: RequestEditSession failed hr=0x%08lx hr_session=0x%08lx",
                static_cast<unsigned long>(hr),
                static_cast<unsigned long>(hr_session));
            if (composition_) {
                composition_->Release();
                composition_ = nullptr;
            }
            if (engine_) {
                engine_->Reset();
            }
            candidate_wnd_.Hide();
            EndUIElement();
            return false;
        }
    } else {
        candidate_wnd_.Hide();
    }
    return true;
}

void TextService::SetCompositionDisplayAttribute(
    TfEditCookie ec, ITfContext* context, ITfRange* range) {
    if (display_attr_atom_ == TF_INVALID_GUIDATOM || !context || !range) {
        return;
    }
    ITfProperty* prop = nullptr;
    if (SUCCEEDED(context->GetProperty(GUID_PROP_ATTRIBUTE, &prop))) {
        VARIANT var{};
        var.vt = VT_I4;
        var.lVal = static_cast<LONG>(display_attr_atom_);
        prop->SetValue(ec, range, &var);
        prop->Release();
    }
}

void TextService::ClearCompositionDisplayAttribute(
    TfEditCookie ec, ITfContext* context, ITfRange* range) {
    if (!context || !range) {
        return;
    }
    ITfProperty* prop = nullptr;
    if (SUCCEEDED(context->GetProperty(GUID_PROP_ATTRIBUTE, &prop))) {
        prop->Clear(ec, range);
        prop->Release();
    }
}

HRESULT TextService::ApplyOutputInEditSession(
    TfEditCookie ec, ITfContext* context, const zzhuyin::EngineOutput& out) {
    // 1. Commit finalized text if present
    if (!out.commit_text.empty()) {
        const wchar_t* commit_ptr = reinterpret_cast<const wchar_t*>(out.commit_text.data());
        const LONG commit_len = static_cast<LONG>(out.commit_text.size());

        if (composition_) {
            ITfRange* range = nullptr;
            if (SUCCEEDED(composition_->GetRange(&range))) {
                ClearCompositionDisplayAttribute(ec, context, range);
                range->SetText(ec, 0, commit_ptr, commit_len);
                range->Collapse(ec, TF_ANCHOR_END);
                TF_SELECTION sel{};
                sel.range = range;
                sel.style.ase = TF_AE_NONE;
                sel.style.fInterimChar = FALSE;
                context->SetSelection(ec, 1, &sel);
                range->Release();
            }
            composition_->EndComposition(ec);
            composition_->Release();
            composition_ = nullptr;
        } else {
            ITfInsertAtSelection* insert_sel = nullptr;
            if (SUCCEEDED(context->QueryInterface(
                    IID_ITfInsertAtSelection, reinterpret_cast<void**>(&insert_sel)))) {
                ITfRange* range = nullptr;
                if (SUCCEEDED(insert_sel->InsertTextAtSelection(
                        ec, 0, commit_ptr, commit_len, &range)) && range) {
                    range->Collapse(ec, TF_ANCHOR_END);
                    TF_SELECTION sel{};
                    sel.range = range;
                    sel.style.ase = TF_AE_NONE;
                    sel.style.fInterimChar = FALSE;
                    context->SetSelection(ec, 1, &sel);
                    range->Release();
                }
                insert_sel->Release();
            }
        }
    }

    // 2. Update or end active composition string
    if (!out.composition.empty()) {
        const wchar_t* comp_ptr = reinterpret_cast<const wchar_t*>(out.composition.data());
        const LONG comp_len = static_cast<LONG>(out.composition.size());

        if (!composition_) {
            ITfInsertAtSelection* insert_sel = nullptr;
            ITfContextComposition* ctx_comp = nullptr;
            if (SUCCEEDED(context->QueryInterface(
                    IID_ITfInsertAtSelection, reinterpret_cast<void**>(&insert_sel))) &&
                SUCCEEDED(context->QueryInterface(
                    IID_ITfContextComposition, reinterpret_cast<void**>(&ctx_comp)))) {
                ITfRange* range = nullptr;
                if (SUCCEEDED(insert_sel->InsertTextAtSelection(
                        ec, TF_IAS_QUERYONLY, nullptr, 0, &range)) && range) {
                    ctx_comp->StartComposition(
                        ec, range, static_cast<ITfCompositionSink*>(this), &composition_);
                    range->Release();
                }
            }
            if (ctx_comp) ctx_comp->Release();
            if (insert_sel) insert_sel->Release();
        }

        if (composition_) {
            ITfRange* range = nullptr;
            if (SUCCEEDED(composition_->GetRange(&range))) {
                range->SetText(ec, 0, comp_ptr, comp_len);
                SetCompositionDisplayAttribute(ec, context, range);

                ITfRange* caret_range = nullptr;
                if (SUCCEEDED(range->Clone(&caret_range))) {
                    caret_range->Collapse(ec, TF_ANCHOR_END);
                    TF_SELECTION sel{};
                    sel.range = caret_range;
                    sel.style.ase = TF_AE_NONE;
                    sel.style.fInterimChar = FALSE;
                    context->SetSelection(ec, 1, &sel);
                    caret_range->Release();
                }
                range->Release();
            }
        }
    } else if (composition_) {
        ITfRange* range = nullptr;
        if (SUCCEEDED(composition_->GetRange(&range))) {
            ClearCompositionDisplayAttribute(ec, context, range);
            range->SetText(ec, 0, L"", 0);
            range->Release();
        }
        composition_->EndComposition(ec);
        composition_->Release();
        composition_ = nullptr;
    }

    // 3. Update or hide floating candidate window & TSF UIElement
    if (out.candidates.active) {
        UpdateUIElement(out.candidates, context);

        if (show_own_candidate_ui_) {
            RECT caret_rc{0, 0, 0, 0};
            bool has_caret_rc = false;
            HWND owner_hwnd = nullptr;

            ITfContextView* view = nullptr;
            if (SUCCEEDED(context->GetActiveView(&view)) && view) {
                view->GetWnd(&owner_hwnd);
                TF_SELECTION sel{};
                ULONG fetched = 0;
                if (SUCCEEDED(context->GetSelection(ec, TF_DEFAULT_SELECTION, 1, &sel, &fetched)) &&
                    fetched > 0 && sel.range) {
                    BOOL clipped = FALSE;
                    if (SUCCEEDED(view->GetTextExt(ec, sel.range, &caret_rc, &clipped))) {
                        if (caret_rc.left != 0 || caret_rc.top != 0 ||
                            caret_rc.right != 0 || caret_rc.bottom != 0) {
                            has_caret_rc = true;
                        }
                    }
                    sel.range->Release();
                }
                view->Release();
            }

            if (!owner_hwnd || !IsWindow(owner_hwnd)) {
                owner_hwnd = ResolveHostOwnerHwnd(context);
            }
            if (!has_caret_rc) {
                GUITHREADINFO gti{};
                gti.cbSize = sizeof(gti);
                if (GetGUIThreadInfo(GetCurrentThreadId(), &gti) && gti.hwndCaret) {
                    RECT cr = gti.rcCaret;
                    POINT tl{cr.left, cr.top};
                    POINT br{cr.right, cr.bottom};
                    ClientToScreen(gti.hwndCaret, &tl);
                    ClientToScreen(gti.hwndCaret, &br);
                    caret_rc = RECT{tl.x, tl.y, br.x, br.y};
                    if (caret_rc.left != 0 || caret_rc.top != 0 ||
                        caret_rc.right != 0 || caret_rc.bottom != 0) {
                        has_caret_rc = true;
                    }
                }
            }
            if (!has_caret_rc && owner_hwnd && IsWindow(owner_hwnd)) {
                RECT wr{};
                if (GetWindowRect(owner_hwnd, &wr)) {
                    caret_rc = RECT{wr.left + 16, wr.top + 8, wr.left + 16, wr.top + 32};
                    has_caret_rc = true;
                }
            }
            if (!has_caret_rc) {
                caret_rc = RECT{100, 100, 100, 124};
            }

            candidate_wnd_.Update(out.candidates, caret_rc, owner_hwnd);
        } else {
            candidate_wnd_.Hide();
        }
    } else {
        EndUIElement();
        candidate_wnd_.Hide();
    }

    return S_OK;
}

void TextService::TerminateComposition(ITfContext* context) {
    if (!composition_ || !context) return;
    auto* session = new (std::nothrow) CallbackEditSession(
        [this, context](TfEditCookie ec) -> HRESULT {
            if (composition_) {
                ITfRange* range = nullptr;
                if (SUCCEEDED(composition_->GetRange(&range))) {
                    ClearCompositionDisplayAttribute(ec, context, range);
                    range->SetText(ec, 0, L"", 0);
                    range->Release();
                }
                composition_->EndComposition(ec);
                composition_->Release();
                composition_ = nullptr;
            }
            return S_OK;
        });
    if (session) {
        HRESULT hr_session = S_OK;
        context->RequestEditSession(
            client_id_, session, TF_ES_ASYNCDONTCARE | TF_ES_READWRITE, &hr_session);
        session->Release();
    }
}

void TextService::OnCandidateMouseSelect(size_t page_offset) {
    if (!engine_ || page_offset >= 9) return;

    zzhuyin::KeyEvent ev{};
    ev.vk_code = static_cast<uint16_t>('1' + page_offset);
    ev.unicode_char = static_cast<char16_t>('1' + page_offset);
    if (engine_->State() == zzhuyin::EngineState::CandidateAssociate) {
        ev.modifiers = zzhuyin::mod::kShift;
    }

    const auto out = engine_->ProcessKey(ev);
    ApplyOutput(active_context_, out);
}

void TextService::OnSymbolMouseSelect(char16_t sym) {
    if (!engine_ || sym == 0) return;

    engine_->SetSymbolKeyboardActive(false);
    zzhuyin::EngineOutput out{};
    out.handled = true;
    out.commit_text.assign(1, sym);
    out.symbol_keyboard_active = false;
    ApplyOutput(active_context_, out);
}

void TextService::OnSymbolKeyboardClose() {
    if (engine_) {
        engine_->SetSymbolKeyboardActive(false);
    }
    symbol_wnd_.Hide();
}

// ITfCompositionSink
STDMETHODIMP TextService::OnCompositionTerminated(
    TfEditCookie /*ecWrite*/, ITfComposition* pComposition) {
    if (composition_ && composition_ == pComposition) {
        composition_->Release();
        composition_ = nullptr;
    }
    if (engine_) {
        engine_->Reset();
    }
    candidate_wnd_.Hide();
    return S_OK;
}

// ITfDisplayAttributeProvider
STDMETHODIMP TextService::EnumDisplayAttributeInfo(IEnumTfDisplayAttributeInfo** ppEnum) {
    if (!ppEnum) return E_INVALIDARG;
    auto* enumerator = new (std::nothrow) zzhuyin::tsf::EnumDisplayAttributeInfo();
    if (!enumerator) return E_OUTOFMEMORY;
    *ppEnum = enumerator;
    return S_OK;
}

STDMETHODIMP TextService::GetDisplayAttributeInfo(
    REFGUID guid, ITfDisplayAttributeInfo** ppInfo) {
    if (!ppInfo) return E_INVALIDARG;
    *ppInfo = nullptr;
    if (IsEqualGUID(guid, kGuidDisplayAttributeInput)) {
        auto* info = new (std::nothrow) DisplayAttributeInfo();
        if (!info) return E_OUTOFMEMORY;
        *ppInfo = info;
        return S_OK;
    }
    return E_INVALIDARG;
}

void TextService::OpenSettingsDialog() {
    this->AddRef();
    std::shared_ptr<TextService> self(this, [](TextService* p) { p->Release(); });
    ShowSettingsDialog(g_hInst, [self](const PersistedConfig& cfg) {
        self->ApplyPersistedConfig(cfg);
    });
}

// ITfFunction / ITfFnConfigure
STDMETHODIMP TextService::GetDisplayName(BSTR* pbstrName) {
    if (!pbstrName) return E_INVALIDARG;
    *pbstrName = SysAllocString(L"Z注音 設定");
    return *pbstrName ? S_OK : E_OUTOFMEMORY;
}

STDMETHODIMP TextService::Show(HWND /*hwndParent*/, LANGID /*langid*/, REFGUID /*rguidProfile*/) {
    OpenSettingsDialog();
    return S_OK;
}

} // namespace zzhuyin::tsf
