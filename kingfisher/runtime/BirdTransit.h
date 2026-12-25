// Included inside Controller. Each resident owns its path, probes and streaming
// references. Never freeze a ped, disable its collisions or clear native tasks.
struct BirdTransit {
    bool active{},landed{},released{};
private:
    static constexpr U steps=32;
    static constexpr float tau=6.283185307f;
    Entity owner{};
    U speciesId{},seedValue{},requested{},lastTick{},elapsed{},duration{},changed{};
    bool hunting{},airborne{},gliding{};
    float firstYaw{},lastYaw{},heading{},departure{},arrival{};
    V path[steps+1]{};
    float length[steps+1]{};
    Motion playing{};
    int probes[4]{};
    U next{},pending{},polls{},looked{};

    static float ease(float t) {
        t=std::clamp(t,0.f,1.f);
        return t*t*(3.f-2.f*t);
    }
    static V mix(V a,V b,float t) {
        return {a.x+t*(b.x-a.x),a.y+t*(b.y-a.y),a.z+t*(b.z-a.z)};
    }
    static float angle(V a,V b) {return std::atan2(a.x-b.x,b.y-a.y);}
    static float elevation(V a,V b) {
        return std::atan2(b.z-a.z,std::hypot(b.x-a.x,b.y-a.y));
    }

    void route(float span) {
        const V a=path[0],b=path[steps];
        const float side=(seedValue&1)?-1.f:1.f;
        const float radius=4.2f+.18f*((seedValue>>1)%9);
        V direction{-std::sin(firstYaw),std::cos(firstYaw),0};
        // On a longer relocation put the fast part of the loop along the
        // displacement. Adding the drift opposite it would create a cusp.
        if(!hunting || span>5.f) {
            const float k=(hunting?-1.f:1.f)/span;
            direction={(b.x-a.x)*k,(b.y-a.y)*k,0};
        }
        for(U i=1;i<steps;++i) {
            const float t=float(i)/steps;
            const Site base{mix(a,b,hunting?ease(t):t),direction};
            if(hunting) {
                // Low oval with a quick dip and a pull-up through the turn.
                const float phase=t*tau;
                const float dip=ease((t-.30f)/.16f)*(1-ease((t-.46f)/.13f));
                const float lift=1.62f*ease(t/.19f)*ease((1-t)/.22f)-.86f*dip;
                path[i]=base.point(side*.82f*radius*(1-std::cos(phase)),radius*std::sin(phase),lift);
            } else {
                const float arc=4.f*t*(1.f-t);
                path[i]=base.point(side*std::min(span*.18f,2.5f)*arc,0,
                    std::clamp(span*.16f,.62f,2.6f)*arc);
            }
        }
        // Pick the direction of both turns just once. Recomputing the
        // shortest turn while banking can flip sides at the +/- pi seam.
        departure=std::remainder(firstYaw-angle(a,path[1]),tau);
        arrival=std::remainder(lastYaw-angle(path[steps-1],b),tau);
    }
    // LowFlight::level uses the higher of the terrain and the water surface.
    // Keep the two validated perch origins exact, including tree perches.
    bool terrain(U i) {
        V& p=path[i];
        float floor{};
        if(!valid(p) || !LowFlight::level(p,floor)) return false;
        if(i==0 || i==steps)
            return p.z>=floor-.02f && (speciesId==1 || shore::dry(p));
        const float clearance=std::min(.65f,.19f*std::min(i,steps-i));
        if(floor+clearance>p.z+1.2f) return false;
        p.z=std::max(p.z,floor+clearance);
        return valid(p);
    }
    bool sweep(U i) {
        const float radius=(i==1 || i==steps)?.045f:
            std::min(.13f*species[speciesId].scale,.18f*std::min(i-1,steps-i));
        const int handle=invoke<int>(N::SHAPETEST::START_SHAPE_TEST_SWEPT_SPHERE,
            path[i-1],path[i],radius,511,owner,7);
        if(!handle) return false;
        probes[pending++]=handle;
        return true;
    }
    // -1 means blocked or unavailable, 0 pending, 1 clear. Reject canopy
    // hits as well as wood. Never wait for another script tick inside a poll.
    int check() {
        bool waiting=false;
        for(U i=0;i<pending;++i) if(probes[i]) {
            alignas(16) int hit[4]{};
            alignas(16) V at{},normal{};
            alignas(16) U material[4]{};
            alignas(16) Entity object{};
            const U result=invoke<U>(N::SHAPETEST::GET_SHAPE_TEST_RESULT_INCLUDING_MATERIAL,
                probes[i],hit,&at,&normal,material,&object);
            if(result==1) {waiting=true;continue;}
            probes[i]=0;
            if(result!=2 || hit[0]) return -1;
        }
        if(waiting) return ++polls<7?0:-1;
        polls=pending=0;
        return 1;
    }
    bool animate(Entity e,U now) {
        // The stock flap contains ten 8-frame beats. Slow the extended
        // downstroke for short glides, then resume full beats on the climb.
        const U left=duration-elapsed;
        const U cycle=(elapsed+seedValue%170)%1110;
        const bool glide=hunting && elapsed>=550 && left>530 && cycle>=650;
        clips::Pose pose{assets[1],glide?.02f:1.25f,true,glide?.024f:0.f};
        if(elapsed<300) pose={assets[0],2.f};
        else if(left<=430) pose={assets[2],2.f,false,1.f-860.f/assets[2].ms};
        if(clips::same(playing,pose.m) && glide==gliding)
            return now-changed<230 || ENTITY::IS_ENTITY_PLAYING_ANIM(e,playing.dict,playing.clip,1);
        if(!clips::start(e,pose,int(flightLimit),!pose.loop)) return false;
        playing=pose.m;gliding=glide;changed=now;
        return true;
    }
    bool cancel(Entity e) {stop(e);return false;}
public:
    static constexpr Motion assets[]={clips::Takeoff[0],clips::Flap[0],clips::Landing[0]};
    Motion current() const {return playing;}
    bool begin(Entity e,U kind,V from,V to,float yaw,float endYaw,U now,U seed,bool hunt) {
        if(active) return false;
        *this={};
        const float span=std::hypot(to.x-from.x,to.y-from.y);
        if(!kind || kind>=speciesCount || !valid(from) || !valid(to) ||
           !std::isfinite(yaw) || !std::isfinite(endYaw) || !matchesBird(e,kind) ||
           (hunt?(kind!=3 || span>22.f):(span<.6f || span>50.f)) || std::abs(to.z-from.z)>10.f)
            return false;
        owner=e;speciesId=kind;firstYaw=heading=yaw;lastYaw=endYaw;
        path[0]=from;path[steps]=to;seedValue=seed;hunting=hunt;
        route(span);
        requested=now;active=true;
        for(auto m:assets) invoke<void>(Stream::REQUEST_ANIM_DICT,m.dict);
        return true;
    }
    void stop(Entity e) {
        if(!active) return;
        if(airborne && e==owner && matchesBird(e,speciesId) && !ENTITY::IS_ENTITY_DEAD(e)
           && !ENTITY::IS_ENTITY_ATTACHED(e)) {
            if(ENTITY::IS_ENTITY_PLAYING_ANIM(e,playing.dict,playing.clip,1))
                invoke<void>(N::TASK::STOP_ANIM_TASK,e,playing.dict,playing.clip,.08f);
            if(!landed && !invoke<bool>(N::PED::IS_PED_RAGDOLL,e))
                ENTITY::SET_ENTITY_ROTATION(e,{0,0,heading},2,false);
        }
        for(auto m:assets) invoke<void>(Stream::REMOVE_ANIM_DICT,m.dict);
        released=airborne && !landed;
        active=false;
    }
    bool tick(Entity e,U now) {
        if(!active) return false;
        if(e!=owner || !matchesBird(e,speciesId) || ENTITY::IS_ENTITY_DEAD(e) ||
           ENTITY::IS_ENTITY_ATTACHED(e) || invoke<bool>(N::PED::IS_PED_RAGDOLL,e) ||
           invoke<bool>(N::PED::IS_PED_FLEEING,e)) {
            stop(e);released=true;return false;
        }
        const int state=check();
        if(state<0) return cancel(e);
        if(!airborne) {
            if(now-requested>4000) return cancel(e);
            if(!state) return true;
            if(next<=steps) {
                if(!next && !terrain(next++)) return cancel(e);
                while(next<=steps && pending<std::size(probes)) {
                    if(!terrain(next) || !sweep(next)) return cancel(e);
                    length[next]=length[next-1]+dist(path[next-1],path[next]);
                    ++next;
                }
                return true;
            }
            for(auto m:assets) if(!clips::ready(m)) return true;
            if(!invoke<bool>(N::PED::IS_PED_READY_TO_RENDER,e)) return true;
            duration=U(1000.f*std::clamp(length[steps]/(hunting?7.f:8.5f)+.52f,1.18f,9.f));
            lastTick=now;
            if(!animate(e,now)) return cancel(e);
            airborne=true;
        }
        // A stalled frame must not skip all the way to an unobserved perch.
        if(now-lastTick>1200 || now-requested>16000) return cancel(e);
        elapsed=std::min(duration,elapsed+std::min(now-lastTick,90u));
        lastTick=now;
        const float t=float(elapsed)/duration;
        const float distance=length[steps]*(.5f*t+.5f*ease(t));
        U i=1;
        while(i<steps && distance>length[i]) ++i;
        // Refresh upcoming segments for moving obstacles, using the same
        // swept geometry used before takeoff, without a probe on every frame.
        if(state && i!=looked) {
            looked=i;
            for(U j=i;j<=std::min(i+2,steps);++j) if(!sweep(j)) return cancel(e);
        }
        if(!animate(e,now)) return cancel(e);
        const float f=(distance-length[i-1])/std::max(.0001f,length[i]-length[i-1]);
        const V a=path[i-1],b=path[i];
        const V prev=path[i>1?i-2:0],ahead=path[std::min(i+1,steps)];
        const float before=angle(prev,b),bend=std::remainder(angle(a,ahead)-before,tau);
        const float launch=ease(elapsed/360.f),brake=ease((duration-elapsed)/460.f);
        const float fade=launch*brake;
        heading=before+f*bend+departure*(1-launch)+arrival*(1-brake);
        const float pitch=std::clamp((1-f)*elevation(prev,b)+f*elevation(a,ahead),-.4f,.48f);
        const float roll=std::clamp(-bend*1.45f,-.30f,.30f);
        landed=elapsed==duration;
        ENTITY::SET_ENTITY_COORDS_NO_OFFSET(e,landed?path[steps]:mix(a,b,f),true,true,false,0.f);
        invoke<void>(Ent::SET_ENTITY_VELOCITY,e,V{});
        ENTITY::SET_ENTITY_ROTATION(e,{fade*pitch,fade*roll,landed?lastYaw:heading},2,false);
        if(landed) {stop(e);return false;}
        return true;
    }
};
