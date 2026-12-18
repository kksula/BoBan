// ㄅ半：Text Services Framework 輸入法
#define _WIN32_WINNT 0x0603
#include <initguid.h>
#include <windows.h>
#include <windowsx.h>
#include <ole2.h>
#include <olectl.h>
#include <msctf.h>
#include <ctfutb.h>
#include <stdlib.h>
#include "guids.h"
#include "engine.h"

DEFINE_GUID(CAT_IMMERSIVE, 0x13A016DF,0x560B,0x46CD,0x94,0x7A,0x4C,0x3A,0xF1,0xE0,0xE3,0x5D);
DEFINE_GUID(CAT_SYSTRAY,   0x25504FB4,0x7BAB,0x4BC1,0x9C,0x69,0xCF,0x81,0x89,0x0F,0x0E,0xF5);
DEFINE_GUID(LBI_INPUTMODE, 0x2C77A81E,0x41CC,0x4178,0xA3,0xA7,0x5F,0x8A,0x98,0x75,0x68,0xE6);
DEFINE_GUID(IID_LBButton,  0x28c7f1d0,0xde25,0x11d2,0xaf,0xdd,0x00,0x10,0x5a,0x27,0x99,0xb5);
DEFINE_GUID(IID_LayoutSink,0x2af2d06a,0xdd5b,0x4927,0xa0,0xb4,0x54,0xf1,0x9c,0x91,0xfa,0xde);

DEFINE_GUID(IID_ITfTextInputProcessorEx, 0x6e4e2102,0xf9cd,0x433d,0xb4,0x96,0x30,0x3c,0xe0,0x3a,0x65,0x07);
DEFINE_GUID(IID_ITfDisplayAttributeProvider, 0xfee47777,0x163c,0x4769,0x99,0x6a,0x6e,0x9c,0x50,0xad,0x8f,0x54);
#ifndef TF_CLIENTID_NULL
#define TF_CLIENTID_NULL ((TfClientId)0)
#endif

// mingw 標頭缺的介面
struct ITfTextInputProcessorEx : ITfTextInputProcessor { virtual HRESULT STDMETHODCALLTYPE ActivateEx(ITfThreadMgr*, TfClientId, DWORD) = 0; };
struct ITfDisplayAttributeProvider : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE EnumDisplayAttributeInfo(IEnumTfDisplayAttributeInfo**) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetDisplayAttributeInfo(REFGUID, ITfDisplayAttributeInfo**) = 0;
};
struct ITfMenuX : IUnknown { virtual HRESULT STDMETHODCALLTYPE AddMenuItem(UINT, DWORD, HBITMAP, HBITMAP, const WCHAR*, ULONG, ITfMenuX**) = 0; };
struct ILBButton : ITfLangBarItem {
    virtual HRESULT STDMETHODCALLTYPE OnClick(int click, POINT pt, const RECT* area) = 0;
    virtual HRESULT STDMETHODCALLTYPE InitMenu(ITfMenuX*) = 0;
    virtual HRESULT STDMETHODCALLTYPE OnMenuSelect(UINT) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetIcon(HICON*) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetText(BSTR*) = 0;
};
struct ILayoutSink : IUnknown { virtual HRESULT STDMETHODCALLTYPE OnLayoutChange(ITfContext*, int code, ITfContextView*) = 0; };

static HINSTANCE g_inst; static LONG g_refs;
static const wchar_t kWnd[] = L"BoBanCandidate";
template<class T> static void Rel(T*& p) { if (p) { T* q = p; p = 0; q->Release(); } }

static void ConfigPath(wchar_t* p) { ExpandEnvironmentStringsW(L"%ProgramData%\\BoBan\\settings.txt", p, MAX_PATH); }
static void MaybeReload() {
    static FILETIME last; static SRWLOCK lk = SRWLOCK_INIT;
    wchar_t p[MAX_PATH]; ConfigPath(p);
    WIN32_FILE_ATTRIBUTE_DATA d; if (!GetFileAttributesExW(p, GetFileExInfoStandard, &d)) return;
    AcquireSRWLockExclusive(&lk);
    if (CompareFileTime(&last, &d.ftLastWriteTime)) { last = d.ftLastWriteTime; LoadConfig(p); }
    ReleaseSRWLockExclusive(&lk);
}

class Tip;
// ---------------------------------------------------------------- 候選字視窗
struct CandWnd {
    Tip* tip; HWND h; RECT at; bool haveAt; int dpi; HFONT f, fs; int fdpi;
    POINT off; HWND fg; bool sized;
    CandWnd() : tip(0), h(0), haveAt(false), dpi(96), f(0), fs(0), fdpi(0), fg(0), sized(false) { SetRectEmpty(&at); }
    int S(int v) const { return MulDiv(v, dpi, 96); }
    void Refresh(HWND owner);
    void Hide() { if (h && IsWindowVisible(h)) { KillTimer(h, 1); ShowWindow(h, SW_HIDE); } }
    void Destroy() { if (h) { DestroyWindow(h); h = 0; } if (f) DeleteObject(f); if (fs) DeleteObject(fs); f = fs = 0; fdpi = 0; }
    void Paint(HDC dc);
    SIZE Size();
    static LRESULT CALLBACK Proc(HWND, UINT, WPARAM, LPARAM);
};

// ---------------------------------------------------------------- 語言列圖示
class LangBtn : public ILBButton, public ITfSource {
    LONG r; Tip* tip; ITfLangBarItemSink* sink;
public:
    LangBtn(Tip* t) : r(1), tip(t), sink(0) { InterlockedIncrement(&g_refs); }
    virtual ~LangBtn() { Rel(sink); InterlockedDecrement(&g_refs); }
    void Detach() { tip = 0; }
    void Update() { if (sink) sink->OnUpdate(1 | 2 | 4); }
    STDMETHODIMP QueryInterface(REFIID i, void** p) {
        if (!p) return E_POINTER;
        if (i == IID_IUnknown || i == IID_ITfLangBarItem || i == IID_LBButton) *p = (ILBButton*)this;
        else if (i == IID_ITfSource) *p = (ITfSource*)this; else { *p = 0; return E_NOINTERFACE; }
        AddRef(); return S_OK;
    }
    STDMETHODIMP_(ULONG) AddRef() { return InterlockedIncrement(&r); }
    STDMETHODIMP_(ULONG) Release() { LONG n = InterlockedDecrement(&r); if (!n) delete this; return n; }
    STDMETHODIMP GetInfo(TF_LANGBARITEMINFO* i) {
        if (!i) return E_INVALIDARG;
        i->clsidService = CLSID_BoBan; i->guidItem = LBI_INPUTMODE; i->dwStyle = 0x10000 | 2; i->ulSort = 0;
        lstrcpynW(i->szDescription, L"ㄅ半", 32); return S_OK;
    }
    STDMETHODIMP GetStatus(DWORD* s) { if (!s) return E_INVALIDARG; *s = 0; return S_OK; }
    STDMETHODIMP Show(BOOL) { return E_NOTIMPL; }
    STDMETHODIMP GetTooltipString(BSTR* b) { return GetText(b); }
    STDMETHODIMP OnClick(int click, POINT pt, const RECT*);
    STDMETHODIMP InitMenu(ITfMenuX*) { return S_OK; }
    STDMETHODIMP OnMenuSelect(UINT) { return S_OK; }
    STDMETHODIMP GetIcon(HICON* h);
    STDMETHODIMP GetText(BSTR* b);
    STDMETHODIMP AdviseSink(REFIID i, IUnknown* u, DWORD* c) {
        if (i != IID_ITfLangBarItemSink || !u || !c) return E_INVALIDARG;
        if (sink) return CONNECT_E_ADVISELIMIT;
        if (FAILED(u->QueryInterface(IID_ITfLangBarItemSink, (void**)&sink))) { sink = 0; return E_NOINTERFACE; }
        *c = 0x8b5; return S_OK;
    }
    STDMETHODIMP UnadviseSink(DWORD c) { if (c != 0x8b5 || !sink) return CONNECT_E_NOCONNECTION; Rel(sink); return S_OK; }
};

// ---------------------------------------------------------------- 組字底線
class AttrInfo : public ITfDisplayAttributeInfo {
    LONG r;
public:
    AttrInfo() : r(1) { InterlockedIncrement(&g_refs); }
    virtual ~AttrInfo() { InterlockedDecrement(&g_refs); }
    STDMETHODIMP QueryInterface(REFIID i, void** p) { if (!p) return E_POINTER; if (i == IID_IUnknown || i == IID_ITfDisplayAttributeInfo) { *p = this; AddRef(); return S_OK; } *p = 0; return E_NOINTERFACE; }
    STDMETHODIMP_(ULONG) AddRef() { return InterlockedIncrement(&r); }
    STDMETHODIMP_(ULONG) Release() { LONG n = InterlockedDecrement(&r); if (!n) delete this; return n; }
    STDMETHODIMP GetGUID(GUID* g) { if (!g) return E_INVALIDARG; *g = GUID_Attr; return S_OK; }
    STDMETHODIMP GetDescription(BSTR* b) { if (!b) return E_INVALIDARG; *b = SysAllocString(L"ㄅ半"); return *b ? S_OK : E_OUTOFMEMORY; }
    STDMETHODIMP GetAttributeInfo(TF_DISPLAYATTRIBUTE* a) { if (!a) return E_INVALIDARG; ZeroMemory(a, sizeof *a); a->lsStyle = TF_LS_DOT; a->bAttr = TF_ATTR_INPUT; return S_OK; }
    STDMETHODIMP SetAttributeInfo(const TF_DISPLAYATTRIBUTE*) { return E_NOTIMPL; }
    STDMETHODIMP Reset() { return S_OK; }
};
class AttrEnum : public IEnumTfDisplayAttributeInfo {
    LONG r; bool done;
public:
    AttrEnum() : r(1), done(false) { InterlockedIncrement(&g_refs); }
    virtual ~AttrEnum() { InterlockedDecrement(&g_refs); }
    STDMETHODIMP QueryInterface(REFIID i, void** p) { if (!p) return E_POINTER; if (i == IID_IUnknown || i == IID_IEnumTfDisplayAttributeInfo) { *p = this; AddRef(); return S_OK; } *p = 0; return E_NOINTERFACE; }
    STDMETHODIMP_(ULONG) AddRef() { return InterlockedIncrement(&r); }
    STDMETHODIMP_(ULONG) Release() { LONG n = InterlockedDecrement(&r); if (!n) delete this; return n; }
    STDMETHODIMP Clone(IEnumTfDisplayAttributeInfo** e) { if (!e) return E_INVALIDARG; AttrEnum* a = new AttrEnum; a->done = done; *e = a; return S_OK; }
    STDMETHODIMP Next(ULONG n, ITfDisplayAttributeInfo** a, ULONG* got) {
        ULONG k = 0; if (n && !done && a) { a[0] = new AttrInfo; done = true; k = 1; }
        if (got) *got = k;
        return k == n ? S_OK : S_FALSE;
    }
    STDMETHODIMP Reset() { done = false; return S_OK; }
    STDMETHODIMP Skip(ULONG n) { if (n) done = true; return S_OK; }
};

// ---------------------------------------------------------------- 輸入法本體
class Tip : public ITfTextInputProcessorEx, public ITfThreadMgrEventSink, public ITfThreadFocusSink, public ITfKeyEventSink,
            public ITfCompositionSink, public ITfCompartmentEventSink, public ILayoutSink, public ITfDisplayAttributeProvider {
public:
    Engine eng;
private:
    LONG r; ITfThreadMgr* tm; TfClientId cid;
    DWORD ckMgr, ckFocus, ckOpen, ckLayout; ITfContext* layoutCtx;
    ITfComposition* comp; ITfContext* compCtx; TfGuidAtom attr;
    LangBtn* btn; CandWnd wnd; bool shiftAlone; DWORD shiftTick; bool inLayout; void* owner; bool userOpen;   // userOpen：使用者自己最後選的中英；owner：目前狀態屬於哪個輸入框，只比對位址

    class Session : public ITfEditSession {
        LONG r; Tip* t; ITfContext* c; std::wstring commit; bool write; ITfComposition* orphan;   // orphan：要收尾的舊組字，所有權在這裡
    public:
        Session(Tip* t_, ITfContext* c_, const std::wstring& a, bool w, ITfComposition* o = 0) : r(1), t(t_), c(c_), commit(a), write(w), orphan(o) { t->AddRef(); c->AddRef(); }
        virtual ~Session() { Rel(orphan); c->Release(); t->Release(); }
        STDMETHODIMP QueryInterface(REFIID i, void** p) { if (!p) return E_POINTER; if (i == IID_IUnknown || i == IID_ITfEditSession) { *p = this; AddRef(); return S_OK; } *p = 0; return E_NOINTERFACE; }
        STDMETHODIMP_(ULONG) AddRef() { return InterlockedIncrement(&r); }
        STDMETHODIMP_(ULONG) Release() { LONG n = InterlockedDecrement(&r); if (!n) delete this; return n; }
        STDMETHODIMP DoEditSession(TfEditCookie ec) {
            if (orphan) { t->Finish(ec, c, orphan, L"", false); Rel(orphan); return S_OK; }
            if (!t->tm) return S_OK;                     // 已停用
            bool mine = t->owner == c;                   // 慢半拍才執行的舊工作，不能拿現在的注音寫到舊頁面
            HRESULT h = write ? t->DoApply(ec, c, commit, mine ? t->eng.Reading() : std::wstring()) : S_OK;
            if (!mine) return h;
            t->FindPos(ec, c); t->RefreshUI(c); return h;
        }
    };
    friend class Session;

public:
    Tip() : r(1), tm(0), cid(TF_CLIENTID_NULL), ckMgr(TF_INVALID_COOKIE), ckFocus(TF_INVALID_COOKIE), ckOpen(TF_INVALID_COOKIE), ckLayout(TF_INVALID_COOKIE),
            layoutCtx(0), comp(0), compCtx(0), attr(0), btn(0), shiftAlone(false), shiftTick(0), inLayout(false), owner(0), userOpen(true) { wnd.tip = this; InterlockedIncrement(&g_refs); }
    virtual ~Tip() { InterlockedDecrement(&g_refs); }
    STDMETHODIMP QueryInterface(REFIID i, void** p) {
        if (!p) return E_POINTER;
        if (i == IID_IUnknown || i == IID_ITfTextInputProcessor || i == IID_ITfTextInputProcessorEx) *p = (ITfTextInputProcessorEx*)this;
        else if (i == IID_ITfThreadMgrEventSink) *p = (ITfThreadMgrEventSink*)this;
        else if (i == IID_ITfThreadFocusSink) *p = (ITfThreadFocusSink*)this;
        else if (i == IID_ITfKeyEventSink) *p = (ITfKeyEventSink*)this;
        else if (i == IID_ITfCompositionSink) *p = (ITfCompositionSink*)this;
        else if (i == IID_ITfCompartmentEventSink) *p = (ITfCompartmentEventSink*)this;
        else if (i == IID_LayoutSink) *p = (ILayoutSink*)this;
        else if (i == IID_ITfDisplayAttributeProvider) *p = (ITfDisplayAttributeProvider*)this;
        else { *p = 0; return E_NOINTERFACE; }
        AddRef(); return S_OK;
    }
    STDMETHODIMP_(ULONG) AddRef() { return InterlockedIncrement(&r); }
    STDMETHODIMP_(ULONG) Release() { LONG n = InterlockedDecrement(&r); if (!n) delete this; return n; }

    // --- 啟用／停用
    STDMETHODIMP Activate(ITfThreadMgr* m, TfClientId c) { return ActivateEx(m, c, 0); }
    STDMETHODIMP ActivateEx(ITfThreadMgr* m, TfClientId c, DWORD) {
        if (!m) return E_INVALIDARG;
        if (tm) Deactivate();
        tm = m; tm->AddRef(); cid = c; eng.Reset(); eng.hist.clear(); shiftAlone = false; MaybeReload();
        ITfSource* s = 0;
        if (SUCCEEDED(tm->QueryInterface(IID_ITfSource, (void**)&s))) {
            if (FAILED(s->AdviseSink(IID_ITfThreadMgrEventSink, (ITfThreadMgrEventSink*)this, &ckMgr))) ckMgr = TF_INVALID_COOKIE;
            if (FAILED(s->AdviseSink(IID_ITfThreadFocusSink, (ITfThreadFocusSink*)this, &ckFocus))) ckFocus = TF_INVALID_COOKIE;
            s->Release();
        }
        ITfKeystrokeMgr* k = 0; HRESULT hr = tm->QueryInterface(IID_ITfKeystrokeMgr, (void**)&k);
        if (SUCCEEDED(hr)) { hr = k->AdviseKeyEventSink(cid, (ITfKeyEventSink*)this, TRUE); k->Release(); }
        if (FAILED(hr)) { Deactivate(); return E_FAIL; }
        if (ITfCompartment* o = OpenComp()) {
            ITfSource* q = 0;
            if (SUCCEEDED(o->QueryInterface(IID_ITfSource, (void**)&q))) { if (FAILED(q->AdviseSink(IID_ITfCompartmentEventSink, (ITfCompartmentEventSink*)this, &ckOpen))) ckOpen = TF_INVALID_COOKIE; q->Release(); }
            o->Release();
        }
        ITfCategoryMgr* cm = 0;
        if (SUCCEEDED(CoCreateInstance(CLSID_TF_CategoryMgr, 0, CLSCTX_INPROC_SERVER, IID_ITfCategoryMgr, (void**)&cm))) { if (FAILED(cm->RegisterGUID(GUID_Attr, &attr))) attr = 0; cm->Release(); }
        btn = new LangBtn(this);
        ITfLangBarItemMgr* lm = 0;
        if (SUCCEEDED(tm->QueryInterface(IID_ITfLangBarItemMgr, (void**)&lm))) { lm->AddItem(btn); lm->Release(); }
        SetOpen(true);
        ITfDocumentMgr* d = 0; if (tm->GetFocus(&d) == S_OK && d) { WatchLayout(d); d->Release(); }
        return S_OK;
    }
    STDMETHODIMP Deactivate() {
        if (!tm) return S_OK;
        AddRef();
        Dismiss(); WatchLayout(0); wnd.Destroy();
        if (btn) {
            ITfLangBarItemMgr* lm = 0;
            if (SUCCEEDED(tm->QueryInterface(IID_ITfLangBarItemMgr, (void**)&lm))) { lm->RemoveItem(btn); lm->Release(); }
            btn->Detach(); Rel(btn);
        }
        if (ckOpen != TF_INVALID_COOKIE) if (ITfCompartment* o = OpenComp()) {
            ITfSource* q = 0; if (SUCCEEDED(o->QueryInterface(IID_ITfSource, (void**)&q))) { q->UnadviseSink(ckOpen); q->Release(); } o->Release();
        }
        ITfKeystrokeMgr* k = 0; if (SUCCEEDED(tm->QueryInterface(IID_ITfKeystrokeMgr, (void**)&k))) { k->UnadviseKeyEventSink(cid); k->Release(); }
        ITfSource* s = 0;
        if (SUCCEEDED(tm->QueryInterface(IID_ITfSource, (void**)&s))) {
            if (ckMgr != TF_INVALID_COOKIE) s->UnadviseSink(ckMgr);
            if (ckFocus != TF_INVALID_COOKIE) s->UnadviseSink(ckFocus);
            s->Release();
        }
        ckMgr = ckFocus = ckOpen = TF_INVALID_COOKIE;
        Rel(comp); Rel(compCtx); Rel(tm); cid = TF_CLIENTID_NULL;
        Release(); return S_OK;
    }

    // --- 中英狀態（系統的 Ctrl+空白鍵也是改這個）
    ITfCompartment* OpenComp() {
        ITfCompartmentMgr* m = 0; ITfCompartment* c = 0;
        if (tm && SUCCEEDED(tm->QueryInterface(IID_ITfCompartmentMgr, (void**)&m))) { if (FAILED(m->GetCompartment(GUID_COMPARTMENT_KEYBOARD_OPENCLOSE, &c))) c = 0; m->Release(); }
        return c;
    }
    void SyncOpen(bool v) { if (eng.open != v) { eng.open = v; Dismiss(); } if (btn) btn->Update(); }
    void SetOpen(bool v) {
        if (ITfCompartment* c = OpenComp()) { VARIANT x; VariantInit(&x); x.vt = VT_I4; x.lVal = v ? 1 : 0; c->SetValue(cid, &x); c->Release(); }
        SyncOpen(v);
    }
    void SetUserOpen(bool v) { userOpen = v; SetOpen(v); }
    void ToggleFull() { Dismiss(); eng.full = !eng.full; if (btn) btn->Update(); }
    STDMETHODIMP OnChange(REFGUID g) {
        if (g != GUID_COMPARTMENT_KEYBOARD_OPENCLOSE) return S_OK;
        if (ITfCompartment* c = OpenComp()) { VARIANT x; VariantInit(&x); if (c->GetValue(&x) == S_OK && x.vt == VT_I4) { bool v = x.lVal != 0; if (GetAsyncKeyState(VK_CONTROL) & 0x8000) userOpen = v; SyncOpen(v); } VariantClear(&x); c->Release(); }
        return S_OK;
    }
    static bool CtxFlag(ITfContext* c, REFGUID g) {
        ITfCompartmentMgr* m = 0; bool on = false;
        if (SUCCEEDED(c->QueryInterface(IID_ITfCompartmentMgr, (void**)&m))) {
            ITfCompartment* k = 0;
            if (SUCCEEDED(m->GetCompartment(g, &k)) && k) { VARIANT x; VariantInit(&x); if (k->GetValue(&x) == S_OK && x.vt == VT_I4) on = x.lVal != 0; VariantClear(&x); k->Release(); }
            m->Release();
        }
        return on;
    }
    bool Disabled(ITfContext* c) { return !c || CtxFlag(c, GUID_COMPARTMENT_KEYBOARD_DISABLED) || CtxFlag(c, GUID_COMPARTMENT_EMPTYCONTEXT); }

    // --- 按鍵
    // 修飾鍵要「訊息狀態」和「實體按鍵」都說按著才算：切換視窗後 Windows 常以為 Shift/Ctrl 還沒放開，害字母被當成快速鍵交出去
    static bool Dn(int vk) { return (GetKeyState(vk) & 0x8000) && (GetAsyncKeyState(vk) & 0x8000); }
    static Out Run(Engine& e, WPARAM w) { return e.Key((UINT)w, Dn(VK_SHIFT), Dn(VK_CONTROL), Dn(VK_MENU), Dn(VK_LWIN) || Dn(VK_RWIN), (GetKeyState(VK_CAPITAL) & 1) != 0); }
    void NoteShift(WPARAM w, LPARAM l) {
        if (w == VK_SHIFT || w == VK_LSHIFT || w == VK_RSHIFT) { if (!(l & (1 << 30))) { shiftAlone = !Dn(VK_CONTROL) && !Dn(VK_MENU); shiftTick = GetTickCount(); } }
        else shiftAlone = false;
    }
    STDMETHODIMP OnSetFocus(BOOL fg) { if (!fg) Dismiss(); shiftAlone = false; return S_OK; }
    STDMETHODIMP OnTestKeyDown(ITfContext* c, WPARAM w, LPARAM l, BOOL* eat) {
        if (!eat) return E_INVALIDARG;
        *eat = FALSE; NoteShift(w, l);
        if (Disabled(c)) { Dismiss(); return S_OK; }
        if (owner != c) eng.hist.clear();
        if (eng.mode != Engine::IDLE && owner != c) Dismiss();   // 狀態是別的輸入框留下的
        Engine e = eng; Out o = Run(e, w);             // 用副本試跑，跟真正處理時永遠一致
        *eat = o.eat;
        if (!o.eat) { eng = e; if (o.changed) Apply(c, L""); }
        return S_OK;
    }
    STDMETHODIMP OnKeyDown(ITfContext* c, WPARAM w, LPARAM l, BOOL* eat) {
        if (!eat) return E_INVALIDARG;
        *eat = FALSE; NoteShift(w, l);
        if (Disabled(c)) { Dismiss(); return S_OK; }
        if (owner != c) eng.hist.clear();
        if (eng.mode != Engine::IDLE && owner != c) Dismiss();   // 狀態是別的輸入框留下的
        bool full = eng.full; Out o = Run(eng, w);
        *eat = o.eat;
        if (o.beep) MessageBeep(MB_OK);
        if (o.changed) Apply(c, o.commit);
        if (full != eng.full && btn) btn->Update();
        return S_OK;
    }
    void ShiftUp(WPARAM w) {
        if ((w == VK_SHIFT || w == VK_LSHIFT || w == VK_RSHIFT) && shiftAlone) {
            shiftAlone = false;
            if (g_cfg.shiftToggle && GetTickCount() - shiftTick < 400) { userOpen = !eng.open; SetOpen(userOpen); }
        }
    }
    STDMETHODIMP OnTestKeyUp(ITfContext* c, WPARAM w, LPARAM, BOOL* eat) { if (!eat) return E_INVALIDARG; *eat = FALSE; if (!Disabled(c)) ShiftUp(w); return S_OK; }
    STDMETHODIMP OnKeyUp(ITfContext* c, WPARAM w, LPARAM, BOOL* eat) { if (!eat) return E_INVALIDARG; *eat = FALSE; if (!Disabled(c)) ShiftUp(w); return S_OK; }
    STDMETHODIMP OnPreservedKey(ITfContext*, REFGUID, BOOL* eat) { if (eat) *eat = FALSE; return S_OK; }

    // --- 把狀態寫進文件
    static void SendUnicode(const std::wstring& t) {
        for (size_t i = 0; i < t.size(); i++) { INPUT n[2]; ZeroMemory(n, sizeof n); n[0].type = n[1].type = INPUT_KEYBOARD; n[0].ki.wScan = n[1].ki.wScan = t[i]; n[0].ki.dwFlags = KEYEVENTF_UNICODE; n[1].ki.dwFlags = KEYEVENTF_UNICODE | KEYEVENTF_KEYUP; SendInput(2, n, sizeof *n); }
    }
    void Apply(ITfContext* c, const std::wstring& commit) {
        std::wstring rd = eng.Reading(); owner = c;
        if (commit.empty() && rd.empty() && !comp) { if (eng.mode == Engine::IDLE) wnd.Hide(); else Reposition(c); return; }
        Session* s = new Session(this, c, commit, true); HRESULT hs = E_FAIL;
        HRESULT h = c->RequestEditSession(cid, s, TF_ES_ASYNCDONTCARE | TF_ES_READWRITE, &hs);
        s->Release();
        if (FAILED(h) || FAILED(hs)) { if (!commit.empty()) SendUnicode(commit); RefreshUI(c); }   // 程式拒絕時也不掉字
    }
    void Reposition(ITfContext* c) {
        Session* s = new Session(this, c, L"", false); HRESULT hs = E_FAIL;
        HRESULT h = c->RequestEditSession(cid, s, TF_ES_ASYNCDONTCARE | TF_ES_READ, &hs);
        s->Release(); if (FAILED(h) || FAILED(hs)) RefreshUI(c);
    }
    void SelectEnd(TfEditCookie ec, ITfContext* c, ITfRange* rg) {
        ITfRange* e = 0; if (FAILED(rg->Clone(&e))) return;
        e->Collapse(ec, TF_ANCHOR_END);
        TF_SELECTION s; s.range = e; s.style.ase = TF_AE_NONE; s.style.fInterimChar = FALSE; c->SetSelection(ec, 1, &s); e->Release();
    }
    bool Begin(TfEditCookie ec, ITfContext* c) {
        if (comp) return true;
        ITfInsertAtSelection* ins = 0; ITfRange* rg = 0; ITfContextComposition* cc = 0;
        if (SUCCEEDED(c->QueryInterface(IID_ITfInsertAtSelection, (void**)&ins))) { if (FAILED(ins->InsertTextAtSelection(ec, TF_IAS_QUERYONLY, 0, 0, &rg))) rg = 0; ins->Release(); }
        if (rg && SUCCEEDED(c->QueryInterface(IID_ITfContextComposition, (void**)&cc))) { if (FAILED(cc->StartComposition(ec, rg, (ITfCompositionSink*)this, &comp))) comp = 0; cc->Release(); }
        if (comp) { compCtx = c; c->AddRef(); }
        if (rg) rg->Release();
        return comp != 0;
    }
    bool Finish(TfEditCookie ec, ITfContext* c, ITfComposition* k, const std::wstring& t, bool select) {
        ITfRange* rg = 0;
        if (FAILED(k->GetRange(&rg)) || !rg) return false;       // 已被程式結束
        ITfProperty* p = 0; if (SUCCEEDED(c->GetProperty(GUID_PROP_ATTRIBUTE, &p)) && p) { p->Clear(ec, rg); p->Release(); }
        rg->SetText(ec, 0, t.c_str(), (LONG)t.size()); if (select) SelectEnd(ec, c, rg);
        rg->Release(); k->EndComposition(ec); return true;
    }
    HRESULT Insert(TfEditCookie ec, ITfContext* c, const std::wstring& t) {
        ITfInsertAtSelection* ins = 0; ITfRange* rg = 0; HRESULT h = c->QueryInterface(IID_ITfInsertAtSelection, (void**)&ins);
        if (SUCCEEDED(h)) { h = ins->InsertTextAtSelection(ec, 0, t.c_str(), (LONG)t.size(), &rg); ins->Release(); }
        if (SUCCEEDED(h) && rg) { SelectEnd(ec, c, rg); rg->Release(); }
        return h;
    }
    static bool Same(IUnknown* a, IUnknown* b) {
        if (a == b) return true;
        IUnknown *x = 0, *y = 0; if (a) a->QueryInterface(IID_IUnknown, (void**)&x);
        if (b) b->QueryInterface(IID_IUnknown, (void**)&y);
        bool r = x && x == y; Rel(x); Rel(y); return r;
    }
    void End(TfEditCookie ec, ITfContext* c, const std::wstring& t) {
        ITfComposition* k = comp; comp = 0; Rel(compCtx);
        if (k) { if (!Finish(ec, c, k, t, true) && !t.empty()) Insert(ec, c, t); k->Release(); }
    }
    void Orphan() {                                              // 把目前組字交給原本的頁面自己收尾，跟之後的輸入完全脫鉤
        if (!comp) return;
        ITfContext* c = compCtx; compCtx = 0; Session* s = new Session(this, c, L"", true, comp); comp = 0;
        HRESULT hs; c->RequestEditSession(cid, s, TF_ES_ASYNCDONTCARE | TF_ES_READWRITE, &hs); s->Release(); c->Release();
    }
    HRESULT DoApply(TfEditCookie ec, ITfContext* c, const std::wstring& commit, const std::wstring& rd) {
        bool foreign = comp && compCtx != c;
        if (foreign && owner == c) { Orphan(); foreign = false; }
        if (!commit.empty()) {
            if (!foreign && Begin(ec, c)) End(ec, c, commit);
            else { HRESULT h = Insert(ec, c, commit); if (FAILED(h)) return h; }
        }
        if (foreign) return S_OK;
        if (!rd.empty()) {
            if (Begin(ec, c)) {
                ITfRange* rg = 0;
                if (SUCCEEDED(comp->GetRange(&rg)) && rg) {
                    rg->SetText(ec, 0, rd.c_str(), (LONG)rd.size());
                    ITfProperty* p = 0;
                    if (attr && SUCCEEDED(c->GetProperty(GUID_PROP_ATTRIBUTE, &p)) && p) { VARIANT x; VariantInit(&x); x.vt = VT_I4; x.lVal = attr; p->SetValue(ec, rg, &x); p->Release(); }
                    SelectEnd(ec, c, rg); rg->Release();
                }
            }
        } else if (comp) End(ec, c, L"");
        return S_OK;
    }
    STDMETHODIMP OnCompositionTerminated(TfEditCookie ec, ITfComposition* k) {   // 程式主動結束組字（例如滑鼠點別處）
        ITfRange* rg = 0; if (k && SUCCEEDED(k->GetRange(&rg)) && rg) { rg->SetText(ec, 0, L"", 0); rg->Release(); }
        if (comp && Same(comp, k)) { Rel(comp); Rel(compCtx); eng.Reset(); wnd.Hide(); }
        return S_OK;
    }
    void Dismiss() {
        eng.Reset(); eng.hist.clear(); wnd.Hide();
        Orphan();
    }
    ITfContext* Top() {
        ITfDocumentMgr* d = 0; ITfContext* c = 0;
        if (tm && tm->GetFocus(&d) == S_OK && d) { if (FAILED(d->GetTop(&c))) c = 0; d->Release(); }
        return c;
    }
    void Click(int i) { ITfContext* c = compCtx; if (c) c->AddRef(); else c = Top(); if (!c) { Dismiss(); return; } Out o = eng.Pick(i); if (o.changed) Apply(c, o.commit); c->Release(); }
    void Turn(int d) { eng.Page(d); RefreshUI(0); }

    // --- 視窗位置
    void FindPos(TfEditCookie ec, ITfContext* c) {
        wnd.haveAt = false;
        ITfContextView* v = 0; if (FAILED(c->GetActiveView(&v)) || !v) return;
        ITfRange* rg = 0;
        if (comp) comp->GetRange(&rg);
        if (!rg) { TF_SELECTION s; ZeroMemory(&s, sizeof s); ULONG n = 0; if (SUCCEEDED(c->GetSelection(ec, TF_DEFAULT_SELECTION, 1, &s, &n)) && n) rg = s.range; }
        if (rg) {
            RECT q; BOOL clip = FALSE; SetRectEmpty(&q);
            if (SUCCEEDED(v->GetTextExt(ec, rg, &q, &clip)) && q.bottom > q.top) { wnd.at = q; wnd.haveAt = true; }
            rg->Release();
        }
        v->Release();
    }
    void RefreshUI(ITfContext* c) {
        bool show = eng.mode == Engine::CAND || eng.mode == Engine::ASSOC || (eng.mode == Engine::READING && !comp);
        if (!show) { wnd.Hide(); return; }
        HWND o = 0; ITfContextView* v = 0;
        if (c && SUCCEEDED(c->GetActiveView(&v)) && v) { if (FAILED(v->GetWnd(&o))) o = 0; v->Release(); }
        wnd.Refresh(o ? o : GetFocus());
    }
    void WatchLayout(ITfDocumentMgr* d) {
        if (layoutCtx) {
            ITfSource* s = 0;
            if (ckLayout != TF_INVALID_COOKIE && SUCCEEDED(layoutCtx->QueryInterface(IID_ITfSource, (void**)&s))) { s->UnadviseSink(ckLayout); s->Release(); }
            Rel(layoutCtx); ckLayout = TF_INVALID_COOKIE;
        }
        if (!d) return;
        ITfContext* c = 0; if (FAILED(d->GetTop(&c)) || !c) return;
        ITfSource* s = 0;
        if (SUCCEEDED(c->QueryInterface(IID_ITfSource, (void**)&s))) { if (SUCCEEDED(s->AdviseSink(IID_LayoutSink, (ILayoutSink*)this, &ckLayout))) { layoutCtx = c; c->AddRef(); } else ckLayout = TF_INVALID_COOKIE; s->Release(); }
        c->Release();
    }
    STDMETHODIMP OnLayoutChange(ITfContext* c, int code, ITfContextView*) {
        if (code == 1 && !inLayout && wnd.h && IsWindowVisible(wnd.h)) { inLayout = true; Reposition(c); inLayout = false; }
        return S_OK;
    }

    // --- 焦點
    STDMETHODIMP OnInitDocumentMgr(ITfDocumentMgr*) { return S_OK; }
    STDMETHODIMP OnUninitDocumentMgr(ITfDocumentMgr*) { return S_OK; }
    STDMETHODIMP OnSetFocus(ITfDocumentMgr* d, ITfDocumentMgr*) { Dismiss(); if (d && eng.open != userOpen) SetOpen(userOpen); /* 程式自己關掉中文的不算，切過來一律回到使用者選的 */ shiftAlone = false; WatchLayout(d); MaybeReload(); return S_OK; }
    STDMETHODIMP OnPushContext(ITfContext*) { return S_OK; }
    STDMETHODIMP OnPopContext(ITfContext*) { return S_OK; }
    STDMETHODIMP OnSetThreadFocus() { shiftAlone = false; if (eng.open != userOpen) SetOpen(userOpen); if (btn) btn->Update(); return S_OK; }
    STDMETHODIMP OnKillThreadFocus() { Dismiss(); return S_OK; }

    STDMETHODIMP EnumDisplayAttributeInfo(IEnumTfDisplayAttributeInfo** e) { if (!e) return E_INVALIDARG; *e = new AttrEnum; return S_OK; }
    STDMETHODIMP GetDisplayAttributeInfo(REFGUID g, ITfDisplayAttributeInfo** i) { if (!i) return E_INVALIDARG; *i = 0; if (g != GUID_Attr) return E_INVALIDARG; *i = new AttrInfo; return S_OK; }
};

// ---------------------------------------------------------------- 語言列實作
STDMETHODIMP LangBtn::GetText(BSTR* b) {
    if (!b) return E_INVALIDARG;
    *b = SysAllocString(!tip || tip->eng.open ? (tip && tip->eng.full ? L"ㄅ全" : L"ㄅ半") : (tip->eng.full ? L"英全" : L"英半")); return *b ? S_OK : E_OUTOFMEMORY;
}
STDMETHODIMP LangBtn::OnClick(int click, POINT pt, const RECT*) {
    if (!tip) return S_OK;
    if (click != 1) { tip->SetUserOpen(!tip->eng.open); return S_OK; }
    HMENU m = CreatePopupMenu();
    AppendMenuW(m, MF_STRING, 1, tip->eng.open ? L"切換到英文\tCtrl+Space" : L"切換到注音\tCtrl+Space");
    AppendMenuW(m, MF_STRING, 2, tip->eng.full ? L"切換到半形\tShift+Space" : L"切換到全形\tShift+Space");
    AppendMenuW(m, MF_STRING, 3, L"設定…");
    HWND o = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_TOPMOST, L"STATIC", L"", WS_POPUP, 0, 0, 0, 0, 0, 0, g_inst, 0);
    SetForegroundWindow(o);
    AddRef(); UINT id = TrackPopupMenu(m, TPM_RETURNCMD | TPM_NONOTIFY | TPM_BOTTOMALIGN, pt.x, pt.y, 0, o, 0);
    DestroyMenu(m); DestroyWindow(o);
    if (tip && id == 1) tip->SetUserOpen(!tip->eng.open);
    if (tip && id == 2) tip->ToggleFull();
    if (id == 3) { wchar_t p[MAX_PATH]; ConfigPath(p); ShellExecuteW(0, L"open", L"notepad.exe", p, 0, SW_SHOWNORMAL); }
    Release(); return S_OK;
}
STDMETHODIMP LangBtn::GetIcon(HICON* out) {
    if (!out) return E_INVALIDARG;
    int n = GetSystemMetrics(SM_CXSMICON); if (n < 16) n = 16;
    DWORD light = 0, sz = 4;
    RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", L"SystemUsesLightTheme", RRF_RT_REG_DWORD, 0, &light, &sz);
    BITMAPINFO bi; ZeroMemory(&bi, sizeof bi); bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = n; bi.bmiHeader.biHeight = -n; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
    DWORD* px = 0; HDC dc = CreateCompatibleDC(0); HBITMAP bm = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, (void**)&px, 0, 0); HBITMAP mk = CreateBitmap(n, n, 1, 1, 0);
    *out = 0;
    if (bm && px) {
        HGDIOBJ ob = SelectObject(dc, bm);
        HFONT f = CreateFontW(-n + 1, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, L"Microsoft JhengHei UI"); HGDIOBJ of = SelectObject(dc, f);
        SetTextColor(dc, 0xffffff); SetBkMode(dc, TRANSPARENT); RECT q = {0, 0, n, n};
        bool open = !tip || tip->eng.open, full = tip && tip->eng.full;
        DrawTextW(dc, !open ? (full ? L"Ａ" : L"英") : full ? L"全" : L"ㄅ", 1, &q, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOCLIP); GdiFlush();
        for (int i = 0; i < n * n; i++) { DWORD a = px[i] & 0xff; px[i] = (a << 24) | (light ? 0 : (a << 16 | a << 8 | a)); }
        SelectObject(dc, of); SelectObject(dc, ob); DeleteObject(f);
        ICONINFO ii = { TRUE, 0, 0, mk, bm }; *out = CreateIconIndirect(&ii);
    }
    if (bm) DeleteObject(bm);
    if (mk) DeleteObject(mk);
    DeleteDC(dc);
    return *out ? S_OK : E_FAIL;
}

// ---------------------------------------------------------------- 候選字視窗實作
static UINT DpiOf(HWND h) {
    typedef UINT (WINAPI* F)(HWND); static F f = (F)(void*)GetProcAddress(GetModuleHandleW(L"user32.dll"), "GetDpiForWindow");
    UINT d = f && h ? f(h) : 0; if (!d) { HDC dc = GetDC(0); d = GetDeviceCaps(dc, LOGPIXELSY); ReleaseDC(0, dc); } return d;
}
SIZE CandWnd::Size() {
    Engine& e = tip->eng; SIZE z;
    if (e.mode == Engine::READING) { z.cx = S(84); z.cy = S(32); return z; }
    int rows = e.Count() < 9 ? e.Count() : 9; z.cx = S(142);
    size_t len = 0; for (int i = e.page * 9; i < e.page * 9 + 9 && i < e.Count(); i++) { size_t n = e.At(i).size(); if (n > len) len = n; }
    if (len > 4) z.cx += S(17) * (int)(len - 4);      // 自訂長詞：加寬
    z.cy = rows * S(25) + S(26) + 2; return z;
}
void CandWnd::Refresh(HWND owner) {
    HWND act = GetForegroundWindow();
    dpi = DpiOf(owner ? owner : act);
    if (!h) h = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE, kWnd, L"", WS_POPUP, 0, 0, 1, 1, owner ? GetAncestor(owner, GA_ROOT) : 0, 0, g_inst, this);
    if (!h) return;
    if (fdpi != dpi) {
        if (f) DeleteObject(f);
        if (fs) DeleteObject(fs);
        f = CreateFontW(-S(17), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Microsoft JhengHei UI");
        fs = CreateFontW(-S(14), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Microsoft JhengHei UI"); fdpi = dpi;
    }
    if (!haveAt) {                                      // 程式沒給位置：改用系統游標，再不行就放在滑鼠旁
        GUITHREADINFO g; g.cbSize = sizeof g;
        if (GetGUIThreadInfo(0, &g) && g.hwndCaret && g.rcCaret.bottom > g.rcCaret.top) { at = g.rcCaret; MapWindowPoints(g.hwndCaret, 0, (POINT*)&at, 2); }
        else if (!IsWindowVisible(h)) { POINT p; GetCursorPos(&p); SetRect(&at, p.x, p.y, p.x + 1, p.y + S(20)); }
    }
    SIZE z = Size(); MONITORINFO mi; mi.cbSize = sizeof mi; GetMonitorInfoW(MonitorFromRect(&at, MONITOR_DEFAULTTONEAREST), &mi);
    int x = at.left, y = at.bottom + S(4);
    if (y + z.cy > mi.rcWork.bottom) y = at.top - S(4) - z.cy;
    if (y < mi.rcWork.top) y = mi.rcWork.top;
    if (x + z.cx > mi.rcWork.right) x = mi.rcWork.right - z.cx;
    if (x < mi.rcWork.left) x = mi.rcWork.left;
    if (!IsWindowVisible(h)) { fg = act; GetAsyncKeyState(VK_LBUTTON); GetAsyncKeyState(VK_RBUTTON); SetTimer(h, 1, 100, 0); }
    SetWindowPos(h, HWND_TOPMOST, x, y, z.cx, z.cy, SWP_NOACTIVATE | SWP_SHOWWINDOW); InvalidateRect(h, 0, FALSE);
}
void CandWnd::Paint(HDC dc) {
    Engine& e = tip->eng; RECT c; GetClientRect(h, &c);
    HBRUSH w = CreateSolidBrush(RGB(255,255,255)), g = CreateSolidBrush(RGB(240,240,240)), b = CreateSolidBrush(RGB(160,160,160)), t = CreateSolidBrush(RGB(134,134,134));
    FillRect(dc, &c, w); SetBkMode(dc, TRANSPARENT); SetTextColor(dc, 0);
    HGDIOBJ of = SelectObject(dc, f);
    if (e.mode == Engine::READING) { std::wstring r = e.Reading(); RECT q = c; DrawTextW(dc, r.c_str(), (int)r.size(), &q, DT_CENTER | DT_VCENTER | DT_SINGLELINE); }
    else {
        int rh = S(25), n = e.Count(), top = e.page * 9, rows = n < 9 ? n : 9;
        for (int i = 0; i < 9 && top + i < n; i++) {
            if (i == e.sel) { RECT r = { 1, 1 + i * rh, c.right - S(21), 1 + (i + 1) * rh }; HBRUSH hb = CreateSolidBrush(RGB(204, 232, 255)); FillRect(dc, &r, hb); DeleteObject(hb); }
            wchar_t d = (wchar_t)(L'1' + i); RECT q = { S(9), 1 + i * rh, S(30), 1 + (i + 1) * rh }; DrawTextW(dc, &d, 1, &q, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
            std::wstring s = e.At(top + i); RECT k = { S(35), q.top, c.right - S(21), q.bottom }; DrawTextW(dc, s.c_str(), (int)s.size(), &k, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        }
        int bar = c.right - S(21), bh = rows * rh; RECT sb = { bar, 1, c.right, 1 + bh }; FillRect(dc, &sb, g);
        if (e.Pages() > 1) { int th = bh / e.Pages(); if (th < S(20)) th = S(20); int y = 1 + (bh - th) * e.page / (e.Pages() - 1); RECT q = { bar + S(9), y, bar + S(12), y + th }; FillRect(dc, &q, t); }
        RECT ft = { 0, 1 + bh, c.right, c.bottom }; FillRect(dc, &ft, g); SelectObject(dc, fs);
        wchar_t pg[32]; wsprintfW(pg, L"%d / %d", e.page + 1, e.Pages()); const wchar_t* s = e.mode == Engine::ASSOC ? L"Shift + 數字鍵" : pg;
        ft.left = S(8); DrawTextW(dc, s, -1, &ft, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    }
    SelectObject(dc, of); FrameRect(dc, &c, b); DeleteObject(w); DeleteObject(g); DeleteObject(b); DeleteObject(t);
}
LRESULT CALLBACK CandWnd::Proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_NCCREATE) SetWindowLongPtrW(h, GWLP_USERDATA, (LONG_PTR)((CREATESTRUCTW*)l)->lpCreateParams);
    CandWnd* t = (CandWnd*)GetWindowLongPtrW(h, GWLP_USERDATA);
    if (!t) return DefWindowProcW(h, m, w, l);
    switch (m) {
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
    case WM_ERASEBKGND: return 1;
    case WM_NCDESTROY: SetWindowLongPtrW(h, GWLP_USERDATA, 0); if (t->h == h) t->h = 0; break;
    case WM_PAINT: { PAINTSTRUCT p; HDC dc = BeginPaint(h, &p); RECT c; GetClientRect(h, &c); HDC mdc = CreateCompatibleDC(dc); HBITMAP b = CreateCompatibleBitmap(dc, c.right, c.bottom); HGDIOBJ o = SelectObject(mdc, b);
        t->Paint(mdc); BitBlt(dc, 0, 0, c.right, c.bottom, mdc, 0, 0, SRCCOPY); SelectObject(mdc, o); DeleteObject(b); DeleteDC(mdc); EndPaint(h, &p); return 0; }
    case WM_LBUTTONDOWN: { RECT c; GetClientRect(h, &c); int x = GET_X_LPARAM(l), y = GET_Y_LPARAM(l), rh = t->S(25), i = (y - 1) / rh, n = t->tip->eng.Count(), rows = n < 9 ? n : 9;
        if (t->tip->eng.mode == Engine::READING || i >= rows) return 0;
        t->tip->AddRef(); Tip* k = t->tip;
        if (x >= c.right - t->S(21)) k->Turn(y < rows * rh / 2 ? -1 : 1); else if (k->eng.page * 9 + i < n) k->Click(i);
        k->Release(); return 0; }
    case WM_MOUSEWHEEL: t->tip->Turn(GET_WHEEL_DELTA_WPARAM(w) > 0 ? -1 : 1); return 0;
    case WM_TIMER: { POINT p; GetCursorPos(&p); RECT q; GetWindowRect(h, &q);                 // 切換視窗或點別處就收掉，絕不殘留
        bool out = !PtInRect(&q, p) && (GetAsyncKeyState(VK_LBUTTON) | GetAsyncKeyState(VK_RBUTTON));
        if (out || GetForegroundWindow() != t->fg) { Tip* k = t->tip; k->AddRef(); k->Dismiss(); k->Release(); } return 0; }
    }
    return DefWindowProcW(h, m, w, l);
}

// ---------------------------------------------------------------- DLL 匯出
class Factory : public IClassFactory {
public:
    STDMETHODIMP QueryInterface(REFIID i, void** p) { if (!p) return E_POINTER; if (i == IID_IUnknown || i == IID_IClassFactory) { *p = this; AddRef(); return S_OK; } *p = 0; return E_NOINTERFACE; }
    STDMETHODIMP_(ULONG) AddRef() { InterlockedIncrement(&g_refs); return 2; }
    STDMETHODIMP_(ULONG) Release() { InterlockedDecrement(&g_refs); return 1; }
    STDMETHODIMP CreateInstance(IUnknown* o, REFIID i, void** p) { if (!p) return E_POINTER; *p = 0; if (o) return CLASS_E_NOAGGREGATION; Tip* t = new Tip; HRESULT h = t->QueryInterface(i, p); t->Release(); return h; }
    STDMETHODIMP LockServer(BOOL b) { if (b) InterlockedIncrement(&g_refs); else InterlockedDecrement(&g_refs); return S_OK; }
};
static Factory g_factory;
extern "C" BOOL WINAPI DllMain(HINSTANCE h, DWORD why, void* reserved) {
    if (why == DLL_PROCESS_ATTACH) { g_inst = h; DisableThreadLibraryCalls(h);
        WNDCLASSEXW c; ZeroMemory(&c, sizeof c); c.cbSize = sizeof c; c.style = CS_IME | CS_DROPSHADOW; c.lpfnWndProc = CandWnd::Proc; c.hInstance = h; c.hCursor = LoadCursorW(0, (LPCWSTR)IDC_ARROW); c.lpszClassName = kWnd; RegisterClassExW(&c); }
    else if (why == DLL_PROCESS_DETACH && !reserved) UnregisterClassW(kWnd, h);
    return TRUE;
}
STDAPI DllGetClassObject(REFCLSID c, REFIID i, void** p) { if (!p) return E_POINTER; *p = 0; return c == CLSID_BoBan ? g_factory.QueryInterface(i, p) : CLASS_E_CLASSNOTAVAILABLE; }
STDAPI DllCanUnloadNow() { return g_refs ? S_FALSE : S_OK; }

static const GUID* const kCats[] = { &GUID_TFCAT_TIP_KEYBOARD, &GUID_TFCAT_DISPLAYATTRIBUTEPROVIDER, &CAT_IMMERSIVE, &CAT_SYSTRAY };
#define CLSKEY L"Software\\Classes\\CLSID\\" BB_CLSID_STR
STDAPI DllUnregisterServer() {
    bool co = SUCCEEDED(CoInitialize(0));
    ITfCategoryMgr* m = 0; if (SUCCEEDED(CoCreateInstance(CLSID_TF_CategoryMgr, 0, CLSCTX_INPROC_SERVER, IID_ITfCategoryMgr, (void**)&m))) { for (int i = 0; i < 4; i++) m->UnregisterCategory(CLSID_BoBan, *kCats[i], CLSID_BoBan); m->Release(); }
    ITfInputProcessorProfiles* p = 0; if (SUCCEEDED(CoCreateInstance(CLSID_TF_InputProcessorProfiles, 0, CLSCTX_INPROC_SERVER, IID_ITfInputProcessorProfiles, (void**)&p))) { p->Unregister(CLSID_BoBan); p->Release(); }
    RegDeleteTreeW(HKEY_LOCAL_MACHINE, CLSKEY);
    if (co) CoUninitialize();
    return S_OK;
}
STDAPI DllRegisterServer() {
    wchar_t path[MAX_PATH]; DWORD n = GetModuleFileNameW(g_inst, path, MAX_PATH); if (!n || n >= MAX_PATH) return E_FAIL;
    HKEY k, s; if (RegCreateKeyExW(HKEY_LOCAL_MACHINE, CLSKEY, 0, 0, 0, KEY_WRITE, 0, &k, 0)) return SELFREG_E_CLASS;
    RegSetValueExW(k, 0, 0, REG_SZ, (const BYTE*)L"ㄅ半", 3 * sizeof(wchar_t));
    LONG e = RegCreateKeyExW(k, L"InprocServer32", 0, 0, 0, KEY_WRITE, 0, &s, 0);
    if (!e) { e = RegSetValueExW(s, 0, 0, REG_SZ, (const BYTE*)path, (n + 1) * sizeof(wchar_t)); RegSetValueExW(s, L"ThreadingModel", 0, REG_SZ, (const BYTE*)L"Apartment", 10 * sizeof(wchar_t)); RegCloseKey(s); }
    RegCloseKey(k); if (e) return SELFREG_E_CLASS;
    bool co = SUCCEEDED(CoInitialize(0));
    ITfInputProcessorProfiles* p = 0; HRESULT h = CoCreateInstance(CLSID_TF_InputProcessorProfiles, 0, CLSCTX_INPROC_SERVER, IID_ITfInputProcessorProfiles, (void**)&p);
    if (SUCCEEDED(h)) {
        h = p->Register(CLSID_BoBan);
        if (SUCCEEDED(h)) h = p->AddLanguageProfile(CLSID_BoBan, BB_LANG, GUID_Profile, L"ㄅ半注音", 4, path, n, 0);
        p->Release();
    }
    ITfCategoryMgr* m = 0;
    if (SUCCEEDED(h)) h = CoCreateInstance(CLSID_TF_CategoryMgr, 0, CLSCTX_INPROC_SERVER, IID_ITfCategoryMgr, (void**)&m);
    if (SUCCEEDED(h)) { for (int i = 0; i < 4 && SUCCEEDED(h); i++) h = m->RegisterCategory(CLSID_BoBan, *kCats[i], CLSID_BoBan); m->Release(); }
    if (co) CoUninitialize();
    if (FAILED(h)) DllUnregisterServer();
    return h;
}
