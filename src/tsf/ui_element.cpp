#include "tsf/ui_element.h"

#include "tsf/guids.h"

#include <oleauto.h>

namespace zzhuyin::tsf {

extern void DllAddRef();
extern void DllRelease();

CandidateListUIElement::CandidateListUIElement() {
    DllAddRef();
}

CandidateListUIElement::~CandidateListUIElement() {
    if (doc_mgr_) {
        doc_mgr_->Release();
        doc_mgr_ = nullptr;
    }
    DllRelease();
}

STDMETHODIMP CandidateListUIElement::QueryInterface(REFIID riid, void** ppvObj) {
    if (!ppvObj) return E_INVALIDARG;
    *ppvObj = nullptr;
    if (IsEqualIID(riid, IID_IUnknown) ||
        IsEqualIID(riid, IID_ITfUIElement) ||
        IsEqualIID(riid, IID_ITfCandidateListUIElement)) {
        *ppvObj = static_cast<ITfCandidateListUIElement*>(this);
        AddRef();
        return S_OK;
    }
    return E_NOINTERFACE;
}

STDMETHODIMP_(ULONG) CandidateListUIElement::AddRef() {
    return static_cast<ULONG>(++ref_count_);
}

STDMETHODIMP_(ULONG) CandidateListUIElement::Release() {
    const long count = --ref_count_;
    if (count == 0) {
        delete this;
    }
    return static_cast<ULONG>(count);
}

STDMETHODIMP CandidateListUIElement::GetDescription(BSTR* pbstrDescription) {
    if (!pbstrDescription) return E_INVALIDARG;
    *pbstrDescription = SysAllocString(L"Z注音候選字清單");
    return *pbstrDescription ? S_OK : E_OUTOFMEMORY;
}

STDMETHODIMP CandidateListUIElement::GetGUID(GUID* pguid) {
    if (!pguid) return E_INVALIDARG;
    *pguid = kGuidCandidateListUIElement;
    return S_OK;
}

STDMETHODIMP CandidateListUIElement::Show(BOOL bShow) {
    shown_ = (bShow != FALSE);
    return S_OK;
}

STDMETHODIMP CandidateListUIElement::IsShown(BOOL* pbShow) {
    if (!pbShow) return E_INVALIDARG;
    *pbShow = shown_ ? TRUE : FALSE;
    return S_OK;
}

STDMETHODIMP CandidateListUIElement::GetUpdatedFlags(DWORD* pdwFlags) {
    if (!pdwFlags) return E_INVALIDARG;
    *pdwFlags = TF_CLUIE_DOCUMENTMGR |
                TF_CLUIE_COUNT |
                TF_CLUIE_SELECTION |
                TF_CLUIE_STRING |
                TF_CLUIE_PAGEINDEX |
                TF_CLUIE_CURRENTPAGE;
    return S_OK;
}

STDMETHODIMP CandidateListUIElement::GetDocumentMgr(ITfDocumentMgr** ppdim) {
    if (!ppdim) return E_INVALIDARG;
    *ppdim = doc_mgr_;
    if (doc_mgr_) {
        doc_mgr_->AddRef();
        return S_OK;
    }
    return S_FALSE;
}

STDMETHODIMP CandidateListUIElement::GetCount(UINT* puCount) {
    if (!puCount) return E_INVALIDARG;
    *puCount = static_cast<UINT>(items_.size());
    return S_OK;
}

STDMETHODIMP CandidateListUIElement::GetSelection(UINT* puIndex) {
    if (!puIndex) return E_INVALIDARG;
    *puIndex = selected_index_;
    return S_OK;
}

STDMETHODIMP CandidateListUIElement::GetString(UINT uIndex, BSTR* pstr) {
    if (!pstr) return E_INVALIDARG;
    *pstr = nullptr;
    if (uIndex >= items_.size()) return E_INVALIDARG;
    *pstr = SysAllocString(items_[uIndex].c_str());
    return *pstr ? S_OK : E_OUTOFMEMORY;
}

STDMETHODIMP CandidateListUIElement::GetPageIndex(UINT* pIndex, UINT uSize, UINT* puPageCnt) {
    if (!puPageCnt) return E_INVALIDARG;
    *puPageCnt = 1;
    if (pIndex && uSize > 0) {
        pIndex[0] = 0;
    }
    return S_OK;
}

STDMETHODIMP CandidateListUIElement::SetPageIndex(UINT* /*pIndex*/, UINT /*uSize*/) {
    return S_OK;
}

STDMETHODIMP CandidateListUIElement::GetCurrentPage(UINT* puPage) {
    if (!puPage) return E_INVALIDARG;
    *puPage = 0;
    return S_OK;
}

void CandidateListUIElement::Update(const CandidateView& view, ITfDocumentMgr* doc_mgr) {
    if (doc_mgr_ != doc_mgr) {
        if (doc_mgr_) doc_mgr_->Release();
        doc_mgr_ = doc_mgr;
        if (doc_mgr_) doc_mgr_->AddRef();
    }

    items_.clear();
    items_.reserve(view.page_items.size());
    for (const auto& item : view.page_items) {
        items_.emplace_back(reinterpret_cast<const wchar_t*>(item.data()), item.size());
    }
    const size_t local_sel = (view.selected_index >= view.page_start)
        ? (view.selected_index - view.page_start)
        : 0;
    selected_index_ = (view.has_selection && local_sel < items_.size())
        ? static_cast<UINT>(local_sel)
        : 0;
    current_page_ = static_cast<UINT>(view.page_start / 9);
    total_count_ = static_cast<UINT>(view.total_count);
    shown_ = view.active && !items_.empty();
}

} // namespace zzhuyin::tsf
