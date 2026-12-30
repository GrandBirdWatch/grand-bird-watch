// Localize GBW's existing .5 debug menu using only the VISE menu API.
// The old menu registry copies list options and has no set_options call.
// Five localized VISE lists forward to the same GBW-owned callbacks.
// No changes to the game, other plugins' settings, inputs or page handles.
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

namespace gbw18 {
namespace t=gbwmenu;
#include "locale18_pins.inc"

struct List {
    unsigned row,callback,index;
    const t::Word* words;
    unsigned size;
    unsigned char code[16];
};
constexpr List lists[]{
#include "locale18_lists.inc"
};
constexpr const char* originalHints[]{
#include "locale18_original.inc"
};
static_assert(std::size(originalHints)==61 && std::size(lists)==5);
constexpr unsigned size=std::size(lists);
constexpr char statusTopic[]="gbw:bird_status_8";
constexpr uint64_t currentLanguage=0x397CA033246E825AULL;
vise_handle_t statusSubscription{};
bool requested{},lastOpen{},needsRestore{};
double silence=4,poll{},retry{};
unsigned latest{},language=13,revision{};
std::atomic<uint64_t> pending[size]{};
struct Owned {
    Row rows[size]{};
    unsigned token{},locale=13;
    Page page=Page::None;
    unsigned kind{},clip{},map{},held{};
    bool open{},groupBehind{};
    void remove(const Menu* m) {
        for(auto& row:rows) if(row) {
            if(m) m->unregister_item(row);
            row=0;
        }
        token=0;
    }
} owned;

const char* hint(unsigned row,unsigned lang) {
    return lang==12?originalHints[row]:t::hint(row,lang);
}
bool relabel(const Menu* m,const Panels& s,const Controller& c,unsigned l) {
    for(unsigned n=1;n<=60;++n) {
        if(m->set_label(s.row(n),t::label(n)[l])!=VISE_OK ||
           m->set_description(s.row(n),hint(n,l))!=VISE_OK) return false;
    }
    for(unsigned i=0;i<count;++i) {
        if(m->set_label(c.rows[i],l==12?links[i].label:t::link(i)[l])!=VISE_OK ||
           m->set_description(c.rows[i],l==12?links[i].hint:t::linkHint(i,l))!=VISE_OK) return false;
    }
    return true;
}
// No .5 pointers survive a frame. A callback can be queued during a swap.
// Store just the absolute list index, slot and ownership token.
void VISE_CALL change(void* user,int32_t value) {
    auto key=reinterpret_cast<uintptr_t>(user);
    unsigned i=unsigned(key&7),token=unsigned(key>>3);
    if(i>=size || !token || unsigned(value)>=lists[i].size) return;
    pending[i].store((uint64_t(token)<<32)|unsigned(value));
}
bool getIndex(HMODULE bird,const List& choice,unsigned& index) {
    if(choice.row==41) {
        uint8_t bit{};
        if(!read(bird,choice.index,bit)) return false;
        index=bit;
    } else if(!read(bird,choice.index,index)) return false;
    return index<choice.size;
}
bool compatible(HMODULE bird) {
    for(auto& choice:lists) {
        unsigned char code[16]{};
        if(!read(bird,choice.callback,code) || std::memcmp(code,choice.code,sizeof code)) return false;
    }
    return true;
}
bool install(HMODULE bird,const Menu* m,const Panels& s,const Controller& c,const Signature& sig) {
    // Simplified Chinese is the original .5 controller's language. In that
    // locale don't touch any controls, list values, order or descriptions.
    const bool native=language==12;
    if(!native&&!compatible(bird)) return false;
    Owned next{};
    next.locale=language;
    if(!native) {
        if(!++revision) ++revision;
        next.token=revision;
    }
    for(unsigned i=0;!native&&i<size;++i) {
        const auto& choice=lists[i];
        unsigned index{};
        const char* words[17]{};
        for(unsigned w=0;w<choice.size;++w) words[w]=choice.words[w][language];
        auto user=reinterpret_cast<void*>((uintptr_t(next.token)<<3)|i);
        if(!getIndex(bird,choice,index) ||
           m->register_list(id,t::label(choice.row)[language],hint(choice.row,language),words,choice.size,
                            int(index),change,user,&next.rows[i])!=VISE_OK ||
           m->set_visible(next.rows[i],0)!=VISE_OK) {
            next.remove(m);
            return false;
        }
    }
    if((!native||needsRestore) && !relabel(m,s,c,language)) {
        next.remove(m);
        relabel(m,s,c,active==sig?owned.locale:12);
        return false;
    }
    owned.remove(m);
    if(native&&needsRestore)
        for(auto& list:lists) m->set_visible(s.row(list.row),visible(c.page,list.row,s));
    needsRestore=!native;
    owned=next;
    active=sig;
    char line[178];
    std::snprintf(line,sizeof line,"GBWLocale18: ready page=%llu bird=%u phone=%u layout=%u owner=%u lang=%u",
        (unsigned long long)sig.page,sig.bird,sig.phoneGen,sig.version,sig.groupGen,language);
    log(line);
    return true;
}
bool reconcile(HMODULE bird,const Menu* m,const Panels& s,const Controller& c) {
    if(!owned.token) return true;
    const bool dirty=owned.groupBehind||owned.open!=c.open||owned.page!=c.page||owned.kind!=s.b.kind||owned.clip!=s.b.display||
                     owned.map!=s.map||owned.held!=s.b.held;
    for(unsigned i=0;i<size;++i) {
        const auto& choice=lists[i];
        const bool show=visible(c.page,choice.row,s);
        auto request=pending[i].exchange(0);
        unsigned value=unsigned(request);
        if(unsigned(request>>32)==owned.token && show && value<choice.size) {
            if(m->set_list_index(s.row(choice.row),int(value))!=VISE_OK) return false;
            // All five pinned callbacks are pure GBW integer setters.
            auto fn=reinterpret_cast<vise_menu_int_fn>(reinterpret_cast<uintptr_t>(bird)+choice.callback);
            fn(nullptr,int(value));
        }
        if(show&&(dirty||request)) {
            unsigned index{};
            if(!getIndex(bird,choice,index) || m->set_list_index(owned.rows[i],int(index))!=VISE_OK) return false;
        }
        // Sections 9 and 10 refresh map controls on every frame. All other
        // visibility changes come from page or controller state transitions.
        if((dirty||choice.row==50) && m->set_visible(s.row(choice.row),0)!=VISE_OK) return false;
        if(dirty && m->set_visible(owned.rows[i],show)!=VISE_OK) return false;
    }
    owned.page=c.page;owned.kind=s.b.kind;owned.clip=s.b.display;owned.map=s.map;owned.held=s.b.held;
    owned.open=c.open;
    // A fiber may change these after Sections' tick. The owner will then
    // reapply original visibility on the next frame, too.
    owned.groupBehind=c.saved.b.kind!=s.b.kind||c.saved.b.display!=s.b.display||
                      c.saved.map!=s.map||c.saved.b.held!=s.b.held;
    return true;
}

void VISE_CALL receive(void*,vise_str_view_t,vise_str_view_t text) {
    unsigned n{};
    if(!text.data || !text.len || text.len>8) return;
    auto r=std::from_chars(text.data,text.data+text.len,n);
    if(r.ec!=std::errc{} || r.ptr!=text.data+text.len || n>=2000000) return;
    latest=n;
    silence=0;
}
const char* resultText(const char* text,unsigned l) {
    if(!text || !*text) return t::wait[l];
    const std::string_view message(text);
    if(message=="已标记最新发现的野鸟"||message=="已标记最近的野鸟") return t::marked[l];
    if(message=="500 米内未找到该种野鸟") return t::miss[l];
    if(message=="已生成测试鸟") return gbwstd::done[l];
    if(message=="翠鸟正在鸣叫"||message=="正在试听乌鸫警戒声") return t::states[4][l];
    if(message=="等待原生羽色服务"||message=="等待 12 张羽色贴图"||message=="等待四种鸟的模型注册") return t::wait[l];
    const auto translated=gbwstd::feedback(text,l);
    if(std::strcmp(translated,t::unavailable[l])) return translated;
    if(message.find("不可用")!=message.npos||message.find("无法")!=message.npos||
       message.find("unavailable")!=message.npos||message=="No spawn task"||message=="Invalid player position")
        return t::unavailable[l];
    return text; // Preserve unexpected diagnostics without claiming success.
}
void info(const Menu* m,const Panels& s,Page page,HMODULE bird,unsigned l) {
    if(l==12&&(page==Page::Phone||page==Page::Service||page==Page::Clips)) return;
    char line[196]{};
    auto set=[&](unsigned n,const char* text){if(visible(page,n,s)) m->set_info_text(s.row(n),text);};
    unsigned kind=s.b.kind;
    if(page==Page::Phone) {
        if(silence>3) set(60,t::phoneWait[l]);
        else {
            std::snprintf(line,sizeof line,"%s %u   %s %u   GBW %s",t::birds[l],latest%10000,t::calls[l],
                latest/10000%100,(latest>=1000000?t::online:t::offline)[l]);
            set(60,line);
        }
        return;
    }
    if(page==Page::Map) {
        if(kind&&l!=12) set(54,t::periods[kind-1][l]);
        char data[96]{};
        if(s.map && read(bird,0x54fc40,data) && !data[95]) {
            if(auto tail=std::strstr(data," | ")) {
                std::snprintf(line,sizeof line,"%s%s",(data[0]=='W'?t::waypoint:t::player)[l],tail);
                set(53,line);
            } else set(53,!std::strcmp(data,"Off")?t::off[l]:!std::strcmp(data,"No indexed sites")?t::miss[l]:t::unavailable[l]);
        }
        return;
    }
    if(page==Page::Service) {
        uint8_t status[2]{},plumage[133]{};
        // Offsets of discovery.registered, discovery.stopped and Plumage from .5.
        if(read(bird,(kind?0x54f020+0x308*(kind-1):0x54f938)+0x300,status))
            set(48,(status[0]?t::registered:status[1]?t::unavailable:t::wait)[l]);
        if(read(bird,0x5501f8,plumage)) {
            unsigned source{},mask{};
            std::memcpy(&source,plumage,4);std::memcpy(&mask,plumage+12,4);
            auto n=std::popcount((mask>>(3*kind))&7u);
            if(!plumage[6]) set(45,t::unavailable[l]);
            else if((plumage[132] && source!=1)||!plumage[8]) set(45,t::wait[l]);
            else {
                std::snprintf(line,sizeof line,"%s %d/3",(source==1?(n==3?t::loaded:t::states[2]):source==2?t::offline:t::wait)[l],n);
                set(45,line);
            }
        }
        return;
    }
    if(page!=Page::Find && page!=Page::Clips && page!=Page::Behaviour) return;
    // Controller is the first field of .5 ScriptResources. Read only plain snapshots.
    void* script{};
    if(!read(bird,0x5501D8,script)||!script) {
        for(unsigned i:{39u,44u,46u,47u}) set(i,t::wait[l]);
        return;
    }
    if(page!=Page::Clips) {
        const char* description{};
        char text[160]{};
        if(read(script,0,description) && description &&
            uintptr_t(description)>=uintptr_t(bird) && uintptr_t(description)<uintptr_t(bird)+0x55e000-sizeof text &&
            read(description,0,text) && std::memchr(text,0,sizeof text)) set(46,resultText(text,l));
    }
    if(page!=Page::Find) {
        if(l==12) return;
        unsigned state{};
        char details[96]{};
        if(read(script,0x44,state)&&state<std::size(t::states)) {
            const char* status=t::states[state][l];
            if(read(script,0x114,details) && !details[95]) {
                if(std::strstr(details,"地面")) status=gbwstd::lookDown[l];
                else if(std::strstr(details,"超时")) status=gbwstd::timeout[l];
                else if(std::strstr(details,"未就绪")) status=gbwstd::rescan[l];
                else if(std::strstr(details,"已中断")) status=gbwstd::stopped[l];
                else if(std::strstr(details,"已完成")) status=gbwstd::done[l];
                else if(std::strstr(details,"就绪")) status=t::ready[l];
                auto clipName=[&](const auto& options) {
                    for(auto& word:options) {
                        auto name=word[12];
                        if(!std::strncmp(details,name,std::strlen(name))) return word[l];
                    }
                    return static_cast<const char*>(nullptr);
                };
                auto title=clipName(t::actions);
                if(!title) title=clipName(t::clips);
                if(title&&std::strlen(title)+std::strlen(status)<114) {
                    std::snprintf(line,sizeof line,"%s · %s",title,status);
                    status=line;
                }
            }
            set(39,status);
        }
        return;
    }
    char search[64]{},position[64]{};
    if(l!=12&&read(script,0x11e8+64*kind,search) && !search[63]) {
        unsigned count{};float distance{};
        int fields=std::sscanf(search,"%*s · %u 只 · %f 米",&count,&distance);
        if(fields>0) {
            auto mode=(!std::strncmp(search,"最新",6)?t::newest:t::nearest)[l];
            if(fields==2) std::snprintf(line,sizeof line,"%s · %u · %.1f m",mode,count,double(distance));
            else std::snprintf(line,sizeof line,"%s · %u",mode,count);
            set(44,line);
        } else set(44,t::none[l]);
    }
    if(read(script,0x1095,position) && !position[63]) {
        const std::string_view raw(position);
        const auto first=raw.find(" / "),last=raw.rfind(" / ");
        if(first!=raw.npos&&first+3<=last) {
            const auto state=gbwstd::direction(raw.substr(0,first))[l];
            const auto direction=gbwstd::direction(raw.substr(first+3,last-first-3))[l];
            std::snprintf(line,sizeof line,"%s / %s%s",state,direction,position+last);
            set(47,line);
        } else set(47,gbwstd::direction(raw)[l]);
    }
}
void releaseLog() {
    if(!active.page) return;
    char line[180];
    std::snprintf(line,sizeof line,"GBWLocale18: released page=%llu bird=%u phone=%u layout=%u owner=%u lang=%u",
        (unsigned long long)active.page,active.bird,active.phoneGen,active.version,active.groupGen,owned.locale);
    log(line);
}
void retire(const Menu* m,bool restore) {
    releaseLog();
    if(active.page && m && m==active.menu) {
        Panels s{};Controller c{};Signature sig{};
        if(restore && owned.token && lookup(m,s,c,sig) && sig==active) {
            relabel(m,s,c,12);
            for(auto& list:lists) m->set_visible(s.row(list.row),visible(c.page,list.row,s));
            needsRestore=false;
        }
        owned.remove(m);
    }
    owned={};active={};birds=phone=owner9=owner10=Image{};
    for(auto& slot:pending) slot=0;
}
struct Hold {
    HMODULE module{};
    explicit Hold(const Image& image) {if(image.path[0]) GetModuleHandleExW(0,image.path,&module);}
    ~Hold(){if(module) FreeLibrary(module);}
};
void VISE_CALL finish(void*,vise_str_view_t name,vise_str_view_t payload) {
    if(!api || !requested || name.len!=sizeof(topic)-1 || !name.data ||
       std::memcmp(name.data,topic,sizeof(topic)-1) || !payload.data ||
       payload.len!=1 || payload.data[0]!='1') return;
    requested=false;
    Access access;
    const Menu* m=access.m;
    Panels s{};Controller c{};Signature sig{};
    if(!m || !m->set_label || !m->set_description || !m->register_list || !m->set_info_text ||
       !m->set_list_index || !lookup(m,s,c,sig)) {
        retire(m,false);retry=.2;return;
    }
    Hold bird(birds);
    if(!bird.module) {retire(m,false);return;}
    if(active.page && sig!=active) {
        releaseLog();
        owned.remove(m==active.menu?m:nullptr);
        active={};
    }
    if(active==sig && !reconcile(bird.module,m,s,c)) {retire(m,true);retry=.25;return;}
    if((active!=sig||language!=owned.locale)&&retry<=0) {
        if(!install(bird.module,m,s,c,sig)) {
            retry=.5;
            if(!active.page) return;
        } else if(!reconcile(bird.module,m,s,c)) {retire(m,true);retry=.25;return;}
    }
    if(active.page && m->is_menu_open()) info(m,s,c.page,bird.module,owned.locale);
}
void VISE_CALL tick(void*,double dt) {
    requested=false;
    int32_t open{};
    if(api->is_menu_open(api->ctx,&open)!=VISE_OK) return;
    bool changed=lastOpen!=(open!=0);lastOpen=open!=0;
    silence+=dt;poll-=dt;retry-=dt;
    if(changed)retry=0;
    if(changed||poll<=0) {
        poll=open?.5:1.;
        vise_native_ctx_v1 ctx{};
        ctx.size=sizeof ctx;
        if(api->invoke_native(api->ctx,currentLanguage,&ctx)==VISE_OK && ctx.return_count) {
            auto next=gbwlang::index(uint32_t(ctx.returns[0]));
            if(next<13) language=next;
            else if(language>=13) language=0;
        }
    } else if(!open) return;
    if(language>=13 || (!active.page && retry>0)) return;
    requested=true;
    if(api->emit_event(api->ctx,view(topic),view("1"),VISE_EVENT_EMIT_DEFERRED)!=VISE_OK) requested=false;
}
}
VISE_PLUGIN_ENTRY(const vise_host_api_v1* host,vise_plugin_info_v1* info) {
    using namespace gbw18;
    if(!info || !vise_host_compatible(host) || !host->log || !host->register_tick ||
       !host->unregister_tick || !host->subscribe_event || !host->unsubscribe_event || !host->invoke_native ||
       !host->emit_event || !host->is_menu_open) return VISE_ERR_ABI_MISMATCH;
    *info={sizeof(*info),VISE_ABI_MAJOR,VISE_ABI_MINOR,view("GBWLocale18"),view("18.0"),view("Grand Bird Watch")};
    api=host;language=13;requested=lastOpen=false;poll=retry=0;silence=4;
    auto status=host->subscribe_event(host->ctx,view(topic),finish,nullptr,&subscription);
    if(status==VISE_OK) status=host->subscribe_event(host->ctx,view(statusTopic),receive,nullptr,&statusSubscription);
    if(status==VISE_OK) status=host->register_tick(host->ctx,tick,nullptr,&ticks);
    if(status!=VISE_OK) {
        if(subscription.id) host->unsubscribe_event(host->ctx,subscription);
        if(statusSubscription.id) host->unsubscribe_event(host->ctx,statusSubscription);
        subscription=statusSubscription={};api=nullptr;
    }
    return status;
}
VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1* host) {
    using namespace gbw18;
    requested=false;
    if(ticks.id) host->unregister_tick(host->ctx,ticks);
    if(subscription.id) host->unsubscribe_event(host->ctx,subscription);
    if(statusSubscription.id) host->unsubscribe_event(host->ctx,statusSubscription);
    Access access;
    retire(access.m,true);
    ticks=subscription=statusSubscription={};api=nullptr;
}
