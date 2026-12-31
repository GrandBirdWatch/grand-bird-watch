// A site is only a suggestion. Nothing reserves it while a model streams
// or the host owns the asynchronous create task. Keep world peds read-only.
struct WildSpawn {
    struct Impact { V at{}; U when{}; };
    std::array<Impact,8> impacts{};
    U count{},lastShot{},sampled{};
    bool disturbed{},sampledOnce{};
    Entity observer{};
    // One short-lived, read-only observation at a shot. Do not claim the
    // animal, pin a model or keep a carcass alive just for diagnostics.
    struct Witness {
        Entity e{};
        uint64_t model{};
        U since{},checked{};
        bool dead{};
        V last{};
        void report(const char* event,U now,uint64_t current) const {
            char line[176];
            std::snprintf(line,sizeof line,"rabbit %s t=%u +%u handle=%016llX/%016llX model=%016llX xyz=%.1f,%.1f,%.1f",
                event,now,now-since,(unsigned long long)e.a,(unsigned long long)e.b,
                (unsigned long long)current,last.x,last.y,last.z);
            status(line);
        }
        void update(U now) {
            if(!e.valid() || now-checked<150) return;
            checked=now;
            if(!exists(e)) {report("gone",now,0);*this={};return;}
            const auto current=invoke<uint64_t>(Ent::GET_ENTITY_MODEL,e);
            if(current!=model) {report("model changed",now,current);*this={};return;}
            last=pos(e);
            if(!dead && ENTITY::IS_ENTITY_DEAD(e)) {dead=true;report("dead",now,current);}
            if(now-since>=30000) {report("still present",now,current);*this={};}
        }
    } witness;
    U lastCheck{};
    void watchImpact(Entity player,V at,U now) {
        if(lastCheck && now-lastCheck<500) return;
        lastCheck=now;
        Entity list[64]{};
        const auto n=nearby(player,list);
        float best=15.f;
        Witness found{};
        for(unsigned i=0;i<n;++i) {
            const auto e=list[i];
            if(e==player || !exists(e)) continue;
            const auto p=pos(e);
            const float d=dist(p,at);
            if(!(d<best)) continue;
            const auto hash=invoke<uint64_t>(Ent::GET_ENTITY_MODEL,e);
            if(hash!=0x11407CE84A6C4684ull && hash!=0x006B6DFC5EEB3E19ull) continue;
            found={e,hash,now,now,ENTITY::IS_ENTITY_DEAD(e)!=0,p};
            best=d;
        }
        if(!found.e.valid() || found.e==witness.e) return;
        witness=found;
        witness.report(found.dead?"carcass at impact":"live near impact",now,found.model);
    }

    void observe(Entity player,U now) {
        if(player!=observer) {*this={};observer=player;}
        if(sampledOnce && now-sampled<60) return;
        sampledOnce=true;sampled=now;
        witness.update(now);
        const bool firing=invoke<bool>(N::PED::IS_PED_SHOOTING,player);
        alignas(16) V at{NAN,NAN,NAN};
        // A short shot can fall between two script ticks. Some hosts also
        // repeat the last impact for several seconds, so only arm it once.
        if(invoke<bool>(N::WEAPON::GET_PED_LAST_WEAPON_IMPACT_COORD,player,&at) && valid(at) &&
           (!count || dist(at,impacts[(count-1)%impacts.size()].at)>.05f || firing)) {
            impacts[count++%impacts.size()]={at,now};
            watchImpact(player,at,now);
            disturbed=true;lastShot=now;
        }
        if(firing) {disturbed=true;lastShot=now;}
    }
    bool quiet(V at,U now) const {
        if(disturbed && now-lastShot<6000) return false;
        if(witness.e.valid() && dist(witness.last,at)<15.f) return false;
        for(size_t i=0;i<impacts.size() && i<count;++i) {
            const auto& hit=impacts[i];
            if(now-hit.when<45000 && std::hypot(hit.at.x-at.x,hit.at.y-at.y)<15.f) return false;
        }
        return true;
    }
    bool candidate(V at,U now) const {
        return valid(at) && quiet(at,now) && !PerchSearch::onScreen(at);
    }
    static bool occupied(Entity e,Entity player,Entity created,V at) {
        if(e==player || e==created || !exists(e)) return false;
        const V other=pos(e);
        if(!valid(other)) return true;
        const float d=std::hypot(other.x-at.x,other.y-at.y);
        // Include carcasses on the ground under a branch, even when the
        // animal is no longer participating in an ambient scenario.
        return d<3.f || (d<10.f && (ENTITY::IS_ENTITY_DEAD(e) || invoke<bool>(N::PED::_IS_PED_DYING,e)));
    }
    bool clear(Entity player,V at,U now,Entity created={}) const {
        if(!exists(player) || !candidate(at,now)) return false;
        const float d=dist(pos(player),at);
        if(!(d>=6.f && d<=Respawn::radius)) return false;
        bool readable=false;
        Entity list[64]{};
        const auto n=nearby(player,list,&readable);
        for(unsigned i=0;i<n;++i) if(occupied(list[i],player,created,at)) return false;
        // The player's nearby list is bounded and can omit dead animals.
        // Use the same VISE ped inventory as Find Bird only at the two
        // boundaries of a real wild spawn, never during ordinary frames.
        vise_menu::natives::Invoker inv;
        inv.bind(game::host);
        const auto peds=vise_menu::scarlett::find_nearby_peds(inv,{player.a,player.b},
            {at.x,at.y,at.z},24.f,SIZE_MAX);
        if((!readable || n==std::size(list)) && peds.empty()) return false;
        for(const auto& row:peds)
            if(occupied({row.handle.lo,row.handle.hi},player,created,at)) return false;
        return true;
    }
    static void trace(const char* action,U kind,V point,Entity e={}) {
        char line[160];
        std::snprintf(line,sizeof line,"wild %s %s t=%u xyz=%.2f,%.2f,%.2f handle=%016llX/%016llX",
            action,species[kind].name,invoke<U>(N::MISC::GET_GAME_TIMER),point.x,point.y,point.z,
            static_cast<unsigned long long>(e.a),static_cast<unsigned long long>(e.b));
        status(line);
    }
};
