#undef NDEBUG
#include "grid.cpp"
#include <cassert>
#include <bit>
#include <iostream>
#ifdef NDEBUG
#error Assertions must be enabled
#endif
// Local test fixture. No native image, VISE DLL, system process or game data.
namespace {
using namespace gbw;
constexpr auto key=0x35659497u;
uintptr_t methods[100]{}, rawMethods[100]{};
struct Synthetic {uintptr_t* methods;uint32_t origin;} fixture{methods,81000};
uint32_t writes{},tag{},incoming{},observedType{};
uint8_t is64{}, resourceFlag=1;
bool busy=true;
std::string last;
uint8_t mode(void* mod) {assert(mod==&fixture);return is64;}
void find(void* mod,uint32_t* local,const StreamingLookupKey* keyArg) {
    assert(mod==&fixture);assert(keyArg->pad==0);
    if(is64) assert(keyArg->kind==4u && keyArg->hash==titleKey64);
    else assert(keyArg->kind==3u && keyArg->hash==key);
    *local=(7u<<22)|111;
}
void* module(uint32_t typeId){observedType=typeId;return &fixture;}
uint32_t* strindex(uint32_t base,uint32_t* result,uint32_t local){assert(base==81000);*result=base+(local&kInvalidLocalSlot);return result;}
uint8_t check_busy(uint32_t index){assert(index==81111);return busy;}
uint16_t get_raw(void* raw,const char* file){assert(raw==rawMethods); assert(std::string_view(file)==filename);return 4;}
uint32_t filetype(void* self,uint32_t raw){assert(self==rawMethods&&raw==4);return 11;}
uint32_t hash32(void* self,uint32_t raw){assert(self==rawMethods&&raw==4);return key;}
uint64_t hash64(void* self,uint32_t raw){assert(self==rawMethods&&raw==4);return 0x04ee474ea4588f78ull;}
uint8_t resource(void* self,uint32_t raw){assert(self==rawMethods&&raw==4);return 0;}
void assign(uint32_t* index,uint32_t handle){assert(!busy&&*index==81111&&handle==4);writes++;tag=*index;incoming=handle;*index=0;}
void set_resource(uint32_t index,uint8_t rsc){assert(index==81111&&tag==index);resourceFlag=rsc;}
int fakeFault(void*){RaiseException(EXCEPTION_ACCESS_VIOLATION,0,0,nullptr);return 0;}
void capture(void*,vise_log_level_t,vise_str_view_t text){last.assign(text.data,text.len);}
int queries{};
vise_status_t target(void*,vise_target_image_info_v1*){++queries;return VISE_ERR_UNAVAILABLE;}
template<typename F> uintptr_t address(F f){return std::bit_cast<uintptr_t>(f);}
void run(){
   methods[0x10/8]=address(&find);
   methods[0xc8/8]=address(&mode);
   uint32_t local{},idx{};
   assert(seh_find_existing_slot(module,strindex,type,titleKey,titleKey64,&local,&idx));
   assert(observedType==11&&local==((7u<<22)|111)&&idx==81111);
   uint32_t n{}; assert(split_slot(local,7u,81000u,57000u,idx,n)&&n==111u);
   is64=1;
   assert(seh_find_existing_slot(module,strindex,type,titleKey,titleKey64,&local,&idx));
   bool loaded=false;
   assert(seh_check_is_loaded(check_busy,idx,&loaded)&&loaded);
   busy=false;
   assert(seh_check_is_loaded(check_busy,idx,&loaded)&&!loaded);
   rawMethods[0x2a8/8]=address(&get_raw);
   rawMethods[0x2b0/8]=address(&hash32);
   rawMethods[0x2b8/8]=address(&hash64);
   rawMethods[0x2c0/8]=address(&filetype);
   rawMethods[0x308/8]=address(&resource);
   StreamAssetMeta m{};
   uint16_t raw{};
   assert(seh_bind_raw_file(rawMethods,address(rawMethods),filename,&raw,&m)&&raw_valid(raw,m));
   assert(m.hash64==0x04ee474ea4588f78ull);
   assert(seh_replace_object_handle(assign,set_resource,idx,raw,0));
   assert(tag==idx&&writes==1&&resourceFlag==0&&incoming==4);
   assert(guarded(&fakeFault,nullptr)==-1);
   std::cout<<"PASS official #565 helper functions with synthetic callbacks: type/slot lookup, loaded, raw metadata, handle and resource, exception guard\n";
   vise_host_api_v1 api{};api.size=sizeof api;api.abi_major=1;api.abi_minor=10;
   api.log=capture;api.target_image=target;
   for(int i=0;i<2;++i){
        current=std::make_unique<Run>();
        current->api=&api;
        current->token=&api;
        queries=0;
        current->state.submitted=bool(i);
        tick(&api,.2);
        assert(current->done==bool(i) && queries==1);
        assert(last.starts_with(i?"GBWGrid10: readback_failed pid=":"GBWGrid10: waiting pid="));
        tick(&api,.2);
        assert(queries==1);
        current.reset();
   }
   std::cout<<"PASS unavailable provider waits without a deadline, pending write fails closed if provider disappears\n";
}
}
int main(){run();}
