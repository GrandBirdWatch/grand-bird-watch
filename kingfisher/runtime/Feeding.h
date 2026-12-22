#pragma once

// A catch keeps the same percentage even if the perch search is restarted.
static float drawFishRatio(std::minstd_rand& rng) {
    return std::uniform_int_distribution<int>(50,110)(rng)/100.f;
}

// The tiger shark is one rigid object. Rotate it about the bite so
// the tail can kick without displacing the point held between the jaws.
struct FishKick {
    float sweep{},lift{};
    static FishKick burst(float ms,float duration,float strength,float ratio) {
        if(ms<=0 || ms>=duration) return {};
        const float u=ms/duration;
        const float envelope=strength*ease(ms/46.f)*ease((duration-ms)/105.f)*(1-.38f*u);
        // Speed falls within each burst. The upward flick trails the sweep.
        const float phase=.0062831853f*ms*(6.9f-1.35f*u)*(1.f+.32f*(1.f-ratio));
        return {.56f*envelope*std::sin(phase),.42f*envelope*std::sin(phase-1.1f)};
    }
    static FishKick flight(U age,float ratio=1.f) {
        const float t=float(age);
        if(age<750) return burst(t,620,1.f,ratio);
        const float cycle=std::fmod(t-750,1120.f);
        return cycle<590 ? burst(cycle,505,.85f,ratio) : burst(cycle-640,310,.61f,ratio);
    }
    static FishKick perched(const MealTiming& timing,U elapsed,float ratio=1.f) {
        U hit=MealTiming::timeAt(hits[0]);
        if(elapsed<hit) return burst(float(elapsed)-230,470,.91f,ratio);
        for(unsigned i=0;i<std::size(hits)-1;++i) {
            const U next=hit+timing.interval(i);
            if(elapsed<next) {
                const float t=float(elapsed-hit);
                // Let the passive recoil finish before the next attempt.
                if(i==0) return t<1100 ? burst(t-390,565,.76f,ratio) : burst(t-1320,425,.54f,ratio);
                if(i==1) return t<1100 ? burst(t-485,409,.45f,ratio) : burst(t-1570,284,.27f,ratio);
                return burst(t-540,260,.19f,ratio);
            }
            hit=next;
        }
        return {};
    }
};

// Times are relative to contact, independent of both the native idle loop
// and the random delay inserted between two hits.
struct Feeding {
    float tilt{},roll{},side{};
    float sweep{},tailLift{},turn{},advance{};
    float ratio=1.f;
    float contactWeight{};
    bool consumed{};
    // Fish origin is under the dorsal fin. Grip the narrower section just
    // aft of it and keep the same material point in the jaws as it turns.
    static constexpr float bite=.0065f,nose=.032003f+bite,tail=.041413f-bite;
    static constexpr float depth=.044f,travel=tail+.042f;
    static constexpr float gripY=.054298f,gripZ=.013810f;
    // Solve the rotation about the planted feet in ZXY order. Live level
    // measurements include the head turn in the sparrow's idle clip.
    float contactPitch(float feet,V localGrip) const {
        const float height=(feet+localGrip.z)*std::cos(roll)-localGrip.x*std::sin(roll);
        const float reach=meal[LAND].y-6.f+localGrip.y;
        const float z=nose*ratio*std::sin(tailLift);
        return std::asin(std::clamp(z/std::hypot(height,reach),-1.f,1.f))-std::atan2(height,reach);
    }
    // Residual changes in the live head pose rotate the fish around its
    // bite, never translate the fish away from the bill.
    void meetPerch(float gripAboveFeet) {
        if(contactWeight<=0) return;
        const float target=std::asin(std::clamp(gripAboveFeet/(nose*ratio),-.95f,.95f));
        tailLift+=contactWeight*(target-tailLift);
    }
    static float swallowClock(float ms,float ratio) {
        // Hold AFTER settling a movement. Keep the snap itself fast. All
        // fish sizes retain the same three real-time pauses.
        const float pace=1+.48f*(ratio-1);
        for(auto [at,pause]:{std::pair{810.f,float(MealTiming::turnHold)},
                             {1110.f,float(MealTiming::firstHold)},
                             {1330.f,float(MealTiming::secondHold)}}) {
            const float start=400+(at-400)*pace;
            if(ms<start) break;
            if(ms<=start+pause) return at;
            ms-=pause;
        }
        return 400+(ms-400)/pace;
    }

    static Feeding sample(const MealTiming& timing,U elapsed,float ratio=1.f,float feet=meal[LAND].z) {
        Feeding p{};
        p.ratio=ratio;
        const auto kick=FishKick::perched(timing,elapsed,ratio);
        p.sweep=kick.sweep;
        p.tailLift=kick.lift;
        U hit=MealTiming::timeAt(hits[0]);
        constexpr float strength[]{.96f,1.f,1.04f,1.08f};
        constexpr float drop[]{80,76,82,96},hold[]{92,64,76,116};
        for(unsigned i=0;i<std::size(hits);++i) {
            if(i) hit+=timing.interval(i-1);
            const float t=float(elapsed)-float(hit);
            if(t < -570 || t > 380) continue;
            auto ramp=[t](float a,float b){return ease((t-a)/(b-a));};
            // The shoulders turn first. The bill stays high while the bird
            // uncoils, accelerates late, then stops against the perch.
            const float sign=i==3?-1.f:1.f;
            const float adjust=ramp(-570,-493)-ramp(-493,-398);
            const float wind=ramp(-190,-drop[i]-14);
            const float u=std::clamp(1+t/drop[i],0.f,1.f);
            // Unlike smoothstep this retains velocity right up to impact.
            const float snap=u*u*(1.6f-.6f*u);
            const float lift=.36f*ramp(hold[i],hold[i]+44)+.64f*ramp(hold[i]+98,hold[i]+238);
            const float recoil=ramp(4,27)-ramp(27,58);
            const float up=wind-snap,down=snap-lift;
            const float unwind=ramp(-drop[i]-18,8);
            p.side=sign*(.11f*adjust+strength[i]*(.96f*(unwind-lift)
                   -.91f*(ramp(-242,-drop[i]-28)-unwind)+.08f*recoil));
            p.roll=sign*strength[i]*(.266f*down-.205f*up+.018f*recoil);
            // Passive tail overshoot precedes the slower two-stage rise.
            const float lag=snap-ramp(-drop[i]+46,35);
            const float flick=ramp(0,37)-ramp(37,104);
            p.sweep+=sign*(.16f*adjust-.82f*lag+.49f*flick);
            p.tailLift+=.17f*adjust-.39f*up+.19f*down+.09f*recoil-.12f*flick;
            p.contactWeight=ramp(-28,0)-ramp(50,hold[i]);
            const float contact=p.contactPitch(feet,{0,gripY,gripZ});
            p.tilt=.13f*adjust+.755f*strength[i]*up+contact*down
                  +.034f*(ramp(50,hold[i])-ramp(hold[i],hold[i]+44));
            return p;
        }
        const float sinceHit=float(elapsed)-float(hit);
        if(sinceHit<400) return p;
        const float t=swallowClock(sinceHit,ratio);
        p.consumed=t>=1500;
        auto ramp=[t](float a,float b){return ease((t-a)/(b-a));};
        auto pulse=[&](float a,float b,float c){return ramp(a,b)-ramp(b,c);};
        // Two short changes of grip separated by a pause. Align the nose
        // before lifting the bill. Each gulp advances only on the upstroke.
        const float pick=pulse(410,482,568),catchFish=pulse(636,709,810);
        p.turn=.42f*ramp(449,536)+.58f*ramp(674,781);
        p.tailLift=-.32f*pick+.21f*catchFish;
        p.side=-.17f*pick+.13f*catchFish;
        p.tilt=.15f*pick+.23f*catchFish-.08f*pulse(795,866,950)
              +.57f*(ramp(866,1000)-ramp(1555,1910))
              +.20f*pulse(945,1010,1110)+.24f*pulse(1145,1220,1330)
              +.18f*pulse(1360,1438,1530);
        p.advance=.005f*ramp(730,795)+.021f*ramp(935,1030)
                 +.030f*ramp(1160,1240)+.034f*ramp(1370,1470);
        // The tail starts at a different distance but the throat stays put.
        p.advance*=(travel+(ratio-1)*tail)/.090f;
        return p;
    }

    struct Prey {V origin,rotation;float scale;};
    static V tailAxis(V r) {
        const float x=std::cos(r.y),y=std::sin(r.x)*std::sin(r.y);
        return {x*std::cos(r.z)-y*std::sin(r.z),x*std::sin(r.z)+y*std::cos(r.z),
                -std::cos(r.x)*std::sin(r.y)};
    }
    Prey prey(V grip,V outward,float size,float bank=0.f) const {
        // Local +X points to the tail. Build a horizontal cross-bill axis
        // from the live bones, then turn it into the bill's 3-D direction.
        const float bearing=std::atan2(outward.y,outward.x);
        const float az=bearing+(1-turn)*(1.57079633f+sweep);
        const float el=(1-turn)*(tailLift+bank)+turn*std::atan2(outward.z,std::hypot(outward.x,outward.y));
        const V axis{std::cos(az)*std::cos(el),std::sin(az)*std::cos(el),std::sin(el)};
        // Once the nose reaches the gape the rigid prop cannot bend into
        // the throat. Shorten it from the hidden end while keeping the tail
        // on its original trajectory, never driving the nose past the skull.
        const float visible=tail*ratio-advance;
        const float factor=std::clamp((visible+depth)/(nose+tail),.025f,ratio);
        const float offset=(visible-(tail+bite)*factor)*size;
        return {{grip.x+axis.x*offset,grip.y+axis.y*offset,grip.z+axis.z*offset},
                {0,-el,az},size*factor};
    }
};
