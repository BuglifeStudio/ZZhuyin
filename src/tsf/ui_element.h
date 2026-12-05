#pragma once

#include "core/types.h"

#include <msctf.h>
#include <windows.h>

#include <atomic>
#include <string>
#include <vector>

namespace zzhuyin::tsf {

class CandidateListUIElement final : public ITfCandidateListUIElement {
public:
    CandidateListUIElement();
    ~CandidateListUIElement();

    // IUnknown
    STDMETHODIMP QueryInterface(REFIID riid, void** ppvObj) override;
    STDMETHODIMP_(ULONG) AddRef() override;
    STDMETHODIMP_(ULONG) Release() override;

    // ITfUIElement
    STDMETHODIMP GetDescription(BSTR* pbstrDescription) override;
    STDMETHODIMP GetGUID(GUID* pguid) override;
    STDMETHODIMP Show(BOOL bShow) override;
    STDMETHODIMP IsShown(BOOL* pbShow) override;

    // ITfCandidateListUIElement
    STDMETHODIMP GetUpdatedFlags(DWORD* pdwFlags) override;
    STDMETHODIMP GetDocumentMgr(ITfDocumentMgr** ppdim) override;
    STDMETHODIMP GetCount(UINT* puCount) override;
    STDMETHODIMP GetSelection(UINT* puIndex) override;
    STDMETHODIMP GetString(UINT uIndex, BSTR* pstr) override;
    STDMETHODIMP GetPageIndex(UINT* pIndex, UINT uSize, UINT* puPageCnt) override;
    STDMETHODIMP SetPageIndex(UINT* pIndex, UINT uSize) override;
    STDMETHODIMP GetCurrentPage(UINT* puPage) override;

    void Update(const CandidateView& view, ITfDocumentMgr* doc_mgr);
    void SetShown(bool shown) { shown_ = shown; }

private:
    std::atomic<long> ref_count_{1};
    ITfDocumentMgr* doc_mgr_ = nullptr;
    std::vector<std::wstring> items_;
    UINT selected_index_ = 0;
    UINT current_page_ = 0;
    UINT total_count_ = 0;
    bool shown_ = false;
};

} // namespace zzhuyin::tsf
