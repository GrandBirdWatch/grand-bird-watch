// Adapt text to the font ranges *already registered* by the VISE menu.
// The game supplies the language. VISE settings only describe glyph availability.
#pragma once
#include <atomic>
#include <cstring>
#include <string_view>
#ifdef _WIN32
#include <windows.h>
#endif
namespace gbwglyph {
enum class Font { Unspecified, Latin, Common, Hans, Hant, Korean, Legacy };
inline std::atomic<Font> current{Font::Unspecified};
inline bool configure(std::string_view code,bool legacy=false) {
    const auto next=code=="en"?Font::Latin:code=="zh-CN"?Font::Hans:legacy?Font::Legacy:
        code=="zh-TW"?Font::Hant:code=="ko-KR"?Font::Korean:Font::Common;
    return current.exchange(next)!=next;
}
// Only called at language polling time. A temporarily inaccessible or
// partially saved profile must not cause menu churn.
inline bool refresh(bool legacy=false) {
#ifdef _WIN32
    wchar_t path[1024]{};
    const auto module=GetModuleHandleW(L"vise-menu.asi");
    if(!module)return false;
    DWORD count=GetModuleFileNameW(module,path,1024);
    if(!count||count>=1024)return false;
    while(count && path[count-1]!=L'\\')--count;
    constexpr wchar_t name[]=L"vise-menu-settings.json";
    if(!count||count+sizeof(name)/sizeof(*name)>1024)return false;
    std::memcpy(path+count,name,sizeof(name));
    auto f=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,
                       OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(f==INVALID_HANDLE_VALUE) return false;
    char buf[4096];DWORD n{};
    const bool ok=ReadFile(f,buf,sizeof(buf),&n,nullptr)!=0;CloseHandle(f);
    if(!ok||!n) return false;
    std::string_view json(buf,n);
    auto key=json.find("\"language\"");
    if(key==json.npos) return false;
    auto start=json.find_first_not_of(" \r\n\t:",key+10);
    if(start==json.npos||json[start]!='"') return false;
    auto end=json.find('"',start+1);
    if(end==json.npos||end<=start+1||end>start+18) return false;
    return configure(json.substr(start+1,end-start-1),legacy);
#else
    (void)legacy;
    return false;
#endif
}
inline unsigned language(unsigned game){
    const auto font=current.load();
    if(game==8 && font!=Font::Korean && font!=Font::Unspecified) return 0;
    if((game==9||game==10||game==12) && font==Font::Latin) return 0;
    if(game==9 && font!=Font::Hant && font!=Font::Unspecified) return 12;
    return game;
}

// The D3D11 menu builds its atlas from VISE's active translation corpus.
// An installed typeface alone does not make a missing character available.
// Prefer common terms and kana. Preserve an English ID for ambiguous birds.
struct Rule {std::string_view source, replacement;};
inline constexpr Rule chinese[]{
    {"栖息地","生境"},
    {"夜鹭","夜行水鸟"},
    {"蚯蚓","虫子"},
    {"栖地","生境"},
    {"栖枝","树枝"},
    {"栖息","休息"},
    {"觅食","找食"},
    {"栖","停"},
    {"喙","鸟嘴"},
};
inline constexpr Rule traditional[]{
    {"飛上附近樹枝","飛往附近的枝上"},
    {"不計為已聽到","不列入記錄"},
    {"測試會保留","測試保留"},
    {"方式會結束","方式將結束"},
    {"淺水區覓食","水邊找食"},
    {"伸頸捕魚","伸頭捕食"},
    {"銜魚返枝","帶食物返枝"},
    {"甩魚吞嚥","吞食"},
    {"飛行叫聲","飛行叫音"},
    {"枝頭鳴聲","枝頭叫音"},
    {"鳴聲種類","叫音分類"},
    {"跟隨動作","依動作移動"},
    {"最新一隻","最新目標"},
    {"最近一隻","最近目標"},
    {"羽色材質","羽色貼圖"},
    {"圖鑑名稱","圖冊名稱"},
    {"地圖範圍","地圖區域"},
    {"活動習性","日常活動"},
    {"日誌筆數","記錄數"},
    {"自然習性","自然作息"},
    {"出現頻率","出現次數"},
    {"來源不明","出自何方不明"},
    {"棲息地","生境"},
    {"灰夜鷹","夜行飛禽"},
    {"警戒聲","警戒音"},
    {"一隻鳥","單一目標"},
    {"個標記","項標記"},
    {"請對準","請面向"},
    {"鳥類","飛禽"},
    {"野鳥","野生飛禽"},
    {"觀鳥","觀察"},
    {"鳥種","飛禽分類"},
    {"棲地","生境"},
    {"棲枝","停留枝"},
    {"翠鳥","翠羽"},
    {"夜鷺","夜行水禽"},
    {"烏鶇","黑羽歌禽"},
    {"夜鷹","夜行飛禽"},
    {"捕魚","捕食"},
    {"停棲","停留"},
    {"試聽","播放"},
    {"鳴唱","歌唱"},
    {"鳴叫","叫"},
    {"蚯蚓","小虫"},
    {"張嘴","開口"},
    {"鳴聲","叫音"},
    {"鳥鳴","叫音"},
    {"鳥隻","飛禽"},
    {"預覽","試看"},
    {"右側","右方"},
    {"左側","左方"},
    {"斜側","斜角"},
    {"編號","序號"},
    {"高處","高位"},
    {"日誌","記錄"},
    {"聽聲","收音"},
    {"覓食","找食"},
    {"上層","上頁"},
    {"獵物","食物"},
    {"捕獵","捕食"},
    {"逾時","超時"},
    {"淺灘","水邊"},
    {"林緣","林地"},
    {"鳥","飛禽"},
    {"聲","音"},
    {"會","將"},
    {"個","項"},
};
inline constexpr Rule korean[]{
    {"목을 뻗어 물고기 잡기","물고기 잡기"},
    {"깃털 텍스처","깃털 색상"},
    {"높은 횃대만","높은 가지만"},
    {"연결 끊김","연결 해제"},
    {"나뭇가지","나무 가지"},
    {"노랫소리","울음소리"},
    {"얕은 물","물가"},
    {"쏙독새","야행성 새 (Nightjar)"},
    {"펼치기","들기"},
    {"날갯짓","날개 움직임"},
    {"듣기","재생"},
    {"쉬기","휴식"},
    {"횃대","나무 가지"},
};
inline constexpr Rule japanese[]{
    {"方向転換","むきをかえる"},
    {"進行状況","すすみぐあい"},
    {"読み込み","よみこみ"},
    {"鳴き声","なき声"},
    {"飛び込","とびこ"},
    {"飛翔時","ひこう中"},
    {"個表示","こ表示"},
    {"個体数","かず"},
    {"適した","てきした"},
    {"狩り","かり"},
    {"鳥種","とり"},
    {"野鳥","やちょう"},
    {"行動","こうどう"},
    {"動作","アクション"},
    {"診断","しんだん"},
    {"観察","かんさつ"},
    {"飛行","ひこう"},
    {"聴取","ききとり"},
    {"開け","あけ"},
    {"遠景","えんけい"},
    {"追従","あわせる"},
    {"種類","しゅるい"},
    {"選択","せんたく"},
    {"視点","してん"},
    {"検索","けんさく"},
    {"結果","けっか"},
    {"図鑑","ずかん"},
    {"範囲","はんい"},
    {"活動","かつどう"},
    {"記録","きろく"},
    {"候補","こうほ"},
    {"状態","じょうたい"},
    {"影響","えいきょう"},
    {"変更","へんこう"},
    {"終了","しゅうりょう"},
    {"適用","てきよう"},
    {"専用","せんよう"},
    {"予備","よび"},
    {"準備","じゅんび"},
    {"待機","たいき"},
    {"接続","せつぞく"},
    {"済み","ずみ"},
    {"応答","おうとう"},
    {"失敗","しっぱい"},
    {"登録","とうろく"},
    {"浅瀬","あさせ"},
    {"採餌","えささがし"},
    {"順番","じゅんばん"},
    {"開始","かいし"},
    {"最終","さいしゅう"},
    {"出現","しゅつげん"},
    {"水辺","みずべ"},
    {"頻度","ひんど"},
    {"自動","じどう"},
    {"獲物","えもの"},
    {"発見","はっけん"},
    {"帰還","きかん"},
    {"捕獲","ほかく"},
    {"経路","けいろ"},
    {"視野","しや"},
    {"岸辺","きしべ"},
    {"攻撃","こうげき"},
    {"確認","かくにん"},
    {"録音","ろくおん"},
    {"鳥","とり"},
    {"戻","もど"},
    {"飛","と"},
    {"魚","さかな"},
    {"聴","き"},
    {"見","み"},
    {"歩","ある"},
    {"抜","ぬ"},
    {"飲","の"},
    {"込","こ"},
    {"頭","あたま"},
    {"閉","と"},
    {"鳴","な"},
    {"広","ひろ"},
    {"餌","えさ"},
    {"側","がわ"},
    {"場","ば"},
    {"組","くみ"},
    {"読","よ"},
    {"間","かん"},
};
inline constexpr Rule common[]{
    {"最后一帧","最后的画面"},
    {"出现频率","出现次数"},
    {"乌鸫","黑色歌鸟"},
    {"频率","次数"},
    {"帧","画面"},
};

template<unsigned N> inline const Rule* match(std::string_view input,const Rule (&rules)[N]){
    for(auto& entry:rules) if(input.starts_with(entry.source)) return &entry;
    return nullptr;
}
// Registry methods copy labels immediately. Keep independent scratch storage
// for multiple formatted labels and all options of the longest native list.
inline const char* safe(const char* text,unsigned lang) {
    if(!text||!*text||(lang!=8&&lang!=9&&lang!=10&&lang!=12)) return text;
    const auto font=current.load();
    const bool plain=font!=Font::Hans && font!=Font::Unspecified;
    std::string_view input(text);
    if(lang==9 && input=="翠鳥") return "翠羽 (Kingfisher)";
    if(lang==9 && input=="夜鷺") return "夜行水禽 (Night Heron)";
    if(lang==9 && input=="烏鶇") return "黑羽歌禽 (Blackbird)";
    if(lang==9 && input=="灰夜鷹") return "夜行飛禽 (Nightjar)";
    if(lang==10 && input=="デバッグ専用。近くの鳥は聴取記録に含めません。") return "デバッグ用。近くのとりをカウントしません。";
    if(lang==10 && input=="モードを変更するとプレビューが終了します。") return "モードをかえるとプレビューがとまります。";
    if(lang==10 && input=="鳥種の状態") return "とりのじょうたい";
    if(lang==10 && input=="共通動作") return "共通アクション";
    if(lang==10 && input=="動作に追従") return "アクションにあわせる";
    if(lang==10 && input=="デバッグ専用。スマホに予備画面を表示します。") return "デバッグ用。スマホによび画面を表示します。";
    if(lang==12 && input=="夜鹭") return "夜行水鸟 (Night Heron)";
    if(lang==12 && plain && input=="乌鸫") return "黑色歌鸟 (Blackbird)";

    char tmp[256];
    size_t bytes=0;
    bool changed=false;
    while(!input.empty()) {
        const Rule* entry=nullptr;
        const auto lead=static_cast<unsigned char>(input.front());
        const unsigned unit=lead<0x80?1:lead<0xe0?2:lead<0xf0?3:4;
        if(unit>input.size())return text;
        if(lead>=0x80) {
            switch(lang) {
            case 8:entry=match(input,korean);break;
            case 9:entry=match(input,traditional);break;
            case 10:entry=match(input,japanese);break;
            case 12:
                entry=match(input,chinese);
                if(!entry&&plain)entry=match(input,common);
                break;
            }
        }
        auto part=entry?entry->replacement:input.substr(0,unit);
        if(bytes+part.size()>=sizeof tmp) return text;
        std::memcpy(tmp+bytes,part.data(),part.size());
        bytes+=part.size();
        changed|=entry!=nullptr;
        input.remove_prefix(entry?entry->source.size():unit);
    }
    if(!changed) return text;
    struct Ring {unsigned next; char slots[64][256];};
    static thread_local Ring ring{};
    char* out=ring.slots[ring.next++%64];
    std::memcpy(out,tmp,bytes);
    out[bytes]=0;
    return out;
}
} // namespace gbwglyph
