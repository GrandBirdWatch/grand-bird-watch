// One nearby snapshot, then let the engine repopulate the vacated slots.
// No injected peds, pool overrides, area clears or model selection here.
struct Respawn {
    static constexpr float radius=120.f;
    struct Bird { Entity e; uint64_t species; };
    std::vector<Bird> before,observed,seen;
    U started{},phase{},removed{},arrivals{},kings{},pending{};
    bool stopped{};
    V center{};
    char info[88]="Idle";
    bool busy() const {return phase!=0 || pending!=0;}
    static bool contains(const std::vector<Bird>& birds,Entity e) {
        return std::any_of(birds.begin(),birds.end(),[&](const Bird& b){return b.e==e;});
    }
    static bool ambient(Bird b,Entity player,V p,const LowFlight& flight) {
        const Entity e=b.e;
        if((b.species!=model && speciesModel(b.species)) || e==previewEntity || e==player || flight.owns(e) || !exists(e) || !b.species ||
           invoke<uint64_t>(Ent::GET_ENTITY_MODEL,e)!=b.species ||
           !invoke<bool>(Ent::IS_ENTITY_A_PED,e) || PED::IS_PED_A_PLAYER(e) ||
           ENTITY::IS_ENTITY_DEAD(e) || ENTITY::IS_ENTITY_ATTACHED(e) ||
           invoke<bool>(Ent::IS_ENTITY_A_MISSION_ENTITY,e)) return false;
        const U type=invoke<U>(Ent::GET_ENTITY_POPULATION_TYPE,e);
        if(type<1 || type>6 || !(dist(pos(e),p)<=radius)) return false;
        const std::string_view name=vise_menu::ped_catalog::lookup_ped_catalog_name(b.species);
        return b.species==model || name.starts_with("crb_") ||
               (name.empty() && invoke<bool>(Ent::_GET_IS_BIRD,e));
    }
    static std::vector<Bird> scan(Entity player,V p,const LowFlight& flight) {
        vise_menu::natives::Invoker inv;
        inv.bind(game::host);
        const auto list=vise_menu::scarlett::find_nearby_peds(inv,{player.a,player.b},
            {p.x,p.y,p.z},radius,SIZE_MAX);
        std::vector<Bird> birds;
        for(const auto& item:list) {
            Bird b{{item.handle.lo,item.handle.hi},item.model_hash64};
            if(!contains(birds,b.e) && ambient(b,player,p,flight)) birds.push_back(b);
        }
        return birds;
    }
    void record(Bird bird) {
        if(contains(before,bird.e) || contains(seen,bird.e)) return;
        seen.push_back(bird);
        ++arrivals;
        if(bird.species==model) ++kings;
    }
    void report() {
        const char* stage=stopped?"Stopped":phase==1?"Clearing":busy()?"Refilling":"Done";
        std::snprintf(info,sizeof info,"%u KF / %s",kings,stage);
        char line[128];
        std::snprintf(line,sizeof line,"nearby bird refresh: %s | %u/%zu removed | %u new | %u pending",
                      info,removed,before.size(),arrivals,pending);
        status(line);
    }
    void complete(Entity e) {
        --pending;
        if(e.valid()) record({e,model});
        report();
    }
    void begin(U now,Entity player,V p,LowFlight& flight) {
        observed.clear();seen.clear();center=p;started=now;phase=1;
        stopped=false;removed=arrivals=kings=pending=0;
        before=scan(player,center,flight);
        for(const auto& tracked:flight.birds) {
            if(!tracked.wild || !isKingfisher(tracked.e) || ENTITY::IS_ENTITY_ATTACHED(tracked.e) ||
               dist(pos(tracked.e),center)>radius || PED::IS_PED_A_PLAYER(tracked.e)) continue;
            before.push_back({tracked.e,model});
        }
        for(auto b:before) {
            // Match the VISE ped cleanup sequence. Never claim another script's ped.
            const bool mod=b.species==model && flight.wild(b.e) && isKingfisher(b.e);
            if(!mod && !ambient(b,player,center,flight)) continue;
            if(mod && invoke<bool>(Ent::IS_ENTITY_A_MISSION_ENTITY,b.e) &&
               !invoke<bool>(Ent::DOES_ENTITY_BELONG_TO_THIS_SCRIPT,b.e)) continue;
            invoke<void>(Ent::SET_ENTITY_AS_MISSION_ENTITY,b.e,true,false);
            alignas(16) Entity handle=b.e;
            invoke<void>(N::PED::DELETE_PED,&handle);
            if(exists(b.e) && invoke<uint64_t>(Ent::GET_ENTITY_MODEL,b.e)==b.species) {
                const bool ours=invoke<bool>(Ent::DOES_ENTITY_BELONG_TO_THIS_SCRIPT,b.e);
                if(!ours && !ambient(b,player,center,flight)) continue;
                invoke<void>(Ent::_DELETE_ENTITY_DEFERRED,b.e);
                if(ours && exists(b.e) && invoke<bool>(Ent::DOES_ENTITY_BELONG_TO_THIS_SCRIPT,b.e)) {
                    handle=b.e;
                    invoke<void>(Ent::SET_PED_AS_NO_LONGER_NEEDED,&handle);
                }
            }
        }
        flight.natural={};
        report();
    }
    void update(U now,Entity player,bool active,LowFlight& flight) {
        if(!phase) return;
        const U age=now-started;
        if(!active || !(dist(pos(player),center)<=radius)) {
            phase=0;stopped=true;observed.clear();report();return;
        }
        constexpr U checkpoints[]={300,1800,4500,8000};
        if(age<checkpoints[phase-1]) return;
        removed=0;
        for(auto b:before)
            if(!exists(b.e) || invoke<uint64_t>(Ent::GET_ENTITY_MODEL,b.e)!=b.species) ++removed;
        if(phase==1 || phase==3) invoke<void>(N::PED::POPULATE_NOW);
        if(phase>1) {
            observed=scan(player,center,flight);
            for(auto b:observed) {
                if(b.species==model) flight.remember(b.e,false);
                record(b);
            }
        }
        flight.natural={};
        phase=phase==std::size(checkpoints)?0:phase+1;
    }
};
