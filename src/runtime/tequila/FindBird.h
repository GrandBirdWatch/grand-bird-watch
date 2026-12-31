// Members of Controller. Only a button press samples the loaded population.
// Birth order for our own birds is immutable, unlike the time on a perch.
// Ambient peds have no public spawn time. Use full handles and keep the first
// observation for each bird while it stays loaded, across species selections.
struct Sighting { Entity e; uint64_t ordinal; };
struct History {
    std::vector<Sighting> ambient;
    bool sampled{};
};
History recent[speciesCount]{};
void clearSightings() {
    for(auto& h:recent) h={};
    for(auto& line:census) line[0]=0;
}
void findBird(Entity player,V p,U now,bool latest) {
    constexpr float radius=500.f;
    ++findRequests;
    if(!valid(p)) {
        locator.off();
        feedback="无法获取玩家位置";
        return;
    }
    const U k=selected;
    auto& history=recent[k];
    // First snapshot has no evidence that ambient birds are newer than known
    // births. Subsequent newly observed peds share one ordinal per query.
    const uint64_t cohort=history.sampled?++arrivalSerial:0;
    history.sampled=true;
    auto& seen=history.ambient;
    std::erase_if(seen,[&](const Sighting& s){return !matchesBird(s.e,k);});
    std::vector<Entity> eligible;
    Entity best{};
    float meters=INFINITY;
    uint64_t rank{};
    bool local=false;
    auto consider=[&](Entity e,bool owned,uint64_t ordinal) {
        if(!e.valid() || e==player || e==previewEntity || e==testBird ||
           std::find(eligible.begin(),eligible.end(),e)!=eligible.end() ||
           std::any_of(cleanup.birds.begin(),cleanup.birds.end(),[&](const auto& b){return b.e==e;}) ||
           !matchesBird(e,k) || !invoke<bool>(Ent::IS_ENTITY_A_PED,e) || PED::IS_PED_A_PLAYER(e) ||
           ENTITY::IS_ENTITY_DEAD(e) || ENTITY::IS_ENTITY_ATTACHED(e) || invoke<bool>(N::PED::_IS_PED_DYING,e)) return;
        const V at=pos(e);
        if(!valid(at)) return;
        const float d=dist(at,p);
        if(!(d<=radius)) return;
        if(!owned) {
            if(flight.owns(e) || std::any_of(flock.begin(),flock.end(),[&](const Resident& b){return b.e==e;}) ||
               invoke<bool>(Ent::IS_ENTITY_A_MISSION_ENTITY,e)) return;
            const U type=invoke<U>(Ent::GET_ENTITY_POPULATION_TYPE,e);
            if(type<1 || type>6) return;
            const auto prior=std::find_if(seen.begin(),seen.end(),[&](const Sighting& s){return s.e==e;});
            if(prior==seen.end()) seen.push_back({e,cohort});
            else ordinal=prior->ordinal;
        }
        eligible.push_back(e);
        if(!best.valid() || (latest && ordinal!=rank ? ordinal>rank : d<meters)) {
            best=e;meters=d;rank=ordinal;local=owned;
        }
    };
    if(k==0) {
        for(const auto& b:flight.birds) if(b.own && b.wild) consider(b.e,true,b.arrived);
    } else {
        for(const auto& b:flock) if(b.kind==k && b.wild) consider(b.e,true,b.arrived);
    }
    vise_menu::natives::Invoker inv;
    inv.bind(game::host);
    const auto list=vise_menu::scarlett::find_nearby_peds(inv,{player.a,player.b},{p.x,p.y,p.z},radius,SIZE_MAX);
    for(const auto& row:list) if(row.model_hash64==species[k].hash)
        consider({row.handle.lo,row.handle.hi},false,cohort);

    locator.start(best,now,k); // A miss clears the last marker. No retry or automatic retarget.
    auto& line=census[k];
    const auto mode=latest?"最新":"最近";
    if(best.valid()) {
        std::snprintf(line,sizeof line,"%s · %zu 只 · %.1f 米",mode,eligible.size(),meters);
        feedback=latest?"已标记最新发现的野鸟":"已标记最近的野鸟";
    } else {
        std::snprintf(line,sizeof line,"%s · 0 只",mode);
        feedback="500 米内未找到该种野鸟";
    }
    char msg[170];
    std::snprintf(msg,sizeof msg,"Bird finder #%u %s kind=%u radius=500 count=%zu source=%s distance=%.1f",
        findRequests,latest?"latest":"nearest",k,eligible.size(),!best.valid()?"none":local?"spawn":"observed",best.valid()?meters:-1.f);
    status(msg);
}
