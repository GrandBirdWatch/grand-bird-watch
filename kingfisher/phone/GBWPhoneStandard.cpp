// Standard controller sends a page event on changes and a heartbeat while
// the phone page is selected. Reuse all original control / status callbacks
// and the same two Luau channels. No changes to the native Tequila provider.
#include <vise.h>
#undef VISE_PLUGIN_ENTRY
#undef VISE_PLUGIN_SHUTDOWN
#define VISE_PLUGIN_ENTRY static vise_status_t VISE_CALL initControls
#define VISE_PLUGIN_SHUTDOWN static void VISE_CALL shutdownControls
#include "GBWPhoneStandardRows.h"
#undef VISE_PLUGIN_ENTRY
#undef VISE_PLUGIN_SHUTDOWN

namespace {
using namespace gbwPhone;
constexpr char tab[]="gbw:bird_phone_tab_9";
vise_handle_t subscription{};
vise_host_api_v1 adapted{};
vise_tick_fn originalTick{};
decltype(adapted.register_tick) registerTick{};
double keepVisible{};
const Menu* requestedPage{};
Row previous{};
bool visible{};

void syncPage(const Menu* menu) {
    if(!menu || menu!=panel.owner) {previous=0;return;}
    if(menu->size<offsetof(Menu,set_visible)+sizeof(menu->set_visible) || !menu->set_visible) {
        panel.detach(menu);
        previous=0;
        return;
    }
    // A replacement provider may allocate the same handles starting at 1.
    // A heartbeat from the previous provider cannot select its phone page.
    const bool show=requestedPage==menu && keepVisible>0 && menu->is_menu_open();
    if(!show) requestedPage=nullptr;
    if(previous==panel.distance && show==visible) return;
    for(auto row:{panel.distance,panel.candidates,panel.extra,panel.status}) {
        if(menu->set_visible(row,show)!=VISE_OK) {
            previous=0;
            next=0;
            return;
        }
    }
    visible=show;
    previous=panel.distance;
}
void VISE_CALL onPage(void*,vise_str_view_t,vise_str_view_t payload) {
    if(!payload.data) return;
    if(payload.len==4 && !std::memcmp(payload.data,"true",4)) keepVisible=1.5;
    else if(payload.len==5 && !std::memcmp(payload.data,"false",5)) keepVisible=0;
    else return;
    Access access;
    requestedPage=keepVisible>0?access.menu:nullptr;
    syncPage(access.menu);
}
void VISE_CALL groupedTick(void* user,double dt) {
    keepVisible-=dt;
    const auto* provider=panel.owner;
    originalTick(user,dt);
    if(panel.owner!=provider) previous=0;
    Access access;
    if(!access.menu) requestedPage=nullptr;
    syncPage(access.menu);
}
vise_status_t VISE_CALL bindTick(void* ctx,vise_tick_fn fn,void* user,vise_handle_t* out) {
    originalTick=fn;
    return registerTick(ctx,groupedTick,user,out);
}
}
extern "C" VISE_PLUGIN_EXPORT vise_status_t VISE_CALL vise_plugin_init(
        const vise_host_api_v1* host,vise_plugin_info_v1* info) {
    if(!vise_host_compatible(host) || !info || !host->register_tick ||
        !host->subscribe_event || !host->unsubscribe_event) return VISE_ERR_ABI_MISMATCH;
    if(host->subscribe_event(host->ctx,gbwPhone::view(tab),onPage,nullptr,&subscription)!=VISE_OK)
        return VISE_ERR_UNAVAILABLE;
    previous=0;
    keepVisible=0;
    requestedPage=nullptr;
    adapted=*host;
    registerTick=host->register_tick;
    adapted.register_tick=bindTick;
    auto result=initControls(&adapted,info);
    if(result!=VISE_OK) host->unsubscribe_event(host->ctx,subscription);
    return result;
}
extern "C" VISE_PLUGIN_EXPORT void VISE_CALL vise_plugin_shutdown(const vise_host_api_v1* host) {
    host->unsubscribe_event(host->ctx,subscription);
    shutdownControls(host);
    subscription={};
    adapted={};
    originalTick=nullptr;
    registerTick=nullptr;
}
