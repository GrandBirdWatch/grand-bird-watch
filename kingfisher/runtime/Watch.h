// Controller methods. Keep following the occupied branch during route probes.
void beginWatch(U now) {
    automatic=perchOnly=true;
    relocating=wasStaying=false;
    watch={};
    watch.since=now;
    std::minstd_rand rng(now^U(subject.a)^U(subject.b)^U(GetTickCount64()));
    watch.wait=swallowed?std::uniform_int_distribution<U>(30000,50000)(rng):
                         std::uniform_int_distribution<U>(7000,15000)(rng);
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
    if(!play(outbound,now)) {finish(now,"outbound flight unavailable");return;}
    if(debug) feedback="Flying to water";
    if(whistle.caller==subject) whistle.stop();
    flight.takeoff(subject,begin,now,whistle);
    status("leaving home branch for water");
}

bool watchWater(U now,V player) {
    const U elapsed=now-watch.since;
    if(elapsed<watch.wait) return false;
    if(elapsed>watch.wait+24000) {
        finish(now,"no open water in reach, leaving perch",true);
        return true;
    }
    if(pending.waiting || !loaded(hunt) || !loaded(rest)) return false;
    if(watch.checking) {
        watch.route.step();
        if(!watch.route.exhausted() && !watch.route.found()) return false;
        watch.checking=false;
        if(!watch.route.reused() || dist(watch.route.result().base,branch.base)>.10f) return false;
        Site checked{};
        if(!site(watch.water.base,watch.water.dir,true,checked) ||
           dist(checked.base,watch.water.base)>.12f || dist(player,checked.base)<2.4f) return false;
        search=watch.route;
        location=watch.water;launch=watch.exit;
        watch.outbound=true;
        perchOnly=outer=wet=pinFallback=pinChecked=false;
        lastCatch="None";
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
