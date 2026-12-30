// Optional integration run for the local single-player build. The host starts
// it once with GBW_FIELD_CHECK=1. Use only the private, reversible preview
// path. No input simulation, clock changes, teleports or persistent settings.
struct FieldCheck {
    struct Case { U kind,command; Motion clip; const char* name; };
    static constexpr Case cases[]{
        {2,WalkPreview,groundWalk,"walk"}, {2,PullPreview,wormPull,"worm"},
        {2,SongPreview,species[2].display,"blackbird song"},
        {1,WatchPreview,heronIdle,"heron idle"}, {1,StrikePreview,species[1].display,"heron strike"},
        {3,SleepPreview,daySleep,"sleep"}, {3,CallPreview,nightCall,"call"},
        {3,WingPreview,species[3].display,"wing lift"}
    };
    bool enabled{},armed{},running{},seen{},outfit{},grip{},sound{};
    U index{},start{},passed{},observed{};
    float distance{};
    void configure() {
        char value[4]{};
        enabled=GetEnvironmentVariableA("GBW_FIELD_CHECK",value,sizeof value)==1 && value[0]=='1';
        if(enabled) status("field check waiting for gameplay");
    }
    U tick(Controller& c,U now,bool ready,U cmd) {
        if(!enabled) return cmd;
        auto& p=c.preview;
        const U expected=running?cases[index].kind:0;
        if(cmd || selectedSpecies.load()!=expected || (running && !ready)) {
            enabled=false;
            status("field check cancelled");
            if(running && !cmd) return ClearPreview;
            return cmd;
        }
        if(!running) {
            if(!ready) {armed=false;return 0;}
            if(!armed) {start=now;armed=true;return 0;}
            if(now-start<5000 || !heronPools.verified || p.state!=Preview::Empty) return 0;
        } else {
            const auto& test=cases[index];
            const bool selected=test.command==WalkPreview?walkTake(p.clip)!=nullptr:
                                test.command==SongPreview?songIndex(p.clip)!=~0u:clips::same(p.clip,test.clip);
            if(p.state==Preview::Playing && selected && matchesBird(previewEntity,test.kind)) {
                ++observed;
                if(!seen) {
                    Visibility visibility(previewEntity);
                    seen=visibility.visible && visibility.ready && visibility.alpha>0;
                }
                if(test.command==WalkPreview) distance=std::max(distance,dist(pos(previewEntity),p.walkOrigin));
                if(test.kind==3) outfit|=p.outfit.applied &&
                    p.outfit.target==(test.command==SleepPreview?NightjarOutfit::asleep:NightjarOutfit::awake);
                if(test.command==PullPreview) grip|=c.wormOwner==previewEntity && c.wormShown && bait(c.worm,earthworm);
                if(test.command==CallPreview) sound|=c.song.test && c.song.playing;
                if(test.kind==2 && test.command==SongPreview)
                    sound|=c.thrush.test && c.thrush.playing && c.thrush.voice==Voice::Blackbird &&
                           c.thrush.take==songIndex(p.clip);
            }
            if(p.state!=Preview::Held && p.state!=Preview::Failed && now-start<30000) return 0;
            const bool ok=p.state==Preview::Held && seen && observed>=2 && (test.kind!=3 || outfit) &&
                (test.command!=WalkPreview || std::abs(distance-p.route.length())<.025f) &&
                (test.command!=PullPreview || (grip && c.wormOwner==previewEntity && !c.wormShown)) &&
                (test.command!=CallPreview || sound) && (test.kind!=2 || test.command!=SongPreview || sound);
            char line[180];
            std::snprintf(line,sizeof line,"field check %s %s samples=%u visible=%d move=%.3f grip=%d outfit=%d audio=%d / %s",
                ok?"PASS":"FAIL",test.name,observed,seen,distance,grip,outfit,sound,p.info);
            status(line);
            passed+=ok;
            if(++index==std::size(cases)) {
                enabled=false;
                selectedSpecies.store(0);
                std::snprintf(line,sizeof line,"field check complete %u/%u",passed,index);
                status(line);
                return ClearPreview;
            }
        }
        running=true;start=now;seen=outfit=grip=sound=false;distance=0;observed=0;
        selectedSpecies.store(cases[index].kind);
        return cases[index].command;
    }
};
