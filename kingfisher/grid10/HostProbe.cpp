#undef NDEBUG
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <vise.h>
#include <cassert>
#include <bit>
#ifdef NDEBUG
#error assertions required
#endif
#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>
#include "grid.cpp"
namespace fs=std::filesystem;
struct Host{
    vise_tick_fn tick{};
    void* token{};
    int registers{},retired{},queries{};
    int profile=0;
    bool reject=false, invalid=false;
    std::vector<std::string> messages;
    bool has(const std::string& s)const {return !messages.empty()&&messages.back().starts_with("GBWGrid10: "+s);}
    static void log(void *ctx,vise_log_level_t,vise_str_view_t msg){
        auto& h=*static_cast<Host*>(ctx);
        h.messages.emplace_back(msg.data,msg.len);
    }
    static vise_status_t reg(void *ctx,vise_tick_fn fn,void *user,vise_handle_t* result){
        auto& h=*static_cast<Host*>(ctx);
        assert(fn && user && result);
        if(h.reject)return VISE_ERR_NOT_SUPPORTED;
        if(h.invalid)return VISE_OK;
        result->id=12;result->generation=++h.registers;
        h.tick=fn;h.token=user;
        return VISE_OK;
    }
    static vise_status_t unreg(void *ctx,vise_handle_t slot){
        auto& h=*static_cast<Host*>(ctx);
        assert(slot.id==12&&slot.generation==unsigned(h.registers));
        h.retired++;
        // VISE may drain a callback during unregistration.
        h.tick(h.token,0.1);
        return VISE_OK;
    }
    static vise_status_t target(void *ctx,vise_target_image_info_v1* out){
        auto& h=*static_cast<Host*>(ctx);
        assert(out&&out->size==sizeof *out);
        ++h.queries;
        if(!h.profile)return VISE_ERR_UNAVAILABLE;
        out->base_address=1;
        out->coff_timestamp=(h.profile==1?0u:0x6af783d4u);
        out->image_size=(h.profile==2?0x0b06d000ull:0x0b073000ull);
        out->build={(h.profile==3?"1.0.2.2":"1.0.2.1"),7};
        return VISE_OK;
    }
    vise_host_api_v1 api{};
    Host(){
        api.size=sizeof api;api.abi_major=VISE_ABI_MAJOR;api.abi_minor=VISE_ABI_MINOR;
        api.ctx=this;api.log=log;api.register_tick=reg;api.unregister_tick=unreg;api.target_image=target;
    }
};
struct Plugin {
    HMODULE lib;
    vise_plugin_entry_fn init;
    vise_plugin_shutdown_fn end;
    explicit Plugin(fs::path path){
        lib=LoadLibraryW(path.c_str());
        if(!lib)std::fprintf(stderr,"LoadLibrary failure %lu\n",GetLastError());
        assert(lib);
        init=std::bit_cast<vise_plugin_entry_fn>(GetProcAddress(lib,"vise_plugin_init"));
        end=std::bit_cast<vise_plugin_shutdown_fn>(GetProcAddress(lib,"vise_plugin_shutdown"));
        assert(init&&end);
    }
    ~Plugin(){assert(FreeLibrary(lib));}
};
void exercise(const fs::path& file,const fs::path& asset,bool usable) {
    Plugin p(file);
    Host h;
    vise_plugin_info_v1 info{};
    if(!usable){
        assert(p.init(&h.api,&info)==VISE_ERR_NOT_SUPPORTED&&h.has("private grid missing, linked or wrong SHA-256"));
        assert(!h.registers&& !h.queries);
        return;
    }
    assert(p.init(nullptr,&info)==VISE_ERR_ABI_MISMATCH);
    h.api.size--;
    assert(p.init(&h.api,&info)==VISE_ERR_ABI_MISMATCH);
    h.api.size++;h.api.abi_minor--;
    assert(p.init(&h.api,&info)==VISE_ERR_ABI_MISMATCH);
    h.api.abi_minor++;h.api.unregister_tick=nullptr;
    assert(p.init(&h.api,&info)==VISE_ERR_INVALID_ARG);
    h.api.unregister_tick=Host::unreg;
    assert(p.init(&h.api,nullptr)==VISE_ERR_INVALID_ARG);
    h.reject=true;
    assert(p.init(&h.api,&info)==VISE_ERR_NOT_SUPPORTED);
    h.reject=false;h.invalid=true;
    assert(p.init(&h.api,&info)==VISE_ERR_UNAVAILABLE);
    h.invalid=false;
    for(int i=0;i<10;++i) {
        auto previous=h.token;
        h.profile=i%5;
        int calls=h.queries;
        int r=p.init(&h.api,&info);
        if(r!=VISE_OK)std::fprintf(stderr,"init failed: %d, %s\n",r,h.messages.empty()?"no message":h.messages.back().c_str());
        assert(r==VISE_OK && info.size==sizeof info);
        assert(std::string(info.name.data,info.name.len)=="GBWGrid10"&&std::string(info.version.data,info.version.len)=="1.1.0+tequila.10");
        assert(h.has("armed 1.1.0+tequila.10 pid="+std::to_string(GetCurrentProcessId())));
        assert(h.tick && h.token && h.token!=previous && h.registers==i+1);
        assert(p.init(&h.api,&info)==VISE_ERR_ALREADY_REGISTERED);
        HANDLE writer=CreateFileW(asset.c_str(),GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_EXISTING,0,nullptr);
        assert(writer==INVALID_HANDLE_VALUE&&GetLastError()==ERROR_SHARING_VIOLATION);
        h.tick(previous,0.2);
        assert(h.queries==calls);
        h.tick(h.token,0.2);
        assert(h.queries==calls+1 && h.has(h.profile?"unsupported pid=":"waiting pid="));
        h.tick(h.token,0.2);
        assert(h.queries==calls+1);
        p.end(&h.api);p.end(&h.api);
        h.tick(h.token,0.2);
        assert(h.has("retired pid=") && h.retired==i+1 && h.queries==calls+1);
        writer=CreateFileW(asset.c_str(),GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_EXISTING,0,nullptr);
        assert(writer!=INVALID_HANDLE_VALUE);CloseHandle(writer);
    }
}
// Load the actual two candidates in the same isolated mock VISE lifetime.
// Supply only the final readback status to the exact production Run::record
// path linked into this probe. Neither module is given a real target image.
void handoff(const fs::path& hot,const fs::path& newer) {
    const auto base=hot.parent_path().parent_path();
    const auto id=std::to_string(GetCurrentProcessId());
    const auto oldPath=hot/("GBWGrid9.20."+id+".asi");
    assert(gbw::retirePrevious({})==gbw::Previous::Absent);
    assert(gbw::retirePrevious(base)==gbw::Previous::Refused);
    for(int trial=0;trial<5;trial++) {
        if(trial==2) fs::create_hard_link(base/"previous.asi",oldPath);
        else fs::copy_file(base/(trial==1?"different.asi":"previous.asi"),oldPath);
        assert(gbw::retirePrevious(hot)==gbw::Previous::Absent); // disk only
        {
            Plugin old(oldPath), replacement(newer);
            Host a,b;
            vise_plugin_info_v1 info9{}, info10{};
            assert(old.init(&a.api,&info9)==VISE_OK && replacement.init(&b.api,&info10)==VISE_OK);
            assert(std::string(info9.name.data,info9.name.len)=="GBWGrid9" && a.registers==1);
            assert(std::string(info10.name.data,info10.name.len)=="GBWGrid10" && b.registers==1);
            a.tick(a.token,0.1);
            b.tick(b.token,0.1);
            gbw::Run simulated;
            simulated.api=&b.api;
            simulated.hot=trial==3?hot.parent_path():hot;
            simulated.live.original=4304;
            simulated.live.pool=7;
            simulated.live.slot=280;
            simulated.state={316633,4304,true};
            simulated.record(gbw::Existing);
            assert(a.retired==0 && b.retired==0);
            simulated.record(trial==4?gbw::ReadbackFailed:gbw::Verified);
            const auto count=b.messages.size();
            simulated.record(trial==4?gbw::ReadbackFailed:gbw::Verified);
            assert(b.messages.size()==count && b.retired==0);
            assert(GetModuleHandleW(oldPath.c_str())==old.lib && GetModuleHandleW(newer.c_str())==replacement.lib);
            if(trial==0){
                assert(a.retired==1 && b.has("requested verified GBWGrid9 handoff"));
                assert(a.messages.back().starts_with("GBWGrid9: retired pid="+id+" status=0"));
                int queries=a.queries;
                a.tick(a.token,0.1);
                assert(a.queries==queries);
            } else {
                assert(a.retired==0);
                if(trial!=4) assert(b.has("declined unverified GBWGrid9 handoff"));
            }
            old.end(nullptr);
            old.end(&a.api);
            assert(a.retired==1 && b.retired==0);
            replacement.end(&b.api);
            assert(b.retired==1);
        }
        assert(fs::remove(oldPath));
    }
    puts("PASS real GBWGrid9 and GBWGrid10 coexist, verified handoff once, re-shutdown harmless; wrong SHA, hardlink, directory and failed readback leave old tick untouched");
}
int main(){
    fs::path dir=fs::current_path();
    auto plugins=dir/"plugins";
    auto candidate=plugins/"GBWGrid10.asi";
    auto asset=plugins/"GBWAssets/grid/progressdataset_core_kf_w94sfza.zmt";
    auto reference=dir/"pristine.zmt";
    assert(dir.filename().wstring().starts_with(L"mock-") && fs::exists(reference) && !fs::exists(asset));
    exercise(candidate,asset,false);
    fs::create_hard_link(reference,asset);
    exercise(candidate,asset,false);
    assert(fs::remove(asset));
    fs::copy_file(dir/"corrupt.zmt",asset);
    exercise(candidate,asset,false);
    assert(fs::remove(asset));
    fs::copy_file(reference,asset);
    puts("PASS missing, hardlink and mismatched SHA with same size and RBF0 magic");
    exercise(candidate,asset,true);
    puts("PASS direct GBWGrid10.asi loading and ten generations with ABI mismatch, failed register, delayed host, wrong profile, stale callback and cleanup");
    auto hot=plugins/".vise-hot";
    auto name=[&](std::string gen,DWORD pid){return hot/("GBWGrid10."+gen+"."+std::to_string(pid)+".asi");};
    for(auto bad:{name("a",GetCurrentProcessId()),name("2",GetCurrentProcessId()+1),hot/"GBWGrid10.asi"}){
        fs::copy_file(candidate,bad);
        exercise(bad,asset,false);
    }
    auto good=name("7",GetCurrentProcessId());
    fs::copy_file(candidate,good);
    exercise(good,asset,true);
    puts("PASS .vise-hot generation/PID checks, ten generations, shutdown drain, asset lock release");
    handoff(hot,good);
}
