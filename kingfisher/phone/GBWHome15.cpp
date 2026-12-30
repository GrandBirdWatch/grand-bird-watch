// Home's uiScreenHotkeyBehavior is separate from HUD prompt groups.
// UiHomeScreenApp._enableInputs drives both suggestions.Enabled and
// suggestions.HintVisible. Use the same byte and field notification as the
// phone script. Registry lookup adapted from VISE 1.1.0 game_ui.cpp (MIT).
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <vise/game_ui.hpp>
#include <vise_game.hpp>
#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace gbwHome {
using Screen=vise_gameui_phone_state_v1;
using UI=vise_gameui_api_v1;
using Grid=vise_gameui_phone_grid_v1;
using Address=uintptr_t;
using Op=void(*)(void*);
using Resolve=void*(*)(uint32_t);
constexpr uint32_t homeName=0x5AF9E133, homeType=0x910D6A0F;
constexpr uint32_t launchSuggestions=0x42AB4B87;
constexpr char label[]="GBW Bird ID";
vise_str_view_t view(const char* s) {return {s,std::strlen(s)};}

struct Binding {
    Address entry{};
    uint32_t handle{},owner{},type{};
    bool operator==(const Binding&) const = default;
};
struct Claim {
    uint64_t fill{},clear{};
    uint32_t token{};
    Binding binding{};
    bool current(const Screen& s) const {
        return s.home_active && !s.home_fill_active &&
               fill==s.home_fill_generation && clear==s.home_clear_generation;
    }
};

bool pointer(Address p) {return p>=65536 && p<0x7fffffff0000ull && !(p&7);}
template<class T> T read(Address p) {
    T value;
    std::memcpy(&value,reinterpret_cast<const void*>(p),sizeof value);
    return value;
}

struct Native {
    Address registry{};
    void* mutex{};
    Op lock{},unlock{},notify{};
    Resolve resolve{};

    // 1.0.2.1 only. Never install a hook or skip a provider on the normal
    // notification path. ViceGarage may already use a five-byte VISE jump.
    bool bind(const vise_target_image_info_v1& i) {
        const auto b=i.base_address;
        if(!pointer(b) || b>0x7fff00000000ull || i.coff_timestamp!=0x6AF783D4 ||
           (i.image_size!=0xB073000 && i.image_size!=0xB06D000 && i.image_size!=0xB545000) ||
           i.build.len!=7 || !i.build.data || std::memcmp(i.build.data,"1.0.2.1",7)) return false;
        auto match=[b](Address offset,const auto& bytes) {
            return !std::memcmp(reinterpret_cast<const void*>(b+offset),bytes,sizeof(bytes)-1);
        };
        __try {
            if(!match(0x4B40,"\x41\x57\x41\x56\x56\x57\x55\x53\x48\x83\xEC\x28\x8B\x69\x1C") ||
               !match(0x4D9DAB0,"\x48\x8B\x01\xFF\x49\x10\x75\x2A\x49\xB8\x00\x00\x00\x00\xFF\xFF") ||
               !match(0x1A1B1D8,"\x8B\x05\x6A\x97\x40\x08\x4C\x8B\x35\x6B\x97\x40\x08") ||
               !match(0x1540FD0,"\x56\x48\x83\xEC\x30\x85\xC9\x0F\x84\x8D\x00\x00\x00\x89\xCE") ||
               !(match(0x1517F10,"\x56\x57\x53\x48\x83") || match(0x1517F10,"\xE9")) ||
               !match(0x1517F15,"\xEC\x30\x48\x89\xCE\xE8\x21\xFB\x26\xFF\x48\x8D\x5C\x24\x2C"))
                return false;
        } __except(EXCEPTION_EXECUTE_HANDLER) {return false;}
        registry=b+0x9E24948;
        mutex=reinterpret_cast<void*>(b+0xAAD44E0);
        lock=reinterpret_cast<Op>(b+0x4B40);
        unlock=reinterpret_cast<Op>(b+0x4D9DAB0);
        notify=reinterpret_cast<Op>(b+0x1517F10);
        resolve=reinterpret_cast<Resolve>(b+0x1540FD0);
        return true;
    }

    // Caller holds the UI lock and the script tick's VM context. Resolve
    // the live object afresh even for release. The GC can move it at any time
    // between frames. Do not fall back to a cached home or an adjacent field.
    uint8_t* find(Binding& key) const {
        const auto count=read<uint32_t>(registry);
        const auto data=read<Address>(registry+8);
        if(!count || count>4096 || (count&(count-1)) || !pointer(data)) return nullptr;
        constexpr uint32_t hash=0x1D60853D; // mixed binding key for homeName
        for(uint32_t i=0;i<count;++i) {
            const Address group=data+(((hash>>7)+i)&(count-1))*0x190;
            bool empty=false;
            for(unsigned j=0;j<16;++j) {
                const auto tag=read<uint8_t>(group+j);
                empty|=tag==0x80;
                const auto slot=group+16+j*24;
                if(tag!=(hash&127) || read<uint32_t>(slot)!=homeName) continue;
                const auto p=read<Address>(slot+8);
                if(!pointer(p)) return nullptr;
                key={p,read<uint32_t>(p+0x4C0),read<uint32_t>(p+0x4C4),read<uint32_t>(p+0x4C8)};
                if((key.handle&0x8000000F)!=0x80000002 || key.type!=homeType) return nullptr;
                const Address object=reinterpret_cast<Address>(resolve(key.handle));
                if(!pointer(object)) return nullptr;
                const auto klass=read<Address>(object)&0x00FFFFFFFFFFFFFFull;
                if(!pointer(klass) || read<uint32_t>(klass+0x18)!=homeType) return nullptr;
                return reinterpret_cast<uint8_t*>(object+8+0x40);
            }
            if(empty) break;
        }
        return nullptr;
    }

    enum Result {Missing, Changed, Unchanged, Replaced, Fault};
    Result update(Binding& held,bool hide) const {
        bool locked=false;
        Result result=Missing;
        __try {
            lock(mutex);
            locked=true;
            Binding key{};
            auto field=find(key);
            if(field && held.entry && held!=key) result=Replaced;
            else if(field && (hide || held.entry)) {
                uint8_t expected=hide?1:0, desired=1-expected;
                if(__atomic_load_n(field,__ATOMIC_RELAXED)==desired) result=Unchanged;
                else if(__atomic_compare_exchange_n(field,&expected,desired,false,__ATOMIC_SEQ_CST,__ATOMIC_SEQ_CST)) {
                    if(hide) held=key;
                    // The notifier reads asynchronously. Keep the value until
                    // the owner yields. A delayed Home callback may re-enable it.
                    notify(field);
                    result=Changed;
                } else if(expected==desired) result=Unchanged;
            }
        } __except(EXCEPTION_EXECUTE_HANDLER) {result=Fault;}
        if(locked) {
            __try {unlock(mutex);}
            __except(EXCEPTION_EXECUTE_HANDLER) {result=Fault;}
        }
        return result;
    }
};

struct Session {
    const vise_host_api_v1* host{};
    UI ui{};
    Native native{};
    Claim claim{};
    bool watching{},failed{},pending{},reported{};
    void log(const char* text) const {host->log(host->ctx,VISE_LOG_INFO,view(text));}
    bool screen(Screen& s) const {
        s.size=sizeof s;
        return ui.phone_screen_state(ui.ctx,&s)==VISE_OK && s.size>=sizeof s;
    }
    // Match Bird ID's phoneInHand. A registered Home can outlive the
    // handset during the two-second grace period for a lost render target.
    bool inHand() const {
        using namespace vise::natives;
        const vise::game::NativeInvoker game(host);
        const auto ped=game.call<vise::NativeHandle>(PLAYER::PLAYER_PED_ID);
        if(!ped.valid()) return false;
        const auto model=game.call<uint32_t>(MOBILE::_GET_MOBILE_PHONE_MODEL_FOR_PED,ped);
        if(!model) return false;
        for(auto hand:{ENTITY::_GET_ENTITY_ATTACHED_TO_PED_RIGHT_HAND,ENTITY::_GET_ENTITY_ATTACHED_TO_PED_LEFT_HAND}) {
            const auto item=game.call<vise::NativeHandle>(hand,ped);
            if(item.valid() && game.call<uint32_t>(ENTITY::GET_ENTITY_MODEL,item)==model) return true;
        }
        return false;
    }
    bool owns(const Screen& s) const {
        if(!s.home_active || s.home_fill_active || !s.native_overlay_busy ||
           s.focused_app_kind!=VISE_GAMEUI_PHONE_FOCUS_NATIVE_OVERLAY ||
           !s.overlay_token || s.overlay_token!=s.focused_app_id || s.overlay_token==0x47421014 ||
           std::memcmp(s.overlay_label,label,sizeof label)) return false;
        int32_t menu=1;
        vise_gameui_phone_call_info_t call{};
        call.size=sizeof call;
        return host->is_menu_open(host->ctx,&menu)==VISE_OK && !menu &&
               ui.phone_call_state(ui.ctx,&call)==VISE_OK && !call.is_on_call &&
               call.state!=VISE_GAMEUI_PHONE_CALL_RINGING && call.state!=VISE_GAMEUI_PHONE_CALL_CONNECTED &&
               inHand();
    }
    bool snapshot(Grid& g) const {
        g.size=sizeof g;
        return ui.phone_grid_snapshot(ui.ctx,&g)==VISE_OK && g.size>=sizeof g && g.count<=64;
    }
    void watch(bool on) {
        if(on==watching) return;
        auto result=ui.phone_select_watch(ui.ctx,launchSuggestions,on);
        if(result==VISE_OK || (!on && result==VISE_ERR_NOT_FOUND)) watching=on;
    }
    void report(const char* action) const {
        Grid g{};
        int inputs=snapshot(g)?int(g.inputs_enabled):-1;
        char line[160];
        std::snprintf(line,sizeof line,"GBWHome15: %s tile=%u fill=%llu inputs=%d watch=%d",
                      action,claim.token,(unsigned long long)claim.fill,inputs,int(watching));
        log(line);
    }
    void release(const Screen& s) {
        watch(false);
        reported=false;
        if(!claim.binding.entry || !claim.current(s)) { claim={}; pending=false; return; }
        const auto result=native.update(claim.binding,false);
        if(result==Native::Missing || result==Native::Fault) {
            if(!pending) log("GBWHome15: restore pending");
            pending=true;
            return;
        }
        if(result!=Native::Replaced) report("released");
        claim={};
        pending=false;
    }
    void run(bool stopping=false) {
        Screen s{};
        if(!screen(s)) {
            watch(false);
            return;
        }
        if(stopping || failed || pending || !owns(s) ||
           (claim.token && (s.overlay_token!=claim.token || !claim.current(s)))) {
            release(s);
            return;
        }
        if(!claim.token) {
            // A temporary handoff token, stale overlay or a different app
            // cannot take over a desktop. Only the registered tile qualifies.
            Grid g{};
            if(!snapshot(g)) return;
            bool found=false;
            for(unsigned i=0;i<g.count;++i)
                if(g.tiles[i].app_id==s.overlay_token && g.tiles[i].enabled) found=true;
            if(!found) return;
            claim={s.home_fill_generation,s.home_clear_generation,s.overlay_token,{}};
        }
        // Block only the desktop MenuOption while the UI processes the change.
        // Never drain Select events belonging to a different watcher.
        watch(true);
        const bool held=claim.binding.entry!=0;
        const auto result=native.update(claim.binding,true);
        if(result==Native::Changed) report(held?"reapplied":"hidden");
        if(result==Native::Missing && !reported) {
            reported=true;
            report("binding unavailable");
        }
        if(result==Native::Replaced) {watch(false);claim={};}
        if(result==Native::Fault) {
            failed=true;
            log("GBWHome15: binding fault, suspending");
            release(s);
        }
    }
};

Session session{};
vise_handle_t handle{};
bool ready{},warned{};
double retry{};
bool connect() {
    using Get=int(VISE_CALL*)(void*,uint32_t);
    auto core=GetModuleHandleW(L"vise_core.dll");
    auto get=core?std::bit_cast<Get>(GetProcAddress(core,"vise_core_get_gameui_api")):nullptr;
    auto& ui=session.ui;
    vise_target_image_info_v1 image{};
    image.size=sizeof image;
    if(!get || !get(&ui,sizeof ui) || ui.version!=VISE_GAMEUI_API_VERSION ||
       ui.size<offsetof(UI,phone_select_watch)+sizeof(ui.phone_select_watch) ||
       !ui.ctx || !ui.phone_screen_state || !ui.phone_grid_snapshot || !ui.phone_call_state ||
       !ui.phone_select_watch || session.host->target_image(session.host->ctx,&image)!=VISE_OK ||
       !session.native.bind(image)) return false;
    Screen s{};
    return session.screen(s);
}
void VISE_CALL tick(void*,double dt) {
    if(!ready) {
        retry-=dt;
        if(retry>0) return;
        if(!connect()) {
            if(!warned) session.log("GBWHome15: waiting for supported Home bridge");
            warned=true;
            retry=2;
            return;
        }
        session.log("GBWHome15: ready phone_screen_state+grid UiHomeScreenApp");
        ready=true;
    }
    session.run();
}
}

VISE_PLUGIN_ENTRY(const vise_host_api_v1* host,vise_plugin_info_v1* info) {
    using namespace gbwHome;
    if(!vise_host_compatible(host) || !info || !host->log || !host->register_tick ||
       !host->unregister_tick || !host->target_image || !host->is_menu_open ||
       !host->invoke_native || !host->query_capability) return VISE_ERR_ABI_MISMATCH;
    if(handle.id) return VISE_ERR_ALREADY_REGISTERED;
    *info={sizeof(*info),VISE_ABI_MAJOR,VISE_ABI_MINOR,view("GBWHome15"),view("15.0"),view("Grand Bird Watch")};
    session={};
    session.host=host;
    retry=0;
    ready=warned=false;
    return host->register_tick(host->ctx,tick,nullptr,&handle);
}
VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1* host) {
    using namespace gbwHome;
    if(!handle.id) return;
    host->unregister_tick(host->ctx,handle);
    if(ready) session.run(true);
    handle={};
    ready=false;
    session={};
}
