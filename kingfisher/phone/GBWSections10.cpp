// Tequila .5 already owns all bird actions, and GBWPhone8 owns all the
// phone rows. Keep their callbacks, selections and native input intact.
// Companion for the pinned GBWSections9 build. The old grouping plugin
// remains in charge when the two panels have consecutive handles.
// Reads only GBW's own three pinned images. All edits go through VISE's menu API.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <vise.h>
#include <atomic>
#include <bit>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <cstdint>
#include "menu_abi.inc"

namespace sections {
using Menu=vise_menu_ext_v1;
using Row=vise_menu_ext_handle_t;
constexpr char id[]="kingfisher_debug";
const vise_host_api_v1* api{};
vise_handle_t handle{};
vise_str_view_t view(const char* s){return {s,std::strlen(s)};}
void log(const char* text){api->log(api->ctx,VISE_LOG_INFO,view(text));}

// Layout from the linker maps of the two bit-identical local builds.
// The leading handle is the page itself. All 56 bird rows are synchronously
// registered by Panel::mount. Require the full sequence, both endpoints,
// and all retained handles. Phone rows may be mounted separately, with
// other plugins' registrations in between. Only use the four actual ids.
struct BirdPanel {
    const Menu* menu;
    Row page,locate,find,zoom,next,raised,colors,site,nearby,result,location,pins,label;
    Row variants[17],progress,angle,buttons[17];
    uint32_t display,kind;
    uint8_t held;
};
struct PhonePanel {const Menu* menu; Row radius,nearby,overlay,status;};
static_assert(sizeof(BirdPanel)==416 && offsetof(BirdPanel,display)==400 && sizeof(PhonePanel)==40);
struct Panels {
    BirdPanel b{};
    PhonePanel p{};
    uint32_t map{};
    Row row(unsigned n) const {
        switch(n) {
        case 57:return p.radius;
        case 58:return p.nearby;
        case 59:return p.overlay;
        case 60:return p.status;
        default:return n && n<=56?b.page+n:0;
        }
    }
    bool samePhone(const Panels& other) const {
        return p.menu==other.p.menu && p.radius==other.p.radius && p.nearby==other.p.nearby &&
               p.overlay==other.p.overlay && p.status==other.p.status;
    }
    bool validBirds(const Menu* m) const {
        const Row a=b.page;
        if(!m || m!=b.menu || !a || a>UINT64_MAX-56 || b.display>=17 ||
           b.kind>=4 || map>1 || b.held>1 || b.locate!=a+43 || b.find!=a+42 ||
           b.zoom!=a+50 || b.next!=a+51 || b.raised!=a+52 || b.colors!=a+45 ||
           b.site!=a+54 || b.nearby!=a+44 || b.result!=a+46 || b.location!=a+47 ||
           b.pins!=a+53 || b.label!=a+48 || b.progress!=a+39 || b.angle!=a+40) return false;
        for(unsigned i=0;i<17;++i) if(b.buttons[i]!=a+2+i || b.variants[i]!=a+20+i) return false;
        return true;
    }
    bool valid(const Menu* m) const {
        return validBirds(m) && m==p.menu && p.radius>b.page+56 && p.nearby>p.radius &&
               p.overlay>p.nearby && p.status>p.overlay;
    }
    bool legacyLayout() const {
        // Called only after valid(). All four handles are increasing.
        return p.status-b.page==60;
    }
    bool normal(unsigned n) const {
        if(n>=2 && n<=18) {
            const unsigned species=n<=9?0:n<=11?1:n<=15?2:3;
            return species==b.kind;
        }
        if(n>=20 && n<=36) return n==20+b.display;
        if(n==40) return b.kind || b.held;
        if(n==52) return map && !b.kind;
        if(n==50 || n==51 || n==53) return map;
        if(n==54) return b.kind!=0;
        return n>=1 && n<=60;
    }
};

enum class Page: unsigned { Home, Birds, Phone, Find, Behaviour, Clips, Map, Service, None };
struct Link {Page from,to; const char *label,*hint;};
constexpr Link links[]={
    {Page::Home,Page::Birds,"鸟类调试","选择鸟种，查找野鸟或预览行为。"},
    {Page::Home,Page::Phone,"手机 APP","调整听声范围、显示选项和查看识别状态。"},
    {Page::Birds,Page::Find,"野外查找","在 500 米内定位所选鸟种。"},
    {Page::Birds,Page::Behaviour,"行为与鸣声","所选鸟种的专属动作和试听。"},
    {Page::Birds,Page::Clips,"动作预览","按动作和编号选择片段，调整观察角度。"},
    {Page::Birds,Page::Map,"栖息地地图","开关标记，切换范围和标记批次。"},
    {Page::Birds,Page::Service,"诊断与维护","检查羽色、图鉴名称，记录日志或维护观鸟模组。"},
    {Page::Birds,Page::Home,"返回观鸟主菜单","回到鸟类调试和手机 APP。"},
    {Page::Phone,Page::Home,"返回观鸟主菜单","回到鸟类调试和手机 APP。"},
    {Page::Find,Page::Birds,"返回鸟类调试","选择其他功能。"},
    {Page::Behaviour,Page::Birds,"返回鸟类调试","选择其他功能。"},
    {Page::Clips,Page::Birds,"返回鸟类调试","选择其他功能。"},
    {Page::Map,Page::Birds,"返回鸟类调试","选择其他功能。"},
    {Page::Service,Page::Birds,"返回鸟类调试","选择其他功能。"}
};
constexpr unsigned count=sizeof links/sizeof *links;
bool visible(Page page,unsigned n,const Panels& s) {
    if(!s.normal(n)) return false;
    if(n==1) return page!=Page::Home && page!=Page::Phone;
    switch(page) {
    case Page::Phone: return n>=57;
    case Page::Find: return n==42 || n==43 || n==44 || n==47 || n==46;
    case Page::Behaviour: return (n>=2 && n<=18) || n==38 || n==39 || n==46;
    case Page::Clips:
        // Bound, Flutter and Landing each have exactly one clip.
        return n==19 || (n>=20 && n<=36 && (n<23 || n>25)) || (n>=37 && n<=41);
    case Page::Map: return n>=49 && n<=54;
    case Page::Service: return n==45 || n==48 || n==55 || n==56;
    default: return false;
    }
}

std::atomic<unsigned> pending{count};
void VISE_CALL navigate(void* ptr) {
    const auto* link=static_cast<const Link*>(ptr);
    unsigned empty=count;
    pending.compare_exchange_strong(empty,static_cast<unsigned>(link-links));
}
struct Controller {
    Panels saved{};
    Row rows[count]{};
    Page page=Page::Home;
    bool active=false;
    unsigned generation{},phoneGeneration{};
    bool open{};
    void detach(const Menu* m,bool restore,bool restorePhone=true) {
        pending=count;
        if(m && m==saved.b.menu) {
            for(auto r:rows) if(r) m->unregister_item(r);
            if(restore && active && saved.valid(m))
                for(unsigned n=1;n<=(restorePhone?60u:56u);++n) m->set_visible(saved.row(n),saved.normal(n));
        }
        *this={};
    }
    bool matches(const Panels& s,unsigned gen,unsigned phoneGen) const {
        return active && generation==gen && phoneGeneration==phoneGen &&
               saved.b.menu==s.b.menu && saved.b.page==s.b.page && saved.samePhone(s);
    }
    bool mount(const Menu* m,const Panels& s,unsigned gen,unsigned phoneGen) {
        saved=s;
        generation=gen;
        phoneGeneration=phoneGen;
        for(unsigned i=0;i<count;++i) {
            const auto& link=links[i];
            if(m->register_action(id,link.label,link.hint,navigate,const_cast<Link*>(&link),&rows[i])!=VISE_OK ||
               m->set_visible(rows[i],0)!=VISE_OK) {
                detach(m,false);
                return false;
            }
        }
        active=true;
        return true;
    }
    bool refresh(const Menu* m,const Panels& s,unsigned gen,unsigned phoneGen) {
        if(!s.valid(m) || s.legacyLayout()) return false;
        if(active && !matches(s,gen,phoneGen)) detach(m,false);
        bool dirty=!active;
        if(!active && !mount(m,s,gen,phoneGen)) return false;
        const bool now=m->is_menu_open()!=0;
        const unsigned request=pending.exchange(count);
        auto next=now?page:Page::Home;
        if(now && open && request<count && links[request].from==page) next=links[request].to;
        const bool change=next!=page;
        dirty=dirty || change || now!=open || saved.b.display!=s.b.display || saved.b.kind!=s.b.kind ||
              saved.map!=s.map || saved.b.held!=s.b.held;
        open=now;
        saved=s;
        page=next;
        // A .5 refresh always re-evaluates the five dynamic map rows.
        // Also validate the phone's own status row on a quiet frame. Its old
        // module may remain resident after all four phone rows were removed.
        for(unsigned i=1;i<=60;++i) {
            if(!dirty && (i<50 || i>54) && i!=60) continue;
            if(m->set_visible(s.row(i),visible(page,i,s))!=VISE_OK) {
                detach(m,true);
                return false;
            }
        }
        if(dirty) {
            for(unsigned i=0;i<count;++i) if(m->set_visible(rows[i],links[i].from==page)!=VISE_OK) {
                detach(m,true);
                return false;
            }
        }
        if(change) log(page==Page::Home?"GBWSections10: home":page==Page::Birds?"GBWSections10: birds":
                       page==Page::Phone?"GBWSections10: phone":"GBWSections10: bird tools");
        return true;
    }
} controller;
struct Access {
    HMODULE module{};
    const Menu* m{};
    Access() {
        if(!GetModuleHandleExW(0,L"vise-menu.asi",&module)) return;
        using Get=const Menu*(VISE_CALL*)();
        if(auto p=GetProcAddress(module,"vise_menu_get_ext_v1")) {
            auto q=std::bit_cast<Get>(p)();
            if(q && q->size>=offsetof(Menu,set_visible)+sizeof(q->set_visible) &&
               q->abi_major==VISE_MENU_EXT_ABI_MAJOR && q->register_action && q->unregister_item &&
               q->set_visible && q->is_menu_open) m=q;
        }
    }
    ~Access(){if(module) FreeLibrary(module);}
};
template<typename T> bool read(const void* module,unsigned offset,T& out) {
    SIZE_T n{};
    return ReadProcessMemory(GetCurrentProcess(),static_cast<const unsigned char*>(module)+offset,
                             &out,sizeof out,&n) && n==sizeof out;
}
struct Image {
    wchar_t path[MAX_PATH]{};
    unsigned gen{};
    HMODULE get(const wchar_t* name, DWORD stamp,DWORD bytes,unsigned marker) {
        if(path[0]) {
            if(auto h=GetModuleHandleW(path)) return h;
            path[0]=0;
        }
        HMODULE self{};
        if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(&controller),&self)) return nullptr;
        wchar_t dir[MAX_PATH],pattern[MAX_PATH];
        DWORD n=GetModuleFileNameW(self,dir,MAX_PATH);
        if(!n || n+60>=MAX_PATH) return nullptr;
        auto slash=std::wcsrchr(dir,L'\\');
        if(!slash) return nullptr;
        slash[1]=0;
        auto pid=GetCurrentProcessId();
        std::swprintf(pattern,MAX_PATH,L"%ls%ls.*.%lu.asi",dir,name,pid);
        WIN32_FIND_DATAW entry{};
        HANDLE find=FindFirstFileW(pattern,&entry);
        if(find==INVALID_HANDLE_VALUE) return nullptr;
        HMODULE found{};
        gen=0;
        do {
            unsigned g{};
            wchar_t leaf[100],full[MAX_PATH];
            if(std::wcsncmp(entry.cFileName,name,std::wcslen(name)) ||
               std::swscanf(entry.cFileName+std::wcslen(name),L".%u.",&g)!=1 || g<=gen) continue;
            std::swprintf(leaf,100,L"%ls.%u.%lu.asi",name,g,pid);
            if(std::wcscmp(leaf,entry.cFileName)!=0) continue;
            std::swprintf(full,MAX_PATH,L"%ls%ls",dir,leaf);
            auto h=GetModuleHandleW(full);
            IMAGE_DOS_HEADER dos{};
            IMAGE_NT_HEADERS64 nt{};
            char tag[sizeof(id)]{};
            if(!h || !read(h,0,dos) || dos.e_magic!=IMAGE_DOS_SIGNATURE || dos.e_lfanew<=0 ||
               dos.e_lfanew>4096 || !read(h,dos.e_lfanew,nt) || nt.Signature!=IMAGE_NT_SIGNATURE ||
               nt.FileHeader.TimeDateStamp!=stamp || nt.OptionalHeader.SizeOfImage!=bytes ||
               !read(h,marker,tag) || std::memcmp(tag,id,sizeof id)) continue;
            found=h;
            gen=g;
            std::wcscpy(path,full);
        } while(FindNextFileW(find,&entry));
        FindClose(find);
        return found;
    }
} birds,phone,legacy;

// Rebuilt GBWSections9.dll matches the distributed bcc52a59... artifact.
// Its linker map puts api, tick handle and controller at +8040, +8048,
// +8050. The waiting flag is at +86C8. Do not infer idleness just from
// spacing between handles: generation changes can straddle two ticks.
static_assert(sizeof(Controller)==0x258 && offsetof(Controller,rows)==0x1D0 &&
              offsetof(Controller,active)==0x244 && sizeof(vise_handle_t)==8);
struct LegacyState {
    const vise_host_api_v1* host;
    vise_handle_t tick;
    Controller data;
};
static_assert(offsetof(LegacyState,data)==0x10);
enum class Peer { Unknown, Busy, Stopped, Idle };
Peer previous() {
    auto base=legacy.get(L"GBWSections9",0x98B51EE8,0xC000,0x44F0);
    LegacyState old{};
    uint8_t warned{};
    if(!base || !read(base,0x8040,old) || !read(base,0x86C8,warned)) {
        legacy={};
        return Peer::Unknown;
    }
    const auto& c=old.data;
    if(c.active || c.open || c.page!=Page::Home || c.saved.b.menu || c.saved.b.page ||
       c.saved.p.menu || c.saved.p.radius || c.generation || c.phoneGeneration) return Peer::Busy;
    for(Row id:c.rows) if(id) return Peer::Busy;
    if(!old.host) {
        legacy={};
        return Peer::Stopped;
    }
    return old.tick.id && warned==1 ? Peer::Idle : Peer::Busy;
}
// A shadow file can remain mapped after its panel has been cleared.
// Retry fresh discovery once when a cached panel no longer validates.
bool snapshot(const Menu* m,Panels& s) {
    if(!m) return false;
    for(unsigned attempt=0;attempt<2;++attempt) {
        const bool cached=birds.path[0] || phone.path[0];
        auto b=birds.get(L"Kingfisher",0x1D88A0DD,0x55E000,0x511AB0);
        auto p=phone.get(L"GBWPhone8",0x2B652A07,0xC000,0x4110);
        s={};
        if(!b || !read(b,0x54FDE0,s.b) || !read(b,0x550310,s.map)) s={};
        if(p && read(p,0x8088,s.p) && s.valid(m)) return true;
        birds=phone=Image{};
        if(!cached) break;
    }
    return false;
}
enum class State { Initial, Waiting, Contiguous, Occupied, Attached, Unavailable };
State state=State::Initial;
// A full registry or persistently invalid provider should not cause
// repeated batches of register/unregister calls on an unchanged screen.
struct Retry {
    Panels last{};
    unsigned bird{},phoneGen{},peer{},attempts{};
    bool open{};
    bool permits(const Menu* m,const Panels& s) {
        const bool now=m->is_menu_open()!=0;
        if(last.b.menu!=m || last.b.page!=s.b.page || !last.samePhone(s) ||
           bird!=birds.gen || phoneGen!=phone.gen || peer!=legacy.gen || (now && !open)) attempts=0;
        last=s;bird=birds.gen;phoneGen=phone.gen;peer=legacy.gen;open=now;
        return attempts<2;
    }
} retry;
double wait{};
void standby(const Menu* m,State next,const Panels& s,Peer peer=Peer::Unknown) {
    if(controller.active) {
        // Only restore a panel we still own after a verified withdrawal.
        // If the legacy instance has taken charge, withdraw our links alone.
        const bool restore=(peer==Peer::Idle || peer==Peer::Stopped) && s.validBirds(m) &&
            controller.saved.b.menu==m && controller.saved.b.page==s.b.page;
        if(restore) {controller.saved.b=s.b;controller.saved.map=s.map;}
        controller.detach(m,restore,restore && s.valid(m) && controller.saved.samePhone(s));
    }
    pending=count;
    if(next!=State::Unavailable) retry={};
    if(state!=next) {
        switch(next) {
        case State::Contiguous:log("GBWSections10: standby contiguous rows; GBWSections9 owns layout");break;
        case State::Occupied:log("GBWSections10: standby awaiting idle GBWSections9");break;
        case State::Unavailable:log("GBWSections10: menu unavailable, own links withdrawn");break;
        default:log("GBWSections10: waiting for verified GBW rows");break;
        }
        state=next;
    }
    wait=next==State::Unavailable?1.0:.40;
}
void VISE_CALL tick(void*,double dt) {
    wait-=dt;
    if(wait>0 && pending.load()==count) return;
    Access access;
    const Menu* m=access.m;
    Panels s{};
    if(!snapshot(m,s)) {
        standby(m,State::Waiting,s,controller.active?previous():Peer::Unknown);
        return;
    }
    if(s.legacyLayout()) {
        // Retained stale providers may still describe the previous layout.
        if(previous()==Peer::Idle) birds=phone=Image{};
        standby(m,State::Contiguous,s);
        return;
    }
    const Peer peer=previous();
    if(peer!=Peer::Idle) {standby(m,State::Occupied,s,peer);return;}
    const bool retained=controller.matches(s,birds.gen,phone.gen);
    if(!retained && !retry.permits(m,s)) {pending=count;wait=.4;return;}
    if(!controller.refresh(m,s,birds.gen,phone.gen)) {
        ++retry.attempts;
        birds=phone=Image{};
        standby(m,State::Unavailable,s);
        return;
    }
    retry.attempts=0;
    if(!retained || state!=State::Attached) {
        char line[240];
        std::snprintf(line,sizeof line,
            "GBWSections10: ready page=%llu bird=%u phone=%u roots=2 rows=56+4 phoneRows=%llu,%llu,%llu,%llu peer=%u",
            (unsigned long long)s.b.page,birds.gen,phone.gen,(unsigned long long)s.p.radius,
            (unsigned long long)s.p.nearby,(unsigned long long)s.p.overlay,(unsigned long long)s.p.status,legacy.gen);
        log(line);
        state=State::Attached;
    }
    wait=controller.open?0:.10;
}
}
VISE_PLUGIN_ENTRY(const vise_host_api_v1* host,vise_plugin_info_v1* info) {
    using namespace sections;
    if(!info || !vise_host_compatible(host) || !host->log || !host->register_tick || !host->unregister_tick)
        return VISE_ERR_ABI_MISMATCH;
    *info={sizeof(*info),VISE_ABI_MAJOR,VISE_ABI_MINOR,view("GBWSections10"),view("10.0"),view("Grand Bird Watch")};
    api=host;
    state=State::Initial;
    retry={};
    wait=0;
    return host->register_tick(host->ctx,tick,nullptr,&handle);
}
VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1* host) {
    using namespace sections;
    host->unregister_tick(host->ctx,handle);
    Access access;
    Panels s{};
    const bool restore=controller.active && snapshot(access.m,s) && !s.legacyLayout() &&
        controller.matches(s,birds.gen,phone.gen) && previous()==Peer::Idle;
    if(restore) controller.saved=s;
    controller.detach(access.m,restore);
    birds=phone=legacy=Image{};
    api=nullptr;
}
