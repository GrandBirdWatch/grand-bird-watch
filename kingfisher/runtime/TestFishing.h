// Controller methods. Search outwards from the actual foothold. A camera
// high on a bank gives no reliable indication of the pond's elevation.
static constexpr float testWaterReach=50.f,watchWaterReach=40.f;
static constexpr float rings[]={6,9,12,15,18,21,24,28,32,36,watchWaterReach};
static constexpr U sectors=32;
static bool watchLane(Site home,V player,U sample,Site& water,Site& exit) {
    const float r=rings[(sample/sectors)%std::size(rings)];
    // Step around the full circle even if an earlier direction is obstructed.
    const float a=((sample*13)%sectors)*6.2831853f/sectors;
    V at=home.point(r*std::sin(a),r*std::cos(a),0);
    float z{};
    if(!surface(at,z) || z>home.base.z+.10f || home.base.z-z>25.f) return false;
    // Validate the actual dive at water level, independently of the height
    // of the player, camera or perch above the water.
    at.z=z;
    const V back=toward(at,home.base,home.dir);
    for(V dir:{back,V{-back.y,back.x,0},V{back.y,-back.x,0}}) {
        if(!site(at,dir,true,water) || dist(water.base,player)<2.4f) continue;
        if(std::hypot(water.base.x-home.base.x,water.base.y-home.base.y)>watchWaterReach+.01f ||
           dist(water.base,player)>50.f || home.base.z-water.base.z<.25f) continue;
        const auto& tail=path[std::size(path)-1];
        exit={water.point(tail.x,tail.y,tail.z),dir};
        if(dist(exit.base,player)>=2.f) return true;
    }
    return false;
}

struct FishingPlan {
    struct Home {const shore::Point* point;Entity parked;};
    std::vector<Home> homes;
    size_t index{};
    U probe{},checks{},waterHits{},blocked{},tries{},measured{},land{},height{},close{},offscreen{},mapped{};
    bool testing{};
} plan;

// Center the test on the actual underwater catch. By the end of the clip
// the bird has already climbed clear of the water. Check solids there via
// the flight sweep, without requiring deep water under the exit.
static constexpr U testSamples=512;
static constexpr float catchOffset=.55f;
bool testLane(const shore::Point& home,V player,U sample) {
    V at{},dir{};
    if(!sample && (lastTestWater.dir.x || lastTestWater.dir.y)) {
        at=lastTestWater.point(0,catchOffset,0);
        dir=lastTestWater.dir;
        if(std::hypot(at.x-home.at.x,at.y-home.at.y)>testWaterReach) return false;
    } else {
        if(!sample) return false;
        --sample;
        if(sample<home.waterCount) {
            at=home.water[sample];
            ++plan.mapped;
        } else {
            // A world-aligned spiral fills gaps between map cells. Moving the
            // player or repeating the command cannot rotate the samples away.
            const U i=sample-home.waterCount;
            const float a=i*2.39996323f;
            const float r=testWaterReach*std::sqrt(float(i+1)/testSamples);
            at={home.at.x+r*std::cos(a),home.at.y+r*std::sin(a),std::min(home.at.z,player.z)};
        }
        dir=toward(at,player,toward(at,home.at,{0,1,0}));
    }
    ++plan.checks;
    at.z+=2.f;
    float z=NAN;
    if(!invoke<bool>(N::WATER::GET_WATER_HEIGHT,at,&z) || !std::isfinite(z)) {
        if(!invoke<bool>(N::WATER::GET_WATER_HEIGHT_NO_WAVES,at,&z) || !std::isfinite(z)) return false;
    }
    ++plan.measured;
    if(z>home.at.z+.10f || home.at.z-z>25.f) {++plan.height;return false;}
    at.z=z+2.f;
    alignas(16) V normal{};
    float floor=NAN;
    if(invoke<bool>(N::MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD,at,&floor,&normal) &&
       std::isfinite(floor) && floor>z+.03f) {++plan.land;return false;}
    at.z=z;
    location={Site{at,dir}.point(0,-catchOffset,0),dir};
    const auto& tail=path[std::size(path)-1];
    launch={location.point(tail.x,tail.y,tail.z),dir};
    if(dist(at,player)<2.4f || dist(launch.base,player)<2.f) {++plan.close;return false;}
    return true;
}

void testFishing(Entity player,V p,U now) {
    plan={};
    search={};
    auto sites=shore::nearby(p,Respawn::radius);
    for(auto choice:sites) {
        const auto* pt=choice.point;
        if(choice.d<.5f || !PerchSearch::onScreen(pt->at)) continue;
        Entity parked{};
        for(const auto& b:flight.birds)
            if(b.home==pt && b.own && !b.wild && eligible(b.e)) {parked=b.e;break;}
        if(!taken(pt->at,parked) && shore::dry(pt->at)) plan.homes.push_back({pt,parked});
    }
    std::stable_partition(plan.homes.begin(),plan.homes.end(),[](auto h){return h.parked.valid();});
    char line[176];
    std::snprintf(line,sizeof line,"test fishing: player=%.1f,%.1f,%.1f sites=%zu usable in view=%zu water radius=50m",
                  p.x,p.y,p.z,sites.size(),plan.homes.size());
    status(line);
    if(plan.homes.empty()) {
        feedback=sites.empty()?"No native perch within 120 m":"Aim at a free native perch";
        status(feedback);return;
    }
    debug=branchTest=true;
    lastCatch="None";
    feedback="Finding water near perch";
    transition(Mode::Finding,now);
    searchTick(player,p,now);
}
void searchTick(Entity player,V p,U now) {
    if(plan.testing) {
        search.step();
        const auto& home=plan.homes[plan.index];
        const bool reuse=home.parked.valid();
        if(search.found() && PerchSearch::onScreen(home.point->at) &&
           !taken(home.point->at,home.parked) && (!reuse || eligible(home.parked))) {
            branch=search.result();
            lastTestWater=location;
            branch.dir=toward(branch.base,p,branch.dir);
            preyScale=reuse?birdScale(home.parked):debugScale.owned?10.f:1.f;
            if(reuse) {
                testBird=home.parked;
                locator.start(testBird,now);
                feedback="Fishing with perched bird";
            } else enqueue(perchPoint(),branch.dir,now,true);
            transition(Mode::DebugSpawn,now);
            char line[180];
            std::snprintf(line,sizeof line,"test fishing: %s home=%.2f,%.2f,%.2f water=%.2f,%.2f,%.2f probes=%u blocked=%u",
                reuse?"reuse":"spawn",branch.base.x,branch.base.y,branch.base.z,
                location.base.x,location.base.y,location.base.z,plan.checks,plan.blocked);
            status(line);
            return;
        }
        if(!search.exhausted() && !search.found() && now-started<6000) return;
        ++plan.blocked;
        plan.testing=false;
        const auto& stats=search.stats;
        char reason[172];
        std::snprintf(reason,sizeof reason,"test fishing: rejected home=%.1f,%.1f,%.1f body=%u approach=%u waterLane=%u offscreen=%u invalid=%u changed=%d",
                      home.point->at.x,home.point->at.y,home.point->at.z,stats.crowded,stats.routeBlocked,
                      stats.waterBlocked,stats.offscreen,stats.bad,search.found());
        status(reason);
        if(stats.crowded || plan.tries>=8 || search.found()) {
            ++plan.index;plan.probe=plan.tries=0;
        }
    }
    // Bound native work per frame and retry a different water lane if the
    // flight corridor failed. Never fall back to generated branch positions.
    for(U budget=0;budget<16 && plan.index<plan.homes.size() && now-started<6000;++budget) {
        const auto& home=plan.homes[plan.index];
        const V at=home.point->at;
        const bool inView=PerchSearch::onScreen(at);
        if(plan.probe>=1+home.point->waterCount+testSamples || !inView) {
            if(!inView) ++plan.offscreen;
            ++plan.index;plan.probe=plan.tries=0;
            continue;
        }
        const Site target{at,toward(at,p,{0,1,0})};
        if(!testLane(*home.point,p,plan.probe++)) continue;
        ++plan.waterHits;++plan.tries;
        search.indexed(launch,target,home.parked.valid()?home.parked:player,
                       landedAt && dist(at,lastPerch.base)<.01f);
        search.inView(p,hoverPoint());
        plan.testing=true;
        feedback="Checking fishing route";
        return;
    }
    if(plan.index<plan.homes.size() && now-started<6000) return;
    const char* reason=now-started>=6000?"Fishing search timed out":
        plan.waterHits?"Fishing route blocked":plan.offscreen?"Perch left view":
        !plan.measured?"No water reading within 50 m":plan.close?"Dive too close to player":
        plan.land?"Ground above water":"Water outside dive height";
    char line[176];
    std::snprintf(line,sizeof line,"test fishing: %s probes=%u map=%u wet=%u land=%u height=%u near=%u blocked=%u homes=%zu/%zu",
                  reason,plan.checks,plan.mapped,plan.measured,plan.land,plan.height,plan.close,plan.blocked,plan.index,plan.homes.size());
    finish(now,line);feedback=reason;
}
