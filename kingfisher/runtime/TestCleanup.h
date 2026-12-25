// Controller members. A test is a single request, consumed on the script
// thread only. Never enumerate the world to clean up a preview.
struct RetiredTest {
    Entity e;
    U kind;
    Motion clip;
    bool release,deleted;
    U since,frames;
};
struct TestCleanup {
    std::list<RetiredTest> birds;
    std::vector<U> dictionaries;
    U next{},since{};
    bool busy{},blocked{},anchor{},all{},waitFish{},waitWorm{},releaseHunt{},failedPreview{};
} cleanup;

// Count only this controller's live claims. Streaming decides when a
// released page actually leaves GPU memory.
void reportResources() const {
    U manual=0,wild=0,outfits=preview.outfit.request.valid(),held=preview.clip.dict!=0;
    U models[speciesCount]{};
    for(const auto& j:jobs) models[j.kind]=1;
    U modelCount=(pending.direct && pending.waiting)+(wormJob.direct && wormJob.waiting);
    for(auto n:models) modelCount+=n;
    for(const auto& b:flight.birds) if(b.own) ++(b.wild?wild:manual);
    for(const auto& b:flock) {
        ++(b.wild?wild:manual);
        outfits+=b.outfit.request.valid();
        held+=(b.motion.dict!=0)+(b.flight.active?U(std::size(BirdTransit::assets)):0);
    }
    for(const auto& b:cleanup.birds) held+=b.release && b.clip.dict;
    held+=U(cleanup.dictionaries.size())+2*flight.restRequested+flight.deathRequested;
    if(requested || cleanup.releaseHunt) held+=U(std::size(motions));
    char line[175];
    std::snprintf(line,sizeof line,"resources pid=%lu preview=%u manual=%u wild=%u retiring=%zu jobs=%zu models=%u outfits=%u animations=%u props=%u pendingProps=%u",
        GetCurrentProcessId(),U(previewEntity.valid()),manual,wild,cleanup.birds.size(),jobs.size(),modelCount,
        outfits,held,U(fish.valid()+worm.valid()),U(pending.waiting+wormJob.waiting));
    status(line);
}

static bool safeTest(Entity e,U kind) {
    return matchesBird(e,kind) && !PED::IS_PED_A_PLAYER(e) && !ENTITY::IS_ENTITY_ATTACHED(e);
}
static bool stillPlaying(const RetiredTest& b) {
    return b.clip.dict && ENTITY::IS_ENTITY_PLAYING_ANIM(b.e,b.clip.dict,b.clip.clip,1);
}
static void askStop(RetiredTest& b) {
    if(safeTest(b.e,b.kind) && stillPlaying(b))
        invoke<void>(N::TASK::STOP_ANIM_TASK,b.e,b.clip.dict,b.clip.clip,.08f);
}
void retireTest(Entity e,U k,Motion clip,U now,bool release=false) {
    if(!matchesBird(e,k)) {
        if(release && clip.dict) invoke<void>(Stream::REMOVE_ANIM_DICT,clip.dict);
        return;
    }
    if(locator.tracking && locator.target==e) locator.off();
    if(whistle.caller==e) whistle.stop();
    if(thrush.source==e) thrush.stop();
    if(song.source==e) song.stop();
    if(wormOwner==e) {
        cleanup.waitWorm=wormJob.waiting;
        discard(worm,earthworm);
        worm={};wormOwner={};wormShown=false;
    }
    if(flight.grounded==e) flight.grounded={};
    if(flight.perched==e) flight.perched={};
    cleanup.birds.push_back({e,k,clip,release,false,now,0});
    auto& b=cleanup.birds.back();
    if(clip.dict) askStop(b);
    else if(safeTest(e,k)) {
        Preview::remove(e,k);
        b.deleted=true;
    }
}
void clearManual(U now) {
    // Invalidate both queued and submitted requests, including kind 0.
    // Keep submitted task storage alive until the host unpins it.
    for(auto& id:generation) ++id;
    for(auto& count:census) count[0]=0;
    if(whistle.previewLength) {
#ifndef KF_TEST
        if(!whistle.caller.valid() && now-whistle.previewStarted<whistle.previewLength) audio.stop();
#endif
        whistle.previewLength=0;
    }
    if(thrush.test) thrush.stop();
    if(song.test) song.stop();
    for(auto it=flock.begin();it!=flock.end();) {
        auto& b=*it;
        if(b.wild) {++it;continue;}
        b.flight.stop(safeTest(b.e,b.kind)?b.e:Entity{});
        b.outfit.clear();
        retireTest(b.e,b.kind,b.motion,now,true);
        it=flock.erase(it);
    }
    const bool manual=flight.owns(subject) && !flight.wild(subject);
    const auto hunter=subject;
    const auto hunting=activeClip;
    if(mode!=Mode::Idle && (debug || manual)) {
        cleanup.waitFish=pending.waiting;
        cleanup.releaseHunt=requested;
        requested=false;
        finish(now,"Stopping test hunt");
    }
    testBird={};
    for(auto it=flight.birds.begin();it!=flight.birds.end();) {
        const auto& b=*it;
        if(!b.own || b.wild) {++it;continue;}
        retireTest(b.e,0,b.e==hunter?hunting:b.home?b.idle:Motion{},now);
        it=flight.birds.erase(it);
    }
}
void testTick(U now,bool active,bool switched,U& cmd,U& clicks,U& perched) {
    auto& a=cleanup;
    const bool fixed=previewMenu::hold.load();
    U wanted=cmd&(testActions|ClearBirds);
    if(!wanted && fixed && (clicks || perched || (cmd&(SiteSpawn|ViewSpawn))))
        wanted=(perched || (cmd&SiteSpawn))?SiteSpawn:ViewSpawn;
    const bool dismiss=switched || !active || (cmd&ClearPreview);
    if(dismiss || (cmd&StopTest)) {a.next=0;a.anchor=false;}
    // A failed clip has no last frame to show. Drain its ped, dictionary,
    // outfit and prey through the same delayed retirement as a menu click.
    const bool failedPreview=preview.state==Preview::Failed && previewEntity.valid();
    if(wanted || failedPreview || (dismiss && preview.state!=Preview::Empty && !a.busy)) {
        if(!a.busy) {
            a={};a.busy=true;a.since=now;
            a.failedPreview=failedPreview && !wanted && !dismiss;
            a.anchor=!dismiss && selected==preview.kind && preview.fixed==fixed &&
                     (matchesBird(previewEntity,preview.kind) || preview.state==Preview::Queued);
            ++preview.ticket;
            preview.outfit.clear();
            retireTest(previewEntity,preview.kind,preview.clip,now,true);
            previewEntity={};preview.clip={};
            preview.state=Preview::Retiring;
        } else if(a.blocked && wanted) {
            // No automatic retries or second delete on a stale handle.
            a.blocked=false;a.since=now;
            for(auto& b:a.birds) if(!b.deleted) askStop(b);
        }
        if(wanted) a.failedPreview=false;
        if(wanted && !a.all) {clearManual(now);a.all=true;}
        a.next=active?wanted:0;
    }
    if(a.busy) {
        cmd&=~U(testActions|ClearBirds|ClearPreview);
        if(a.all || fixed) {clicks=perched=0;cmd&=~U(ViewSpawn|SiteSpawn);}
        for(auto it=a.birds.begin();it!=a.birds.end();) {
            auto& b=*it;
            // Some builds invalidate the handle only at the next frame.
            if(b.deleted && now==b.since) {++it;continue;}
            if(matchesBird(b.e,b.kind)) {
                if(!b.deleted && ++b.frames>=3 && now-b.since>=120 &&
                   safeTest(b.e,b.kind) && !stillPlaying(b)) {
                    Preview::remove(b.e,b.kind);
                    b.deleted=true;
                }
                ++it;continue;
            }
            if(b.release && b.clip.dict) {
                motionStatus("Test animation released",b.kind,b.clip);
                invoke<void>(Stream::REMOVE_ANIM_DICT,b.clip.dict);
            }
            it=a.birds.erase(it);
        }
        const bool pendingTest=std::any_of(jobs.begin(),jobs.end(),[&](const auto& j) {
            return !j.wild && (a.all || j.previewTicket);
        });
        a.waitFish&=pending.waiting;
        a.waitWorm&=wormJob.waiting;
        const bool waiting=pendingTest || a.waitFish || a.waitWorm;
        if(!a.birds.empty() || waiting) {
            if(!a.blocked && now-a.since>=(waiting?12500u:1000u)) {
                a.blocked=true;a.next=0;
                status("Test cleanup timeout: new action cancelled");
            }
            feedback=a.blocked?"清理未完成，已取消播放":"正在清理测试鸟";
            if(!a.failedPreview || a.blocked) std::snprintf(preview.info,sizeof preview.info,"%s",feedback);
            return;
        }
        if(a.releaseHunt) for(auto m:motions) invoke<void>(Stream::REMOVE_ANIM_DICT,m.dict);
        a.releaseHunt=false;
        for(U id:a.dictionaries) invoke<void>(Stream::REMOVE_ANIM_DICT,id);
        a.dictionaries.clear();
        a.busy=false;preview.state=Preview::Empty;
        if(!a.next || a.next==ClearBirds) reportResources();
        if(!(a.next&animations) || !a.anchor) preview.fixed=preview.still=preview.flatStance=false;
        feedback=a.all?"已清除全部测试鸟":"已结束预览";
        if(!a.failedPreview) std::snprintf(preview.info,sizeof preview.info,"暂无预览");
        cmd|=a.next;a.next=0;
    }
}
