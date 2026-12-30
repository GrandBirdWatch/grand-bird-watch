// Included inside kf after Controller. VISE owns the page and copies all text.
namespace menu {
using Api=vise_menu_ext_v1;
using Handle=vise_menu_ext_handle_t;
constexpr char id[]="kingfisher_debug";

// VISE can dispatch actions on the overlay thread. The game script consumes
// the bits, including keyboard requests, before reading or changing the world.
template<Command command> static void VISE_CALL request(void*) {
    if constexpr(command==Spawn) spawnClicks.fetch_add(1);
    else if constexpr(command==SpawnPerched) {
        if(previewMenu::hold.load()) queueCommand(SiteSpawn);
        else perchClicks.fetch_add(1);
    } else queueCommand(command);
}

constexpr const char* rates[]={"0.5x","1x","1.5x","2x","3x","4x","5x","6x","7x"};
static_assert(std::size(rates)==std::size(Habitat::rates));
static void VISE_CALL rateChanged(void*,int32_t index) {
    if(U(index)<std::size(rates)) Habitat::rateIndex.store(U(index));
}
static void VISE_CALL autoScanChanged(void*,int32_t enabled) {Habitat::autoScan.store(enabled!=0);}
// The order here is the order on screen. Keep each species' actions next
// to the selector, above map options, counters and maintenance tools.
struct Action {U kind; const char* label; const char* hint; vise_menu_action_fn callback;};
constexpr Action actions[]{
    {0,"翠鸟俯冲捕鱼并返回","在镜头内找一处水边栖枝，生成新翠鸟，捕鱼后返回。",request<TestHunt>},
    {0,"翠鸟飞上附近树枝","在眼前生成新翠鸟，让它在 25 米内寻找落脚点。",request<Perch>},
    {0,"停止捕鱼或落枝","结束当前测试。要移除所有测试鸟，点下方清除。",request<StopTest>},
    {1,"夜鹭静立观望","静站十秒，看夜鹭收颈、呼吸和注视水面。",request<WatchPreview>},
    {1,previewMenu::displays[1],"看夜鹭探身、伸颈出击，再收回头颈。",request<StrikePreview>},
    {2,"乌鸫快走急停","随机看一种走停。短走、连走和长停张望共五种，再点换一种。",request<WalkPreview>},
    {2,"乌鸫拔出并吞下蚯蚓","在平地观察下喙、拔虫、仰头吞咽。",request<PullPreview>},
    {2,previewMenu::displays[2],"随机播放四段野外鸣唱中的一段，喙随录音开合。再点换一段。",request<SongPreview>},
    {2,"试听乌鸫警戒声","三段实录随机轮换，不生成鸟。",request<AlarmPreview>},
    {3,"夜鹰闭眼睡觉","伏地闭眼，缓慢呼吸。任何时间都能预览。",request<SleepPreview>},
    {3,"夜鹰张嘴鸣叫","观察宽嘴张合和喉部起伏，同时播放真实录音。",request<CallPreview>},
    {3,previewMenu::displays[3],"短暂抬起双翼，压尾后重新贴地。",request<WingPreview>},
};
static void VISE_CALL selectSpecies(void*,int32_t index) {
    if(U(index)>=speciesCount || selectedSpecies.exchange(U(index))==U(index)) return;
    spawnClicks.store(0);perchClicks.store(0);
    commands.fetch_and(~U(Locate|testActions|SiteSpawn|ViewSpawn|FindSpecies|StopTest));
}
static void VISE_CALL viewSpawn(void*) {
    if(previewMenu::hold.load()) queueCommand(ViewSpawn);
    else if(selectedSpecies.load()) commands.fetch_or(ViewSpawn);
    else spawnClicks.fetch_add(1);
}
static void VISE_CALL toggleWild(void*,int32_t value) {wildEnabled.store(value!=0);}
constexpr Action spawnActions[]{
    {0,"在水边栖枝生成翠鸟","在镜头内的空闲栖枝生成，优先选高处。",request<SpawnPerched>},
    {0,"查找翠鸟一次（120 米）","只查找一次，最多标记一只 60 秒。丢失后不再搜索。",request<Locate>},
    {1,"在附近栖息地生成","在 120 米内选择符合当前习性的栖息地。",request<SiteSpawn>},
    {1,"查找一次（120 米）","只查找一次，最多标记一只 60 秒。丢失后不再搜索。",request<FindSpecies>},
};
constexpr Action tools[]{
    {0,"试听翠鸟飞行叫声","只播放湖面飞行时的叫声录音，不生成鸟。",request<PreviewCall>},
    {0,"试听翠鸟枝头鸣声","只播放枝头鸣唱录音，不生成鸟。",request<PreviewSing>},
    {0,"切换十倍大小","切换新翠鸟和鱼的大小，已有个体不变。",request<ToggleScale>},
    {0,"写入调试日志","把鸟鸣、动画和捕食统计写入 vise.log。",request<Report>},
};
enum Row {Refresh,Natural,Result,Perches,Herons,Location,State,Spawns,Prey,Activity,Feeding,Label,Logs,Scale,Count};
constexpr const char* labels[Count]={"野生鸟刷新","野生翠鸟（120 米）","操作结果","地图标记","鸟类种群","定位","状态","已生成 / 等待 / 失败","猎物","发现 / 鸟鸣","捕猎 / 返回 / 进食","图鉴名称","日志条数","新鸟大小"};

// The public VISE extension ABI offers one external page. Each row has
// an explicit parent and an optional visibility predicate, evaluated together.
enum Page : U {Home=1, Birds=2, Field=4, Preview=8, Map=16, Service=32, Phone=64};
constexpr U sections=Field|Preview|Map|Service;
static std::atomic<U> current{Home};
static std::atomic<bool> dirty{true};
template<U from,U to> static void VISE_CALL navigate(void*) {
    U before=current.load();
    if((before&from) && current.compare_exchange_strong(before,to)) dirty.store(true);
}
static void signalPhone(bool active) {
#ifndef KF_TEST
    if(game::host && game::host->emit_event)
        game::host->emit_event(game::host->ctx,game::view("gbw:bird_phone_tab_9"),
                              game::view(active?"true":"false"),0);
#else
    (void)active;
#endif
}
enum Gate : U {Always,MapOn,Orient,General,Specific,Variant};
struct Panel {
    const Api* owner{};
    Handle page{},rows[Count]{},result{},colors{},habitat{},nearbyRow{};
    struct Entry {
        U pages{},kinds{},variant{};
        Gate gate{};
        Handle handle{};
        bool visible=true;
    };
    Entry entries[96]{};
    size_t used=0;
    U previous=~0u;
    Handle* track(U pages,U kinds=15,Gate gate=Always,U variant=0) {
        if(used==std::size(entries)) return nullptr;
        auto& e=entries[used++];
        e.pages=pages;e.kinds=kinds;e.gate=gate;e.variant=variant;
        return &e.handle;
    }
    bool visibility() {
        const U k=selectedSpecies.load(),section=current.load(),selected=previewMenu::group.load();
        const bool open=previewMenu::open.load(),fixed=previewMenu::hold.load(),pins=shore::mapMode.load()!=0;
        if(k>=speciesCount || selected>=previewMenu::count) return false;
        const U state=section|(k<<8)|(selected<<10)|(U(open)<<16)|(U(fixed)<<17)|(U(pins)<<18);
        if(state==previous) return true;
        for(size_t i=0;i<used;++i) {
            auto& e=entries[i];
            bool show=(e.pages&section) && (e.kinds&(1u<<k));
            switch(e.gate) {
                case Always:break;
                case MapOn:show=show && pins;break;
                case Orient:show=show && (k || fixed);break;
                case General:show=show && open;break;
                case Specific:show=show && !open;break;
                case Variant:show=show && open && e.variant==selected && clips::groups[selected].count>1;break;
            }
            if(show==e.visible) continue;
            if(owner->set_visible(e.handle,show)!=VISE_OK) return false;
            e.visible=show;
        }
        if((previous&127)!=section) signalPhone(section==Phone);
        previous=state;
        return true;
    }
    bool addPreview() {
        using namespace previewMenu;
        constexpr const char* numbers[]={"1","2","3","4","5","6","7","8","9","10","11","12","13","14","15","16","17","18","19"};
        if(owner->register_toggle(id,"通用动作","开启后选择通用动作，关闭后回到所选鸟种的专属动作。",
                                  open.load(),expand,nullptr,track(Preview))!=VISE_OK ||
           owner->register_list(id,"选择动作","选择动作类别。",names,count,group.load(),choose,nullptr,
                                track(Preview,15,General))!=VISE_OK) return false;
        for(U i=0;i<count;++i) {
            const U n=clips::groups[i].count;
            if(n<=1) continue;
            if(n>std::size(numbers) || owner->register_list(id,"动作编号","选择同一动作的不同版本。",numbers,n,
               variant[i].load(),number,&variant[i],track(Preview,15,Variant,i))!=VISE_OK) return false;
        }
        if(owner->register_action(id,"播放所选动作一次","播放结束后保持最后一帧。",
                                  previewMenu::play,nullptr,track(Preview,15,General))!=VISE_OK) return false;
        constexpr vise_menu_action_fn stage[]={fishStage<0>,fishStage<1>,fishStage<2>};
        for(U i=0;i<std::size(stage);++i)
            if(owner->register_action(id,fishing[i],"单独预览这一段动作，不生成鱼。",stage[i],nullptr,
                                      track(Preview,1,General))!=VISE_OK) return false;
        return true;
    }
    void detach(const Api* api) {
        if(page && api && api==owner) api->unregister_submenu(page);
        *this={};
        current.store(Home);
    }
    bool mount(const Api* api) {
        if(!api || api->size<offsetof(Api,set_visible)+sizeof(api->set_visible) ||
           api->abi_major!=VISE_MENU_EXT_ABI_MAJOR || !api->register_submenu ||
           !api->register_list || !api->register_toggle || !api->set_visible ||
           !api->unregister_submenu || !api->register_action || !api->register_info ||
           !api->set_info_text || !api->is_menu_open) return false;
        if(api->register_submenu(id,"Grand Bird Watch","选择鸟类调试或手机 APP。使用返回上级切换分组。",&page)!=VISE_OK)
            return false;
        owner=api;current.store(Home);
        auto fail=[&]{detach(api);return false;};
        auto action=[&](U pages,const char* label,const char* desc,vise_menu_action_fn fn,U kinds=15,Gate gate=Always){
            return api->register_action(id,label,desc,fn,nullptr,track(pages,kinds,gate))==VISE_OK;
        };
        auto report=[&](U pages,const char* label,Handle& h,U kinds=15,Gate gate=Always){
            auto* slot=track(pages,kinds,gate);
            if(!slot || api->register_info(id,label,"等待中",slot)!=VISE_OK) return false;
            h=*slot;return true;
        };
        auto info=[&](U pages,Row i,U kinds=15,Gate gate=Always){
            return report(pages,labels[i],rows[i],kinds,gate);
        };
        if(!action(Home,"鸟类调试","选择鸟种，查找野鸟或预览动作。",navigate<Home,Birds>) ||
           !action(Home,"手机 APP","听声辨鸟的设置和状态。",navigate<Home,Phone>) ||
           !action(Birds|Phone,"返回上级","返回观鸟主菜单。",navigate<Birds|Phone,Home>) ||
           !action(sections,"返回上级","返回鸟类调试。",navigate<sections,Birds>)) return fail();
        const char* names[speciesCount]{};
        for(U i=0;i<speciesCount;++i) names[i]=species[i].zh;
        if(api->register_list(id,"选择鸟种","筛选当前鸟种的动作与工具。",names,speciesCount,
                              selectedSpecies.load(),selectSpecies,nullptr,track(Birds|sections))!=VISE_OK ||
           !action(Birds,"野外查找","单次查找、定位与野生鸟。",navigate<Birds,Field>) ||
           !action(Birds,"动作预览","生成测试鸟，切换专属动作或通用动作。",navigate<Birds,Preview>) ||
           !action(Birds,"栖息地","地图范围与标记。",navigate<Birds,Map>) ||
           !action(Birds,"诊断维护","查看图鉴、羽色与运行状态。",navigate<Birds,Service>)) return fail();
        // Both variants occupy a single visible slot with their original
        // controller callbacks. The 120 metre locator is independent of ID.
        if(!info(Field|Service,Location) || !info(Field,Natural,1) ||
           !report(Field,"上次查找（120 米）",nearbyRow,14)) return fail();
        for(U i:{1u,3u}) {
            const auto& a=spawnActions[i];
            if(!action(Field,a.label,a.hint,a.callback,a.kind?14:1)) return fail();
        }
        if(api->register_toggle(id,"野外自然生成","允许在野外遇到夜鹭、乌鸫和夜鹰。",
                                wildEnabled.load(),toggleWild,nullptr,track(Field,14))!=VISE_OK ||
           api->register_list(id,"野生翠鸟出现频率","每处栖枝独立判断，默认 3 倍。",
                              rates,std::size(rates),Habitat::rateIndex.load(),rateChanged,nullptr,track(Field,1))!=VISE_OK ||
           !action(Field,"刷新附近野生鸟","刷新 120 米内的野生鸟。",request<RespawnNearby>,1) ||
           !info(Field,Refresh,1)) return fail();
        constexpr const char* views[]={"右侧","斜侧","正面","左侧","背面"};
        static_assert(std::size(views)==std::size(previewMenu::angles));
        constexpr const char* modes[]={"按自然习性活动","固定原地"};
        if(!report(Preview,"动作进度",result) ||
           api->register_list(id,"生成方式","自然活动或固定原地。切换方式会结束当前预览。",
                              modes,2,previewMenu::hold.load(),previewMenu::setMode,nullptr,track(Preview))!=VISE_OK ||
           api->register_list(id,"观察角度","原地转动预览鸟。",
                              views,std::size(views),previewMenu::angle.load(),previewMenu::orient,nullptr,
                              track(Preview,15,Orient))!=VISE_OK ||
           !action(Preview,"在眼前生成","按所选方式在镜头前生成。",viewSpawn)) return fail();
        for(U i:{0u,2u}) {
            const auto& a=spawnActions[i];
            if(!action(Preview,a.label,a.hint,a.callback,a.kind?14:1)) return fail();
        }
        if(!addPreview()) return fail();
        for(const auto& a:actions)
            if(!action(Preview,a.label,a.hint,a.callback,1u<<a.kind,Specific)) return fail();
        for(U i:{0u,1u}) {
            const auto& a=tools[i];
            if(!action(Preview,a.label,a.hint,a.callback,1,Specific)) return fail();
        }
        if(!action(Preview,"清除所有测试鸟","清理测试鸟、道具和待生成任务，保留野生鸟。",request<ClearBirds>) ||
           !info(Preview|Field|Service,Result)) return fail();
        constexpr const char* zooms[]={"全图","2 公里","500 米","仅显示标记"};
        if(!report(Map,"活动规律",habitat,14) ||
           api->register_toggle(id,"自动搜索栖枝","每 4.5 秒在 120 米内查找可用栖枝。",
                                Habitat::autoScan.load(),autoScanChanged,nullptr,track(Map,1))!=VISE_OK ||
           api->register_toggle(id,"地图显示全部生成点","按距离分批显示，每批最多 24 个标记。",
                                shore::mapMode.load(),shore::mapChanged,nullptr,track(Map))!=VISE_OK ||
           api->register_list(id,"地图范围","以导航点为中心，没有导航点时以玩家为中心。",
                              zooms,4,shore::mapView.load(),shore::zoomChanged,nullptr,track(Map,15,MapOn))!=VISE_OK ||
           api->register_toggle(id,"只看高处栖枝","仅显示水边的高处栖枝。",
                                shore::elevated.load(),shore::heightChanged,nullptr,track(Map,1,MapOn))!=VISE_OK ||
           !info(Map,Perches,15,MapOn) ||
           !action(Map,"下一批地图标记","显示接下来的 24 个生成点。",shore::next,15,MapOn)) return fail();
        if(!report(Service,"羽色贴图",colors) || !info(Service,Label) ||
           !info(Service,Herons,1) || !info(Service,State,1) || !info(Service,Spawns,1) ||
           !info(Service,Prey,1) || !info(Service,Activity,1) || !info(Service,Feeding,1) ||
           !info(Service,Scale,1) || !info(Service,Logs,1)) return fail();
        for(U i:{2u,3u}) {
            const auto& a=tools[i];
            if(!action(Service,a.label,a.hint,a.callback,1)) return fail();
        }
        if(!action(Service,"只重载观鸟模组","仅热切换 Grand Bird Watch。",request<ReloadBirds>) ||
           !visibility()) return fail();
        status("VISE debug menu ready");
        return true;
    }
    bool refresh(const Controller& c) {
        if(!visibility() || owner->set_info_text(result,c.preview.info)!=VISE_OK) return false;
        const U k=selectedSpecies.load();
        if(owner->set_info_text(colors,plumage.describe(k))!=VISE_OK) return false;
        if(k) {
            const char* site=k==1?"白天栖息，夜晚到浅水区觅食":k==2?"白天觅食鸣唱，夜间栖息":"白天伏睡，夜间飞行鸣叫";
            if(owner->set_info_text(rows[Perches],shore::mapInfo)!=VISE_OK) return false;
            const auto& d=additionalNames[k-1];
            return owner->set_info_text(habitat,site)==VISE_OK &&
                   owner->set_info_text(nearbyRow,c.census[k][0]?c.census[k]:"未查找")==VISE_OK &&
                   owner->set_info_text(rows[Label],d.registered?"已注册":d.stopped?"暂不可用":"等待中")==VISE_OK &&
                   owner->set_info_text(rows[Location],c.locator.info)==VISE_OK &&
                   owner->set_info_text(rows[Result],c.feedback)==VISE_OK;
        }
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
                               c.swallowed?"Swallowed":c.caught?"Caught":"就绪",c.fishRatio*100);
            fish=prey;
        }
        const auto& survey=c.flight.natural;
        char found[48];
        const char* natural="None detected";
        if(!survey.scanned) natural="Off / use Find Kingfisher";
        else if(!survey.readable) natural="Scan unavailable";
        else if(survey.count) {
            std::snprintf(found,sizeof found,"Yes / %u / Nearest %.1f m",survey.count,survey.nearest);
            natural=found;
        } else if(survey.unknown) natural="Origin unknown";
        const auto& h=c.habitat;
        if(survey.scanned && h.closest.valid() && h.local) {
            std::snprintf(found,sizeof found,"%u nearby / Nearest %.1f m",h.native+h.local,h.nearest);
            natural=found;
        }
        const char* values[Count]={c.refresh.info,natural,c.feedback,shore::mapInfo,heronPools.info,c.locator.info,state,spawns,fish,activity,feeding,
            discovery.registered?"已注册":discovery.stopped?"暂不可用":"等待中",logs,
            debugScale.owned?"10x":debugScale.enabled?"等待中":"1x"};
        for(unsigned i=0;i<Count;++i)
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
    const bool navigation=dirty.exchange(false);
    if(!command && !navigation && wall<next) return;
    next=wall+1000;
    Module m;
    if(panel.owner!=m.api) panel.detach(m.api);
    bool fresh=!panel.owner;
    if(fresh && !panel.mount(m.api)) return;
    if(m.api->is_menu_open()) next=wall+200;
    else if(current.load()!=Home) current.store(Home);
    else if(!fresh && !command && !navigation && panel.previous%128==Home) return;
    if(!panel.refresh(c)) panel.detach(m.api);
    else if(current.load()==Phone) signalPhone(true);
}
static void shutdown() {
    Module m;
    signalPhone(false);
    panel.detach(m.api);
    commands.store(0);
    spawnClicks.store(0);
    perchClicks.store(0);
    previewMenu::hold.store(false);
    shore::mapMode.store(0);shore::mapView.store(0);shore::nextPage.store(0);
    shore::elevated.store(false);shore::Map::hide();
}
}
