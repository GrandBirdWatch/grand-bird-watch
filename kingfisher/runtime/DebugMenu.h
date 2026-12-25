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
static std::atomic<bool> more{};
static void VISE_CALL rateChanged(void*,int32_t index) {
    if(U(index)<std::size(rates)) Habitat::rateIndex.store(U(index));
}
static void VISE_CALL autoScanChanged(void*,int32_t enabled) {Habitat::autoScan.store(enabled!=0);}
static void VISE_CALL expanded(void*,int32_t enabled) {more.store(enabled!=0);}
// The order here is the order on screen. Keep each species' actions next
// to the selector, above map options, counters and maintenance tools.
struct Action {U kind; const char* label; const char* hint; vise_menu_action_fn callback;};
constexpr Action actions[]{
    {0,"翠鸟俯冲捕鱼并返回","在镜头内找一处水边栖枝，生成新翠鸟，捕鱼后返回。",request<TestHunt>},
    {0,"翠鸟飞上附近树枝","在眼前生成新翠鸟，让它在 25 米内寻找落脚点。",request<Perch>},
    {0,"停止捕鱼或落枝","结束当前测试。要移除所有测试鸟，点下方清除。",request<StopTest>},
    {1,"夜鹭静立观望","静站十秒，看夜鹭收颈、呼吸和注视水面。",request<WatchPreview>},
    {1,previewMenu::displays[1],"看夜鹭探身、伸颈出击，再收回头颈。",request<StrikePreview>},
    {2,"乌鸫快走急停","低头翘尾快走三段，停步后抬头观察。",request<WalkPreview>},
    {2,"乌鸫拔出并吞下蚯蚓","在平地观察下喙、拔虫、仰头吞咽。",request<PullPreview>},
    {2,previewMenu::displays[2],"播放抬头鸣唱动作和 4.9 秒野外录音。",request<SongPreview>},
    {2,"试听乌鸫警戒声","只播放四声警戒录音，不生成鸟。",request<AlarmPreview>},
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

struct Panel {
    const Api* owner{};
    Handle page{},scan{},rows[Count]{},extra[std::size(tools)]{};
    Handle category{},variants[previewMenu::count]{},play{},result{},colors{},stages[3]{};
    Handle mapZoom{},mapNext{},raised{},kfControls[2]{},toggleMore{},habitat{},nearbyRow{},wild{},angle{};
    Handle buttons[std::size(actions)]{},spawning[std::size(spawnActions)]{};
    U display=~0u, lastSpecies=~0u;
    bool showingMap{},holding{};
    bool on(Handle h,bool value) {return owner->set_visible(h,value)==VISE_OK;}
    bool previewRows() {
        const bool open=previewMenu::open.load();
        const U selected=open?previewMenu::group.load():previewMenu::count;
        const bool other=selectedSpecies.load()!=0;
        const U state=selected+(other?100:0);
        if(display==state) return true;
        for(auto h:{category,play}) if(!on(h,open)) return false;
        for(auto h:stages) if(!on(h,open && !other)) return false;
        for(U i=0;i<previewMenu::count;++i) if(!on(variants[i],i==selected)) return false;
        display=state;return true;
    }
    bool addPreview() {
        using namespace previewMenu;
        constexpr const char* numbers[]={"1","2","3","4","5","6","7","8","9","10","11","12","13","14","15","16","17","18","19"};
        Handle toggle{};
        if(owner->register_toggle(id,"更多通用动作","展开飞行、行走等动作。关闭时结束预览。",
                                  previewMenu::open.load(),expand,nullptr,&toggle)!=VISE_OK ||
           owner->register_list(id,"选择动作","先选择动作，再选择编号。",names,count,group.load(),choose,nullptr,&category)!=VISE_OK)
            return false;
        for(U i=0;i<count;++i) {
            const U n=clips::groups[i].count;
            if(n>std::size(numbers) || owner->register_list(id,"动作编号","选择同一动作的不同版本。",numbers,n,
               variant[i].load(),number,&variant[i],&variants[i])!=VISE_OK) return false;
        }
        if(owner->register_action(id,"播放所选动作一次","先清除所有测试鸟，再用一只新鸟播放。结束时保持最后一帧。",
                                  previewMenu::play,nullptr,&play)!=VISE_OK) return false;
        constexpr vise_menu_action_fn stage[]={fishStage<0>,fishStage<1>,fishStage<2>};
        for(U i=0;i<std::size(stage);++i)
            if(owner->register_action(id,fishing[i],"单独预览这一段动作，不生成鱼。",stage[i],nullptr,&stages[i])!=VISE_OK) return false;
        return previewRows();
    }
    bool shown=true;
    bool visibility() {
        const U k=selectedSpecies.load();
        const bool next=more.load() && !k;
        const bool pins=shore::mapMode.load()!=0,held=previewMenu::hold.load();
        if(shown==next && lastSpecies==k && showingMap==pins && holding==held) return true;
        for(auto h:{mapZoom,mapNext,rows[Perches]}) if(!on(h,pins)) return false;
        if(!on(angle,k || held) || !on(raised,pins && !k)) return false;
        showingMap=pins;holding=held;
        for(auto h:kfControls) if(!on(h,!k)) return false;
        for(auto h:{rows[Refresh],rows[Natural],toggleMore}) if(!on(h,!k)) return false;
        for(U i=0;i<std::size(actions);++i) if(!on(buttons[i],actions[i].kind==k)) return false;
        for(U i=0;i<std::size(spawnActions);++i) if(!on(spawning[i],bool(spawnActions[i].kind)==bool(k))) return false;
        for(auto h:{habitat,nearbyRow,wild}) if(!on(h,k!=0)) return false;
        if(!on(scan,next)) return false;
        for(auto h:extra) if(!on(h,next)) return false;
        for(unsigned i=Herons;i<Count;++i)
            if(!on(rows[i],next || (k && (i==Location || i==Label)))) return false;
        lastSpecies=k;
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
        if(api->register_submenu(id,"Grand Bird Watch","选择鸟种，预览动作或在野外观察。每次播放会先清除所有测试鸟。",&page)!=VISE_OK)
            return false;
        owner=api;
        Handle item{};
        auto fail=[&]{detach(api);return false;};
        auto info=[&](unsigned i){return api->register_info(id,labels[i],"等待中",&rows[i])==VISE_OK;};
        constexpr const char* views[]={"右侧","斜侧","正面","左侧","背面"};
        static_assert(std::size(views)==std::size(previewMenu::angles));
        constexpr const char* modes[]={"按自然习性活动","固定原地"};
        constexpr const char* zooms[]={"全图","2 公里","500 米","仅显示标记"};
        const char* names[speciesCount]{};
        for(U i=0;i<speciesCount;++i) names[i]=species[i].zh;
        if(api->register_list(id,"选择鸟种","切换后显示对应动作。每次播放前会清除全部测试鸟，保留野生鸟。",names,speciesCount,
                              selectedSpecies.load(),selectSpecies,nullptr,&item)!=VISE_OK) return fail();
        for(U i=0;i<std::size(actions);++i) {
            const auto& a=actions[i];
            if(api->register_action(id,a.label,a.hint,a.callback,nullptr,&buttons[i])!=VISE_OK) return fail();
        }
        if(api->register_action(id,"清除所有测试鸟","清除四个鸟种的测试鸟、道具和待生成任务。保留野生鸟。",
                                request<ClearBirds>,nullptr,&item)!=VISE_OK ||
           api->register_info(id,"动作进度","暂无预览",&result)!=VISE_OK ||
           api->register_info(id,"羽色贴图","等待贴图脚本",&colors)!=VISE_OK ||
           api->register_list(id,"观察角度","原地转动预览鸟，查看头部和身体比例。",
                              views,std::size(views),previewMenu::angle.load(),previewMenu::orient,nullptr,&angle)!=VISE_OK ||
           api->register_list(id,"生成方式","自然模式会自主活动。固定模式在原地测试动作，每次换一只新鸟。",
                              modes,2,previewMenu::hold.load(),previewMenu::setMode,nullptr,&item)!=VISE_OK ||
           api->register_action(id,"在眼前生成","按所选方式在镜头前生成。固定模式会先清除所有测试鸟。",
                                viewSpawn,nullptr,&item)!=VISE_OK) return fail();
        for(U i=0;i<std::size(spawnActions);++i) {
            const auto& a=spawnActions[i];
            if(api->register_action(id,a.label,a.hint,a.callback,nullptr,&spawning[i])!=VISE_OK) return fail();
        }
        if(!info(Result) || !addPreview() ||
           api->register_toggle(id,"地图显示全部生成点","默认关闭。开启后按距离分批显示，每批最多 24 个标记。",
                                shore::mapMode.load(),shore::mapChanged,nullptr,&item)!=VISE_OK ||
           api->register_list(id,"地图范围","以导航点为中心，没有导航点时以玩家为中心。",
                              zooms,4,shore::mapView.load(),shore::zoomChanged,nullptr,&mapZoom)!=VISE_OK ||
           api->register_action(id,"下一批地图标记","按距离显示接下来的 24 个生成点。",shore::next,nullptr,&mapNext)!=VISE_OK ||
           api->register_toggle(id,"只看高处栖枝","只标记水边高处的翠鸟栖枝。",
                                shore::elevated.load(),shore::heightChanged,nullptr,&raised)!=VISE_OK ||
           !info(Perches) ||
           api->register_info(id,"活动规律","等待中",&habitat)!=VISE_OK ||
           api->register_info(id,"上次查找（120 米）","等待中",&nearbyRow)!=VISE_OK ||
           api->register_toggle(id,"野外自然生成","允许在野外遇到夜鹭、乌鸫和夜鹰。",
                                wildEnabled.load(),toggleWild,nullptr,&wild)!=VISE_OK) return fail();
        if(api->register_list(id,"野生翠鸟出现频率","每处栖枝区域独立判断，默认 3 倍。",
                              rates,std::size(rates),Habitat::rateIndex.load(),rateChanged,nullptr,&kfControls[0])!=VISE_OK ||
           api->register_action(id,"刷新附近野生鸟","刷新 120 米内的野生鸟。查找翠鸟请点单次查找。",
                                request<RespawnNearby>,nullptr,&kfControls[1])!=VISE_OK ||
           !info(Refresh) || !info(Natural)) return fail();
        if(api->register_toggle(id,"更多翠鸟工具","切换大小、试听录音、查看统计。",
                                more.load(),expanded,nullptr,&toggleMore)!=VISE_OK) return fail();
        if(api->register_toggle(id,"自动搜索栖枝","默认关闭。开启后每 4.5 秒在 120 米内查找可用栖枝。",
                                Habitat::autoScan.load(),autoScanChanged,nullptr,&scan)!=VISE_OK) return fail();
        for(unsigned i=0;i<std::size(tools);++i) {
            const auto& a=tools[i];
            if(api->register_action(id,a.label,a.hint,a.callback,nullptr,&extra[i])!=VISE_OK) return fail();
        }
        if(api->register_action(id,"只重载观鸟模组","仅热切换 Grand Bird Watch，保留贴图服务和其他插件。",
                                request<ReloadBirds>,nullptr,&item)!=VISE_OK) return fail();
        for(unsigned i=Herons;i<Count;++i) if(!info(i)) return fail();
        if(!visibility()) return fail();
        status("VISE debug menu ready");
        return true;
    }
    bool refresh(const Controller& c) {
        if(!visibility() || !previewRows() || owner->set_info_text(result,c.preview.info)!=VISE_OK) return false;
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
    previewMenu::hold.store(false);
    shore::mapMode.store(0);shore::mapView.store(0);shore::nextPage.store(0);
    shore::elevated.store(false);shore::Map::hide();
}
}
