// Inside Controller. A single independent object request may outlive the clip.
// Keep polling it even if the test bird was removed or a menu action superseded it.
PendingProp<earthworm> wormJob{};
Entity worm{},wormOwner{};
U wormSince{};
bool wormShown{};
struct BillContact {
    V grip{},jaw{},gape{};
    const char* method="baked";
    static V mix(V a,V b,float t) {
        return {a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t,a.z+(b.z-a.z)*t};
    }
    static V delta(V a,V b) {return {a.x-b.x,a.y-b.y,a.z-b.z};}
    static V plus(V a,V b) {return {a.x+b.x,a.y+b.y,a.z+b.z};}
    // Frame table and live pose use the same inner vertex of the robin
    // upper bill. A missing auxiliary jaw still allows head translation.
    static BillContact measure(Entity e,const Site& origin,float frame) {
        constexpr float scale=species[2].scale;
        static_assert(std::size(pullGrip[0])==12);
        frame=std::clamp(frame,0.f,float(std::size(pullGrip)-1));
        const U i=std::min(U(frame),U(std::size(pullGrip)-2));
        auto sample=[&](U j) {return scale*std::lerp(pullGrip[i][j],pullGrip[i+1][j],frame-i);};
        auto point=[&](U j) {return origin.point(sample(j),sample(j+1),sample(j+2));};
        const V gap=delta(point(9),origin.base);
        BillContact result{point(0),point(3),gap};
        auto joint=[&](U name,V& p) {
            const int id=ENTITY::GET_ENTITY_BONE_INDEX_BY_NAME(e,int(name));
            if(id<=0 || id>=126) return false;
            p=invoke<V>(Ent::GET_WORLD_POSITION_OF_ENTITY_BONE,e,id);
            return valid(p) && dist(p,origin.base)<.27f;
        };
        V h,j,n;
        if(!joint(0x34c53e77,h) || dist(h,origin.base)<.008f) return result;
        const V correction=delta(h,point(6));
        result={plus(result.grip,correction),plus(result.jaw,correction),gap,"head"};
        if(!joint(0xbf347eb6,j) || !joint(0x43809ad9,n)) return result;
        const float s=dist(h,n)/.01806931f;
        if(s<.85f || s>1.8f || std::abs(dist(h,j)/s-.01160484f)>.0012f) return result;
        const V a=delta(j,h),b=delta(n,h);
        auto component=[&](float v,float w,float cross) {
            return wormBasis[0]*v + wormBasis[1]*w + wormBasis[2]*cross/s;
        };
        const V grip=plus(h,{component(a.x,b.x,a.y*b.z-a.z*b.y),
                             component(a.y,b.y,a.z*b.x-a.x*b.z),
                             component(a.z,b.z,a.x*b.y-a.y*b.x)});
        if(std::abs(dist(h,grip)/s-.03496835f)>.0018f ||
           std::abs(dist(j,grip)/s-.02607956f)>.0018f) return result;
        return {grip,j,gap,"bill"};
    }
};
void wormTick(U now,bool active) {
    Entity owner{};
    V base{};
    float heading{};
    U since{};
    if(active && preview.clip.dict==wormPull.dict && preview.state==Preview::Playing) {
        owner=previewEntity;since=preview.since;base=preview.at;
        heading=preview.heading+previewMenu::angles[previewMenu::angle.load()];
    } else if(active) {
        for(auto& b:flock) if(b.anchored && b.started && b.motion.dict==wormPull.dict) {
            owner=b.e;since=b.since;base=b.at;heading=b.yaw;break;
        }
    }
    if(wormJob.waiting) {
        const auto e=wormJob.poll(now);
        if(e.valid()) {
            if(owner!=wormOwner || since!=wormSince || !owner.valid()) discard(e,earthworm);
            else {
                worm=e;
                ENTITY::SET_ENTITY_COLLISION(e,false,true,false);
                ENTITY::SET_ENTITY_VISIBLE(e,false);
            }
        }
    }
    float phase=0.f;
    if(owner.valid()) {
        const float clock=invoke<float>(Ent::GET_ENTITY_ANIM_CURRENT_TIME,owner,wormPull.dict,wormPull.clip);
        phase=clock>0.f && clock<=1.f?clock*(std::size(pullGrip)-1):(now-since)*.06f;
    }
    if(worm.valid() && (owner!=wormOwner || since!=wormSince || !owner.valid() || phase>=swallowFrame)) {
        discard(worm,earthworm);worm={};wormShown=false;
    }
    if(!owner.valid() || phase>=swallowFrame) return;
    static_assert(gripFrame<freeFrame && freeFrame<swallowFrame && swallowFrame<std::size(pullGrip));
    const Site origin{base,{-std::sin(heading),std::cos(heading),0}};
    const float scale=species[2].scale;
    const auto& soil=pullGrip[gripFrame];
    if(!wormJob.waiting && (owner!=wormOwner || since!=wormSince)) {
        wormOwner=owner;wormSince=since;
        wormJob.request(origin.point(soil[0]*scale,soil[1]*scale,soil[2]*scale-.04f),now);
    }
    if(!worm.valid() || !bait(worm,earthworm) || ENTITY::IS_ENTITY_ATTACHED(worm)) return;
    if(phase<gripFrame) return;
    const float emerge=ease((phase-gripFrame)/(freeFrame-gripFrame));
    const float swallow=ease((phase-(swallowFrame-16))/16.f);
    const auto bill=BillContact::measure(owner,origin,phase);
    // During the upward head flick the top moves into the gape. The loose
    // end swings forward and disappears as the mandibles close.
    const float flip=ease((phase-100.f)/9.f);
    const V lip=BillContact::mix(bill.grip,BillContact::plus(bill.grip,bill.gape),.4f*flip);
    V grip=BillContact::mix(lip,bill.jaw,.70f*swallow);
    grip.z+=.0035f*scale*ease((phase-111.f)/4.f);
    const V axis=BillContact::delta(bill.grip,bill.jaw);
    const float up=std::atan2(axis.z,std::hypot(axis.x,axis.y));
    const float swing=std::lerp(.14f*std::sin(phase*.33f),1.57079633f+up-.25f,flip);
    ENTITY::SET_ENTITY_COORDS_NO_OFFSET(worm,grip,true,true,false,0.f);
    ENTITY::SET_ENTITY_ROTATION(worm,{swing,.18f*std::sin(phase*.23f)*(1.f-flip),heading},2,false);
    invoke<void>(N::OBJECT::_SET_OBJECT_SCALE,worm,scale*std::max(.01f,(.05f+.95f*emerge)*(1.f-swallow)));
    if(!wormShown) {
        ENTITY::SET_ENTITY_VISIBLE(worm,true);
        invoke<void>(vise_menu::natives::hash::SET_ENTITY_VISIBLE_REAL,worm,true,true);
        invoke<void>(Ent::SET_ENTITY_ALPHA,worm,255,false);
        wormShown=true;
        char text[120];
        std::snprintf(text,sizeof text,"Blackbird gripping earthworm / %s / frame %.1f",bill.method,phase);
        motionStatus(text,2,wormPull);
    }
}
