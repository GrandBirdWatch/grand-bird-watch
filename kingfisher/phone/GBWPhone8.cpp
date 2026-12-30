// The existing Kingfisher controller owns the page. Only this extension's
// four rows are ours, including when the controller changes generation.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <vise.h>
#include <atomic>
#include <bit>
#include <charconv>
#include <initializer_list>
#include <cstdio>
#include <cstring>
#include "menu_abi.inc"

namespace gbwPhone {
using Menu=vise_menu_ext_v1;
using Row=vise_menu_ext_handle_t;
constexpr char page[]="kingfisher_debug";
constexpr char channel[]="gbw:bird_menu_8";
constexpr char feedback[]="gbw:bird_status_8";
std::atomic<int> radius{250}, nearby{0}, overlay{0};
const vise_host_api_v1* api{};
vise_handle_t tickHandle{}, statusHandle{};
unsigned latest{};
double next{}, announce{}, silence{};
int sent=-1;
vise_str_view_t view(const char* s) { return {s,std::strlen(s)}; }

void VISE_CALL change(void* data,int32_t value) {
    auto& target=*static_cast<std::atomic<int>*>(data);
    if(&target==&radius) {
        if(value>=25 && value<=500 && value%25==0) target.store(value);
    } else target.store(value!=0);
}
void VISE_CALL receive(void*,vise_str_view_t,vise_str_view_t text) {
    unsigned n{};
    if(!text.data || !text.len || text.len>8) return;
    auto r=std::from_chars(text.data,text.data+text.len,n);
    if(r.ec!=std::errc{} || r.ptr!=text.data+text.len || n>=2000000) return;
    if(silence>3) api->log(api->ctx,VISE_LOG_INFO,view("GBWPhone8: phone status received"));
    latest=n;
    silence=0;
}
struct Panel {
    const Menu* owner{};
    Row distance{}, candidates{}, extra{}, status{};
    void detach(const Menu* m) {
        if(m && m==owner) {
            for(auto row : {status,extra,candidates,distance}) if(row) m->unregister_item(row);
        }
        *this={};
    }
    bool update(const Menu* m) {
        if(m!=owner) detach(m);
        if(!m || m->size<offsetof(Menu,set_info_text)+sizeof(m->set_info_text)
           || m->abi_major!=VISE_MENU_EXT_ABI_MAJOR || !m->register_int || !m->register_toggle ||
           !m->register_info || !m->set_info_text || !m->unregister_item || !m->is_menu_open) return false;
        char text[112];
        if(silence>3) std::snprintf(text,sizeof text,"等待手机服务");
        else std::snprintf(text,sizeof text,"范围内 %u 只   鸣声 %u 种   GBW %s",latest%10000,
                           latest/10000%100,latest>=1000000?"已连接":"未连接");
        if(owner && m->set_info_text(status,text)==VISE_OK) return true;
        detach(m);
        owner=m;
        if(m->register_int(page,"听声搜索半径（米）","同时限制听声和附近候选。每次调整 25 米。",
                radius.load(),25,500,25,change,&radius,&distance)!=VISE_OK ||
           m->register_toggle(page,"附近候选","仅调试。查看范围内的活鸟，不计作已听到。",
                nearby.load(),change,&nearby,&candidates)!=VISE_OK ||
           m->register_toggle(page,"额外显示","仅调试。在手机位置绘制备用画面。",
                overlay.load(),change,&overlay,&extra)!=VISE_OK ||
           m->register_info(page,"听声状态",text,&status)!=VISE_OK) {
            detach(m);
            return false;
        }
        api->log(api->ctx,VISE_LOG_INFO,view("GBWPhone8: 4 rows attached to kingfisher_debug"));
        return true;
    }
} panel;

struct Access {
    HMODULE dll{};
    const Menu* menu{};
    Access() {
        if(!GetModuleHandleExW(0,L"vise-menu.asi",&dll)) return;
        using Get=const Menu*(VISE_CALL*)();
        auto proc=GetProcAddress(dll,"vise_menu_get_ext_v1");
        if(proc) menu=std::bit_cast<Get>(proc)();
    }
    ~Access() { if(dll) FreeLibrary(dll); }
};
void VISE_CALL tick(void*,double dt) {
    next-=dt;
    announce-=dt;
    silence+=dt;
    Access access;
    if(next<=0 || (panel.owner && access.menu!=panel.owner)) {
        panel.update(access.menu);
        next=.5;
    }
    const bool busy=panel.owner && panel.owner->is_menu_open();
    int packed=radius.load();
    if(panel.owner) packed+=nearby.load()*1024 + overlay.load()*2048 + (busy?4096:0);
    if(packed!=sent || announce<=0) {
        char data[32];
        std::snprintf(data,sizeof data,"%d",packed);
        if(api->emit_event(api->ctx,view(channel),view(data),0)==VISE_OK) {
            sent=packed;
            announce=.75;
        }
    }
}
}
VISE_PLUGIN_ENTRY(const vise_host_api_v1* host,vise_plugin_info_v1* info) {
    using namespace gbwPhone;
    if(!vise_host_compatible(host) || !info || !host->register_tick || !host->unregister_tick
       || !host->emit_event || !host->subscribe_event || !host->unsubscribe_event || !host->log)
        return VISE_ERR_ABI_MISMATCH;
    *info={sizeof(*info),VISE_ABI_MAJOR,VISE_ABI_MINOR,view("GBWPhone8"),view("8.0"),view("Grand Bird Watch")};
    api=host;
    radius=250;
    nearby=overlay=0;
    latest=0;
    silence=4;
    next=announce=0;
    sent=-1;
    if(host->subscribe_event(host->ctx,view(feedback),receive,nullptr,&statusHandle)!=VISE_OK)
        return VISE_ERR_UNAVAILABLE;
    auto result=host->register_tick(host->ctx,tick,nullptr,&tickHandle);
    if(result!=VISE_OK) host->unsubscribe_event(host->ctx,statusHandle);
    return result;
}
VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1* host) {
    using namespace gbwPhone;
    host->unregister_tick(host->ctx,tickHandle);
    host->unsubscribe_event(host->ctx,statusHandle);
    Access access;
    panel.detach(access.menu);
    tickHandle=statusHandle={};
    api=nullptr;
}
