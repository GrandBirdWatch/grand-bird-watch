// Controller methods. Keep following the occupied branch during route probes.
static constexpr U plungeAt=1030; // First folded-wing pose after the fishing hover.
static bool fishingHours() {
    const int hour=invoke<int>(N::CLOCK::GET_CLOCK_HOURS);
    return hour>=6 && hour<18;
}

void beginWatch(U now) {
    automatic=perchOnly=true;
    relocating=wasStaying=false;
    watch={};
    watch.since=now;
    std::minstd_rand rng(now^U(subject.a)^U(subject.b)^U(GetTickCount64()));
    watch.wait=swallowed?std::uniform_int_distribution<U>(30000,50000)(rng):
                         std::uniform_int_distribution<U>(7000,15000)(rng);
    watch.glance=std::uniform_int_distribution<U>(3200,5600)(rng);
    watch.shortLane=std::bernoulli_distribution(.8)(rng);
    watch.move=swallowed && std::bernoulli_distribution(.55)(rng);
    // The feeding counter has already been booked on landing.
    swallowed=caught=withPrey=false;
    strikes=feedStart=resumeMeal=0;
    location=branch;
    char line[100];
    std::snprintf(line,sizeof line,"watching from branch, next water check in %u ms",watch.wait);
    status(line);
}

void depart(U now) {
    opening=staying=false;
    lastGrip=0;
    begin=expected;
    ENTITY::SET_ENTITY_ROTATION(subject,{0,0,yaw(branch.dir)},2,false);
    Motion outbound=seek;
    outbound.ms=U(std::clamp(700.f+dist(begin,launch.base)*120.f,1450.f,6600.f));
    if(watch.direct) outbound.ms=U(std::clamp(230.f+dist(begin,hoverPoint())*98.f,650.f,1400.f));
    if(!play(outbound,now)) {finish(now,"outbound flight unavailable");return;}
    if(debug) feedback="Flying to water";
    if(whistle.caller==subject) whistle.stop();
    flight.takeoff(subject,begin,now,whistle);
    status(watch.changing?"low flight to a new perch":watch.direct?"short plunge from branch":"leaving home branch for water");
}

// Keep both the old and new corridors until the turn over the water.
// No prey request, meal or hunt counter belongs to a branch change.
bool changeBranch(Site start,V player) {
    for(auto choice:shore::nearby(start.base,18.f)) {
        const V at=choice.point->at;
        if(choice.d<2.f || dist(at,branch.base)<3.f || std::abs(at.z-start.base.z)>4.f ||
           dist(at,player)<2.4f || dist(at,player)>70.f || taken(at,subject) || !shore::dry(at)) continue;
        watch.route.indexed(start,{at,toward(at,start.base,branch.dir)},subject);
        watch.changing=true;
        return true;
    }
    return false;
}

bool watchWater(U now,V player) {
    if(!fishingHours()) {
        watch.roost=true;
        return false;
    }
    if(watch.roost) {
        beginWatch(now);
        return false;
    }
    const U elapsed=now-watch.since;
    if(elapsed<watch.wait) return false;
    if(elapsed>watch.wait+24000 && !watch.changing) {
        // A dry or blocked fishing lane can still have a clear branch nearby.
        watch.checking=watch.direct=false;
        if(changeBranch({expected,branch.dir},player)) return false;
        finish(now,"no open water in reach, leaving perch",true);
        return true;
    }
    if(pending.waiting || !loaded(hunt) || !loaded(rest)) return false;
    if(watch.checking || watch.changing) {
        watch.route.step();
        if(!watch.route.exhausted() && !watch.route.found()) return false;
        if(watch.changing) {
            const auto next=watch.route.result();
            if(!watch.route.found() || taken(next.base,subject) || !shore::dry(next.base) ||
               dist(next.base,player)<2.4f) {
                watch.changing=false;
                if(!watch.checking) {
                    finish(now,"no clear branch transfer, leaving perch",true);
                    return true;
                }
            } else if(!watch.checking) {
                if(whistle.caller==subject) whistle.stop();
                staying=false;lastGrip=0;
                search=watch.route;
                launch={expected,branch.dir};
                advance(now);
                return true;
            }
        } else if(watch.direct) {
            watch.direct=watch.route.found() && !watch.route.detour();
        } else {
            if(!watch.route.reused() || dist(watch.route.result().base,branch.base)>.10f) {
                watch.checking=false;
                return false;
            }
            search=watch.route;
            if(watch.move && changeBranch(watch.exit,player)) return false;
            if(watch.shortLane && !search.detour() && dist(branch.base,watch.water.base)<10.f &&
               branch.base.z-watch.water.base.z<4.5f) {
                // The short strike cuts directly to the top of the plunge.
                // Sweep that chord separately from the return via the water exit.
                watch.route.indexed({watch.water.point(path[0].x,path[0].y,path[0].z),watch.water.dir},branch,subject);
                watch.direct=true;
                return false;
            }
        }
        watch.checking=false;
        Site checked{};
        if(!site(watch.water.base,watch.water.dir,true,checked) ||
           dist(checked.base,watch.water.base)>.12f || dist(player,checked.base)<2.4f) {
            watch.direct=watch.changing=false;
            return false;
        }
        location=watch.water;launch=watch.exit;
        watch.outbound=true;
        outer=wet=pinFallback=pinChecked=false;
        perchOnly=watch.changing;
        if(!watch.changing) lastCatch="None";
        depart(now);
        return true;
    }
    if(watch.attempt && now-watch.probe<150) return false;
    watch.probe=now;
    for(unsigned i=0;i<5;++i) {
        if(!watchLane(branch,player,watch.attempt++,watch.water,watch.exit)) continue;
        watch.route.indexedHome(watch.exit,branch,subject,watch.water.point(path[0].x,path[0].y,path[0].z));
        watch.checking=true;
        break;
    }
    return false;
}
