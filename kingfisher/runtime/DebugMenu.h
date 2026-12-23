// Included inside kf after Controller. VISE owns the page and copies all text.
namespace menu {
using Api=vise_menu_ext_v1;
using Handle=vise_menu_ext_handle_t;
constexpr char id[]="kingfisher_debug";

// VISE can dispatch actions on the overlay thread. The game script consumes
// the bits, including keyboard requests, before reading or changing the world.
template<Command command> static void VISE_CALL request(void*) {
    if constexpr(command==Spawn) spawnClicks.fetch_add(1);
    else if constexpr(command==SpawnPerched) perchClicks.fetch_add(1);
    else commands.fetch_or(command);
}

constexpr const char* rates[]={"0.5x","1x","1.5x","2x","3x","4x","5x","6x","7x"};
static_assert(std::size(rates)==std::size(Habitat::rates));
static std::atomic<bool> more{};
static void VISE_CALL rateChanged(void*,int32_t index) {
    if(U(index)<std::size(rates)) Habitat::rateIndex.store(U(index));
}
static void VISE_CALL autoScanChanged(void*,int32_t enabled) {Habitat::autoScan.store(enabled!=0);}
static void VISE_CALL expanded(void*,int32_t enabled) {more.store(enabled!=0);}
struct Action {const char* label; const char* hint; vise_menu_action_fn callback;};
constexpr Action mainActions[]{
    {"Find Kingfisher","Mark the nearest wild kingfisher for 60 seconds, or a manual bird if none are nearby.",request<Locate>},
    {"Spawn Kingfisher","Spawn facing you at a free on-screen native perch within 120 m. Elevated sites first.",request<SpawnPerched>},
    {"Test Fishing","Use a perched test bird or spawn at a visible native perch. Search 50 m for water, fish and return. Press again after landing to repeat.",request<TestHunt>},
    {"Stop Test","End a manual hunt. Existing birds and queued spawns stay in the world.",request<StopTest>},
};
constexpr Action tools[]{
    {"Next Perches","Show the next 24 nearby sites when Perch Map is on.",shore::next},
    {"Spawn in View","Spawn along the center of the camera view, facing you. Track for 60 seconds.",request<Spawn>},
    {"Perch Nearby","Fly to a native shoreline perch within 25 m of the bird.",request<Perch>},
    {"Toggle 10x Size","Switch 10x / 1x for new birds and their fish. Spawn another bird after switching.",request<ToggleScale>},
    {"Preview Call","Play the flight call recorded over a lake (XC476785).",request<PreviewCall>},
    {"Preview Sing","Play the five-note phrase recorded on a tree (XC758306).",request<PreviewSing>},
    {"Write Debug Log","Write scan, call, animation and feeding stats to vise.log.",request<Report>},
};
enum Row {Refresh,Natural,Result,Perches,Herons,Location,State,Spawns,Prey,Activity,Feeding,Label,Logs,Scale,Count};
constexpr const char* labels[Count]={"Bird Refill","Wild KF (120 m)","Last Action","Perch Sites","Bird Pools","Locator","Status","Created / Pending / Failed","Prey","Sightings / Calls","Hunts / Exits / Meals","Discovery Name","Log Entries","New Bird Size"};

struct Panel {
    const Api* owner{};
    Handle page{},scan{},rows[Count]{},extra[std::size(tools)]{};
    Handle category{},variants[previewMenu::count]{},play{},clear{},result{};
    U display=~0u;
    bool previewRows() {
        const bool open=previewMenu::open.load();
        const U selected=open?previewMenu::group.load():previewMenu::count;
        if(display==selected) return true;
        for(auto h:{category,play,clear,result}) if(owner->set_visible(h,open)!=VISE_OK) return false;
        for(U i=0;i<previewMenu::count;++i)
            if(owner->set_visible(variants[i],i==selected)!=VISE_OK) return false;
        display=selected;return true;
    }
    bool addPreview() {
        using namespace previewMenu;
        const char* names[count]{};
        for(U i=0;i<count;++i) names[i]=clips::groups[i].name;
        constexpr const char* numbers[]={"1","2","3","4","5","6","7","8","9","10","11","12","13","14","15","16","17","18","19"};
        Handle toggle{};
        if(owner->register_toggle(id,"Animation Preview","Inspect a bird 2 m above ground with AI off. Toggle off to remove.",
                                  previewMenu::open.load(),expand,nullptr,&toggle)!=VISE_OK ||
           owner->register_list(id,"Animation","Select a clip family.",names,count,group.load(),choose,nullptr,&category)!=VISE_OK)
            return false;
        for(U i=0;i<count;++i) {
            const U n=clips::groups[i].count;
            if(n>std::size(numbers) || owner->register_list(id,"Variant","Choose a numbered clip.",numbers,n,
               variant[i].load(),number,&variant[i],&variants[i])!=VISE_OK) return false;
        }
        return owner->register_action(id,"Play Once","Spawn if needed. Play once at original speed and hold the last frame.",
                                      previewMenu::play,nullptr,&play)==VISE_OK &&
               owner->register_action(id,"Remove Preview","Remove the preview bird or cancel a pending spawn.",
                                      request<ClearPreview>,nullptr,&clear)==VISE_OK &&
               owner->register_info(id,"Playback","No preview",&result)==VISE_OK && previewRows();
    }
    bool shown=true;
    bool visibility() {
        const bool next=more.load();
        if(shown==next) return true;
        if(owner->set_visible(scan,next)!=VISE_OK) return false;
        for(auto h:extra) if(owner->set_visible(h,next)!=VISE_OK) return false;
        for(unsigned i=Herons;i<Count;++i)
            if(owner->set_visible(rows[i],next)!=VISE_OK) return false;
        shown=next;
        return true;
    }
    void detach(const Api* api) {
        if(page && api && api==owner) api->unregister_submenu(page);
        *this={};
    }
    bool mount(const Api* api) {
        if(!api || api->size<offsetof(Api,set_visible)+sizeof(api->set_visible) ||
           api->abi_major!=VISE_MENU_EXT_ABI_MAJOR || !api->register_submenu ||
           !api->register_list || !api->register_toggle || !api->set_visible ||
           !api->unregister_submenu || !api->register_action || !api->register_info ||
           !api->set_info_text || !api->is_menu_open) return false;
        if(api->register_submenu(id,"Grand Bird Watch","Find and inspect the Common Kingfisher, including its fishing behavior.",&page)!=VISE_OK)
            return false;
        owner=api;
        Handle item{};
        auto fail=[&]{detach(api);return false;};
        auto info=[&](unsigned i){return api->register_info(id,labels[i],"Waiting",&rows[i])==VISE_OK;};
        if(api->register_list(id,"Spawn Rate","Wild chance per native perch area. Default 3x. At 7x every eligible area wins.",
                              rates,std::size(rates),Habitat::rateIndex.load(),rateChanged,nullptr,&item)!=VISE_OK ||
           api->register_action(id,"Refresh Nearby Birds","Refresh ambient birds within 120 m and track the closest wild kingfisher.",
                                request<RespawnNearby>,nullptr,&item)!=VISE_OK ||
           !info(Refresh) || !info(Natural)) return fail();
        for(const auto& a:mainActions)
            if(api->register_action(id,a.label,a.hint,a.callback,nullptr,&item)!=VISE_OK) return fail();
        constexpr const char* modes[]={"Off","Elevated","All"};
        if(api->register_list(id,"Perch Map","Show up to 24 shoreline perches as map pins. More Tools cycles pages.",
                              modes,3,shore::mapMode.load(),shore::mapChanged,nullptr,&item)!=VISE_OK || !info(Perches)) return fail();
        if(!info(Result) || !addPreview() || api->register_toggle(id,"More Tools","Perch, size, recordings and detailed stats.",
                                                more.load(),expanded,nullptr,&item)!=VISE_OK) return fail();
        if(api->register_toggle(id,"Auto Perch Scan","Scan 120 m for extra wild spawns every 4.5 s. Off by default. Manual refresh still works.",
                                Habitat::autoScan.load(),autoScanChanged,nullptr,&scan)!=VISE_OK) return fail();
        for(unsigned i=0;i<std::size(tools);++i) {
            const auto& a=tools[i];
            if(api->register_action(id,a.label,a.hint,a.callback,nullptr,&extra[i])!=VISE_OK) return fail();
        }
        for(unsigned i=Herons;i<Count;++i) if(!info(i)) return fail();
        if(!visibility()) return fail();
        status("VISE debug menu ready");
        return true;
    }
    bool refresh(const Controller& c) {
        if(!visibility() || !previewRows() || owner->set_info_text(result,c.preview.info)!=VISE_OK) return false;
        const char* state=c.mode==Mode::Finding?"Finding visible perch":
            c.mode==Mode::DebugSpawn?"Spawning on perch":
            c.staying && c.automatic?"Watching water":
            c.staying?"Perched - Stop to release":c.opening?"On home perch":
            c.fromBranch() && c.current.dict==seek.dict?"Flying to water":
            c.mode==Mode::Idle && !c.jobs.empty()?"Spawning":
            c.mode==Mode::Idle?(c.pending.waiting?"Loading fish":"Ambient"):
            c.mode==Mode::Loading?"Loading animation":c.mode==Mode::Starting?"Starting animation":
            c.current.dict==seek.dict?"Looking for perch":c.current.dict==rest.dict?"Resting on perch":
            c.current.dict==hunt.dict?"Hover and dive":c.current.dict==carry.dict?"Return to perch":
            c.swallowed?"Swallow and rest":"Stun fish";
        char progress[80],spawns[48],activity[48],feeding[48],logs[48];
        if(c.mode==Mode::Playing && !c.staying && !c.opening) {
            std::snprintf(progress,sizeof progress,"%s %.0f%%",state,c.phase*100.f);
            state=progress;
        }
        std::snprintf(spawns,sizeof spawns,"%u / %zu / %u",c.spawned,c.jobs.size(),c.failed);
        std::snprintf(activity,sizeof activity,"%u / %u",c.sightings,c.whistle.count);
        std::snprintf(feeding,sizeof feeding,"%u / %u / %u",c.launches,c.successes,c.meals);
        std::snprintf(logs,sizeof logs,"%u",c.reports);
        char prey[48];
        const char* fish=c.pending.waiting?"Loading fish":c.lastCatch;
        if(c.fish.valid() || c.swallowed) {
            if(c.strikes && !c.swallowed)
                std::snprintf(prey,sizeof prey,"Strikes: %u / Fish %.0f%%",c.strikes,c.fishRatio*100);
            else std::snprintf(prey,sizeof prey,"%s / Fish %.0f%%",
                               c.swallowed?"Swallowed":c.caught?"Caught":"Ready",c.fishRatio*100);
            fish=prey;
        }
        const auto& survey=c.flight.natural;
        char found[48];
        const char* natural="None detected";
        if(!survey.scanned || !c.jobs.empty()) natural="Scanning...";
        else if(!survey.readable) natural="Scan unavailable";
        else if(survey.count) {
            std::snprintf(found,sizeof found,"Yes / %u / Nearest %.1f m",survey.count,survey.nearest);
            natural=found;
        } else if(survey.unknown) natural="Origin unknown";
        const auto& h=c.habitat;
        if(h.closest.valid()) {
            std::snprintf(found,sizeof found,"%u nearby / Nearest %.1f m",h.native+h.local,h.nearest);
            natural=found;
        }
        const char* values[Count]={c.refresh.info,natural,c.feedback,shore::mapInfo,heronPools.info,c.locator.info,state,spawns,fish,activity,feeding,
            discovery.registered?"Registered":discovery.stopped?"Unavailable":"Pending",logs,
            debugScale.owned?"10x":debugScale.enabled?"Pending":"1x"};
        for(unsigned i=0;i<(shown?Count:Herons);++i)
            if(owner->set_info_text(rows[i],values[i])!=VISE_OK) return false;
        return true;
    }
};

// Hold the module only during API calls. A late load or menu reload should
// not leave a stale function table or drop the keyboard controls.
struct Module {
    HMODULE dll{};
    const Api* api{};
    Module() {
        if(!GetModuleHandleExW(0,L"vise-menu.asi",&dll)) return;
        using Get=const Api*(VISE_CALL*)();
        auto get=reinterpret_cast<Get>(GetProcAddress(dll,"vise_menu_get_ext_v1"));
        if(get) api=get();
    }
    ~Module() {if(dll) FreeLibrary(dll);}
};
static Panel panel;
static void poll(const Controller& c,bool command) {
    static ULONGLONG next{};
    auto wall=GetTickCount64();
    if(!command && wall<next) return;
    next=wall+1000;
    Module m;
    if(panel.owner!=m.api) panel.detach(m.api);
    bool fresh=!panel.owner;
    if(fresh && !panel.mount(m.api)) return;
    if(m.api->is_menu_open()) next=wall+200;
    else if(!fresh && !command) return;
    if(!panel.refresh(c)) panel.detach(m.api);
}
static void shutdown() {
    Module m;
    panel.detach(m.api);
    commands.store(0);
    spawnClicks.store(0);
    perchClicks.store(0);
}
}
