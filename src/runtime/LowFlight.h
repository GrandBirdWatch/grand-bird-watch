// Script thread only. Keep tracking birds during hunt cooldown and after landing.
struct LowFlight {
    struct Bird {Entity e;bool own;U steer{},downSince{},retry{},stillSince{},wetSince{};V previous{};bool wild{};
        V water{}; U born{},returnAt{},perchTry{};bool called{},forager{};
        const shore::Point* home{};V facing{};U pose{},cursor{};Motion idle=rest;bool dying{};
#ifdef GBW_TEQUILA_NATIVE
        uint64_t arrived{};
#endif
    };
    bool restRequested{},deathRequested{};
    std::list<Bird> birds;
    Entity grounded{},perched{};
    V contact{},perchFacing{};
    U last{};
    struct Natural {
        bool scanned{},readable{},unknown{};
        unsigned count{};
        float nearest=INFINITY;
    } natural;
    bool owns(Entity e) const {
        for(auto& b:birds) if(b.e==e) return b.own;
        return false;
    }
    bool wild(Entity e) const {
        for(auto& b:birds) if(b.e==e) return b.wild;
        return false;
    }
    void remember(Entity e,bool own,bool wild=false) {
        if(own) natural={};
        for(auto& b:birds) if(b.e==e) {b.own|=own;b.wild|=wild;return;}
        birds.push_back({e,own});birds.back().wild=wild;
#ifdef GBW_TEQUILA_NATIVE
        birds.back().arrived=++arrivalSerial;
#endif
    }
    void park(Entity e,const shore::Point* home,V facing,U now,V water={}) {
        for(auto& b:birds) if(b.e==e) {
            b.water=water;b.born=b.perchTry=now;b.returnAt=0;
            b.home=home;b.facing=facing;b.pose=b.cursor=0;b.idle=rest;return;
        }
    }
    void settle(Entity e,V water,U now,const shore::Point* home=nullptr,V facing={},bool wild=true) {
        // A normal menu spawn can hunt, but remains owned and outside the wild census.
        remember(e,true,wild);
        for(auto& b:birds) if(b.e==e) b.forager=true;
        park(e,home,facing,now,water);
    }
    void takeoff(Entity e,V at,U now,Whistle& whistle) {
        remember(e,false);
        for(auto& b:birds) if(b.e==e) {
            b.called=whistle.caller==e || whistle.start(e,at,now,Voice::Call,b.own);
            return;
        }
    }
    // Preserve the engine's banking and obstacle avoidance. A wild bird
    // crossing the edge of its feeding area gets a return target over water.
    static bool returnToWater(Bird& b,V at,U now) {
        if(!b.wild || std::hypot(at.x-b.water.x,at.y-b.water.y)<12.f ||
           invoke<bool>(N::PED::IS_PED_FLEEING,b.e)) return false;
        if(!b.returnAt || now-b.returnAt>=950) {
            V target=b.water;
            target.z+=.5f;
            invoke<void>(N::TASK::TASK_FLY_TO_COORD,b.e,2.f,target,false,false);
            b.steer=b.returnAt=now;
        }
        return true;
    }
    Entity lookout(V player,U now) {
        Bird* best=nullptr;
        float nearest=73.f;
        for(auto& b:birds) {
            if(b.home || !b.forager || now-b.born<1400 || (b.perchTry!=b.born && now-b.perchTry<13000) ||
               !bird(b.e,true) || !invoke<bool>(Ent::IS_ENTITY_IN_AIR,b.e) ||
               ENTITY::IS_ENTITY_IN_WATER(b.e) || invoke<bool>(N::PED::IS_PED_FLEEING,b.e) ||
               invoke<bool>(N::PED::IS_PED_USING_ANY_SCENARIO,b.e)) continue;
            const float d=dist(player,pos(b.e));
            if(d<nearest) {best=&b;nearest=d;}
        }
        if(!best) return {};
        best->perchTry=now;
        return best->e;
    }
    void survey(Entity player,V p) {
        const auto previous=natural.count;
        natural={};
        natural.scanned=true;
        Entity list[64]{};
        const auto count=nearby(player,list,&natural.readable);
        for(unsigned i=0;i<count;++i) {
            const auto e=list[i];
            if(e==player || !isKingfisher(e) || std::find(list,list+i,e)!=list+i) continue;
            if(dist(pos(e),p)>120.f) continue;
            remember(e,false);
            // Count live birds even while perched, fleeing or already busy.
            // The hunt eligibility filter would omit some of these.
            if(owns(e) || ENTITY::IS_ENTITY_DEAD(e) || !invoke<bool>(Ent::IS_ENTITY_A_PED,e) ||
               PED::IS_PED_A_PLAYER(e) || invoke<bool>(Ent::IS_ENTITY_A_MISSION_ENTITY,e)) continue;
            const U type=invoke<U>(Ent::GET_ENTITY_POPULATION_TYPE,e);
            if(type==7 || type==8 || type==9) continue; // Mission, replay, tool.
            const V at=pos(e);
            if(type<1 || type>6 || !valid(at)) {natural.unknown=true;continue;}
            ++natural.count;
            natural.nearest=std::min(natural.nearest,dist(at,p));
        }
        if(natural.count && natural.count!=previous) {
            char line[112];
            std::snprintf(line,sizeof line,"natural nearby=%u nearest=%.1fm heron pools=%s",
                          natural.count,natural.nearest,heronPools.info);
            status(line);
        }
    }
    static bool level(V p,float& z) {
        if(!valid(p)) return false;
        alignas(16) V normal{};
        float water=NAN,ground=NAN;
        p.z+=.5f;
        const bool wet=invoke<bool>(N::WATER::GET_WATER_HEIGHT,p,&water) && std::isfinite(water);
        const bool dry=invoke<bool>(N::MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD,p,&ground,&normal)
            && std::isfinite(ground);
        if(!dry && !wet) return false;
        z=wet && (!dry || water>ground)?water:ground;
        return std::abs(z)<2700;
    }
    static void guide(Entity e,Site from,float fallback) {
        if(!valid(from.base) || std::hypot(from.dir.x,from.dir.y)<.9f) return;
        V to=from.point(0,7,0);
        float z{};
        to.z=(level(to,z)?z:fallback)+2.4f;
        if(valid(to)) invoke<void>(N::TASK::TASK_FLY_TO_COORD,e,2.f,to,false,false);
    }
    static V standing(const shore::Point& pt,V dir,float scale) {
        const auto& foot=meal[LAND];
        return Site{pt.at,dir}.point(foot.x*scale,(foot.y-6.f)*scale,(foot.z-.0035f)*scale);
    }
    // Keep simultaneous native-site spawns in the stock finite perch clip.
    // The main controller can take over one at a time to watch and fish.
    void rests(U now,V player,Entity busy) {
        bool need=false;
        float nearest=73.f;
        for(auto& b:birds) if(b.home) {
            const auto e=b.e;
            if(e==busy || !bird(e,b.own) || dist(b.home->at,player)>120.f ||
               invoke<bool>(N::PED::IS_PED_FLEEING,e) || ENTITY::IS_ENTITY_IN_WATER(e)) {
                b.home=nullptr;continue;
            }
            need=true;
            if(!restRequested) {
                invoke<void>(Stream::REQUEST_ANIM_DICT,rest.dict);
                invoke<void>(Stream::REQUEST_ANIM_DICT,clips::Perch[1].dict);
                restRequested=true;
            }
            const V target=standing(*b.home,b.facing,birdScale(e));
            ENTITY::SET_ENTITY_COORDS_NO_OFFSET(e,target,true,true,false,0.f);
            invoke<void>(Ent::SET_ENTITY_VELOCITY,e,V{});
            invoke<void>(Ent::SET_ENTITY_HEADING,e,std::atan2(-b.facing.x,b.facing.y));
            if((!b.pose || now-b.pose>=b.idle.ms-60) && clips::ready(rest)) {
                b.idle=clips::idle(b.cursor);
                if(clips::start(e,{b.idle},b.idle.ms)) b.pose=now;
            }
            const float d=dist(b.home->at,player);
            if(b.forager && !busy.valid() && d<nearest && d>2 && b.pose && now-b.born>500) {
                nearest=d;perched=e;contact=b.home->at;perchFacing=b.facing;
            }
        }
        if(!need && restRequested) {
            invoke<void>(Stream::REMOVE_ANIM_DICT,rest.dict);
            invoke<void>(Stream::REMOVE_ANIM_DICT,clips::Perch[1].dict);restRequested=false;
        }
    }
    // Return an owned ped to the engine exactly once. Do not run any tasks
    // on a corpse, take over a player, or detach someone else's cargo.
    static void relinquish(Entity e) {
        if(!exists(e) || !speciesModel(invoke<uint64_t>(Ent::GET_ENTITY_MODEL,e)) ||
           !invoke<bool>(Ent::IS_ENTITY_A_PED,e) || ENTITY::IS_ENTITY_ATTACHED(e) || PED::IS_PED_A_PLAYER(e)) return;
        alignas(16) Entity handle=e;
        invoke<void>(Ent::SET_PED_AS_NO_LONGER_NEEDED,&handle);
    }
    // Only animate a live dying ped. Ragdolls and corpses stay under engine control.
    void injuries() {
        const auto dying=clips::Death[0];
        if(!birds.empty() && !deathRequested) {
            invoke<void>(Stream::REQUEST_ANIM_DICT,dying.dict);deathRequested=true;
        } else if(birds.empty() && deathRequested) {
            invoke<void>(Stream::REMOVE_ANIM_DICT,dying.dict);deathRequested=false;
        }
        for(auto& b:birds) {
            if(!isKingfisher(b.e) || ENTITY::IS_ENTITY_DEAD(b.e)) continue;
            if(!invoke<bool>(N::PED::_IS_PED_DYING,b.e)) {b.dying=false;continue;}
            b.home=nullptr;
            if(b.dying || !clips::ready(dying) || invoke<bool>(N::PED::IS_PED_RAGDOLL,b.e) ||
               ENTITY::IS_ENTITY_ATTACHED(b.e) || (!b.own && invoke<bool>(Ent::IS_ENTITY_A_MISSION_ENTITY,b.e))) continue;
            b.dying=true;
            clips::start(b.e,{dying},dying.ms);
        }
    }
    void update(U now,Entity player,V p,Entity busy,Whistle& whistle) {
        grounded=perched={};
        injuries();
        rests(now,p,busy);
        if(now-last<100) return;
        last=now;
        // The 120 m survey is a manual snapshot. Only advance known birds here.
        for(auto it=birds.begin();it!=birds.end();) {
            Bird& b=*it;
            const Entity e=b.e;
            if(e==busy || b.home) {b.downSince=b.stillSince=b.wetSince=0;++it;continue;}
            if(!isKingfisher(e)) {it=birds.erase(it);continue;}
            if(ENTITY::IS_ENTITY_DEAD(e)) {
                if(b.own) relinquish(e);
                it=birds.erase(it);continue;
            }
            const float range=dist(pos(e),p);
            if(b.own && range>155.f && !ENTITY::IS_ENTITY_ATTACHED(e)) {
                relinquish(e);
                it=birds.erase(it);continue;
            }
            if(range>80 && !b.wild) {
                // Keep nearby test birds available for explicit cleanup.
                if(b.own || range<=120.f) ++it;else it=birds.erase(it);
                continue;
            }
            ++it;
            if(!bird(e,b.own)) {b.downSince=b.wetSince=0;continue;}
            const V at=pos(e);
            if(!valid(at)) continue;
            // Waterbirds may be rolled at wading sites. A kingfisher there
            // takes off immediately instead of swimming or waiting on mud.
            if(ENTITY::IS_ENTITY_IN_WATER(e)) {
                b.called=false;b.downSince=b.stillSince=0;
                if(!b.wetSince) b.wetSince=now;
                if(now-b.wetSince>=300 && (!b.steer || now-b.steer>=1300) &&
                   !invoke<bool>(N::PED::IS_PED_FLEEING,e)) {
                    const V d=forward(e);
                    invoke<void>(Ent::SET_ENTITY_VELOCITY,e,V{d.x*2.f,d.y*2.f,2.6f});
                    guide(e,{at,d},at.z);b.steer=now;
                }
                continue;
            }
            b.wetSince=0;
            if(!b.stillSince || dist(at,b.previous)>.06f) {
                b.previous=at;b.stillSince=now;
            } else if(now-b.stillSince>2100 &&
                      (!b.retry || now-b.retry>=6500) && !invoke<bool>(N::PED::IS_PED_FLEEING,e)) {
                // Only investigate sustained immobility, never the fishing hover.
                if(dist(invoke<V>(Ent::GET_ENTITY_VELOCITY,e,-1),V{})<.10f) {
                    const auto close=shore::nearby(at,.12f);
                    if(!busy.valid() && !perched.valid() && !close.empty() &&
                       dist(close.front().point->at,at)<.13f && shore::dry(close.front().point->at)) {
                        perched=e;contact=close.front().point->at;perchFacing=forward(e);
                    } else if(!busy.valid() && !perched.valid()) grounded=e;
                    else if(close.empty()) guide(e,{at,forward(e)},at.z-2.4f);
                    b.retry=now;
                }
                b.stillSince=now;
            }
            if(!invoke<bool>(Ent::IS_ENTITY_IN_AIR,e)) {
                b.called=false;
                float ground{};
                if(!level(at,ground) || at.z-ground>.30f || at.z-ground<-.12f ||
                   invoke<bool>(N::PED::IS_PED_FLEEING,e)) {b.downSince=0;continue;}
                if(!b.downSince) b.downSince=now;
                if(now-b.downSince>=850 && (!b.retry || now-b.retry>6500)) {
                    if(!busy.valid() && !grounded.valid()) grounded=e;
                    else guide(e,{at,forward(e)},ground);
                    b.retry=now;
                }
                continue;
            }
            b.downSince=0;
            if(invoke<bool>(N::PED::IS_PED_USING_ANY_SCENARIO,e)) continue;
            const bool returning=returnToWater(b,at,now);
            if(!b.called) b.called=whistle.caller==e || whistle.start(e,at,now,Voice::Call,b.own);
            float base{};
            if(!level(at,base) || at.z-base<2.65f) continue;
            const V d=forward(e);
            float ahead{};
            if(level(Site{at,d}.point(0,2,0),ahead)) base=std::max(base,ahead);
            const float height=at.z-base;
            if(height<2.65f) continue;
            // Keep native steering, banking and obstacle avoidance. Limit only
            // upward speed and gently descend if the ambient AI climbs too far.
            V velocity=invoke<V>(Ent::GET_ENTITY_VELOCITY,e,-1);
            const float cap=std::clamp((2.85f-height)*1.7f,-2.4f,.35f);
            if(valid(velocity) && velocity.z>cap) {
                velocity.z=cap;
                invoke<void>(Ent::SET_ENTITY_VELOCITY,e,velocity);
            }
            if(!returning && height>3.2f && (!b.steer || now-b.steer>1500) && !invoke<bool>(N::PED::IS_PED_FLEEING,e)) {
                guide(e,{at,d},base);b.steer=now;
            }
        }
    }
};
