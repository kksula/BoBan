// ㄅ半 按鍵邏輯。純資料結構，不碰視窗、不碰系統，方便測試。
#pragma once
#include <windows.h>
#include <string>
#include <vector>
#include <map>

const wchar_t* SylChars(unsigned key);      // 音節 -> 候選字
const wchar_t* AssocChars(unsigned cp);     // 字 -> 聯想字
void LoadConfig(const wchar_t* path);
struct Config { bool assoc = true; bool shiftToggle = true; bool ctrlPunct = true; bool spaceToggle = true; bool idiom = true; bool capsEnglish = false;   // capsEnglish：Caps Lock 開著時打英文（舊ㄅ半的行為），預設關
    std::vector<std::wstring> words; std::map<unsigned, std::wstring> order, assocOrder; };
extern const Config* volatile g_cfgp;   // 唯讀快照，重新載入時整份換掉
#define g_cfg (*g_cfgp)

struct Out { bool eat = false; bool changed = false; bool beep = false; std::wstring commit; };

struct Engine {
    enum Mode { IDLE, READING, CAND, ASSOC };
    bool open = true, full = false;
    Mode mode = IDLE;
    unsigned char s[4] = {0,0,0,0};   // 聲 介 韻 調
    bool symbol = false;
    std::wstring cand;                // 候選字（UTF-16，可能有代理對）
    std::vector<std::wstring> items;  // 聯想清單：單字在前，成語接在後面
    std::wstring hist;                // 剛選出來的幾個字，用來接成語
    int page = 0;
    int sel = -1;                     // 反白在這一頁第幾個；-1 表示還沒用上下鍵

    Out Key(UINT vk, bool shift, bool ctrl, bool alt, bool win, bool caps);
    void Reset();
    void ToggleOpen() { Reset(); open = !open; }
    int Count() const;
    int Pages() const { return (Count() + 8) / 9; }
    std::wstring At(int i) const;
    std::wstring Reading() const;
    Out Pick(int indexOnPage);
    void Page(int d);
    void Move(int d);                 // 上／下一個
private:
    size_t picked = 0;
    Out KeyImpl(UINT vk, bool shift, bool ctrl, bool alt, bool win, bool caps);
    void Commit(Out& o, const std::wstring& t);
    void Lookup(Out& o);
};
