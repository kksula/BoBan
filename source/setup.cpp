// ㄅ半 安裝／移除程式
#define _WIN32_WINNT 0x0603
#include <windows.h>
#include <shlobj.h>
#include <shellapi.h>
#include <string>
#include "guids.h"
typedef std::wstring S;
static const wchar_t* T = L"ㄅ半注音";
static const wchar_t* UN = L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\BoBan";
static S Env(const wchar_t* e) { wchar_t b[MAX_PATH]; ExpandEnvironmentStringsW(e, b, MAX_PATH); return b; }
static bool quiet;
static int Msg(const S& m, UINT f) { return quiet ? IDYES : MessageBoxW(0, m.c_str(), T, f | MB_SETFOREGROUND); }
static DWORD Run(const S& cmd) {
    STARTUPINFOW si; ZeroMemory(&si, sizeof si); si.cb = sizeof si; PROCESS_INFORMATION pi; S c = cmd;
    if (!CreateProcessW(0, &c[0], 0, 0, FALSE, CREATE_NO_WINDOW, 0, 0, &si, &pi)) return GetLastError() | 0x10000;
    WaitForSingleObject(pi.hProcess, 60000); DWORD x = 1; GetExitCodeProcess(pi.hProcess, &x); CloseHandle(pi.hProcess); CloseHandle(pi.hThread); return x;
}
// 使用中的 DLL 不能覆寫，但可以改名；舊檔下次重開機時刪除
static void MoveAway(const S& p) {
    if (GetFileAttributesW(p.c_str()) == INVALID_FILE_ATTRIBUTES || DeleteFileW(p.c_str())) return;
    wchar_t t[32]; wsprintfW(t, L".old%lu", GetTickCount()); S o = p + t;
    if (MoveFileExW(p.c_str(), o.c_str(), 0)) MoveFileExW(o.c_str(), 0, MOVEFILE_DELAY_UNTIL_REBOOT);
}
static bool Extract(int id, const S& p) {
    HRSRC r = FindResourceW(0, MAKEINTRESOURCEW(id), (LPCWSTR)RT_RCDATA); if (!r) return false;
    DWORD n = SizeofResource(0, r), w = 0; const void* d = LockResource(LoadResource(0, r));
    HANDLE f = CreateFileW(p.c_str(), GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0); if (f == INVALID_HANDLE_VALUE) return false;
    bool ok = WriteFile(f, d, n, &w, 0) && w == n; CloseHandle(f); return ok;
}
static void Link(const S& lnk, const S& exe, const S& args, const S& icon) {
    IShellLinkW* s = 0; if (FAILED(CoCreateInstance(CLSID_ShellLink, 0, CLSCTX_INPROC_SERVER, IID_IShellLinkW, (void**)&s))) return;
    s->SetPath(exe.c_str()); s->SetArguments(args.c_str()); s->SetIconLocation(icon.c_str(), 0);
    IPersistFile* f = 0; if (SUCCEEDED(s->QueryInterface(IID_IPersistFile, (void**)&f))) { f->Save(lnk.c_str(), TRUE); f->Release(); } s->Release();
}
static bool UserList(bool add) {     // 加入／移出目前使用者的輸入法清單
    typedef BOOL (WINAPI* F)(LPCWSTR, DWORD); HMODULE h = LoadLibraryW(L"input.dll"); if (!h) return false; bool ok = false;
    F f = (F)(void*)GetProcAddress(h, "InstallLayoutOrTip"); if (f) ok = f(L"0404:" BB_CLSID_STR BB_PROFILE_STR, add ? 0 : 1) != 0; FreeLibrary(h); return ok;
}
static void SetStr(HKEY k, const wchar_t* n, const S& v) { RegSetValueExW(k, n, 0, REG_SZ, (const BYTE*)v.c_str(), DWORD(v.size() + 1) * 2); }

int WINAPI wWinMain(HINSTANCE, HINSTANCE, LPWSTR cl, int) {
    CoInitialize(0); SetProcessDPIAware();
    S c = cl ? cl : L""; quiet = c.find(L"/q") != S::npos; bool un = c.find(L"/u") != S::npos;
    S dir = Env(L"%ProgramFiles%\\BoBan"), d64 = dir + L"\\boban64.dll", d32 = dir + L"\\boban32.dll", self = dir + L"\\BoBan-Setup.exe";
    S data = Env(L"%ProgramData%\\BoBan"), cfg = data + L"\\settings.txt", menu = Env(L"%ProgramData%\\Microsoft\\Windows\\Start Menu\\Programs\\BoBan");
    S r64 = Env(L"%windir%\\System32\\regsvr32.exe"), r32 = Env(L"%windir%\\SysWOW64\\regsvr32.exe");
    bool has = GetFileAttributesW(d64.c_str()) != INVALID_FILE_ATTRIBUTES;
    if (!un && has && !quiet) {
        int a = Msg(L"已經安裝過ㄅ半了。\n\n「是」＝更新／重新安裝\n「否」＝移除", MB_YESNOCANCEL | MB_ICONQUESTION); if (a == IDCANCEL) return 0; un = a == IDNO;
    } else if (un) { if (Msg(L"要移除ㄅ半嗎？", MB_YESNO | MB_ICONQUESTION) != IDYES) return 0; }
    else if (Msg(L"要安裝ㄅ半注音輸入法嗎？\n\n裝好後按 Win+空白鍵 就能切換到它，隨時可以移除。", MB_YESNO | MB_ICONQUESTION) != IDYES) return 0;

    if (un) {
        UserList(false);
        Run(L"\"" + r64 + L"\" /s /u \"" + d64 + L"\""); Run(L"\"" + r32 + L"\" /s /u \"" + d32 + L"\"");
        MoveAway(d64); MoveAway(d32); DeleteFileW((menu + L"\\ㄅ半 設定.lnk").c_str()); DeleteFileW((menu + L"\\移除 ㄅ半.lnk").c_str()); RemoveDirectoryW(menu.c_str());
        RegDeleteKeyExW(HKEY_LOCAL_MACHINE, UN, KEY_WOW64_64KEY, 0);
        if (!DeleteFileW(self.c_str())) MoveFileExW(self.c_str(), 0, MOVEFILE_DELAY_UNTIL_REBOOT);
        if (!RemoveDirectoryW(dir.c_str())) MoveFileExW(dir.c_str(), 0, MOVEFILE_DELAY_UNTIL_REBOOT);
        Msg(L"已移除。還開著的程式可能要重開才會完全放掉，重開機後檔案會清乾淨。\n\n你的設定檔留在 " + cfg, MB_OK | MB_ICONINFORMATION); return 0;
    }
    CreateDirectoryW(dir.c_str(), 0); MoveAway(d64); MoveAway(d32);
    if (!Extract(64, d64) || !Extract(32, d32)) { Msg(L"檔案寫不進 " + dir + L"\n可能被防毒軟體擋下了。", MB_OK | MB_ICONERROR); return 1; }
    CreateDirectoryW(data.c_str(), 0);
    if (GetFileAttributesW(cfg.c_str()) == INVALID_FILE_ATTRIBUTES) Extract(10, cfg);
    Run(Env(L"%windir%\\System32\\icacls.exe") + L" \"" + cfg + L"\" /grant *S-1-5-32-545:(M) *S-1-15-2-1:(R) /q");   // 一般使用者可改、商店 App 可讀
    DWORD a = Run(L"\"" + r64 + L"\" /s \"" + d64 + L"\""), b = Run(L"\"" + r32 + L"\" /s \"" + d32 + L"\"");
    if (a || b) { wchar_t m[128]; wsprintfW(m, L"註冊失敗（64 位元 %lu，32 位元 %lu）。\n請把這個畫面截圖給我。", a, b); Msg(m, MB_OK | MB_ICONERROR); return 2; }
    bool listed = UserList(true);
    wchar_t me[MAX_PATH]; GetModuleFileNameW(0, me, MAX_PATH); if (lstrcmpiW(me, self.c_str())) CopyFileW(me, self.c_str(), FALSE);
    CreateDirectoryW(menu.c_str(), 0); Link(menu + L"\\ㄅ半 設定.lnk", Env(L"%windir%\\System32\\notepad.exe"), L"\"" + cfg + L"\"", self); Link(menu + L"\\移除 ㄅ半.lnk", self, L"/u", self);
    HKEY k; if (!RegCreateKeyExW(HKEY_LOCAL_MACHINE, UN, 0, 0, 0, KEY_WRITE | KEY_WOW64_64KEY, 0, &k, 0)) {
        SetStr(k, L"DisplayName", L"ㄅ半注音輸入法"); SetStr(k, L"DisplayVersion", L"1.0.6"); SetStr(k, L"DisplayIcon", self); SetStr(k, L"UninstallString", L"\"" + self + L"\" /u"); SetStr(k, L"QuietUninstallString", L"\"" + self + L"\" /u /q");
        DWORD one = 1; RegSetValueExW(k, L"NoModify", 0, REG_DWORD, (BYTE*)&one, 4); RegSetValueExW(k, L"NoRepair", 0, REG_DWORD, (BYTE*)&one, 4); RegCloseKey(k);
    }
S how = L"設定 > 時間與語言 > 語言與地區 > 中文（繁體，台灣）右邊的「…」 > 語言選項 > 新增鍵盤 > ㄅ半注音";
    Msg(listed ? L"裝好了。\n\n1. 按 Win+空白鍵，選「ㄅ半注音」\n2. 已經開著的程式要關掉重開才打得出來\n\n清單裡沒看到的話，登出再登入一次，或手動加入：\n" + how
               : L"檔案裝好了，但沒能自動加進鍵盤清單。請手動加入：\n\n" + how, MB_OK | MB_ICONINFORMATION);
    return 0;
}
