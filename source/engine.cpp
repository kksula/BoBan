#include "engine.h"
#include "data.h"
#include "idiom.h"
#include <algorithm>
#include <stdlib.h>
static const Config kDefault;
const Config* volatile g_cfgp = &kDefault;

static const wchar_t kC[] = L"\x3105\x3106\x3107\x3108\x3109\x310a\x310b\x310c\x310d\x310e\x310f\x3110\x3111\x3112\x3113\x3114\x3115\x3116\x3117\x3118\x3119";
static const wchar_t kM[] = L"\x3127\x3128\x3129";
static const wchar_t kV[] = L"\x311a\x311b\x311c\x311d\x311e\x311f\x3120\x3121\x3122\x3123\x3124\x3125\x3126";
static const wchar_t kT[] = L"\x02ca\x02c7\x02cb\x02d9";
static const wchar_t* const kSlot[4] = { kC, kM, kV, kT };
static const wchar_t kSymbols[] =
    L"，。、「」『』：；？！…—～（）【】《》〈〉・※○●◎△▲□■☆★→←↑↓↖↗↙↘"
    L"＋－×÷＝≠≦≧±√∞℃％＠＃＄＆＊♀♂①②③④⑤⑥⑦⑧⑨⑩";

static const wchar_t* Find(const Ent* t, int n, unsigned k) {
    int a = 0, b = n - 1;
    while (a <= b) { int m = (a + b) / 2; if (t[m].k == k) return t[m].s; if (t[m].k < k) a = m + 1; else b = m - 1; }
    return 0;
}
const wchar_t* SylChars(unsigned k) {
    std::map<unsigned, std::wstring>::const_iterator i = g_cfg.order.find(k);
    return i != g_cfg.order.end() ? i->second.c_str() : Find(kSyl, sizeof kSyl / sizeof *kSyl, k);
}
const wchar_t* AssocChars(unsigned k) {
    std::map<unsigned, std::wstring>::const_iterator i = g_cfg.assocOrder.find(k);
    return i != g_cfg.assocOrder.end() ? i->second.c_str() : Find(kAssoc, sizeof kAssoc / sizeof *kAssoc, k);
}

// 標準（大千）鍵盤
static bool MapKey(UINT vk, int& slot, int& val) {
    static const char keys[] = "1QAZ2WSXEDCRFV5TGBYHN" "UJM" "8IK\x01" "9OL\x02" "0P\x03\x04\x05" "6347";
    char c = 0;
    if ((vk >= '0' && vk <= '9') || (vk >= 'A' && vk <= 'Z')) c = (char)vk;
    else if (vk == VK_OEM_COMMA) c = 1; else if (vk == VK_OEM_PERIOD) c = 2;
    else if (vk == VK_OEM_1) c = 3; else if (vk == VK_OEM_2) c = 4; else if (vk == VK_OEM_MINUS) c = 5;
    if (!c) return false;
    const char* p = strchr(keys, c); if (!p) return false;
    int i = int(p - keys);
    if (i < 21) { slot = 0; val = i + 1; } else if (i < 24) { slot = 1; val = i - 20; }
    else if (i < 37) { slot = 2; val = i - 23; } else { slot = 3; val = i - 36; }
    return true;
}
static wchar_t Ascii(UINT vk, bool shift, bool caps) {
    if (vk >= 'A' && vk <= 'Z') return (wchar_t)((shift != caps) ? vk : vk + 32);
    if (vk >= '0' && vk <= '9') return shift ? L")!@#$%^&*("[vk - '0'] : (wchar_t)vk;
    if (vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9) return (wchar_t)(L'0' + vk - VK_NUMPAD0);
    switch (vk) {
    case VK_SPACE: return L' ';
    case VK_MULTIPLY: return L'*'; case VK_ADD: return L'+'; case VK_SUBTRACT: return L'-';
    case VK_DECIMAL: return L'.'; case VK_DIVIDE: return L'/';
    case VK_OEM_1: return shift ? L':' : L';'; case VK_OEM_2: return shift ? L'?' : L'/';
    case VK_OEM_3: return shift ? L'~' : L'`'; case VK_OEM_4: return shift ? L'{' : L'[';
    case VK_OEM_5: return shift ? L'|' : L'\\'; case VK_OEM_6: return shift ? L'}' : L']';
    case VK_OEM_7: return shift ? L'"' : L'\''; case VK_OEM_COMMA: return shift ? L'<' : L',';
    case VK_OEM_PERIOD: return shift ? L'>' : L'.'; case VK_OEM_MINUS: return shift ? L'_' : L'-';
    case VK_OEM_PLUS: return shift ? L'+' : L'=';
    }
    return 0;
}
// 舊ㄅ半的中文標點：Ctrl、Ctrl+Shift 組合
static wchar_t CtrlPunct(UINT vk, bool shift) {
    if (!shift) switch (vk) {
    case VK_OEM_COMMA: return L'，'; case VK_OEM_PERIOD: return L'。'; case VK_OEM_7: return L'、';
    case VK_OEM_1: return L'；'; case VK_OEM_4: return L'【'; case VK_OEM_6: return L'】';
    } else switch (vk) {
    case VK_OEM_1: return L'：'; case '1': return L'！'; case VK_OEM_2: return L'？';
    case VK_OEM_4: return L'｛'; case VK_OEM_6: return L'｝';
    }
    return 0;
}

void Engine::Reset() { mode = IDLE; s[0] = s[1] = s[2] = s[3] = 0; symbol = false; cand.clear(); items.clear(); page = 0; sel = -1; }
static bool Hi(wchar_t c) { return c >= 0xd800 && c < 0xdc00; }
int Engine::Count() const { if (!items.empty()) return (int)items.size(); int n = 0; for (size_t i = 0; i < cand.size(); i++) { if (Hi(cand[i])) i++; n++; } return n; }
std::wstring Engine::At(int k) const {
    if (!items.empty()) return k >= 0 && k < (int)items.size() ? items[k] : std::wstring();
    for (size_t i = 0; i < cand.size(); i++) { size_t l = Hi(cand[i]) ? 2 : 1; if (!k--) return cand.substr(i, l); i += l - 1; }
    return L"";
}
std::wstring Engine::Reading() const {
    if (mode != READING && mode != CAND) return L"";
    if (symbol) return L"`";
    std::wstring r; for (int i = 0; i < 4; i++) if (s[i]) r += kSlot[i][s[i] - 1];
    return r;
}
// 把「開頭等於 pre」的成語和自訂詞的剩餘部分加到清單最後
static void AddPhrases(std::vector<std::wstring>& v, const std::wstring& pre) {
    std::vector<std::pair<int, const wchar_t*> > hit;
    for (size_t i = 0; i < g_cfg.words.size(); i++) if (g_cfg.words[i].size() > pre.size() && !g_cfg.words[i].compare(0, pre.size(), pre)) hit.push_back(std::make_pair(-1, g_cfg.words[i].c_str()));
    if (g_cfg.idiom && pre.size() < 4) for (size_t i = 0; i < sizeof kIdiom / sizeof *kIdiom; i++) if (!wcsncmp(kIdiom[i].s, pre.c_str(), pre.size())) hit.push_back(std::make_pair((int)kIdiom[i].rank, kIdiom[i].s));
    std::stable_sort(hit.begin(), hit.end(), [](const std::pair<int, const wchar_t*>& a, const std::pair<int, const wchar_t*>& b) { return a.first < b.first; });
    for (size_t i = 0; i < hit.size(); i++) { std::wstring r = hit[i].second + pre.size(); if (std::find(v.begin(), v.end(), r) == v.end()) v.push_back(r); }
}
void Engine::Commit(Out& o, const std::wstring& text) {
    std::wstring t = text;
    Reset(); o.commit += t; o.changed = true; picked += t.size();
    hist += t; if (hist.size() > 6) hist.erase(0, hist.size() - 6);
    if (g_cfg.assoc && !t.empty()) {
        size_t z = t.size(); unsigned cp = t[z - 1];
        if (z > 1 && Hi(t[z - 2])) cp = 0x10000 + ((t[z - 2] - 0xd800) << 10) + (t[z - 1] - 0xdc00);
        const wchar_t* a = AssocChars(cp);
        for (size_t i = 0; a && a[i]; ) { size_t l = Hi(a[i]) && a[i + 1] ? 2 : 1; items.push_back(std::wstring(a + i, l)); i += l; }
        for (size_t n = hist.size(); n >= 1; n--) AddPhrases(items, hist.substr(hist.size() - n));
        if (!items.empty()) mode = ASSOC;
    }
}
void Engine::Lookup(Out& o) {
    const wchar_t* c = SylChars(((s[0] * 4 + s[1]) * 14 + s[2]) * 5 + s[3]);
    o.changed = true;
    if (!c || !*c) { o.beep = true; s[3] = 0; return; }   // 沒有這個音：留著讓使用者改
    cand = c; page = 0;
    if (Count() == 1) { Commit(o, At(0)); return; }
    mode = CAND;
}
void Engine::Page(int d) { int n = Pages(); if (n > 0) page = ((page + d) % n + n) % n; if (sel >= 0) sel = 0; }
void Engine::Move(int d) {
    int n = Count(); if (n < 1) return;
    int i = sel < 0 ? (d > 0 ? page * 9 : page * 9 - 1) : page * 9 + sel + d;
    i = (i % n + n) % n; page = i / 9; sel = i % 9;
}
Out Engine::Pick(int i) {
    Out o; o.eat = true; int k = page * 9 + i;
    if ((mode == CAND || mode == ASSOC) && i >= 0 && i < 9 && k < Count()) Commit(o, At(k)); else o.beep = true;
    return o;
}

// 原則：任何鍵都不會「沒反應」。不認得的鍵一律清掉組字、交還給程式。
Out Engine::Key(UINT vk, bool shift, bool ctrl, bool alt, bool win, bool caps) {
    switch (vk) {
    case VK_SHIFT: case VK_LSHIFT: case VK_RSHIFT: case VK_CONTROL: case VK_LCONTROL: case VK_RCONTROL: case VK_MENU: case VK_LMENU: case VK_RMENU: return Out();
    }
    picked = 0;
    Out o = KeyImpl(vk, shift, ctrl, alt, win, caps);
    if (!o.eat || o.commit.size() > picked) hist.clear();      // 按了別的鍵或打了標點：前後文斷掉，不再接成語
    return o;
}
Out Engine::KeyImpl(UINT vk, bool shift, bool ctrl, bool alt, bool win, bool caps) {
    Out o;
    switch (vk) {                                  // 修飾鍵本身不影響狀態
    case VK_SHIFT: case VK_LSHIFT: case VK_RSHIFT: case VK_CONTROL: case VK_LCONTROL: case VK_RCONTROL:
    case VK_MENU: case VK_LMENU: case VK_RMENU: case VK_LWIN: case VK_RWIN: case VK_CAPITAL: case VK_NUMLOCK: case VK_SCROLL:
        return o;
    }
    if (open && !caps && ctrl && !win && g_cfg.ctrlPunct) {
        bool table = alt && !shift && vk == VK_OEM_COMMA;        // Ctrl+Alt+, 符號表
        wchar_t p = alt ? 0 : CtrlPunct(vk, shift);
        if (p || table) {
            if (mode == CAND && !symbol) o.commit = Pick(sel < 0 ? 0 : sel).commit;
            Reset(); o.eat = o.changed = true;
            if (p) o.commit += p; else { symbol = true; cand = kSymbols; mode = CAND; }
            return o;
        }
    }
    if (ctrl || alt || win) { if (mode != IDLE) { Reset(); o.changed = true; } return o; }
    if (vk == VK_SPACE && shift && g_cfg.spaceToggle) { Reset(); full = !full; o.eat = o.changed = true; return o; }

    wchar_t a = Ascii(vk, shift, caps);
    if (caps && !g_cfg.capsEnglish) caps = false;   // Caps Lock 不影響注音
    if (!open || caps) {
        if (mode != IDLE) { Reset(); o.changed = true; }
        if (full && a) { o.eat = o.changed = true; o.commit = std::wstring(1, a == L' ' ? (wchar_t)0x3000 : (wchar_t)(a + 0xfee0)); }
        return o;
    }

    if (mode == ASSOC) {
        if (shift && vk >= '1' && vk <= '9' && page * 9 + int(vk - '1') < Count()) return Pick(vk - '1');
        if (sel >= 0 && vk == VK_RETURN) return Pick(sel);        // 用上下鍵選過才攔 Enter
        if (vk == VK_DOWN || vk == VK_UP) { Move(vk == VK_DOWN ? 1 : -1); o.eat = o.changed = true; return o; }
        if (Pages() > 1 && !shift && vk == VK_SPACE) { Page(1); o.eat = o.changed = true; return o; }   // 跟舊ㄅ半一樣：空白鍵翻下一頁（只有一頁就照常打空格）
        if (Pages() > 1 && (vk == VK_NEXT || vk == VK_PRIOR)) {   // 有按沒按 Shift 都能翻頁；左右鍵留給游標
            Page(vk == VK_NEXT ? 1 : -1); o.eat = o.changed = true; return o; }
        Reset(); o.changed = true;
        if (vk == VK_ESCAPE) { o.eat = true; return o; }
    }
    if (mode == CAND) {
        int d = -1;
        if (!shift && vk >= '1' && vk <= '9') d = vk - '1';
        if (vk >= VK_NUMPAD1 && vk <= VK_NUMPAD9) d = vk - VK_NUMPAD1;
        if (d >= 0) return Pick(d);
        switch (vk) {
        case VK_DOWN: Move(1); o.eat = o.changed = true; return o;
        case VK_UP: Move(-1); o.eat = o.changed = true; return o;
        case VK_SPACE: case VK_NEXT: case VK_RIGHT: Page(1); o.eat = o.changed = true; return o;
        case VK_PRIOR: case VK_LEFT: Page(-1); o.eat = o.changed = true; return o;
        case VK_RETURN: return Pick(sel < 0 ? 0 : sel);
        case VK_ESCAPE: Reset(); o.eat = o.changed = true; return o;
        case VK_BACK: o.eat = o.changed = true; cand.clear(); page = 0; sel = -1; mode = READING; s[3] = 0; if (symbol) Reset(); return o;
        }
        if (a) { Out p = Pick(sel < 0 ? 0 : sel); o.commit = p.commit; o.changed = true; Reset(); }   // 沒選就接著打：送出反白的字，沒反白就送這頁第一個
        else { Reset(); o.changed = true; return o; }
    }
    if (mode == READING) {
        switch (vk) {
        case VK_SPACE: o.eat = true; s[3] = 0; Lookup(o); return o;
        case VK_ESCAPE: Reset(); o.eat = o.changed = true; return o;
        case VK_BACK: o.eat = o.changed = true; for (int i = 3; i >= 0; i--) if (s[i]) { s[i] = 0; break; }
            if (!s[0] && !s[1] && !s[2]) Reset();
            return o;
        case VK_RETURN: Reset(); o.eat = o.changed = o.beep = true; return o;
        }
    }
    int sl, v;
    if (!shift && MapKey(vk, sl, v)) {
        o.eat = true;
        if (sl == 3) { if (mode != READING) { o.beep = true; return o; } s[3] = (unsigned char)v; Lookup(o); return o; }
        s[sl] = (unsigned char)v; mode = READING; o.changed = true; return o;
    }
    if (mode == READING) { Reset(); o.changed = true; }
    // 其餘符號照鍵盤：半形交回程式打半形，全形轉成對應的全形字
    wchar_t p = 0;
    if (full && a) p = a == L' ' ? (wchar_t)0x3000 : (wchar_t)(a + 0xfee0);
    else if (a && !o.commit.empty()) p = a;       // 前面已有字要送出，這個鍵一起送，順序才不會亂
    if (p) { o.commit += p; o.eat = o.changed = true; }
    return o;
}

static unsigned EncodeSyl(const std::wstring& k) {
    int v[4] = {0,0,0,0};
    for (size_t i = 0; i < k.size(); i++) {
        bool ok = false;
        for (int j = 0; j < 4; j++) if (const wchar_t* p = wcschr(kSlot[j], k[i])) { v[j] = int(p - kSlot[j]) + 1; ok = true; break; }
        if (!ok) return 0;
    }
    return (v[0] || v[1] || v[2]) ? ((v[0] * 4 + v[1]) * 14 + v[2]) * 5 + v[3] : 0;
}
static std::wstring Merge(const std::wstring& first, const wchar_t* rest) {
    std::wstring r, all = first + (rest ? rest : L"");
    for (size_t i = 0; i < all.size(); ) {
        size_t l = Hi(all[i]) && i + 1 < all.size() ? 2 : 1; std::wstring c = all.substr(i, l); i += l;
        if (c[0] > 32 && r.find(c) == std::wstring::npos) r += c;
    }
    return r;
}
void LoadConfig(const wchar_t* path) {
    Config c;
    HANDLE f = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, 0, OPEN_EXISTING, 0, 0);
    if (f == INVALID_HANDLE_VALUE) return;
    DWORD n = GetFileSize(f, 0), got = 0;
    std::string b; if (n && n < (1u << 20)) { b.resize(n); if (!ReadFile(f, &b[0], n, &got, 0)) got = 0; b.resize(got); }
    CloseHandle(f);
    if (b.empty()) return;
    int wn = MultiByteToWideChar(CP_UTF8, 0, b.data(), (int)b.size(), 0, 0);
    std::wstring t(wn, 0); MultiByteToWideChar(CP_UTF8, 0, b.data(), (int)b.size(), &t[0], wn);
    size_t pos = t[0] == 0xfeff ? 1 : 0;
    while (pos < t.size()) {
        size_t e = t.find(L'\n', pos); if (e == std::wstring::npos) e = t.size();
        std::wstring l = t.substr(pos, e - pos); pos = e + 1;
        while (!l.empty() && l[l.size() - 1] <= 32) l.erase(l.size() - 1);
        if (l.empty() || l[0] == L'#') continue;
        size_t q = l.find(L'=');
        if (q != std::wstring::npos) {
            bool on = l.find(L"\x95dc", q) == std::wstring::npos;    // 關
            if (!l.compare(0, 2, L"成語")) c.idiom = on;
            else if (!l.compare(0, 2, L"\x806f\x60f3")) c.assoc = on;       // 聯想
            else if (!l.compare(0, 6, L"Ctrl標點")) c.ctrlPunct = on;
            else if (!l.compare(0, 4, L"Caps")) c.capsEnglish = on;
            else if (!l.compare(0, 7, L"Shift空白")) c.spaceToggle = on;
            else if (!l.compare(0, 5, L"Shift")) c.shiftToggle = on;
            continue;
        }
        size_t sp = l.find_first_of(L" \t\x3000"); if (sp == std::wstring::npos) continue;
        std::wstring k = l.substr(0, sp), r = l.substr(sp);
        if (k == L"加詞") {
            for (size_t i = 0; i < r.size(); ) {
                size_t b = r.find_first_not_of(L" \t\x3000", i); if (b == std::wstring::npos) break;
                size_t e2 = r.find_first_of(L" \t\x3000", b); if (e2 == std::wstring::npos) e2 = r.size();
                if (e2 - b > 1 && e2 - b <= 20) c.words.push_back(r.substr(b, e2 - b));
                i = e2;
            }
            continue;
        }
        unsigned id = EncodeSyl(k);
        if (id) c.order[id] = Merge(r, Find(kSyl, sizeof kSyl / sizeof *kSyl, id));
        else if (k.size() == 1 || (k.size() == 2 && Hi(k[0]))) {
            unsigned cp = k.size() == 1 ? k[0] : 0x10000 + ((k[0] - 0xd800) << 10) + (k[1] - 0xdc00);
            c.assocOrder[cp] = Merge(r, Find(kAssoc, sizeof kAssoc / sizeof *kAssoc, cp));
        }
    }
    g_cfgp = new Config(c);   // 舊的不釋放，別的執行緒可能還在用；只有改設定時才會發生
}
