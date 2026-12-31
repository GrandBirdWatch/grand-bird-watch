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
#include <vise_natives.hpp>
#include "Language18.h"
#include "MenuText18.h"
#include "GlyphCompat20.h"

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
// VISE 0.9.5 runs tick on the script thread. A missing native or an
// unrecognized language during a platform transition keeps the last text.
static unsigned readLanguage(unsigned last) {
    int32_t canInvoke{};
    if(!api->invoke_native || !api->query_capability ||
       api->query_capability(api->ctx,view("natives"),&canInvoke)!=VISE_OK || !canInvoke) return last;
    vise_native_ctx_v1 ctx{};
    ctx.size=sizeof ctx;
    if(api->invoke_native(api->ctx,vise::natives::LOCALIZATION::GET_CURRENT_LANGUAGE,&ctx)!=VISE_OK ||
       !ctx.return_count) return last;
    const auto n=gbwlang::index(static_cast<uint32_t>(ctx.returns[0]));
    return n<13?n:last;
}
struct Panel {
    unsigned language{},gameLanguage{};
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
        // Keep the requested game language independently of the font fallback.
        // A temporarily unavailable native must not make a fallback permanent.
        const unsigned requested=readLanguage(gameLanguage);
#ifdef GBW_TEQUILA_NATIVE
        const bool fontChanged=gbwglyph::refresh();
#else
        const bool fontChanged=gbwglyph::refresh(true);
#endif
        const unsigned l=gbwglyph::language(requested);
        auto label=[l](unsigned n){return gbwglyph::safe(gbwmenu::label(n)[l],l);};
        auto hint=[l](unsigned n){return gbwglyph::safe(gbwmenu::hint(n,l),l);};
        char text[192];
        if(silence>3) std::snprintf(text,sizeof text,"%s",gbwmenu::phoneWait[l]);
        else if(l==12) std::snprintf(text,sizeof text,"范围内 %u 只   鸣声 %u 种   GBW %s",latest%10000,
                           latest/10000%100,latest>=1000000?gbwmenu::online[l]:gbwmenu::offline[l]);
        else std::snprintf(text,sizeof text,"%s %u   %s %u   GBW %s",gbwmenu::birds[l],latest%10000,
                           gbwmenu::calls[l],latest/10000%100,latest>=1000000?gbwmenu::online[l]:gbwmenu::offline[l]);
        if(owner && m->set_info_text(status,gbwglyph::safe(text,l))==VISE_OK) {
            gameLanguage=requested;
            if(language==l && !fontChanged) return true;
            // Preserve handles, visibility and user settings on language changes.
            if(m->size<offsetof(Menu,set_description)+sizeof(m->set_description) ||
               !m->set_label || !m->set_description) return true;
            unsigned n=57;
            for(auto row:{distance,candidates,extra,status}) {
                if(m->set_label(row,label(n))!=VISE_OK || m->set_description(row,hint(n))!=VISE_OK) return false;
                ++n;
            }
            language=l;
            return true;
        }
        detach(m);
        owner=m;
        language=l;
        gameLanguage=requested;
        if(m->register_int(page,label(57),hint(57),
                radius.load(),25,500,25,change,&radius,&distance)!=VISE_OK ||
           m->register_toggle(page,label(58),hint(58),
                nearby.load(),change,&nearby,&candidates)!=VISE_OK ||
           m->register_toggle(page,label(59),hint(59),
                overlay.load(),change,&overlay,&extra)!=VISE_OK ||
           m->register_info(page,label(60),gbwglyph::safe(text,l),&status)!=VISE_OK) {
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
