// Preview uses a private ped. No game natives run in menu callbacks.
namespace previewMenu {
constexpr U count=std::size(clips::groups);
static std::atomic<bool> open{};
static std::atomic<U> group{},variant[count]{},selection{};
static void VISE_CALL expand(void*,int32_t value) {
    open.store(value!=0);
    if(!value) commands.fetch_or(ClearPreview);
}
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
    commands.fetch_or(PlayPreview);
}
}
struct Preview {
    enum State {Empty,Queued,Loading,Starting,Playing,Held,Failed} state{};
    U ticket{},since{},group{},variant{};
    Motion clip{};
    V at{};
    float heading{};
    V direction{};
    char info[80]="No preview";
    void message(const char* text) {
        std::snprintf(info,sizeof info,"%s %u / %s",clips::groups[group].name,variant+1,text);
        status(info);
    }
    static void remove(Entity e) {
        if(!isKingfisher(e)) return;
        invoke<void>(N::TASK::CLEAR_PED_TASKS_IMMEDIATELY,e,false,false);
        invoke<void>(N::PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS,e,false);
        invoke<void>(N::FLOCK::_ALLOW_ANIMAL_WILD_BEHAVIOUR,e,true);
        ENTITY::SET_ENTITY_COLLISION(e,true,true,false);
        alignas(16) Entity handle=e;
        invoke<void>(N::PED::DELETE_PED,&handle);
        if(isKingfisher(e)) {
            handle=e;
            invoke<void>(Ent::SET_PED_AS_NO_LONGER_NEEDED,&handle);
        }
    }
    void release() {
        if(clip.dict) invoke<void>(Stream::REMOVE_ANIM_DICT,clip.dict);
        clip={};
    }
    void clear(const char* text="No preview") {
        ++ticket;
        remove(previewEntity);previewEntity={};
        release();state=Empty;
        std::snprintf(info,sizeof info,"%s",text);
    }
    void load(U now) {
        invoke<void>(N::TASK::CLEAR_PED_TASKS_IMMEDIATELY,previewEntity,false,false);
        release();
        clip=clips::groups[group].items[variant];
        invoke<void>(Stream::REQUEST_ANIM_DICT,clip.dict);
        since=now;state=Loading;message("Loading");
    }
    bool request(U now) {
        const U selected=previewMenu::selection.load();
        group=selected>>16;variant=selected&65535;
        if(isKingfisher(previewEntity)) {load(now);return false;}
        if(previewEntity.valid()) clear();
        if(state==Queued) {message("Spawning");return false;}
        const auto camera=BirdCamera::read();
        direction={-camera.view.dir.x,-camera.view.dir.y,0};
        at=camera.view.point(0,debugScale.owned?6.f:4.f,0);
        V probe=at;probe.z+=5;
        float ground=NAN;
        alignas(16) V normal{};
        if(!valid(probe) || !invoke<bool>(N::MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD,probe,&ground,&normal)
           || !std::isfinite(ground) || std::abs(ground)>2697) {
            state=Failed;message("No ground");return false;
        }
        at.z=ground+2.f;
        ++ticket;state=Queued;message("Spawning");
        return true;
    }
    void created(U id,Entity e,float yaw,U now) {
        if(id!=ticket) {remove(e);return;}
        if(!e.valid()) {state=Failed;message("Spawn failed");return;}
        previewEntity=e;heading=yaw;
        invoke<void>(N::FLOCK::_ALLOW_ANIMAL_WILD_BEHAVIOUR,e,false);
        invoke<void>(N::PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS,e,true);
        ENTITY::SET_ENTITY_COLLISION(e,false,true,false);
        load(now);
    }
    void tick(U now) {
        const auto e=previewEntity;
        if(!e.valid()) return;
        if(!isKingfisher(e) || ENTITY::IS_ENTITY_DEAD(e)) {clear("Preview lost");return;}
        // Suppress root displacement without freezing skeleton evaluation.
        ENTITY::SET_ENTITY_COORDS_NO_OFFSET(e,at,true,true,false,0.f);
        invoke<void>(Ent::SET_ENTITY_VELOCITY,e,V{});
        invoke<void>(Ent::SET_ENTITY_HEADING,e,heading);
        if(state==Loading) {
            if(!clips::ready(clip) || !invoke<bool>(N::PED::IS_PED_READY_TO_RENDER,e)) {
                if(now-since>6000) {state=Failed;message("Load timed out");release();}
                return;
            }
            if(!clips::start(e,{clip},-1,true)) {state=Failed;message("Task failed");release();return;}
            state=Starting;since=now;message("Starting");return;
        }
        if(state==Starting) {
            if(ENTITY::IS_ENTITY_PLAYING_ANIM(e,clip.dict,clip.clip,1)) {
                state=Playing;message("Playing");
            } else if(now-since>1500) {state=Failed;message("Did not start");}
        }
        if(state==Playing) {
            if(now-since>=clip.ms) {state=Held;message("Done");}
            else if(!ENTITY::IS_ENTITY_PLAYING_ANIM(e,clip.dict,clip.clip,1)) {
                state=Failed;message("Interrupted");
            }
        }
    }
};
