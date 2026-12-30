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
        assert(!flags && std::string_view(name.data,name.len)=="gbw:bird_menu_8");
        value=std::stoi(std::string(text.data,text.len)); return VISE_OK;
    };
    const auto* m=vise_menu_get_ext_v1();
    auto& registry=vise_menu::global_plugin_menu_registry();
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
        assert(rows.size()==5 && rows[1].label==gbwmenu::label(57)[expected] && rows[1].int_value==250);
        for(unsigned i=1;i<5;++i) assert(rows[i].handle==shown[i].handle);
    };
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
