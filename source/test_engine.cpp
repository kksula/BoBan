#include "engine.h"
#include <stdio.h>
static int fails;
static std::string U(const std::wstring& w){char b[4096];int n=WideCharToMultiByte(CP_UTF8,0,w.c_str(),-1,b,4096,0,0);return n?b:"";}
// 小寫=一般鍵 ^x=Shift+x；回傳送出文字，未攔截的鍵以 <vk> 表示
static std::wstring T(Engine& e,const char*k){std::wstring r;for(;*k;k++){bool sh=false;if(*k=='^'){sh=true;k++;}
 UINT v=*k;switch(*k){case ',':v=VK_OEM_COMMA;break;case '.':v=VK_OEM_PERIOD;break;case ';':v=VK_OEM_1;break;case '/':v=VK_OEM_2;break;case '-':v=VK_OEM_MINUS;break;
 case '<':v=VK_BACK;break;case '!':v=VK_ESCAPE;break;case '\n':v=VK_RETURN;break;case '>':v=VK_RIGHT;break;case '`':v=VK_OEM_3;break;case '[':v=VK_OEM_4;break;case '@':v=VK_DELETE;break;
 default:if(*k>='a'&&*k<='z')v=*k-32;}
 Out o=e.Key(v,sh,0,0,0,0);r+=o.commit;if(!o.eat){wchar_t b[16];wsprintfW(b,L"<%02x>",v);r+=b;}}return r;}
static void C(const char*n,const std::wstring&a,const wchar_t*b){bool ok=a==b;if(!ok)fails++;printf("%s %s: %s%s%s\n",ok?"ok  ":"FAIL",n,U(a).c_str(),ok?"":" want ",ok?"":U(b).c_str());}
int main(){SetConsoleOutputCP(65001);
 {Engine e;C("你好",T(e,"su31cl31"),L"你好");}
 {Engine e;C("以+聯想",T(e,"u31^1"),L"以上");}
 {Engine e;T(e,"u31");std::wstring c;for(int i=0;i<9;i++)c+=e.At(i);C("以聯想順序",c,L"上及來免後下前為往");}
 {Engine e;C("換頁",T(e,"g4 1"),L"試");}
 {Engine e;C("一聲",T(e,"rup 1"),L"今");}
 {Engine e;C("沒選接著打",T(e,"g4su31"),L"市你");}
 {Engine e;C("半形 Shift 符號交回程式",T(e,"^,^.^/^1^;^9["),L"<bc><be><bf><31><ba><39><db>");}
 {Engine e;e.full=true;C("全形符號",T(e,"^,^.^/^1^;^9["),L"＜＞？！：（［");}
 {Engine e;std::wstring r;UINT k[]={VK_OEM_COMMA,VK_OEM_PERIOD,VK_OEM_7,VK_OEM_1,VK_OEM_4,VK_OEM_6};for(UINT v:k)r+=e.Key(v,0,1,0,0,0).commit;UINT q[]={VK_OEM_1,'1',VK_OEM_2,VK_OEM_4,VK_OEM_6};for(UINT v:q)r+=e.Key(v,1,1,0,0,0).commit;C("Ctrl 標點",r,L"，。、；【】：！？｛｝");}
 {Engine e;T(e,"u31");C("聯想字開著 Ctrl+Shift+1",e.Key('1',1,1,0,0,0).commit,L"！");}
 {Engine e;T(e,"g4");C("選字中 Ctrl+,",e.Key(VK_OEM_COMMA,0,1,0,0,0).commit,L"市，");}
 {Engine e;e.ToggleOpen();Out o=e.Key(VK_OEM_COMMA,0,1,0,0,0);C("英 狀態 Ctrl+, 不攔",o.eat?L"吃":L"放",L"放");}
 {Engine e;Out o=e.Key('C',0,1,0,0,0);C("Ctrl+C 不攔",o.eat?L"吃":L"放",L"放");}
 {Engine e;e.Key(VK_OEM_COMMA,0,1,1,0,0);C("Ctrl+Alt+, 符號表",T(e,"4"),L"「");}
 {Engine e;C("選字中接半形標點",T(e,"g4^/"),L"市?");C("注音打一半接 !",T(e,"g^1"),L"<31>");}
 {Engine e;C("以 後接 ! 仍是選聯想",T(e,"u31^1"),L"以上");}
 {Config c;c.ctrlPunct=false;c.spaceToggle=false;const Config*o=g_cfgp;g_cfgp=&c;Engine e;C("Ctrl標點關閉",e.Key(VK_OEM_COMMA,0,1,0,0,0).commit,L"");T(e,"^ ");C("Shift+空白停用",e.full?L"全":L"半",L"半");g_cfgp=o;}
 {Engine e;C("退格改聲母",T(e,"g<j4"),L"");C(" 讀音",e.Reading(),L"ㄨˋ");}
 {Engine e;C("改調",T(e,"g4<31"),L"使");}
 {Engine e;C("全形",T(e,"^ ^a"),L"Ａ");}
 {Engine e;C("組字中按方向鍵放行",T(e,"g>"),L"<27>");C(" 清空",e.Reading(),L"");}
 {Engine e;C("選字中按Delete放行",T(e,"g4@"),L"<2e>");}
 {Engine e;C("無此音",T(e,"1234"),L"");printf("mode %d\n",e.mode);}
 {Engine e;C("` 照鍵盤",T(e,"`"),L"<c0>");}
 {Engine e;C("單一候選直接出",T(e,"xk7^1"),L"了解");}
 {Config c;c.idiom=false;const Config*o=g_cfgp;int bad=0,n=0;const wchar_t*ks[]={L"為",L"以",L"一",L"電",L"不"};
  for(auto w:ks){const wchar_t*a=AssocChars(w[0]);std::wstring got;Engine e;const char*key=w[0]==L'為'?"jo6":w[0]==L'以'?"u3":w[0]==L'一'?"u ":w[0]==L'電'?"2u04":"1j4";
   T(e,key);int p=0;while(e.mode==Engine::CAND&&e.At(p)!=w&&p<e.Count())p++;if(e.mode==Engine::CAND){e.page=p/9;e.Pick(p%9);}
   size_t L=wcslen(a);for(size_t i=0;i<L;i++)got+=e.At((int)i);if(got!=a)bad++;n++;printf("   %s：原本 %d 字，後面接 %d 個成語，第一個 [%s] 在第 %d 頁\n",U(w).c_str(),(int)L,e.Count()-(int)L,U(e.At((int)L)).c_str(),(int)L/9+1);}
  C("原本聯想字的順序完全不變",bad?L"變了":L"一樣",L"一樣");g_cfgp=&c;Engine e;T(e,"u31");bool has=false;for(int i=0;i<e.Count();i++)has|=e.At(i).size()>1;C("成語關閉",has?L"有":L"無",L"無");g_cfgp=o;}
 {Engine e;T(e,"jo6");int p=0;while(e.At(p)!=L"為")p++;e.page=p/9;e.Pick(p%9);int q=0;while(q<e.Count()&&e.At(q)!=L"所欲為")q++;e.page=q/9;Out o=e.Key('1'+q%9,1,0,0,0,0);C("為+所欲為",o.commit,L"所欲為");}
 {Engine e;T(e,"u 1");T(e,"vup 1");std::wstring h=e.hist;bool ok=false;for(int i=0;i<e.Count();i++)ok|=e.At(i)==L"一意";printf("   hist [%s]\n",U(h).c_str());C("一心 之後有 一意",ok||h!=L"一心"?L"ok":L"no",L"ok");}
 {Engine e;T(e,"u31");e.Key(VK_BACK,0,0,0,0,0);C("退格後前後文清掉",e.hist,L"");}
 {Config c;c.words.push_back(L"以色列之旅");const Config*o=g_cfgp;g_cfgp=&c;Engine e;T(e,"u31");bool ok=false;for(int i=0;i<e.Count();i++)ok|=e.At(i)==L"色列之旅";C("自訂詞",ok?L"ok":L"no",L"ok");g_cfgp=o;}
 {int bad=0;UINT ks[]={VK_NEXT,VK_PRIOR};for(int sh=0;sh<2;sh++)for(UINT k:ks){Engine e;T(e,"u31");int n=e.Pages();Out o=e.Key(k,sh,0,0,0,0);if(!o.eat||e.page!=(k==VK_NEXT?1:n-1)||e.sel!=-1)bad++;}C("聯想字 PgDn PgUp 翻頁",bad?L"no":L"ok",L"ok");}
 {Engine e;T(e,"u31");e.Key(VK_DOWN,0,0,0,0,0);e.Key(VK_DOWN,0,0,0,0,0);C("聯想字 下下 Enter 是第 2 個",e.Key(VK_RETURN,0,0,0,0,0).commit,L"及");}
 {Engine e;T(e,"u31");for(int i=0;i<10;i++)e.Key(VK_DOWN,0,0,0,0,0);bool a=e.page==1&&e.sel==0;e.Key(VK_UP,0,0,0,0,0);C("下鍵跨頁再往上",a&&e.page==0&&e.sel==8?L"ok":L"no",L"ok");}
 {Engine e;T(e,"u31");e.Key(VK_UP,0,0,0,0,0);C("上鍵繞到最後一個",e.page*9+e.sel==e.Count()-1?L"ok":L"no",L"ok");}
 {Engine e;T(e,"u31");C("沒反白時 Enter 交回程式",T(e,"\n"),L"<0d>");}
 {Engine e;T(e,"g4");e.Key(VK_DOWN,0,0,0,0,0);e.Key(VK_DOWN,0,0,0,0,0);C("選字 下下 Enter 是第 2 個",e.Key(VK_RETURN,0,0,0,0,0).commit,L"是");}
 {Engine e;T(e,"g4");e.Key(VK_DOWN,0,0,0,0,0);e.Key(VK_NEXT,0,0,0,0,0);C("反白後翻頁到頁首",e.page==1&&e.sel==0?L"ok":L"no",L"ok");}
 {Engine e;T(e,"u31");e.Key(VK_NEXT,0,0,0,0,0);C("翻頁後 Shift+7",T(e,"^7"),L"身作則");}
 {Engine e;T(e,"u31");C("左右鍵照常移動游標",T(e,">"),L"<27>");}
 {Config c;c.idiom=false;const Config*o=g_cfgp;g_cfgp=&c;c.assoc=false;Engine e;T(e,"u31");Out r=e.Key(VK_DOWN,0,0,0,0,0);C("沒有聯想字時上下鍵放行",r.eat?L"吃":L"放",L"放");g_cfgp=o;}
 {Engine e;std::wstring r;const char*k="SU31";for(const char*p=k;*p;p++)r+=e.Key((UINT)*p,0,0,0,0,1).commit;C("Caps Lock 開著照樣打注音",r,L"你");}
 {Config c;c.capsEnglish=true;const Config*o=g_cfgp;g_cfgp=&c;Engine e;Out r=e.Key('S',0,0,0,0,1);C("設定 Caps Lock打英文 = 開",r.eat?L"吃":L"放",L"放");g_cfgp=o;}
 {Engine e;T(e,"u31");int n=e.Pages();Out o=e.Key(VK_SPACE,0,0,0,0,0);C("聯想字空白鍵翻頁",o.eat&&e.page==1&&e.mode==Engine::ASSOC?L"ok":L"no",L"ok");for(int i=1;i<n;i++)e.Key(VK_SPACE,0,0,0,0,0);C("翻到底再按回第一頁",e.page==0?L"ok":L"no",L"ok");}
 {Engine e;T(e,"u31");e.Key(VK_SPACE,0,0,0,0,0);C("空白翻頁後 Shift+7",T(e,"^7"),L"身作則");}
 {Config c;c.idiom=false;const Config*o=g_cfgp;g_cfgp=&c;Engine e;T(e,"ji31");int p=e.Pages();Out r=e.Key(VK_SPACE,0,0,0,0,0);C("聯想字只有一頁時空白鍵照常打空格",p<=1?(r.eat?L"吃":L"放"):L"放",L"放");g_cfgp=o;}
 // 亂按測試：任何狀態下都能回到可打字；沒有鍵連續失效
 {Engine e;unsigned r=1;int dead=0,maxdead=0;for(int i=0;i<3000000;i++){r=r*1103515245+12345;UINT v=(r>>16)&0xff;bool sh=((r>>25)&7)==0;Engine b=e;Out o=e.Key(v,sh,((r>>28)&15)==0,0,0,0);
  if(e.mode==Engine::CAND&&e.Count()<1){puts("FAIL empty cand");fails++;break;}
  if(e.page<0||(e.Pages()&&e.page>=e.Pages())||e.sel>8||(e.sel>=0&&e.page*9+e.sel>=e.Count())){puts("FAIL page");fails++;break;}
  if(o.eat&&!o.changed)dead++,maxdead=dead>maxdead?dead:maxdead;else dead=0;
  if(i%997==0){Engine x=e;x.full=false;if(!x.open)x.ToggleOpen();x.Key(VK_ESCAPE,0,0,0,0,0);if(T(x,"su31")!=L"你"){puts("FAIL stuck");fails++;break;}}}
  printf("亂按 300 萬次完成，連續無作用最多 %d\n",maxdead);}
 printf("fails=%d\n",fails);return fails;}
