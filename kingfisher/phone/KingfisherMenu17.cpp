// The .5 bird controller still updates its flat menu in a script fiber.
// VISE 1.1.0 dispatches regular ticks, then fibers, then deferred events.
// Reconcile only rows the old fiber can expose, after both providers finish.
// No hooks, memory edits, input, new controls or replacement menu.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <vise.h>
#include <bit>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <cstdint>
#include "menu_abi.inc"

namespace gbw17 {
using Menu=vise_menu_ext_v1;
using Row=vise_menu_ext_handle_t;
constexpr char id[]="kingfisher_debug";
// Unchanged layout, visibility rules, API lease and .vise-hot lookup taken
// from the SHA-pinned GBWSections10. No plugin entry points or callbacks.
#include "menu17_pins.inc"

const vise_host_api_v1* api{};
vise_handle_t ticks{},subscription{};
Image birds{},phone{},owner9{},owner10{};
struct Layout {
    const vise_host_api_v1* host;
    vise_handle_t tick;
    Controller data;
};
static_assert(sizeof(Controller)==0x258 && offsetof(Controller,page)==0x240 &&
    offsetof(Controller,active)==0x244 && offsetof(Layout,data)==16);
struct Signature {
    const Menu* menu{};
    Row page{};
    unsigned bird{},phoneGen{},version{},groupGen{};
    bool operator==(const Signature&) const=default;
} active;
constexpr char topic[]="gbw:menu_after_fibers_17";
vise_str_view_t view(const char* s){return {s,std::strlen(s)};}
void log(const char* s){api->log(api->ctx,VISE_LOG_INFO,view(s));}

// Validate the real owner of all 56 bird rows plus the corresponding
// phone generation. A retained but stopped module must never regain control.
bool lookup(const Menu* m,Panels& s,Controller& c,Signature& sig) {
    const auto b=birds.get(L"Kingfisher",0x1D88A0DD,0x55E000,0x511AB0);
    const auto p=phone.get(L"GBWPhone8",0x2B652A07,0xC000,0x4110);
    if(!b || !p || !read(b,0x54FDE0,s.b) || !read(b,0x550310,s.map) ||
       !read(p,0x8088,s.p) || !s.valid(m)) return false;
    const bool legacy=s.legacyLayout();
    auto& owner=legacy?owner9:owner10;
    // Linker maps of the exact bcc52a59 and 1f6a800b releases.
    const auto module=legacy ? owner.get(L"GBWSections9",0x98B51EE8,0xC000,0x44F0)
                             : owner.get(L"GBWSections10",0x19C3ECDF,0xD000,0x55A0);
    Layout layout{};
    if(!module || !read(module,legacy?0x8040:0x9040,layout) || !layout.host || !layout.tick.id)
        return false;
    c=layout.data;
    if(!c.active || c.page>=Page::None || !c.saved.valid(m) || c.saved.b.page!=s.b.page ||
       !c.saved.samePhone(s) || c.generation!=birds.gen || c.phoneGeneration!=phone.gen)
        return false;
    Row previous=s.p.status;
    for(auto row:c.rows) {
        if(row<=previous) return false;
        previous=row;
    }
    sig={m,s.b.page,birds.gen,phone.gen,legacy?9u:10u,owner.gen};
    return true;
}

double idle{},retry{};
bool requested{},wasOpen{},confirmed{},delayed{},previousOpen{};
void withdraw() {
    if(active.page) log("KingfisherMenu17: released, awaiting verified group");
    active={};birds=phone=owner9=owner10=Image{};
    confirmed=wasOpen=false;
    retry=.20;
}
void VISE_CALL finish(void*,vise_str_view_t name,vise_str_view_t payload) {
    if(!api || !requested || name.len!=sizeof(topic)-1 || !name.data ||
       std::memcmp(name.data,topic,sizeof(topic)-1) || !payload.data ||
       payload.len!=1 || payload.data[0]!='1') return;
    requested=false;
    Access access;
    const auto* m=access.m;
    Panels s{}; Controller c{}; Signature sig{};
    if(!m || !lookup(m,s,c,sig)) {withdraw();return;}
    if(sig!=active) {
        active=sig;
        wasOpen=confirmed=false;
        char line[192];
        std::snprintf(line,sizeof line,
            "KingfisherMenu17: ready page=%llu bird=%u phone=%u layout=%u owner=%u phase=after-fibers",
            (unsigned long long)sig.page,sig.bird,sig.phoneGen,sig.version,sig.groupGen);
        log(line);
    }
    if(!m->is_menu_open()) {wasOpen=false;return;}
    // Only hide items which the controller can reveal. The current grouping
    // owner alone can show rows, set the active page, or change navigation.
    auto filter=[&](unsigned i) {
        return !s.normal(i) || visible(c.page,i,s) || m->set_visible(s.row(i),0)==VISE_OK;
    };
    for(unsigned i=50;i<=54;++i) if(!filter(i)) {withdraw();return;}
    if(!wasOpen || c.saved.b.kind!=s.b.kind || c.saved.b.held!=s.b.held) {
        for(unsigned i=2;i<=18;++i) if(!filter(i)) {withdraw();return;}
        if(!filter(40)) {withdraw();return;}
    }
    if((!wasOpen || c.saved.b.display!=s.b.display) && !filter(20+s.b.display)) {
        withdraw();return;
    }
    wasOpen=true;
    delayed=false;
    if(!confirmed) {
        confirmed=true;
        log("KingfisherMenu17: menu open, group visibility reconciled");
    }
}

void VISE_CALL tick(void*,double dt) {
    // In the pinned host each deferred batch must have drained before the
    // next tick. A dropped delivery must never leave the guard stuck.
    if(requested) {
        requested=false;
        if(!delayed) log("KingfisherMenu17: missed visibility event, retrying");
        delayed=true;
    }
    int32_t open{};
    if(api->is_menu_open(api->ctx,&open)!=VISE_OK) {withdraw();return;}
    const bool changed=previousOpen!=(open!=0);
    previousOpen=open!=0;
    if(!changed && retry>0 && (retry-=dt)>0) return;
    retry=0;
    if(!open) {
        wasOpen=false;
        idle-=dt;
        if(!changed && idle>0) return;
        idle=1;
    } else idle=0;
    // Do not starve the shared queue. One tiny event per open menu frame.
    // The owner and the exact row ids are checked on delivery, never cached
    // across a generation change or held over a menu unload.
    requested=true;
    if(api->emit_event(api->ctx,view(topic),view("1"),VISE_EVENT_EMIT_DEFERRED)!=VISE_OK) {
        requested=false;
        if(!delayed) log("KingfisherMenu17: deferred event busy");
        delayed=true;
    }
}
}
VISE_PLUGIN_ENTRY(const vise_host_api_v1* host,vise_plugin_info_v1* info) {
    using namespace gbw17;
    if(!info || !vise_host_compatible(host) || !host->log || !host->register_tick ||
       !host->unregister_tick || !host->subscribe_event || !host->unsubscribe_event ||
       !host->emit_event || !host->is_menu_open) return VISE_ERR_ABI_MISMATCH;
    *info={sizeof(*info),VISE_ABI_MAJOR,VISE_ABI_MINOR,view("KingfisherMenu17"),view("17.0"),view("Grand Bird Watch")};
    api=host;
    active={};idle=retry=0;requested=wasOpen=confirmed=delayed=previousOpen=false;
    auto status=host->subscribe_event(host->ctx,view(topic),finish,nullptr,&subscription);
    if(status!=VISE_OK) {api=nullptr;return status;}
    status=host->register_tick(host->ctx,tick,nullptr,&ticks);
    if(status!=VISE_OK) {
        host->unsubscribe_event(host->ctx,subscription);
        subscription={};api=nullptr;
    }
    return status;
}
VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1* host) {
    using namespace gbw17;
    requested=false;
    if(ticks.id) host->unregister_tick(host->ctx,ticks);
    if(subscription.id) host->unsubscribe_event(host->ctx,subscription);
    ticks=subscription={};api=nullptr;
    active={};birds=phone=owner9=owner10=Image{};
}
