// Preview uses a private ped. No game natives run in menu callbacks.
namespace previewMenu {
constexpr U count=std::size(clips::groups)-1;
static_assert(clips::groups[count].items==clips::Kingfisher);
constexpr const char* names[]={"起飞","振翅","加速飞行","起伏飞行","悬停振翅","降落","栖枝","洗澡","喝水","进食",
                              "原地休息","转身","行走","奔跑","倒地","被叼起","远景动作"};
static_assert(std::size(names)==count);
constexpr const char* fishing[]={"翠鸟俯冲入水","翠鸟衔鱼返枝","翠鸟甩鱼吞咽"};
static_assert(std::size(fishing)==std::size(clips::Kingfisher));
constexpr const char* displays[]={"翠鸟捕鱼","夜鹭伸颈捕鱼","乌鸫抬头鸣唱","夜鹰展翅"};
static_assert(std::size(displays)==speciesCount);
static std::atomic<bool> hold{};
static void VISE_CALL setMode(void*,int32_t index) {
    if(U(index)<=1 && hold.exchange(index!=0)!=(index!=0)) queueCommand(ClearPreview);
}
static std::atomic<U> angle{};
constexpr float angles[]={1.57079633f,.78539816f,0.f,-1.57079633f,3.14159265f};
static void VISE_CALL orient(void*,int32_t value) {
    if(U(value)<std::size(angles)) angle.store(U(value));
}
static std::atomic<U> group{},variant[count]{},selection{};
static void VISE_CALL choose(void*,int32_t value) {
    if(U(value)<count) group.store(U(value));
}
static void VISE_CALL number(void* slot,int32_t value) {
    auto* v=static_cast<std::atomic<U>*>(slot);
    if(U(value)<clips::groups[v-variant].count) v->store(U(value));
}
static void VISE_CALL play(void*) {
    const U g=group.load();
    selection.store((g<<16)|variant[g].load());
    queueCommand(PlayPreview);
}
template<U index> static void VISE_CALL fishStage(void*) {
    selection.store((count<<16)|index);
    queueCommand(PlayPreview);
}
}
// Prefer the running clip clock for foot contacts and the worm grip. The
// native can return zero during task handoff or while a clip is off screen.
static float clipMillis(Entity e,Motion clip,U elapsed) {
    if(elapsed>=clip.ms) return float(clip.ms);
    const float phase=invoke<float>(Ent::GET_ENTITY_ANIM_CURRENT_TIME,e,clip.dict,clip.clip);
    const float actual=phase*clip.ms;
    return phase>0 && phase<=1 && std::abs(actual-elapsed)<150.f?actual:float(elapsed);
}
// Draw once per action. All variants play before the next shuffle, with
// no immediate repeat at the boundary between two shuffles.
template<size_t N> struct TakeOrder {
    static_assert(N>=2);
    std::array<U,N> order{};
    U cursor=N,last=~0u;
    U draw(std::minstd_rand& rng) {
        if(cursor==N) {
            for(U i=0;i<N;++i) order[i]=i;
            std::shuffle(order.begin(),order.end(),rng);
            if(order.front()==last) std::swap(order[0],order[std::uniform_int_distribution<U>(1,N-1)(rng)]);
            cursor=0;
        }
        return last=order[cursor++];
    }
};
static const WalkTake* walkTake(Motion m) {
    for(const auto& w:walkTakes) if(clips::same(w.clip,m)) return &w;
    return nullptr;
}
static U songIndex(Motion m) {
    for(U i=0;i<std::size(songClips);++i) if(clips::same(songClips[i],m)) return i;
    return ~0u;
}
static float walkDistance(float elapsed,const WalkTake& w) {
    const float phase=std::clamp(elapsed*.06f,0.f,float(w.frames-1));
    const U i=std::min(U(phase),w.frames-2);
    return (w.metres[i]+(phase-i)*(w.metres[i+1]-w.metres[i]))*species[2].scale;
}
// Sample once per route, then interpolate by travelled distance, never
// elapsed time. Height stays fixed through every watch interval.
struct WalkSurface {
    static constexpr U segments=8;
    const WalkTake* take=&walkTakes[0];
    float length() const {return take->metres[take->frames-1]*species[2].scale;}
    float rise[segments+1]{};
    static V point(V base,float yaw,float distance,float dz=0) {
        return Site{base,{-std::sin(yaw),std::cos(yaw),0}}.point(0,distance,dz);
    }
    bool probe(V base,float yaw,const WalkTake& w) {
        take=&w;
        for(U i=0;i<=segments;++i) {
            V p=point(base,yaw,length()*i/segments,.30f);
            alignas(16) V normal{};
            float z=NAN;
            if(!invoke<bool>(N::MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD,p,&z,&normal) ||
               !std::isfinite(z)) return false;
            rise[i]=z+.0538f*species[2].scale-base.z;
            if(std::abs(rise[i]-(i?rise[i-1]:0.f))>(i?.023f:.035f)) return false;
        }
        return true;
    }
    V at(V base,float yaw,float elapsed) const {
        const float d=walkDistance(elapsed,*take);
        const float u=d*segments/length();
        const U i=std::min(U(u),segments-1);
        return point(base,yaw,d,rise[i]+(u-i)*(rise[i+1]-rise[i]));
    }
};
struct Preview {
    TakeOrder<std::size(walkTakes)> walks{};
    TakeOrder<std::size(songClips)> songs{};
    enum State {Empty,Queued,Loading,Starting,Playing,Held,Failed,Retiring} state{};
    U ticket{},since{},group{},variant{},poseSamples{};
    Motion clip{};
    U kind{};
    bool fixed{},still{},flatStance{};
    Motion overrideClip{};
    NightjarOutfit outfit{};
    V at{},walkOrigin{};
    float floor{},routeYaw=NAN;
    WalkSurface route{};
    void place() {
        routeYaw=NAN;
        if(fixed) return;
        const bool grounded=kind && overrideClip.dict;
        at.z=floor+(grounded?(kind==1?.0628f:.0538f)*species[kind].scale:2.f);
    }
    float heading{};
    V direction{};
    char info[96]="暂无预览";
    // Three script-thread samples on the user's own one-shot only. Relative
    // to the thorax so path motion and a one-tick placement lag cancel out.
    void samplePose(Entity e,U elapsed,float yaw) {
        if(!overrideClip.dict || still || !kind || poseSamples>=3 || elapsed>=clip.ms) return;
        const U times[]={260u,clip.ms/2,clip.ms*17/20};
        if(elapsed<times[poseSamples]) return;
        while(poseSamples<3 && elapsed>=times[poseSamples]) ++poseSamples;
        auto bone=[&](U hash,V& p) {
            const int id=ENTITY::GET_ENTITY_BONE_INDEX_BY_NAME(e,int(hash));
            if(id<=0 || id>=126) return false;
            p=invoke<V>(Ent::GET_WORLD_POSITION_OF_ENTITY_BONE,e,id);
            return valid(p) && dist(at,p)<1.f;
        };
        V chest{};
        if(!bone(0xf242374f,chest)) {
            motionStatus("Pose unavailable (Spine2)",kind,clip);
            return;
        }
        const float f=clipMillis(e,clip,elapsed)*.06f;
        const float d=dist(BirdCamera::read().view.base,at);
        char line[176];
        std::snprintf(line,sizeof line,"Pose %08X F%.1f %.1fm mm",clip.dict,f,d);
        auto trace=[&](const char* label,U hash) {
            V p;
            auto end=std::strlen(line);
            if(!bone(hash,p)) {
                std::snprintf(line+end,sizeof line-end," %s=?",label);
                return;
            }
            float x=p.x-chest.x,y=p.y-chest.y;
            std::snprintf(line+end,sizeof line-end," %s=%.0f,%.0f,%.0f",label,
                          1000*(x*std::cos(yaw)+y*std::sin(yaw)),
                          1000*(y*std::cos(yaw)-x*std::sin(yaw)),1000*(p.z-chest.z));
        };
        trace("H",0x34c53e77);trace("L",0xa49bbd43);trace("R",0xb35aba83);
        trace("T",0x2345102a);trace("LF",0x3ec3bb37);trace("RF",0xafce3373);
        status(line);
    }
    void message(const char* text) {
        const char* label=still?"固定站姿":overrideClip.dict==daySleep.dict?"夜鹰闭眼睡觉":
                          overrideClip.dict==nightCall.dict?"夜鹰张嘴鸣叫":
                          walkTake(overrideClip)?"乌鸫快走急停":
                          overrideClip.dict==wormPull.dict?"乌鸫拔出并吞下蚯蚓":
                          overrideClip.dict==heronIdle.dict?"夜鹭静立观望":
                          overrideClip.dict?previewMenu::displays[kind]:
                          group==previewMenu::count?previewMenu::fishing[variant]:previewMenu::names[group];
        if(!still && kind==2 && (walkTake(overrideClip) || songIndex(overrideClip)!=~0u))
            std::snprintf(info,sizeof info,"%s %u · %.2f 秒 · %s",label,
                          1+(walkTake(overrideClip)?walks.last:songs.last),overrideClip.ms*.001f,text);
        else if(still || overrideClip.dict || group==previewMenu::count)
            std::snprintf(info,sizeof info,"%s · %s",label,text);
        else std::snprintf(info,sizeof info,"%s %u · %s",label,variant+1,text);
        motionStatus(info,kind,clip);
    }
    static void remove(Entity e,U kind=0) {
        if(!matchesBird(e,kind) || !invoke<bool>(Ent::IS_ENTITY_A_PED,e) ||
           PED::IS_PED_A_PLAYER(e) || ENTITY::IS_ENTITY_ATTACHED(e) ||
           ENTITY::IS_ENTITY_DEAD(e) || invoke<bool>(N::PED::_IS_PED_DYING,e)) return;
        invoke<void>(N::TASK::CLEAR_PED_TASKS_IMMEDIATELY,e,false,false);
        invoke<void>(N::PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS,e,false);
        invoke<void>(N::FLOCK::_ALLOW_ANIMAL_WILD_BEHAVIOUR,e,true);
        ENTITY::SET_ENTITY_COLLISION(e,true,true,false);
        alignas(16) Entity handle=e;
        // The game can keep reporting a deleted ped as present for the
        // remainder of this frame. Never release the handle a second time.
        invoke<void>(N::PED::DELETE_PED,&handle);
    }
    void release() {
        if(clip.dict) {
            motionStatus("Preview released",kind,clip);
            invoke<void>(Stream::REMOVE_ANIM_DICT,clip.dict);
        }
        clip={};
    }
    void clear(const char* text="暂无预览") {
        ++ticket;outfit.clear();
        remove(previewEntity,kind);previewEntity={};
        release();state=Empty;fixed=still=flatStance=false;
        std::snprintf(info,sizeof info,"%s",text);
    }
    Motion selectedClip() const {
        const auto standing=flatStance?groundWalk:rest;
        return still?standing:overrideClip.dict?overrideClip:clips::groups[group].items[variant];
    }
    void load(U now) {
        invoke<void>(N::TASK::CLEAR_PED_TASKS_IMMEDIATELY,previewEntity,false,false);
        release();
        // The grounded blackbird's walk starts with both feet spread.
        clip=selectedClip();
        invoke<void>(Stream::REQUEST_ANIM_DICT,clip.dict);
        poseSamples=0;since=now;state=Loading;message("加载中");
    }
    void pin(U index,V origin,V dir,bool ground) {
        clear();
        kind=index;at=origin;direction=dir;
        fixed=still=true;overrideClip={};
        flatStance=index==2 && ground;
        state=Queued;message("正在生成");
    }
    bool request(U index,U cmd,bool inherit,std::minstd_rand& rng) {
        // Controller has retired all manual entities and async tasks.
        if(previewEntity.valid() || clip.dict || state!=Empty) return false;
        still=false;
        kind=index;
        overrideClip=index==2 && (cmd&SongPreview)?songClips[songs.draw(rng)]:
                     ((index==1 && (cmd&StrikePreview)) ||
                      (index==3 && (cmd&WingPreview)))?species[index].display:
                     index==1 && (cmd&WatchPreview)?heronIdle:
                     index==2 && (cmd&WalkPreview)?walkTakes[walks.draw(rng)].clip:
                     index==2 && (cmd&PullPreview)?wormPull:
                     index!=3?Motion{}:(cmd&SleepPreview)?daySleep:(cmd&CallPreview)?nightCall:Motion{};
        const U selected=previewMenu::selection.load();
        group=selected>>16;variant=selected&65535;
        if(overrideClip.dict) {group=variant=0;}
        else if(!(cmd&PlayPreview)) return false;
        else if(group>previewMenu::count || (index && group==previewMenu::count) ||
                variant>=clips::groups[group].count) return false;
        if(inherit) {
            place();++ticket;state=Queued;message("正在生成");return true;
        }
        const auto camera=BirdCamera::read();
        direction={-camera.view.dir.x,-camera.view.dir.y,0};
        at=camera.view.point(0,!kind && debugScale.owned?6.f:4.f,0);
        V probe=at;probe.z+=5;
        float ground=NAN;
        alignas(16) V normal{};
        if(!valid(probe) || !invoke<bool>(N::MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD,probe,&ground,&normal)
           || !std::isfinite(ground) || std::abs(ground)>2697) {
            state=Failed;message("请朝向地面");return false;
        }
        floor=ground;
        fixed=previewMenu::hold.load();
        if(fixed) at.z=ground+(!kind?(meal[LAND].z-.0035f)*(debugScale.owned?10.f:1.f):
                              (kind==1?.0628f:.0538f)*species[kind].scale);
        place();
        ++ticket;state=Queued;message("正在生成");
        return true;
    }
    void created(U id,Entity e,float yaw,U now) {
        if(id!=ticket) {remove(e,kind);return;}
        if(!e.valid()) {release();state=Failed;message("生成失败");return;}
        previewEntity=e;heading=yaw;
        invoke<void>(N::FLOCK::_ALLOW_ANIMAL_WILD_BEHAVIOUR,e,false);
        invoke<void>(N::PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS,e,true);
        ENTITY::SET_ENTITY_COLLISION(e,false,true,false);
        load(now);
    }
    void tick(U now) {
        const auto e=previewEntity;
        if(!e.valid() || state==Retiring || state==Failed) return;
        if(!matchesBird(e,kind) || ENTITY::IS_ENTITY_DEAD(e)) {clear("预览鸟已消失");return;}
        // Apply the eye/body variant before the skeleton starts evaluating.
        // An outfit timeout keeps the current skin for the whole clip.
        if(kind==3 && state==Loading && !outfit.applied && !outfit.cooling) {
            outfit.update(e,clip.dict==daySleep.dict,now);
            if(outfit.applied || outfit.cooling) since=now;
            return;
        }
        // Suppress root displacement without freezing skeleton evaluation.
        invoke<void>(Ent::SET_ENTITY_VELOCITY,e,V{});
        const float offset=(kind || fixed)?previewMenu::angles[previewMenu::angle.load()]:0.f;
        // Keep the origin of the sampled path separate from the live anchor.
        // A new action must inherit the current footing even during a stride.
        const auto* walking=!fixed && state!=Held && state!=Failed?walkTake(clip):nullptr;
        if(walking && !std::isfinite(routeYaw)) {
            walkOrigin=at;routeYaw=heading+offset;
            if(!route.probe(walkOrigin,routeYaw,*walking)) {
                state=Failed;message("请选择平坦地面");release();return;
            }
        }
        if(walking && (state==Starting || state==Playing)) {
            at=route.at(walkOrigin,routeYaw,clipMillis(e,clip,now-since));
            floor=at.z-.0538f*species[kind].scale;
        }
        ENTITY::SET_ENTITY_COORDS_NO_OFFSET(e,at,true,true,false,0.f);
        // A change of view angle takes effect on stopping, without swinging
        // the feet around the starting point of the path.
        invoke<void>(Ent::SET_ENTITY_HEADING,e,walking?routeYaw:heading+offset);
        if(state==Loading) {
            const bool loaded=clips::ready(clip);
            if(!loaded || !invoke<bool>(N::PED::IS_PED_READY_TO_RENDER,e)) {
                if(now-since>6000) {
                    state=Failed;
                    message(loaded?"模型尚未就绪":overrideClip.dict?"动作未就绪，请在 VISE VFS 重扫资源":"动作加载超时");
                    release();
                }
                return;
            }
            if(!clips::start(e,{clip,still?0.f:1.f},-1,true)) {state=Failed;message("播放失败");release();return;}
            state=Starting;since=now;message("准备播放");return;
        }
        if(state==Starting) {
            if(ENTITY::IS_ENTITY_PLAYING_ANIM(e,clip.dict,clip.clip,1)) {
                state=still?Held:Playing;message(still?"就绪":"播放中");
            } else if(now-since>1500) {state=Failed;message("动作未启动");}
        }
        if(state==Playing) {
            if(now-since>=clip.ms) {state=Held;message("已完成");}
            else if(!ENTITY::IS_ENTITY_PLAYING_ANIM(e,clip.dict,clip.clip,1)) {
                state=Failed;message("已中断");
            } else samplePose(e,now-since,walking?routeYaw:heading+offset);
        }
    }
};
