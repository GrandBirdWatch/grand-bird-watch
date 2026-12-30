// Private offline host. The two dependency DLLs are mapped as inert data.
// Only registry fixtures are populated in this process. No game is needed.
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
static const auto* api=vise_menu::global_plugin_menu_ext_v1();
extern "C" __declspec(dllexport) const vise_menu_ext_v1* VISE_CALL vise_menu_get_ext_v1(){
    return api;
}
static constexpr char key[]="kingfisher_debug";
static constexpr unsigned counts[]={2,3,2,1,1,1,6,7,6,6,19,6,5,5,5,2,4};
static Row page, sentinel;
static vise_tick_fn tick;
static unsigned calls, mounts;
static std::string ready;
static int lastSetting;
static void VISE_CALL action(void*){++calls;}
static void VISE_CALL change(void*,int32_t n){lastSetting=n;}
static void step(){assert(tick);tick(nullptr,.5);}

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
static Row id(unsigned n){return page+n;}
static void registerRows(){
    assert(api->register_submenu(key,"Grand Bird Watch","GBW",&page)==VISE_OK);
    const char* options[19];
    for(auto& o:options)o="version";
    for(unsigned i=1;i<=60;++i){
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
    assert(v.size()==1 && v[0].handle==sentinel && v[0].info_text=="kept");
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
        if(r.handle>page && r.handle<=id(60))found.insert(unsigned(r.handle-page));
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
int main(){
    assert(GetModuleHandleW(L"vise-menu.asi")==GetModuleHandleW(nullptr));
    reg.set_json_bridge_paths({},{});
    HMODULE dll=LoadLibraryW(L".\\GBWSections9.dll");
    assert(dll);
    auto start=std::bit_cast<vise_plugin_entry_fn>(GetProcAddress(dll,"vise_plugin_init"));
    auto stop=std::bit_cast<vise_plugin_shutdown_fn>(GetProcAddress(dll,"vise_plugin_shutdown"));
    assert(start && stop);
    vise_host_api_v1 h{};
    vise_plugin_info_v1 info{};
    assert(start(&h,&info)==VISE_ERR_ABI_MISMATCH);
    h.size=sizeof h;h.abi_major=VISE_ABI_MAJOR;h.abi_minor=VISE_ABI_MINOR;
    h.log=[](void*,vise_log_level_t,vise_str_view_t s){
        std::printf("%.*s\n",int(s.len),s.data);
        if(std::string_view(s.data,s.len).find("GBWSections9: ready")!=std::string_view::npos){
            ++mounts;
            ready.assign(s.data,s.len);
        }
    };
    h.register_tick=[](void*,vise_tick_fn f,void*,vise_handle_t* id){
        assert(!tick);tick=f;*id={1,1};return VISE_OK;
    };
    h.unregister_tick=[](void*,vise_handle_t id){
        assert(tick && id.id==1);tick=nullptr;return VISE_OK;
    };
    Row otherPage{};
    assert(api->register_submenu("other","Unrelated","",&otherPage)==VISE_OK);
    assert(api->register_info("other","Other row","kept",&sentinel)==VISE_OK);
    assert(start(&h,&info)==VISE_OK);step();
    assert(!mounts && reg.snapshot_submenus().size()==1);
    reg.set_menu_open(true);
    for(unsigned generation:{19u,20u}){
        bird.load("Kingfisher",generation);
        phone.load("GBWPhone8",generation-1);
        registerRows();
        // A mismatched foreign handle must not be toggled even transiently.
        phone.put(phoneBase+32,sentinel);
        settings(0,0,false,false);
        assert(snapshot().size()==60);
        phone.put(phoneBase+32,id(60));
        step();
        assert(reg.find_submenu(key)->item_count==74);
        exercise();
        if(generation==19){
            bird.release();step();restored();
            phone.release();
        }else{
            stop(&h);assert(!tick);restored();
            assert(start(&h,&info)==VISE_OK);step();home();
            stop(&h);restored();
            bird.release();phone.release();
        }
        assert(api->unregister_submenu(page)==VISE_OK);
        other();
    }
    assert(mounts==3 && calls==8);
    // A provider can unregister its rows while another reference keeps its
    // DLL loaded. Exercise both cleared panels and stale, nonzero handles.
    assert(start(&h,&info)==VISE_OK);
    bird.load("Kingfisher",21);phone.load("GBWPhone8",20);
    registerRows();settings(0,0,false,false);home();
    assert(mounts==4 && ready.find("bird=21 phone=20 ")!=std::string::npos);
    for(unsigned generation:{22u,23u,24u}){
        go("手机 APP");
        const auto prior=row("返回观鸟主菜单").handle;
        assert(api->unregister_submenu(page)==VISE_OK);
        Copy oldBird=bird,oldPhone=phone;
        bird.handle=phone.handle=nullptr;
        if(generation==22){
            oldBird.put(birdBase,static_cast<const vise_menu_ext_v1*>(nullptr));
            oldPhone.put(phoneBase,static_cast<const vise_menu_ext_v1*>(nullptr));
        }else if(generation==24){
            // Direct swap without an intervening tick or waiting log.
            oldBird.release();oldPhone.release();
        }
        bird.load("Kingfisher",generation);phone.load("GBWPhone8",generation-1);
        registerRows();settings(0,0,false,false);step();home();
        assert(!reg.invoke_action(prior) && reg.find_submenu(key)->item_count==74);
        const auto expected="bird="+std::to_string(generation)+" phone="+std::to_string(generation-1)+" ";
        assert(mounts==generation-17 && ready.find(expected)!=std::string::npos);
        if(generation!=24){oldBird.release();oldPhone.release();}
        step();home();assert(mounts==generation-17);
    }
    stop(&h);bird.release();phone.release();
    assert(api->unregister_submenu(page)==VISE_OK);other();
    assert(api->unregister_submenu(otherPage)==VISE_OK && reg.snapshot_submenus().empty());
    assert(FreeLibrary(dll));
    std::puts("PASS GBWSections9: single entry, 14 links, 4 species, 17 clips, map, phone, stale callbacks, isolation, resident and direct swaps, shutdown");
}
