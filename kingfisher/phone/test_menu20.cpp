// Private VISE registry. Test both grouping providers with Menu17 and
// Locale18 still resident, including a fresh controller after hot handoff.
#include "StandardText.h"
#include "MenuText20.h"
#include "menu17_fixture.inc"
#include "locale18_guard.inc"
#include "GlyphCompat20.h"
#include <fstream>
#include <string_view>
namespace t=gbwmenu;
constexpr unsigned hashes[]={0x08659ED8,0xAA176149,0x64CB58DA,0x16E0B732,0xC15B10C4,0xBCC4F740,0x0FFE1DB5,
                             0xCF079985,0x05EB1317,0xC74B7D3D,0x8CC421EB,0xA39448F0,0x137FA7AC};
static_assert(std::size(hashes)==13);
#include "menu20_hosts.inc"
static unsigned lang;
static void frame(double dt=.55) {
    static unsigned num;
    step();
    previous::tick(nullptr,dt);
    guard.tick(nullptr,dt);
    if(candidate::tick)candidate::tick(nullptr,dt);
    if((++num%8)==0)flat.refresh(selectedSpecies,previewMenu::group,previewMenu::hold,shore::mapMode!=0);
    if(previous::queued){
        previous::event(nullptr,{previous::topic,std::strlen(previous::topic)},{"1",1});
        previous::queued=false;
    }
    guard.post();
    if(candidate::queued){
        candidate::event(nullptr,{candidate::topic,std::strlen(candidate::topic)},{"1",1});
        candidate::queued=false;
    }
    other();
}
static void setLanguage(unsigned l,const char* font=nullptr) {
    lang=l;
    if(!font)font=l==8?"ko-KR":l==9?"zh-TW":l==10?"zh-CN":l==12?"zh-CN":"en";
    gbwglyph::configure(font);
    previous::hash=candidate::hash=hashes[l];
    std::ofstream("vise-menu-settings.json")<<"{\"language\":\""<<font<<"\"}\n";
}
static std::string title(unsigned n) {
    const t::Word* pages[]={&t::pages[0],&t::pages[5],&t::pages[1],&t::maintenance,
        &t::pages[2],&t::pages[3],&t::pages[4],&t::speciesState,&t::pages[7],&t::pages[8]};
    auto l=gbwglyph::language(lang);
    return gbwglyph::safe((n>=61?*pages[n-61]:t::label(n))[l],l);
}
static Item get(unsigned n){return row(title(n).c_str());}
static void check(std::initializer_list<unsigned> ids) {
    auto items=snapshot();
    if(items.size()!=ids.size()) {
        for(auto& it:items)std::printf("visible %llu %s\n",(unsigned long long)it.handle,it.label.c_str());
    }
    assert(items.size()==ids.size());
    unsigned i=0;
    for(auto n:ids){
        auto& item=items[i++];
        assert(item.label==title(n) && !item.description.empty());
        if(n>=55&&n<=59)assert(item.handle==id(n));
        else assert(item.handle>id(60));
        assert(item.label.size()<=80 && item.description.size()<=240 && item.info_text.size()<=120);
        if(lang==12){
            auto verify=[](const std::string& s) {
                for(auto ch:{"鹭","栖","蚯","蚓","喙","觅"}) assert(s.find(ch)==s.npos);
            };
            verify(item.label);verify(item.description);verify(item.info_text);
            for(const auto& word:item.options)verify(word);
        }
    }
}
static void home20(){check({61,62,63,64});}
static void birds20(){check({1,65,66,67,68,69});}
static void press(unsigned n){assert(reg.invoke_action(get(n).handle));frame();}
static unsigned read32(unsigned offset) {
    unsigned x{};
    std::memcpy(&x,reinterpret_cast<char*>(bird.handle)+offset,sizeof x);
    return x;
}
static void choose20(unsigned n,unsigned index,unsigned offset) {
    auto h=get(n).handle;
    assert(api->set_list_index(h,int(index))==VISE_OK&&reg.notify_int(h,index));
    frame();
    assert((read32(offset)&(n==41?255u:~0u))==index&&get(n).int_value==int(index));
}
static void trial(unsigned version) {
    registerRows(false,version==9?0:17);
    char resources[0x1400]{};
    resources[0x44]=6;
    std::strcpy(resources+0x114,"转身 1 · 请选择平坦地面");
    std::strcpy(resources+0x1095,"Ready / Left / 8.5 m");
    for(unsigned k=0;k<4;++k)std::strcpy(resources+0x11e8+64*k,"最新 · 15 只 · 123.5 米");
    bird.put(0x5501D8,resources);
    flat.reset();flat.refresh();guard.start();settings(0,0,false,true);
    checkOwner(version==9?1:2);
    previous::host.start();setLanguage(12);frame();home();
    // All legacy labels live on the same page including Reload inside Birds.
    go("鸟类调试");go("诊断与维护");
    assert(row("row56").handle==id(56));
    candidate::host.start();candidate::attempts=2;frame();
    assert(snapshot().size()==6);
    reg.set_menu_open(false);frame();home(); // intentional list registration failure
    assert(reg.find_submenu(key)->item_count==74);
    reg.set_menu_open(true);frame();home20();
    const unsigned baseCalls=calls;
    for(unsigned l=0;l<13;++l) {
        setLanguage(l);frame();home20();
        press(64);check({55,56,69});
        press(55);assert(calls==baseCalls+l+1);
        press(69);home20();
        press(63);check({57,58,59,60,69});
        assert(get(57).int_step==25 && !get(58).toggle_state && !get(59).toggle_state);
        candidate::status(nullptr,{candidate::statusTopic,17},{"1200014",7});
        frame();
        assert(get(60).info_text.find("14")!=std::string::npos);
        frame(3.1);assert(get(60).info_text==gbwglyph::safe(t::phoneWait[l],l));
        press(69);press(61);birds20();
        for(unsigned i=0;i<4;++i)assert(get(1).options[i]==gbwglyph::safe(t::species[i][l],l));
        unsigned kind=l%4;
        choose20(1,kind,0x550314);
        flat.refresh(kind,0,false,true);frame();birds20();
        press(65);check({1,42,43,44,47,46,70});
        assert(get(44).info_text.find("123.5 m")!=std::string::npos);
        assert(get(47).info_text.find(gbwglyph::safe(t::views[3][l],l))!=std::string::npos);
        bird.put(0x55036c,0u);
        press(42);assert(read32(0x55036c)==65536);
        press(70);press(66);
        if(kind==0)check({1,2,3,4,5,6,7,8,9,38,39,46,70});
        if(kind==1)check({1,10,11,38,39,46,70});
        if(kind==2)check({1,12,13,14,15,38,39,46,70});
        if(kind==3)check({1,16,17,18,38,39,46,70});
        constexpr unsigned action[]={2,10,12,16},cmd[]={1,1048576,2097152,262144};
        bird.put(0x55036c,0u);
        press(action[kind]);assert(read32(0x55036c)==cmd[kind]);
        press(70);press(67);
        assert(get(39).info_text.find(gbwglyph::safe(gbwstd::lookDown[l],l))!=std::string::npos);
        for(unsigned i=0;i<17;++i)assert(get(19).options[i]==gbwglyph::safe(t::clips[i][l],l));
        choose20(19,l,0x5503dc);choose20(41,1,0x5503d4);
        flat.refresh(kind,l,true,true);frame();
        choose20(40,l%5,0x5503d8);
        if(counts[l]>1) {
            check({1,41,40,19,20,37,38,39,70});
            choose20(20,counts[l]-1,0x550390+4*l);
        } else check({1,41,40,19,37,38,39,70});
        bird.put(0x55036c,0u);press(37);assert(read32(0x55036c)==2048);
        press(70);press(68);
        if(kind)check({1,45,48,54,70});else check({1,45,48,70});
        press(70);press(69);press(62);
        if(kind)check({1,49,50,51,53,69});else check({1,49,50,52,51,53,69});
        choose20(50,l%4,0x550380);
        if(!kind){
            assert(reg.invoke_toggle(get(52).handle,true));frame();
            assert((read32(0x550388)&255)==1);
        }
        assert(reg.invoke_toggle(get(49).handle,false));frame();
        assert(read32(0x550310)==0);flat.refresh(kind,l,true,false);frame();check({1,49,69});
        assert(reg.invoke_toggle(get(49).handle,true));frame();
        assert(read32(0x550310)==1);flat.refresh(kind,l,true,true);frame();
        press(69);home20();
    }
    auto previousControl=get(61).handle;
    setLanguage(2);candidate::attempts=5+4;frame(); // five resident lists, then the fourth new one
    assert(snapshot()[0].handle==previousControl);
    candidate::reject=true;frame();candidate::reject=false;frame();home20();
    assert(!reg.invoke_action(previousControl));
    setLanguage(12,"en");frame();home20();assert(snapshot().front().label=="Bird debugging");
    setLanguage(12);frame();home20();
    auto stable=candidate::registered;
    for(unsigned n=0;n<800;++n) {
        if(n%4==0)flat.refresh(n%3,n%17,n%2,true);
        frame(.025);home20();
    }
    assert(stable==candidate::registered);
    press(61);press(66);
    reg.set_menu_open(false);frame();reg.set_menu_open(true);frame();home20();
    press(61);
    auto stale=get(67).handle;
    assert(reg.invoke_action(stale));
    candidate::host.end();home();
    assert(!reg.invoke_action(stale));
    candidate::host.start();frame();home20();
    if(version==10) {
        auto old=supplement.halt(true);
        frame();assert(reg.find_submenu(key)->item_count==60);
        supplement.start(11);frame();home20();
        assert(FreeLibrary(old));
    }
    candidate::host.end();previous::host.end();guard.end();
    checkOwner(version==9?1:2);
    assert(api->unregister_submenu(page)==VISE_OK);
    bird.release();phone.release();step();
    std::printf("PASS Menu20 layout %u, 13 languages, 4 roots, native actions, phone, maintenance, stored selections, 0/800 leaked frames, previous plugin, failed install and teardown\n",version);
}
int main() {
    (void)exercise;(void)passive;(void)restored;(void)reattachPhone;(void)previous::registerList;
    std::setvbuf(stdout,nullptr,_IONBF,0);
    assert(GetModuleHandleW(L"vise-menu.asi")==GetModuleHandleW(nullptr));
    reg.set_json_bridge_paths({},{});
    wrapped.register_action=guardedAction;wrapped.set_visible=guardedVisible;wrapped.unregister_item=guardedRemove;
    wrapped.register_list=candidate::registerList;
    Row otherPage{};
    assert(api->register_submenu("other","Unrelated","",&otherPage)==VISE_OK);
    assert(api->register_info("other","Other row","kept",&sentinel)==VISE_OK);
    externalIds.insert(sentinel);reg.set_menu_open(true);
    prior.start(2);supplement.start(3);
    bird.load("Kingfisher",5);phone.load("GBWPhone8",6);trial(10);
    bird.load("Kingfisher",7);phone.load("GBWPhone8",8);trial(9);
    supplement.halt();prior.halt();other();
    assert(api->unregister_submenu(otherPage)==VISE_OK&&!blockedWrites&&reg.snapshot_submenus().empty());
    std::puts("PASS Menu20 isolated foreign plugin and original VISE page");
}
