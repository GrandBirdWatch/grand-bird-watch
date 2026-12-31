// Controller members. A pinned bird belongs exclusively to Preview. A normal
// manual bird participates in the same daily routine as its wild counterpart.
void pinBird(U k,V at,V dir,U now,bool ground=false) {
    preview.pin(k,at,dir,ground);
    enqueue(at,dir,now,false,false,false,nullptr,{},k);
    jobs.back().previewTicket=preview.ticket;
    feedback="等待生成固定鸟";
}
void placeBird(U k,Role role,V at,V dir,U now,bool wild,bool fixed) {
    const V origin=feet(k,at,dir);
    if(fixed) {pinBird(k,origin,dir,now,role==Role::Ground);return;}
    enqueue(origin,dir,now,false,wild,false,nullptr,{},k);
    jobs.back().anchored=true;jobs.back().role=role;
}
void drawBird(U k,bool wild,Entity player,V p,U now,bool fixed=false) {
    const U hour=invoke<U>(N::CLOCK::GET_CLOCK_HOURS);
    if(hour>=24) return;
    const auto routine=wildSites::routine(k,hour);
    const auto mode=wild?wildSites::Search::Wild:wildSites::Search::Debug;
    Role first=routine;
    if(k==2 && routine==Role::Roost && !nightTime(hour) && dice()%100<45) first=Role::Ground;
    if(k==3 && routine==Role::Roost && dice()%100<38) first=Role::Ground;
    const auto others=perchOccupants(player);
    for(const Role role:{first,Role::Ground,Role::Roost,Role::Hawking,Role::Shallows}) {
        const bool alternative=(role==Role::Ground || role==Role::Roost) &&
            routine==Role::Roost && (k==3 || (k==2 && !nightTime(hour)));
        if(role!=first && !fixed && !alternative) continue;
        V at{},dir{};
        for(int i=0;i<5;++i) {
            if(!wildSites::locate(k,role,p,dice(),mode,at,dir)) break;
            if(!safeSite(role,at)) continue;
            if(wild && !wildSpawn.candidate(at,now)) continue;
            if(std::any_of(others.begin(),others.end(),[&](V other){
                return wild?std::hypot(other.x-at.x,other.y-at.y)<3.f:dist(other,at)<.8f;
            })) continue;
            placeBird(k,role,at,dir,now,wild,fixed);return;
        }
    }
    if(!wild) feedback="120 米内没有合适的空闲栖息地";
}
void inView(U k,Entity player,U now,bool fixed) {
    const auto camera=BirdCamera::read();
    const auto p=pos(player);
    const U hour=invoke<U>(N::CLOCK::GET_CLOCK_HOURS);
    V at=camera.view.point(0,!k && debugScale.owned?6.f:4.5f,0);
    if(!fixed) {
        // The third-person camera may be several metres behind the observer.
        // Place a natural bird outside its own escape distance, even on foot.
        const float ahead=(at.x-p.x)*camera.view.dir.x+(at.y-p.y)*camera.view.dir.y;
        at=Site{at,camera.view.dir}.point(0,std::max(0.f,flightDistance(k,nightTime(hour))+2.5f-ahead),0);
    }
    V probe=at;probe.z+=5;
    alignas(16) V normal{};
    float ground=NAN,water=NAN;
    const bool dry=valid(probe) && invoke<bool>(N::MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD,
                    probe,&ground,&normal) && std::isfinite(ground) && std::abs(ground)<2697;
    const bool wet=valid(probe) && invoke<bool>(N::WATER::GET_WATER_HEIGHT,probe,&water) &&
                   std::isfinite(water) && (!dry || water>ground+.01f);
    if(!dry && !wet) {feedback="请将镜头对准地面";return;}
    at.z=wet?water:ground;
    const V dir=toward(at,p,camera.view.dir);
    if(fixed) {
        if(k) placeBird(k,Role::Ground,at,dir,now,false,true);
        else pinBird(0,LowFlight::standing({at},dir,debugScale.owned?10.f:1.f),dir,now);
        return;
    }
    const bool shallows=k==1 && wet && dry && water-ground<=.36f;
    if((wet && !shallows) || !valid(at) || taken(at) || dist(at,p)<1.5f) {
        feedback="请对准空旷干地或浅水";return;
    }
    const auto role=shallows?Role::Shallows:k==3 && nightTime(hour)?Role::Hawking:Role::Ground;
    placeBird(k,role,at,camera.view.dir,now,false,false);
}
void fixedSpawn(Entity player,U now,bool habitat) {
    if(!habitat) {inView(selected,player,now,true);return;}
    const V p=pos(player);
    if(selected) {drawBird(selected,false,player,p,now,true);return;}
    const auto others=perchOccupants(player);
    const auto choices=shore::nearby(p,Respawn::radius);
    for(bool high:{true,false}) for(const auto& choice:choices) {
        const auto& site=*choice.point;
        if(high!=site.high || !freePerch(site,p,others,false)) continue;
        const auto dir=toward(site.at,p,{0,1,0});
        pinBird(0,LowFlight::standing(site,dir,debugScale.owned?10.f:1.f),dir,now);return;
    }
    feedback="镜头内没有空闲栖枝";
}
bool needsFlockFrames() const {
    return std::any_of(flock.begin(),flock.end(),[](const Resident& b){return b.anchored;});
}
static float flightDistance(U k,bool night) {
    if(k==1) return night?8.f:10.f;
    if(k==2) return night?3.5f:2.5f;
    return night?4.f:1.65f;
}
void react(Resident& b,V p,float d,bool night,U now) {
    if(!b.anchored) return;
    // A close manual spawn has time to settle before reacting to the observer.
    bool close=(b.wild || now-b.born>=4000) && !b.flight.active;
    const bool flee=invoke<bool>(N::PED::IS_PED_FLEEING,b.e);
    const bool danger=close && d<flightDistance(b.kind,night);
    const bool hurt=invoke<bool>(N::PED::IS_PED_RAGDOLL,b.e);
    if(danger || flee || hurt) {
        b.flight.stop(b.e);interrupt(b);
        if(b.kind==2 && !hurt) playAlarm(b.e,pos(b.e),now,false);
        b.anchored=false;
        if(danger && !flee && !hurt) {
            const auto at=pos(b.e);
            const auto dir=toward(p,at,{1,0,0});
            invoke<void>(N::TASK::TASK_FLY_TO_COORD,b.e,2.f,Site{at,dir}.point(0,20,5),false,false);
        }
    } else if(close && b.kind==2 && !night && b.role==Role::Ground) {
        if(d>8.f) b.alert=false;
        if(d<6.f && !b.alert) {
            b.alert=b.retreat=true;
            if(b.motion.dict==rest.dict || clips::same(b.motion,clips::Idle[0])) interrupt(b);
        }
    }
}
void flockTick(U now,Entity player,bool active,U cmd) {
    if(flock.empty() && (!active || (!selected && (!wildEnabled.load() || now-scanTime<6000)))) return;
    const V p=active?pos(player):V{};
    U wildCount[speciesCount]{},manual[speciesCount]{},pendingCount[speciesCount]{};
    // The display radius (120 m) and unload radius (145 m) intentionally
    // differ. A still-resident bird must keep its slot throughout that gap.
    U liveWild[speciesCount]{},liveManual[speciesCount]{};
    for(auto& j:jobs) if(j.kind && !j.previewTicket) {
        ++pendingCount[j.kind];
        if(!j.wild) ++liveManual[j.kind];
    }
    const U hour=active?invoke<U>(N::CLOCK::GET_CLOCK_HOURS):24;
    const bool night=nightTime(hour);
    if(!nightjarCallTime(hour)) song.scheduled=false;
    else if(!song.scheduled || song.twilight!=peak(hour)) {
        song.twilight=peak(hour);
        song.repeats=song.twilight?1+dice()%2:0;
        armSong(now,song.twilight?6000+dice()%6001:21000+dice()%40001);
    }
    bool due=song.scheduled && now-song.base>=song.delay && !song.playing &&
        !(preview.kind==3 && preview.clip.dict==nightCall.dict &&
          (preview.state==Preview::Playing || preview.state==Preview::Starting));
    const bool find=selected && (cmd&FindSpecies);
    Entity nearest{};
    float meters=120.f;
    for(auto it=flock.begin();it!=flock.end();) {
        auto& b=*it;
        const bool ours=matchesBird(b.e,b.kind) && !ENTITY::IS_ENTITY_ATTACHED(b.e) && !PED::IS_PED_A_PLAYER(b.e);
        const bool validBird=ours && !ENTITY::IS_ENTITY_DEAD(b.e);
        const float d=validBird && active?dist(pos(b.e),p):INFINITY;
        if(!validBird || (!active && !exists(player)) || (active && d>145.f)) {
            if(locator.tracking && locator.target==b.e) locator.start({},now);
            b.flight.stop(validBird?b.e:Entity{});b.outfit.clear();
            if(validBird) Preview::remove(b.e,b.kind);
            else if(ours) LowFlight::relinquish(b.e);
            b.release();
            it=flock.erase(it);continue;
        }
        if(!active) {++it;continue;}
        if(b.period!=night) {
            b.period=night;b.lastMove=now;b.moveAfter=0;
            b.retreat=b.alert=b.sang=false;
            if(b.kind==3 && night) b.moveAfter=13500+dice()%5501;
        }
        react(b,p,d,night,now);
        poseResident(b,now,hour,p,due);
        if(b.kind==3) b.outfit.update(b.e,b.anchored && !night && !b.flight.active,now);
        if(b.wild) ++liveWild[b.kind]; else ++liveManual[b.kind];
        if(d<=120) {
            if(b.wild) ++wildCount[b.kind]; else ++manual[b.kind];
            if(find && b.kind==selected && d<=meters) {meters=d;nearest=b.e;}
        }
        ++it;
    }
    if(!active || !valid(p)) return;
    const bool scan=wildEnabled.load() && now-scanTime>=6000 && !cleanup.busy && !refresh.busy() && heronPools.verified;
    if(scan) {
        scanTime=now;
        if(due && !wildCount[3] && !manual[3] && !pendingCount[3]) {
            V distant{},dir{};
            if(distantNightjar(p,dice(),distant,dir)) {
                song.start({},distant,now);
                nextCall(now,hour);
            }
        }
    }
    for(U k=1;k<speciesCount;++k) {
        if(find && k==selected) std::snprintf(census[k],sizeof census[k],"%u wild / %u test / %u pending",wildCount[k],manual[k],pendingCount[k]);
        if(scan && !liveWild[k] && !pendingCount[k] && (!lastDraw[k] || now-lastDraw[k]>=25000) &&
           dice()%100<odds(k,hour) && !(cmd&(SiteSpawn|ViewSpawn|ClearBirds))) {
            lastDraw[k]=now;
            drawBird(k,true,player,p,now);
        }
    }
    if(!selected) return;
    if(find) {
        ++findRequests;
        locator.start(nearest,now,selected);
        feedback=nearest.valid()?"已标记所选鸟":"120 米内没有找到该鸟";
    }
    if(cmd&(SiteSpawn|ViewSpawn)) {
        if(liveManual[selected]>=6) {feedback="请先清除所有测试鸟";return;}
        if(cmd&SiteSpawn) drawBird(selected,false,player,p,now);
        else inView(selected,player,now,false);
    }
}
