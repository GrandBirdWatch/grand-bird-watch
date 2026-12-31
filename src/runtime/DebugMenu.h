// Included inside kf after Controller. VISE owns the page and copies all text.
namespace menu {
namespace loc=gbwmenu;
namespace stdtext=gbwstd;
using Api=vise_menu_ext_v1;
using Handle=vise_menu_ext_handle_t;
constexpr char id[]="kingfisher_debug";

// The public VISE extension ABI offers one external page. Navigation changes
// visibility on existing handles, so list values survive Back and re-entry.
enum Page : U {
    Home=1, Birds=2, Map=4, Phone=8, Service=16,
    Field=32, SpawnTest=64, Behaviour=128, Preview=256, Details=512
};
constexpr U primary=Birds|Map|Phone|Service;
constexpr U sections=Field|SpawnTest|Behaviour|Preview|Details;
constexpr U tests=SpawnTest|Behaviour|Preview;
static std::atomic<U> current{Home};
static std::atomic<bool> dirty{true};
template<U from,U to> static void VISE_CALL navigate(void*) {
    U before=current.load();
    if((before&from) && current.compare_exchange_strong(before,to)) dirty.store(true);
}

// VISE can dispatch actions on the overlay thread. The game script consumes
// the bits, including keyboard requests, before reading or changing the world.
template<Command command> static void VISE_CALL request(void*) {
    // The registry may finish dispatching a click after its row was hidden.
    if constexpr(command==ReloadBirds || command==Report) {
        if(current.load()!=Service) return;
    } else if constexpr(command==ClearBirds) {
        if(!(current.load()&(Birds|tests))) return;
    }
#ifdef GBW_TEQUILA_NATIVE
    static_assert((command&menuCommands)==command);
    queueCommand(command);
#else
    if constexpr(command==Spawn) spawnClicks.fetch_add(1);
    else if constexpr(command==SpawnPerched) {
        if(previewMenu::hold.load()) queueCommand(SiteSpawn);
        else perchClicks.fetch_add(1);
    } else queueCommand(command);
#endif
}

#ifndef GBW_TEQUILA_NATIVE
constexpr const char* rates[]={"0.5x","1x","1.5x","2x","3x","4x","5x","6x","7x"};
static_assert(std::size(rates)==std::size(Habitat::rates));
static void VISE_CALL rateChanged(void*,int32_t index) {
    if(U(index)<std::size(rates)) Habitat::rateIndex.store(U(index));
}
static void VISE_CALL autoScanChanged(void*,int32_t enabled) {Habitat::autoScan.store(enabled!=0);}
#endif
// Native actions grouped by bird. The shared action list lives on a separate
// page, so changing a page never has to stop a playing animation.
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
#ifdef GBW_TEQUILA_NATIVE
    commands.fetch_and(~U(findActions|testActions|StopTest));
#else
    spawnClicks.store(0);perchClicks.store(0);
    commands.fetch_and(~U(Locate|testActions|SiteSpawn|ViewSpawn|FindSpecies|StopTest));
#endif
}
#ifndef GBW_TEQUILA_NATIVE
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
#endif
constexpr Action tools[]{
    {0,"试听翠鸟飞行叫声","只播放湖面飞行时的叫声录音，不生成鸟。",request<PreviewCall>},
    {0,"试听翠鸟枝头鸣声","只播放枝头鸣唱录音，不生成鸟。",request<PreviewSing>},
#ifndef GBW_TEQUILA_NATIVE
    {0,"切换十倍大小","切换新翠鸟和鱼的大小，已有个体不变。",request<ToggleScale>},
#endif
    {0,"写入调试日志","把鸟鸣、动画和捕食统计写入 vise.log。",request<Report>},
};
enum Row {Refresh,Natural,Result,Perches,Herons,Location,State,Spawns,Prey,Activity,Feeding,Label,Logs,Scale,Count};
constexpr loc::Word labels[Count]={stdtext::respawn,stdtext::nearby,loc::label(46),loc::label(53),stdtext::population,
    loc::label(47),stdtext::state,stdtext::counts,stdtext::prey,stdtext::sightings,stdtext::meals,loc::label(48),stdtext::logs,stdtext::size};

static void signalPhone(bool active) {
#ifndef KF_TEST
    if(game::host && game::host->emit_event)
        game::host->emit_event(game::host->ctx,game::view("gbw:bird_phone_tab_9"),
                              game::view(active?"true":"false"),0);
#else
    (void)active;
#endif
}
enum Gate : U {Always,MapOn,Orient,Variant};
struct Panel {
    U language{};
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
    struct View {
        U section{},kind{},clip{};
        bool fixed{},pins{};
        bool operator==(const View&) const=default;
    } previous;
    Handle* track(U pages,U kinds=15,Gate gate=Always,U variant=0) {
        if(used==std::size(entries)) return nullptr;
        auto& e=entries[used++];
        e.pages=pages;e.kinds=kinds;e.gate=gate;e.variant=variant;
        return &e.handle;
    }
    const char* text(const char* raw) const {
        return gbwglyph::safe(raw,language);
    }
    bool setInfo(Handle handle,const char* value) const {
        return owner->set_info_text(handle,text(value))==VISE_OK;
    }
    bool action(U pages,const char* label,const char* desc,vise_menu_action_fn fn,U kinds=15,Gate gate=Always) {
        auto* slot=track(pages,kinds,gate);
        return slot && owner->register_action(id,text(label),text(desc),fn,nullptr,slot)==VISE_OK;
    }
    bool toggle(U pages,const char* label,const char* desc,bool value,vise_menu_toggle_fn fn,U kinds=15,Gate gate=Always) {
        auto* slot=track(pages,kinds,gate);
        return slot && owner->register_toggle(id,text(label),text(desc),value,fn,nullptr,slot)==VISE_OK;
    }
    template<size_t N>
    bool list(U pages,const char* label,const char* desc,const char* const (&options)[N],U value,vise_menu_int_fn fn,
              U kinds=15,Gate gate=Always,U variant=0,void* data=nullptr,U count=N) {
        // VISE copies the strings in one call. Keep label, hint and choices
        // within the lifetime of the font adapter's scratch buffers.
        static_assert(N+2<=64);
        if(!count || count>N || value>=count) return false;
        const char* choices[N]{};
        for(U i=0;i<count;++i) choices[i]=text(options[i]);
        auto* slot=track(pages,kinds,gate,variant);
        return slot && owner->register_list(id,text(label),text(desc),choices,count,value,fn,data,slot)==VISE_OK;
    }
    bool visibility() {
        const U k=selectedSpecies.load(),section=current.load(),selected=previewMenu::group.load();
        const bool fixed=previewMenu::hold.load(),pins=shore::mapMode.load()!=0;
        if(k>=speciesCount || selected>=previewMenu::count) return false;
        const View state{section,k,selected,fixed,pins};
        if(state==previous) return true;
        for(size_t i=0;i<used;++i) {
            auto& e=entries[i];
            bool show=(e.pages&section) && (e.kinds&(1u<<k));
            switch(e.gate) {
                case Always:break;
                case MapOn:show=show && pins;break;
                case Orient:show=show && (k || fixed);break;
                case Variant:show=show && e.variant==selected;break;
            }
            if(show==e.visible) continue;
            if(owner->set_visible(e.handle,show)!=VISE_OK) return false;
            e.visible=show;
        }
        if(previous.section!=section) signalPhone(section==Phone);
        previous=state;
        return true;
    }
    bool addPreview() {
        using namespace previewMenu;
        const U l=language;
        static_assert(count==std::size(loc::clips));
        const char* groups[count]{};
        for(U i=0;i<count;++i) groups[i]=loc::clips[i][l];
        constexpr const char* numbers[]={"1","2","3","4","5","6","7","8","9","10","11","12","13","14","15","16","17","18","19"};
        if(!list(Preview,loc::selectClip[l],l==12?"选择动作类别。":loc::hints[2][l],groups,group.load(),choose)) return false;
        for(U i=0;i<count;++i) {
            const U n=clips::groups[i].count;
            if(n<=1) continue;
            if(!list(Preview,loc::variant[l],l==12?"选择同一动作的不同版本。":loc::hints[2][l],numbers,
                     variant[i].load(),number,15,Variant,i,&variant[i],n)) return false;
        }
        if(!action(Preview,loc::label(37)[l],l==12?"播放结束后保持最后一帧。":loc::states[5][l],previewMenu::play)) return false;
        constexpr vise_menu_action_fn stage[]={fishStage<0>,fishStage<1>,fishStage<2>};
        for(U i=0;i<std::size(stage);++i)
            if(!action(Behaviour,loc::actions[i+3][l],l==12?"单独预览这一段动作，不生成鱼。":loc::hints[0][l],stage[i],1)) return false;
        return true;
    }
    void detach(const Api* api) {
        if(page && api && api==owner) api->unregister_submenu(page);
        *this={};
        current.store(Home);
    }
    bool mount(const Api* api,U gameLanguage=gbwstd::current.load()) {
        const U l=gbwglyph::language(gameLanguage);
        language=l;
        if(!api || api->size<offsetof(Api,set_visible)+sizeof(api->set_visible) ||
           api->abi_major!=VISE_MENU_EXT_ABI_MAJOR || !api->register_submenu ||
           !api->register_list || !api->register_toggle || !api->set_visible ||
           !api->unregister_submenu || !api->register_action || !api->register_info ||
           !api->set_info_text || !api->is_menu_open) return false;
        if(api->register_submenu(id,text("Grand Bird Watch"),text(stdtext::help[l]),&page)!=VISE_OK)
            return false;
        owner=api;current.store(Home);
        auto fail=[&]{detach(api);return false;};
        auto report=[&](U pages,const char* label,Handle& h,U kinds=15,Gate gate=Always){
            auto* slot=track(pages,kinds,gate);
            if(!slot || api->register_info(id,text(label),text(loc::wait[l]),slot)!=VISE_OK) return false;
            h=*slot;return true;
        };
        auto info=[&](U pages,Row i,U kinds=15,Gate gate=Always){
            return report(pages,labels[i][l],rows[i],kinds,gate);
        };
        if(!action(Home,loc::pages[0][l],l==12?"选择鸟种，查找野鸟或预览动作。":loc::linkHint(0,l),navigate<Home,Birds>) ||
           !action(Home,loc::pages[5][l],l==12?"显示所选鸟种的生成点，调整地图范围。":loc::linkHint(5,l),navigate<Home,Map>) ||
           !action(Home,loc::pages[1][l],l==12?"听声辨鸟的设置和状态。":loc::linkHint(1,l),navigate<Home,Phone>) ||
           !action(Home,loc::maintenance[l],l==12?"写入调试日志或重载观鸟模组。":loc::label(56)[l],navigate<Home,Service>) ||
           !action(primary,stdtext::back[l],l==12?"返回观鸟主菜单。":loc::pages[7][l],navigate<primary,Home>) ||
           !action(sections,stdtext::back[l],l==12?"返回鸟类调试。":loc::pages[8][l],navigate<sections,Birds>)) return fail();
        const char* names[speciesCount]{};
        for(U i=0;i<speciesCount;++i) names[i]=loc::species[i][l];
        if(!list(Birds|sections|Map,loc::selectSpecies[l],l==12?"鸟类调试和栖息地地图共用所选鸟种。":loc::selectSpecies[l],
                 names,selectedSpecies.load(),selectSpecies) ||
#ifdef GBW_TEQUILA_NATIVE
           !action(Birds,loc::pages[2][l],loc::linkHint(2,l),navigate<Birds,Field>) ||
#else
           !action(Birds,loc::pages[2][l],l==12?"单次查找、定位与野生鸟。":stdtext::find[l],navigate<Birds,Field>) ||
           !action(Birds,loc::spawnTest[l],l==12?"选择生成方式，在眼前或栖息地生成测试鸟。":stdtext::spawnMode[l],navigate<Birds,SpawnTest>) ||
#endif
           !action(Birds,loc::pages[3][l],l==12?"查看所选鸟种的专属动作和鸣声。":loc::linkHint(3,l),navigate<Birds,Behaviour>) ||
           !action(Birds,loc::pages[4][l],l==12?"按类别和编号预览通用动作。":loc::linkHint(4,l),navigate<Birds,Preview>) ||
           !action(Birds,loc::speciesState[l],l==12?"查看图鉴、羽色与鸟种状态。":loc::linkHint(6,l),navigate<Birds,Details>)) return fail();
#ifdef GBW_TEQUILA_NATIVE
        // The native controller offers both searches for every species.
        if(!action(Field,loc::label(42)[l],loc::hint(42,l),request<FindLatest>) ||
           !action(Field,loc::label(43)[l],loc::hint(43,l),request<Locate>) ||
           !report(Field,loc::label(44)[l],nearbyRow) || !info(Field,Location)) return fail();
#else
        // Both variants occupy a single visible slot with their original
        // controller callbacks. The 120 metre locator is independent of ID.
        for(U i:{1u,3u}) {
            const auto& a=spawnActions[i];
            if(!action(Field,(a.kind?stdtext::find:stdtext::findKf)[l],stdtext::pin[l],a.callback,a.kind?14:1)) return fail();
        }
        if(!info(Field,Location) || !info(Field,Natural,1) || !report(Field,stdtext::last[l],nearbyRow,14) ||
           !toggle(Field,stdtext::wild[l],l==12?"允许在野外遇到夜鹭、乌鸫和夜鹰。":stdtext::natural[l],
                   wildEnabled.load(),toggleWild,14) ||
           !list(Field,stdtext::rate[l],l==12?"每处栖枝独立判断，默认 3 倍。":"3x",rates,Habitat::rateIndex.load(),rateChanged,1) ||
           !toggle(Field,stdtext::automatic[l],l==12?"每 4.5 秒在 120 米内查找可用栖枝。":"4.5 s / 120 m",
                   Habitat::autoScan.load(),autoScanChanged,1) ||
           !action(Field,stdtext::refresh[l],l==12?"刷新 120 米内的野生鸟。":"120 m",request<RespawnNearby>,1) ||
           !info(Field,Refresh,1)) return fail();
#endif
        const char* views[std::size(loc::views)]{};
        for(U i=0;i<std::size(views);++i) views[i]=loc::views[i][l];
        static_assert(std::size(views)==std::size(previewMenu::angles));
#ifdef GBW_TEQUILA_NATIVE
        const char* modes[]={loc::modes[0][l],loc::modes[1][l]};
        if(!list(Preview,loc::label(41)[l],loc::hint(41,l),modes,previewMenu::hold.load(),previewMenu::setMode) ||
           !list(Preview,loc::label(40)[l],loc::pages[4][l],views,previewMenu::angle.load(),previewMenu::orient,15,Orient)) return fail();
#else
        const char* modes[]={stdtext::natural[l],loc::modes[1][l]};
        if(!list(SpawnTest,stdtext::spawnMode[l],l==12?"自然活动或固定原地。切换方式会结束当前预览。":loc::hints[3][l],
                 modes,previewMenu::hold.load(),previewMenu::setMode) ||
           !list(tests,loc::label(40)[l],l==12?"原地转动预览鸟。":loc::pages[4][l],
                 views,previewMenu::angle.load(),previewMenu::orient,15,Orient) ||
           !action(SpawnTest,stdtext::spawn[l],l==12?"按所选方式在镜头前生成。":stdtext::spawnMode[l],viewSpawn)) return fail();
        for(U i:{0u,2u}) {
            const auto& a=spawnActions[i];
            if(!action(SpawnTest,(a.kind?stdtext::site:stdtext::perch)[l],l==12?a.hint:"120 m",a.callback,a.kind?14:1)) return fail();
        }
        if(!info(SpawnTest,Scale,1) ||
           !action(SpawnTest,stdtext::scale[l],l==12?tools[2].hint:stdtext::size[l],tools[2].callback,1)) return fail();
#endif
        for(U i=0;i<std::size(actions);++i) {
            const auto& a=actions[i];
            const U n=i<3?i+2:i+7;
            if(!action(Behaviour,loc::label(n)[l],l==12?a.hint:loc::hint(n,l),a.callback,1u<<a.kind)) return fail();
        }
        if(!addPreview()) return fail();
        for(U i:{0u,1u}) {
            const auto& a=tools[i];
            if(!action(Behaviour,loc::actions[i+6][l],l==12?a.hint:loc::hints[1][l],a.callback,1)) return fail();
        }
#ifdef GBW_TEQUILA_NATIVE
        if(!action(Behaviour|Preview,loc::label(38)[l],loc::hint(38,l),request<ClearBirds>) ||
           !report(Behaviour|Preview,loc::label(39)[l],result) || !info(Behaviour|Field,Result)) return fail();
#else
        if(!action(Birds|tests,loc::label(38)[l],l==12?"清理测试鸟、道具和待生成任务，保留野生鸟。":loc::hints[0][l],request<ClearBirds>) ||
           !report(tests,loc::label(39)[l],result) || !info(tests|Field,Result)) return fail();
#endif
        const char* zooms[std::size(loc::zooms)]{};
        for(U i=0;i<std::size(zooms);++i) zooms[i]=loc::zooms[i][l];
#ifdef GBW_TEQUILA_NATIVE
        const char* points=loc::label(49)[l];
#else
        const char* points=stdtext::points[l];
#endif
        if(!toggle(Map,points,l==12?"按距离分批显示，每批最多 24 个标记。":loc::hints[5][l],
                   shore::mapMode.load(),shore::mapChanged) ||
           !list(Map,loc::label(50)[l],l==12?"以导航点为中心，没有导航点时以玩家为中心。":loc::hints[6][l],
                 zooms,shore::mapView.load(),shore::zoomChanged,15,MapOn) ||
           !toggle(Map,loc::label(52)[l],l==12?"仅显示水边的高处栖枝。":stdtext::shore[l],
                   shore::elevated.load(),shore::heightChanged,1,MapOn) ||
           !info(Map,Perches,15,MapOn) ||
           !action(Map,loc::label(51)[l],l==12?"显示接下来的 24 个生成点。":loc::hints[5][l],shore::next,15,MapOn)) return fail();
        if(!report(Details,loc::label(45)[l],colors) || !info(Details,Label) ||
           !report(Details,loc::label(54)[l],habitat,14)) return fail();
#ifdef GBW_TEQUILA_NATIVE
        if(!action(Service,loc::label(55)[l],"vise.log",request<Report>) ||
#else
        if(!info(Details,Herons,1) || !info(Details,State,1) || !info(Details,Spawns,1) ||
           !info(Details,Prey,1) || !info(Details,Activity,1) || !info(Details,Feeding,1)) return fail();
        if(!action(Service,stdtext::log[l],l==12?tools[3].hint:"vise.log",tools[3].callback) ||
           !info(Service,Logs) ||
#endif
           !action(Service,loc::label(56)[l],l==12?"仅热切换 Grand Bird Watch。":"Grand Bird Watch",request<ReloadBirds>) ||
           !visibility()) return fail();
#ifdef GBW_TEQUILA_NATIVE
        status("Animation controls ready: direct menu, 4 species, 17 groups and 3 fishing stages");
        status("Bird finder ready: latest and nearest, 500 m, one shot");
        status("native menu ready: 4 sections, 500 m finder, phone tab 9");
#endif
        status("VISE debug menu ready");
        return true;
    }
    bool refresh(const Controller& c) {
        if(!visibility()) return false;
        const U l=language,k=selectedSpecies.load();
        if(k>=speciesCount) return false;
#ifndef GBW_TEQUILA_NATIVE
        char logs[16];
        std::snprintf(logs,sizeof logs,"%u",c.reports);
        if(previous.section==Service) return setInfo(rows[Logs],logs);
#endif
        const auto& p=c.preview;
        const char* progress=loc::states[p.state][l];
        const std::string_view source=p.info;
        if(p.state==Preview::Failed) {
            if(source.ends_with("请朝向地面") || source.ends_with("请选择平坦地面")) progress=stdtext::lookDown[l];
            if(source.ends_with("动作加载超时")) progress=stdtext::timeout[l];
            if(source.ends_with("重扫资源")) progress=stdtext::rescan[l];
        }
        char preview[192]{};
        if(l==12) progress=p.info;
        else if(p.state!=Preview::Empty && p.group<=previewMenu::count && p.kind<speciesCount) {
            const char* clip=p.still?loc::modes[1][l]:
                p.overrideClip.dict==daySleep.dict?loc::actions[14][l]:
                p.overrideClip.dict==nightCall.dict?loc::actions[15][l]:
                walkTake(p.overrideClip)?loc::actions[10][l]:
                p.overrideClip.dict==wormPull.dict?loc::actions[11][l]:
                p.overrideClip.dict==heronIdle.dict?loc::actions[8][l]:
                p.overrideClip.dict?loc::actions[p.kind==1?9:p.kind==2?12:p.kind==3?16:0][l]:
                p.group==previewMenu::count?loc::actions[3+p.variant%3][l]:loc::clips[p.group][l];
            if(p.kind==2 && !p.still && (walkTake(p.overrideClip) || songIndex(p.overrideClip)!=~0u))
                std::snprintf(preview,sizeof preview,"%s %u / %.2f s / %s",clip,1+(walkTake(p.overrideClip)?p.walks.last:p.songs.last),p.overrideClip.ms*.001f,progress);
            else if(p.still || p.overrideClip.dict || p.group==previewMenu::count)
                std::snprintf(preview,sizeof preview,"%s / %s",clip,progress);
            else std::snprintf(preview,sizeof preview,"%s %u / %s",clip,p.variant+1,progress);
            progress=preview;
        }
        if(!setInfo(result,progress)) return false;
        char color[96];
        const U mask=(plumage.mask>>(3*k))&7;
        const U loaded=(mask&1)+((mask>>1)&1)+(mask>>2);
        const char* pool=plumage.source==Plumage::Serving?(loaded==3?loc::loaded[l]:loc::states[2][l]):
            plumage.source==Plumage::Offline?loc::offline[l]:loc::wait[l];
        std::snprintf(color,sizeof color,"%s %u/3",pool,loaded);
        if(!setInfo(colors,!plumage.subscribed?loc::unavailable[l]:!plumage.replied?loc::wait[l]:color)) return false;
        const auto& d=k?additionalNames[k-1]:discovery;
        const char* guide=d.registered?loc::registered[l]:d.stopped?loc::unavailable[l]:loc::wait[l];
        const char* feedback=stdtext::feedback(c.feedback,l);
        const std::string_view m=shore::mapInfo;
        char map[144];
        if(auto sep=m.find(" | ");sep!=m.npos)
            std::snprintf(map,sizeof map,"%s%s",m.starts_with("Waypoint")?loc::waypoint[l]:loc::player[l],m.data()+sep);
        else std::snprintf(map,sizeof map,"%s",m=="Off"?loc::off[l]:m=="No indexed sites"?loc::miss[l]:loc::unavailable[l]);
        const std::string_view pos=c.locator.info;
        char location[160];
        const auto a=pos.find(" / "),b=pos.rfind(" / ");
        if(a!=pos.npos && a!=b)
            std::snprintf(location,sizeof location,"%s / %s%s",stdtext::direction(pos.substr(0,a))[l],
                          stdtext::direction(pos.substr(a+3,b-a-3))[l],pos.data()+b);
        else std::snprintf(location,sizeof location,"%s",stdtext::direction(pos)[l]);
#ifdef GBW_TEQUILA_NATIVE
        char counts[112];
        const auto search=c.census[k];
        const char* summary=*search?search:loc::none[l];
        if(l!=12 && *search) {
            unsigned count{}; float distance{};
            int fields=std::sscanf(search,"%*s · %u 只 · %f 米",&count,&distance);
            const auto mode=(std::string_view(search).starts_with("最新")?loc::newest:loc::nearest)[l];
            if(fields==2) std::snprintf(counts,sizeof counts,"%s · %u · %.1f m",mode,count,double(distance));
            else std::snprintf(counts,sizeof counts,"%s · %u",mode,count);
            summary=fields>0?counts:loc::none[l];
        }
        const std::string_view message=c.feedback;
        if(message=="已标记最新发现的野鸟" || message=="已标记最近的野鸟") feedback=loc::marked[l];
        else if(message=="500 米内未找到该种野鸟") feedback=loc::miss[l];
        else if(message=="已生成测试鸟") feedback=stdtext::done[l];
        else if(message=="等待原生羽色服务" || message=="等待 12 张羽色贴图" || message=="等待四种鸟的模型注册")
            feedback=loc::wait[l];
        return setInfo(rows[Perches],map) && (!k || setInfo(habitat,loc::periods[k-1][l])) &&
               setInfo(nearbyRow,summary) && setInfo(rows[Label],guide) &&
               setInfo(rows[Location],location) && setInfo(rows[Result],feedback);
#else
        if(k) {
            unsigned wild{},test{},pending{};
            char counts[128];
            const bool read=std::sscanf(c.census[k],"%u wild / %u test / %u pending",&wild,&test,&pending)==3;
            if(read) std::snprintf(counts,sizeof counts,"%s  %u / %u / %u",stdtext::wildCounts[l],wild,test,pending);
            return setInfo(rows[Perches],map) && setInfo(habitat,loc::periods[k-1][l]) &&
                   setInfo(nearbyRow,read?counts:loc::none[l]) && setInfo(rows[Label],guide) &&
                   setInfo(rows[Location],location) && setInfo(rows[Result],feedback);
        }
        const char* state=c.mode==Mode::Finding?stdtext::searching[l]:
            c.mode==Mode::DebugSpawn?stdtext::perch[l]:
            c.staying || c.opening?stdtext::branch[l]:
            c.fromBranch() && c.current.dict==seek.dict?loc::actions[0][l]:
            c.mode==Mode::Idle && !c.jobs.empty()?loc::states[1][l]:
            c.mode==Mode::Idle?(c.pending.waiting?loc::states[2][l]:stdtext::natural[l]):
            c.mode==Mode::Loading?loc::states[2][l]:c.mode==Mode::Starting?loc::states[3][l]:
            c.current.dict==seek.dict?stdtext::searching[l]:c.current.dict==rest.dict?stdtext::branch[l]:
            c.current.dict==hunt.dict?loc::actions[3][l]:c.current.dict==carry.dict?loc::actions[4][l]:loc::actions[5][l];
        char phase[120],spawns[48],activity[48],feeding[48];
        if(c.mode==Mode::Playing && !c.staying && !c.opening) {
            std::snprintf(phase,sizeof phase,"%s %.0f%%",state,c.phase*100.f);
            state=phase;
        }
        std::snprintf(spawns,sizeof spawns,"%u / %zu / %u",c.spawned,c.jobs.size(),c.failed);
        std::snprintf(activity,sizeof activity,"%u / %u",c.sightings,c.whistle.count);
        std::snprintf(feeding,sizeof feeding,"%u / %u / %u",c.launches,c.successes,c.meals);
        char prey[112];
        const std::string_view last=c.lastCatch;
        const char* fish=c.pending.waiting?loc::states[2][l]:last=="None"?"-":last=="Swallowed"?stdtext::done[l]:stdtext::caught[l];
        if(c.fish.valid() || c.swallowed) {
            if(c.strikes && !c.swallowed)
                std::snprintf(prey,sizeof prey,"%s %u / %.0f%%",stdtext::hits[l],c.strikes,c.fishRatio*100);
            else std::snprintf(prey,sizeof prey,"%s / %.0f%%",
                               c.swallowed?stdtext::done[l]:c.caught?stdtext::caught[l]:loc::ready[l],c.fishRatio*100);
            fish=prey;
        }
        const auto& survey=c.flight.natural;
        const auto& h=c.habitat;
        const bool local=h.closest.valid() && h.local;
        char found[96];
        const char* natural=survey.unknown?stdtext::unknown[l]:loc::miss[l];
        if(!survey.scanned) natural=loc::none[l];
        else if(!survey.readable && !local) natural=loc::unavailable[l];
        else if(survey.count || local) {
            std::snprintf(found,sizeof found,"%u / %s %.1f m",local?h.native+h.local:survey.count,loc::nearest[l],local?h.nearest:survey.nearest);
            natural=found;
        }
        const auto& r=c.refresh;
        const auto& stage=r.stopped?stdtext::stopped:r.phase==1?loc::states[7]:r.busy()?stdtext::respawn:stdtext::done;
        char refresh[112],pop[112];
        std::snprintf(refresh,sizeof refresh,"%u / %s",r.kings,stage[l]);
        const std::string_view population=heronPools.info;
        if(population.ends_with(" verified"))
            std::snprintf(pop,sizeof pop,"%.*s / %s",int(population.size()-9),population.data(),loc::ready[l]);
        else if(auto sep=population.find(" / ");sep!=population.npos && population.size()==sep+11)
            std::snprintf(pop,sizeof pop,"%s%s",loc::failed[l],population.data()+sep);
        else std::snprintf(pop,sizeof pop,"%s",population.starts_with("Waiting")?loc::wait[l]:loc::failed[l]);
        const char* values[Count]={std::string_view(r.info)=="Idle"?loc::ready[l]:refresh,natural,feedback,map,pop,location,state,spawns,fish,activity,feeding,
            guide,logs,debugScale.owned?"10x":debugScale.enabled?loc::wait[l]:"1x"};
        for(unsigned i=0;i<Count;++i)
            if(!setInfo(rows[i],values[i])) return false;
        return true;
#endif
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
    static ULONGLONG next{},nextFontCheck{};
    auto wall=GetTickCount64();
    const bool navigation=dirty.exchange(false);
    if(!command && !navigation && wall<next) return;
    next=wall+1000;
    Module m;
    if(panel.owner!=m.api) panel.detach(m.api);
    // VISE exposes no setter for list option strings. Rebuild this one page
    // only while closed. Never cycle handles while the user navigates.
    if(m.api && (!panel.owner || !m.api->is_menu_open())) {
        bool changed=false;
        if(!panel.owner || wall>=nextFontCheck) {
#ifdef GBW_TEQUILA_NATIVE
            changed=gbwglyph::refresh();
#else
            changed=gbwglyph::refresh(true);
#endif
            nextFontCheck=wall+1000;
        }
        if(panel.owner && (changed || panel.language!=gbwglyph::language(gbwstd::current.load()))) panel.detach(m.api);
    }
    bool fresh=!panel.owner;
    if(fresh && !panel.mount(m.api)) return;
    if(m.api->is_menu_open()) next=wall+200;
    else if(current.load()!=Home) current.store(Home);
    else if(!fresh && !command && !navigation && panel.previous.section==Home) return;
    if(!panel.refresh(c)) panel.detach(m.api);
    else if(current.load()==Phone) signalPhone(true);
}
static void shutdown() {
    Module m;
    signalPhone(false);
    panel.detach(m.api);
    commands.store(0);
#ifdef GBW_TEQUILA_NATIVE
    previewMenu::angle.store(0);
    previewMenu::group.store(0);
    previewMenu::selection.store(0);
    for(auto& v:previewMenu::variant) v.store(0);
#else
    spawnClicks.store(0);
    perchClicks.store(0);
#endif
    previewMenu::hold.store(false);
    shore::mapMode.store(0);shore::mapView.store(0);shore::nextPage.store(0);
    shore::elevated.store(false);shore::Map::hide();
}
}
