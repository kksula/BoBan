// 測試用宿主：一個支援 TSF 的迷你文字框 + 模擬按鍵
#define _WIN32_WINNT 0x0603
#include <initguid.h>
#include <windows.h>
#include <ole2.h>
#include <olectl.h>
#include <msctf.h>
#include <textstor.h>
#include <stdio.h>
#include <string>
#define TF_IPPMF_FORPROCESS 0x10000000
#define TF_IPPMF_DONTCARECURRENTINPUTLANGUAGE 4
#include "guids.h"
static std::string U(const std::wstring& w){char b[8192];int n=WideCharToMultiByte(CP_UTF8,0,w.c_str(),-1,b,8192,0,0);return n?b:"";}
static HWND g_h;
struct Store:ITextStoreACP{
 LONG r;std::wstring t;LONG a,b;ITextStoreACPSink*sink;DWORD lock;DWORD pend;bool refuse;
 Store():r(1),a(0),b(0),sink(0),lock(0),pend(0),refuse(false){}
 STDMETHODIMP QueryInterface(REFIID i,void**p){if(i==IID_IUnknown||i==IID_ITextStoreACP){*p=this;AddRef();return S_OK;}*p=0;return E_NOINTERFACE;}
 STDMETHODIMP_(ULONG)AddRef(){return ++r;}STDMETHODIMP_(ULONG)Release(){return --r;}
 STDMETHODIMP AdviseSink(REFIID,IUnknown*u,DWORD){if(sink)return S_OK;return u->QueryInterface(IID_ITextStoreACPSink,(void**)&sink);}
 STDMETHODIMP UnadviseSink(IUnknown*){if(sink){sink->Release();sink=0;}return S_OK;}
 STDMETHODIMP RequestLock(DWORD f,HRESULT*h){if(refuse){*h=TS_E_READONLY;return S_OK;}if(lock){if(f&TS_LF_SYNC){*h=TS_E_SYNCHRONOUS;}else{pend=f;*h=TS_S_ASYNC;}return S_OK;}
  lock=f;*h=sink->OnLockGranted(f);lock=0;while(pend){DWORD p=pend;pend=0;lock=p;sink->OnLockGranted(p);lock=0;}InvalidateRect(g_h,0,TRUE);return S_OK;}
 STDMETHODIMP GetStatus(TS_STATUS*s){s->dwDynamicFlags=0;s->dwStaticFlags=0;return S_OK;}
 STDMETHODIMP QueryInsert(LONG x,LONG y,ULONG,LONG*p,LONG*q){*p=x;*q=y;return S_OK;}
 STDMETHODIMP GetSelection(ULONG,ULONG n,TS_SELECTION_ACP*s,ULONG*g){*g=0;if(!n)return S_OK;s->acpStart=a;s->acpEnd=b;s->style.ase=TS_AE_END;s->style.fInterimChar=FALSE;*g=1;return S_OK;}
 STDMETHODIMP SetSelection(ULONG,const TS_SELECTION_ACP*s){a=s->acpStart;b=s->acpEnd;return S_OK;}
 STDMETHODIMP GetText(LONG s,LONG e,WCHAR*p,ULONG n,ULONG*g,TS_RUNINFO*ri,ULONG nr,ULONG*gr,LONG*nx){if(e<0)e=t.size();LONG k=e-s;if(k>(LONG)n)k=n;if(k<0)k=0;if(p&&k)memcpy(p,t.data()+s,k*2);*g=p?k:0;if(gr)*gr=0;if(nr&&ri){ri[0].uCount=k;ri[0].type=TS_RT_PLAIN;*gr=1;}*nx=s+k;return S_OK;}
 STDMETHODIMP SetText(DWORD,LONG s,LONG e,const WCHAR*p,ULONG n,TS_TEXTCHANGE*c){if(s<0||e>(LONG)t.size()||s>e){puts("!! bad SetText range");return TS_E_INVALIDPOS;}t.replace(s,e-s,p?p:L"",n);c->acpStart=s;c->acpOldEnd=e;c->acpNewEnd=s+n;a=b=s+n;return S_OK;}
 STDMETHODIMP GetFormattedText(LONG,LONG,IDataObject**){return E_NOTIMPL;}STDMETHODIMP GetEmbedded(LONG,REFGUID,REFIID,IUnknown**){return E_NOTIMPL;}
 STDMETHODIMP QueryInsertEmbedded(const GUID*,const FORMATETC*,BOOL*b){*b=FALSE;return S_OK;}STDMETHODIMP InsertEmbedded(DWORD,LONG,LONG,IDataObject*,TS_TEXTCHANGE*){return E_NOTIMPL;}
 STDMETHODIMP InsertTextAtSelection(DWORD f,const WCHAR*p,ULONG n,LONG*s,LONG*e,TS_TEXTCHANGE*c){if(f&TS_IAS_QUERYONLY){*s=a;*e=b;return S_OK;}LONG x=a,y=b;TS_TEXTCHANGE d;SetText(0,x,y,p,n,&d);if(s)*s=x;if(e)*e=x+n;if(c)*c=d;return S_OK;}
 STDMETHODIMP InsertEmbeddedAtSelection(DWORD,IDataObject*,LONG*,LONG*,TS_TEXTCHANGE*){return E_NOTIMPL;}
 STDMETHODIMP RequestSupportedAttrs(DWORD,ULONG,const TS_ATTRID*){return S_OK;}STDMETHODIMP RequestAttrsAtPosition(LONG,ULONG,const TS_ATTRID*,DWORD){return S_OK;}STDMETHODIMP RequestAttrsTransitioningAtPosition(LONG,ULONG,const TS_ATTRID*,DWORD){return S_OK;}
 STDMETHODIMP FindNextAttrTransition(LONG,LONG,ULONG,const TS_ATTRID*,DWORD,LONG*,BOOL*,LONG*){return E_NOTIMPL;}STDMETHODIMP RetrieveRequestedAttrs(ULONG,TS_ATTRVAL*,ULONG*g){*g=0;return S_OK;}
 STDMETHODIMP GetEndACP(LONG*p){*p=t.size();return S_OK;}STDMETHODIMP GetActiveView(TsViewCookie*v){*v=1;return S_OK;}
 STDMETHODIMP GetACPFromPoint(TsViewCookie,const POINT*,DWORD,LONG*){return E_NOTIMPL;}
 STDMETHODIMP GetTextExt(TsViewCookie,LONG s,LONG e,RECT*q,BOOL*c){POINT o={0,0};ClientToScreen(g_h,&o);SetRect(q,o.x+20+s*24,o.y+20,o.x+21+e*24,o.y+48);*c=FALSE;return S_OK;}
 STDMETHODIMP GetScreenExt(TsViewCookie,RECT*q){GetWindowRect(g_h,q);return S_OK;}STDMETHODIMP GetWnd(TsViewCookie,HWND*h){*h=g_h;return S_OK;}
};
static Store*S1;
static LRESULT CALLBACK WP(HWND h,UINT m,WPARAM w,LPARAM l){if(m==WM_PAINT){PAINTSTRUCT p;HDC d=BeginPaint(h,&p);HFONT f=CreateFontW(-24,0,0,0,400,0,0,0,DEFAULT_CHARSET,0,0,5,0,L"Noto Sans CJK TC");SelectObject(d,f);if(S1)TextOutW(d,20,16,S1->t.c_str(),S1->t.size());EndPaint(h,&p);DeleteObject(f);return 0;}return DefWindowProcW(h,m,w,l);}
static void Pump(int ms){DWORD t=GetTickCount();do{MSG m;while(PeekMessageW(&m,0,0,0,1)){TranslateMessage(&m);DispatchMessageW(&m);}Sleep(5);}while(GetTickCount()-t<(DWORD)ms);}
struct MCtx;extern void FlushM();static ITfKeystrokeMgr*K;static int eaten,passed;
static void Mod(UINT k,bool d){keybd_event((BYTE)k,0,d?0:KEYEVENTF_KEYUP,0);}
static void Press(UINT vk,bool sh=false,bool ct=false,bool al=false){BYTE s[256]={0};if(sh)Mod(VK_SHIFT,1);if(ct)Mod(VK_CONTROL,1);if(al)Mod(VK_MENU,1);if(sh)s[VK_SHIFT]=s[VK_LSHIFT]=0x80;if(ct)s[VK_CONTROL]=0x80;if(al)s[VK_MENU]=0x80;SetKeyboardState(s);BOOL e=0,f=0;
 K->TestKeyDown(vk,1,&e);if(e){K->KeyDown(vk,1,&f);eaten++;if(!f)puts("!! Test/KeyDown mismatch");}else{passed++;FlushM();if(vk==VK_BACK&&S1->a){TS_TEXTCHANGE c;S1->SetText(0,S1->a-1,S1->a,L"",0,&c);if(S1->sink)S1->sink->OnTextChange(0,&c);}}
 K->TestKeyUp(vk,0,&e);if(e)K->KeyUp(vk,0,&f);FlushM();ZeroMemory(s,256);SetKeyboardState(s);if(sh)Mod(VK_SHIFT,0);if(ct)Mod(VK_CONTROL,0);if(al)Mod(VK_MENU,0);}
static void Type(const char*k){for(;*k;k++){bool sh=false;if(*k=='^'){sh=true;k++;}UINT v=*k;switch(*k){case',':v=VK_OEM_COMMA;break;case'.':v=VK_OEM_PERIOD;break;case';':v=VK_OEM_1;break;case'/':v=VK_OEM_2;break;case'-':v=VK_OEM_MINUS;break;case'<':v=VK_BACK;break;case'!':v=VK_ESCAPE;break;default:if(*k>='a'&&*k<='z')v=*k-32;}Press(v,sh);}}
static int bad;static void Is(const char*n,const wchar_t*w){Pump(20);bool ok=S1->t==w;if(!ok)bad++;printf("%s %s: [%s]%s\n",ok?"ok  ":"FAIL",n,U(S1->t).c_str(),ok?"":(" want ["+U(w)+"]").c_str());fflush(stdout);}
static bool CandVisible(){struct X{static BOOL CALLBACK F(HWND h,LPARAM l){wchar_t c[64];GetClassNameW(h,c,64);if(!lstrcmpW(c,L"BoBanCandidate")&&IsWindowVisible(h))*(bool*)l=true;return TRUE;}};bool v=false;EnumThreadWindows(GetCurrentThreadId(),X::F,(LPARAM)&v);return v;}

#include "stubs.h"
#include <vector>
#define TF_S_ASYNC ((HRESULT)0x00040300)
#define TF_E_SYNCHRONOUS ((HRESULT)0x80040208)
static int g_lock,g_live;static bool g_async;static int viol;
#define NEED if(!g_lock){viol++;puts("!! edit outside session");return TF_E_NOLOCK;}
#define REF LONG r=1;STDMETHODIMP_(ULONG)AddRef()override{return ++r;}STDMETHODIMP_(ULONG)Release()override{LONG n=--r;if(!n){g_live--;delete this;}return n;}
struct MR:BR{REF LONG s,e;MR(LONG a,LONG b):s(a),e(b){g_live++;}virtual ~MR(){}
 STDMETHODIMP QueryInterface(REFIID i,void**p)override{if(i==IID_IUnknown||i==IID_ITfRange){*p=this;r++;return S_OK;}*p=0;return E_NOINTERFACE;}
 STDMETHODIMP SetText(TfEditCookie,DWORD,const WCHAR*p,LONG n)override;
 STDMETHODIMP Collapse(TfEditCookie,TfAnchor a)override{if(a==TF_ANCHOR_END)s=e;else e=s;return S_OK;}
 STDMETHODIMP Clone(ITfRange**o)override{*o=new MR(s,e);return S_OK;}};
static LONG cS=-1,cE;static ITfCompositionSink*g_cs;
STDMETHODIMP MR::SetText(TfEditCookie,DWORD,const WCHAR*p,LONG n){NEED if(s<0||e>(LONG)S1->t.size()||s>e){viol++;puts("!! bad range");return E_FAIL;}S1->t.replace(s,e-s,p,n);if(cS>=0&&s==cS)cE=s+n;e=s+n;S1->a=S1->b=e;InvalidateRect(g_h,0,TRUE);return S_OK;}
struct MK:BK{REF bool ended=false;MK(){g_live++;}virtual ~MK(){}STDMETHODIMP QueryInterface(REFIID,void**p)override{*p=0;return E_NOINTERFACE;}
 STDMETHODIMP GetRange(ITfRange**o)override{if(ended){*o=0;return E_UNEXPECTED;}*o=new MR(cS,cE);return S_OK;}
 STDMETHODIMP EndComposition(TfEditCookie)override{NEED if(ended){viol++;puts("!! double end");return E_UNEXPECTED;}ended=true;cS=-1;if(g_cs){g_cs->Release();g_cs=0;}return S_OK;}};
static MK*g_k;
struct MP:BP{REF MP(){g_live++;}virtual ~MP(){}STDMETHODIMP QueryInterface(REFIID,void**p)override{*p=0;return E_NOINTERFACE;}STDMETHODIMP SetValue(TfEditCookie,ITfRange*,const VARIANT*)override{NEED return S_OK;}STDMETHODIMP Clear(TfEditCookie,ITfRange*)override{NEED return S_OK;}};
struct MCtx;static MCtx*g_cur;static void Use(MCtx*);
struct MCtx:BC,BCC,BV,BI,BS{std::wstring pt;LONG pa=0,pb=0,ps=-1,pe=0;ITfCompositionSink*pk=0;MK*pm=0;LONG r=1;IUnknown*lay=0;std::vector<ITfEditSession*>q;
 STDMETHODIMP QueryInterface(REFIID i,void**p)override{if(i==IID_IUnknown||i==IID_ITfContext)*p=(ITfContext*)this;else if(i==IID_ITfContextComposition)*p=(ITfContextComposition*)this;else if(i==IID_ITfInsertAtSelection)*p=(ITfInsertAtSelection*)this;else if(i==IID_ITfSource)*p=(ITfSource*)this;else{*p=0;return E_NOINTERFACE;}r++;return S_OK;}
 STDMETHODIMP_(ULONG)AddRef()override{return ++r;}STDMETHODIMP_(ULONG)Release()override{return --r;}
 void Flush(){while(!q.empty()){ITfEditSession*s=q[0];q.erase(q.begin());MCtx*pv=g_cur;Use(this);g_lock++;s->DoEditSession(1);g_lock--;Use(pv);s->Release();}}
 STDMETHODIMP RequestEditSession(TfClientId,ITfEditSession*s,DWORD,HRESULT*h)override{if(S1->refuse){*h=TS_E_READONLY;return S_OK;}if(g_async){s->AddRef();q.push_back(s);*h=TF_S_ASYNC;return S_OK;}if(g_lock){*h=TF_E_SYNCHRONOUS;return S_OK;}MCtx*pv=g_cur;Use(this);g_lock++;*h=s->DoEditSession(1);g_lock--;Use(pv);return S_OK;}
 STDMETHODIMP GetSelection(TfEditCookie,ULONG,ULONG,TF_SELECTION*s,ULONG*n)override{NEED s->range=new MR(S1->a,S1->b);*n=1;return S_OK;}
 STDMETHODIMP SetSelection(TfEditCookie,ULONG,const TF_SELECTION*s)override{NEED MR*m=(MR*)s->range;S1->a=m->s;S1->b=m->e;return S_OK;}
 STDMETHODIMP GetActiveView(ITfContextView**v)override{*v=this;r++;return S_OK;}STDMETHODIMP GetProperty(REFGUID,ITfProperty**p)override{*p=new MP;return S_OK;}
 STDMETHODIMP StartComposition(TfEditCookie,ITfRange*g,ITfCompositionSink*k,ITfComposition**o)override{NEED if(cS>=0){viol++;puts("!! nested comp");}cS=((MR*)g)->s;cE=((MR*)g)->e;g_cs=k;k->AddRef();g_k=new MK;*o=g_k;return S_OK;}
 STDMETHODIMP GetTextExt(TfEditCookie,ITfRange*g,RECT*q,WINBOOL*c)override{return S1->GetTextExt(0,((MR*)g)->s,((MR*)g)->e,q,c);}STDMETHODIMP GetWnd(HWND*h)override{*h=g_h;return S_OK;}
 STDMETHODIMP InsertTextAtSelection(TfEditCookie,DWORD,const WCHAR*,LONG,ITfRange**o)override{*o=new MR(S1->a,S1->b);return S_OK;}
 STDMETHODIMP AdviseSink(REFIID,IUnknown*u,DWORD*c)override{lay=u;u->AddRef();*c=1;return S_OK;}STDMETHODIMP UnadviseSink(DWORD)override{if(lay){lay->Release();lay=0;}return S_OK;}
 void Terminate(){if(cS<0)return;ITfCompositionSink*k=g_cs;g_lock++;k->OnCompositionTerminated(1,g_k);g_lock--;if(g_k)g_k->ended=true;cS=-1;if(g_cs){g_cs->Release();g_cs=0;}}
};
static void Use(MCtx*n){if(n==g_cur)return;MCtx*o=g_cur;if(o){o->pt=S1->t;o->pa=S1->a;o->pb=S1->b;o->ps=cS;o->pe=cE;o->pk=g_cs;o->pm=g_k;}if(n){S1->t=n->pt;S1->a=n->pa;S1->b=n->pb;cS=n->ps;cE=n->pe;g_cs=n->pk;g_k=n->pm;}g_cur=n;}
static std::vector<MCtx*>g_all;static MCtx*M;void FlushM(){for(size_t i=0;i<g_all.size();i++)g_all[i]->Flush();}
static ITfContext*g_cx;
struct Proxy:ITfThreadMgr,ITfKeystrokeMgr{ITfThreadMgr*m;ITfKeyEventSink*k;LONG r;Proxy(ITfThreadMgr*x):m(x),k(0),r(1){}
 STDMETHODIMP QueryInterface(REFIID i,void**p){if(i==IID_ITfKeystrokeMgr){*p=(ITfKeystrokeMgr*)this;r++;return S_OK;}if(i==IID_ITfThreadMgr||i==IID_IUnknown){*p=(ITfThreadMgr*)this;r++;return S_OK;}return m->QueryInterface(i,p);}
 STDMETHODIMP_(ULONG)AddRef(){return ++r;}STDMETHODIMP_(ULONG)Release(){return --r;}
 STDMETHODIMP Activate(TfClientId*c){return m->Activate(c);}STDMETHODIMP Deactivate(){return m->Deactivate();}STDMETHODIMP CreateDocumentMgr(ITfDocumentMgr**d){return m->CreateDocumentMgr(d);}
 STDMETHODIMP EnumDocumentMgrs(IEnumTfDocumentMgrs**e){return m->EnumDocumentMgrs(e);}STDMETHODIMP GetFocus(ITfDocumentMgr**d){return m->GetFocus(d);}STDMETHODIMP SetFocus(ITfDocumentMgr*d){return m->SetFocus(d);}
 STDMETHODIMP AssociateFocus(HWND h,ITfDocumentMgr*d,ITfDocumentMgr**o){return m->AssociateFocus(h,d,o);}STDMETHODIMP IsThreadFocus(BOOL*b){return m->IsThreadFocus(b);}STDMETHODIMP GetFunctionProvider(REFCLSID c,ITfFunctionProvider**f){return m->GetFunctionProvider(c,f);}
 STDMETHODIMP EnumFunctionProviders(IEnumTfFunctionProviders**e){return m->EnumFunctionProviders(e);}STDMETHODIMP GetGlobalCompartment(ITfCompartmentMgr**c){return m->GetGlobalCompartment(c);}
 STDMETHODIMP AdviseKeyEventSink(TfClientId,ITfKeyEventSink*s,BOOL){if(k)return CONNECT_E_ADVISELIMIT;k=s;k->AddRef();return S_OK;}STDMETHODIMP UnadviseKeyEventSink(TfClientId){if(!k)return CONNECT_E_NOCONNECTION;k->Release();k=0;return S_OK;}
 STDMETHODIMP GetForeground(CLSID*){return E_NOTIMPL;}
 STDMETHODIMP TestKeyDown(WPARAM w,LPARAM l,BOOL*e){*e=0;return k->OnTestKeyDown(g_cx,w,l,e);}STDMETHODIMP TestKeyUp(WPARAM w,LPARAM l,BOOL*e){*e=0;return k->OnTestKeyUp(g_cx,w,l,e);}
 STDMETHODIMP KeyDown(WPARAM w,LPARAM l,BOOL*e){*e=0;return k->OnKeyDown(g_cx,w,l,e);}STDMETHODIMP KeyUp(WPARAM w,LPARAM l,BOOL*e){*e=0;return k->OnKeyUp(g_cx,w,l,e);}
 STDMETHODIMP GetPreservedKey(ITfContext*,const TF_PRESERVEDKEY*,GUID*){return E_NOTIMPL;}STDMETHODIMP IsPreservedKey(REFGUID,const TF_PRESERVEDKEY*,BOOL*){return E_NOTIMPL;}STDMETHODIMP PreserveKey(TfClientId,REFGUID,const TF_PRESERVEDKEY*,const WCHAR*,ULONG){return E_NOTIMPL;}STDMETHODIMP UnpreserveKey(REFGUID,const TF_PRESERVEDKEY*){return E_NOTIMPL;}STDMETHODIMP SetPreservedKeyDescription(REFGUID,const WCHAR*,ULONG){return E_NOTIMPL;}STDMETHODIMP GetPreservedKeyDescription(REFGUID,BSTR*){return E_NOTIMPL;}STDMETHODIMP SimulatePreservedKey(ITfContext*,REFGUID,BOOL*){return E_NOTIMPL;}
};
int wmain(int argc,wchar_t**argv){SetConsoleOutputCP(65001);CoInitialize(0);
 HMODULE d=LoadLibraryW(argv[1]);if(!d){printf("load fail %lu\n",GetLastError());return 9;}
 printf("DllRegisterServer=%08lx\n",((HRESULT(WINAPI*)())(void*)GetProcAddress(d,"DllRegisterServer"))());
 WNDCLASSW c={0};c.lpfnWndProc=WP;c.hInstance=GetModuleHandle(0);c.lpszClassName=L"H";c.hbrBackground=(HBRUSH)(COLOR_WINDOW+1);RegisterClassW(&c);
 g_h=CreateWindowW(L"H",L"TSF host",WS_OVERLAPPEDWINDOW|WS_VISIBLE,100,100,700,160,0,0,c.hInstance,0);SetForegroundWindow(g_h);SetFocus(g_h);Pump(400);
 ITfThreadMgr*tm=0;HRESULT h=CoCreateInstance(CLSID_TF_ThreadMgr,0,CLSCTX_INPROC_SERVER,IID_ITfThreadMgr,(void**)&tm);TfClientId app=0;h|=tm->Activate(&app);
 ITfDocumentMgr*dm=0,*dm2=0;tm->CreateDocumentMgr(&dm);tm->CreateDocumentMgr(&dm2);S1=new Store;ITfContext*cx=0;TfEditCookie ec;h=dm->CreateContext(app,0,S1,&cx,&ec);printf("ctx %08lx push %08lx\n",h,dm->Push(cx));
 tm->SetFocus(dm);g_cx=cx;{std::wstring md=argc>2?argv[2]:L"";if(md!=L"wine"){M=new MCtx;g_all.push_back(M);Use(M);g_cx=M;g_async=md==L"async";}}Proxy*px=new Proxy(tm);K=px;
 IClassFactory*cf=0;((HRESULT(WINAPI*)(REFCLSID,REFIID,void**))(void*)GetProcAddress(d,"DllGetClassObject"))(CLSID_BoBan,IID_IClassFactory,(void**)&cf);
 ITfInputProcessorProfileMgr*pm=0;ITfInputProcessorProfiles*pp=0;CoCreateInstance(CLSID_TF_InputProcessorProfiles,0,CLSCTX_INPROC_SERVER,IID_ITfInputProcessorProfiles,(void**)&pp);
 pp->QueryInterface(IID_ITfInputProcessorProfileMgr,(void**)&pm);
 ITfClientId*ci=0;tm->QueryInterface(IID_ITfClientId,(void**)&ci);TfClientId cid=0;ci->GetClientId(CLSID_BoBan,&cid);ITfTextInputProcessor*tip=0;
 h=cf->CreateInstance(0,IID_ITfTextInputProcessor,(void**)&tip);printf("create %08lx activate %08lx\n",h,tip->Activate(px,cid));fflush(stdout);
 Pump(50);
 Type("su3");Is("選字中（組字顯示）",L"ㄋㄧˇ");printf("cand visible=%d\n",CandVisible());if(argc>3&&!lstrcmpW(argv[3],L"shot")){Pump(1500);}
 Type("1");Is("你",L"你");Type("!");
 Type("u31");Is("以",L"你以");printf("assoc visible=%d\n",CandVisible());if(argc>3&&!lstrcmpW(argv[3],L"shot"))Pump(2500);
 Type("^1");Is("Shift+1 聯想",L"你以上");Type("!");
 Type("<<<");Is("退格交回程式",L"");
 Type("g4");Press(VK_NEXT);if(argc>3&&!lstrcmpW(argv[3],L"shot"))Pump(2500);Type("1");Is("第二頁",L"試");Type("!<");
 Type("g4su31");Is("連打",L"市你");Type("!<<");
 Type("g4");Press('C',false,true);Is("選字中 Ctrl+C",L"");
 Type("su3");tm->SetFocus(dm2);FlushM();Pump(30);tm->SetFocus(dm);Is("切換焦點",L"");printf("visible after focus change=%d\n",CandVisible());
 Type("su31");Is("切回來能打",L"你");Type("!<");
 if(M){Type("su");Is("組字中",L"ㄋㄧ");M->Terminate();M->Flush();Is("滑鼠點走（程式結束組字）",L"");Type("su31");Is("之後能打",L"你");Type("!<");}
 Type("g4");Press(VK_ESCAPE);Is("Esc 取消",L"");
 if(M){ // 長時間切換測試：隨機打到一半就切走，換頁後立刻檢查能不能正常打
  std::vector<MCtx*>pg(1,M);for(int i=0;i<3;i++){pg.push_back(new MCtx);g_all.push_back(pg.back());}
  const char*wn[]={"點別的輸入框","換頁但沒通知輸入法","Alt+Tab","Tab","Ctrl+Tab","點滑鼠中斷打字"};const char*sn[]={"沒在打","注音打一半","選字窗開著","選字窗第二頁","聯想字開著"};
  int rounds=argc>3&&!lstrcmpW(argv[3],L"long")?1000:100,cnt[6]={0},err[6]={0},stc[5]={0},cur=0,dead=0,left=0,wrong=0,ghost=0;unsigned q=20261216;
  #define RND(n) ((q=q*1103515245+12345,(q>>16)&0x7fff)%(n))
  for(int i=0;i<rounds;i++){int st=RND(5),w=RND(6);cnt[w]++;stc[st]++;int e0=dead+left+wrong+ghost;
   for(int k=RND(4);k--;)Type(RND(2)?"su31cl31":"ji31");Type("!");
   if(st==1)Type(RND(2)?"su":"g");else if(st==2)Type("g4");else if(st==3){Type("g4");Press(VK_SPACE);}else if(st==4)Type("u31");
   int p0=passed;
   if(w==2){Press(VK_MENU,0,0,true);Press(VK_TAB,0,0,true);px->k->OnSetFocus(FALSE);}
   if(w==3){Press(VK_TAB);if(passed==p0){dead++;printf("!! Tab 被吃掉 #%d\n",i);}}
   if(w==4){Press(VK_TAB,false,true);if(passed==p0)dead++;}
   if(w==5&&cS>=0)M->Terminate();
   int old=cur;cur=(cur+1+RND(3))%4;M=pg[cur];g_cx=M;Use(M);
   if(w==0||w==5){tm->SetFocus(dm2);tm->SetFocus(dm);}
   if(w==2)px->k->OnSetFocus(TRUE);
   FlushM();Pump(1);
   if(w!=1&&CandVisible()){ghost++;printf("!! 視窗殘留 #%d\n",i);}
   std::wstring want=S1->t;static const UINT pk[]={VK_SPACE,VK_RETURN,VK_LEFT,VK_DOWN,VK_NUMPAD5,VK_DELETE};
   if(RND(2)){UINT k=pk[RND(6)];p0=passed;Press(k);if(passed==p0){dead++;printf("!! 第 %d 次：%s + %s 後，鍵 %02x 沒反應\n",i,wn[w],sn[st],k);}}
   Type("su31");want+=L"\x4f60";if(S1->t!=want){wrong++;printf("!! 第 %d 次：%s + %s，打出 [%s] 應為 [%s]\n",i,wn[w],sn[st],U(S1->t).c_str(),U(want).c_str());}
   Type("!");for(size_t k=0;k<pg[old]->pt.size();k++)if(pg[old]->pt[k]>=0x3105&&pg[old]->pt[k]<=0x3129){left++;printf("!! 第 %d 次：原頁殘留注音 [%s]（%s + %s）\n",i,U(pg[old]->pt).c_str(),wn[w],sn[st]);break;}
   if(S1->t.size()>60){S1->t=L"";S1->a=S1->b=0;}
   err[w]+=dead+left+wrong+ghost-e0;}
  printf("%s 切換 %d 次：按鍵沒反應 %d，打錯字 %d，注音殘留 %d，視窗殘留 %d\n",dead+left+wrong+ghost?"FAIL":"PASS",rounds,dead,wrong,left,ghost);
  for(int i=0;i<6;i++)printf("   %s：%d 次，問題 %d\n",wn[i],cnt[i],err[i]);
  for(int i=0;i<5;i++)printf("   [切走時] %s：%d 次\n",sn[i],stc[i]);
  if(dead+left+wrong+ghost)bad++;M=pg[0];g_cx=M;Use(M);S1->t=L"";S1->a=S1->b=0;}
 {BYTE s[256]={0};s[VK_CONTROL]=s[VK_LCONTROL]=0x80;s[VK_SHIFT]=s[VK_LSHIFT]=0x80;const char*k="su31";S1->t=L"";S1->a=S1->b=0;
  for(const char*p=k;*p;p++){UINT v=*p>='a'?*p-32:*p;SetKeyboardState(s);BOOL e=0,f=0;K->TestKeyDown(v,1,&e);if(e)K->KeyDown(v,1,&f);FlushM();}
  ZeroMemory(s,256);SetKeyboardState(s);Is("切視窗後 Windows 誤以為 Ctrl/Shift 按著",L"你");Type("!");S1->t=L"";S1->a=S1->b=0;}
 S1->refuse=true;Type("su3");printf("拒絕編輯時 visible=%d\n",CandVisible());Type("!");S1->refuse=false;Type("su31");Is("程式拒絕過後能恢復",L"你");Type("!<");
 unsigned r=7;for(int i=0;i<20000;i++){r=r*1103515245+12345;UINT v=8+((r>>16)%220);if(v==VK_SHIFT||v==VK_LSHIFT||v==VK_RSHIFT||v==VK_CAPITAL||v==VK_NUMLOCK||v==VK_SCROLL||v==VK_SNAPSHOT)continue;Press(v,((r>>25)&7)==0,((r>>28)&15)==0);if(i%500==0){tm->SetFocus(dm2);tm->SetFocus(dm);FlushM();Pump(1);}}
 Press(VK_ESCAPE);{TS_TEXTCHANGE ch;LONG n=S1->t.size();S1->SetText(0,0,n,L"",0,&ch);S1->sink->OnTextChange(0,&ch);}
 Type("su31");if(S1->t!=L"你"){Type("!<");Press(VK_SPACE,true);{TS_TEXTCHANGE ch;LONG n=S1->t.size();S1->SetText(0,0,n,L"",0,&ch);S1->sink->OnTextChange(0,&ch);}Type("su31");}
 Is("亂按兩萬次後還能打",L"你");
 for(int i=0;i<200;i++){tip->Deactivate();tip->Activate(px,cid);}Type("<su31");Is("停用再啟用 200 次",L"你");
 printf("gdi=%lu user=%lu\n",GetGuiResources(GetCurrentProcess(),0),GetGuiResources(GetCurrentProcess(),1));
 tip->Deactivate();printf("tip refs=%lu proxy=%ld\n",tip->Release(),px->r);cf->Release();HRESULT(WINAPI*cu)()=(HRESULT(WINAPI*)())(void*)GetProcAddress(d,"DllCanUnloadNow");if(M)printf("ctx refs=%ld live objs=%d violations=%d\n",M->r,g_live,viol);printf("CanUnload=%08lx eaten=%d passed=%d\nbad=%d\n",cu(),eaten,passed,bad);fflush(stdout);
 if(argc>3&&!lstrcmpW(argv[3],L"shot"))return bad;
 printf("DllUnregisterServer=%08lx\n",((HRESULT(WINAPI*)())(void*)GetProcAddress(d,"DllUnregisterServer"))());return bad;}
