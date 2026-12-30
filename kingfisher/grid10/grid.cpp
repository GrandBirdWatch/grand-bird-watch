#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <bcrypt.h>
#include <vise.hpp>
#include "policy.hpp"
#include "readable_regions.hpp"
#include <array>
#include <bit>
#include <cstdio>
#include <string>
#include <filesystem>
#include <mutex>
#include <utility>
extern "C" int guarded(int(*fn)(void*),void*);
namespace gbw {
namespace fs=std::filesystem;
#include "stream_api.h"
#include "profile.h"
constexpr uint64_t nativeSize=0x0B073000ull;
constexpr uint32_t stamp=0x6af783d4u;
constexpr DWORD expectedSize=2373972;
static_assert(sizeof(expectedHash)==32 && sizeof(void*)==8);
bool safe_path(fs::path p) {
    if(!p.is_absolute() || p.lexically_normal()!=p) return false;
    for(;;){
        DWORD a=GetFileAttributesW(p.c_str());
        if(a==INVALID_FILE_ATTRIBUTES || (a & FILE_ATTRIBUTE_REPARSE_POINT)!=0u) return false;
        if(p==p.root_path()) return true;
        p=p.parent_path();
    }
}
fs::path resolve(fs::path module) {
    // VISE copies watched plugins into plugins/.vise-hot before loading them.
    if(!safe_path(module)) return {};
    fs::path parent=module.parent_path();
    const std::wstring leaf=module.filename().wstring();
    if(!_wcsicmp(parent.filename().c_str(),L".vise-hot")){
        constexpr std::wstring_view prefix=L"GBWGrid10.";
        const auto suffix=L"."+std::to_wstring(GetCurrentProcessId())+L".asi";
        if(leaf.size()<=prefix.size()+suffix.size() || _wcsnicmp(leaf.c_str(),prefix.data(),prefix.size()) ||
           _wcsicmp(leaf.c_str()+leaf.size()-suffix.size(),suffix.c_str())) return {};
        auto generation=leaf.substr(prefix.size(),leaf.size()-suffix.size()-prefix.size());
        if(generation[0]=='0' || generation.find_first_not_of(L"0123456789")!=std::wstring::npos) return {};
        parent=parent.parent_path();
    } else if(_wcsicmp(leaf.c_str(),L"GBWGrid10.asi")) return {};
    if(_wcsicmp(parent.filename().c_str(),L"plugins") ||
       GetFileAttributesW((parent.parent_path()/L"game_scarlett_master.exe").c_str())!=INVALID_FILE_ATTRIBUTES) return {};
    auto asset=parent/L"GBWAssets"/L"grid"/filename;
    if(!safe_path(asset) || asset.u8string().size()>kStreamMaxPathBytes) return {};
    return asset;
}
fs::path imagePath(HMODULE module) {
    wchar_t path[1024]{};
    DWORD len=GetModuleFileNameW(module,path,DWORD(std::size(path)));
    return !len || len>=std::size(path) ? fs::path{} : fs::path(path);
}
fs::path source(fs::path& hot) {
    HMODULE module=nullptr;
    if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
        reinterpret_cast<LPCWSTR>(&source),&module)) return {};
    const auto path=imagePath(module);
    auto file=resolve(path);
    if(!file.empty() && path.parent_path().filename()==L".vise-hot") hot=path.parent_path();
    return file;
}
struct File {
    HANDLE file=INVALID_HANDLE_VALUE;
    File()=default;
    File(const File&)=delete;
    void close() {if(file!=INVALID_HANDLE_VALUE) CloseHandle(std::exchange(file,INVALID_HANDLE_VALUE));}
    ~File() {close();}
    bool open(const fs::path& path,DWORD size=expectedSize,const unsigned char* expected=expectedHash) {
        if(path.empty()||!safe_path(path)) return false;
        file=CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,
                         FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_SEQUENTIAL_SCAN,nullptr);
        if(file==INVALID_HANDLE_VALUE) return false;
        BY_HANDLE_FILE_INFORMATION info{};
        if(!GetFileInformationByHandle(file,&info) || info.nNumberOfLinks!=1 ||
           (info.dwFileAttributes&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DIRECTORY))||
           info.nFileSizeHigh||info.nFileSizeLow!=size) return false;
        std::vector<unsigned char> data(size);
        DWORD n=0;
        if(!ReadFile(file,data.data(),DWORD(data.size()),&n,nullptr) || n!=data.size() ||
           (size==expectedSize && memcmp(data.data(),"RBF0",4))) return false;
        BCRYPT_ALG_HANDLE alg=nullptr;
        unsigned char hash[32]{};
        if(BCryptOpenAlgorithmProvider(&alg,BCRYPT_SHA256_ALGORITHM,nullptr,0)<0) return false;
        auto status=BCryptHash(alg,nullptr,0,data.data(),n,hash,sizeof hash);
        BCryptCloseAlgorithmProvider(alg,0);
        return status>=0 && !memcmp(hash,expected,sizeof hash);
    }
};
// VISE serializes dispatch and generation changes. Removing a watched file
// does not end its callbacks. Ask only the exact previous GBW build to end
// its own tick through its idempotent shutdown export. It retains its mapped
// module and VISE context. The title owns the already-bound stream slot.
constexpr unsigned char previousHash[32]={
    0x05,0x15,0xd6,0xd3,0x65,0xf7,0xea,0x17,0x58,0xd2,0xd3,0xd4,0xe7,0x74,0x24,0x9e,
    0x13,0x03,0xc1,0x82,0x0b,0xe0,0x2d,0x04,0x2b,0xb5,0x32,0x63,0x75,0x32,0xb5,0xf7
};
enum class Previous { Absent, Refused, Requested };
Previous retirePrevious(const fs::path& hot) {
    if(hot.empty()) return Previous::Absent;
    if(!safe_path(hot) || hot.filename()!=L".vise-hot" || hot.parent_path().filename()!=L"plugins")
        return Previous::Refused;
    constexpr std::wstring_view prefix=L"GBWGrid9.";
    const auto suffix=L"."+std::to_wstring(GetCurrentProcessId())+L".asi";
    std::error_code ec;
    HMODULE prior=nullptr;
    fs::path found;
    for(fs::directory_iterator it(hot,ec),end; !ec && it!=end;it.increment(ec)){
        const auto& p=it->path();
        const auto name=p.filename().wstring();
        if(!name.starts_with(prefix) || !name.ends_with(suffix) ||
           name.size()<=prefix.size()+suffix.size()) continue;
        const auto gen=name.substr(prefix.size(),name.size()-prefix.size()-suffix.size());
        if(gen[0]=='0' || gen.size()>20 || gen.find_first_not_of(L"0123456789")!=std::wstring::npos) continue;
        HMODULE mapped=GetModuleHandleW(p.c_str());
        if(!mapped) continue;
        if(prior || !safe_path(p) || imagePath(mapped)!=p) return Previous::Refused;
        prior=mapped;
        found=p;
    }
    if(ec) return Previous::Refused;
    if(!prior) return Previous::Absent;
    File verified;
    if(!verified.open(found,583168,previousHash)) return Previous::Refused;
    auto end=GetProcAddress(prior,"vise_plugin_shutdown");
    HMODULE owner=nullptr;
    if(!end || reinterpret_cast<uintptr_t>(end)!=reinterpret_cast<uintptr_t>(prior)+0x34d0 ||
       !GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           reinterpret_cast<LPCWSTR>(end),&owner) || owner!=prior ||
       imagePath(owner)!=found || !safe_path(found)) return Previous::Refused;
    std::bit_cast<vise_plugin_shutdown_fn>(end)(nullptr);
    return Previous::Requested;
}
bool executable(uintptr_t address,uintptr_t base) {
    MEMORY_BASIC_INFORMATION mbi{};
    return address>=base && address-base<nativeSize &&
        VirtualQuery(reinterpret_cast<void*>(address),&mbi,sizeof mbi)!=0 &&
        mbi.State==MEM_COMMIT && (mbi.Protect&(PAGE_GUARD|PAGE_NOACCESS))==0u &&
        (mbi.Protect&(PAGE_EXECUTE_READ|PAGE_EXECUTE_READWRITE|PAGE_EXECUTE_WRITECOPY))!=0u;
}
struct Live {
    uintptr_t base=0;
    const char* path=nullptr;
    bool profiled=false;
    uint32_t pool=UINT32_MAX, slot=kInvalidLocalSlot, original=UINT32_MAX;
    bool compatible() {
        if(profiled) return true;
        if(base<0x10000u || base>0x7fffffff0000ull-nativeSize) return false;
        for(auto& e:expectedCode){
            uint8_t bytes[16]{};
            if(!executable(base+e.rva,base) || !safe_read_bytes(base+e.rva,bytes,sizeof bytes) ||
               memcmp(bytes,e.bytes,sizeof bytes)) return false;
        }
        for(auto& e:expectedRaw){
            uintptr_t p=0;
            if(!safe_read_ptr(base+kRvaRawStreamerVtable+e.slot,p)||p!=base+e.rva||!executable(p,base)) return false;
        }
        profiled=true;
        return true;
    }
    bool lookup(uint32_t& local,uint32_t& index) {
        auto fn=addr_to_fn<GetStreamingModuleFn>(base+kRvaGetStreamingModuleByTypeId);
        auto module=fn(type);
        uintptr_t table=0,method=0;
        if(!module || !safe_read_ptr(reinterpret_cast<uintptr_t>(module),table) || table<base ||
           table-base>=nativeSize || !safe_read_ptr(table+kModVtableOffFindSlot,method) || !executable(method,base) ||
           !safe_read_ptr(table+kModVtableOffUsesHash64,method) || !executable(method,base) ||
           addr_to_fn<ModUsesHash64Fn>(method)(module)!=0u) return false;
        const uintptr_t ptr=reinterpret_cast<uintptr_t>(module);
        uint32_t first{}, capacity{}, currentPool{}, packed{};
        uintptr_t finder{};
        if(method!=base+0x4810u || !safe_read_ptr(table+kModVtableOffFindSlot,finder) ||
           finder!=base+0x2221190u ||
           !safe_read_u32(ptr+kModOffBaseIndex,first) || !safe_read_u32(ptr+kModOffPoolId,currentPool) ||
           !safe_read_u32(ptr+0x10u,capacity) ||
           !seh_find_existing_slot(fn,addr_to_fn<MakeStrIndexFn>(base+kRvaMakeStrIndex),
                                    type,titleKey,titleKey64,&packed,&index) ||
           fn(type)!=module || !split_slot(packed,currentPool,first,capacity,index,local)) return false;
        if(slot!=kInvalidLocalSlot && (slot!=local || pool!=currentPool)) return false;
        pool=currentPool;
        slot=local;
        return true;
    }
    bool resource(uint32_t index) const {return slot_is_resource(base,index);}
    bool owner(uint32_t index,uint32_t& value) {
        value=UINT32_MAX;
        addr_to_fn<GetHandleFn>(base+kRvaGetHandle)(&value,index);
        if(original==UINT32_MAX) original=value;
        return value!=UINT32_MAX;
    }
    bool is_loaded(uint32_t index,bool& loaded) const {
        return seh_check_is_loaded(addr_to_fn<IsLoadedFn>(base+kRvaIsLoaded),index,&loaded);
    }
    bool matches(uint32_t handle) const {
        StreamAssetMeta m{};
        return seh_query_collection_asset(addr_to_fn<GetCollectionFn>(base+kRvaGetCollection),base,handle,&m,true)
            && m.file_type_id==type && m.hash32==titleKey && !m.is_resource
            && (handle<kInvalidRawEntryIndex || m.hash64==titleKey64);
    }
    bool is_target_archive(uint32_t owner) const {return (owner>>16u)!=0u && matches(owner);}
    bool known_raw(uint32_t owner) const {return owner<kInvalidRawEntryIndex && matches(owner);}
    bool bind(uint16_t& raw,StreamAssetMeta& info) const {
        void* streamer=nullptr;
        uintptr_t table=0;
        return read_verified_raw_streamer(base,streamer,table) &&
            seh_bind_raw_file(streamer,table,path,&raw,&info);
    }
    bool replace(uint32_t index,uint16_t raw) const {
        return seh_replace_object_handle(addr_to_fn<SetObjectHandleFn>(base+kRvaSetObjectHandle),
            addr_to_fn<SetResourceFlagFn>(base+kRvaSetResourceFlag),index,raw,0u);
    }
};
struct Run {
    const vise_host_api_v1* api=nullptr;
    std::string path;
    fs::path hot;
    File file;
    State state{};
    Live live{};
    uint64_t next=0;
    int last=-1;
    bool done=false;
    vise_handle_t tick{};
    void* token{};
    void record(Result result){
        if(last==int(result)) return;
        last=int(result);
        char buf[512]{};
        if(result==Bound || result==Existing) {
            std::snprintf(buf,sizeof buf,"GBWGrid10: source pid=%lu pool=%u local=%u previous=0x%08X",
                          GetCurrentProcessId(),live.pool,live.slot,live.original);
            vise::Host(api).log(VISE_LOG_INFO,buf);
        }
        std::snprintf(buf,sizeof buf,"GBWGrid10: %s pid=%lu key=35659497 typeId=11 strIdx=%u rawIdx=%u rsc=0 file=%s",
            state_name(result),GetCurrentProcessId(),state.index,unsigned(state.raw),path.c_str());
        vise::Host(api).log(result==Verified||result==Loaded||pending(result)?VISE_LOG_INFO:VISE_LOG_WARN,buf);
        if(result==Verified) {
            file.close();
            // The last-result check guarantees one handoff after readback.
            Previous previous=Previous::Refused;
            try {previous=retirePrevious(hot);} catch(...) {}
            if(previous!=Previous::Absent)
                vise::Host(api).log(previous==Previous::Requested?VISE_LOG_INFO:VISE_LOG_WARN,
                    previous==Previous::Requested?"GBWGrid10: requested verified GBWGrid9 handoff":
                        "GBWGrid10: declined unverified GBWGrid9 handoff");
        }
        else if(!pending(result)){done=true; file.close();}
    }
};
std::mutex gate;
std::unique_ptr<Run> current;
uintptr_t generation=0;
static int advance(void* ptr) {
    auto& r=*static_cast<Run*>(ptr);
    return int(r.last==int(Verified) ? observe(r.live,r.state) : attempt(r.live,r.state));
}
void VISE_CALL tick(void* user,double) noexcept {
    std::lock_guard lock(gate);
    if(!current || user!=current->token || current->done) return;
    auto& r=*current;
    uint64_t now=GetTickCount64();
    if(now<r.next)return;
    r.next=now+500;
    // VISE 1.1.0 target_image reads its cached session identity. Reject a
    // changed provider before entering even the cheap guarded observation.
    vise_target_image_info_v1 image{};
    image.size=sizeof image;
    if(r.api->target_image(r.api->ctx,&image)!=VISE_OK || !image.base_address){
        r.record(r.state.submitted?ReadbackFailed:Waiting);return;
    }
    if(image.image_size!=nativeSize||image.coff_timestamp!=stamp||!image.build.data||image.build.len!=7||
       memcmp(image.build.data,"1.0.2.1",7)||(r.live.base&&r.live.base!=image.base_address)){
        r.record(Unsupported);return;
    }
    r.live.base=image.base_address;
    r.live.path=r.path.c_str();
    int result=guarded(&advance,&r);
    r.record(result<0?Fault:Result(result));
    if(result==Bound||result==Existing) r.next=now+1;
    if(result==Verified) r.next=now+observationMs;
    if(result==Busy||result==Missing) r.next=now+1500;
}
}
VISE_PLUGIN_ENTRY(const vise_host_api_v1* api,vise_plugin_info_v1* info) {
    using namespace gbw;
    if(!vise_host_compatible(api))return VISE_ERR_ABI_MISMATCH;
    if(!api->register_tick||!api->unregister_tick||!api->target_image||!api->log||!info)return VISE_ERR_INVALID_ARG;
    try{
        std::lock_guard lock(gate);
        if(current)return VISE_ERR_ALREADY_REGISTERED;
        auto r=std::make_unique<Run>();
        r->api=api;
        auto file=source(r->hot);
        if(!r->file.open(file)){
            vise::Host(api).log(VISE_LOG_WARN,"GBWGrid10: private grid missing, linked or wrong SHA-256");
            return VISE_ERR_NOT_SUPPORTED;
        }
        auto bytes=file.u8string();
        r->path.assign(bytes.begin(),bytes.end());
        auto st=vise::fill_info(info,"GBWGrid10",version,"Grand Bird Watch");
        if(st!=VISE_OK)return st;
        // GBWGrid10 is an additive hot companion for an existing GBWGrid
        // install. Verify the baseline installation predates this session.
        auto original=file.parent_path().parent_path().parent_path()/L"GBWGrid.asi";
        FILETIME start{},finish{},kernel{},user{};
        WIN32_FILE_ATTRIBUTE_DATA attrs{};
        if(!safe_path(original) || !GetFileAttributesExW(original.c_str(),GetFileExInfoStandard,&attrs)
            || !GetProcessTimes(GetCurrentProcess(),&start,&finish,&kernel,&user))
            return VISE_ERR_UNAVAILABLE;
        if(CompareFileTime(&attrs.ftCreationTime,&start)>0 || CompareFileTime(&attrs.ftLastWriteTime,&start)>0){
            vise::Host(api).log(VISE_LOG_INFO,"GBWGrid10: standby, installed after process start; progress slot untouched");
            return VISE_OK;
        }
        if(generation==UINTPTR_MAX)return VISE_ERR_UNAVAILABLE;
        r->token=reinterpret_cast<void*>(++generation);
        st=api->register_tick(api->ctx,&tick,r->token,&r->tick);
        if(st!=VISE_OK)return st;
        if(!vise_handle_valid(r->tick))return VISE_ERR_UNAVAILABLE;
        current=std::move(r);
        char msg[96]{};
        std::snprintf(msg,sizeof msg,"GBWGrid10: armed %s pid=%lu",version,GetCurrentProcessId());
        vise::Host(api).log(VISE_LOG_INFO,msg);
        return VISE_OK;
    } catch(...) {return VISE_ERR_INTERNAL;}
}
VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1* host) {
    std::unique_ptr<gbw::Run> old;
    {
        std::lock_guard lock(gbw::gate);
        old=std::move(gbw::current);
    }
    // Drain without holding the lock. Neither an old callback nor a recycled
    // heap address can accidentally submit work for a new generation.
    if(!old) return;
    auto api=vise::Host(host?host:old->api);
    auto status=api.unregister_tick(old->tick);
    char msg[96]{};
    std::snprintf(msg,sizeof msg,"GBWGrid10: retired pid=%lu status=%d",GetCurrentProcessId(),int(status));
    api.log(status==VISE_OK?VISE_LOG_INFO:VISE_LOG_WARN,msg);
}
