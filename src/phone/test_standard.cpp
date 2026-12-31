// A private executable named vise-menu.asi provides the real registry to
// the final extension DLL. Never loads the game's menu or any other plugin.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#undef NDEBUG
#include <windows.h>
#include <bit>
#include <cassert>
#include <memory>
#include <string>
#include "plugin_menu_registry.hpp"
#include "MenuText18.h"
#include "GlyphCompat20.h"
#include <vise_natives.hpp>
#if defined(GBW_TEQUILA_NATIVE) && defined(KF_MENU_TEST)
// In the combined test the controller drives the extension DLL through the
// same VISE registry as the stand-alone tests. No game entry point is called.
#include "../runtime/GrandBirdWatch.cpp"
#endif

static bool useReplacement{};
extern "C" __declspec(dllexport) const vise_menu_ext_v1* VISE_CALL vise_menu_get_ext_v1() {
    static auto replacement=*vise_menu::global_plugin_menu_ext_v1();
    return useReplacement?&replacement:vise_menu::global_plugin_menu_ext_v1();
}
static vise_event_fn status{}, navigate{};
static vise_tick_fn tick{};
static int value{-1};
static unsigned attached{};
static constexpr uint32_t hashes[]={0x08659ED8,0xAA176149,0x64CB58DA,0x16E0B732,0xC15B10C4,0xBCC4F740,0x0FFE1DB5,
                                    0xCF079985,0x05EB1317,0xC74B7D3D,0x8CC421EB,0xA39448F0,0x137FA7AC};
static uint32_t currentHash=hashes[12];

#if defined(GBW_TEQUILA_NATIVE) && defined(KF_MENU_TEST)
static void testNativeMenu(vise_host_api_v1& h) {
    game::host=&h;
    namespace mn=kf::menu;
    namespace txt=gbwmenu;
    const auto* m=vise_menu_get_ext_v1();
    auto& registry=vise_menu::global_plugin_menu_registry();
    kf::Controller c;
    mn::Panel panel;
    auto rows=[&]{return registry.snapshot_items(mn::id);};
    auto items=[&](size_t n) {
        auto found=rows();
        if(found.size()!=n) {
            std::fprintf(stderr,"Expected %zu items, got %zu\n",n,found.size());
            for(const auto& r:found) std::fprintf(stderr,"%s | %s\n",r.label.c_str(),r.info_text.c_str());
        }
        assert(found.size()==n);
    };
    auto row=[&](const char* name) {
        std::string title=gbwglyph::safe(name,panel.language);
        auto found=rows();
        auto it=std::find_if(found.begin(),found.end(),[&](auto& item){return item.label==title;});
        if(it==found.end()) {
            std::fprintf(stderr,"Missing %s (raw %s), language %u\n",title.c_str(),name,panel.language);
            for(const auto& r:found) std::fprintf(stderr,"%s | %s\n",r.label.c_str(),r.info_text.c_str());
        }
        assert(it!=found.end());
        return *it;
    };
    auto press=[&](const char* title) { assert(registry.invoke_action(row(title).handle)); assert(panel.refresh(c)); };
    auto change=[&](const char* title,int value) { assert(registry.notify_int(row(title).handle,value)); assert(panel.refresh(c)); };
    auto toggle=[&](const char* title,bool value) { assert(registry.invoke_toggle(row(title).handle,value)); assert(panel.refresh(c)); };
    tick(nullptr,.1);
    assert(!registry.submenu_count());
    registry.set_menu_open(true);
    for(unsigned l=0;l<13;++l) {
        currentHash=hashes[l];
        assert(kf::refreshLanguage(1000+1000*l)==l);
        assert(panel.mount(m));
        assert(panel.language==l && registry.submenu_count()==1);
        tick(nullptr,.6);
        assert(panel.refresh(c));
        items(4);
        auto back=[&] {press(gbwstd::back[l]);};
        const auto labels=[&](unsigned n){return txt::label(n)[l];};
        auto pick=[&](unsigned i){press(txt::pages[i][l]);};
        for(int visit=0;visit<3;++visit) {
            pick(1); tick(nullptr,.1); items(5);
            for(unsigned n=57;n<=60;++n) row(labels(n));
            auto handle=row(labels(57)).handle;
            assert(panel.refresh(c));
            tick(nullptr,.2);items(5);
            assert(row(labels(57)).handle==handle);
            back(); tick(nullptr,.1); items(4);
        }
        pick(0);items(6);
        for(unsigned k=0;k<4;++k) {
            change(labels(1),k);
            assert(kf::selectedSpecies==k);
            pick(2);items(7);
            press(labels(42)); assert(kf::commands.exchange(0)==kf::FindLatest);
            press(labels(43)); assert(kf::commands.exchange(0)==kf::Locate);
            press(labels(43)); press(labels(42));assert(kf::commands.exchange(0)==kf::FindLatest);
            std::strcpy(c.census[k],"最新 · 3 只 · 98.1 米");
            c.feedback="已标记最新发现的野鸟";
            assert(panel.refresh(c));
            assert(row(labels(44)).info_text.find("98.1")!=std::string::npos);
            assert(row(labels(46)).info_text==gbwglyph::safe(txt::marked[l],l));
            std::strcpy(c.census[k],"最近 · 0 只");
            c.feedback="500 米内未找到该种野鸟";
            assert(panel.refresh(c));
            assert(row(labels(44)).info_text.find("0")!=std::string::npos);
            assert(row(labels(46)).info_text==gbwglyph::safe(txt::miss[l],l));
            c.census[k][0]=0;
            back(); items(6);
            pick(3);
            constexpr unsigned cmd[]={kf::TestHunt,kf::Perch,kf::StopTest,kf::PlayPreview,kf::PlayPreview,kf::PlayPreview,kf::PreviewCall,kf::PreviewSing,
                kf::WatchPreview,kf::StrikePreview,kf::WalkPreview,kf::PullPreview,kf::SongPreview,kf::AlarmPreview,kf::SleepPreview,kf::CallPreview,kf::WingPreview};
            constexpr unsigned bound[]={0,8,10,14,17};
            items(5+bound[k+1]-bound[k]);
            for(unsigned a=bound[k];a<bound[k+1];++a) {
                press(txt::actions[a][l]); assert(kf::commands.exchange(0)==cmd[a]);
                if(a>=3 && a<=5) assert(kf::previewMenu::selection==((17u<<16)|(a-3)));
            }
            press(labels(38));assert(kf::commands.exchange(0)==kf::ClearBirds);
            back(); items(6);
            pick(4);
            change(labels(41),1); assert(kf::commands.exchange(0)==kf::ClearPreview);
            change(labels(40),k); assert(kf::previewMenu::angle==k);
            for(unsigned i=0;i<kf::previewMenu::count;++i) {
                change(labels(19),i);
                unsigned n=kf::clips::groups[i].count;
                items(n>1?9:8);
                if(n>1) change(labels(20),n-1);
                press(labels(37));assert(kf::commands.exchange(0)==kf::PlayPreview);
                assert(kf::previewMenu::selection==((i<<16)|(n-1)));
            }
            change(labels(41),0); assert(kf::commands.exchange(0)==kf::ClearPreview);
            back(); items(6);
            press(txt::speciesState[l]); items(k?5:4);
            back(); items(6);
            back(); items(4);
            pick(5); items(3);
            toggle(labels(49),true);items(k?6:7);
            change(labels(50),k); press(labels(51));
            assert(kf::shore::mapView==k && kf::shore::nextPage.exchange(0)==1);
            toggle(labels(49),false);items(3);
            back();items(4);pick(0);
        }
        back();items(4);
        press(txt::maintenance[l]);items(3);
        press(labels(55));assert(kf::commands.exchange(0)==kf::Report);
        press(labels(56));assert(kf::commands.exchange(0)==kf::ReloadBirds);
        back();items(4);
        kf::queueCommand(kf::Spawn|kf::ToggleScale|kf::RespawnNearby|kf::SpawnPerched|kf::SiteSpawn|kf::ViewSpawn);
        assert(!kf::commands.exchange(0));
        auto stale=rows().front().handle;
        panel.detach(m);assert(!registry.submenu_count() && !registry.invoke_action(stale));
        tick(nullptr,.6);
    }
    game::host=nullptr;
    std::puts("PASS native bird and phone menu, 13 languages, 4 species, 17 groups, 3 fishing stages, 500 m finder, map, maintenance, reentry");
}
#endif

int main() {
    assert(GetModuleHandleW(L"vise-menu.asi")==GetModuleHandleW(nullptr));
    auto dll=LoadLibraryW(L".\\GBWPhone8.dll");
    assert(dll);
    auto start=std::bit_cast<vise_plugin_entry_fn>(GetProcAddress(dll,"vise_plugin_init"));
    auto stop=std::bit_cast<vise_plugin_shutdown_fn>(GetProcAddress(dll,"vise_plugin_shutdown"));
    assert(start && stop);
    vise_host_api_v1 h{};
    vise_plugin_info_v1 info{};
    assert(start(&h,&info)==VISE_ERR_ABI_MISMATCH);
    h.size=sizeof h;
    h.abi_major=VISE_ABI_MAJOR;
    h.abi_minor=VISE_ABI_MINOR;
    h.query_capability=[](void*,vise_str_view_t cap,int32_t* out){
        assert(std::string_view(cap.data,cap.len)=="natives"); *out=1; return VISE_OK;
    };
    h.invoke_native=[](void*,uint64_t key,vise_native_ctx_v1* ctx){
        assert(key==vise::natives::LOCALIZATION::GET_CURRENT_LANGUAGE && !ctx->arg_count);
        ctx->return_count=1; ctx->returns[0]=currentHash; return VISE_OK;
    };
    h.log=[](void*,vise_log_level_t,vise_str_view_t s){
        if(std::string_view(s.data,s.len).find("4 rows attached")!=std::string_view::npos) ++attached;
    };
    h.register_tick=[](void*,vise_tick_fn f,void*,vise_handle_t* id){
        assert(!tick); tick=f; *id={1,1}; return VISE_OK;
    };
    h.unregister_tick=[](void*,vise_handle_t id){
        assert(tick && id.id==1); tick=nullptr; return VISE_OK;
    };
    h.subscribe_event=[](void*,vise_str_view_t name,vise_event_fn f,void*,vise_handle_t* id){
        if(std::string_view(name.data,name.len)=="gbw:bird_phone_tab_9") {
            assert(!navigate); navigate=f; *id={3,1}; return VISE_OK;
        }
        assert(!status && std::string_view(name.data,name.len)=="gbw:bird_status_8");
        status=f; *id={2,1}; return VISE_OK;
    };
    h.unsubscribe_event=[](void*,vise_handle_t id){
        if(id.id==3) {assert(navigate);navigate=nullptr;return VISE_OK;}
        assert(status && id.id==2); status=nullptr; return VISE_OK;
    };
    h.emit_event=[](void*,vise_str_view_t name,vise_str_view_t text,uint32_t flags){
#if defined(GBW_TEQUILA_NATIVE) && defined(KF_MENU_TEST)
        if(std::string_view(name.data,name.len)=="gbw:bird_phone_tab_9") {
            assert(!flags && navigate);
            navigate(nullptr,name,text);
            return VISE_OK;
        }
#endif
        assert(!flags && std::string_view(name.data,name.len)=="gbw:bird_menu_8");
        value=std::stoi(std::string(text.data,text.len)); return VISE_OK;
    };
    const auto* m=vise_menu_get_ext_v1();
    auto& registry=vise_menu::global_plugin_menu_registry();
#if defined(GBW_TEQUILA_NATIVE) && defined(KF_MENU_TEST)
    // Run all 13 languages before the stand-alone test selects a limited font.
    assert(start(&h,&info)==VISE_OK);
    testNativeMenu(h);
    stop(&h);
    assert(!tick && !status && !navigate && !registry.submenu_count());
    attached=0;
    value=-1;
    currentHash=hashes[12];
#endif
    vise_menu_ext_handle_t page{}, other{};
    constexpr char key[]="kingfisher_debug";
    for(unsigned round=0;round<3;++round) {
        if(round!=1) {
            // Private host only. A new menu provider starts over at row id 1.
            std::destroy_at(&registry);
            std::construct_at(&registry);
        }
        assert(start(&h,&info)==VISE_OK);
        tick(nullptr,.1);
        assert(attached==round*2 && value==250 && registry.snapshot_items(key).empty());
        vise_menu_ext_handle_t initial{};
        for(unsigned i=0;i<2;++i) {
            if(i && round!=1) {
                std::destroy_at(&registry);
                std::construct_at(&registry);
                useReplacement=!useReplacement;
                registry.set_menu_open(round==2);
            }
            assert(m->register_submenu(key,"Grand Bird Watch","",&page)==VISE_OK);
            assert(m->register_info(key,"Existing GBW row","original",&other)==VISE_OK);
            tick(nullptr,.6);
            if(registry.snapshot_items(key).size()!=1) {
                std::fprintf(stderr,"FAIL phone tab visible at mount round %u/%u\n",round,i);
                return 1;
            }
            registry.set_menu_open(true);
            navigate(nullptr,{},{"bad",3});
            assert(registry.snapshot_items(key).size()==1);
            for(int n=0;n<5;++n) {
                navigate(nullptr,{},{"true",4});
                assert(registry.snapshot_items(key).size()==5);
                navigate(nullptr,{},{"false",5});
                assert(registry.snapshot_items(key).size()==1);
            }
            navigate(nullptr,{},{"true",4});
            auto rows=registry.snapshot_items(key);
            assert(rows.size()==5 && attached==round*2+i+1 && rows[0].handle==other);
            auto& r=rows[1];
            if(i==0) initial=r.handle;
            else assert((initial==r.handle)==(round!=1));
            assert(r.int_value==(i?500:250) && r.int_min==25 && r.int_max==500 && r.int_step==25);
            assert(rows[2].toggle_state==bool(i) && rows[3].toggle_state==bool(i));
            for(int n=25;n<=500;n+=25) {
                assert(m->set_int(r.handle,n)==VISE_OK && registry.notify_int(r.handle,n));
                tick(nullptr,.02);
                assert(value==4096+n+(i?3072:0));
            }
            assert(registry.invoke_toggle(rows[2].handle,true));
            assert(registry.invoke_toggle(rows[3].handle,true));
            registry.set_menu_open(false);
            tick(nullptr,.02);
            assert(value==3572 && registry.snapshot_items(key).size()==1);
            registry.set_menu_open(true);
            navigate(nullptr,{},{"true",4});
            status(nullptr,{},{"1030008",7});
            tick(nullptr,.6);
            auto text=registry.snapshot_items(key)[4].info_text;
            assert(text.find("8 只")!=text.npos && text.find("3 种")!=text.npos && text.find("已连接")!=text.npos);
            tick(nullptr,3.2);
            assert(registry.snapshot_items(key).size()==1);
            navigate(nullptr,{},{"true",4});
            assert(registry.snapshot_items(key)[4].info_text=="等待手机服务");
            if(round!=2 || i==1) {
                registry.set_menu_open(false);
                tick(nullptr,.01);
                assert(registry.snapshot_items(key).size()==1);
            }
            if(i==1) {
                stop(&h);
                assert(!tick && !status && !navigate);
                auto left=registry.snapshot_items(key);
                assert(left.size()==1 && left.front().handle==other);
            }
            assert(m->unregister_submenu(page)==VISE_OK);
        }
    }
    // Reverse startup order: controller already present when the phone arrives.
    assert(m->register_submenu(key,"Grand Bird Watch","",&page)==VISE_OK);
    assert(m->register_info(key,"Existing GBW row","original",&other)==VISE_OK);
    assert(start(&h,&info)==VISE_OK);
    registry.set_menu_open(true);
    navigate(nullptr,{},{"true",4});
    tick(nullptr,.01);
    auto shown=registry.snapshot_items(key);
    assert(shown.size()==5 && shown[0].handle==other && shown[1].int_value==250);
    assert(!shown[2].toggle_state && !shown[3].toggle_state);
    for(unsigned l=0;l<13;++l) {
        currentHash=hashes[l];
        status(nullptr,{},{"1030008",7});
        navigate(nullptr,{},{"true",4});
        tick(nullptr,.51);
        auto localized=registry.snapshot_items(key);
        assert(localized.size()==5 && localized[4].info_text.find(gbwglyph::safe(gbwmenu::online[l],l))!=std::string::npos);
        for(unsigned i=1;i<5;++i) {
            assert(localized[i].label==gbwglyph::safe(gbwmenu::label(56+i)[l],l));
            assert(localized[i].description==gbwglyph::safe(gbwmenu::hint(56+i,l),l));
            assert(localized[i].handle==shown[i].handle);
        }
        currentHash=0;
        tick(nullptr,.51);
        assert(registry.snapshot_items(key)[1].label==gbwglyph::safe(gbwmenu::label(57)[l],l));
    }
    std::puts("PASS 13 language switches and temporary lookup failures preserve all four phone handles");
    // This private test directory also contains the fake vise-menu.asi.
    // Never overwrite a file that already exists, even in the fixture.
    auto profile=CreateFileW(L"vise-menu-settings.json",GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
                             nullptr,CREATE_NEW,FILE_ATTRIBUTE_TEMPORARY|FILE_FLAG_DELETE_ON_CLOSE,nullptr);
    assert(profile!=INVALID_HANDLE_VALUE);
    auto font=[&](const char* json,unsigned game,unsigned expected) {
        DWORD bytes{};
        assert(SetFilePointer(profile,0,nullptr,FILE_BEGIN)==0 && SetEndOfFile(profile));
        assert(WriteFile(profile,json,DWORD(std::strlen(json)),&bytes,nullptr) && bytes==std::strlen(json));
        currentHash=game<13?hashes[game]:0;
        navigate(nullptr,{},{"true",4});
        status(nullptr,{},{"1030008",7});
        tick(nullptr,.51);
        auto rows=registry.snapshot_items(key);
        assert(rows.size()==5 && rows[1].label==gbwglyph::safe(gbwmenu::label(57)[expected],expected) && rows[1].int_value==250);
        for(unsigned i=1;i<5;++i) assert(rows[i].handle==shown[i].handle);
    };
#ifdef GBW_TEQUILA_NATIVE
    font(R"({"language":"ko-KR"})",8,8);
    font(R"({"language":"zh-TW"})",9,9);
#endif
    font(R"({"language":"zh-CN"})",8,0);
    font(R"({"language":"en"})",12,0);
    font(R"({"language":)",13,0);
    font(R"({"language":"zh-CN"})",13,12);
    assert(CloseHandle(profile));
    std::puts("PASS VISE profile changes keep game language, radius and native phone handles through fallback");
    stop(&h);
    assert(!tick && !status && !navigate && registry.snapshot_items(key).size()==1);
    assert(m->unregister_submenu(page)==VISE_OK);
    assert(FreeLibrary(dll));
    std::puts("PASS standard native GBW phone tab, 30 round trips, 20 radii, flags, default hiding, timeout, 7 mounts, reused handles, both startup orders, cleanup");
}
