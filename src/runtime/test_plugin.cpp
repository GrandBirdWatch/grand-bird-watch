// Exercise the actual .asi export, host registration and automatic path in a fake VISE host.
#define main test_controller
#include "test.cpp"
#undef main
static vise_script_fn script;
static vise_key_fn keyboard;
static vise_hud_fn hud;
static unsigned clockMs;
static void* testFiber;
static bool menuReady;
static bool slotReady;
static bool lmb,teq;
static uint64_t reportedSize;
static uint32_t reportedTimestamp=0x6af783d4u;
static bool colorReady,providerLost,voiceReady,voiceClosed;
static bool dropModel,blocked;
static void* colorObserver;
static vise_event_fn readback;
static unsigned char* fixture;
static unsigned char* birdRecord;
using Pools=kf::HeronPools;
using Def=kf::BirdDefinition;
static constexpr unsigned shared=std::size(Pools::targets);
static_assert(shared==10);
static Def::Record sparrowDef{},robinDef{},movedRobin{};
static const Def::Record* liveRobin=&robinDef;
static uint64_t existingModel{};
static const uint64_t* stockLookup(uint32_t key) {
    if(key==Def::sparrow) return &sparrowDef.name;
    if(key==Def::robin) return liveRobin?&liveRobin->name:nullptr;
    return key==Def::king && existingModel ? &existingModel : nullptr;
}
static Def::Lookup resolveBird=stockLookup;
static struct {
    unsigned char registry[96]{};
    Pools::Copy stock[shared]{};
    uintptr_t slots[shared]{};
    struct Pair {uint32_t id,index;} pairs[shared]{};
    bool reject{},logged{};
    void verify(bool patched) const {
        for(unsigned i=0;i<shared;++i) {
            const auto& src=stock[i];
            if(!patched) {assert(slots[i]==uintptr_t(&src));continue;}
            auto& group=*reinterpret_cast<const Pools::Group*>(slots[i]);
            assert(group.id==src.group.id && group.count==src.group.count+1);
            auto members=reinterpret_cast<const Pools::Entry*>(group.entries);
            assert(!memcmp(members,src.members,src.group.count*sizeof(*members)));
            auto expected=stock[0].members[0];
            expected.key=Def::king;
            expected.modelName=kf::model;
            assert(!memcmp(members+src.group.count,&expected,sizeof(expected)));
        }
    }
} population;
// Data-only fixture for the same 0 -> 23 relocation as tests/vise.cpp.
// Exercise the compiled menu helper, not the fake spawn methods in test.cpp.
static void makeRunnerImage() {
    fixture=static_cast<unsigned char*>(VirtualAlloc(nullptr,reportedSize,MEM_RESERVE,PAGE_NOACCESS));
    assert(fixture);
    auto page=[](size_t offset) {
        auto ptr=fixture+offset;
        assert(VirtualAlloc(ptr,128,MEM_COMMIT,PAGE_READWRITE));
        return ptr;
    };
    page(0x6e08b2c);
    // Eight entries in the live model bucket. Use a short chain with a decoy.
    using namespace kf;
    const auto table=DebugScale::table;
    const auto pool=DebugScale::pool;
    auto addr=[](const void *p){return uintptr_t(p);};
    auto put=[](unsigned char* p,auto value){memcpy(p,&value,sizeof value);};
    auto& pop=population;
    sparrowDef.key=sparrowDef.identity=Def::sparrow;
    sparrowDef.name=Def::houseModel;
    sparrowDef.settings[74]=53;
    robinDef.key=robinDef.identity=Def::robin;
    robinDef.name=Def::robinModel;
    robinDef.settings[74]=81;
    put(page(HeronPools::registry),addr(pop.registry));
    put(pop.registry+0x20,addr(pop.slots));
    put(pop.registry+0x38,addr(pop.pairs));
    put(pop.registry+0x40,uint16_t(shared));
    for(U i=0;i<shared;++i) {
        auto& src=pop.stock[i];
        auto& g=src.group;
        g.id=Pools::targets[i].id;
        g.count=g.capacity=Pools::targets[i].count;
        auto* rows=src.members;
        g.entries=addr(rows);
        for(U j=0;j<g.count;++j) {
            rows[j].weight=1.f;
            rows[j].key=Pools::targets[i].keys[j];
            if(rows[j].key==Def::sparrow) rows[j].modelName=Def::houseModel;
        }
        pop.pairs[i]={g.id,i};
        pop.slots[i]=addr(&g);
    }
    std::sort(std::begin(pop.pairs),std::end(pop.pairs),[](auto a,auto b){return a.id<b.id;});
    auto bucket=page(table+8+(model%10007)*88);
    auto keys=page(0x24000),ids=page(0x25000),entries=page(0x26000),bits=page(0x27000);
    birdRecord=page(0x28000);
    put(page(table)+4,10007u);
    put(bucket+4,2u);put(bucket+8,addr(keys));put(bucket+24,addr(ids));
    put(keys+8,model);put(ids+4,5u);
    put(page(pool),addr(entries));put(fixture+pool+8,8u);
    put(fixture+pool+40,addr(bits));*bits=32;
    put(entries+40,addr(birdRecord));put(birdRecord,addr(fixture)+0x65053a0);
    put(birdRecord+0x60,model);put(birdRecord+0x68,0xe8649257u);
    put(birdRecord+0x218,0xab3ffdffu);put(birdRecord+0x220,model);
    put(birdRecord+0x1cc,1.f);put(birdRecord+0x1d0,.05f);
    if (lmb || teq) {
        // A native host retains the PE slot, without the VODKA redirect.
        put(fixture+0x6e08b2c,teq?0u:7u);
        return;
    }
    auto pin=page(0x381a110);
    auto release=page(0x205d410);
    auto stub=page(0x10040);
    memcpy(pin,"\x41\x57\x41\x56\x41\x54\x56\x57\x53\x48\x83\xec\x38\x48\x89\xd7\x8b\x05\x06\xea\x5e\x03\xe8",23);
    int32_t rel=int32_t(stub-(pin+27));
    memcpy(pin+23,&rel,4);
    memcpy(release,"\x41\x57\x41\x56\x41\x54\x56\x57\x53\x48\x83\xec\x28\x83\x39\x00\x48\x89\xce",19);
    memcpy(stub,"\x65\x48\x8b\x14\x25\x58\0\0\0\x48\x8d\x92\xb8\0\0\0\xc3",17);
}
static vise_status_t VISE_CALL dispatch(void* p,uint64_t h,vise_native_ctx_v1* c) {
    using namespace kf;
    if(h==Stream::IS_MODEL_VALID || h==Stream::IS_MODEL_A_PED) {
        assert(speciesModel(c->args[0]));
        c->returns[0]=!(dropModel && c->args[0]==species[2].hash);
        c->return_count=1;return VISE_OK;
    }
    if(h==N::POPULATION::GET_NUM_MODELS_IN_POPULATION_SET ||
       h==N::POPULATION::GET_PED_MODEL_NAME_IN_POPULATION_SET) {
        for(auto pair:population.pairs) if(pair.id==U(c->args[0])) {
            auto& group=*reinterpret_cast<Pools::Group*>(population.slots[pair.index]);
            if(h==N::POPULATION::GET_NUM_MODELS_IN_POPULATION_SET) c->returns[0]=group.count;
            else {
                const U index=U(c->args[1]);assert(index<group.count);
                auto key=reinterpret_cast<Pools::Entry*>(group.entries)[index].key;
                auto* name=resolveBird(key);
                c->returns[0]=name && !(population.reject && pair.index==shared-1)?*name:0;
            }
            c->return_count=1;return VISE_OK;
        }
        assert(false);
    }
    if(h==N::PLAYER::PLAYER_PED_ID) {
        memcpy(c->returns,&t.player,16);c->return_count=2;return VISE_OK;
    }
    if(h==N::MISC::GET_GAME_TIMER || h==N::CAMERA::IS_SCREEN_FADED_IN || h==N::ANIMSCENE::_IS_CUTSCENE_PLAYING) {
        c->returns[0]=(h==N::MISC::GET_GAME_TIMER?clockMs:h==N::CAMERA::IS_SCREEN_FADED_IN);
        c->return_count=1;return VISE_OK;
    }
    return fake(p,h,c);
}
static void WINAPI enter(void*) {script(nullptr);}
int main(int argc,char**argv) {
    setvbuf(stdout,nullptr,_IONBF,0);
    if(argc>2 && std::string_view(argv[argc-1])=="--blocked") {blocked=teq=true;--argc;}
    if (argc>2 && std::string_view(argv[argc-1])=="--teq") { teq=true; --argc; }
    if (argc>2 && std::string_view(argv[argc-1])=="--lmb") { lmb=true; --argc; }
    assert(argc==2 || argc==3);
    reportedSize=teq?0x0B073000u:lmb?190074880u:184995840u;
    auto dll=LoadLibraryA(argv[1]);assert(dll);
    auto init=reinterpret_cast<vise_plugin_entry_fn>(GetProcAddress(dll,"vise_plugin_init"));
    auto shutdown=reinterpret_cast<vise_plugin_shutdown_fn>(GetProcAddress(dll,"vise_plugin_shutdown"));
    assert(init && shutdown);
    vise_host_api_v1 a{};a.size=sizeof a;a.abi_major=VISE_ABI_MAJOR;a.abi_minor=VISE_ABI_MINOR;
    makeRunnerImage();
    a.log=[](void*,vise_log_level_t,vise_str_view_t s){
        printf("%.*s\n",int(s.len),s.data);
        if(std::string_view(s.data,s.len).starts_with("Kingfisher: bird pools 10/10")) population.logged=true;
        if(std::string_view(s.data,s.len)=="Kingfisher: VISE debug menu ready") menuReady=true;
        if(std::string_view(s.data,s.len).find(teq?"spawn TLS slot 0 (Tequila PC) pid=":lmb?"spawn TLS slot 7 (LMB native) pid=":
                                               "spawn TLS slot 23 (Vodka) pid=")!=std::string_view::npos) slotReady=true;
        if(std::string_view(s.data,s.len)=="Kingfisher: plumage mask=FFF provider=serving") colorReady=true;
        if(std::string_view(s.data,s.len)=="Kingfisher: plumage mask=FFF provider=offline") providerLost=true;
        if(teq && std::string_view(s.data,s.len).starts_with("Kingfisher: Tequila ecology enabled"))colorReady=true;
        if(teq && std::string_view(s.data,s.len)=="Kingfisher: Tequila ecology paused")providerLost=true;
    };
    a.subscribe_event=[](void*,vise_str_view_t name,vise_event_fn fn,void* user,vise_handle_t* out) {
        assert(std::string_view(name.data,name.len)=="gbw:plumage");
        colorObserver=user;readback=fn;*out={5,1};return vise_status_t(VISE_OK);
    };
    a.read_log=[](void*,uint64_t after,vise_log_line_fn fn,void* user,uint64_t* last) {
        if(teq) {
            char tag[112];
            std::snprintf(tag,sizeof tag,"[gbw-textures] serving pid=%lu generation=%d",
                static_cast<unsigned long>(GetCurrentProcessId()),clockMs<25000?20:21);
            *last=after;
            auto put=[&](const char* text){fn(user,++*last,VISE_LOG_INFO,game::view(text));};
            if(clockMs>=23000 && clockMs<25000) put("[gbw-textures] standby: provider lost its pool handles");
            else {
                put(tag);
                put(R"([gbw-textures] served the chunk table of data\ttdb\peds\ttdb_peds_2_3.ttpf)");
                put(R"([gbw-textures] served the keys of data\ttdb\peds\ttdb_peds_2_3.ttpf)");
            }
            put("[vise-textures] standby: no .dgtex files");
            return vise_status_t(VISE_OK);
        }
        static constexpr const char* log[]={
            R"([vise-textures] swapped the chunk table of data\ttdb\peds\ttdb_peds_2_3.ttpf)",
            R"([vise-textures] served the keys of data\ttdb\peds\ttdb_peds_2_3.ttpf)",
            "[vise-textures] unloaded cleanly",
            "[vise-textures] standby: no .dgtex texture files in mods/textures (nothing hooked)"};
        *last=clockMs>=12000?4:2;
        for(auto i=after;i<*last;++i) fn(user,i+1,VISE_LOG_INFO,game::view(log[i]));
        return vise_status_t(VISE_OK);
    };
    a.emit_event=[](void*,vise_str_view_t name,vise_str_view_t payload,uint32_t) {
        if(std::string_view(name.data,name.len)=="gbw:bird_calls_7") {
            const auto data=std::string_view(payload.data,payload.len);
            if(data=="false") voiceClosed=true;
            else if(data=="true" || data.size()==242) voiceReady=true;
            else assert(false);
        }
        if(std::string_view(name.data,name.len)=="gbw:tequila_pool") {
            assert(teq);
            const auto id=std::string_view(payload.data,payload.len);
            readback(colorObserver,game::view("gbw:plumage"),game::view("\"19#FFF\""));
            readback(colorObserver,game::view("gbw:plumage"),game::view("\"FFF\""));
            if(id=="\"20\"") readback(colorObserver,game::view("gbw:plumage"),game::view(blocked?"\"20#FFE\"":"\"20#FFF\""));
            else if(id=="\"21\"") readback(colorObserver,game::view("gbw:plumage"),game::view(blocked?"\"21#FEF\"":"\"21#FFF\""));
            else assert(id=="\"0\"");
        }
        if(std::string_view(name.data,name.len)=="gbw:pool") {
            assert(std::string_view(payload.data,payload.len)==(clockMs>=12000?"0":"1"));
            readback(colorObserver,game::view("gbw:plumage"),game::view("\"FFF\""));
        }
        return vise_status_t(VISE_OK);
    };
    a.invoke_native=dispatch;
    a.register_hook=[](void*,const vise_hook_desc_v1* d,vise_handle_t* out){
        assert(d->target_rva==0x1a3430 && d->expected_len==16 && resolveBird==stockLookup);
        *d->original=reinterpret_cast<void*>(stockLookup);
        resolveBird=reinterpret_cast<Def::Lookup>(d->detour);
        *out={4,1};return vise_status_t(VISE_OK);
    };
    a.unregister_hook=[](void*,vise_handle_t){
        resolveBird=stockLookup;return vise_status_t(VISE_OK);
    };
    a.query_capability=[](void*,vise_str_view_t,int32_t*p){*p=1;return vise_status_t(VISE_OK);};
    a.target_image=[](void*,vise_target_image_info_v1*p){
        p->base_address=uintptr_t(fixture);p->image_size=reportedSize;p->coff_timestamp=reportedTimestamp;
        return vise_status_t(VISE_OK);};
    a.register_script=[](void*,vise_script_fn f,void*,vise_handle_t*out){script=f;*out={1,1};return vise_status_t(VISE_OK);};
    a.register_key=[](void*,vise_key_fn f,void*,vise_handle_t*out){keyboard=f;*out={2,1};return vise_status_t(VISE_OK);};
    a.register_hud=[](void*,vise_hud_fn f,void*,vise_handle_t*out){hud=f;*out={3,1};return vise_status_t(VISE_OK);};
    a.is_menu_open=[](void*,int32_t*p){*p=0;return vise_status_t(VISE_OK);};
    a.script_wait=[](void*,double ms){clockMs+=ms>0?unsigned(ms):16;
        if(clockMs>29600) SwitchToFiber(testFiber);
        return vise_status_t(VISE_OK);};
    vise_plugin_info_v1 info{};
    ++reportedTimestamp;
    assert(init(&a,&info)==VISE_ERR_NOT_SUPPORTED && !script);
    --reportedTimestamp;
    reportedSize+=4096;
    assert(init(&a,&info)==VISE_ERR_NOT_SUPPORTED && !script);
    reportedSize-=4096;
    game::host=&a;
    a.target_image(nullptr,&game::image);
    kf::testDiscovery();
#ifdef GBW_TEQUILA_NATIVE
    testWildSpawn();
    if(teq) {
        using namespace kf;
        Plumage colors;
        colors.native=colors.subscribed=true;
        auto key=R"([gbw-textures] served the keys of data\ttdb\peds\ttdb_peds_2_3.ttpf)";
        auto table=R"([gbw-textures] served the chunk table of data\ttdb\peds\ttdb_peds_2_3.ttpf)";
        colors.observe("[gbw-textures] serving pid=0 generation=9");
        colors.observe(table);colors.observe(key);
        assert(colors.source!=Plumage::Serving);
        char tag[120];
        for(unsigned i=9;i<=10;++i) {
            std::snprintf(tag,sizeof tag,"[gbw-textures] serving pid=%lu generation=%u",static_cast<unsigned long>(GetCurrentProcessId()),i);
            colors.observe(tag);
            if(i==9) colors.observe(table);else colors.observe(key);
        }
        assert(colors.source!=Plumage::Serving);
        colors.observe(table);colors.observe(key);
        assert(colors.source==Plumage::Serving);
        Plumage::receive(&colors,{},game::view("\"9#FFF\""));
        assert(!colors.replied);
        Plumage::receive(&colors,{},game::view("\"10#FFF\""));
        dropModel=true;
        assert(!colors.ecology(0));
        dropModel=false;
        assert(colors.ecology(2000));
        assert(!colors.ecology(16000));
        colors.observe("[gbw-textures] unloaded cleanly");
        assert(!colors.replied && !colors.generation);
        puts("PASS foreign PID, split provider epochs, stale reply, invalid model, lease expiry, unload");
    }
#endif
    Pools missing{};
    missing.update(0);
    assert(!missing.verified && !strcmp(missing.info,"Kingfisher key unresolved"));
    population.verify(false);
    Def::connect();
    existingModel=Def::houseModel;
    missing.update(2000);
    assert(!missing.verified && !strcmp(missing.info,"Kingfisher key conflict"));
    population.verify(false);
    existingModel=0;
    Pools test{};
    liveRobin=nullptr;
    population.stock[3].members[0].weight=2.f;
    test.update(0);
    assert(!test.verified && !test.failures);
    population.verify(false);
    population.stock[3].members[0].weight=1.f;
    population.reject=true;
    test.update(2000);
    assert(!test.verified && test.failures==1);
    population.verify(false);
    population.reject=false;
    test.update(4000);
    population.verify(true);
    assert(!Def::blackbirdReady() && !resolveBird(kf::species[2].key));
    assert(resolveBird(Def::king) && resolveBird(kf::species[1].key) && resolveBird(kf::species[3].key));
    const auto firstSlot=population.slots[0];
    liveRobin=&robinDef;
    test.update(6000);
    assert(Def::blackbirdReady() && population.slots[0]==firstSlot);
    assert(resolveBird(Def::sparrow)==&sparrowDef.name && sparrowDef.name==Def::houseModel);
    assert(!resolveBird(0xfeed));
    for(auto& b:kf::species) assert(resolveBird(b.key) && *resolveBird(b.key)==b.hash);
    const auto* blackbird=reinterpret_cast<const Def::Record*>(uintptr_t(resolveBird(kf::species[2].key))-8);
    assert(blackbird->settings[74]==81 && blackbird->name==kf::species[2].hash);
    assert(resolveBird(Def::robin)==&robinDef.name && robinDef.name==Def::robinModel);
    auto* resolved=resolveBird(Def::king);
    assert(resolved && *resolved==kf::model);
    auto* copy=reinterpret_cast<const Def::Record*>(uintptr_t(resolved)-8);
    assert(copy->identity==Def::king && copy->key==Def::king && copy->settings[74]==53);
    auto original=population.slots[0];
    movedRobin=robinDef;movedRobin.settings[74]=82;
    liveRobin=&movedRobin;
    assert(!Def::blackbirdReady() && !resolveBird(kf::species[2].key));
    test.update(8000);
    assert(test.verified==shared && population.slots[0]==original);
    assert(Def::blackbirdReady() && blackbird->settings[74]==81);
    const auto* moved=reinterpret_cast<const Def::Record*>(uintptr_t(resolveBird(kf::species[2].key))-8);
    assert(moved->settings[74]==82);
    liveRobin=nullptr;
    test.update(10000);
    assert(!Def::blackbirdReady() && resolveBird(Def::king));
    liveRobin=&robinDef;
    test.update(12000);
    assert(Def::blackbirdReady() && population.slots[0]==original);
    puts("PASS delayed robin, replacement, disappearance, recovery and preserved live snapshots");
    Pools other{};
    other.update(12000);
    assert(other.verified==shared);
    other.restore();
    population.verify(true);
    assert(test.count(Pools::small)==13 && resolveBird(Def::sparrow)==&sparrowDef.name);
    population.slots[0]=uintptr_t(&population.stock[0]);
    test.update(14000);
    population.verify(true);
    test.update(16500);
    assert(test.verified==shared);
    population.verify(true);
    test.restore();
    Def::disconnect();
    assert(!resolveBird(Def::king) && *resolved==kf::model);
    puts("PASS additive row 13, key conflict, independent population identity, sparrow unchanged, detach");
    population.verify(false);
    population.logged=false;
    colorReady=providerLost=false;
    puts("PASS heron pool preflight, native readback failure rollback, retry, ownership and table refresh");
    assert(init(&a,&info)==VISE_OK && script && keyboard && hud);
    assert(slotReady);
#ifdef GBW_TEQUILA_NATIVE
    for(unsigned i=0;i<64;++i) for(unsigned mods=0;mods<16;++mods) {
        keyboard(nullptr,'K',1,mods);
        keyboard(nullptr,'K',0,mods);
    }
    puts("PASS rejected bad image and timestamp; dispatched 2048 old K shortcut events");
#endif
    puts(teq?"PASS Tequila PC 0x0B073000 TLS 0":lmb?"PASS LMB native image uses PE TLS slot 7":
             "PASS compiled VISE task slot follows Vodka relocation from 0 to 23");
    // Load the optional menu after Kingfisher, matching the runner's order.
    // Only use the registry export. Do not initialize its game overlay.
    HMODULE menuDll=argc==3?LoadLibraryA(argv[2]):nullptr;
    assert(argc==2 || menuDll);
    testFiber=ConvertThreadToFiber(nullptr);
    auto child=CreateFiber(0,enter,nullptr);
    assert(testFiber && child);
    SwitchToFiber(child);
    DeleteFiber(child);
    auto scale=[](){float f;memcpy(&f,birdRecord+0x1cc,4);return f;};
    assert(scale()==1.f);
    printf("telemetry: %u starts, %u manual, %u exits, %u visible, %u deletes, %u requests, %u releases, %u prop\n",
        unsigned(kf::t.starts),unsigned(kf::t.spawn),unsigned(kf::t.exits),unsigned(kf::t.fishVisible),unsigned(kf::t.deletes),
        unsigned(kf::t.fishRequests),unsigned(kf::t.releases),unsigned(bool(kf::t.prop)));
    if(blocked) {
        assert(!colorReady && !population.logged && !kf::t.spawn && !kf::t.fishRequests);
        population.verify(false);
        shutdown(&a);
        if(menuDll)FreeLibrary(menuDll);
        FreeLibrary(dll);
        assert(VirtualFree(fixture,0,MEM_RELEASE));
        puts("PASS blocked native partial plumage for 29.6 s, stock population retained");
        return 0;
    }
    assert(population.logged);
    assert(colorReady && providerLost);
    puts("PASS compiled ASI accepts current pool events and marks retained maps after VISE standby");
    assert(resolveBird(Def::king) && *resolveBird(Def::king)==kf::model);
    population.verify(true);
    assert(kf::t.initialScale>=.5f && kf::t.initialScale<=1.1f && kf::t.fishScale>0 && kf::t.fishScale<.5f);
    assert(kf::t.starts>=3 && !kf::t.spawn && !kf::t.exits && kf::t.fishVisible && kf::t.deletes==1 &&
           kf::t.fishRequests==1 && !kf::t.releases && !kf::t.prop);
    printf("PASS %.*s %.*s .asi entry + default callback\n",
            int(info.name.len),info.name.data,int(info.version.len),info.version.data);
    shutdown(&a);
    assert(!resolveBird(Def::king));
    population.verify(false);
    puts("PASS compiled heron pools preserve all stock rows, add once and restore on unload");
    assert(scale()==1.f);
#ifdef GBW_TEQUILA_NATIVE
    assert(voiceReady && voiceClosed);
    puts("PASS controller published Bird ID voice events and released the channel");
#else
    kf::DebugScale debug{};
    assert(!debug.enabled);
    debug.enabled=true;debug.sync(true);
    assert(scale()==10.f);
    debug.shutdown();
    assert(scale()==1.f);
    puts("PASS compiled 1x default, scale-relative prey, opt-in 10x and unload restoration");
#endif
    if(menuDll) {
        assert(menuReady);
        FreeLibrary(menuDll);
        puts("PASS installed VISE Menu accepted the compiled plugin page");
    }
    FreeLibrary(dll);
    assert(VirtualFree(fixture,0,MEM_RELEASE));
}
