// Both GBWSections9 (unaltered previous release) and GBWSections10 run
// in this private host. Kingfisher and GBWPhone8 are inert data fixtures.
// Observe all registry mutations to catch even transient cross-owner writes.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#undef NDEBUG
#include <windows.h>
#include <bit>
#include <cassert>
#include <cstdio>
#include <cstring>
#include <set>
#include <string>
#include <vector>
#include "plugin_menu_registry.hpp"

using Row = vise_menu_ext_handle_t;
using Item = vise_menu::ExtItemSnapshot;
using Index = std::set<unsigned>;
static auto& reg=vise_menu::global_plugin_menu_registry();
static auto wrapped=*vise_menu::global_plugin_menu_ext_v1();
static const auto* api=&wrapped;
static std::set<Row> externalIds;
static unsigned blockedWrites,actor,failNumber;
struct Count {unsigned writes{},adds{},drops{};};
static Count changes[3];
static std::set<Row> links[3];
static vise_status_t VISE_CALL guardedAction(const char* page,const char* label,const char* hint,
                                            vise_menu_action_fn fn,void* user,Row* out) {
    if(actor && failNumber && --failNumber==0) return VISE_ERR_UNAVAILABLE;
    auto status=vise_menu::global_plugin_menu_ext_v1()->register_action(page,label,hint,fn,user,out);
    if(actor && status==VISE_OK){
        assert(std::strcmp(page,"kingfisher_debug")==0 && links[actor].insert(*out).second);
        ++changes[actor].adds;
    }
    return status;
}
static vise_status_t VISE_CALL guardedVisible(Row h,int32_t show) {
    if(externalIds.contains(h)){++blockedWrites;return VISE_ERR_INVALID_ARG;}
    if(actor){
        assert(!links[3-actor].contains(h));
        ++changes[actor].writes;
    }
    return vise_menu::global_plugin_menu_ext_v1()->set_visible(h,show);
}
static vise_status_t VISE_CALL guardedRemove(Row h) {
    if(externalIds.contains(h)){++blockedWrites;return VISE_ERR_INVALID_ARG;}
    if(actor){
        assert(links[actor].erase(h)==1);
        ++changes[actor].drops;
    }
    return vise_menu::global_plugin_menu_ext_v1()->unregister_item(h);
}
extern "C" __declspec(dllexport) const vise_menu_ext_v1* VISE_CALL vise_menu_get_ext_v1(){
    return api;
}
static constexpr char key[]="kingfisher_debug";
static constexpr unsigned counts[]={2,3,2,1,1,1,6,7,6,6,19,6,5,5,5,2,4};
static Row page, sentinel, phones[4]{};
static void foreignRow() {
    Row h{};
    assert(api->register_info("other","Plugin row","kept",&h)==VISE_OK);
    assert(externalIds.insert(h).second);
}
static unsigned calls;
struct Instance {
    unsigned index;
    HMODULE dll{};
    vise_host_api_v1 h{};
    vise_tick_fn tick{};
    vise_plugin_shutdown_fn stop{};
    unsigned logs{},mounts{},waiting{};
    std::string ready{};
    void start(unsigned gen) {
        assert(!dll && !tick);
        const char* name=index==1?"GBWSections9":"GBWSections10";
        char src[100],file[128];
        std::snprintf(src,sizeof src,".\\%s.dll",name);
        std::snprintf(file,sizeof file,".\\%s.%u.%lu.asi",name,gen,GetCurrentProcessId());
        assert(CopyFileA(src,file,TRUE));
        dll=LoadLibraryA(file);assert(dll);
        auto begin=std::bit_cast<vise_plugin_entry_fn>(GetProcAddress(dll,"vise_plugin_init"));
        stop=std::bit_cast<vise_plugin_shutdown_fn>(GetProcAddress(dll,"vise_plugin_shutdown"));
        assert(begin && stop);
        vise_plugin_info_v1 info{};
        h={};
        assert(begin(&h,&info)==VISE_ERR_ABI_MISMATCH);
        h.ctx=this; h.size=sizeof h; h.abi_major=VISE_ABI_MAJOR; h.abi_minor=VISE_ABI_MINOR;
        h.log=[](void* user,vise_log_level_t,vise_str_view_t s){
            auto& self=*static_cast<Instance*>(user);
            ++self.logs;
            std::string msg(s.data,s.len);
            if(msg.find(": ready ")!=msg.npos) {++self.mounts;self.ready=msg;}
            if(msg.find(": waiting ")!=msg.npos) ++self.waiting;
            if(msg.find("ready ")!=msg.npos || msg.find("standby")!=msg.npos || msg.find("waiting")!=msg.npos)
                std::puts(msg.c_str());
        };
        h.register_tick=[](void* user,vise_tick_fn fn,void*,vise_handle_t* id) {
            auto& self=*static_cast<Instance*>(user);
            assert(!self.tick); self.tick=fn; *id={self.index,1}; return VISE_OK;
        };
        h.unregister_tick=[](void* user,vise_handle_t id) {
            auto& self=*static_cast<Instance*>(user);
            assert(self.tick && id.id==self.index);self.tick=nullptr;return VISE_OK;
        };
        actor=index;
        assert(begin(&h,&info)==VISE_OK && tick && std::string_view(info.name.data,info.name.len)==name);
        actor=0;
    }
    void run(double dt=.5) {
        if(!tick)return;
        actor=index;tick(nullptr,dt);actor=0;
    }
    HMODULE halt(bool retain=false) {
        assert(tick && dll && stop);
        actor=index;stop(&h);actor=0;
        assert(!tick && links[index].empty());
        auto result=dll;
        if(!retain){assert(FreeLibrary(result)); result=nullptr;}
        stop=nullptr;dll=nullptr;
        return result;
    }
};
static Instance prior{1},supplement{2};
static int lastSetting;
static void VISE_CALL action(void*){++calls;}
static void VISE_CALL change(void*,int32_t n){lastSetting=n;}
static void step(){prior.run();supplement.run();}

struct Copy {
    HMODULE handle{};
    void load(const char* name,unsigned generation){
        char src[96],target[120];
        std::snprintf(src,sizeof src,".\\%s.dll",name);
        std::snprintf(target,sizeof target,".\\%s.%u.%lu.asi",name,generation,GetCurrentProcessId());
        assert(!handle && CopyFileA(src,target,TRUE));
        handle=LoadLibraryExA(target,nullptr,DONT_RESOLVE_DLL_REFERENCES);
        assert(handle);
    }
    template<class T> void put(std::size_t offset,T value){
        auto address=reinterpret_cast<unsigned char*>(handle)+offset;
        MEMORY_BASIC_INFORMATION info{};
        assert(VirtualQuery(address,&info,sizeof info)==sizeof info && info.AllocationBase==handle);
        assert(info.Protect==PAGE_READWRITE || info.Protect==PAGE_WRITECOPY);
        std::memcpy(address,&value,sizeof value);
    }
    void release(){assert(handle && FreeLibrary(handle));handle=nullptr;}
} bird,phone;

static constexpr unsigned birdBase=0x54FDE0;
static constexpr unsigned phoneBase=0x8088;
static Row id(unsigned n){return n>=57?phones[n-57]:page+n;}
static void registerRows(bool gaps=false,unsigned before=0){
    assert(api->register_submenu(key,"Grand Bird Watch","GBW",&page)==VISE_OK);
    const char* options[19];
    for(auto& o:options)o="version";
    for(unsigned i=1;i<=60;++i){
        if(i==57)for(unsigned j=0;j<before;++j)foreignRow();
        if(gaps && i>=57)foreignRow();
        Row h{};
        auto name="row"+std::to_string(i);
        const char* text=name.c_str();
        unsigned length=i==1?4:i==19?17:(i>=20 && i<=36)?counts[i-20]:i==40?5:i==41?2:i==50?4:0;
        if(length) assert(api->register_list(key,text,"",options,length,0,change,nullptr,&h)==VISE_OK);
        else if(i==57) assert(api->register_int(key,text,"",250,25,500,25,change,nullptr,&h)==VISE_OK);
        else if(i==49 || i==52 || i==58 || i==59)
            assert(api->register_toggle(key,text,"",0,change,nullptr,&h)==VISE_OK);
        else if(i==39 || (i>=44 && i<=48) || i==53 || i==54 || i==60)
            assert(api->register_info(key,text,"unchanged",&h)==VISE_OK);
        else assert(api->register_action(key,text,"",action,nullptr,&h)==VISE_OK);
        if(i>=57) phones[i-57]=h;
        assert(h==id(i));
    }
    // Offsets from the .5 image's Panel and GBWPhone8's registered rows.
    bird.put(birdBase,api);
    unsigned k=8;
    for(unsigned n:{0u,43u,42u,50u,51u,52u,45u,54u,44u,46u,47u,53u,48u}){
        bird.put(birdBase+k,id(n));k+=8;
    }
    for(unsigned n=20;n<=36;++n){bird.put(birdBase+k,id(n));k+=8;}
    bird.put(birdBase+248,id(39));bird.put(birdBase+256,id(40));
    for(unsigned n=2;n<=18;++n)bird.put(birdBase+264+(n-2)*8,id(n));
    phone.put(phoneBase,api);
    for(unsigned n=57;n<=60;++n)phone.put(phoneBase+(n-56)*8,id(n));
}
// A fresh phone mount does not register the controller page or its 56 rows.
static void reattachPhone(bool keepRadius=false) {
    if(!keepRadius) {
        foreignRow();
        assert(api->register_int(key,"row57","",250,25,500,25,change,nullptr,&phones[0])==VISE_OK);
    }
    foreignRow();
    assert(api->register_toggle(key,"row58","",0,change,nullptr,&phones[1])==VISE_OK);
    foreignRow();
    assert(api->register_toggle(key,"row59","",0,change,nullptr,&phones[2])==VISE_OK);
    foreignRow();
    assert(api->register_info(key,"row60","unchanged",&phones[3])==VISE_OK);
    phone.put(phoneBase,api);
    for(unsigned n=57;n<=60;++n)phone.put(phoneBase+(n-56)*8,id(n));
}
static void settings(unsigned kind,unsigned clip,bool fixed,bool map){
    bird.put(birdBase+400,clip);
    bird.put(birdBase+404,kind);
    bird.put(birdBase+408,static_cast<unsigned char>(fixed));
    bird.put(0x550310,static_cast<unsigned>(map));
    assert(api->set_list_index(id(1),int(kind))==VISE_OK);
    assert(api->set_list_index(id(19),int(clip))==VISE_OK);
    assert(api->set_list_index(id(41),fixed)==VISE_OK);
    assert(api->set_toggle_state(id(49),map)==VISE_OK);
    step();
}
static void other(){
    auto v=reg.snapshot_items("other");
    assert(!blockedWrites && v.size()==externalIds.size() && v[0].handle==sentinel);
    for(const auto& item:v)assert(externalIds.contains(item.handle) && item.info_text=="kept");
}
static auto snapshot(){
    auto rows=reg.snapshot_items(key);
    auto menus=reg.snapshot_submenus();
    assert(menus.size()==2 && menus[1].page_id==key && menus[1].handle==page);
    other();
    return rows;
}
static Item row(const char* label){
    for(const auto& it:snapshot())if(it.label==label)return it;
    std::fprintf(stderr,"Missing %s\n",label);
    std::abort();
}
static void expect(const Index& visible,std::initializer_list<const char*> links){
    auto all=snapshot();
    Index found;
    std::vector<std::string> nav;
    for(const auto& r:all){
        if(r.handle>page && r.handle<=id(56))found.insert(unsigned(r.handle-page));
        else if(r.handle==id(57))found.insert(57);
        else if(r.handle==id(58))found.insert(58);
        else if(r.handle==id(59))found.insert(59);
        else if(r.handle==id(60))found.insert(60);
        else nav.push_back(r.label);
    }
    assert(found==visible && nav.size()==links.size() && std::equal(nav.begin(),nav.end(),links.begin()));
}
static void go(const char* label){
    assert(reg.invoke_action(row(label).handle));step();
}
static void home(){expect({},{"鸟类调试","手机 APP"});}
static void birds(){
    expect({1},{"野外查找","行为与鸣声","动作预览","栖息地地图","诊断与维护","返回观鸟主菜单"});
}
static void up(){go("返回鸟类调试");birds();}
static void tools(const Index& v){expect(v,{"返回鸟类调试"});}
static void exercise(){
    home();
    auto prior=row("鸟类调试").handle;
    assert(reg.invoke_action(prior) && reg.invoke_action(prior));step();birds();
    assert(reg.invoke_action(prior));step();birds(); // stale callback cannot enter a different group
    go("野外查找");tools({1,42,43,44,46,47});up();
    go("行为与鸣声");
    constexpr unsigned first[]={2,10,12,16,19};
    for(unsigned k=0;k<4;++k){
        settings(k,0,false,false);
        Index visible{1,38,39,46};
        for(auto n=first[k];n<first[k+1];++n)visible.insert(n);
        tools(visible);
        const auto before=calls;
        assert(reg.invoke_action(id(first[k])) && calls==before+1);
    }
    up();
    go("动作预览");
    for(unsigned k=0;k<4;++k)for(unsigned g=0;g<17;++g)for(bool fixed:{false,true}){
        settings(k,g,fixed,false);
        Index visible{1,19,37,38,39,41};
        if(k || fixed) visible.insert(40);
        if(counts[g]>1){
            visible.insert(20+g);
            const int last=int(counts[g])-1;
            assert(api->set_list_index(id(20+g),last)==VISE_OK && reg.notify_int(id(20+g),last));
            assert(lastSetting==last);
        }
        tools(visible);
    }
    up();
    go("栖息地地图");
    for(unsigned k=0;k<4;++k)for(bool map:{false,true}){
        settings(k,0,false,map);
        Index visible{1,49};
        if(map){visible.insert({50,51,53}); if(!k)visible.insert(52);}
        if(k)visible.insert(54);
        tools(visible);
    }
    up();
    go("诊断与维护");tools({1,45,48,55,56});up();
    go("返回观鸟主菜单");home();
    go("手机 APP");
    expect({57,58,59,60},{"返回观鸟主菜单"});
    auto radius=row("row57");
    assert(radius.int_value==250 && radius.int_min==25 && radius.int_step==25 && radius.int_max==500);
    assert(!row("row58").toggle_state && !row("row59").toggle_state);
    assert(api->set_int(id(57),400)==VISE_OK && reg.notify_int(id(57),400) && lastSetting==400);
    assert(reg.invoke_toggle(id(58),true) && lastSetting==1);
    for(unsigned n=50;n<=54;++n)assert(api->set_visible(id(n),1)==VISE_OK);
    step();expect({57,58,59,60},{"返回观鸟主菜单"});
    go("返回观鸟主菜单");home();
    go("手机 APP");
    assert(row("row57").int_value==400 && row("row58").toggle_state && !row("row59").toggle_state);
    reg.set_menu_open(false);step();
    reg.set_menu_open(true);step();home();
}
static void restored(){
    Index expected{1,16,17,18,19,20,37,38,39,40,41};
    for(unsigned i=42;i<=60;++i)if(i!=52)expected.insert(i);
    expect(expected,{});
    assert(reg.find_submenu(key)->item_count==60);
    assert(row("row57").int_value==400 && row("row58").toggle_state);
}
static void checkOwner(unsigned n) {
    assert(links[n].size()==14 && links[3-n].empty() && reg.find_submenu(key)->item_count==74);
    home();
}
static void unchanged(unsigned who,Count saved) {
    auto now=changes[who];
    assert(saved.adds==now.adds && saved.drops==now.drops && saved.writes==now.writes);
}
static void passive(unsigned who) {
    const auto old=changes[who];
    const auto total=prior.logs+supplement.logs;
    for(int i=0;i<180;++i)step();
    unchanged(who,old);
    assert(total==prior.logs+supplement.logs);
    checkOwner(3-who);
}
int main(){
    assert(GetModuleHandleW(L"vise-menu.asi")==GetModuleHandleW(nullptr));
    std::setvbuf(stdout,nullptr,_IONBF,0);
    reg.set_json_bridge_paths({},{});
    wrapped.register_action=guardedAction;
    wrapped.set_visible=guardedVisible;
    wrapped.unregister_item=guardedRemove;
    Row otherPage{};
    assert(api->register_submenu("other","Unrelated","",&otherPage)==VISE_OK);
    assert(api->register_info("other","Other row","kept",&sentinel)==VISE_OK);
    externalIds.insert(sentinel);
    for(unsigned n=0;n<17;++n)foreignRow();
    reg.set_menu_open(true);

    // Actual first-start spacing observed in the 37424 session.
    supplement.start(11);step();
    bird.load("Kingfisher",9);phone.load("GBWPhone8",5);
    registerRows(false,40);settings(0,0,false,false);
    assert(page==20 && id(57)==117 && id(58)==118 && id(59)==119 && id(60)==120);
    assert(snapshot().size()==60 && !supplement.mounts);
    prior.start(6);supplement.run();
    assert(!prior.logs && !supplement.mounts);
    prior.run();assert(prior.waiting==1 && !prior.mounts);
    supplement.run();checkOwner(2);
    assert(supplement.ready.find("ready page=20 bird=9 phone=5 roots=2 rows=56+4 phoneRows=117,118,119,120 peer=6")!=std::string::npos);
    passive(1);
    exercise();unchanged(1,{});
    const auto oldLink=row("手机 APP").handle;
    supplement.halt();restored();
    assert(!reg.invoke_action(oldLink));
    supplement.start(12);step();checkOwner(2);
    go("手机 APP");assert(row("row57").int_value==400 && row("row58").toggle_state);
    go("返回观鸟主菜单");home();
    std::puts("PASS observed page 20 / phone 117-120, peer startup gate, same selections and repeated hot handoff");

    // Interrupt and replace the phone module, then replace just three rows
    // with other plugins registering between them.
    for(auto r:phones)assert(api->unregister_item(r)==VISE_OK);
    phone.put(phoneBase,static_cast<const vise_menu_ext_v1*>(nullptr));
    auto stalePhone=phone;
    phone.handle=nullptr;
    step();assert(links[2].empty() && reg.find_submenu(key)->item_count==56);
    assert(row("row1").int_value==3 && row("row55").handle==id(55));
    phone.load("GBWPhone8",13);
    reattachPhone();step();checkOwner(2);stalePhone.release();
    const auto oldRadius=id(57);
    for(unsigned i=58;i<=60;++i)assert(api->unregister_item(id(i))==VISE_OK);
    reattachPhone(true);step();checkOwner(2);
    assert(oldRadius==id(57) && supplement.mounts==4);
    go("手机 APP");expect({57,58,59,60},{"返回观鸟主菜单"});go("返回观鸟主菜单");
    passive(1);

    // While the old peer is missing, held as an inert generation, or alive
    // but has not yielded yet, no supplement may attach or claim its rows.
    HMODULE retired=prior.halt(true);
    supplement.run();assert(links[2].empty());
    assert(row("row1").int_value==3 && row("row57").int_value==250 && row("row60").handle==id(60));
    const auto hold=changes[2];
    for(unsigned n=0;n<10;++n)supplement.run();
    unchanged(2,hold);
    prior.start(14);supplement.run();unchanged(2,hold);
    step();checkOwner(2);
    assert(supplement.ready.ends_with("peer=14"));assert(FreeLibrary(retired));
    passive(1);
    std::puts("PASS independent phone, interleaved and partial handles, idle-peer withdrawal and retained generation");

    // New contiguous panels must remain entirely in the old plugin's hands.
    assert(api->unregister_submenu(page)==VISE_OK);
    bird.release();phone.release();
    bird.load("Kingfisher",15);phone.load("GBWPhone8",16);
    registerRows();
    supplement.run();assert(links[2].empty());
    settings(0,0,false,false);checkOwner(1);
    auto dormant=changes[2];
    passive(2);exercise();unchanged(2,dormant);
    supplement.halt();unchanged(2,dormant);
    supplement.start(17);step();checkOwner(1);unchanged(2,dormant);

    // The new phone is noncontiguous, but the old peer has not seen the
    // change. Even when the supplement ticks first, respect its live links.
    for(auto r:phones)assert(api->unregister_item(r)==VISE_OK);
    phone.release();phone.load("GBWPhone8",18);reattachPhone();
    for(unsigned n=0;n<4;++n)supplement.run();
    unchanged(2,dormant);assert(links[1].size()==14 && links[2].empty());
    step();checkOwner(2);passive(1);
    assert(supplement.ready.find("bird=15 phone=18 ")!=std::string::npos);
    std::puts("PASS legacy contiguous layout, no duplicate links or writes while the peer owns the menu");

    // Corrupt snapshots must never cause speculative writes to gaps.
    supplement.halt();assert(reg.find_submenu(key)->item_count==60);
    supplement.start(19);dormant=changes[2];
    for(Row bad:{Row(0),sentinel,id(56),id(57),id(59),id(60)}) {
        phone.put(phoneBase+16,bad);step();unchanged(2,dormant);other();
    }
    phone.put(phoneBase+16,id(58));
    // A partial mount rolls back on failure and does not retry every frame.
    failNumber=6;step();
    assert(links[2].empty() && reg.find_submenu(key)->item_count==60);
    dormant=changes[2];for(int i=0;i<40;++i)supplement.run(.01);unchanged(2,dormant);
    failNumber=6;step();step();assert(!links[2].size());
    dormant=changes[2];for(unsigned n=0;n<80;++n)step();
    unchanged(2,dormant);
    reg.set_menu_open(false);step();
    reg.set_menu_open(true);step();checkOwner(2);
    settings(0,0,false,false);
    exercise();supplement.halt();restored();prior.halt();
    bird.release();phone.release();
    assert(api->unregister_submenu(page)==VISE_OK);other();
    assert(api->unregister_submenu(otherPage)==VISE_OK && !blockedWrites && reg.snapshot_submenus().empty());
    std::puts("PASS GBWSections10: real dual plugins, 4 species, 17 clips, phone, map, standby, remount, partial failure, cleanup, no foreign writes");
}
