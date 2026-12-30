// A private VISE host and movable, in-memory Home fixture. No game, plugin
// directory, real controller, keyboard, logs or saved positions are needed.
#undef NDEBUG
#include "GBWHome15.cpp"
#include <cassert>
#include <array>
#include <string>

namespace {
using namespace gbwHome;
using namespace vise::natives;
using Object=std::array<uint8_t,192>;
constexpr uint32_t tile=0x4C415006;
alignas(8) Object a{},b{};
alignas(8) uint8_t klass[64],registry[16],group[0x320],binding[0x500];
uint8_t* live;
uint8_t& inputs(){return live[0x48];}
template<class T> void put(uint8_t* p,T v){std::memcpy(p,&v,sizeof v);}
Screen state{};
UI ui{};
vise_host_api_v1 api{};
vise_tick_fn fn{};
std::string messages;
int locks,notices,depth,observers,menu,call,hand,missing,failWatch;
bool noScreen,noGrid,invalid,crash;
void take(void* m){assert(m==registry && !depth); ++depth;++locks;}
void drop(void* m){assert(m==registry && depth==1); --depth;}
void* moveable(uint32_t handle) {
    assert(depth==1 && (handle&0x8000000F)==0x80000002);
    return invalid?nullptr:live;
}
void notify(void* p) {
    assert(depth==1 && p==&inputs());
    ++notices;
    if(crash) {crash=false;RaiseException(EXCEPTION_ACCESS_VIOLATION,0,0,nullptr);}
}
void overlay(bool own) {
    state.home_active=1;
    state.native_overlay_busy=own;
    state.focused_app_kind=own?VISE_GAMEUI_PHONE_FOCUS_NATIVE_OVERLAY:VISE_GAMEUI_PHONE_FOCUS_VISE_APP;
    state.overlay_token=own?tile:0;
    state.focused_app_id=tile;
    std::strcpy(state.overlay_label,own?label:"");
}
void start() {
    a.fill(0xBC);
    live=a.data();
    put(live,Address(klass)|0xAC00000000000000ull);
    put(klass+24,homeType);
    put(registry,2u);
    put(registry+8,Address(group));
    // Exercise a second probe, including a collision with the same low tag.
    std::memset(group,0,sizeof group);
    group[0]=group[0x190+15]=0x3D;
    put(group+16,homeName+1);
    put(group+0x190+16+15*24,homeName);
    put(group+0x190+24+15*24,Address(binding));
    put(binding+0x4C0,0x80000012u);
    put(binding+0x4C4,13u);
    put(binding+0x4C8,homeType);
    state={};
    state.size=sizeof state;
    state.home_fill_generation=44;
    state.home_clear_generation=8;
    overlay(true);
    locks=notices=depth=menu=call=missing=failWatch=0;
    observers=1;  // a second watcher must survive every release
    hand=1;
    inputs()=1;
    noScreen=noGrid=invalid=crash=false;
    session={};
    session.ui=ui;
    session.host=&api;
    session.native={Address(registry),registry,take,drop,notify,moveable};
}
void mockHost() {
    api.size=sizeof api;
    api.abi_major=VISE_ABI_MAJOR;
    api.abi_minor=VISE_ABI_MINOR;
    api.log=[](void*,vise_log_level_t,vise_str_view_t s){
        messages.append(s.data,s.len);
        messages+='\n';
    };
    api.register_tick=[](void*,vise_tick_fn f,void*,vise_handle_t* h){
        assert(!fn);fn=f;*h={5,8};return VISE_OK;
    };
    api.unregister_tick=[](void*,vise_handle_t h){
        assert(fn && h.id==5 && h.generation==8);fn=nullptr;return VISE_OK;
    };
    api.is_menu_open=[](void*,int32_t* m){*m=menu;return VISE_OK;};
    api.target_image=[](void*,vise_target_image_info_v1*){return VISE_ERR_UNAVAILABLE;};
    api.query_capability=[](void*,vise_str_view_t name,int32_t* p) {
        assert(std::string(name.data,name.len)=="natives");*p=1;return VISE_OK;
    };
    api.invoke_native=[](void*,uint64_t hash,vise_native_ctx_v1* c) {
        assert(!depth);
        c->return_count=2;
        if(hash==PLAYER::PLAYER_PED_ID) {c->returns[1]=7;return VISE_OK;}
        assert(c->arg_count==2 && !c->args[0]);
        if(hash==ENTITY::GET_ENTITY_MODEL) {
            assert(c->args[1]==9); c->return_count=1; c->returns[0]=hand?1234:1235;
        } else {
            assert(c->args[1]==7);
            if(hash==MOBILE::_GET_MOBILE_PHONE_MODEL_FOR_PED) {c->return_count=1;c->returns[0]=1234;}
            else if(hash==ENTITY::_GET_ENTITY_ATTACHED_TO_PED_RIGHT_HAND) c->returns[1]=hand==2?0:9;
            else {assert(hash==ENTITY::_GET_ENTITY_ATTACHED_TO_PED_LEFT_HAND);c->returns[1]=hand==2?9:0;}
        }
        return VISE_OK;
    };
    ui.version=VISE_GAMEUI_API_VERSION;
    ui.size=sizeof ui;
    ui.ctx=&state;
    ui.phone_screen_state=[](void*,Screen* s){
        assert(!depth && s->size==sizeof state);
        if(noScreen) return VISE_ERR_UNAVAILABLE;
        *s=state;return VISE_OK;
    };
    ui.phone_call_state=[](void*,vise_gameui_phone_call_info_t* p){p->state=call;return VISE_OK;};
    ui.phone_grid_snapshot=[](void*,Grid* g) {
        assert(!depth && g->size==sizeof(Grid));
        if(noGrid) return VISE_ERR_UNAVAILABLE;
        g->inputs_enabled=inputs();
        g->count=16;g->focused_index=inputs()?15:-1;
        g->tiles[15].app_id=missing?17:tile;g->tiles[15].enabled=1;
        return VISE_OK;
    };
    ui.phone_select_watch=[](void*,uint32_t h,int32_t on) {
        assert(!depth && h==launchSuggestions);
        if(failWatch) {--failWatch;return VISE_ERR_UNAVAILABLE;}
        observers+=on?1:-1;assert(observers==1 || observers==2);
        return VISE_OK;
    };
}

void switching() {
    start();
    const Object before=a;
    for(int cycle=0;cycle<80;++cycle) {
        overlay(true);
        int base=notices;
        // Simulate delayed notifications. The UI fetches the field when
        // consuming the event, not at the time the script queued it.
        for(int frame=0;frame<460;++frame) {
            if(frame==90 || frame==420) inputs()=1;
            session.run();
            assert(!inputs() && observers==2 && !depth);
        }
        assert(notices==base+3);
        overlay(false);
        session.run();
        assert(observers==1 && inputs() && notices==base+4 && a==before);
        const int activity=locks;
        session.run();
        assert(locks==activity);
    }
    assert(messages.find("hidden tile=1279348742 fill=44 inputs=0 watch=1")!=std::string::npos);
    assert(messages.find("released tile=1279348742 fill=44 inputs=1 watch=0")!=std::string::npos);
    start();inputs()=0;session.run();overlay(false);session.run();
    assert(!notices && !inputs() && observers==1);
    start();session.run();b=a;live=b.data();session.run();
    overlay(false);session.run();assert(!a[0x48] && b[0x48] && notices==2);
    start();session.run();put(binding+0x4C4,14u);overlay(false);session.run();
    assert(!inputs() && notices==1 && observers==1);
    start();session.run();put(binding+0x4C0,0x80000022u);overlay(false);session.run();
    assert(!inputs() && notices==1 && observers==1);
    start();session.run();overlay(false);invalid=true;session.run();assert(!inputs() && observers==1);
    invalid=false;session.run();assert(inputs() && notices==2);
    start();hand=2;session.run();assert(!inputs());hand=0;session.run();assert(inputs());
    for(int reason=0;reason<8;++reason) {
        start();session.run();
        switch(reason) {
        case 0:menu=1;break;
        case 1:call=VISE_GAMEUI_PHONE_CALL_RINGING;break;
        case 2:call=VISE_GAMEUI_PHONE_CALL_CONNECTED;break;
        case 3:std::strcpy(state.overlay_label,"Garage");break;
        case 4:state.focused_app_id=3;break;
        case 5:state.overlay_token=state.focused_app_id=0x47421014;break;
        case 6:state.native_overlay_busy=0;break;
        case 7:state.focused_app_kind=VISE_GAMEUI_PHONE_FOCUS_STOCK_APP;break;
        }
        session.run();session.run();
        assert(observers==1 && inputs() && notices==2);
    }
    for(int reason=0;reason<4;++reason) {
        start();session.run();
        switch(reason) {
        case 0:state.home_active=0;break;
        case 1:++state.home_clear_generation;break;
        case 2:++state.home_fill_generation;break;
        case 3:state.home_fill_active=1;break;
        }
        session.run();assert(!inputs() && notices==1 && observers==1);
    }
    start();failWatch=1;session.run();assert(!inputs() && observers==1);
    session.run();assert(observers==2);noScreen=true;session.run();assert(observers==1);
    overlay(false);noScreen=false;session.run();assert(inputs());
    start();missing=1;session.run();assert(!locks && observers==1);
    missing=0;noGrid=true;session.run();assert(!locks && observers==1);
    start();put(klass+24,2u);session.run();assert(!notices && inputs());
    start();put(binding+0x4C8,0u);session.run();assert(!notices && inputs());
    start();put(binding+0x4C0,0u);session.run();assert(!notices && inputs());
    start();put(registry,3u);session.run();assert(!notices && inputs());
    start();inputs()=2;session.run();assert(!notices && inputs()==2);
    start();group[1]=0x80;session.run();assert(!notices && inputs());
    start();crash=true;session.run();
    assert(session.failed && !depth && inputs() && notices==2 && observers==1);
    for(int n=0;n<5;++n) {
        start();session.run();assert(!inputs());session.run(true);
        assert(inputs() && notices==2 && observers==1 && !depth);
    }
    std::puts("PASS Home byte, delayed UI, 80 reopens, 1.5/7s resets, both hands, call, menu, owner, GC, rebuild, fault and cleanup");
}
}
int main() {
    mockHost();
    switching();
    // Exercise entry, unavailable-image handling and removal on the shipping
    // binary. The script object tests above use the identical implementation.
    auto dll=LoadLibraryW(L"GBWHome15.dll");assert(dll);
    auto init=std::bit_cast<vise_plugin_entry_fn>(GetProcAddress(dll,"vise_plugin_init"));
    auto end=std::bit_cast<vise_plugin_shutdown_fn>(GetProcAddress(dll,"vise_plugin_shutdown"));
    assert(init && end);
    vise_plugin_info_v1 info{};
    assert(init(nullptr,&info)==VISE_ERR_ABI_MISMATCH);
    messages.clear();
    for(int n=0;n<3;++n) {
        assert(init(&api,&info)==VISE_OK && fn);
        assert(std::string(info.name.data,info.name.len)=="GBWHome15");
        fn(nullptr,.017);
        fn(nullptr,3.0);
        end(&api);end(&api);assert(!fn);
    }
    assert(messages.find("waiting for supported Home bridge")!=std::string::npos);
    FreeLibrary(dll);
    std::puts("PASS GBWHome15 exact binary ABI, unavailable bridge and three attach/remove cycles");
}
