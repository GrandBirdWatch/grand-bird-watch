// Offline host. Only load the private test directory's GBW copies. Map
// Kingfisher as data with the Windows loader, without running any entry.
#define WIN32_LEAN_AND_MEAN
#undef NDEBUG
#include <bit>
#include <windows.h>
#include <vise.h>
#include <cassert>
#include <cstdio>
#include <cstring>
#include <initializer_list>

static vise_tick_fn step{};
static char packet[256]{};
static unsigned count{};
static unsigned char fixture[5000]{};
static void number(int offset, unsigned v) { std::memcpy(fixture+offset,&v,4); }

int main() {
    HMODULE provider = LoadLibraryW(L".\\GBWCalls7.asi");
    assert(provider);
    auto start = std::bit_cast<vise_plugin_entry_fn>(GetProcAddress(provider,"vise_plugin_init"));
    auto stop = std::bit_cast<vise_plugin_shutdown_fn>(GetProcAddress(provider,"vise_plugin_shutdown"));
    assert(start && stop);
    vise_host_api_v1 h{};
    vise_plugin_info_v1 info{};
    assert(start(&h,&info)==VISE_ERR_ABI_MISMATCH);
    h.size=sizeof h;
    h.abi_major=VISE_ABI_MAJOR;
    h.abi_minor=VISE_ABI_MINOR;
    h.log=[](void*,vise_log_level_t,vise_str_view_t text){ std::printf("%.*s\n",int(text.len),text.data); };
    h.register_tick=[](void*,vise_tick_fn f,void*,vise_handle_t* handle) {
        assert(!step);
        step=f;
        *handle={1,1};
        return VISE_OK;
    };
    h.unregister_tick=[](void*,vise_handle_t handle) {
        assert(step && handle.id==1);
        step=nullptr;
        return VISE_OK;
    };
    h.emit_event=[](void*,vise_str_view_t name,vise_str_view_t data,uint32_t flags) {
        assert(!flags && name.len==16 && !std::memcmp(name.data,"gbw:bird_calls_7",name.len));
        assert(data.len < sizeof packet);
        std::memcpy(packet,data.data,data.len);
        packet[data.len]=0;
        ++count;
        return VISE_OK;
    };
    assert(start(&h,&info)==VISE_OK && step);
    step(nullptr,0.1);
    assert(!count);
    for(unsigned generation : {5u,18u}) {
        char file[100];
        std::snprintf(file,sizeof file,".\\Kingfisher.%u.%lu.asi",generation,GetCurrentProcessId());
        assert(CopyFileA(".\\pinned-controller.bin",file,TRUE));
        auto image=LoadLibraryExA(file,nullptr,DONT_RESOLVE_DLL_REFERENCES);
        assert(image);
        // The inactive fixture has its own writable .data in this test process.
        auto slot=reinterpret_cast<unsigned char**>(reinterpret_cast<uintptr_t>(image)+0x5501D8);
        assert(!*slot);
        std::memset(fixture,0,sizeof fixture);
        *slot=fixture;
        step(nullptr,2.1);
        assert(!std::strcmp(packet,"true"));
        std::memcpy(fixture+3544,"0000000000000002",16);
        number(3544+16,49950);
        number(3544+28,3);
        std::memcpy(fixture+4840,"0000000000000003",16);
        number(4840+16,4);
        fixture[4840+20]=1;
        number(4840+24,49900);
        number(4840+36,1);
        float pos[3]={144,-500,10};
        std::memcpy(fixture+4880+16,pos,12);
        fixture[4880+32]=1;
        number(4880+36,49700);
        step(nullptr,.1);
        assert(std::strlen(packet)==242 && packet[0]=='"' && packet[241]=='"');
        std::puts(packet);
        *slot=nullptr;
        step(nullptr,.1);
        assert(!std::strcmp(packet,"false"));
        assert(FreeLibrary(image));
        stop(&h);
        assert(!step);
        assert(start(&h,&info)==VISE_OK);
    }
    stop(&h);
    assert(!step && count==6);
    FreeLibrary(provider);
    std::puts("PASS offline voice provider, two controller generations, release and rebind");
}
