#define KF_TEST
#undef NDEBUG
#include <cassert>
#include "Kingfisher.cpp"
namespace kf {
static constexpr shore::Point perchFixture[] = {{{0,12.01871138f,1.193f},0x03006886,true,1,{{0,8,0}}}};
static std::string mapPayload;
struct Test {
    const char* stockName="麻雀";
    const char* shown=nullptr;
    vise_status_t labelResult=VISE_OK;
    unsigned reads{},sets{},clears{};
    Entity player{1,11},sparrow{2,12},kf{3,13},lure{4,14};
    struct List {uint64_t head;U count,capacity,stride,flags;uint64_t pad[2];Entity items[4];}
        list{0,2,32,16,0,{},{sparrow,kf}};
    U population=6;
    U waterbirds{},removed{},deleteCalls{},radiusScans{};
    bool denyDelete{},newBird{};
    U populate{},deferred{},released{},claims{};
    V playerAt{};
    static constexpr uint64_t egret=0x66AF9CE05E7DB99CULL,glossy=0xC9F1FF591AA8C2E2ULL;
    static_assert(offsetof(List,items)==0x28);
    bool dying{},blockedEvents{},wildAllowed=true,oneShot{};
    bool water=true,ground=false,mission=false,air=true,loaded=true,playing=false,dead=false,flee=false;
    bool (*pond)(V,float&) = nullptr;
    float groundZ=1.f;
    bool prop=false,delayed=false,submerged=false,directFish=false;
    bool perch=true,tree{},blocked{},leavesOnly{};
    float lateral{};
    float sway{};
    bool collisionOff{},entered{},exited{};
    bool fishVisible{};
    float fishScale{},initialScale{},rigScale=1.f;
    Motion active{};
    float pitch{},lowestPitch{};
    bool bones{},pinned{},missPin{},rotateBones{};
    V birdRotation{};
    unsigned pins{},unpins{};
    U rays{},fishRequests{},headings{};
    struct Ray {V from,to;} raysInFlight[64]{};
    V loc{0,6,1.2f},fish{},spawnAt{},fishRotation{};
    V bitePoint() const {
        const auto axis=Feeding::tailAxis(fishRotation);
        const float d=Feeding::bite*fishScale;
        return {fish.x+d*axis.x,fish.y+d*axis.y,fish.z+d*axis.z};
    }
    V velocity{1,3,2},destination{};
    U corrections{};
    bool modelReady=true,holdSpawn=false,refuse=false,wrongModel=false;
    bool visible{},renderReady=true,projected=true,gone{};
    int alpha{};
    U reveals{},glints{},hour=12;
    float glintRange{},glintPower{};
    float camYaw{},camPitch{},spawnYaw{},heading{};
    V eye{};
    U modelRequests{},modelReleases{},retry{};
    U requests=0,starts=0,spawn=0,moves=0,deletes=0,exits=0,releases=0;
    float lowest=10;
} t;
}
namespace vise_menu::scarlett {
std::vector<NearbyPedEntry> find_nearby_peds(const natives::Invoker&,vise::NativeHandle player,
        vise::Vec3,float range,size_t maxResults) noexcept {
    auto& t=kf::t;
    assert(player.lo==t.player.a && range==120.f && maxResults>32);
    ++t.radiusScans;
    std::vector<NearbyPedEntry> list{{{2,12},kf::BirdDefinition::houseModel},{{3,13},kf::model}};
    for(unsigned i=0;i<t.waterbirds;++i) {
        list.push_back({{10u+i,20u+i},i%2?t.glossy:t.egret});
        if(!i) list.push_back(list.back());
    }
    if(t.newBird) list.push_back({{5,15},kf::model});
    return list;
}
bool submit_ped_create_task(const natives::Invoker&,uint64_t id,vise::Vec3 p,float heading,
                            AsyncEntityTask& task,std::string* reason) noexcept {
    auto& t=kf::t;
    assert(id==kf::model && !task.active && std::isfinite(heading));
    if(t.retry) {--t.retry;*reason="no_tls_prog";return false;}
    t.spawnYaw=heading;task.active=true;task.strong_handle=++t.spawn;t.spawnAt={p.x,p.y,p.z};
    return true;
}
bool is_transient_task_token_reason(std::string_view s) noexcept {return s=="no_tls_prog";}
bool submit_object_create_task(const natives::Invoker&,uint64_t model,vise::Vec3 point,
        bool dynamic,bool force,uint32_t flags,AsyncEntityTask& task,std::string*) noexcept {
    auto& t=kf::t;
    assert(t.directFish && model==kf::tigerShark && !dynamic && !force && !flags && !task.active);
    task.active=true;task.strong_handle=0xfe0001;
    t.fish={point.x,point.y,point.z};
    return true;
}
int poll_async_entity_task(AsyncEntityTask& task,vise::NativeHandle& handle,bool& refused) noexcept {
    auto& t=kf::t;
    assert(task.active && task.strong_handle);
    if(t.holdSpawn) return 0;
    if(task.strong_handle==0xfe0001) {
        task={};t.prop=true;t.fishVisible=false;handle={t.lure.a,t.lure.b};return 1;
    }
    task={};refused=t.refuse;
    auto e=t.wrongModel?t.sparrow:t.kf;
    handle={e.a,e.b};
    return refused?-1:1;
}
}
namespace kf {
static vise_status_t VISE_CALL fake(void*,uint64_t native,vise_native_ctx_v1 *c) {
    auto arg=c->args;
    auto put=[&](auto value) {
        std::memcpy(c->returns,&value,sizeof value);
        c->return_count=(sizeof(value)+7)/8;
    };
    auto vectorAt=[&](int slot){V v;std::memcpy(&v,arg+slot,16);return v;};
    switch(native) {
    case DiscoveryName::readLabel: {
        assert(c->arg_count==3 && arg[0]==0x8B81E831u && arg[2]==256);
        ++t.reads;
        std::strcpy(reinterpret_cast<char*>(arg[1]),t.stockName);
        put(int(std::strlen(t.stockName)));
        break;
    }
    case N::SHAPETEST::START_SHAPE_TEST_SWEPT_SPHERE:
    case N::SHAPETEST::START_SHAPE_TEST_LOS_PROBE: {
        assert(c->arg_count==(native==N::SHAPETEST::START_SHAPE_TEST_LOS_PROBE?8:9));
        ++t.rays;
        t.raysInFlight[t.rays%64]={vectorAt(0),vectorAt(2)};
        put(t.rays);break;
    }
    case N::SHAPETEST::GET_SHAPE_TEST_RESULT_INCLUDING_MATERIAL: {
        assert(c->arg_count==6);
        const auto [from,to]=t.raysInFlight[arg[0]%64];
        const auto& end=path[std::size(path)-1];
        const float height=end.z+.8f+t.sway;
        const float u=from.z==to.z?0.f:(height-from.z)/(to.z-from.z);
        const V at{from.x+u*(to.x-from.x),from.y+u*(to.y-from.y),height};
        const bool trunk=(t.blocked && std::hypot(from.x-to.x,from.y-to.y)>.5f && from.z<.9f) || t.tree && ((from.y<=6+end.y+2 && to.y>=6+end.y+2 && std::abs(from.x)<.4f)
            || (from.y>6+end.y+3.5f && to.y>6+end.y+5.f));
        const bool hit=trunk || (t.perch && u>0 && u<1 && std::abs(at.y-(6+end.y+4))<.16f);
        *reinterpret_cast<int*>(arg[1])=hit;
        *reinterpret_cast<V*>(arg[2])=hit?at:V{};
        *reinterpret_cast<V*>(arg[3])=V{0,0,1};
        *reinterpret_cast<U*>(arg[4])=hit?(t.leavesOnly?0xF6EF3AFAu:0x8BC38D47u):0;
        *reinterpret_cast<Entity*>(arg[5])=Entity{};
        put(2);break;
    }
    case N::CAMERA::GET_FINAL_RENDERED_CAM_COORD:put(t.eye);break;
    case N::CLOCK::GET_CLOCK_HOURS:put(t.hour);break;
    case N::CLOCK::GET_CLOCK_MINUTES:put(0);break;
    case N::GRAPHICS::DRAW_LIGHT_WITH_RANGE:
        assert(c->arg_count==7 && arg[2]==65 && arg[3]==185 && arg[4]==255);
        assert(vectorAt(0).z>t.loc.z);
        memcpy(&t.glintRange,arg+5,4);memcpy(&t.glintPower,arg+6,4);
        ++t.glints;break;
    case N::CAMERA::GET_FINAL_RENDERED_CAM_ROT:put(V{t.camPitch,0,t.camYaw});break;
    case N::CAMERA::GET_FINAL_RENDERED_CAM_FOV:put(60.f);break;
    case N::CAMERA::GET_GAMEPLAY_CAM_COORD:put(V{});break;
    case N::CAMERA::GET_GAMEPLAY_CAM_ROT:put(V{0,0,t.camYaw});break;
    case N::POPULATION::GET_NUM_MODELS_IN_POPULATION_SET:
        if(arg[0]==0x3bd1b6f7) {put(7u);break;}
        assert(arg[0]==0x7dbe0c9d || arg[0]==0xdd461b86);put(2u);break;
    case N::POPULATION::GET_PED_MODEL_NAME_IN_POPULATION_SET:
        assert(arg[1]==(arg[0]==0x3bd1b6f7?6u:1u));put(model);break;
    case N::FLOCK::_ALLOW_ANIMAL_WILD_BEHAVIOUR:assert(arg[0]==3);t.wildAllowed=arg[2];break;
    case N::PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS:assert(arg[0]==3);t.blockedEvents=arg[2];break;
    case N::TASK::CLEAR_PED_TASKS_IMMEDIATELY:assert(arg[0]==3);t.playing=false;break;
    case N::PED::_IS_PED_DYING:put(t.dying);break;
    case N::PED::POPULATE_NOW:assert(!c->arg_count);++t.populate;break;
    case Ent::SET_ENTITY_AS_MISSION_ENTITY:
        assert(!t.mission && arg[2] && !arg[3]);++t.claims;break;
    case Ent::DOES_ENTITY_BELONG_TO_THIS_SCRIPT:put(t.denyDelete);break;
    case Ent::_DELETE_ENTITY_DEFERRED:++t.deferred;break;
    case Ent::SET_PED_AS_NO_LONGER_NEEDED:++t.released;break;
    case N::PED::DELETE_PED: {
        assert(c->arg_count==1 && arg[0]%16==0);
        auto& e=*reinterpret_cast<Entity*>(arg[0]);
        assert((e.a==2 || e.a==3 || (e.a>=10 && e.a<=13)) && e.b==e.a+10 && !t.mission);
        ++t.deleteCalls;
        if(!t.denyDelete) t.removed|=1u<<e.a;
        e={};break;
    }
    case Ent::DOES_ENTITY_EXIST:
        if(arg[0]<32 && (t.removed&(1u<<arg[0]))) {put(false);break;}
        put(arg[0]==3?!t.gone:arg[0]!=4 || t.prop);break;
    case Ent::IS_ENTITY_VISIBLE:put(t.visible);break;
    case Ent::GET_ENTITY_ALPHA:put(t.alpha);break;
    case Ent::IS_ENTITY_ON_SCREEN:put(t.projected);break;
    case N::PED::IS_PED_READY_TO_RENDER:put(t.renderReady);break;
    case Ent::SET_ENTITY_VISIBLE:if(arg[0]==4) {t.fishVisible=arg[2];break;} assert(arg[0]==3 && arg[2] && c->arg_count==3);t.visible=true;break;
    case vise_menu::natives::hash::SET_ENTITY_VISIBLE_REAL:
        assert((arg[0]==3 || arg[0]==4) && arg[2] && arg[3] && c->arg_count==4);break;
    case Ent::SET_ENTITY_ALPHA:
        assert((arg[0]==3 || arg[0]==4) && arg[2]==255 && !arg[3] && c->arg_count==4);
        if(arg[0]==4) {assert(t.fishVisible);break;}
        ++t.reveals;t.alpha=255;break;
    case N::GRAPHICS::GET_SCREEN_COORD_FROM_WORLD_COORD:
        assert(c->arg_count==4 && valid(vectorAt(0)));
        *reinterpret_cast<float*>(arg[2])=.52f;
        *reinterpret_cast<float*>(arg[3])=.43f;
        put(t.projected);break;
    case Ent::IS_ENTITY_A_PED:put(arg[0]!=4);break;
    case Ent::IS_ENTITY_AN_OBJECT:put(arg[0]==4);break;
    case Ent::GET_ENTITY_MODEL:
        if(arg[0]>=10) {put(arg[0]%2?t.glossy:t.egret);break;}
        put(arg[0]==3 || arg[0]==5?model:arg[0]==4?tigerShark:0x984A14C449F3CDB2ull);break;
    case Ent::GET_ENTITY_COORDS:
        if(arg[0]>=10) {put(V{0,float(arg[0]),1});break;}
        if(arg[0]==1) {put(t.playerAt);break;}
        put(arg[0]==3?t.loc:arg[0]==4?t.fish:arg[0]==5?V{0,3,4}:V{});break;
    case Ent::IS_ENTITY_DEAD:put(t.dead && arg[0]==3);break;
    case Ent::IS_ENTITY_A_MISSION_ENTITY:put(t.mission);break;
    case Ent::GET_ENTITY_POPULATION_TYPE:put(t.population);break;
    case Ent::IS_ENTITY_IN_AIR:put(t.air);break;
    case Ent::IS_ENTITY_IN_WATER:put(t.submerged || (t.water && !t.collisionOff && t.loc.z<0));break;
    case Ent::GET_ENTITY_COLLISION_DISABLED:assert(arg[0]==3);put(t.collisionOff);break;
    case Ent::ATTACH_ENTITY_TO_ENTITY:
        assert(c->arg_count==14 && arg[0]==4 && arg[2]==3 && arg[4]==71 && arg[13]==2);
        assert(t.prop && !t.pinned && std::abs(vectorAt(5).x-.04404f)<.0001f);
        // A failed mount must be off the bill even during the level landing.
        if(t.missPin) t.fish.x+=.04f*t.rigScale;
        t.pinned=true;++t.pins;break;
    case Ent::DETACH_ENTITY:assert(t.pinned && arg[0]==4);t.pinned=false;++t.unpins;break;
    case Ent::IS_ENTITY_ATTACHED_TO_ENTITY:assert(arg[0]==4 && arg[2]==3);put(t.pinned);break;
    case Ent::IS_ENTITY_ATTACHED:put(arg[0]==4 && t.pinned);break;
    case N::PED::IS_PED_RAGDOLL:
    case N::PED::IS_PED_A_PLAYER:case N::PED::IS_PED_USING_ANY_SCENARIO:
    case N::PED::IS_PED_SHOOTING:put(false);break;
    case N::PED::IS_PED_FLEEING:put(t.flee);break;
    case N::PED::GET_PED_NEARBY_PEDS:
        assert(c->arg_count==4);
        *reinterpret_cast<uintptr_t*>(arg[2])=uintptr_t(&t.list);break;
    case Ent::GET_ENTITY_FORWARD_VECTOR:put(V{0,1,0});break;
    case N::WATER::GET_WATER_HEIGHT_NO_WAVES:
    case N::WATER::GET_WATER_HEIGHT: {
        assert(c->arg_count==3);
        float& height=*reinterpret_cast<float*>(arg[2]);height=0;
        put(t.pond?t.pond(vectorAt(0),height):t.water);break;
    }
    case N::MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD:
        *reinterpret_cast<float*>(arg[2])=t.groundZ;put(t.ground);break;
    case Stream::REQUEST_ANIM_DICT:
        if(arg[0]==clips::Death[0].dict && !previewEntity.valid()) break;
        assert(previewEntity.valid() || std::any_of(std::begin(motions),std::end(motions),[&](Motion m){return m.dict==arg[0];}));
        ++t.requests;break;
    case Stream::HAS_ANIM_DICT_LOADED:put(t.loaded);break;
    case Stream::REMOVE_ANIM_DICT:if(arg[0]!=clips::Death[0].dict || previewEntity.valid()) ++t.releases;break;
    case N::TASK::PLAY_ENTITY_SCRIPTED_ANIM: {
        assert(c->arg_count==3 && arg[0]==3);
        auto p=reinterpret_cast<vise_menu::anims::ScriptedAnimParams*>(arg[2]);
        assert(t.starts<128);
        t.active={};
        for(auto group:clips::groups) for(U i=0;i<group.count;++i) {
            const auto m=group.items[i];
            if(p->anim_dict_hash==m.dict && p->anim_clip_hash==m.clip) t.active=m;
        }
        assert(t.active.dict && p->anim_dict_hash==t.active.dict && p->anim_clip_hash==t.active.clip);
        t.oneShot=p->duration_ms==-1 && p->anim_flags==2 && p->playback_rate==1.f && !p->start_phase;
        if(previewEntity.valid() && arg[0]==previewEntity.a) assert(t.oneShot);
        else if(p->duration_ms==int(flightLimit)) {
            assert((p->anim_flags==1 && p->playback_rate==4.f) || (p->anim_flags==2 && p->playback_rate==2.f));
            assert(p->start_phase>=0 && p->start_phase<1);
        } else if(p->anim_flags) {
            assert(t.active.dict==rest.dict && p->duration_ms>=13433 && p->duration_ms<=14113 && p->playback_rate==.3f);
        } else assert(p->duration_ms==int(t.active.ms) && p->playback_rate==1.f);
        t.playing=true;++t.starts;break;
    }
    case Ent::IS_ENTITY_PLAYING_ANIM:assert(arg[0]==3 && arg[4]==1);put(t.playing && arg[2]==t.active.dict && arg[3]==t.active.clip);break;
    case Ent::GET_ENTITY_ANIM_CURRENT_TIME:assert(t.active.dict!=seek.dict);put(0.f);break;
    case Ent::GET_ENTITY_BONE_INDEX_BY_NAME:
        assert(arg[0]==3 && c->arg_count==3);
        put(!t.bones?-1:U(arg[2])==0x34c53e77?71:U(arg[2])==0xbf347eb6?125:U(arg[2])==0x43809ad9?72:
            U(arg[2])==0x41e5d6a1?35:U(arg[2])==0xf242374f?37:U(arg[2])==0x3363e579?40:U(arg[2])==0x0295d8f8?74:-1);break;
    case Ent::GET_WORLD_POSITION_OF_ENTITY_BONE: {
        assert(arg[0]==3 && c->arg_count==3 && t.bones);
        V p=t.loc;
        if(arg[2]==35) p.y-=.0355f*t.rigScale;
        if(arg[2]==40 || arg[2]==74) {p.x+=(arg[2]==40?.0134f:-.0134f)*t.rigScale;p.z+=.012f*t.rigScale;}
        if(arg[2]==125) p.y+=.01395f*t.rigScale;
        if(arg[2]==72) p.z+=.01461f*t.rigScale;
        if(t.rotateBones) {
            const float pitch=t.birdRotation.x,roll=t.birdRotation.y,yaw=t.birdRotation.z;
            const float x=p.x-t.loc.x+.003f,y=p.y-t.loc.y+.004f,z=p.z-t.loc.z-.006f;
            const float right=x*std::cos(roll)+z*std::sin(roll);
            const float up=z*std::cos(roll)-x*std::sin(roll);
            const float along=y*std::cos(pitch)-up*std::sin(pitch);
            p={t.loc.x+right*std::cos(yaw)-along*std::sin(yaw),
               t.loc.y+right*std::sin(yaw)+along*std::cos(yaw),t.loc.z+y*std::sin(pitch)+up*std::cos(pitch)};
        }
        put(p);break;
    }
    case Ent::SET_ENTITY_COORDS_NO_OFFSET:
        assert(c->arg_count==8 && (arg[0]==3 || arg[0]==4));
        if(arg[0]==3) {t.loc=vectorAt(2);t.lowest=std::min(t.lowest,t.loc.z);++t.moves;
            t.lateral=std::max(t.lateral,std::abs(t.loc.x));
            if(t.pinned && !t.missPin) t.fish={t.loc.x,t.loc.y+.04342f*t.rigScale,t.loc.z+.02339f*t.rigScale};}
        else t.fish=vectorAt(2);
        break;
    case N::TASK::STOP_ANIM_TASK:assert(arg[0]==3 && arg[2]==t.active.dict && arg[3]==t.active.clip);t.playing=false;break;
    case Ent::GET_ENTITY_VELOCITY:assert((arg[0]==3 || arg[0]==5) && c->arg_count==3);put(t.velocity);break;
    case Ent::SET_ENTITY_VELOCITY:
        assert(arg[0]==3 && c->arg_count==4);t.velocity=vectorAt(2);++t.corrections;
        if(!t.collisionOff && t.loc.z<0) {
            t.entered|=t.velocity.z<-.5f;
            t.exited|=t.entered && t.velocity.z>.5f;
        }
        break;
    case N::TASK::TASK_FLY_TO_COORD:assert(arg[0]==3 && c->arg_count==7);t.destination=vectorAt(3);++t.exits;break;
    case queueObject:assert(arg[0]==tigerShark);++t.fishRequests;t.fishVisible=false;t.prop=!t.delayed && !t.directFish;t.fish=vectorAt(1);put(t.directFish?0:1);break;
    case N::OBJECT::GET_CLOSEST_OBJECT_OF_TYPE:assert(arg[3]==tigerShark && c->arg_count==6);put(t.prop?t.lure:Entity{});break;
    case N::OBJECT::_SET_OBJECT_SCALE:
        assert(c->arg_count==3 && arg[0]==4 && t.prop);
        std::memcpy(&t.fishScale,arg+2,4);
        if(!t.fishVisible) {
            assert((t.fishScale>=.5f && t.fishScale<=1.1f) || (t.fishScale>=5.f && t.fishScale<=11.f));
            t.initialScale=t.fishScale;
        } else assert(!t.pinned && t.fishScale>0 && t.fishScale<=t.initialScale);
        break;
    case N::OBJECT::DELETE_OBJECT:assert(reinterpret_cast<Entity*>(arg[0])->a==4);t.prop=false;++t.deletes;break;
    case Ent::SET_ENTITY_HEADING:assert(arg[0]==3);std::memcpy(&t.heading,arg+2,4);++t.headings;break;
    case Ent::SET_ENTITY_ROTATION: {
        const auto r=vectorAt(2);
        if(arg[0]==3) {
            t.birdRotation=r;
            assert(std::abs(r.x)<=1.48f && std::abs(r.y)<=.31f);
            t.pitch=r.x;t.lowestPitch=std::min(t.lowestPitch,r.x);break;
        }
        t.fishRotation=r;
        assert(arg[0]==4 && std::abs(r.x)<=3.142f && std::abs(r.y)<=3.142f && std::abs(r.z)<=6.284f);
        break;
    }
    case Ent::SET_ENTITY_COLLISION:
        if(arg[0]==3) {assert(arg[3]);t.collisionOff=!arg[2];}
        else assert(arg[0]==4 && !arg[2]);
        break;
    case Stream::REQUEST_MODEL:assert(arg[0]==model || arg[0]==tigerShark);++t.modelRequests;break;
    case Stream::HAS_MODEL_LOADED:assert(arg[0]==model || arg[0]==tigerShark);put(t.modelReady);break;
    case Stream::SET_MODEL_AS_NO_LONGER_NEEDED:assert(arg[0]==model || arg[0]==tigerShark);++t.modelReleases;break;
    case N::PED::GET_CLOSEST_PED:put(false);break;
    default:assert(!"unexpected native");
    }
    return VISE_OK;
}
static void VISE_CALL quiet(void*,vise_log_level_t,vise_str_view_t) {}
#ifdef KF_MENU_TEST
static void checkHud(unsigned labels,unsigned lines) {
    struct Draws {unsigned labels{},lines{},boxes{};} count;
    vise_draw_api_v1 draw{};
    draw.ctx=&count;draw.viewport_width=1920;draw.viewport_height=1080;
    draw.draw_rect=[](void* p,float x,float y,float w,float h,float,float,float,float,float) {
        assert(x>=0 && y>=0 && x+w<=1920 && y+h<=1080);
        ++static_cast<Draws*>(p)->boxes;
    };
    draw.draw_line=[](void* p,float,float,float,float,float,float,float,float,float) {
        ++static_cast<Draws*>(p)->lines;
    };
    draw.draw_text=[](void* p,float,float,vise_str_view_t s,float,float,float,float,float,int32_t align) {
        assert(align==VISE_TEXT_ALIGN_CENTER && std::string_view(s.data,s.len).starts_with("Kingfisher"));
        ++static_cast<Draws*>(p)->labels;
    };
    drawLocator(nullptr,&draw);
    assert(count.boxes==labels && count.labels==labels && count.lines==lines);
}
static void testMenu() {
    // Real VISE 0.8 registry and callbacks, fake game entities.
    auto& reg=vise_menu::global_plugin_menu_registry();
    auto api=vise_menu::global_plugin_menu_ext_v1();
    menu::Panel panel;
    auto broken=*api;
    broken.size=offsetof(menu::Api,set_info_text);
    assert(!panel.mount(nullptr) && !panel.mount(&broken));
    broken=*api;
    broken.register_info=[](const char*,const char*,const char*,menu::Handle*) {
        return vise_status_t(VISE_ERR_UNAVAILABLE);
    };
    assert(!panel.mount(&broken) && reg.submenu_count()==0);
    assert(panel.mount(api));
    auto printable=[](std::string_view text) {
        return std::all_of(text.begin(),text.end(),[](unsigned char ch){return ch>=32 && ch<=126;});
    };
    auto pages=reg.snapshot_submenus();
    assert(pages.size()==1 && pages[0].title=="Grand Bird Watch" && printable(pages[0].description));
    auto rows=reg.snapshot_items(menu::id);
    Controller c;
    auto row=[&](std::string_view label) {
        auto list=reg.snapshot_items(menu::id);
        auto it=std::find_if(list.begin(),list.end(),[&](const auto& r){return r.label==label;});
        assert(it!=list.end());
        return *it;
    };
    assert(rows.size()==13 && rows[0].label=="Spawn Rate" && rows[0].options.at(rows[0].int_value)=="3x");
    assert(row("Perch Map").int_value==0 && row("Perch Sites").label=="Perch Sites");
    assert(rows[1].label=="Refresh Nearby Birds" && rows[2].label=="Bird Refill");
    assert(reg.notify_int(rows[0].handle,8) && Habitat::rateIndex.load()==8);
    assert(reg.notify_int(rows[0].handle,-1) && Habitat::rateIndex.load()==8);
    assert(reg.notify_int(rows[0].handle,4) && Habitat::rateIndex.load()==Habitat::standard);
    assert(reg.invoke_action(rows[1].handle) && commands.exchange(0)==RespawnNearby);
    assert(reg.invoke_toggle(row("More Tools").handle,true) && panel.refresh(c));
    assert(reg.invoke_action(row("Toggle 10x Size").handle) && commands.exchange(0)==ToggleScale);
    for(const auto& item:reg.snapshot_items(menu::id))
        assert(printable(item.label) && printable(item.description) && printable(item.info_text));
    auto press=[&](std::string_view name) {assert(reg.invoke_action(row(name).handle));};
    auto step=[&](U now,bool ready=true) {
        c.tick(now,t.player,ready,commands.exchange(0),spawnClicks.exchange(0),perchClicks.exchange(0));
        assert(panel.refresh(c));
        for(const auto& row:reg.snapshot_items(menu::id)) assert(printable(row.info_text));
    };
    assert(!Habitat::autoScan.load());
    heronPools.verified=std::size(HeronPools::targets);
    t.list.count=0;t.gone=true;t.water=false;
    for(U cycle=1;cycle<=16;++cycle) step(4500*cycle);
    assert(!t.radiusScans && !c.habitat.last && !c.habitat.rolls);
    assert(reg.invoke_toggle(row("Auto Perch Scan").handle,true));
    step(72001);step(76500);
    assert(t.radiusScans==1 && c.habitat.last==72001);
    step(76501);
    assert(t.radiusScans==2 && c.habitat.last==76501);
    assert(reg.invoke_toggle(row("Auto Perch Scan").handle,false));
    step(81001);step(85501);
    assert(t.radiusScans==2 && c.habitat.last==76501);
    heronPools.verified=0;
    t=Test{};c={};
    puts("PASS default Auto Perch Scan Off: 0/16 background scans, toggle on at 4500 ms then off");
    shore::Point page[26]{};
    for(int i=0;i<26;++i) page[i]={{float(i),14,1},0,i==1};
    shore::sites=page;
    shore::Map map;
    assert(panel.refresh(c) && row("Perch Sites").info_text=="Off");
    assert(reg.notify_int(row("Perch Map").handle,1));
    map.update(10,true,t.player);
    assert(mapPayload=="[[1,1.000,14.000,1.000,1]]");
    assert(reg.notify_int(row("Perch Map").handle,2));
    map.update(20,true,t.player);
    assert(std::count(mapPayload.begin(),mapPayload.end(),'[')==25);
    press("Next Perches");map.update(30,true,t.player);
    assert(mapPayload.starts_with("[[24,") && std::count(mapPayload.begin(),mapPayload.end(),'[')==3);
    assert(panel.refresh(c) && row("Perch Sites").info_text.starts_with("25-26 / 26"));
    assert(reg.notify_int(row("Perch Map").handle,0));
    map.update(40,true,t.player);assert(mapPayload=="[]");
    shore::sites=perchFixture;
    press("Spawn Kingfisher");step(50);step(66);step(82);
    assert(t.spawn==1 && !c.flight.wild(t.kf) && t.active.dict==rest.dict && t.rays==0);
    assert(dist(t.loc,perchFixture[0].at)<.1f && !t.exits);
    press("Stop Test");step(98);assert(!t.playing && !c.flight.birds.front().home);
    c={};t=Test{};
    puts("PASS native map off, elevated and all, pagination and manual perch spawn");
    auto natural=[&] {
        assert(panel.refresh(c));
        const auto wild=row("Wild KF (120 m)");
        assert(printable(wild.info_text));
        return wild.info_text;
    };
    assert(natural()=="Scanning...");
    const auto herons=row("Bird Pools");
    assert(herons.label=="Bird Pools" && herons.info_text=="Waiting for population");
    assert(row("New Bird Size").info_text=="1x");
    t.water=false;t.air=false;
    step(1000);
    assert(natural()=="Yes / 1 / Nearest 6.1 m");
    t.list.items[2]=t.kf;t.list.items[3]={5,15};t.list.count=4;
    c.flight.survey(t.player,{});
    assert(natural()=="Yes / 2 / Nearest 5.0 m");
    c.flight.remember({5,15},true);
    c.flight.survey(t.player,{});
    assert(natural()=="Yes / 1 / Nearest 6.1 m");
    for(U type:{7u,8u,9u}) {
        t.population=type;c.flight.survey(t.player,{});
        assert(natural()=="None detected");
    }
    t.population=0;c.flight.survey(t.player,{});
    assert(natural()=="Origin unknown");
    t.population=3;t.mission=true;c.flight.survey(t.player,{});
    assert(natural()=="None detected");
    t.mission=false;t.dead=true;c.flight.survey(t.player,{});
    assert(natural()=="None detected");
    t.dead=false;t.list.count=0;c.flight.survey(t.player,{});
    assert(natural()=="None detected");
    t.list.count=2;t.list.stride=100;c.flight.survey(t.player,{});
    assert(natural()=="Scan unavailable");
    t=Test{};c={};
    t.water=false;t.modelReady=false;t.list.count=1;t.air=false;
    press("Spawn in View");press("Spawn in View");step(500,false);
    assert(!t.spawn && c.jobs.size()==2 && t.modelRequests==1);
    t.modelReady=true;t.holdSpawn=true;
    press("Spawn in View");step(510);
    assert(t.spawn==3 && c.jobs.size()==3 && !t.starts && dist(t.spawnAt,{0,4.5f,0})<.01f);
    press("Spawn in View");press("Spawn in View");step(520);assert(t.spawn==5 && c.jobs.size()==5);
    t.holdSpawn=false;step(530);
    assert(c.spawned==5 && c.jobs.empty() && t.modelReleases==1);
    t.list.count=2;c.flight.survey(t.player,{});
    assert(natural()=="None detected");
    t.list.count=1;
    assert(t.visible && t.alpha==255 && t.reveals==5 && marker.projected);
    assert(row("Created / Pending / Failed").info_text=="5 / 0 / 0");
    press("Preview Call");step(550);assert(!std::strcmp(c.feedback,"Call played"));
    assert(c.whistle.previewLength==duration(Voice::Call));
    press("Preview Sing");step(555);assert(!std::strcmp(c.feedback,"Sing played"));
    assert(c.whistle.previewLength==duration(Voice::Sing));
    press("Write Debug Log");step(560);assert(c.reports==1);
    t.retry=1;press("Spawn in View");step(570);assert(t.spawn==5 && c.jobs.size()==1);
    step(580);step(590);assert(c.spawned==6);
    t.refuse=true;press("Spawn in View");step(600);step(610);assert(c.failed==1);
    t.refuse=false;t.wrongModel=true;press("Spawn in View");step(620);step(630);assert(c.failed==2);
    t.wrongModel=false;
    press("Test Fishing");step(650);
    for(U now=651;now<690 && c.mode==Mode::Finding;++now) step(now);
    assert(c.mode==Mode::Idle && !t.starts && t.spawn==8 && std::strstr(c.feedback,"50 m"));
    t.water=true;press("Test Fishing");step(700);assert(c.mode==Mode::Finding);
    for(U now=716;now<4800;now+=16) step(now);
    assert(c.mode==Mode::Playing && c.debug && t.prop && t.spawn==9);
    t.list.count=2;c.flight.survey(t.player,{});
    assert(natural()=="None detected");
    t.list.count=1;
    puts("PASS Natural Nearby: count, nearest distance, unknown origin, failed query, Spawn and Test Fishing excluded");
    press("Spawn in View");press("Spawn in View");press("Spawn in View");step(4810);step(4820);
    assert(c.spawned==10 && t.spawn==12 && c.mode==Mode::Playing && t.prop);
    press("Stop Test");step(4830);assert(c.mode==Mode::Idle && !t.prop && t.releases==std::size(motions));
    t.modelReady=false;press("Spawn in View");step(4850);step(24000);
    assert(c.jobs.empty() && c.failed==3 && t.modelRequests==t.modelReleases);
    assert(t.reveals==10);
    t=Test{};c={};t.water=false;t.renderReady=false;t.camYaw=1.5707963f;
    t.eye={1,2,3};t.camPitch=.52359878f;
    for(int i=0;i<13;++i) press("Spawn in View");
    step(100);step(110);
    assert(dist(t.spawnAt,{1-4.5f*.8660254f,2,5.25f})<.01f && c.spawned==13 && t.reveals==13);
    assert(std::strstr(marker.text,"Loading") && marker.x==.52f);
    checkHud(1,4);
    t.alpha=0;t.visible=false;t.renderReady=true;step(320);
    assert(t.visible && t.alpha==255 && std::strstr(marker.text,"Ready"));
    t.projected=false;step(1200);
    assert(c.checks.empty() && !marker.projected && std::strstr(marker.text,"Right"));
    checkHud(1,0);
    step(61000);assert(!marker.text[0]);
    checkHud(0,0);
    press("Find Kingfisher");step(61100);assert(marker.text[0]);
    t.gone=true;step(61200);assert(!marker.text[0] && !c.locator.tracking);
    press("Find Kingfisher");step(61300);assert(!marker.text[0]);
    t.gone=false;t.visible=false;t.alpha=0;press("Find Kingfisher");step(61400);
    assert(c.locator.target==t.kf && !t.visible && !t.alpha && std::strstr(c.locator.info,"Hidden"));
    step(61500,false);assert(!marker.text[0]);
    puts("PASS 13 hidden spawns, alpha reset, camera placement, projection, offscreen, expiry, loss and read-only lookup");
    t=Test{};c={};t.water=false;t.list.count=1;
    press("Perch Nearby");step(100);assert(!std::strcmp(c.feedback,"No bird - spawn one first"));
    t.loc={0,6+path[std::size(path)-1].y,1.35f};
    c.locator.start(t.kf,150);
    press("Perch Nearby");step(200);assert(c.perchOnly && c.subject==t.kf);
    for(U now=216;now<9000;now+=16) step(now);
    assert(c.staying && !c.successes && !c.launches && !t.fishRequests && !t.spawn);
    assert(!std::strcmp(c.feedback,"Perched") && t.starts>=2 && !t.exits && !t.velocity.z);
    press("Stop Test");step(9050);assert(!t.playing && c.mode==Mode::Idle);
    const V previous=c.branch.base;
    t=Test{};t.list.count=1;t.loc={0,4,1.25f};t.delayed=true;
    press("Test Fishing");step(9100);assert(c.mode==Mode::Finding);
    for(U now=9116;now<20100;now+=16) step(now);
    assert(t.spawn==1 && c.search.reused() && dist(previous,c.branch.base)<.001f);
    assert(c.staying && c.successes==1 && !c.meals && !t.exits && !t.velocity.z);
    press("Stop Test");step(20100);assert(!t.playing && c.mode==Mode::Idle && t.releases==std::size(motions));
    puts("PASS Perch Nearby then Test Fishing with a new branch spawn and no fish, same branch");
    t=Test{};c={};t.water=false;shore::sites={};
    press("Perch Nearby");step(100);step(116);step(132);
    press("Stop Test");step(150);assert(c.mode==Mode::Idle && !t.playing && !c.perchOnly);
    press("Perch Nearby");step(200);
    for(U now=216;now<6200;now+=16) step(now);
    assert(c.mode==Mode::Idle && std::strstr(c.feedback,"25 m") && !t.exits && !t.fishRequests);
    shore::sites=perchFixture;
    puts("PASS Perch Nearby menu action, dry land, tracked bird, cancellation, missing bird and no safe landing");
    t=Test{};c={};t.list.count=0;t.waterbirds=4;
    press("Refresh Nearby Birds");step(10);
    assert(c.refresh.before.size()==6 && !t.spawn && c.jobs.empty() && t.deleteCalls==6);
    press("Refresh Nearby Birds");step(20);
    assert(t.claims==6 && t.deleteCalls==6 && !t.populate && c.refresh.busy());
    step(310);assert(t.populate==1 && c.refresh.removed==6);
    t.newBird=true;t.water=false;
    step(1810);step(4510);step(8010);
    assert(!c.refresh.busy() && c.refresh.arrivals==1 && c.refresh.kings==1 && !c.flight.owns({5,15}));
    assert(t.populate==2 && !t.spawn && c.locator.tracking && c.locator.target.a==5);
    auto result=row("Bird Refill");
    assert(result.label=="Bird Refill" && result.info_text=="1 KF / Done");
    auto refill=[&] {
        assert(panel.refresh(c));
        return row("Bird Refill").info_text;
    };
    for(bool refuse:{false,true}) {
        t=Test{};c={};t.list.count=0;t.gone=true;t.water=false;
        heronPools.verified=std::size(HeronPools::targets);
        c.habitat.random.seed(30000);
        press("Refresh Nearby Birds");step(10);step(310);
        t.newBird=true;step(1810);step(4510);
        assert(refill()=="1 KF / Refilling");
        // Native bird disappears. The final checkpoint queues an async wild bird.
        t.newBird=false;t.removed|=1u<<5;t.waterbirds=1;t.water=true;step(8010);
        assert(c.refresh.pending==1 && refill()=="1 KF / Refilling");
        t.gone=false;t.refuse=refuse;step(8030);step(8050);
        assert(!c.refresh.busy() && refill()==(refuse?"1 KF / Done":"2 KF / Done"));
        auto frozen=refill();
        t.refuse=false;c.enqueue(t.loc,{0,1,0},8100,false,true);
        step(8100);step(8120);assert(refill()==frozen);
        press("Refresh Nearby Birds");step(8200);assert(refill()=="0 KF / Clearing");
        heronPools.verified=0;
    }
    puts("PASS combined refill count, duplicate scans, departed bird, final async success/refusal, later ambient spawn and reset");
    t=Test{};c={};t.waterbirds=4;t.mission=true;t.list.count=0;
    press("Refresh Nearby Birds");step(10);
    assert(!t.deleteCalls && c.refresh.before.empty());
    c={};t.population=9;t.mission=false;press("Refresh Nearby Birds");step(20);
    assert(!t.deleteCalls && c.refresh.before.empty());
    t=Test{};c={};t.list.count=0;t.denyDelete=true;c.flight.remember(t.kf,true);
    press("Refresh Nearby Birds");step(10);step(320);
    assert(t.deleteCalls==1 && t.deferred==1 && t.released==1 && !c.refresh.removed);
    step(330,false);assert(!c.refresh.busy());
    puts("PASS all nearby birds, mixed species, duplicates, mission/tool/manual exclusions, rejected delete and native refill");
    t=Test{};c={};t.list.count=0;
    std::vector<Respawn::Bird> group{{{10,20},t.egret},{{11,21},t.glossy}};
    c.habitat.random.seed(818);
    const auto available=[](const shore::Point& point){return shore::dry(point.at);};
    const auto record=[](const shore::Point& point){assert(&point==perchFixture);};
    auto attempt=[&](U now){c.habitat.sample(now,t.player,{},group,c.flight,available,record);};
    t.pond=[](V,float& z){z=3;return true;};
    attempt(1);assert(!c.habitat.rolls);
    t.pond=nullptr;
    assert(Habitat::rateIndex.load()==Habitat::standard);
    U successes=0;
    for(U i=0;i<2000;++i) {
        c.habitat.reset(i);
        attempt(i);attempt(i+1000);
        assert(c.habitat.rolls==1 && c.habitat.wins==1);
        c.habitat.reset(i);
        c.habitat.sample(i,t.player,{},{},c.flight,available,record);
        assert(c.habitat.rolls==1);
        successes+=c.habitat.wins;
    }
    assert(successes>790 && successes<930);
    assert(reg.notify_int(rows[0].handle,1));
    successes=0;
    for(U i=0;i<2000;++i) {
        c.habitat.reset(i);attempt(i);
        successes+=c.habitat.wins;
    }
    assert(successes>900 && successes<1100);
    for(U index=0;index<std::size(Habitat::rates);++index) {
        assert(reg.notify_int(rows[0].handle,index));
        const U rate=Habitat::rates[Habitat::rateIndex.load()];
        for(U size:{2u,4u,7u}) {
            U wins=0;
            for(int n=0;n<20000;++n) wins+=Habitat::draw(c.habitat.random,size,rate);
            assert(std::abs(wins/20000.f-std::min(1.f,rate/(2.f*size)))<.015f);
            if(rate>=2*size) assert(wins==20000);
        }
    }
    assert(reg.notify_int(rows[0].handle,Habitat::standard));
    puts("PASS 3x default, 9 live rate settings, 100% egret and 3/7 without a flock");
    c.habitat.reset(0);c.flight.remember(t.kf,false);
    attempt(2);assert(!c.habitat.rolls);
    c.flight.birds.clear();
    c.samplePerches(100,t.player,{},group,false);
    assert(c.jobs.size()==1 && c.jobs.front().home==perchFixture);
    c.spawnTick(100,t.player,0);c.spawnTick(120,t.player,0);
    assert(c.flight.wild(t.kf) && c.flight.owns(t.kf) && t.visible && !t.exits && !c.locator.tracking);
    attempt(430);assert(c.habitat.rolls==1 && std::strstr(c.habitat.info,"Native 0 | Mod 1"));
    assert(c.habitat.created==1 && natural().starts_with("1 nearby"));
    c.markRefresh=true;c.markerStart=100;
    c.trackWild(t.player,{},500);
    assert(c.locator.tracking && c.locator.target==t.kf);
    c.trackWild(t.player,{},60100);
    assert(!c.markRefresh && !c.locator.tracking);
    auto& wetland=c.flight.birds.front();
    assert(wetland.home==perchFixture);
    wetland.home=nullptr; // The following checks simulate departure from a perch.
    auto origin=wetland.water;
    assert(!LowFlight::returnToWater(wetland,origin,900));
    V distant=origin;distant.x+=15.f;
    assert(LowFlight::returnToWater(wetland,distant,1100));
    assert(t.exits==1 && dist(t.destination,origin)<.51f);
    assert(LowFlight::returnToWater(wetland,distant,1500) && t.exits==1);
    t.flee=true;
    assert(!LowFlight::returnToWater(wetland,distant,2400));
    assert(!c.flight.lookout({},2400).valid());
    t.flee=false;
    assert(c.flight.lookout({},2410)==t.kf && !c.flight.lookout({},2550).valid());
    puts("PASS wild territory return, perch retry, disturbance and refresh locator expiry");
    c.refresh.begin(60200,t.player,{},c.flight);
    assert(t.removed&(1u<<3));
    puts("PASS 2000 habitat rolls, duplicate and submerged-site suppression, native priority, wild AI, separate counts, refresh");
    assert(reg.invoke_toggle(row("More Tools").handle,false) && panel.refresh(c));
    assert(reg.snapshot_items(menu::id).size()==13);
    t=Test{};c={};t.ground=true;t.groundZ=3.25f;t.water=false;t.list.count=1;
    assert(reg.invoke_toggle(row("Animation Preview").handle,true) && panel.refresh(c));
    assert(row("Animation").options.size()==std::size(clips::groups));
    U now=2000,played=0;
    for(U g=0;g<std::size(clips::groups);++g) {
        auto group=clips::groups[g];
        assert(reg.notify_int(row("Animation").handle,g) && panel.refresh(c));
        assert(row("Variant").options.size()==group.count);
        for(U v=0;v<group.count;++v) {
            auto m=group.items[v];
            assert(row("Variant").options[v]==std::to_string(v+1));
            assert(reg.notify_int(row("Variant").handle,v));
            press("Play Once");step(now);
            if(!played) {step(now+=16);t.list.count=2;}
            step(now+=16);
            assert(t.spawn==1 && previewEntity==t.kf && !t.wildAllowed && t.blockedEvents && t.collisionOff);
            assert(t.oneShot && clips::same(m,t.active) && t.starts==++played && c.preview.state==Preview::Playing);
            assert(t.loc.z==5.25f && t.loc.y==4.f && !bird(t.kf,true) && !Respawn::ambient({t.kf,model},t.player,{},c.flight));
            t.loc.z=0;
            step(now+=m.ms+100);step(now+=500);
            assert(t.starts==played && t.loc.z==5.25f && c.flight.birds.empty() && !c.flight.natural.count);
            assert(row("Playback").info_text.ends_with("Done"));
        }
    }
    assert(played==84 && !t.fishRequests && !t.exits);
    press("Remove Preview");step(++now);
    assert(t.deleteCalls==1 && !previewEntity.valid() && !t.blockedEvents && t.wildAllowed && !t.collisionOff);
    assert(t.requests==t.releases);
    t=Test{};c={};t.list.count=1;
    press("Play Once");step(++now);
    assert(!t.spawn && row("Playback").info_text.ends_with("No ground"));
    t.ground=true;t.holdSpawn=true;
    press("Play Once");step(++now);
    press("Remove Preview");step(++now);
    t.holdSpawn=false;step(++now);
    assert(!t.starts && !previewEntity.valid() && t.deleteCalls==1 && c.jobs.empty());
    assert(reg.invoke_toggle(row("Animation Preview").handle,false) && panel.refresh(c));
    assert(commands.exchange(0)==ClearPreview);
    puts("PASS all 84 preview clips, 2 m pin, one-shot replay, AI isolation, remove and async cancellation");
    t=Test{};c={};t.dying=true;t.water=false;
    c.flight.remember(t.kf,true);
    step(++now);step(++now);
    assert(t.starts==1 && clips::same(t.active,clips::Death[0]) && !t.moves);
    t.dead=true;step(now+=120);
    assert(t.starts==1 && c.flight.birds.empty());
    puts("PASS dying pose once, no steering or control over dead birds");
    panel.detach(api);assert(reg.submenu_count()==0 && !reg.invoke_action(rows[1].handle));
    t=Test{};
    puts("PASS VISE menu registry, rollback, rapid clicks, concurrent hunts, model loading, retry, refusal, timeout, call, log, hunt, stop and unload");
}
#endif
static void testDiscovery() {
    auto mock=[] {
        DiscoveryName d;
        d.ui.ctx=&t;
        d.ui.text_set=[](void* ctx,U id,const char* words) {
            assert(ctx==&t && id==0x2EB683EAu);
            ++t.sets;
            if(t.labelResult==VISE_OK) t.shown=words;
            return t.labelResult;
        };
        d.ui.text_clear=[](void* ctx,U id) {
            assert(ctx==&t && id==0x2EB683EAu);
            ++t.clears;
            return vise_status_t(VISE_OK);
        };
        return d;
    };
    auto d=mock();
    t.stockName="";
    d.tick(0);d.tick(500);
    assert(t.reads==1 && !t.sets);
    t.stockName="麻雀";t.labelResult=VISE_ERR_UNAVAILABLE;
    d.tick(1000);
    assert(!d.registered && t.sets==1);
    t.labelResult=VISE_OK;
    d.tick(2000);d.tick(3500);
    assert(d.registered && t.sets==2 && !std::strcmp(t.shown,"普通翠鸟"));
    d.clear();d.clear();assert(t.clears==1);
    t=Test{};d=mock();t.stockName="House Sparrow";
    d.tick(0);
    assert(d.registered && !std::strcmp(t.shown,"Common Kingfisher"));
    d.clear();
    t=Test{};d=mock();t.labelResult=VISE_ERR_INVALID_ARG;
    d.tick(0);d.tick(1000);d.clear();
    assert(!t.shown && t.sets==1 && !t.clears);
    t=Test{};
    puts("PASS discovery label: delayed load, retry, Chinese, English, conflict and unload");
}
}
static void testFeeding() {
    using namespace kf;
    MealTiming timing{};
    timing.start(173);
    std::minstd_rand rng(173);
    bool seen[61]{};
    for(int i=0;i<4096;++i) {
        float ratio=drawFishRatio(rng);
        assert(ratio>=.5f && ratio<=1.1f);
        seen[int(std::round(ratio*100))-50]=true;
    }
    for(bool size:seen) assert(size);
    U hit=MealTiming::timeAt(hits[0]);
    auto bite=[](Feeding::Prey prey) {
        const auto axis=Feeding::tailAxis(prey.rotation);
        float d=Feeding::bite*prey.scale;
        return V{prey.origin.x+d*axis.x,prey.origin.y+d*axis.y,prey.origin.z+d*axis.z};
    };
    auto at=[&](int dt){return Feeding::sample(timing,hit+dt);};
    for(U dt:{16u,33u,50u}) {
        float peak=0;
        for(U ms=0;ms<600;ms+=dt) {
            const auto kick=FishKick::flight(ms);
            peak=std::max(peak,std::hypot(kick.sweep,kick.lift));
        }
        assert(peak>.42f);
        U start=0,end=hit;
        float previous=1.f;
        for(unsigned i=0;i<4;++i) {
            peak=0;
            for(U ms=start;ms<end;ms+=dt) {
                const auto kick=FishKick::perched(timing,ms);
                const float motion=std::hypot(kick.sweep,kick.lift);
                if(end-ms<100 || (i && ms-start<380)) assert(motion==0);
                peak=std::max(peak,motion);
                const auto pose=Feeding::sample(timing,ms);
                assert(dist(bite(pose.prey({1,2,3},{0,1,0},1)),{1,2,3})<.00001f);
            }
            assert(peak>.05f && peak<previous);
            previous=peak;
            start=end;
            if(i<3) end+=timing.interval(i);
        }
        for(U ms=end;ms<timing.length;ms+=dt) {
            const auto kick=FishKick::perched(timing,ms);
            assert(!kick.sweep && !kick.lift);
        }
    }
    puts("PASS fish struggles from capture, fades at each impact, stays still through swallowing");
    for(unsigned i=0;i<4;++i) {
        if(i) hit+=timing.interval(i-1);
        for(int pct=50;pct<=110;++pct) {
            const float ratio=pct/100.f;
            const auto pose=Feeding::sample(timing,hit,ratio);
            const float z=(meal[LAND].z+Feeding::gripZ)*std::cos(pose.roll)*std::cos(pose.tilt)
                +(meal[LAND].y-6.f+Feeding::gripY)*std::sin(pose.tilt);
            assert(std::abs(z-Feeding::nose*ratio*std::sin(pose.tailLift))<.00001f);
            auto prey=pose.prey({1,2,3},{0,1,0},1);
            assert(prey.scale==ratio && dist(bite(prey),{1,2,3})<.00001f);
        }
        const int sign=i==3?-1:1;
        assert(at(-480).tilt>.1f && at(-300).tilt==0);
        assert(at(-100).tilt>.69f && at(-100).side*sign<-.80f);
        assert(at(0).tilt<-.74f && at(0).side*sign>.88f);
        assert(at(-20).tilt-at(0).tilt>1.35f*(at(-80).tilt-at(-60).tilt));
        assert(at(0).contactWeight==1 && at(50).contactWeight==1);
        const float gripHeight=(meal[LAND].z*std::cos(at(0).roll)+Feeding::gripZ)*std::cos(at(0).tilt)
            +(meal[LAND].y-6.f+Feeding::gripY)*std::sin(at(0).tilt);
        assert(std::abs(gripHeight-Feeding::nose*std::sin(at(0).tailLift))<.003f);
        assert(at(0).sweep*sign<0 && at(46).sweep*sign>0);
        for(int dt=0;dt<=60;++dt) assert(at(dt).tilt<-.59f);
        assert(at(180).tilt>at(70).tilt && at(380).tilt==0);
    }
    assert(at(570).turn==.42f && at(820).turn==1.f);
    for(auto [a,b]:{std::pair{810,1360},{1660,2260},{2480,3130}}) {
        for(int ms=a;ms<=b;++ms) {
            assert(at(ms).advance==at(a).advance && at(ms).tilt==at(a).tilt);
            assert(!at(ms).consumed);
        }
    }
    assert(at(900).advance<at(1800).advance && at(1800).advance<at(2600).advance && at(2600).advance<at(3300).advance);
    assert(timing.clipTime(timing.length-1)==MealTiming::playMs-1);
    assert(timing.clipTime(timing.length)==MealTiming::playMs);
    int previousFinish=0;
    for(int pct=50;pct<=110;++pct) {
        const float ratio=pct/100.f;
        float previousTail=Feeding::tail*ratio;
        int finish=0;
        int holds[3]{};
        for(int ms=400;ms<=3400;++ms) {
            const auto clock=Feeding::swallowClock(float(ms),ratio);
            holds[0]+=clock==810;holds[1]+=clock==1110;holds[2]+=clock==1330;
            auto pose=Feeding::sample(timing,hit+ms,ratio);
            auto prey=pose.prey({},{0,1,0},1.f);
            if(!pose.advance) {
                assert(prey.scale==ratio && dist(bite(prey),{})<.00001f);
                continue;
            }
            assert(prey.scale>0 && prey.scale<=ratio);
            if(pose.turn<1) continue;
            const float tip=bite(prey).y+Feeding::tail*prey.scale;
            assert(tip<=previousTail+.00001f && bite(prey).y-Feeding::nose*prey.scale>=-Feeding::depth-.00001f);
            if(pose.consumed) assert(tip<-.0419f);
            if(tip<-.0419f && !finish) finish=ms;
            previousTail=tip;
        }
        assert(holds[0]>=550 && holds[1]>=600 && holds[2]>=650);
        assert(finish>previousFinish && finish<3400);
        assert(Feeding::swallowClock(float(timing.length-hit),ratio)>1910);
        float lastTilt=1.f;
        for(int ms=400;ms<=5100;++ms) {
            const auto pose=Feeding::sample(timing,hit+ms,ratio);
            if(!pose.consumed) continue;
            assert(pose.side==0 && pose.roll==0 && pose.tilt>=0 && pose.tilt<=lastTilt);
            lastTilt=pose.tilt;
        }
        assert(lastTilt==0);
        previousFinish=finish;
    }
    puts("PASS 61 fish sizes, fixed grip, nose contact, swallow and smooth return to rest without shaking");
    for(float scale:{1.f,10.f}) {
        V grip{1,2,3},out{0,.8f,.6f};
        float prev=0;
        for(int ms=800;ms<=3400;++ms) {
            auto p=at(ms);
            auto f=p.prey(grip,out,scale);
            auto r=f.rotation;
            V axis{std::cos(r.y)*std::cos(r.z),std::cos(r.y)*std::sin(r.z),-std::sin(r.y)};
            assert(dist(axis,out)<.001f);
            float along=((bite(f).y-grip.y)*out.y+(bite(f).z-grip.z)*out.z)/scale;
            float tip=along+Feeding::tail*f.scale/scale;
            assert(std::abs(tip-(Feeding::tail-p.advance))<.00001f);
            assert(along-Feeding::nose*f.scale/scale>=-Feeding::depth-.00001f);
            if(ms>800) assert(tip<=prev+.00001f && prev-tip<.0007f);
            prev=tip;
        }
        assert(prev<-.0419f);
    }
    puts("PASS strike timing, side change, rebound, head-first gulps and continuous tail at 1x/10x");
}
int main() {
    using namespace kf;
    vise_host_api_v1 api{};api.invoke_native=fake;api.log=quiet;game::host=&api;
    api.emit_event=[](void*,vise_str_view_t name,vise_str_view_t payload,U) {
        assert(std::string_view(name.data,name.len)=="kingfisher:perches");
        mapPayload.assign(payload.data,payload.len);
        return vise_status_t(VISE_OK);
    };
    assert(std::count_if(shore::sites.begin(),shore::sites.end(),[](auto& p){return p.high;})==2698);
    assert(std::is_sorted(shore::sites.begin(),shore::sites.end(),[](auto& a,auto& b){return a.at.x<b.at.x;}));
    {
        shore::Map map;
        t.playerAt={-3389.02f,5002.06f,21.72f};
        assert(shore::nearby(t.playerAt,500.f).empty());
        map.update(50,true,t.player);
        assert(map.choices.empty() && mapPayload.empty() && std::strcmp(shore::mapInfo,"Off")==0);
        shore::mapMode=2;
        map.update(100,true,t.player);
        assert(map.choices.size()==7946 && std::abs(map.choices.front().d-587.3f)<.1f);
        assert(std::count(mapPayload.begin(),mapPayload.end(),'[')==25);
        shore::mapMode=1;
        map.update(200,true,t.player);
        assert(map.choices.size()==2698 && std::abs(map.choices.front().d-726.7f)<.1f);
        assert(std::count(mapPayload.begin(),mapPayload.end(),'[')==25);
        map.update(300,false,t.player);assert(mapPayload=="[]");
        shore::mapMode=0;t.playerAt={};
        puts("PASS default Off, 24 shoreline markers beyond 500 m, elevated filter and clear");
    }
    shore::sites=perchFixture;
    testFeeding();
    testDiscovery();
#ifdef KF_MENU_TEST
    testMenu();
#endif
    Controller c;
    auto tick=[&](U now,U cmd=0){c.tick(now,t.player,true,cmd);};
    {
        // Use the shipped shoreline index independently of the synthetic fixture.
        shore::sites=shore::atlas;
        const auto nearBank=shore::nearby({-2645.9f,7649.8f,61.1f},50.f);
        assert(nearBank.size()==3);
        for(auto h:nearBank) {
            assert(h.point->waterCount==8);
            const auto water=h.point->water[0];
            assert(std::abs(water.z-56.4f)<.01f && dist(water,h.point->at)<25);
        }
        t.pond=[](V at,float& z){z=56.4f;return std::abs(at.z-z)<3.f;};
        t.ground=true;t.groundZ=56.4f;
        assert(c.testLane(*nearBank[0].point,{-2645.9f,7649.8f,61.1f},1));
        assert(c.plan.mapped==1 && c.plan.measured==1);
        t.groundZ=58;
        assert(!c.testLane(*nearBank[0].point,{-2645.9f,7649.8f,61.1f},1) && c.plan.land==1);
        t.ground=false;t.water=false;t.pond=nullptr;
        assert(!c.testLane(*nearBank[0].point,{-2645.9f,7649.8f,61.1f},1) && c.plan.measured==2);
        shore::sites=perchFixture;c={};t=Test{};
        puts("PASS mapped water at three banks, water-level probe, dry land and missing water readings");
    }
    for(int blocked=0;blocked<2;++blocked) {
        t.projected=blocked;if(blocked) shore::sites={};
        tick(1000,TestHunt);
        for(U now=1016;now<3500 && c.mode!=Mode::Idle;now+=16) tick(now);
        assert(c.mode==Mode::Idle && !t.spawn && !t.fishRequests && !t.starts);
        c={};t=Test{};
    }
    shore::sites=perchFixture;
    t.list.count=1; // The fake entity handle is unavailable until the create task returns.
    Habitat::rateIndex=8;
    shore::sites={};
    c.samplePerches(950,t.player,{},{{{10,20},t.egret}},false);
    assert(c.jobs.empty() && !c.habitat.rolls);
    shore::sites=perchFixture;
    t.projected=false;
    c.samplePerches(1000,t.player,{},{},false);
    assert(c.jobs.size()==1 && c.jobs.front().home==perchFixture && c.jobs.front().wild);
    c.samplePerches(1001,t.player,{},{},false);
    assert(c.jobs.size()==1 && c.habitat.rolls==1);
    Habitat::rateIndex=Habitat::standard;
    for(U now=1016;now<3000;now+=16) tick(now);
    assert(t.spawn==1 && c.flight.wild(t.kf) && c.staying && c.automatic && !t.exits && t.rays==0);
    assert(dist(c.branch.base,perchFixture[0].at)<.001f && dist(t.loc,t.spawnAt)<.001f);
    puts("PASS off-screen winner without waterbirds spawned on a free native perch, held pose and started watch");
    c={};t=Test{};t.list.count=1;t.perch=false;
    static constexpr shore::Point highBank[]={{{0,12,8.9f},0x03006886,false}};
    shore::sites=highBank;
    t.playerAt=t.eye={0,0,9};
    t.pond=[](V at,float& z){z=0;return at.y>=47 && at.y<=53;};
    tick(1000,SpawnPerched);tick(1016);tick(1032);
    assert(t.spawn==1 && c.flight.birds.front().home==highBank);
    tick(1100,TestHunt);
    for(U now=1116;now<41000 && !c.staying;now+=16) tick(now);
    assert(c.staying && c.meals==1 && t.spawn==1 && !t.exits && dist(c.branch.base,highBank[0].at)<.01f);
    assert(c.location.base.y>=47 && c.location.base.y<=53 && !c.location.base.z);
    const auto firstWater=c.location;
    tick(41000,TestHunt);
    assert(c.plan.checks==1 && dist(c.location.base,firstWater.base)<.001f);
    for(U now=41016;now<49000 && c.launches<2;now+=16) tick(now);
    assert(c.launches==2 && t.spawn==1);
    tick(49000,StopTest);
    puts("PASS 8.9 m bank, water over 35 m away, perched bird reuse, complete return and repeat");
    c={};t=Test{};t.list.count=1;t.perch=false;
    t.playerAt=t.eye={0,6,9};
    t.pond=[](V at,float& z){z=0;return at.y>=49 && at.y<=54;};
    c.flight.settle(t.kf,{0,12,1.65f},1000,highBank,{0,1,0});
    for(U now=1000;now<43000 && !c.launches;now+=32) tick(now);
    assert(c.launches && c.location.base.y>=49 && c.watch.outbound);
    puts("PASS autonomous 40 m water search");
    shore::sites=perchFixture;
    c={};t=Test{};
    debugScale.enabled=true;debugScale.owned=1;debugScale.next=~ULONGLONG{};
    t.rigScale=10;
    tick(1000,TestHunt);
    bool sawStart=false,sawCatch=false,sawOutbound=false,interrupted=false;
    bool takeoff=false,accelerate=false,hover=false,plunge=false,landing=false;
    for(U now=1016;now<32000;now+=16) {
        if(now>20000) t.sway=.10f;
        if(c.swallowed && !c.staying && !interrupted) {t.playing=false;interrupted=true;}
        tick(now);
        takeoff|=t.active.dict==clips::Takeoff[0].dict;
        accelerate|=t.active.dict==clips::Accelerate[0].dict;
        hover|=clips::same(t.active,clips::Flutter[0]);
        plunge|=clips::same(t.active,clips::Flap[2]);
        landing|=clips::same(t.active,clips::Landing[0]);
        if(c.opening) {
            assert(!t.fishRequests && dist(t.spawnAt,t.loc)<.001f && std::cos(t.spawnYaw)<-.99f);
            sawStart=true;
        }
        if(c.current.dict==seek.dict) {
            assert(sawStart && !t.fishRequests && clips::same(t.active,c.activeClip));
            sawOutbound=true;
        }
        if(c.current.dict==hunt.dict && c.caught) {
            assert(!c.whistle.caller.valid());
            assert(sawOutbound && t.fishScale==10*c.fishRatio && !std::strcmp(c.lastCatch,"Caught 10x"));
            if(!sawCatch) {
                assert(std::abs(dist(t.bitePoint(),t.loc)-.61965f)<.002f);
                t.bones=true;
            } else assert(std::abs(t.bitePoint().y-t.loc.y-.43416f)<.001f && std::abs(t.bitePoint().z-t.loc.z-.23386f)<.001f);
            sawCatch=true;
        }
    }
    assert(takeoff && accelerate && hover && plunge && landing);
    assert(clips::same(clips::flight({seek.dict,seek.clip,5000},2550,true,0).m,clips::Bound[0]));
    assert(sawCatch && c.staying && c.meals==1 && c.successes==1 && !t.exits && t.spawn==1);
    assert(interrupted && t.pins==1 && t.unpins==1 && !t.pinned && c.pinChecked && !c.pinFallback);
    assert(c.whistle.voice==Voice::Sing && c.whistle.count>=2);
    assert(std::cos(t.heading)<-.99f && std::abs(t.loc.z-t.spawnAt.z)<.002f);
    assert(std::hypot(t.loc.x-t.spawnAt.x,t.loc.y-t.spawnAt.y)<.002f && !t.prop);
    t.perch=false;
    for(U now=32000;now<33600;now+=16) tick(now);
    assert(!c.relocating && c.staying && c.lastGrip && (t.active.dict==rest.dict || t.active.dict==clips::Perch[1].dict));
    t.perch=true;
    for(U now=33600;now<38000;now+=16) tick(now);
    assert(c.staying && c.lastGrip && c.meals==1 && c.successes==1 && !t.exits);
    tick(38000,StopTest);assert(!t.playing && !t.pitch && t.releases==std::size(motions) && c.mode==Mode::Idle);
    debugScale={};c={};t=Test{};
    puts("PASS visible branch only, facing player, 10x fish, same branch, feeding, sustained grip and Stop Test");
    t.bones=t.missPin=true;
    // Cover the longest possible three random gaps. Stop at the fourth
    // impact before the first gulp can move the prop away from the grip.
    const U lastHitLimit=1000+hunt.ms+carry.ms+MealTiming::timeAt(hits[0])+3*MealTiming::maxGap+1000;
    for(U now=1000;now<lastHitLimit && c.strikes<4;now+=16) {
        tick(now);
        if(c.strikes) {
            assert(c.pinFallback && !t.pinned);
            assert(t.fishScale==c.fishRatio && t.fishScale==t.initialScale);
            assert(std::abs(t.bitePoint().y-t.loc.y-.04342f)<.001f);
        }
    }
    assert(t.pins==1 && t.unpins==1 && c.strikes==4);
    for(U dt:{16u,33u,50u,83u}) {
        c={};t=Test{};t.bones=t.rotateBones=t.missPin=true;
        unsigned blows=0;
        for(U now=1000;now<lastHitLimit && blows<4;now+=dt) {
            tick(now);
            if(c.strikes==blows) continue;
            ++blows;
            V tip{};
            assert(c.levelGrip.y>.04f && c.bill(tip) && dist(tip,t.bitePoint())<.0001f);
            const auto axis=Feeding::tailAxis(t.fishRotation);
            const float head=t.fish.z-axis.z*(Feeding::nose-Feeding::bite)*t.fishScale;
            assert(std::abs(head-c.branch.base.z)<.0001f);
        }
        assert(blows==4);
    }
    puts("PASS live rotating bill pivot and fish nose at foot level across 16, 33, 50 and 83 ms ticks");
    c={};t=Test{};t.water=false;t.air=false;t.ground=true;
    t.groundZ=0;
    t.loc={0,6+path[std::size(path)-1].y,.08f};
    for(U now=1000;now<9800;now+=16) tick(now);
    assert(c.automatic && c.staying && !t.fishRequests && !t.exits && c.lastGrip);
    assert(c.whistle.voice==Voice::Sing && (t.active.dict==rest.dict || t.active.dict==clips::Perch[1].dict));
    tick(9816,Perch);
    assert(c.debug && !c.automatic && c.perchOnly);
    c={};t=Test{};
    puts("PASS live bill fallback during four strikes, automatic ground-to-branch transfer and manual override");
    t.velocity={};t.water=false;t.loc.z=2.1f;
    for(U now=1000;now<3800;now+=100) tick(now);
    assert(c.automatic && c.perchOnly && !t.fishRequests);
    c={};t=Test{};
    puts("PASS unsupported idle bird seeks native site instead of hovering indefinitely");
    const auto& tail=path[std::size(path)-1];
    t.loc={0,6+tail.y+4,tail.z+.85f};
    PerchSearch::SupportProbe probe;
    t.leavesOnly=true;
    probe.begin(t.kf,t.loc,.12f);assert(probe.unsupported() && probe.ray.leaf());
    t.leavesOnly=false;
    probe.begin(t.kf,t.loc,.12f);assert(!probe.unsupported() && probe.ray.support());
    t=Test{};
    puts("PASS leaf-only contact triggers recovery and solid wooden support remains eligible");
    t.submerged=true;tick(1000);tick(1400);
    assert(t.velocity.z>2 && t.exits==1 && !t.fishRequests && !c.whistle.count);
    c={};t=Test{};
    t.velocity={};t.air=false;
    const auto& end=path[std::size(path)-1];
    t.loc={0,6+end.y+4,end.z+.85f};
    const V home=t.loc;
    for(U now=1000;now<6000;now+=16) tick(now);
    assert(c.staying && c.automatic && c.watch.wait>=7000 && c.watch.wait<=15000);
    assert(!t.spawn && !t.fishRequests && !t.exits && dist(home,t.loc)<.09f);
    const U readyAt=c.watch.since+c.watch.wait;
    t.blocked=true;
    U now=6000;
    for(;now<readyAt+1350;now+=16) tick(now);
    assert(c.watch.attempt>0 && !t.fishRequests && !t.exits && c.staying);
    t.blocked=false;
    for(;now<readyAt+35000 && !c.meals;now+=16) tick(now);
    assert(c.meals==1 && c.successes==1 && c.staying && !t.exits && !t.spawn && t.fishRequests==1);
    assert(c.watch.wait>=30000 && c.watch.wait<=50000 && dist(home,t.loc)<.09f);
    const U again=c.watch.since+c.watch.wait;
    for(;now<again;now+=16) tick(now);
    assert(t.fishRequests==1 && c.staying && !t.exits);
    for(;now<again+30000 && c.meals<2;now+=16) tick(now);
    assert(c.meals==2 && c.launches==2 && c.successes==2 && t.fishRequests==2 && !t.prop);
    assert(c.staying && !t.exits && !t.spawn && dist(home,t.loc)<.09f);
    t.flee=true;tick(now);
    assert(c.mode==Mode::Idle && !t.playing && !c.automatic && t.releases==std::size(motions));
    puts("PASS water escape, existing perch, blocked approach, two autonomous hunts, same perch and disturbance");
    c={};t=Test{};
    const auto right=mixCall({4,0,0},{},0),left=mixCall({4,0,0},{},3.14159265f);
    assert(right.right>right.left && left.left>left.right);
    assert(mixCall({0,4,0},{},0).left>mixCall({0,25,0},{},0).left);
    assert(!mixCall({0,42,0},{},0).right && !mixCall({NAN,0,0},{},0).left);
    t.water=false;t.list.count=1;tick(600);assert(!c.whistle.count);
    t.list.count=2;t.mission=true;tick(1200);assert(!c.whistle.count);
    t.mission=false;t.submerged=true;tick(1800);assert(!c.whistle.count);
    t.submerged=false;t.air=false;tick(2400);
    assert(!c.whistle.caller.valid() && !c.whistle.count);
    t.air=true;tick(3000);assert(c.whistle.count==1 && c.whistle.voice==Voice::Call);
    t.submerged=true;tick(3010);assert(!c.whistle.caller.valid());
    t.submerged=false;tick(4000);assert(c.whistle.count==1);
    tick(29000);assert(!c.whistle.caller.valid() && c.whistle.count==1);
    t.air=false;tick(29400);t.air=true;
    tick(30000);assert(c.whistle.caller==t.kf && c.whistle.count==2);
    c.tick(30050,t.player,false,0);assert(!c.whistle.caller.valid());
    c={};t=Test{};tick(1000);tick(1020);tick(1040);
    assert(c.mode==Mode::Playing && !c.whistle.caller.valid());
    tick(2060);assert(!c.whistle.caller.valid() && c.whistle.count==1);
    static_assert(duration(Voice::Sing)==890 && duration(Voice::Call,2)==535 &&
                  duration(Voice::Call,3)==805 && duration(Voice::Call,4)==1090);
    Whistle w;
    w.start(t.kf,t.loc,1000,Voice::Sing,false);
    assert(w.caller==t.kf && w.interval>=14000 && w.interval<=26000);
    w.update(1889,true,t.kf);assert(w.caller.valid());
    w.update(1890,true,t.kf);assert(!w.caller.valid());
    w.start(t.kf,t.loc,1900,Voice::Sing,false);assert(w.count==1);
    w.start(t.kf,t.loc,5500,Voice::Call,false);
    assert(w.caller.valid() && w.voice==Voice::Call && w.count==2);
    w.cadence.seed(2026);
    U lengths=0;
    for(U i=0;i<48;++i) {
        assert(w.caller.valid() && w.notes>=2 && w.notes<=4);
        lengths|=1u<<w.notes;
        const U end=w.started+duration(w.voice,w.notes);
        w.update(end-1,true,{});assert(w.caller.valid());
        w.update(end,true,{});assert(!w.caller.valid());
        w.start(t.kf,t.loc,end+10,Voice::Call,false);
    }
    assert(lengths==28);
    puts("PASS one rapid 2-4 whistle burst per takeoff, cutoff and re-arm");
    puts("PASS flight Call, perched Sing, separate recordings and timing, silent ground, water, hover and catch");
    c={};t=Test{};
    t.list.count=1;tick(1000);
    t.list.count=2;t.water=false;tick(1600);t.water=true;
    t.ground=true;tick(2200);t.ground=false;
    t.mission=true;tick(2800);t.mission=false;t.air=false;tick(3400);t.air=true;
    assert(!t.requests && !t.spawn && !t.moves);
    shore::sites={};t.collisionOff=true;
    for(U now=4000;now<10000;now+=16) tick(now);
    assert(!t.spawn && t.starts>=4 && t.moves>130 && t.lowest>=-.151f && t.lowest<-.147f);
    assert(t.entered && t.exited && t.collisionOff && t.lowestPitch< -1.45f && !t.pitch);
    puts("PASS collidable dive through waterline, signed velocity and restored collision state");
    assert(c.successes==1 && !c.meals && t.deletes==1 && !t.prop && t.releases==std::size(motions) && t.exits==1);
    const U finalStarts=t.starts;tick(10500);assert(t.starts==finalStarts && std::abs(t.destination.z-2.4f)<.01f);
    c={};t=Test{};t.list.count=1;
    shore::sites=perchFixture;
    key(nullptr,'K',1,VISE_KEY_MOD_CTRL|VISE_KEY_MOD_SHIFT|VISE_KEY_MOD_REPEAT);
    assert(!commands.load());
    key(nullptr,'K',1,VISE_KEY_MOD_CTRL|VISE_KEY_MOD_SHIFT);
    tick(1000,commands.exchange(0));tick(1010);assert(c.mode==Mode::Finding && !t.starts);
    t.list.count=2;t.mission=true;
    for(U now=1020;now<5100;now+=16) tick(now);
    assert(t.spawn==1 && t.starts && c.debug && c.fish.valid());
    t.flee=true;tick(5110);assert(!t.prop && !t.playing && !t.exits && t.releases==std::size(motions));
    c={};t=Test{};t.loaded=false;tick(1200);tick(5800);assert(!t.starts && t.releases==std::size(motions));
    c={};t=Test{};t.delayed=true;tick(1000);tick(1020);tick(1040);
    t.dead=true;tick(1080);t.prop=true;tick(1210);assert(t.deletes==1 && !t.exits);
    puts("PASS automatic capture, sparrow/mission/shore exclusions, cooldown, debug spawn, interruption, delayed prop and load failure");
    for(unsigned dt : {16u,33u,50u}) {
        c={};t=Test{};
        unsigned impacts=0;
        U previous=0;
        for(U now=1000;now<29600;now+=dt) {
            tick(now);
            if(c.current.dict==eat.dict) {
                assert(!c.whistle.caller.valid());
                if(c.strikes!=impacts) {
                    assert(c.strikes==impacts+1);
                    if(previous) {
                        U gap=c.mealTiming.interval(impacts-1);
                        assert(std::abs(int(gap)-int(MealTiming::gaps[impacts-1]))<=MealTiming::jitter[impacts-1]);
                        assert(std::abs(int(now-previous)-int(gap))<=int(dt));
                    }
                    previous=now;
                    impacts=c.strikes;
                }
                assert(c.swallowed!=t.prop);
                if(c.swallowed) assert(impacts==std::size(hits) && t.deletes==1);
                if(c.mode==Mode::Playing) assert(dist(t.loc,c.branch.base)<.09f);
            }
        }
        assert(t.entered && t.exited && !t.collisionOff);
        assert(t.starts>=3 && t.requests==std::size(motions) && t.headings && !t.exits && c.staying && t.rays && t.fishVisible && !t.velocity.z);
        assert(c.meals==1 && impacts==std::size(hits) && t.fishRequests==1 && !t.prop && t.deletes==1 && !t.releases);
    }
    for(unsigned stop : {4200u,6000u,9800u}) {
        c={};t=Test{};
        for(U now=1000;now<stop;now+=16) tick(now);
        t.flee=true;tick(stop);
        assert(c.mode==Mode::Idle && !t.prop && !t.playing && !t.exits && t.releases==std::size(motions) && t.deletes==1 && !c.meals);
    }
    c={};t=Test{};t.directFish=true;
    for(U now=1000;now<29600;now+=16) {
        t.sway=now>5400 && now<22100?.10f:0.f;
        if(c.lastGrip) {t.loc.z-=.015f;t.velocity.z=-1.f;}
        tick(now);
        if((now>6100 && now<10000) || (now>11200 && now<12300)) {
            assert(c.lastGrip && t.velocity.z==0 && std::abs(c.branch.base.z-c.lastPerch.base.z)<.002f);
            assert(dist(t.loc,c.branch.base)<.09f);
        }
    }
    assert(!t.exits && !t.velocity.z && t.fishVisible && t.deletes==1 && c.meals==1 && c.staying);
    puts("PASS tiger shark, feeding and continued watch at a fixed native point despite simulated sway");
    c={};t=Test{};t.tree=true;
    for(U now=1000;now<29600;now+=16) tick(now);
    assert(c.meals==1 && c.search.detour() && t.lateral>1.f);
    assert(!t.exits && !t.velocity.z && c.staying);
    puts("PASS curved return with prey and sustained grip away from the trunk");
    c={};t=Test{};
    for(U now=1000;now<4300;now+=16) tick(now);
    assert(t.starts>=4 && c.fish.valid());
    t.prop=false;tick(4310);
    assert(c.mode==Mode::Idle && !t.playing && !c.meals && !t.deletes && t.releases==std::size(motions));
    c={};t=Test{};t.delayed=true;
    for(U now=1000;now<3000;now+=16) tick(now);
    t.prop=true;
    for(U now=3000;now<4700;now+=16) tick(now);
    assert(t.starts>=1 && t.deletes==1 && !t.prop && !c.successes && !c.meals);
    assert(c.current.dict==carry.dict && !c.withPrey);
    for(U now=4700;now<12000;now+=16) tick(now);
    assert(t.starts>=2 && c.successes==1 && !c.meals && !t.exits && !t.velocity.z && c.staying);
    static constexpr shore::Point distant[]={{{0,20,1.193f},0x03006886,true,1,{{0,8,0}}}};
    c={};t=Test{};shore::sites=distant;t.directFish=true;
    for(U now=1000;now<29600;now+=16) {
        tick(now);
    }
    assert(dist(c.branch.base,distant[0].at)<.001f);
    shore::sites=perchFixture;
    assert(t.starts>=3 && c.meals==1 && !t.exits && !t.velocity.z && c.staying);
    assert(t.modelRequests==1 && t.modelReleases==1 && !c.pending.waiting);
    puts("PASS second branch search, low exit, empty-bill landing and extended rest");
    c={};t=Test{};c.cooldown=30000;t.loc.z=7;
    tick(1000);
    assert(c.whistle.count==1 && t.exits==1 && t.corrections==1);
    assert(t.velocity.x==1 && t.velocity.y==3 && t.velocity.z<0 && t.destination.z==2.4f);
    t.loc.z=2.5f;tick(2000);tick(3900);assert(c.whistle.count==1 && t.corrections==1);
    t.ground=true;t.water=false;t.loc.z=6;tick(8500);
    assert(c.whistle.count==1 && t.exits==2 && std::abs(t.destination.z-3.4f)<.01f);
    t.air=false;tick(16000);assert(t.exits==2 && c.whistle.count==1);
    puts("PASS water and terrain relative guidance, moving flight calls during cooldown, no perched steering");
    c={};t=Test{};t.eye={0,6,5};c.flight.remember(t.kf,true);
    assert(!sheen::update(c));
    t.bones=true;assert(sheen::update(c) && std::abs(t.glintRange-.058f)<.001f);
    float above=t.glintPower;
    t.eye={0,0,1.2f};assert(sheen::update(c) && t.glintPower<above);
    t.air=false;assert(!sheen::update(c));
    c.subject=t.kf;c.mode=Mode::Playing;c.current=carry;
    t.rigScale=10;assert(sheen::update(c) && std::abs(t.glintRange-.58f)<.001f);
    c.lastGrip=1;assert(!sheen::update(c));c.lastGrip=0;
    t.hour=1;assert(!sheen::update(c));t.hour=12;
    t.submerged=true;assert(!sheen::update(c));t.submerged=false;
    t.projected=false;assert(!sheen::update(c) && t.glints==3);
    puts("PASS 1x/10x dorsal highlight, view response, ambient and scripted flight, dark, water, perch and offscreen exclusion");
    puts("PASS one fish, landing, four strikes, head-first swallow, rest and interruption at three stages");
    return 0;
}
