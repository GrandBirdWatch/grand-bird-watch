// Draw once per shoreline perch area. Nearby waders select the odds but
// are not required for a native site to be eligible.
struct Habitat {
    // Half units keep the probability exact for all supported pool sizes.
    static constexpr U rates[]={1,2,3,4,6,8,10,12,14};
    static constexpr U standard=4;
    static_assert(rates[standard]==6);
    static inline std::atomic<U> rateIndex{standard};
    static inline std::atomic<bool> autoScan{false};
    static bool draw(std::minstd_rand& rng,U count,U halfUnits) {
        const U total=count*2;
        return halfUnits>=total || std::uniform_int_distribution<U>(0,total-1)(rng)>=total-halfUnits;
    }
    struct Patch {V at; U seen;};
    std::vector<Patch> patches;
    U last{},rolls{},wins{},failures{};
    std::minstd_rand random{U(GetTickCount64())|1u};
    char info[80]="Waiting for perch scan";
    Entity closest{};
    float nearest=INFINITY;
    U native{},local{},checked{},created{};
    void census(U now,Entity player,V p,const LowFlight& flight,bool immediate=false) {
        if(!immediate && checked && now-checked<250) return;
        checked=now;
        const U previous=local+native;
        closest={};nearest=INFINITY;
        local=native=0;
        for(const auto& b:flight.birds) {
            if((b.own && !b.wild) || !isKingfisher(b.e) || ENTITY::IS_ENTITY_DEAD(b.e)) continue;
            const float d=dist(pos(b.e),p);
            if(!(d<=Respawn::radius)) continue;
            if(b.wild) ++local;
            else if(Respawn::ambient({b.e,model},player,p,flight)) ++native;
            else continue;
            if(d<nearest) {nearest=d;closest=b.e;}
        }
        std::snprintf(info,sizeof info,"Native %u | Mod %u | Rolls %u/%u | Failed %u",native,local,wins,rolls,failures);
        if(previous!=local+native || immediate) status(info);
    }
    static constexpr float spacing=28.f;
    static U pool(uint64_t species) {
        switch(species) {
        case 0x66AF9CE05E7DB99CULL: return 0x7dbe0c9d; // Great egret
        case 0xC9F1FF591AA8C2E2ULL: return 0xdd461b86; // Glossy ibis
        case 0xEC7925849ED0145CULL: return 0x3ed47e0f; // Great blue heron
        case 0x654A68ABE90DC342ULL: return 0x5bcc87af; // Tricolored heron
        case 0xB778A297C781F9F8ULL: return 0x0af2d822; // White ibis
        case 0xD5A1FD9B84AE619AULL:
        case 0xF0BB751A736358B5ULL: return 0x3bd1b6f7; // Spoonbill, wood stork
        default:return 0;
        }
    }
    static bool samePatch(V a,V b) {return std::hypot(a.x-b.x,a.y-b.y)<spacing;}
    void reset(U now) {
        patches.clear();last=now;rolls=wins=failures=created=checked=local=native=0;closest={};nearest=INFINITY;
        std::strcpy(info,"Waiting for native refill");
    }
    template<class Available,class Queue>
    void sample(U now,Entity gamePlayer,V player,const std::vector<Respawn::Bird>& birds,
                LowFlight& flight,Available available,Queue queue) {
        last=now;
        std::erase_if(patches,[&](const Patch& patch){return now-patch.seen>20000;});
        struct Wader {V at;U id;};
        std::vector<Wader> waders;
        for(auto b:birds) {
            if(b.species==model) flight.remember(b.e,false);
            else if(const U id=pool(b.species);id && exists(b.e)) waders.push_back({pos(b.e),id});
        }
        const U previous=rolls;
        const U rate=rates[rateIndex.load()];
        const auto sites=shore::nearby(player,Respawn::radius);
        for(bool high:{true,false}) for(auto choice:sites) {
            const auto* point=choice.point;
            const V at=point->at;
            if(point->high!=high || !point->waterCount) continue;
            auto patch=std::find_if(patches.begin(),patches.end(),[&](const Patch& s){return samePatch(at,s.at);});
            if(patch!=patches.end()) {patch->seen=now;continue;}
            if(!available(*point)) continue;
            const auto occupied=[&](const LowFlight::Bird& other){
                return (!other.own || other.wild) && isKingfisher(other.e) &&
                       !ENTITY::IS_ENTITY_DEAD(other.e) && samePatch(at,pos(other.e));
            };
            if(std::any_of(flight.birds.begin(),flight.birds.end(),occupied)) continue;
            // Use the mixed wetland set for a shoreline without a live flock.
            U id=0x3bd1b6f7;
            float nearest=35.f;
            for(auto w:waders) {
                const float d=std::hypot(w.at.x-at.x,w.at.y-at.y);
                if(d<=nearest) {nearest=d;id=w.id;}
            }
            const U count=HeronPools::count(id);
            if(count<2 || count>7 || !HeronPools::named(id,count-1)) continue;
            patches.push_back({at,now});
            ++rolls;
            if(!draw(random,count,rate)) continue;
            ++wins;
            queue(*point);
        }
        census(now,gamePlayer,player,flight,previous!=rolls);
    }
};
