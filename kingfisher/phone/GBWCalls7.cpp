// Tequila .5 plays these three voices directly on XAudio2. Send only
// playback fields to the phone, without retaining a controller reference.
// No input, audio capture, game natives, hooks, worker threads or writes.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <vise.h>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cwchar>

namespace {
const vise_host_api_v1* api{};
vise_handle_t tickHandle{};
double wait{}, heartbeat{};
unsigned generation{};
wchar_t imagePath[MAX_PATH]{};
bool connected{}, sounding{};
constexpr char channel[] = "gbw:bird_calls_7";
constexpr char identity[] = "native perch spawn ready: ";
constexpr unsigned buildId = 0x1D88A0DD;

vise_str_view_t view(const char* s) { return {s, std::strlen(s)}; }

// The controller and this provider are shadow copies in the same
// .vise-hot directory. Ignore disk-only copies and every other PID.
HMODULE locate() {
    HMODULE self{};
    wchar_t dir[MAX_PATH], filter[MAX_PATH];
    if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
          GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCWSTR>(&imagePath), &self)) return nullptr;
    DWORD n = GetModuleFileNameW(self,dir,MAX_PATH);
    if(!n || n >= MAX_PATH || n+54 >= MAX_PATH) return nullptr;
    auto slash = std::wcsrchr(dir,L'\\');
    if(!slash) return nullptr;
    slash[1]=0;
    const auto pid = GetCurrentProcessId();
    std::swprintf(filter,MAX_PATH,L"%lsKingfisher.*.%lu.asi",dir,pid);
    WIN32_FIND_DATAW entry{};
    HANDLE find = FindFirstFileW(filter,&entry);
    if(find == INVALID_HANDLE_VALUE) return nullptr;
    HMODULE selected{};
    generation=0;
    do {
        unsigned g=0;
        if(std::swscanf(entry.cFileName,L"Kingfisher.%u.",&g)!=1 || g<=generation) continue;
        wchar_t name[64], path[MAX_PATH];
        std::swprintf(name,64,L"Kingfisher.%u.%lu.asi",g,pid);
        if(std::wcscmp(name,entry.cFileName)!=0) continue;
        std::swprintf(path,MAX_PATH,L"%ls%ls",dir,name);
        if(auto h = GetModuleHandleW(path)) {
            selected=h;
            generation=g;
            std::wcscpy(imagePath,path);
        }
    } while(FindNextFileW(find,&entry));
    FindClose(find);
    return selected;
}

// All reads are from the mod's own verified .5 image and ScriptResources.
// VISE serializes ticks and plugin changes. A retired generation clears
// its ScriptResources when it gives up ownership.
template<class T> bool readAt(uintptr_t address,T& value) {
    SIZE_T n{};
    return ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<const void*>(address),
                             &value,sizeof value,&n) && n==sizeof value;
}
struct Records { unsigned char whistle[40], birds[80]; };
bool snapshot(HMODULE module,Records& r) {
    const auto base=reinterpret_cast<uintptr_t>(module);
    uint32_t tag{};
    char id[sizeof(identity)-1]{};
    uintptr_t first{},last{};
    return base && readAt(base+0x54E004,tag) && tag==buildId
        && readAt(base+0x283B63,id) && std::memcmp(id,identity,sizeof id)==0
        && readAt(base+0x5501D8,first) && first>=65536 && first<(1ULL<<47) && !(first&7)
        && readAt(first+3544,r.whistle) && readAt(first+4840,r.birds)
        && readAt(base+0x5501D8,last) && first==last;
}

// Send fixed-width hex so all 16 bytes of a RAGE handle survive JSON.
// Exclude PRNG state, counters, preview metadata, padding and pointers.
bool encode(const Records& r,char (&out)[243]) {
    unsigned char data[120]{};
    const auto* k=r.whistle;
    const auto* b=r.birds;
    const bool whistle = std::memcmp(k,data,16)!=0;
    if(whistle) {
        std::memcpy(data,k,20);
        std::memcpy(data+28,k+28,4);
        std::memcpy(data+36,k+36,4);
    }
    if(b[20]==1) {
        std::memcpy(data+40,b,21);
        std::memcpy(data+64,b+24,4);
        std::memcpy(data+76,b+36,4);
    }
    if(b[72]==1) {
        std::memcpy(data+80,b+40,28);
        data[112]=1;
        std::memcpy(data+116,b+76,4);
    }
    constexpr char hex[]="0123456789abcdef";
    out[0]='"';
    for(unsigned i=0;i<120;++i) {
        out[2*i+1]=hex[data[i]>>4];
        out[2*i+2]=hex[data[i]&15];
    }
    out[241]='"';
    out[242]=0;
    return whistle || data[60] || data[112];
}

void VISE_CALL tick(void*,double dt) {
    heartbeat-=dt;
    wait-=dt;
    if(wait>0) return;
    wait=.08;
    HMODULE module=imagePath[0]?GetModuleHandleW(imagePath):nullptr;
    if(!module) module=locate();
    Records r{};
    if(!snapshot(module,r)) {
        if(connected) {
            api->emit_event(api->ctx,view(channel),view("false"),0);
            api->log(api->ctx,VISE_LOG_INFO,view("GBWCalls7: voice source released"));
        }
        connected=sounding=false;
        imagePath[0]=0;
        wait=2;
        return;
    }
    if(!connected) {
        char line[108];
        std::snprintf(line,sizeof line,"GBWCalls7: bound Kingfisher.%u.%lu.asi",generation,GetCurrentProcessId());
        api->log(api->ctx,VISE_LOG_INFO,view(line));
        connected=true;
        heartbeat=0;
    }
    char packet[243];
    bool active=encode(r,packet);
    if(active || sounding || heartbeat<=0) {
        api->emit_event(api->ctx,view(channel),view(active?packet:"true"),0);
        heartbeat=1;
    }
    sounding=active;
}
}

VISE_PLUGIN_ENTRY(const vise_host_api_v1* host,vise_plugin_info_v1* info) {
    if(!vise_host_compatible(host) || !info || !host->register_tick || !host->unregister_tick
       || !host->emit_event || !host->log) return VISE_ERR_ABI_MISMATCH;
    *info={sizeof(*info),VISE_ABI_MAJOR,VISE_ABI_MINOR,view("GBWCalls7"),view("7.0"),view("Grand Bird Watch")};
    api=host;
    imagePath[0]=0;
    connected=sounding=false;
    wait=heartbeat=0;
    return host->register_tick(host->ctx,tick,nullptr,&tickHandle);
}
VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1* host) {
    if(tickHandle.id) host->unregister_tick(host->ctx,tickHandle);
    tickHandle={};
    api=nullptr;
}
