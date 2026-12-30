// Private VISE 1.1.0 registry with inert .5 and phone panels and real grouping modules.
#include "StandardText.h"
#include "menu17_fixture.inc"
#include "locale18_guard.inc"
#include <string_view>
namespace t=gbwmenu;
constexpr unsigned hashes[]={0x08659ED8,0xAA176149,0x64CB58DA,0x16E0B732,0xC15B10C4,0xBCC4F740,0x0FFE1DB5,
                             0xCF079985,0x05EB1317,0xC74B7D3D,0x8CC421EB,0xA39448F0,0x137FA7AC};
constexpr auto topic="gbw:menu_locale_18";
constexpr auto statusTopic="gbw:bird_status_8";
static vise_tick_fn tick;
static vise_event_fn event,status;
static bool queued,reject,unavailable;
static unsigned hash,attempts,registered,released;
static auto originalList=wrapped.register_list;
static vise_status_t VISE_CALL registerList(const char* page,const char* name,const char* hint,
        const char* const* options,uint32_t n,int32_t value,vise_menu_int_fn fn,void* user,Row* out) {
    if(attempts && !--attempts) return VISE_ERR_UNAVAILABLE;
    ++registered;
    return originalList(page,name,hint,options,n,value,fn,user,out);
}
struct Host {
    HMODULE dll{};
    vise_host_api_v1 h{};
    vise_plugin_shutdown_fn stop{};
    void start(){
        dll=LoadLibraryA(".\\GBWLocale18.dll");assert(dll);
        auto begin=std::bit_cast<vise_plugin_entry_fn>(GetProcAddress(dll,"vise_plugin_init"));
        stop=std::bit_cast<vise_plugin_shutdown_fn>(GetProcAddress(dll,"vise_plugin_shutdown"));
        assert(begin && stop);
        vise_plugin_info_v1 info{};
        h={};
        assert(begin(&h,&info)==VISE_ERR_ABI_MISMATCH);
        h.ctx=this;h.size=sizeof h;h.abi_major=VISE_ABI_MAJOR;h.abi_minor=VISE_ABI_MINOR;
        h.log=[](void*,vise_log_level_t,vise_str_view_t s){
            auto line=std::string(s.data,s.len);
            if(line.find("GBWLocale18: released")!=line.npos)++released;
            std::puts(line.c_str());
        };
        h.is_menu_open=[](void*,int32_t* out){*out=reg.menu_open();return VISE_OK;};
        h.register_tick=[](void*,vise_tick_fn fn,void*,vise_handle_t* out){
            assert(!tick);tick=fn;*out={21,2};return VISE_OK;
        };
        h.unregister_tick=[](void*,vise_handle_t id){assert(id.id==21 && tick);tick=nullptr;return VISE_OK;};
        h.subscribe_event=[](void*,vise_str_view_t n,vise_event_fn fn,void*,vise_handle_t* out){
            std::string_view name(n.data,n.len);
            if(name==topic){assert(!event);event=fn;*out={31,2};}
            else {assert(name==statusTopic&&!status);status=fn;*out={32,2};}
            return VISE_OK;
        };
        h.unsubscribe_event=[](void*,vise_handle_t h){
            if(h.id==31){assert(event);event=nullptr;}else {assert(h.id==32&&status);status=nullptr;}
            return VISE_OK;
        };
        h.invoke_native=[](void*,uint64_t native,vise_native_ctx_v1* ctx){
            assert(native==0x397CA033246E825AULL&&ctx->size==sizeof(*ctx)&&ctx->arg_count==0);
            if(unavailable)return VISE_ERR_UNAVAILABLE;
            ctx->return_count=1;ctx->returns[0]=hash;return VISE_OK;
        };
        h.emit_event=[](void*,vise_str_view_t name,vise_str_view_t payload,uint32_t flags){
            assert(std::string_view(name.data,name.len)==topic && std::string_view(payload.data,payload.len)=="1");
            assert(flags==VISE_EVENT_EMIT_DEFERRED && !queued);
            if(reject)return VISE_ERR_UNAVAILABLE;
            queued=true;return VISE_OK;
        };
        assert(begin(&h,&info)==VISE_OK&&tick&&event&&status);
        assert(std::string_view(info.name.data,info.name.len)=="GBWLocale18");
    }
    void end(){
        stop(&h);assert(!tick&&!event&&!status);
        assert(FreeLibrary(dll));dll=nullptr;queued=false;
    }
} host;
static void frame(double dt=.55,int fiberKind=-1){
    static bool first;
    first=!first;
    step();tick(nullptr,dt);guard.tick(nullptr,dt);
    if(fiberKind>=0)flat.refresh(unsigned(fiberKind),0,false,true);
    if(first)guard.post();
    if(queued){event(nullptr,{topic,std::strlen(topic)},{"1",1});queued=false;}
    if(!first)guard.post();
    other();
}
static unsigned L;
static void nav(unsigned n){
    auto item=row(t::link(n)[L]);
    assert(reg.invoke_action(item.handle));
    frame();
}
static Item control(unsigned n){return row(t::label(n)[L]);}
static void choose(unsigned n,unsigned value,unsigned offset){
    auto it=control(n);
    assert((L==12?it.handle==id(n):it.handle>phones[3])&&value<it.options.size());
    assert(api->set_list_index(it.handle,int(value))==VISE_OK&&reg.notify_int(it.handle,int(value)));
    frame();
    unsigned stored{};
    std::memcpy(&stored,reinterpret_cast<unsigned char*>(bird.handle)+offset,n==41?1:4);
    assert(stored==value&&control(n).int_value==int(value));
}
static void test(unsigned version) {
    registerRows(false,version==9?0:17);
    char resources[0x1400]{};
    resources[0x44]=6;
    std::strcpy(resources+0x114,"转身 1 · 请选择平坦地面");
    std::strcpy(resources+0x1095,"Ready / Left / 8.5 m");
    for(unsigned k=0;k<4;++k)std::strcpy(resources+0x11e8+64*k,"最新 · 15 只 · 123.5 米");
    bird.put(0x5501D8,resources);
    flat.reset();guard.start();
    settings(0,0,false,true);
    checkOwner(version==9?1:2);
    host.start();
    hash=hashes[0];unavailable=true;frame();home();
    auto initial=registered;
    unavailable=false;hash=hashes[12];frame();home();
    assert(registered==initial&&reg.find_submenu(key)->item_count==74);
    hash=hashes[0];attempts=3;frame();home();
    assert(reg.find_submenu(key)->item_count==74);
    frame();
    for(L=0;L<13;++L){
        assert(gbwlang::index(hashes[L])==L);
        hash=hashes[L];
        frame();
        assert(reg.find_submenu(key)->item_count==(L==12?74u:79u) && snapshot().size()==2);
        nav(1);
        assert(snapshot().size()==5 && control(57).int_step==25 && !control(58).toggle_state && !control(59).toggle_state);
        status(nullptr,{statusTopic,std::strlen(statusTopic)},{"1200014",7});
        frame();
        auto summary=control(60).info_text;
        if(L!=12)assert(summary.find(t::online[L])!=summary.npos && summary.find("14")!=summary.npos && summary.find("20")!=summary.npos);
        frame(3.1);
        if(L!=12)assert(control(60).info_text==t::phoneWait[L]);
        nav(8);nav(0);
        assert(snapshot().size()==7);
        auto list=control(1);
        for(unsigned i=0;i<4;++i)assert(list.options[i]==t::species[i][L]);
        if(L!=12) {
            auto total=registered;
            for(int k=0;k<4;++k) {
                frame(.025,k);assert(snapshot().size()==7);
                frame(.025);assert(snapshot().size()==7&&control(1).handle==list.handle);
            }
            assert(registered==total);
        }
        auto kind=1+L%3;
        choose(1,kind,0x550314);settings(kind,0,false,true);frame();
        nav(2);assert(snapshot().size()==7 && control(42).handle==id(42));
        assert(control(47).info_text.find(t::views[3][L])!=std::string::npos);
        if(L!=12)assert(control(44).info_text.find("123.5 m")!=std::string::npos);
        nav(9);nav(3);
        auto act=kind==1?10:kind==2?12:16;
        unsigned count=calls;
        assert(reg.invoke_action(control(act).handle)&&calls==count+1);
        nav(10);nav(4);
        if(L!=12)assert(control(39).info_text.find(gbwstd::lookDown[L])!=std::string::npos);
        for(unsigned i=0;i<17;++i)assert(control(19).options[i]==t::clips[i][L]);
        choose(19,L,0x5503DC);choose(40,L%5,0x5503D8);choose(41,L%2,0x5503D4);
        settings(kind,L,L%2,true);frame();
        nav(11);nav(5);
        if(L!=12) assert(control(54).info_text==t::periods[kind-1][L]);
        choose(50,L%4,0x550380);
        nav(12);nav(6);assert(control(48).handle==id(48));
        nav(13);nav(7);
    }
    L=12;
    nav(0);
    assert(control(1).handle==id(1));
    hash=hashes[2];frame();L=2;
    auto old=control(1);
    hash=hashes[0];attempts=4;frame();
    assert(control(1).handle==old.handle && reg.find_submenu(key)->item_count==79);
    reject=true;frame();assert(control(1).handle==old.handle);reject=false;
    frame();L=0;
    assert(control(1).handle!=old.handle&&control(1).int_value==old.int_value&&!reg.notify_int(old.handle,1));
    auto current=control(1).handle;
    hash=0xFFFFFFFFU;
    auto total=registered;
    for(unsigned i=0;i<200;++i){frame(.025);assert(control(1).handle==current && snapshot().size()==7);}
    assert(registered==total);
    reg.set_menu_open(false);frame();reg.set_menu_open(true);frame();
    assert(snapshot().size()==2);
    auto before=released;
    host.end();checkOwner(version==9?1:2);assert(released==before+1);
    host.start();hash=hashes[2];frame();
    assert(snapshot().size()==2&&row(t::pages[0][2]).handle>id(60));
    if(version==10) {
        auto old=supplement.halt(true);
        frame();assert(reg.find_submenu(key)->item_count==60);
        supplement.start(11);frame();
        assert(snapshot().size()==2&&row(t::pages[0][2]).handle>id(60));
        assert(FreeLibrary(old));
    }
    host.end();checkOwner(version==9?1:2);
    guard.end();
    assert(api->unregister_submenu(page)==VISE_OK);
    bird.release();phone.release();
    step();
    std::printf("PASS GBWLocale18 layout %u, 13 languages with Menu17, native zh-CN, diagnostics, all pages, five original callbacks, retained selection, rejection and cleanup\n",version);
}
int main(){
    (void)exercise;(void)passive;(void)restored;(void)reattachPhone;
    std::setvbuf(stdout,nullptr,_IONBF,0);
    assert(GetModuleHandleW(L"vise-menu.asi")==GetModuleHandleW(nullptr));
    reg.set_json_bridge_paths({},{});
    wrapped.register_action=guardedAction;wrapped.set_visible=guardedVisible;wrapped.unregister_item=guardedRemove;
    wrapped.register_list=registerList;
    Row otherPage{};
    assert(api->register_submenu("other","Unrelated","",&otherPage)==VISE_OK);
    assert(api->register_info("other","Other row","kept",&sentinel)==VISE_OK);
    externalIds.insert(sentinel);reg.set_menu_open(true);
    prior.start(2);supplement.start(3);
    bird.load("Kingfisher",5);phone.load("GBWPhone8",6);
    test(10);
    bird.load("Kingfisher",7);phone.load("GBWPhone8",8);
    test(9);
    supplement.halt();prior.halt();other();
    assert(api->unregister_submenu(otherPage)==VISE_OK&&!blockedWrites&&reg.snapshot_submenus().empty());
    std::puts("PASS GBWLocale18 no changes to foreign rows");
}
