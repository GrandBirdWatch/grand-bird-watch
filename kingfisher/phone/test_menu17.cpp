// Use the VISE 1.1 registry, both actual layout DLLs and .5's original
// visibility method. No external process or mapped game is involved.
#include "menu17_fixture.inc"
#include <atomic>

static unsigned filters;
static vise_status_t VISE_CALL verifyFilter(Row h,int32_t show) {
    assert(show==0 && h>page && h<=id(54));
    const unsigned n=unsigned(h-page);
    assert((n>=2 && n<=18) || (n>=20 && n<=36) || n==40 || n>=50);
    assert(!externalIds.contains(h)); ++filters;
    return guardedVisible(h,show);
}
struct Guard {
    HMODULE dll{};
    vise_host_api_v1 host{};
    vise_tick_fn tick{};
    vise_event_fn receiver{};
    vise_plugin_shutdown_fn stop{};
    bool queued{},reject{};
    std::string ready;
    unsigned seen{};
    static constexpr auto topic="gbw:menu_after_fibers_17";
    void start(){
        assert(!dll && !tick && !receiver);
        dll=LoadLibraryA(".\\KingfisherMenu17.dll");assert(dll);
        auto begin=std::bit_cast<vise_plugin_entry_fn>(GetProcAddress(dll,"vise_plugin_init"));
        stop=std::bit_cast<vise_plugin_shutdown_fn>(GetProcAddress(dll,"vise_plugin_shutdown"));
        assert(begin && stop);
        vise_plugin_info_v1 info{};
        host={};
        assert(begin(&host,&info)==VISE_ERR_ABI_MISMATCH);
        host.ctx=this;host.size=sizeof host;host.abi_major=VISE_ABI_MAJOR;host.abi_minor=VISE_ABI_MINOR;
        host.log=[](void* u,vise_log_level_t,vise_str_view_t s){
            auto& self=*static_cast<Guard*>(u);
            std::string msg(s.data,s.len);
            if(msg.find(": ready ")!=msg.npos) self.ready=msg;
            if(msg.find("visibility reconciled")!=msg.npos) ++self.seen;
            std::puts(msg.c_str());
        };
        host.is_menu_open=[](void*,int32_t* out){
            *out=reg.menu_open();return VISE_OK;
        };
        host.register_tick=[](void* u,vise_tick_fn fn,void*,vise_handle_t* out){
            auto& self=*static_cast<Guard*>(u);
            assert(!self.tick);self.tick=fn;*out={17,3};return VISE_OK;
        };
        host.unregister_tick=[](void* u,vise_handle_t h){
            auto& self=*static_cast<Guard*>(u);
            assert(h.id==17 && self.tick);self.tick=nullptr;return VISE_OK;
        };
        host.subscribe_event=[](void* u,vise_str_view_t topicName,vise_event_fn fn,void*,vise_handle_t* out){
            auto& self=*static_cast<Guard*>(u);
            assert(std::string_view(topicName.data,topicName.len)==topic && !self.receiver);
            self.receiver=fn;*out={34,2};return VISE_OK;
        };
        host.unsubscribe_event=[](void* u,vise_handle_t h){
            auto& self=*static_cast<Guard*>(u);
            assert(h.id==34 && self.receiver);self.receiver=nullptr;return VISE_OK;
        };
        host.emit_event=[](void* u,vise_str_view_t name,vise_str_view_t payload,uint32_t flags){
            auto& self=*static_cast<Guard*>(u);
            assert(std::string_view(name.data,name.len)==topic && std::string_view(payload.data,payload.len)=="1");
            assert(flags==VISE_EVENT_EMIT_DEFERRED && !self.queued);
            if(self.reject) return VISE_ERR_UNAVAILABLE;
            self.queued=true;return VISE_OK;
        };
        assert(begin(&host,&info)==VISE_OK && tick && receiver);
        assert(std::string_view(info.name.data,info.name.len)=="KingfisherMenu17");
    }
    void post(){
        if(!queued) return;
        queued=false;
        wrapped.set_visible=verifyFilter;
        receiver(nullptr,{topic,std::strlen(topic)},{"1",1});
        wrapped.set_visible=guardedVisible;
    }
    void check(double dt=.25){tick(nullptr,dt);post();}
    void end(){
        stop(&host);assert(!tick && !receiver);
        assert(FreeLibrary(dll));dll=nullptr;queued=false;
    }
} guard;

using U=unsigned;
using Handle=Row;
namespace previewMenu {
constexpr U count=17;
static std::atomic<U> group{};
static std::atomic<bool> hold{};
}
namespace shore {static std::atomic<U> mapMode{};}
static std::atomic<U> selectedSpecies{};
struct Action {U kind;};
constexpr Action actions[]={{0},{0},{0},{0},{0},{0},{0},{0},{1},{1},{2},{2},{2},{2},{3},{3},{3}};
struct Flat {
    const vise_menu_ext_v1* owner=api;
    Handle variants[17]{},buttons[17]{},angle{},mapZoom{},mapNext{},raised{},pins{},site{};
    U display{},lastSpecies{};
    bool held{};
#include "menu17_refresh.inc"
    void reset(){
        for(U i=0;i<17;i++){variants[i]=id(20+i);buttons[i]=id(2+i);}
        angle=id(40);mapZoom=id(50);mapNext=id(51);raised=id(52);pins=id(53);site=id(54);
        display=lastSpecies=0;held=false;
    }
    void refresh(unsigned k=0,unsigned clip=0,bool fixed=false,bool map=true) {
        selectedSpecies=k;previewMenu::group=clip;previewMenu::hold=fixed;shore::mapMode=map;
        assert(visibility());
        bird.put(birdBase+400,display);bird.put(birdBase+404,lastSpecies);
        bird.put(birdBase+408,static_cast<uint8_t>(held));bird.put(0x550310,map?1u:0u);
    }
} flat;

static void layoutTest(unsigned layout) {
    checkOwner(layout==9?1:2);
    flat.reset();settings(0,0,false,true);
    unsigned leaks=0;
    for(unsigned frame=0;frame<80;frame++) {
        step();
        if(frame%8==0) flat.refresh();
        auto visible=snapshot();
        if(visible.size()!=2) {
            assert(visible.size()==6);
            ++leaks;
        }
    }
    assert(leaks==10);
    std::printf("PASS baseline layout=%u 40 Hz, .5 polling every 200 ms leaked map rows on %u/80 frames\n",layout,leaks);
    guard.start();
    // Queue the correction either before or after the regular group tick.
    // In 1.1.0 the .5 fiber always runs between regular ticks and events.
    for(unsigned frame=0;frame<800;frame++) {
        if(frame&1)guard.tick(nullptr,.025);
        step();
        if(!(frame&1))guard.tick(nullptr,.025);
        if(frame%8==0)flat.refresh();
        guard.post();home();
    }
    assert(guard.ready.find("layout="+std::to_string(layout)+" ")!=std::string::npos);
    std::printf("PASS menu guard layout=%u, map leaked on 0/800 final frames\n",layout);
    // Simultaneous species, clip, camera and map changes in the phone
    // or search page can expose action rows during the fiber too.
    go("手机 APP");
    for(unsigned g=0;g<17;g++)for(unsigned k=0;k<4;k++)for(bool fixed:{false,true}) {
        step(); guard.tick(nullptr,.025);
        flat.refresh(k,g,fixed,k%2);guard.post();expect({57,58,59,60},{"返回观鸟主菜单"});
    }
    go("返回观鸟主菜单");go("鸟类调试");go("野外查找");
    for(unsigned k=0;k<4;++k){
        step();guard.tick(nullptr,.025);flat.refresh(k,0,false,false);
        guard.post();tools({1,42,43,44,46,47});
    }
    up();go("栖息地地图");
    for(unsigned k=0;k<4;++k)for(bool map:{false,true}) {
        step();guard.tick(nullptr,.025);flat.refresh(k,0,false,map);guard.post();
        Index visible{1,49};if(map){visible.insert({50,51,53});if(!k)visible.insert(52);}
        if(k)visible.insert(54);
        tools(visible);
    }
    up();go("返回观鸟主菜单");home();
    reg.set_menu_open(false);step();
    const unsigned quiet=filters;
    for(unsigned i=0;i<100;i++)guard.check();
    assert(filters==quiet);
    reg.set_menu_open(true);step();guard.check();home();
    guard.reject=true;guard.check();guard.reject=false;
    flat.refresh(3,0,false,true);
    guard.check();home();
    guard.tick(nullptr,.025);guard.queued=false; // dropped deferred batch
    flat.refresh(3,0,false,true);
    guard.check(.025);home();
    const auto before=filters;
    guard.receiver(nullptr,{guard.topic,std::strlen(guard.topic)},{"1",1});
    assert(before==filters);
    guard.tick(nullptr,.025);guard.end(); // queued event abandoned on unload
    assert(filters>0);
    std::puts("PASS phone, search, map and settings including 4 species, 17 clips, queue refusal, missed event and interrupted shutdown");
}

int main(){
    assert(GetModuleHandleW(L"vise-menu.asi")==GetModuleHandleW(nullptr));
    std::setvbuf(stdout,nullptr,_IONBF,0);
    reg.set_json_bridge_paths({},{});
    wrapped.register_action=guardedAction;wrapped.set_visible=guardedVisible;wrapped.unregister_item=guardedRemove;
    Row otherPage{};
    assert(api->register_submenu("other","Unrelated","",&otherPage)==VISE_OK);
    assert(api->register_info("other","Other row","kept",&sentinel)==VISE_OK);
    externalIds.insert(sentinel);
    for(unsigned n=0;n<17;++n)foreignRow();
    reg.set_menu_open(true);
    guard.start();guard.check();assert(!filters && !guard.seen);
    supplement.start(7);prior.start(8);bird.load("Kingfisher",11);phone.load("GBWPhone8",6);
    registerRows(false,40);settings(0,0,false,false);
    assert(page==20 && id(57)==117 && id(60)==120);
    guard.check();assert(guard.ready.find("page=20 bird=11 phone=6 layout=10 owner=7 ")!=std::string::npos);
    guard.end();passive(1);
    layoutTest(10);
    guard.start();guard.check();
    // Invalid ownership or a retained but inactive grouping DLL.
    auto priorWrites=filters;
    phone.put(phoneBase+16,sentinel);guard.check();
    phone.put(phoneBase+16,id(58));assert(filters==priorWrites);
    guard.check();assert(filters>priorWrites);
    priorWrites=filters;
    auto retired=supplement.halt(true);guard.check();assert(filters==priorWrites);
    supplement.start(12);step();guard.check();assert(filters>priorWrites);
    assert(guard.ready.find("layout=10 owner=12 ")!=std::string::npos && FreeLibrary(retired));
    for(auto h:phones)assert(api->unregister_item(h)==VISE_OK);
    phone.release();phone.load("GBWPhone8",13);reattachPhone();step();guard.check();
    assert(guard.ready.find("phone=13 layout=10 owner=12 ")!=std::string::npos);
    // Retire the controller while the guard has already queued its own update.
    guard.tick(nullptr,.025);
    auto stale=bird;bird.handle=nullptr;
    stale.put(birdBase,static_cast<const vise_menu_ext_v1*>(nullptr));
    assert(api->unregister_submenu(page)==VISE_OK);
    phone.release();
    priorWrites=filters;guard.post();assert(filters==priorWrites);
    bird.load("Kingfisher",19);phone.load("GBWPhone8",20);
    registerRows();settings(0,0,false,false);guard.check();
    assert(guard.ready.find("bird=19 phone=20 layout=9 owner=8 ")!=std::string::npos);
    stale.release();guard.end();passive(2);
    layoutTest(9);
    settings(0,0,false,false);
    exercise();
    supplement.halt();prior.halt();restored();
    bird.release();phone.release();
    assert(api->unregister_submenu(page)==VISE_OK);other();
    assert(api->unregister_submenu(otherPage)==VISE_OK && !blockedWrites && reg.snapshot_submenus().empty());
    std::puts("PASS KingfisherMenu17, retained copies, late controller, both actual layouts, cleanup and no foreign writes");
}
