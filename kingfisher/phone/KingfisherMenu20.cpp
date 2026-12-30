// One VISE page, four top-level choices. The installed Sections provider
// stays on Home, so the .5 fiber/Sections/Menu17 cannot write the controls
// of the active view. Never register a second submenu or replace its owner.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <vise.h>
#include <atomic>
#include <bit>
#include <charconv>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <cstdint>
#include <iterator>
#include "menu_abi.inc"
#include "StandardText.h"
#include "MenuText20.h"
#include "GlyphCompat20.h"

namespace gbw20 {
namespace t=gbwmenu;
#include "menu20_pins.inc"
constexpr char statusTopic[]="gbw:bird_status_8";
constexpr uint64_t currentLanguage=0x397CA033246E825AULL;
vise_handle_t statusSubscription{};
bool requested{},lastOpen{},fontDirty{};
double silence=4,poll{},retry{};
unsigned latest{},language=13,revision{};

enum class View : unsigned {Home, Birds, Map, Phone, Maintenance, Find, Behaviour, Clips, State};
constexpr const char* names[]={"home","birds","map","phone","maintenance","find","behaviour","clips","species"};
constexpr unsigned homeBack=69,birdBack=70,capacity=71;
constexpr unsigned variants[]={2,3,2,1,1,1,6,7,6,6,19,6,5,5,5,2,4};
constexpr const char* numbers[]={"1","2","3","4","5","6","7","8","9","10","11","12","13","14","15","16","17","18","19"};
constexpr const char* originalHints[]{
#include "locale18_original.inc"
};
struct Binding {unsigned row,offset; unsigned char prefix[16];};
constexpr Binding controls[]{
#include "menu20_inputs.inc"
};
const Binding* binding(unsigned n) {
    if(n>=20 && n<=36) n=20;
    for(const auto& item:controls) if(item.row==n) return &item;
    return nullptr;
}
struct Hold {
    HMODULE module{};
    explicit Hold(const Image& image) {if(image.path[0]) GetModuleHandleExW(0,image.path,&module);}
    ~Hold(){if(module) FreeLibrary(module);}
};
bool compatible(HMODULE bird) {
    for(auto& b:controls) {
        unsigned char code[16]{};
        if(!read(bird,b.offset,code) || std::memcmp(code,b.prefix,sizeof code)) return false;
    }
    return true;
}
bool listed(unsigned n){return n==1 || (n>=19&&n<=36) || n==40 || n==41 || n==50;}
bool toggle(unsigned n){return n==49||n==52;}
bool infoRow(unsigned n){return n==39||(n>=44&&n<=48)||n==53||n==54||n==60;}
bool existing(unsigned n){return n>=55&&n<=59;}
unsigned maxOptions(unsigned n) {
    if(n>=20&&n<=36) return variants[n-20];
    return n==1?4:n==19?17:n==40?5:n==50?4:2;
}
const t::Word* options(unsigned n) {
    return n==1?t::species:n==19?t::clips:n==40?t::views:n==41?t::modes:n==50?t::zooms:nullptr;
}
bool value(HMODULE bird,unsigned n,unsigned& v) {
    if(n==41||n==52) {
        uint8_t bit{};
        if(!read(bird,n==41?0x5503d4:0x550388,bit)) return false;
        v=bit;
    } else {
        const unsigned offset=n==1?0x550314:n==19?0x5503dc:n==40?0x5503d8:n==49?0x550310:
                              n==50?0x550380:0x550390+4*(n-20);
        if(!read(bird,offset,v)) return false;
    }
    return v<maxOptions(n);
}
bool visibleOn(View v,unsigned n,const Panels& s) {
    if(n==homeBack) return v>=View::Birds && v<=View::Maintenance;
    if(n==birdBack) return v>=View::Find;
    if(n>=61) return n<=64?v==View::Home:v==View::Birds;
    if(n==1) return v==View::Birds || v==View::Map || v>=View::Find;
    if(!s.normal(n)) return false;
    switch(v) {
    case View::Map:return n>=49&&n<=53;
    case View::Phone:return n>=57;
    case View::Maintenance:return n==55||n==56;
    case View::Find:return n==42||n==43||n==44||n==47||n==46;
    case View::Behaviour:return (n>=2&&n<=18)||n==38||n==39||n==46;
    case View::Clips:return n==19||(n>=20&&n<=36&&variants[n-20]>1)||(n>=37&&n<=41);
    case View::State:return n==45||n==48||n==54;
    default:return false;
    }
}
const char* title(unsigned n,unsigned l) {
    constexpr const t::Word* nav[]={&t::pages[0],&t::pages[5],&t::pages[1],&t::maintenance,
        &t::pages[2],&t::pages[3],&t::pages[4],&t::speciesState,&t::pages[7],&t::pages[8]};
    return gbwglyph::safe((n>=61?*nav[n-61]:t::label(n))[l],l);
}
const char* hint(unsigned n,unsigned l) {
    // A blank description inherits the .5 page's fixed Chinese introduction.
    // Supply explicit native text even for read-only values and Back.
    const char* s{};
    if(n>=61) {
        constexpr unsigned destinations[]={0,5,1,6,2,3,4,6,7,8};
        s=n==64?t::label(55)[l]:t::linkHint(destinations[n-61],l);
    } else s=l==12?originalHints[n]:t::hint(n,l);
    return s&&*s?gbwglyph::safe(s,l):title(n,l);
}

// The callback cookie contains no pointers to another plugin or generation.
// Consume on the script thread only after revalidating the page and the
// exact .5 image. Each input must refer to the page that exposed it.
std::atomic<uint64_t> pending{};
void VISE_CALL change(void* cookie,int32_t v) {
    const uint64_t key=reinterpret_cast<uintptr_t>(cookie);
    if(unsigned(v)<=255) pending.store((key<<8)|unsigned(v));
}
void VISE_CALL button(void* cookie){change(cookie,0);}
struct MenuState {
    Row rows[capacity]{};
    bool shown[capacity]{},opened{};
    View page=View::Home;
    unsigned token{},locale{},game{};
    void remove(const Menu* m) {
        for(unsigned i=1;i<capacity;++i) if(rows[i]&&!existing(i)&&m) m->unregister_item(rows[i]);
        *this={};
    }
    bool add(const Menu* m,HMODULE bird,const Panels& s,unsigned n) {
        if(existing(n)) {rows[n]=s.row(n);return true;}
        const auto text=title(n,locale),desc=hint(n,locale);
        auto user=reinterpret_cast<void*>((uintptr_t(token)<<8)|n);
        auto out=&rows[n];
        unsigned index{};
        if(listed(n)) {
            const char* words[19]{};
            auto opts=options(n);
            if(!value(bird,n,index)) return false;
            for(unsigned i=0;i<maxOptions(n);++i)
                words[i]=opts?gbwglyph::safe(opts[i][locale],locale):numbers[i];
            if(m->register_list(id,text,desc,words,maxOptions(n),int(index),change,user,out)!=VISE_OK) return false;
        } else if(toggle(n)) {
            if(!value(bird,n,index)||m->register_toggle(id,text,desc,int(index),change,user,out)!=VISE_OK) return false;
        } else if(infoRow(n)) {
            if(m->register_info(id,text,gbwglyph::safe(t::wait[locale],locale),out)!=VISE_OK ||
               m->set_description(*out,desc)!=VISE_OK) return false;
        } else if(m->register_action(id,text,desc,button,user,out)!=VISE_OK) return false;
        return *out && m->set_visible(*out,0)==VISE_OK;
    }
    bool apply(const Menu* m,const Panels& s,bool force) {
        for(unsigned n=1;n<capacity;++n) {
            const bool show=visibleOn(page,n,s);
            if(force || shown[n]!=show || (show&&existing(n))) {
                if(m->set_visible(rows[n],show)!=VISE_OK) return false;
                shown[n]=show;
            }
        }
        return true;
    }
} menu;
void writeInfo(const Menu* m,unsigned n,const char* text,unsigned l) {
    if(menu.shown[n]) m->set_info_text(menu.rows[n],gbwglyph::safe(text,l));
}
#include "menu20_status.inc"
void displayInfo(const Menu* m,const Panels& s,HMODULE bird) {
    Page original=Page::None;
    switch(menu.page) {
    case View::Map:original=Page::Map;break;
    case View::Phone:original=Page::Phone;break;
    case View::State:original=Page::Service;break;
    case View::Find:original=Page::Find;break;
    case View::Behaviour:original=Page::Behaviour;break;
    case View::Clips:original=Page::Clips;break;
    default:return;
    }
    info(m,s,original,bird,menu.locale);
}
bool dispatch(const Menu* m,HMODULE bird,const Panels& s,uint64_t event) {
    unsigned n=(event>>8)&255,v=event&255;
    if(!n||n>=capacity||(event>>16)!=menu.token||!menu.shown[n]||
       !visibleOn(menu.page,n,s)||existing(n)) return true;
    if(n>=61) {
        menu.page=n==homeBack?View::Home:n==birdBack?View::Birds:View(n-60);
        char msg[100];
        std::snprintf(msg,sizeof msg,"KingfisherMenu20: view=%s page=%llu",names[unsigned(menu.page)],
                       (unsigned long long)active.page);
        log(msg);
        return true;
    }
    auto cb=binding(n);
    if(!cb) return false;
    auto base=reinterpret_cast<uintptr_t>(bird);
    if(listed(n)||toggle(n)) {
        if(v>=maxOptions(n)) return true;
        auto set=toggle(n)?m->set_toggle_state:m->set_list_index;
        if(set(s.row(n),int(v))!=VISE_OK) return false;
        auto slot=n>=20&&n<=36?reinterpret_cast<void*>(base+0x550390+4*(n-20)):nullptr;
        reinterpret_cast<vise_menu_int_fn>(base+cb->offset)(slot,int(v));
    } else {
        reinterpret_cast<vise_menu_action_fn>(base+cb->offset)(nullptr);
    }
    return true;
}
void retire(const Menu* m) {
    if(active.page) log("KingfisherMenu20: released");
    if(m&&active.menu==m&&active.page) {
        Panels s{};Controller c{};Signature sig{};
        if(lookup(m,s,c,sig)&&sig==active) {
            for(unsigned i=55;i<60;++i) {
                m->set_visible(s.row(i),visible(c.page,i,s));
                m->set_label(s.row(i),t::label(i)[menu.game]);
                m->set_description(s.row(i),menu.game==12?originalHints[i]:t::hint(i,menu.game));
            }
            for(unsigned i=0;i<count;++i) m->set_visible(c.rows[i],links[i].from==c.page);
        }
    }
    menu.remove(active.menu==m?m:nullptr);
    pending=0;active={};birds=phone=owner9=owner10=Image{};
}
bool install(const Menu* m,HMODULE bird,const Panels& s,const Controller& c,const Signature& sig) {
    if(!compatible(bird)) return false;
    MenuState next{};
    if(!++revision) ++revision;
    next.token=revision;next.locale=gbwglyph::language(language);next.game=language;
    if(sig==active) {next.page=menu.page;next.opened=menu.opened;}
    // Register hidden first. Keep the old page operational if any list or
    // action fails to register. Change row order once, never while scrolling.
    constexpr unsigned order[]={61,62,63,64,1,65,66,67,68,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,
        41,40,19,20,21,22,23,24,25,26,27,28,29,30,31,32,33,34,35,36,37,38,39,
        42,43,44,47,46,45,48,54,49,50,52,51,53,55,56,57,58,59,60,homeBack,birdBack};
    static_assert(std::size(order)==capacity-1);
    for(auto n:order) if(!next.add(m,bird,s,n)){next.remove(m);return false;}
    if(m->set_visible(c.rows[0],0)!=VISE_OK || m->set_visible(c.rows[1],0)!=VISE_OK ||
       !next.apply(m,s,true)) {
        next.remove(m);
        if(active==sig) menu.apply(m,s,true);
        else for(unsigned i:{0u,1u})m->set_visible(c.rows[i],1);
        return false;
    }
    menu.remove(m);pending=0;menu=next;active=sig;fontDirty=false;
    char line[230];
    std::snprintf(line,sizeof line,
        "KingfisherMenu20: ready page=%llu bird=%u phone=%u layout=%u owner=%u lang=%u text=%u roots=4 rows=60",
        (unsigned long long)sig.page,sig.bird,sig.phoneGen,sig.version,sig.groupGen,language,menu.locale);
    log(line);return true;
}
void VISE_CALL finish(void*,vise_str_view_t name,vise_str_view_t payload) {
    if(!api||!requested||!name.data||name.len!=sizeof(topic)-1||std::memcmp(name.data,topic,name.len)||
       !payload.data||payload.len!=1||payload.data[0]!='1') return;
    requested=false;
    Access access;
    auto m=access.m;
    Panels s{};Controller c{};Signature sig{};
    if(!m||!m->register_list||!m->register_toggle||!m->register_info||!m->set_label||!m->set_description||
       !m->set_list_index||!m->set_toggle_state||!m->set_info_text||!lookup(m,s,c,sig)||c.page!=Page::Home) {
        retire(m);retry=.2;return;
    }
    Hold bird(birds);
    if(!bird.module){retire(m);return;}
    if(active.page && sig!=active) {
        log("KingfisherMenu20: released");
        menu.remove(m==active.menu?m:nullptr);
        pending=0;active={};
    }
    const bool open=m->is_menu_open()!=0;
    const bool changed=open!=menu.opened;
    if(active.page && open && menu.opened) {
        if(!dispatch(m,bird.module,s,pending.exchange(0))){retire(m);return;}
    } else pending=0;
    if(!open) menu.page=View::Home;
    if((active!=sig||fontDirty||menu.game!=language)&&retry<=0) {
        if(!install(m,bird.module,s,c,sig)) {
            retry=.5;
            if(!active.page) return;
        }
    }
    // Keep the two old links hidden after the group provider refreshes.
    // Phone and maintenance actions keep their original callbacks and ids.
    if(m->set_visible(c.rows[0],0)!=VISE_OK||m->set_visible(c.rows[1],0)!=VISE_OK||
       !menu.apply(m,s,changed)){retire(m);return;}
    if(open) {
        if(changed)log("KingfisherMenu20: open, four sections active");
        for(unsigned n=55;n<60;++n) if(menu.shown[n]) {
            m->set_label(s.row(n),title(n,menu.locale));
            m->set_description(s.row(n),hint(n,menu.locale));
        }
        displayInfo(m,s,bird.module);
    }
    menu.opened=open;
}
void VISE_CALL tick(void*,double dt) {
    requested=false;
    int32_t open{};
    if(api->is_menu_open(api->ctx,&open)!=VISE_OK)return;
    const bool changed=lastOpen!=(open!=0);lastOpen=open!=0;
    silence+=dt;poll-=dt;retry-=dt;
    if(changed) retry=0;
    if(changed||poll<=0) {
        poll=open?.5:1.;
        fontDirty=gbwglyph::refresh()||fontDirty;
        vise_native_ctx_v1 ctx{};ctx.size=sizeof ctx;
        if(api->invoke_native(api->ctx,currentLanguage,&ctx)==VISE_OK&&ctx.return_count) {
            const auto next=gbwlang::index(uint32_t(ctx.returns[0]));
            if(next<13)language=next;
            else if(language>=13)language=0;
        }
    } else if(!open)return;
    if(language>=13||(!active.page&&retry>0))return;
    requested=true;
    if(api->emit_event(api->ctx,view(topic),view("1"),VISE_EVENT_EMIT_DEFERRED)!=VISE_OK)requested=false;
}
}
VISE_PLUGIN_ENTRY(const vise_host_api_v1* host,vise_plugin_info_v1* info) {
    using namespace gbw20;
    if(!info||!vise_host_compatible(host)||!host->log||!host->register_tick||!host->unregister_tick||
       !host->subscribe_event||!host->unsubscribe_event||!host->invoke_native||!host->emit_event||!host->is_menu_open)
        return VISE_ERR_ABI_MISMATCH;
    *info={sizeof(*info),VISE_ABI_MAJOR,VISE_ABI_MINOR,view("KingfisherMenu20"),view("20.0"),view("Grand Bird Watch")};
    api=host;language=13;requested=lastOpen=fontDirty=false;poll=retry=0;silence=4;
    auto rc=host->subscribe_event(host->ctx,view(topic),finish,nullptr,&subscription);
    if(rc==VISE_OK)rc=host->subscribe_event(host->ctx,view(statusTopic),receive,nullptr,&statusSubscription);
    if(rc==VISE_OK)rc=host->register_tick(host->ctx,tick,nullptr,&ticks);
    if(rc!=VISE_OK) {
        if(subscription.id)host->unsubscribe_event(host->ctx,subscription);
        if(statusSubscription.id)host->unsubscribe_event(host->ctx,statusSubscription);
        subscription=statusSubscription={};api=nullptr;
    }
    return rc;
}
VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1* host) {
    using namespace gbw20;
    requested=false;
    if(ticks.id)host->unregister_tick(host->ctx,ticks);
    if(subscription.id)host->unsubscribe_event(host->ctx,subscription);
    if(statusSubscription.id)host->unsubscribe_event(host->ctx,statusSubscription);
    Access access;retire(access.m);
    ticks=subscription=statusSubscription={};api=nullptr;
}
