#define KF_TEST
#undef NDEBUG
#include <cassert>
#include "GrandBirdWatch.cpp"
namespace kf {
static constexpr shore::Point perchFixture[] = {{{0,12.01871138f,1.193f},0x03006886,true,1,{{0,8,0}}}};
static std::string mapPayload;
struct Test {
    uint64_t currentBird=model,propHash=tigerShark;
    uint32_t languageHash=0x137FA7ACu;
    const char* shown=nullptr;
    vise_status_t labelResult=VISE_OK;
    unsigned reads{},sets{},clears{};
    Entity player{1,11},sparrow{2,12},kf{3,13},lure{4,14};
    struct List {uint64_t head;U count,capacity,stride,flags;uint64_t pad[2];Entity items[4];}
        list{0,2,32,16,0,{},{sparrow,kf}};
    U population=6;
    U waterbirds{},removed{},deleteCalls{},radiusScans{},pedLists{};
    bool denyDelete{},newBird{},mixed{};
    U populate{},deferred{},released{},claims{};
    V playerAt{},waypoint{};
    bool routed{},beats{},glide{},frozen{};
    static constexpr uint64_t egret=0x66AF9CE05E7DB99CULL,glossy=0xC9F1FF591AA8C2E2ULL;
    static_assert(offsetof(List,items)==0x28);
    bool dying{},blockedEvents{},wildAllowed=true,oneShot{},delayedStop{},outfitPending{};
    bool water=true,ground=false,mission=false,air=true,loaded=true,playing=false,dead=false,flee=false;
    bool (*pond)(V,float&) = nullptr;
    float groundZ=1.f,animTime{},slope{};
    bool prop=false,delayed=false,submerged=false,directFish=false;
    bool perch=true,tree{},blocked{},leavesOnly{};
    float lateral{};
    float sway{};
    bool collisionOff{},entered{},exited{};
    bool fishVisible{};
    float fishScale{},initialScale{},rigScale=1.f;
    Motion active{};
    float pitch{},lowestPitch{};
    bool bones{},pinned{},missPin{},rotateBones{},robinPose{};
    Site robinFrame{};
    V birdRotation{};
    unsigned pins{},unpins{};
    U rays{},fishRequests{},headings{},jointReads{};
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
    bool firing{},hit{},rabbit{},carcass{},noList{};
    V impact{},rabbitAt{};
    static constexpr uint64_t cottontail=0x11407CE84A6C4684ull,marshRabbit=0x006B6DFC5EEB3E19ull;
    bool visible{},renderReady=true,projected=true,gone{};
    int alpha{};
    U reveals{},glints{},hour=12;
    U skin{},outfitRequests{},outfitReleases{};
    V listener{};
    float glintRange{},glintPower{};
    float camYaw{},camPitch{},spawnYaw{},heading{};
    V eye{};
    U modelRequests{},modelReleases{},retry{};
    U previewDeaths{};
    U requests=0,starts=0,spawn=0,moves=0,deletes=0,exits=0,releases=0;
    float lowest=10;
} t;
}
namespace vise_menu::scarlett {
std::vector<NearbyPedEntry> find_nearby_peds(const natives::Invoker&,vise::NativeHandle player,
        vise::Vec3,float range,size_t maxResults) noexcept {
    auto& t=kf::t;
    if(range==24.f) {
        assert(player.lo==t.player.a && player.hi==t.player.b);
        if(t.rabbit) return {{{2,12},t.cottontail}};
        return {};
    }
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
    assert(kf::speciesModel(id) && !task.active && std::isfinite(heading));
    if(t.retry) {--t.retry;*reason="no_tls_prog";return false;}
    t.currentBird=id;
    t.spawnYaw=heading;task.active=true;task.strong_handle=++t.spawn;t.spawnAt={p.x,p.y,p.z};
    task.holder[0]=task.strong_handle;
    return true;
}
bool is_transient_task_token_reason(std::string_view s) noexcept {return s=="no_tls_prog";}
bool submit_object_create_task(const natives::Invoker&,uint64_t model,vise::Vec3 point,
        bool dynamic,bool force,uint32_t flags,AsyncEntityTask& task,std::string*) noexcept {
    auto& t=kf::t;
    assert(t.directFish && model==t.propHash && !dynamic && !force && !flags && !task.active);
    task.active=true;task.strong_handle=0xfe0001;
    task.holder[0]=task.strong_handle;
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
    if(!refused) t.removed&=~(1u<<e.a); // test host recycles its one ped slot on completed creation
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
    case N::MAP::IS_WAYPOINT_ACTIVE:put(t.routed);break;
    case N::MAP::_GET_WAYPOINT_COORDS:put(t.waypoint);break;
    case NightjarOutfit::requestModelOutfit:
        assert(arg[0]==species[3].hash);
        ++t.outfitRequests;put(Entity{arg[1],1});break;
    case N::MISC::_HAS_OUTFIT_REQUEST_LOADED:put(!t.outfitPending);break;
    case N::INVENTORY::_APPLY_INVENTORY_ITEM_TO_PED:
        assert(c->arg_count==5 && arg[0]==3 && !arg[4]);t.skin=U(arg[2]);put(true);break;
    case N::MISC::_RELEASE_OUTFIT_REQUEST:++t.outfitReleases;break;
    case N::LOCALIZATION::GET_CURRENT_LANGUAGE:
        assert(!c->arg_count);
        ++t.reads;
        put(t.languageHash);
        break;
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
    case N::MISC::GET_GAME_TIMER:put(100u);break;
    case N::CLOCK::GET_CLOCK_MINUTES:put(0);break;
    case N::GRAPHICS::DRAW_LIGHT_WITH_RANGE:
        assert(c->arg_count==7 && arg[2]==65 && arg[3]==185 && arg[4]==255);
        assert(vectorAt(0).z>t.loc.z);
        memcpy(&t.glintRange,arg+5,4);memcpy(&t.glintPower,arg+6,4);
        ++t.glints;break;
    case N::CAMERA::GET_FINAL_RENDERED_CAM_ROT:put(V{t.camPitch,0,t.camYaw});break;
    case N::CAMERA::GET_FINAL_RENDERED_CAM_FOV:put(60.f);break;
    case N::CAMERA::GET_GAMEPLAY_CAM_COORD:put(t.listener);break;
    case N::CAMERA::GET_GAMEPLAY_CAM_ROT:put(V{0,0,t.camYaw});break;
    case N::POPULATION::GET_NUM_MODELS_IN_POPULATION_SET:
        if(arg[0]==0x3bd1b6f7) {put(7u);break;}
        assert(arg[0]==0x7dbe0c9d || arg[0]==0xdd461b86);put(2u);break;
    case N::POPULATION::GET_PED_MODEL_NAME_IN_POPULATION_SET:
        assert(arg[1]==(arg[0]==0x3bd1b6f7?6u:1u));put(model);break;
    case N::FLOCK::_ALLOW_ANIMAL_WILD_BEHAVIOUR:assert(arg[0]==3 || (t.mixed && arg[0]>=10 && arg[0]<=13));t.wildAllowed=arg[2];break;
    case N::PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS:assert(arg[0]==3 || (t.mixed && arg[0]>=10 && arg[0]<=13));t.blockedEvents=arg[2];break;
    case N::TASK::CLEAR_PED_TASKS_IMMEDIATELY:assert(arg[0]==3 || (t.mixed && arg[0]>=10 && arg[0]<=13));t.playing=false;break;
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
        if(t.rabbit && arg[0]==2) {put(t.cottontail);break;}
        if(t.mixed && arg[0]>=10 && arg[0]<=17) {put(species[(arg[0]-10)%4].hash);break;}
        if(arg[0]>=10) {put(arg[0]%2?t.glossy:t.egret);break;}
        put(arg[0]==3 || arg[0]==5?t.currentBird:arg[0]==4?t.propHash:0x984A14C449F3CDB2ull);break;
    case Ent::GET_ENTITY_COORDS:
        if(t.rabbit && arg[0]==2) {put(t.rabbitAt);break;}
        if(arg[0]>=10) {put(V{0,float(arg[0]),1});break;}
        if(arg[0]==1) {put(t.playerAt);break;}
        put(arg[0]==3?t.loc:arg[0]==4?t.fish:arg[0]==5?V{0,3,4}:V{});break;
    case Ent::IS_ENTITY_DEAD:put((t.dead && arg[0]==3) || (t.carcass && arg[0]==2));break;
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
    case N::PED::IS_PED_A_PLAYER:case N::PED::IS_PED_USING_ANY_SCENARIO:put(false);break;
    case N::PED::IS_PED_SHOOTING:put(t.firing);break;
    case N::WEAPON::GET_PED_LAST_WEAPON_IMPACT_COORD:
        assert(c->arg_count==3 && arg[0]==t.player.a && arg[1]==t.player.b && arg[2]%16==0);
        if(t.hit) *reinterpret_cast<V*>(arg[2])=t.impact;
        put(t.hit);break;
    case N::PED::IS_PED_FLEEING:put(t.flee);break;
    case N::PED::GET_PED_NEARBY_PEDS:
        ++t.pedLists;
        assert(c->arg_count==4);
        if(!t.noList) *reinterpret_cast<uintptr_t*>(arg[2])=uintptr_t(&t.list);break;
    case Ent::GET_ENTITY_FORWARD_VECTOR:put(V{0,1,0});break;
    case N::WATER::GET_WATER_HEIGHT_NO_WAVES:
    case N::WATER::GET_WATER_HEIGHT: {
        assert(c->arg_count==3);
        float& height=*reinterpret_cast<float*>(arg[2]);height=0;
        put(t.pond?t.pond(vectorAt(0),height):t.water);break;
    }
    case N::MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD:
        *reinterpret_cast<float*>(arg[2])=t.groundZ+t.slope*vectorAt(0).y;put(t.ground);break;
    case Stream::REQUEST_ANIM_DICT:
        if(arg[0]==clips::Death[0].dict) {if(!previewEntity.valid()) break; ++t.previewDeaths;}
        assert(arg[0]==daySleep.dict || arg[0]==nightCall.dict ||
               std::any_of(std::begin(walkTakes),std::end(walkTakes),[&](auto& w){return w.clip.dict==arg[0];}) ||
               std::any_of(std::begin(songClips),std::end(songClips),[&](auto m){return m.dict==arg[0];}) ||
               arg[0]==wormPull.dict || arg[0]==heronIdle.dict || arg[0]==rest.dict ||
               arg[0]==clips::Idle[0].dict || previewEntity.valid() || std::any_of(std::begin(species),std::end(species),[&](auto& b){return b.display.dict==arg[0];}) ||
               std::any_of(std::begin(motions),std::end(motions),[&](Motion m){return m.dict==arg[0];}));
        ++t.requests;break;
    case Stream::HAS_ANIM_DICT_LOADED:put(t.loaded);break;
    case Stream::REMOVE_ANIM_DICT:
        if(arg[0]==clips::Death[0].dict) {if(!t.previewDeaths) break; --t.previewDeaths;}
        ++t.releases;break;
    case N::TASK::PLAY_ENTITY_SCRIPTED_ANIM: {
        assert(c->arg_count==3 && arg[0]==3);
        auto p=reinterpret_cast<vise_menu::anims::ScriptedAnimParams*>(arg[2]);
        assert(t.starts<128);
        t.active={};
        for(auto group:clips::groups) for(U i=0;i<group.count;++i) {
            const auto m=group.items[i];
            if(p->anim_dict_hash==m.dict && p->anim_clip_hash==m.clip) t.active=m;
        }
        for(auto m:{daySleep,nightCall,groundWalk,wormPull,heronIdle}) if(m.dict==p->anim_dict_hash) t.active=m;
        for(const auto& w:walkTakes) if(w.clip.dict==p->anim_dict_hash) t.active=w.clip;
        for(auto m:songClips) if(m.dict==p->anim_dict_hash) t.active=m;
        for(auto& b:species) if(b.display.dict==p->anim_dict_hash) t.active=b.display;
        assert(t.active.dict && p->anim_dict_hash==t.active.dict && p->anim_clip_hash==t.active.clip);
        t.oneShot=p->duration_ms==-1 && p->anim_flags==2 && p->playback_rate==1.f && !p->start_phase;
        t.frozen=p->duration_ms==-1 && p->anim_flags==2 && p->playback_rate==0.f && !p->start_phase &&
                 (clips::same(t.active,rest) || (t.currentBird==species[2].hash && clips::same(t.active,groundWalk)));
        if(previewEntity.valid() && arg[0]==previewEntity.a) assert(t.oneShot || t.frozen);
        else if(p->duration_ms==int(flightLimit)) {
            const bool flap=clips::same(t.active,clips::Flap[0]) && p->anim_flags==1;
            const bool beat=flap && p->playback_rate==1.25f;
            const bool glide=flap && p->playback_rate==.02f;
            t.beats|=beat;t.glide|=glide;
            assert(beat || glide || (p->anim_flags==1 && p->playback_rate==4.f) || (p->anim_flags==2 && p->playback_rate==2.f));
            assert(p->start_phase>=0 && p->start_phase<1);
        } else if(t.active.dict==daySleep.dict) {
            assert(p->anim_flags==1 && p->duration_ms==-1 && p->playback_rate==1.f);
        } else if(p->anim_flags) {
            assert(t.active.dict==rest.dict && p->duration_ms>=13433 && p->duration_ms<=14113 && p->playback_rate==.3f);
        } else assert(p->duration_ms==int(t.active.ms) && p->playback_rate==1.f);
        t.playing=true;++t.starts;break;
    }
    case Ent::IS_ENTITY_PLAYING_ANIM:assert(arg[0]==3 && arg[4]==1);put(t.playing && arg[2]==t.active.dict && arg[3]==t.active.clip);break;
    case Ent::GET_ENTITY_ANIM_CURRENT_TIME:assert(t.active.dict!=seek.dict);put(t.animTime);break;
    case Ent::GET_ENTITY_BONE_INDEX_BY_NAME:
        assert(arg[0]==3 && c->arg_count==3);
        ++t.jointReads;
        put(!t.bones?-1:U(arg[2])==0x34c53e77?71:U(arg[2])==0xbf347eb6?125:U(arg[2])==0x43809ad9?72:
            U(arg[2])==0x41e5d6a1?35:U(arg[2])==0xf242374f?37:U(arg[2])==0x3363e579?40:U(arg[2])==0x0295d8f8?74:-1);break;
    case Ent::GET_WORLD_POSITION_OF_ENTITY_BONE: {
        assert(arg[0]==3 && c->arg_count==3 && t.bones);
        V p=t.loc;
        if(t.robinPose) {
            // Native XYZ at F67, independently read from the robin skeleton.
            const auto point=arg[2]==71?V{-.00276151f,.05199321f,.01554870f}:
                             arg[2]==72?V{-.00497076f,.06790893f,.02381363f}:
                                        V{-.00355085f,.05999275f,.00717871f};
            put(t.robinFrame.point(point.x*1.5f,point.y*1.5f,point.z*1.5f));break;
        }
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
    case N::TASK::STOP_ANIM_TASK:assert(arg[0]==3 && arg[2]==t.active.dict && arg[3]==t.active.clip);
        if(!t.delayedStop) t.playing=false;
        break;
    case Ent::GET_ENTITY_VELOCITY:assert((arg[0]==3 || arg[0]==5) && c->arg_count==3);put(t.velocity);break;
    case Ent::SET_ENTITY_VELOCITY:
        assert(arg[0]==3 && c->arg_count==4);t.velocity=vectorAt(2);++t.corrections;
        if(!t.collisionOff && t.loc.z<0) {
            t.entered|=t.velocity.z<-.5f;
            t.exited|=t.entered && t.velocity.z>.5f;
        }
        break;
    case N::TASK::TASK_FLY_TO_COORD:assert(arg[0]==3 && c->arg_count==7);t.destination=vectorAt(3);++t.exits;break;
    case queueObject:assert(arg[0]==tigerShark || arg[0]==earthworm);t.propHash=arg[0];++t.fishRequests;t.fishVisible=false;t.prop=!t.delayed && !t.directFish;t.fish=vectorAt(1);put(t.directFish?0:1);break;
    case N::OBJECT::GET_CLOSEST_OBJECT_OF_TYPE:assert((arg[3]==tigerShark || arg[3]==earthworm) && c->arg_count==6);put(t.prop && arg[3]==t.propHash?t.lure:Entity{});break;
    case N::OBJECT::_SET_OBJECT_SCALE:
        assert(c->arg_count==3 && arg[0]==4 && t.prop);
        std::memcpy(&t.fishScale,arg+2,4);
        if(t.propHash==earthworm) {assert(t.fishScale>=.01499f && t.fishScale<=1.5f);break;}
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
        if(t.mixed && arg[0]>=10 && arg[0]<=13) {assert(arg[2] && arg[3]);break;}
        if(arg[0]==3) {assert(arg[3]);t.collisionOff=!arg[2];}
        else assert(arg[0]==4 && !arg[2]);
        break;
    case Stream::REQUEST_MODEL:assert(speciesModel(arg[0]) || arg[0]==tigerShark || arg[0]==earthworm);++t.modelRequests;break;
    case Stream::HAS_MODEL_LOADED:assert(speciesModel(arg[0]) || arg[0]==tigerShark || arg[0]==earthworm);put(t.modelReady);break;
    case Stream::SET_MODEL_AS_NO_LONGER_NEEDED:assert(speciesModel(arg[0]) || arg[0]==tigerShark || arg[0]==earthworm);++t.modelReleases;break;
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
        assert(align==VISE_TEXT_ALIGN_CENTER && std::string_view(s.data,s.len).starts_with("普通翠鸟"));
        ++static_cast<Draws*>(p)->labels;
    };
    drawLocator(nullptr,&draw);
    assert(count.boxes==labels && count.labels==labels && count.lines==lines);
}
static void testMenu() {
    // Real VISE 0.9.5 registry and callbacks, fake game entities.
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
        return text.empty() || (MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,text.data(),int(text.size()),nullptr,0)>0 &&
            std::all_of(text.begin(),text.end(),[](unsigned char ch){return ch>=32 && ch!=127;}));
    };
    auto pages=reg.snapshot_submenus();
    assert(pages.size()==1 && pages[0].title=="Grand Bird Watch" && printable(pages[0].description));
    auto rows=reg.snapshot_items(menu::id);
    Controller c;
    auto displayed=[](std::string_view source) {
        const std::string raw(source);
        return std::string(gbwglyph::safe(raw.c_str(),12));
    };
    auto findVisible=[&](std::string_view label) -> menu::Handle {
        const auto target=displayed(label);
        for(const auto& item:reg.snapshot_items(menu::id)) if(item.label==target) return item.handle;
        return 0;
    };
    auto enter=[&](std::string_view label) {
        const auto handle=findVisible(label);
        assert(handle && reg.invoke_action(handle) && panel.refresh(c));
    };
    auto goTo=[&](menu::Page target) {
        assert(panel.refresh(c));
        if(menu::current.load()==target) return;
        if(menu::current.load()&menu::sections) enter("返回上级");
        if(menu::current.load()!=menu::Home && !(menu::current.load()==menu::Birds && (target&(menu::Birds|menu::sections))))
            enter("返回上级");
        if(menu::current.load()==menu::Home && (target&(menu::Birds|menu::sections))) enter("鸟类调试");
        if(target==menu::Map) enter("栖息地地图");
        if(target==menu::Phone) enter("手机 APP");
        if(target==menu::Service) enter("模组维护");
        if(target==menu::Field) enter("野外查找");
        if(target==menu::SpawnTest) enter("生成测试");
        if(target==menu::Behaviour) enter("行为与鸣声");
        if(target==menu::Preview) enter("动作预览");
        if(target==menu::Details) enter("鸟种状态");
        assert(menu::current.load()==target);
    };
    auto row=[&](std::string_view label) {
        auto in=[&](std::initializer_list<std::string_view> labels) {
            return std::find(labels.begin(),labels.end(),label)!=labels.end();
        };
        if(!findVisible(label)) {
            if(in({"野生翠鸟（120 米）","野生翠鸟出现频率","刷新附近野生鸟","野生鸟刷新","自动搜索栖枝","查找一次（120 米）",
                   "查找翠鸟一次（120 米）","上次查找（120 米）"})) goTo(menu::Field);
            else if(in({"地图显示全部生成点","只看高处栖枝","下一批地图标记","地图标记","地图范围"}))
                goTo(menu::Map);
            else if(in({"只重载观鸟模组","写入调试日志","日志条数"})) goTo(menu::Service);
            else if(in({"羽色贴图","图鉴名称","鸟类种群","已生成 / 等待 / 失败","活动规律"})) goTo(menu::Details);
            else if(in({"在水边栖枝生成翠鸟","在眼前生成","生成方式","在附近栖息地生成","新鸟大小","切换十倍大小"}))
                goTo(menu::SpawnTest);
            else if(in({"选择动作","动作编号","播放所选动作一次"})) goTo(menu::Preview);
            else goTo(menu::Behaviour);
        }
        auto list=reg.snapshot_items(menu::id);
        const auto target=displayed(label);
        auto it=std::find_if(list.begin(),list.end(),[&](const auto& r){return r.label==target;});
        if(it==list.end()) std::fprintf(stderr,"Missing visible menu row: %.*s\n",int(label.size()),label.data());
        assert(it!=list.end());
        return *it;
    };
    assert(rows.size()==4 && rows[0].label=="鸟类调试" && rows[1].label==displayed("栖息地地图") &&
           rows[2].label=="手机 APP" && rows[3].label=="模组维护");
    const auto phoneLink=rows[2].handle;
    const auto reload=row("只重载观鸟模组").handle;
    assert(!findVisible("选择鸟种") && !findVisible("羽色贴图") && !findVisible("清除所有测试鸟"));
    assert(reg.snapshot_items(menu::id).size()==4 && findVisible("写入调试日志") && findVisible("日志条数"));
    const auto clear=row("清除所有测试鸟").handle;
    assert(!findVisible("只重载观鸟模组") && reg.invoke_action(reload) && !commands.load());
    for(U round=0;round<3;++round) {
        goTo(menu::Phone);
        assert(reg.snapshot_items(menu::id).size()==1 && findVisible("返回上级"));
        assert(reg.invoke_action(clear) && reg.invoke_action(reload) && !commands.load());
        goTo(menu::Map);
        assert(reg.snapshot_items(menu::id).size()==3 && findVisible("地图显示全部生成点") && findVisible("选择鸟种"));
        assert(!findVisible("自动搜索栖枝") && !findVisible("只重载观鸟模组"));
        enter("返回上级");
        assert(menu::current.load()==menu::Home);
        goTo(menu::Birds);
        assert(reg.snapshot_items(menu::id).size()==8 && findVisible("清除所有测试鸟")==clear);
        assert(!findVisible("栖息地地图") && !findVisible("模组维护") && !findVisible("只重载观鸟模组"));
        for(auto section:{menu::Field,menu::SpawnTest,menu::Behaviour,menu::Preview,menu::Details}) {
            goTo(section);
            // Late activation of the now hidden main-page link must have no effect.
            assert(reg.invoke_action(phoneLink) && panel.refresh(c) && menu::current.load()==section);
            assert(findVisible("选择鸟种") && findVisible("返回上级") && !findVisible("手机 APP"));
            assert(!findVisible("通用动作") && !findVisible("只重载观鸟模组") && !findVisible("写入调试日志"));
            assert(bool(findVisible("清除所有测试鸟"))==bool(section&menu::tests));
            assert(bool(findVisible("生成方式"))==(section==menu::SpawnTest));
            assert(bool(findVisible("选择动作"))==(section==menu::Preview));
            assert(bool(findVisible("翠鸟俯冲捕鱼并返回"))==(section==menu::Behaviour));
            assert(bool(findVisible("羽色贴图"))==(section==menu::Details));
            auto list=reg.snapshot_items(menu::id);
            for(const auto& item:list) {
                assert(printable(item.label) && printable(item.description) && printable(item.info_text));
                assert(std::count_if(list.begin(),list.end(),[&](const auto& r){return r.label==item.label;})==1);
            }
            for(int i=0;i<10;++i) {
                assert(panel.refresh(c));
                auto again=reg.snapshot_items(menu::id);
                assert(again.size()==list.size());
                for(size_t j=0;j<list.size();++j) assert(again[j].handle==list[j].handle);
            }
        }
        goTo(menu::Home);
        assert(reg.snapshot_items(menu::id).size()==4 && reg.submenu_count()==1);
    }
    goTo(menu::Birds);
    rows=reg.snapshot_items(menu::id);
    const auto speciesHandle=row("选择鸟种").handle;
    assert(rows[1].handle==speciesHandle && rows[1].options.size()==4);
    puts("PASS one Grand Bird Watch menu, four root entries, five bird groups, stale click, stable rows, back and re-entry");
    assert(row("羽色贴图").label=="羽色贴图");
    assert(reg.invoke_action(row("只重载观鸟模组").handle) && commands.exchange(0)==ReloadBirds);
    {
        HotReload hot;
        shore::Map map;
        static int count=0;
        auto select=[](const char* name) {assert(name && std::string_view(name)=="Kingfisher.asi");++count;return 1;};
        assert(!hot.tick(c,map,100,true,true,nullptr));
        c.wormJob.waiting=true;
        assert(!hot.tick(c,map,110,true,true,select));
        c.wormJob.waiting=false;
        assert(hot.tick(c,map,120,true,true,select));
        for(U i=1;i<=3;++i) assert(hot.tick(c,map,120+i*100,true,true,select) && !count);
        assert(hot.tick(c,map,520,true,false,select) && count==1);
        assert(hot.tick(c,map,700,true,true,select) && count==1);
        assert(!hot.tick(c,map,5600,true,false,select) && count==1);
        c={};
        puts("PASS single-plugin reload waits for owned jobs and never queues an all-plugin reload");
    }
    const auto rate=row("野生翠鸟出现频率"),refreshBirds=row("刷新附近野生鸟");
    assert(rate.options.at(rate.int_value)=="3x" && row("野生鸟刷新").label=="野生鸟刷新");
    assert(!shore::mapMode.load() && row("生成方式").int_value==0 && row("地图显示全部生成点").label=="地图显示全部生成点");
    assert(reg.notify_int(rate.handle,8) && Habitat::rateIndex.load()==8);
    assert(reg.notify_int(rate.handle,-1) && Habitat::rateIndex.load()==8);
    assert(reg.notify_int(rate.handle,4) && Habitat::rateIndex.load()==Habitat::standard);
    assert(reg.invoke_action(refreshBirds.handle) && commands.exchange(0)==RespawnNearby);
    goTo(menu::Service);
    assert(reg.invoke_action(row("切换十倍大小").handle) && commands.exchange(0)==ToggleScale);
    for(const auto& item:reg.snapshot_items(menu::id))
        assert(printable(item.label) && printable(item.description) && printable(item.info_text));
    auto press=[&](std::string_view name) {assert(reg.invoke_action(row(name).handle));};
    auto step=[&](U now,bool ready=true) {
        c.tick(now,t.player,ready,commands.exchange(0),spawnClicks.exchange(0),perchClicks.exchange(0));
        assert(panel.refresh(c));
        for(const auto& row:reg.snapshot_items(menu::id)) assert(printable(row.info_text));
    };
    wildEnabled.store(false);
    assert(!Habitat::autoScan.load());
    heronPools.verified=std::size(HeronPools::targets);
    t.list.count=0;t.gone=true;t.water=false;
    for(U cycle=1;cycle<=16;++cycle) step(4500*cycle);
    assert(!t.radiusScans && !c.habitat.last && !c.habitat.rolls);
    assert(reg.invoke_toggle(row("自动搜索栖枝").handle,true));
    step(72001);step(76500);
    assert(t.radiusScans==1 && c.habitat.last==72001);
    step(76501);
    assert(t.radiusScans==2 && c.habitat.last==76501);
    assert(reg.invoke_toggle(row("自动搜索栖枝").handle,false));
    step(81001);step(85501);
    assert(t.radiusScans==2 && c.habitat.last==76501);
    heronPools.verified=0;
    t=Test{};c={};
    puts("PASS default Auto Perch Scan Off: 0/16 background scans, toggle on at 4500 ms then off");
    shore::Point page[26]{};
    for(int i=0;i<26;++i) page[i]={{float(i),14,1},0,i==1};
    shore::sites=page;
    shore::Map map;
    assert(reg.invoke_toggle(row("地图显示全部生成点").handle,true) && panel.refresh(c));
    map.update(10,true,t.player);
    assert(mapPayload.starts_with("[[1,0.000,14.000,1.000,0],[2,1.000,14.000,1.000,1]"));
    assert(reg.invoke_toggle(row("只看高处栖枝").handle,true));map.update(12,true,t.player);
    assert(mapPayload=="[[2,1.000,14.000,1.000,1]]");
    assert(reg.invoke_toggle(row("只看高处栖枝").handle,false));map.update(14,true,t.player);
    assert(std::count(mapPayload.begin(),mapPayload.end(),'[')==25 && map.frame.shown==26);
    press("下一批地图标记");map.update(30,true,t.player);
    assert(mapPayload.starts_with("[[25,") && std::count(mapPayload.begin(),mapPayload.end(),'[')==3);
    assert(panel.refresh(c) && row("地图标记").info_text.starts_with("玩家 | 25-26 / 26"));
    t.routed=true;t.waypoint={25,14,0};
    assert(reg.notify_int(row("地图范围").handle,2));
    map.update(31,true,t.player);assert(mapPayload.starts_with("[[26,") && map.frame.waypoint && !map.page);
    assert(reg.notify_int(row("选择鸟种").handle,3) && panel.refresh(c));
    map.update(32,true,t.player);
    assert(map.kind==3 && map.frame.total>10000 && map.choices.front().key>300000);
    assert(reg.notify_int(row("选择鸟种").handle,0) && panel.refresh(c));
    assert(reg.notify_int(row("地图范围").handle,0));
    assert(reg.invoke_toggle(row("地图显示全部生成点").handle,false));t.routed=false;
    map.update(40,true,t.player);assert(mapPayload=="[]" && shore::pixels.empty());
    shore::sites=perchFixture;
    press("在水边栖枝生成翠鸟");step(50);step(66);step(82);
    assert(t.spawn==1 && !c.flight.wild(t.kf) && t.active.dict==rest.dict && t.rays==0);
    assert(dist(t.loc,perchFixture[0].at)<.1f && !t.exits);
    press("停止捕鱼或落枝");step(98);assert(!t.playing && !c.flight.birds.front().home);
    c={};t=Test{};
    puts("PASS native map off, elevated and all, pagination and manual perch spawn");
    auto natural=[&] {
        assert(panel.refresh(c));
        const auto wild=row("野生翠鸟（120 米）");
        assert(printable(wild.info_text));
        return wild.info_text;
    };
    assert(natural()=="未查找");
    t.list.count=1;
    for(U i=1;i<=900;++i) step(100*i);
    assert(!c.findRequests && !c.flight.natural.scanned && !c.locator.tracking && !t.radiusScans && t.pedLists==20);
    puts("PASS daytime idle 90 s: zero Find, 20 local fishing queries");
    c={};t=Test{};
    const auto herons=row("鸟类种群");
    assert(herons.label=="鸟类种群" && herons.info_text=="等待中");
    assert(row("新鸟大小").info_text=="1x");
    t.water=false;t.air=false;
    t.hour=22;
    for(U i=1;i<=16;++i) step(i*1000);
    assert(!c.flight.natural.scanned && !c.locator.tracking && !t.pedLists && !t.radiusScans);
    press("查找翠鸟一次（120 米）");step(16001);
    assert(t.pedLists==1 && !t.radiusScans && c.locator.tracking);
    for(U i=1;i<=65;++i) step(16001+i*1000);
    assert(c.findRequests==1 && t.pedLists==1 && !t.radiusScans && !c.locator.tracking);
    puts("PASS manual Find: zero initial scans, one player list per click, no rescan on 65 idle ticks");
    assert(natural()=="1 / 最近 6.1 m");
    t.list.items[2]=t.kf;t.list.items[3]={5,15};t.list.count=4;
    c.flight.survey(t.player,{});
    assert(natural()=="2 / 最近 5.0 m");
    c.flight.remember({5,15},true);
    c.flight.survey(t.player,{});
    assert(natural()=="1 / 最近 6.1 m");
    for(U type:{7u,8u,9u}) {
        t.population=type;c.flight.survey(t.player,{});
        assert(natural()=="未找到");
    }
    t.population=0;c.flight.survey(t.player,{});
    assert(natural()=="来源不明");
    t.population=3;t.mission=true;c.flight.survey(t.player,{});
    assert(natural()=="未找到");
    t.mission=false;t.dead=true;c.flight.survey(t.player,{});
    assert(natural()=="未找到");
    t.dead=false;t.list.count=0;c.flight.survey(t.player,{});
    assert(natural()=="未找到");
    t.list.count=2;t.list.stride=100;c.flight.survey(t.player,{});
    assert(natural()=="暂不可用");
    t=Test{};c={};
    t.water=false;t.modelReady=false;t.list.count=1;t.air=false;
    press("在眼前生成");press("在眼前生成");step(500,false);
    assert(!t.spawn && c.jobs.size()==2 && t.modelRequests==1);
    t.modelReady=true;t.holdSpawn=true;
    press("在眼前生成");step(510);
    assert(t.spawn==3 && c.jobs.size()==3 && !t.starts && dist(t.spawnAt,{0,4.5f,0})<.01f);
    press("在眼前生成");press("在眼前生成");step(520);assert(t.spawn==5 && c.jobs.size()==5);
    t.holdSpawn=false;step(530);
    assert(c.spawned==5 && c.jobs.empty() && t.modelReleases==1);
    t.list.count=2;c.flight.survey(t.player,{});
    assert(natural()=="未找到");
    t.list.count=1;
    assert(t.visible && t.alpha==255 && t.reveals==5 && !c.locator.tracking);
    assert(row("已生成 / 等待 / 失败").info_text=="5 / 0 / 0");
    press("试听翠鸟飞行叫声");step(550);step(551);assert(!std::strcmp(c.feedback,"已播放翠鸟飞行叫声"));
    assert(c.whistle.previewLength==duration(Voice::Call));
    press("试听翠鸟枝头鸣声");step(555);assert(!std::strcmp(c.feedback,"已播放翠鸟枝头鸣声"));
    assert(c.whistle.previewLength==duration(Voice::Sing));
    press("写入调试日志");step(560);assert(c.reports==1);
    t.retry=1;press("在眼前生成");step(570);assert(t.spawn==5 && c.jobs.size()==1);
    step(580);step(590);assert(c.spawned==6);
    t.refuse=true;press("在眼前生成");step(600);step(610);assert(c.failed==1);
    t.refuse=false;t.wrongModel=true;press("在眼前生成");step(620);step(630);assert(c.failed==2);
    t.wrongModel=false;
    press("翠鸟俯冲捕鱼并返回");step(650);step(651);
    for(U now=651;now<690 && c.mode==Mode::Finding;++now) step(now);
    assert(c.mode==Mode::Idle && !t.starts && t.spawn==8 && std::strstr(c.feedback,"50 m"));
    t.water=true;press("翠鸟俯冲捕鱼并返回");step(700);assert(c.mode==Mode::Finding);
    for(U now=716;now<4800;now+=16) step(now);
    assert(c.mode==Mode::Playing && c.debug && t.prop && t.spawn==9);
    t.list.count=2;c.flight.survey(t.player,{});
    assert(natural()=="未找到");
    t.list.count=1;
    puts("PASS Natural Nearby: count, nearest distance, unknown origin, failed query, Spawn and Test Fishing excluded");
    press("在眼前生成");press("在眼前生成");press("在眼前生成");step(4810);step(4820);
    assert(c.spawned==10 && t.spawn==12 && c.mode==Mode::Playing && t.prop);
    press("停止捕鱼或落枝");step(4830);assert(c.mode==Mode::Idle && !t.prop && t.releases==std::size(motions));
    t.modelReady=false;press("在眼前生成");step(4850);step(24000);
    assert(c.jobs.empty() && c.failed==3 && t.modelRequests==t.modelReleases);
    assert(t.reveals==10);
    t=Test{};c={};t.water=false;t.renderReady=false;t.camYaw=1.5707963f;
    t.eye={1,2,3};t.camPitch=.52359878f;
    for(int i=0;i<13;++i) press("在眼前生成");
    step(100);step(110);
    assert(dist(t.spawnAt,{1-4.5f*.8660254f,2,5.25f})<.01f && c.spawned==13 && t.reveals==13);
    assert(!c.locator.tracking);
    press("查找翠鸟一次（120 米）");step(111);
    assert(std::strstr(marker.text,"加载中") && marker.x==.52f);
    checkHud(1,4);
    t.alpha=0;t.visible=false;t.renderReady=true;step(320);
    assert(t.visible && t.alpha==255 && std::strstr(marker.text,"就绪"));
    t.projected=false;step(1200);
    assert(c.checks.empty() && !marker.projected && std::strstr(marker.text,"右侧"));
    checkHud(1,0);
    step(61000);assert(!marker.text[0]);
    checkHud(0,0);
    press("查找翠鸟一次（120 米）");step(61100);assert(marker.text[0]);
    t.gone=true;step(61200);assert(!marker.text[0] && !c.locator.tracking);
    press("查找翠鸟一次（120 米）");step(61300);assert(!marker.text[0]);
    t.gone=false;t.visible=false;t.alpha=0;press("查找翠鸟一次（120 米）");step(61400);
    assert(c.locator.target==t.kf && !t.visible && !t.alpha && std::strstr(c.locator.info,"Hidden"));
    step(61500,false);assert(!marker.text[0]);
    puts("PASS 13 hidden spawns, alpha reset, camera placement, projection, offscreen, expiry, loss and read-only lookup");
    t=Test{};c={};t.water=false;t.list.count=1;
    press("翠鸟飞上附近树枝");step(100);assert(c.jobs.size()==1 && c.jobs.front().perching);
    t.loc={0,6+path[std::size(path)-1].y,1.35f};
    c.locator.start(t.kf,150);
    step(180);step(200);assert(c.perchOnly && c.subject==t.kf);
    for(U now=216;now<9000;now+=16) step(now);
    assert(c.staying && !c.successes && !c.launches && !t.fishRequests && t.spawn==1);
    assert(!std::strcmp(c.feedback,"已落枝") && t.starts>=2 && !t.exits && !t.velocity.z);
    press("停止捕鱼或落枝");step(9050);assert(!t.playing && c.mode==Mode::Idle);
    const V previous=c.branch.base;
    t=Test{};t.list.count=1;t.loc={0,4,1.25f};t.delayed=true;
    press("翠鸟俯冲捕鱼并返回");step(9100);step(9101);assert(c.mode==Mode::Finding);
    for(U now=9116;now<20100;now+=16) step(now);
    assert(t.spawn==1 && c.search.reused() && dist(previous,c.branch.base)<.001f);
    assert(c.staying && c.successes==1 && !c.meals && !t.exits && !t.velocity.z);
    press("停止捕鱼或落枝");step(20100);assert(!t.playing && c.mode==Mode::Idle && t.releases==std::size(motions));
    puts("PASS Perch Nearby then Test Fishing with a new branch spawn and no fish, same branch");
    t=Test{};c={};t.water=false;shore::sites={};
    press("翠鸟飞上附近树枝");step(100);step(116);step(132);
    press("停止捕鱼或落枝");step(150);assert(c.mode==Mode::Idle && !t.playing && !c.perchOnly);
    press("翠鸟飞上附近树枝");step(200);
    for(U now=216;now<6200;now+=16) step(now);
    assert(c.mode==Mode::Idle && std::strstr(c.feedback,"25 m") && !t.exits && !t.fishRequests);
    shore::sites=perchFixture;
    puts("PASS Perch Nearby menu action, dry land, tracked bird, cancellation, missing bird and no safe landing");
    t=Test{};c={};t.list.count=0;t.waterbirds=4;
    press("刷新附近野生鸟");step(10);
    assert(c.refresh.before.size()==6 && !t.spawn && c.jobs.empty() && t.deleteCalls==6);
    press("刷新附近野生鸟");step(20);
    assert(t.claims==6 && t.deleteCalls==6 && !t.populate && c.refresh.busy());
    step(310);assert(t.populate==1 && c.refresh.removed==6);
    t.newBird=true;t.water=false;
    step(1810);step(4510);step(8010);
    assert(!c.refresh.busy() && c.refresh.arrivals==1 && c.refresh.kings==1 && !c.flight.owns({5,15}));
    assert(t.populate==2 && !t.spawn && !c.locator.tracking && !c.flight.natural.scanned);
    auto result=row("野生鸟刷新");
    assert(result.label=="野生鸟刷新" && result.info_text=="1 / 已完成");
    auto refill=[&] {
        assert(panel.refresh(c));
        return row("野生鸟刷新").info_text;
    };
    for(bool refuse:{false,true}) {
        t=Test{};c={};t.list.count=0;t.gone=true;t.water=false;t.projected=false;
        heronPools.verified=std::size(HeronPools::targets);
        c.habitat.random.seed(30000);
        press("刷新附近野生鸟");step(10);step(310);
        t.newBird=true;step(1810);step(4510);
        assert(refill()=="1 / 野生鸟刷新");
        // Native bird disappears. The final checkpoint queues an async wild bird.
        t.newBird=false;t.removed|=1u<<5;t.waterbirds=1;t.water=true;step(8010);
        assert(c.refresh.pending==1 && refill()=="1 / 野生鸟刷新");
        t.gone=false;t.refuse=refuse;step(8030);t.loc=t.spawnAt;step(8050);
        assert(!c.refresh.busy() && refill()==(refuse?"1 / 已完成":"2 / 已完成"));
        auto frozen=refill();
        t.refuse=false;c.enqueue(t.loc,{0,1,0},8100,false,true);
        step(8100);step(8120);assert(refill()==frozen);
        press("刷新附近野生鸟");step(8200);assert(refill()=="0 / 清理中");
        heronPools.verified=0;
    }
    puts("PASS combined refill count, duplicate scans, departed bird, final async success/refusal, later ambient spawn and reset");
    t=Test{};c={};t.waterbirds=4;t.mission=true;t.list.count=0;
    press("刷新附近野生鸟");step(10);
    assert(!t.deleteCalls && c.refresh.before.empty());
    c={};t.population=9;t.mission=false;press("刷新附近野生鸟");step(20);
    assert(!t.deleteCalls && c.refresh.before.empty());
    t=Test{};c={};t.list.count=0;t.denyDelete=true;c.flight.remember(t.kf,true);
    press("刷新附近野生鸟");step(10);step(320);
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
    assert(reg.notify_int(rate.handle,1));
    successes=0;
    for(U i=0;i<2000;++i) {
        c.habitat.reset(i);attempt(i);
        successes+=c.habitat.wins;
    }
    assert(successes>900 && successes<1100);
    for(U index=0;index<std::size(Habitat::rates);++index) {
        assert(reg.notify_int(rate.handle,index));
        const U rate=Habitat::rates[Habitat::rateIndex.load()];
        for(U size:{2u,4u,7u}) {
            U wins=0;
            for(int n=0;n<20000;++n) wins+=Habitat::draw(c.habitat.random,size,rate);
            assert(std::abs(wins/20000.f-std::min(1.f,rate/(2.f*size)))<.015f);
            if(rate>=2*size) assert(wins==20000);
        }
    }
    assert(reg.notify_int(rate.handle,Habitat::standard));
    puts("PASS 3x default, 9 live rate settings, 100% egret and 3/7 without a flock");
    c.habitat.reset(0);c.flight.remember(t.kf,false);
    attempt(2);assert(!c.habitat.rolls);
    c.flight.birds.clear();
    t.projected=false;
    c.samplePerches(100,t.player,{},group,false);
    assert(c.jobs.size()==1 && c.jobs.front().home==perchFixture);
    c.spawnTick(100,t.player,0);t.loc=t.spawnAt;c.spawnTick(120,t.player,0);
    t.projected=true;
    assert(c.flight.wild(t.kf) && c.flight.owns(t.kf) && t.visible && !t.exits && !c.locator.tracking);
    attempt(430);assert(c.habitat.rolls==1 && std::strstr(c.habitat.info,"Native 0 | Mod 1"));
    assert(c.habitat.created==1 && natural().starts_with("未查找"));
    c.findKingfisher(t.player,{},500);
    assert(c.locator.tracking && c.locator.target==t.kf && natural().starts_with("1 / 最近"));
    c.locator.update(t.player,60500,true);
    assert(!c.locator.tracking);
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
    goTo(menu::Birds);
    assert(reg.snapshot_items(menu::id).size()==rows.size());
    t=Test{};c={};t.ground=true;t.groundZ=3.25f;t.water=false;t.list.count=1;
    goTo(menu::Preview);
    assert(row("选择动作").options.size()==previewMenu::count);
    U now=2000,played=0;
    auto drain=[&] {
        for(int i=0;i<32 && c.cleanup.busy;++i) step(now+=40);
        assert(!c.cleanup.busy);
    };
    for(U g=0;g<std::size(clips::groups);++g) {
        auto group=clips::groups[g];
        if(g<previewMenu::count) {
            assert(reg.notify_int(row("选择动作").handle,g) && panel.refresh(c));
            if(group.count>1) assert(row("动作编号").options.size()==group.count);
            else assert(!findVisible("动作编号"));
            for(const auto& a:menu::actions) assert(!findVisible(a.label));
        }
        for(U v=0;v<group.count;++v) {
            auto m=group.items[v];
            if(g<previewMenu::count) {
                if(group.count>1) {
                    assert(row("动作编号").options[v]==std::to_string(v+1));
                    assert(reg.notify_int(row("动作编号").handle,v));
                }
                press("播放所选动作一次");
            } else press(previewMenu::fishing[v]);
            step(now);
            while(c.cleanup.busy && !c.cleanup.blocked) step(now+=40);
            step(now+=16);t.list.count=2;
            step(now+=16);
            assert(t.spawn==played+1 && t.deleteCalls==played && previewEntity==t.kf && !t.wildAllowed && t.blockedEvents && t.collisionOff);
            assert(t.oneShot && clips::same(m,t.active) && t.starts==++played && c.preview.state==Preview::Playing);
            assert(t.loc.z==5.25f && t.loc.y==4.f && !bird(t.kf,true) && !Respawn::ambient({t.kf,model},t.player,{},c.flight));
            t.loc.z=0;
            step(now+=m.ms+100);step(now+=500);
            assert(t.starts==played && t.loc.z==5.25f && c.flight.birds.empty() && !c.flight.natural.count);
            assert(row("动作进度").info_text.ends_with("已完成"));
        }
    }
    assert(played==84 && !t.fishRequests && !t.exits);
    assert(!t.pedLists && !t.radiusScans && !c.flight.natural.scanned && !c.locator.tracking);
    puts("PASS daylight preview: no ambient ped queries or debug Find across 84 actions");
    press("清除所有测试鸟");step(++now);
    drain();assert(t.deleteCalls==84 && !previewEntity.valid() && !t.blockedEvents && t.wildAllowed && !t.collisionOff);
    assert(t.requests==t.releases);
    t=Test{};c={};t.list.count=1;
    press("播放所选动作一次");step(++now);
    assert(!t.spawn && row("动作进度").info_text.ends_with("请朝向地面"));
    t.ground=true;t.holdSpawn=true;
    press("播放所选动作一次");step(++now);
    press("清除所有测试鸟");step(++now);
    t.holdSpawn=false;step(++now);
    assert(!t.starts && !previewEntity.valid() && t.deleteCalls==1 && c.jobs.empty());
    goTo(menu::Behaviour);
    assert(!commands.load());
    auto changeAction=[&](std::string_view action) {
        const U spawn=t.spawn,releases=t.releases,deleted=t.deleteCalls;
        const V at=c.preview.at;
        press(action);step(++now);
        assert(c.preview.state==Preview::Retiring && !t.playing);
        step(now+=80);
        assert(t.spawn==spawn && t.releases==releases && t.deleteCalls==deleted);
        step(now+=50);
        assert(t.deleteCalls==deleted+1 && !previewEntity.valid() && t.releases==releases);
        step(now+=16);step(now+=16);step(now+=16);
        if(c.preview.kind==3) step(now+=16);
        assert(t.spawn==spawn+1 && c.preview.state==Preview::Playing && dist(at,c.preview.at)<.0001f);
        assert(t.releases==releases+1);
    };
    for(U k=1;k<speciesCount;++k) {
        t=Test{};c={};t.ground=true;t.water=false;t.list.count=1;
        assert(reg.notify_int(speciesHandle,k) && panel.refresh(c));
        step(++now);
        auto visible=reg.snapshot_items(menu::id);
        for(auto& r:visible) assert(r.label!="翠鸟俯冲捕鱼并返回" && r.label!="试听翠鸟飞行叫声" && r.label!=displayed("在水边栖枝生成翠鸟"));
        for(auto& r:visible) assert(r.label!="Signature" && r.label!="Play Signature");
        for(const auto& a:menu::actions)
            assert((a.kind==k)==std::any_of(visible.begin(),visible.end(),[&](const auto& r){return r.label==displayed(a.label);}));
        press(previewMenu::displays[selectedSpecies.load()]);step(++now);step(++now);step(++now);
        if(k==3) step(++now);
        assert(t.currentBird==species[k].hash && previewEntity==t.kf && t.oneShot);
        assert((k==2?songIndex(t.active)!=~0u:clips::same(t.active,species[k].display)) &&
               c.preview.state==Preview::Playing);
        assert(std::abs(std::cos(t.heading-t.spawnYaw))<.001f);
        assert(reg.notify_int(row("观察角度").handle,2));step(++now);
        assert(std::abs(t.heading-t.spawnYaw)<.001f && t.spawn==1 && t.starts==1);
        assert(reg.notify_int(row("观察角度").handle,0));
        if(k==1) {
            changeAction("夜鹭静立观望");
            assert(clips::same(t.active,heronIdle));
            assert(std::abs(t.loc.z-t.groundZ-.0628f*species[1].scale)<.0001f);
            step(now+=9900);assert(c.preview.state==Preview::Playing);
            step(now+=110);assert(c.preview.state==Preview::Held);
        } else if(k==2) {
            assert(c.thrush.playing && c.thrush.test && c.thrush.voice==Voice::Blackbird);
            assert(c.thrush.take==songIndex(t.active) && t.active.ms==duration(Voice::Blackbird,3,c.thrush.take));
            step(now+=t.active.ms-100);assert(c.thrush.playing);
            step(now+=100);assert(!c.thrush.playing && c.preview.state==Preview::Held);
            U previous=songIndex(t.active),heard=1u<<previous;
            for(U i=1;i<2*std::size(songClips);++i) {
                if(i%std::size(songClips)==0) heard=0;
                changeAction("乌鸫抬头鸣唱");
                const U take=songIndex(t.active);
                assert(take<std::size(songClips) && take!=previous && !(heard&(1u<<take)));
                assert(c.thrush.playing && c.thrush.take==take && duration(c.thrush.voice,3,take)==t.active.ms);
                previous=take;heard|=1u<<take;
                step(now=c.preview.since+t.active.ms);
                assert(!c.thrush.playing && c.preview.state==Preview::Held);
            }
            press("试听乌鸫警戒声");step(++now);drain();
            assert(!previewEntity.valid() && t.deleteCalls==t.spawn);
            assert(c.thrush.playing && c.thrush.test && c.thrush.voice==Voice::Alarm);
            previous=c.thrush.take;heard=1u<<previous;
            for(U i=1;i<2*std::size(alarmTakes);++i) {
                if(i%std::size(alarmTakes)==0) heard=0;
                step(now=c.thrush.since+duration(Voice::Alarm,3,previous));
                assert(!c.thrush.playing);
                press("试听乌鸫警戒声");step(++now);drain();
                assert(c.thrush.playing && !previewEntity.valid() && c.thrush.take!=previous);
                previous=c.thrush.take;
                assert(previous<std::size(alarmTakes) && !(heard&(1u<<previous)));
                heard|=1u<<previous;
            }
            step(now+=duration(Voice::Alarm,3,c.thrush.take)-100);assert(c.thrush.playing);
            // Pin the original three-bout take for the exact distance fixture below.
            c.preview.walks.order[0]=0;c.preview.walks.cursor=0;
            press("乌鸫快走急停");step(++now);step(++now);step(++now);
            assert(!c.thrush.playing && clips::same(t.active,groundWalk));
            const V start=c.preview.at;
            assert(std::abs(start.z-t.groundZ-.0807f)<.0001f);
            auto travel=[&](U ms) {step(now=c.preview.since+ms);return dist(t.loc,start);};
            assert(travel(150)<.0001f);
            t.animTime=.06f;assert(std::abs(travel(370)-walkDistance(300,walkTakes[0]))<.0001f);
            t.animTime=0;
            assert(travel(600)>.12f && dist(t.loc,start)<.24f);
            assert(std::abs(travel(940)-.300f)<.001f);
            const V pause1=t.loc;
            travel(1900);assert(dist(t.loc,pause1)<.00001f);
            assert(travel(2300)>.4f && dist(t.loc,start)<.55f);
            assert(std::abs(travel(2800)-.654f)<.001f);
            const V pause2=t.loc;
            travel(3800);assert(dist(t.loc,pause2)<.00001f);
            assert(travel(4200)>.72f && dist(t.loc,start)<.84f);
            assert(std::abs(travel(4650)-.900f)<.001f);
            const V finish=t.loc;
            travel(5000);assert(dist(t.loc,finish)<.00001f && c.preview.state==Preview::Held);
            assert(dist(c.preview.at,finish)<.00001f);
            assert(reg.notify_int(row("观察角度").handle,1));
            step(++now);assert(dist(t.loc,finish)<.00001f);
            assert(reg.notify_int(row("观察角度").handle,0));
            WalkSurface slope{};
            t.slope=.1f;
            const V from={0,0,start.z};
            assert(slope.probe(from,0,walkTakes[0]) && std::abs(slope.at(from,0,1700).z-start.z-.030f)<.0001f);
            t.slope=.5f;assert(!slope.probe(from,0,walkTakes[0]));t.slope=0;
            changeAction("乌鸫拔出并吞下蚯蚓");step(++now);
            assert(clips::same(t.active,wormPull) && t.prop && t.propHash==earthworm && !t.fishVisible);
            assert(dist(t.loc,finish)<.00001f && dist(t.loc,c.preview.at)<.00001f);
            t.animTime=57.f/144.f;step(now+=1010);
            assert(t.fishVisible && std::abs(t.fish.z-t.groundZ-.00419f)<.0001f);
            for(float yaw:previewMenu::angles) {
                const Site anchor{t.loc,{-std::sin(yaw),std::cos(yaw),0}};
                const auto f67=anchor.point(-.00729421f*1.5f,.08579428f*1.5f,.00782033f*1.5f);
                const auto baked=Controller::BillContact::measure(t.kf,anchor,67.f);
                assert(dist(baked.grip,f67)<.00002f);
                t.robinPose=t.bones=true;t.robinFrame=anchor;
                // Even when the script is two frames behind, use the live head.
                const auto live=Controller::BillContact::measure(t.kf,anchor,65.f);
                assert(std::string_view(live.method)=="bill" && dist(live.grip,f67)<.00002f);
                t.robinPose=t.bones=false;
            }
            puts("PASS blackbird bill contact at 5 headings, corrected lateral axis and delayed animation clock");
            t.animTime=0;step(now+=90);
            assert(t.fishVisible && c.wormShown && t.fishScale>1.49f && dist(t.loc,t.fish)<.3f);
            step(now+=740);assert(t.prop && t.fishScale<1.f);
            step(now+=160);assert(!t.prop && !c.wormShown && t.deletes==1);
            t.directFish=true;
            changeAction("乌鸫拔出并吞下蚯蚓");step(++now);
            step(now+=1150);assert(t.prop && c.wormShown && t.fishVisible);
        } else if(k==3) {
            assert(clips::same(t.active,species[3].display));
            const auto before=t.jointReads;
            t.bones=true;
            for(auto ms:{100u,280u,330u,1000u,1699u,1700u,1800u}) step(now=c.preview.since+ms);
            assert(c.preview.poseSamples==3 && t.jointReads==before+21 && !t.radiusScans);
            t.bones=false;
            puts("PASS three bounded pose samples, no area queries");
            changeAction("夜鹰张嘴鸣叫");
            assert(!c.preview.poseSamples);
            assert(clips::same(t.active,nightCall) && c.song.playing);
            puts("PASS Wing Lift to Night Call waits for retirement and creates a new preview");
            {
                const auto deleted=t.deleteCalls,releases=t.releases;
                t.delayedStop=true;
                press("夜鹰闭眼睡觉");step(++now);
                press(previewMenu::displays[selectedSpecies.load()]);step(now+=80);
                press("夜鹰闭眼睡觉");step(now+=100);
                step(now+=1050);
                assert(c.cleanup.blocked && !c.cleanup.next && !previewEntity.valid() && t.playing);
                assert(t.releases==releases && t.deleteCalls==deleted && c.jobs.empty());
                t.delayedStop=false;
            }
            press("夜鹰闭眼睡觉");step(++now);drain();step(++now);step(++now);step(++now);
            assert(t.skin==NightjarOutfit::asleep && clips::same(t.active,daySleep));
            assert(std::abs(t.loc.z-t.groundZ-.0538f*species[3].scale)<.0001f);
            changeAction("夜鹰张嘴鸣叫");
            assert(t.skin==NightjarOutfit::awake && clips::same(t.active,nightCall));
            assert(c.song.playing && c.song.test && t.outfitRequests==t.outfitReleases);
        }
        assert(reg.notify_int(speciesHandle,0));step(++now);
        drain();assert(!c.song.playing && !c.thrush.playing && !previewEntity.valid() && t.deleteCalls==t.spawn && t.requests==t.releases);
        if(k==2) {
            assert(!t.prop && !c.wormShown && t.deletes==2 && t.modelReleases==t.modelRequests);
            puts("PASS blackbird three runs, two full stops, ground fit, song, alarm, worm grip and swallow");
            assert(reg.notify_int(speciesHandle,2) && panel.refresh(c));step(++now);
            c.preview.walks={};
            U previous=~0u,seen=0;
            for(U i=0;i<2*std::size(walkTakes);++i) {
                if(i%std::size(walkTakes)==0) seen=0;
                if(i) changeAction("乌鸫快走急停");
                else {press("乌鸫快走急停");step(++now);step(++now);step(++now);}
                const auto* take=walkTake(t.active);
                assert(take && c.preview.route.take==take && c.preview.state==Preview::Playing);
                const U index=U(take-walkTakes);
                assert(previous!=index && !(seen&(1u<<index)));
                seen|=1u<<index;previous=index;
                const V start=c.preview.walkOrigin;
                for(U f=1;f<take->frames;++f) {
                    step(now=c.preview.since+(1000*f+30)/60);
                    assert(std::abs(dist(t.loc,start)-take->metres[f]*species[2].scale)<.001f);
                }
                assert(c.preview.state==Preview::Held && !c.thrush.playing);
            }
            press("清除所有测试鸟");step(++now);drain();
            assert(!previewEntity.valid() && t.requests==t.releases && t.spawn==t.deleteCalls);
            puts("PASS two complete shuffles of five routes, four matched songs, three alarms and cleanup");
            assert(reg.notify_int(speciesHandle,0) && panel.refresh(c));step(++now);
        }
    }
    for(U k=0;k<speciesCount;++k) {
        t=Test{};c={};t.list.count=1;t.ground=true;t.water=false;
        assert(reg.notify_int(speciesHandle,k) && reg.notify_int(row("生成方式").handle,1));
        step(++now);press("在眼前生成");step(++now);step(++now);step(++now);
        if(k==3) step(++now);
        assert(c.preview.fixed && c.preview.state==Preview::Held && t.frozen && t.spawn==1);
        assert(clips::same(t.active,k==2?groundWalk:rest));
        const V locked=t.loc;
        assert(t.blockedEvents && t.collisionOff && c.flock.empty() && c.flight.birds.empty());
        t.hour=18;step(now+=65000);
        assert(t.starts==1 && !c.song.playing && !c.thrush.playing && !t.fishRequests && !t.exits);
        if(k==0) {
            goTo(menu::Preview);
            press("播放所选动作一次");
        } else if(k==2) press("乌鸫快走急停");
        else changeAction(k==1?"夜鹭静立观望":"夜鹰张嘴鸣叫");
        step(++now);drain();step(++now);step(++now);step(now+=1050);
        assert(t.oneShot && t.spawn==2 && t.starts==2 && c.preview.state==Preview::Playing && dist(t.loc,locked)<.0001f);
        if(k==3) assert(t.hour==18 && c.song.test && c.song.playing && clips::same(t.active,nightCall));
        step(now+=t.active.ms+100);
        assert(c.preview.state==Preview::Held && dist(t.loc,locked)<.0001f && !c.song.playing);
        assert(reg.notify_int(row("生成方式").handle,0));step(++now);drain();
        assert(!previewEntity.valid() && t.deleteCalls==t.spawn && t.requests==t.releases);
        if(!k) {goTo(menu::Behaviour);step(++now);}
    }
    puts("PASS Hold Still on all four species, stationary playback, safe first action and clean return to Natural");
    for(U k=0;k<speciesCount;++k) {
        t=Test{};c={};t.list.count=1;t.water=false;
        if(k) {t.playerAt=wildSites::locations(k,wildSites::Role::Roost).front().at;t.playerAt.x-=25;}
        assert(reg.notify_int(speciesHandle,k) && reg.notify_int(row("生成方式").handle,1));
        step(++now);press(k?"在附近栖息地生成":"在水边栖枝生成翠鸟");step(++now);
        assert(c.jobs.size()==1 && c.jobs.front().previewTicket==c.preview.ticket);
        step(++now);step(++now);
        if(k==3) step(++now);
        assert(t.spawn==1 && c.preview.fixed && t.frozen && c.preview.state==Preview::Held);
        assert(dist(t.loc,t.spawnAt)<.0001f && c.flight.birds.empty() && c.flock.empty());
        assert(reg.notify_int(row("生成方式").handle,0));step(++now);drain();
        assert(!previewEntity.valid() && t.deleteCalls==1 && t.releases==t.requests);
    }
    puts("PASS Hold Still at real habitat sites and kingfisher perch");
    {
        t=Test{};c={};t.list.count=1;t.ground=true;t.water=false;t.outfitPending=true;
        press(previewMenu::displays[selectedSpecies.load()]);step(++now);step(++now);step(now+=50);
        assert(!t.starts && c.preview.state==Preview::Loading && t.outfitRequests==1);
        t.outfitPending=false;step(now+=16);
        assert(!t.starts && c.preview.outfit.applied);
        step(now+=16);step(now+=16);
        assert(t.starts==1 && c.preview.state==Preview::Playing);
        press("夜鹰张嘴鸣叫");step(++now);
        press("夜鹰闭眼睡觉");step(now+=80);
        press("夜鹰张嘴鸣叫");step(now+=70);
        assert(c.cleanup.busy && c.jobs.empty());
        step(now+=16);
        assert(c.preview.state==Preview::Queued && c.jobs.size()==1);
        press("夜鹰闭眼睡觉");step(now+=16);
        drain();step(now+=16);step(now+=16);step(now+=16);
        assert(c.jobs.empty() && t.spawn==3 && t.deleteCalls==2 && t.starts==2 && clips::same(t.active,daySleep));
        press("清除所有测试鸟");step(++now);drain();
        assert(t.requests==t.releases && t.spawn==t.deleteCalls && !previewEntity.valid());
        puts("PASS stalled stop, pending skin, rapid preview clicks and latest action while queued");
    }
    {
        t=Test{};c={};t.list.count=1;t.ground=true;t.groundZ=0;t.water=false;t.perch=false;
        assert(reg.notify_int(speciesHandle,3));step(++now);
        press("在眼前生成");step(++now);step(++now);step(++now);
        assert(c.flock.size()==1 && clips::same(t.active,daySleep) && !previewEntity.valid());
        const V home=t.loc;
        c.dice.seed(7);t.hour=18;
        U flights=0;
        bool previous=false;
        for(U frame=0;frame<2400;++frame) {
            step(now+=33);
            auto& b=c.flock.front();
            if(b.flight.active && !previous) ++flights;
            previous=b.flight.active;
            assert(b.anchored && !c.song.playing && b.motion.dict!=nightCall.dict);
        }
        assert(t.beats && t.glide && flights>=2 && t.lateral>3.f && !c.song.count);
        t.hour=6;
        for(U frame=0;frame<250;++frame) step(now+=33);
        assert(clips::same(t.active,daySleep) && t.skin==NightjarOutfit::asleep && !c.song.playing);
        assert(dist(home,t.loc)<.001f);
        t.playerAt=t.loc;t.playerAt.x-=2.2f;step(++now);assert(c.flock.front().anchored);
        t.playerAt.x+=.8f;step(++now);assert(!c.flock.front().anchored && t.exits==1);
        press("清除所有测试鸟");step(++now);drain();
        assert(c.flock.empty() && t.requests==t.releases);
        puts("PASS natural camera spawn, silent dusk hunting flights, dawn sleep and close flush");
    }
    for(U k=1;k<speciesCount;++k) {
        using Role=wildSites::Role;
        t=Test{};c={};c.dice.seed(77);t.list.count=1;t.water=k==1;t.hour=k==1?22:12;
        auto atlas=wildSites::locations(k,k==3?Role::Ground:wildSites::routine(k,t.hour));
        t.playerAt=atlas[atlas.size()/2].at;t.playerAt.x-=38;t.listener=t.playerAt;
        t.pond=k==1?+[](V v,float& z){z=v.z-2;return true;}:nullptr;
        assert(reg.notify_int(speciesHandle,k));step(++now);
        press("在附近栖息地生成");step(++now);
        assert(t.spawn==1 && c.jobs.front().kind==k && c.jobs.front().anchored);
        if(k==2) {t.ground=true;t.groundZ=t.spawnAt.z-.0538f*species[2].scale;}
        t.loc=t.spawnAt;step(++now);step(++now);
        assert(c.flock.size()==1 && !c.flock.front().wild);
        auto& b=c.flock.front();
        assert(b.anchored && !b.flight.active);
        if(k==1) {
            assert(b.role==Role::Shallows && clips::same(b.motion,heronIdle));
            // Sample independent decisions at a known wet site, including the cooldown.
            U strikes=0,stands=0;
            b.moveAfter=~0u;
            for(U i=0;i<55;++i) {
                if(b.turnLength) step(now+=1500);
                assert(b.started);
                if(b.motion.dict==species[1].display.dict) ++strikes;else ++stands;
                step(now+=b.motion.ms);step(++now);
            }
            assert(strikes && stands>strikes*3 && b.anchored);
            t.playerAt=b.at;t.playerAt.x-=35;
            t.hour=12;Controller::interrupt(b);b.role=Role::Roost;
            for(U i=0;i<16;++i) {
                step(++now);if(b.turnLength) step(now+=1500);
                assert(clips::same(b.motion,heronIdle));step(now+=heronIdle.ms);
            }
            puts("PASS night heron watches, strikes intermittently only in shallows, rests by day");
        }
        if(k==2) {
            t.playerAt=b.at;t.playerAt.x-=40;
            assert(walkTake(b.motion) && b.route.take==walkTake(b.motion));
            const float travel=b.route.length();
            step(now+=b.motion.ms);
            assert(std::abs(dist(t.loc,t.spawnAt)-travel)<.002f);
            b.moveAfter=~0u;
            U walks=1,pulls=0,rests=0;
            for(U i=0;i<35;++i) {
                step(++now);
                if(b.turnLength) step(now+=1200);
                assert(b.started && b.anchored && !b.flight.active);
                if(b.motion.dict==wormPull.dict) {
                    ++pulls;step(now+=1200);assert(t.prop && c.wormShown);step(now+=wormPull.ms-1200);
                } else {
                    if(walkTake(b.motion)) {assert(b.route.take==walkTake(b.motion));++walks;}
                    else {assert(clips::same(b.motion,clips::Idle[0]));++rests;}
                    step(now+=b.motion.ms);
                }
            }
            assert(pulls && walks>pulls && rests && b.anchored && now-b.born>35000 && !c.thrush.count);
            b.role=Role::Roost;t.hour=7;
            for(int i=0;i<12 && !c.thrush.playing;++i) {step(++now);if(!c.thrush.playing) step(now+=rest.ms);}
            assert(c.thrush.playing && !c.thrush.test && c.thrush.voice==Voice::Blackbird);
            t.hour=22;step(++now);
            assert(!c.thrush.playing && clips::same(b.motion,rest));
            t.flee=true;step(++now);
            assert(!b.anchored && c.thrush.playing && c.thrush.voice==Voice::Alarm);
            step(now+=1700);assert(!c.thrush.playing);
            assert(mixBlackbird({0,90,0},{},0).left>.1f && !mixBlackbird({0,125,0},{},0).right);
            puts("PASS varied foraging beyond 35 s, perch song, night rest, alarm, 125 m cutoff");
        }
        if(k==3) {
            step(++now);assert(clips::same(t.active,daySleep) && t.skin==NightjarOutfit::asleep);
            step(now+=80000);assert(b.anchored && !c.song.playing && clips::same(t.active,daySleep));
            t.hour=18;step(++now);step(++now);
            assert(t.skin==NightjarOutfit::awake && !clips::same(t.active,daySleep));
            b.moveAfter=~0u;
            for(t.hour=18;t.hour<22;++t.hour) {
                c.armSong(now,1);step(now+=61001);step(++now);
                assert(!c.song.scheduled && !c.song.count && !c.song.playing && !c.song.source.valid());
                assert(b.period && b.motion.dict!=nightCall.dict && t.skin==NightjarOutfit::awake);
            }
            step(++now);
            assert(c.song.scheduled && c.song.delay>=21000 && c.song.delay<=61000 && !c.song.repeats);
            step(now+=c.song.delay-1);assert(!c.song.playing);
            step(++now);
            assert(c.song.playing && !c.song.test && c.song.source==b.e && clips::same(t.active,nightCall));
            t.hour=23;step(++now);t.hour=0;step(++now);
            assert(c.song.playing && c.song.count==1 && clips::same(t.active,nightCall));
            t.hour=21;step(++now);
            assert(!c.song.playing && !c.song.source.valid() && !c.song.scheduled);
            assert(b.anchored && b.motion.dict!=nightCall.dict && !clips::same(t.active,nightCall));
            // Do not start a queued call if the clock changes before its dictionary loads.
            t.hour=22;step(++now);t.loaded=false;step(now+=c.song.delay);
            assert(b.motion.dict==nightCall.dict && !b.started && !c.song.playing);
            t.hour=18;t.loaded=true;step(++now);
            assert(b.motion.dict!=nightCall.dict && !c.song.playing && c.song.count==1);
            t.hour=5;step(++now);
            assert(c.song.delay>=6000 && c.song.delay<=12000 && c.song.repeats>0);
            step(now+=13000);step(++now);
            assert(c.song.playing && !c.song.test && clips::same(t.active,nightCall));
            t.hour=6;step(++now);step(++now);
            assert(!c.song.playing && clips::same(t.active,daySleep));
            assert(t.outfitRequests==t.outfitReleases);
            t.hour=23;step(++now);assert(c.song.delay>=21000 && !c.song.repeats);
            puts("PASS nightjar dusk activity, 22:00 calls, midnight, clock jumps, 05:00 bursts and 06:00 silence");
        }
        assert(!c.locator.tracking && !c.census[k][0] && row("上次查找（120 米）").info_text=="未查找");
        const auto queries=t.pedLists;
        press("查找一次（120 米）");step(++now);
        assert(c.findRequests==1 && c.locator.kind==k && c.locator.target==t.kf && c.census[k][0] && t.pedLists==queries);
        assert(reg.notify_int(speciesHandle,0));step(++now);
        assert(c.flock.size()==1 && !t.deleteCalls && !c.locator.tracking);
        assert(reg.notify_int(speciesHandle,k));step(++now);
        press("清除所有测试鸟");step(++now);drain();
        assert(c.flock.empty() && t.deleteCalls==1 && t.requests==t.releases);
        if(k==2) assert(!t.prop && !c.wormShown);

        t=Test{};c={};t.list.count=1;t.ground=true;t.holdSpawn=true;
        press(previewMenu::displays[selectedSpecies.load()]);step(++now);
        assert(c.jobs.size()==1 && reg.notify_int(speciesHandle,0));
        step(++now);t.holdSpawn=false;step(++now);
        assert(!previewEntity.valid() && t.deleteCalls==1 && c.jobs.empty() && !t.starts);
    }
    t=Test{};c={};t.list.count=1;t.ground=true;t.water=false;
    {
        t.mixed=true;
        c.flight.remember({10,20},true);
        c.flight.remember({14,24},true,true);
        c.flight.remember({5,15},false);
        for(U k=1;k<speciesCount;++k) {
            c.flock.push_back({{10+k,20+k},k,now,false,false});
            c.flock.push_back({{14+k,24+k},k,now,true,false});
        }
        c.enqueue({}, {0,1,0},now,false,false,false,nullptr,{},2);
        c.enqueue({}, {0,1,0},now,false,true,false,nullptr,{},3);
        c.locator.start({12,22},now,2);
        bool switched=false;
        U cmd=CallPreview,clicks=0,perched=0;
        c.testTick(++now,true,switched,cmd,clicks,perched);
        assert(!cmd && c.cleanup.next==CallPreview && t.deleteCalls==4 && t.removed==(15u<<10));
        assert(!c.locator.tracking && !t.pedLists && !t.radiusScans);
        assert(c.flock.size()==3 && std::all_of(c.flock.begin(),c.flock.end(),[](const auto& b){return b.wild;}));
        assert(c.flight.birds.size()==2 && c.flight.wild({14,24}) && !c.flight.owns({5,15}));
        wildEnabled.store(true);t.modelReady=false;c.spawnTick(++now,t.player,0);
        assert(c.jobs.size()==1 && c.jobs.front().wild && !t.spawn);
        c.testTick(++now,true,switched,cmd,clicks,perched);
        assert(cmd==CallPreview && !c.cleanup.busy);
        wildEnabled.store(false);c.spawnTick(++now,t.player,0);
        assert(c.jobs.empty() && t.modelReleases==t.modelRequests);
        puts("PASS global cleanup of four species preserves native and wild entities and wild tasks, zero search");
    }
    t=Test{};c={};t.list.count=1;t.ground=true;t.water=false;
    {
        assert(reg.notify_int(speciesHandle,0) && panel.refresh(c));
        t.holdSpawn=true;press("在眼前生成");step(++now);
        assert(t.spawn==1 && c.jobs.front().task.active && !c.jobs.front().kind);
        assert(reg.notify_int(speciesHandle,3) && panel.refresh(c));
        press("夜鹰闭眼睡觉");press("夜鹰张嘴鸣叫");press("夜鹰展翅");step(++now);
        assert(c.cleanup.busy && c.cleanup.next==WingPreview && t.spawn==1 && !t.starts);
        t.holdSpawn=false;step(++now);
        assert(!t.starts && t.deleteCalls==1 && c.jobs.empty() && !t.reveals);
        drain();step(now+=16);step(now+=16);step(now+=16);
        assert(t.spawn==2 && t.starts==1 && clips::same(t.active,species[3].display));
        changeAction("夜鹰张嘴鸣叫");
        assert(t.spawn==3 && t.starts==2 && clips::same(t.active,nightCall) && c.song.playing);
        changeAction("夜鹰张嘴鸣叫");
        assert(t.spawn==4 && t.starts==3 && clips::same(t.active,nightCall) && c.song.count==2);
        press("清除所有测试鸟");step(++now);drain();
        assert(t.spawn==t.deleteCalls && t.requests==t.releases && !c.song.playing);
        puts("PASS cancelled active kingfisher spawn, same-tick last choice, wings to call, repeat call with fresh bird");
    }
    t=Test{};c={};t.list.count=1;t.ground=true;t.water=false;
    // DELETE_PED can clear its argument before DOES_ENTITY_EXIST stops
    // returning true. A stale reveal at 200 ms must not touch that handle.
    selectedSpecies.store(2);
    c.tick(++now,t.player,true,PullPreview);
    c.tick(now+=16,t.player,true,0);
    c.tick(now+=16,t.player,true,0);
    assert(c.preview.state==Preview::Playing && !c.checks.empty());
    t.visible=false;t.alpha=0;t.denyDelete=true;
    c.tick(now+=204,t.player,true,WalkPreview);
    for(U i=0;i<4;++i) c.tick(now+=50,t.player,true,0);
    assert(t.deleteCalls==1 && !t.released && !t.visible && c.checks.empty() && !previewEntity.valid());
    c.tick(now+=1100,t.player,true,0);
    assert(!t.visible && !t.released && t.requests==t.releases+1 && c.cleanup.blocked && t.spawn==1);
    t.removed|=1u<<3;
    c.tick(now+=100,t.player,true,0);
    assert(t.requests==t.releases && !c.cleanup.busy && t.spawn==1 && t.deleteCalls==1);
    selectedSpecies.store(0);
    puts("PASS no second release or delayed reveal of a deleted preview");
    t=Test{};c={};t.list.count=1;t.ground=true;t.water=false;
    FieldCheck check;check.enabled=true;
    heronPools.verified=std::size(HeronPools::targets);
    for(U i=0;i<2400 && check.enabled;++i) {
        now+=20;
        const U cmd=check.tick(c,now,true,0);
        c.tick(now,t.player,true,cmd);
    }
    drain();assert(!check.enabled && check.passed==std::size(check.cases) && !previewEntity.valid() && !t.prop);
    puts("PASS opt-in field check, eight actions, no residual preview or prey");
    t=Test{};c={};t.list.count=1;t.hour=21;
    t.playerAt=wildSites::nightjarHawking[0].at;t.playerAt.y-=150;t.listener=t.playerAt;
    wildEnabled.store(true);heronPools.verified=1;
    for(U k=1;k<speciesCount;++k) c.lastDraw[k]=now;
    c.armSong(now,1);step(now+=6100);
    assert(!c.song.playing && !c.song.count && !c.song.scheduled);
    t.hour=22;c.armSong(now,1);step(now+=6100);
    assert(c.song.playing && !c.song.source.valid() && dist(t.playerAt,c.song.at)>95.f);
    t.hour=19;step(++now);assert(!c.song.playing && c.song.count==1);
    t.hour=0;c.armSong(now,1);step(now+=6100);
    assert(c.song.playing && !c.song.source.valid());
    step(now+=nightCall.ms+100);assert(!c.song.playing && c.song.count==2);
    assert(mixNightjar({0,180,0},{},0).left>.10f && !mixNightjar({0,250,0},{},0).right);
    assert(mixNightjar({120,0,0},{},0).right>mixNightjar({120,0,0},{},0).left);
    puts("PASS distant nightjar at real atlas site, stereo and 250 m cutoff");
    // Drive the real candidate selector in daytime at a known blackbird site.
    t=Test{};c={};t.list.count=1;t.water=false;t.hour=12;
    t.playerAt={-4008,-3496,2.29f};t.projected=false;c.dice.seed(11);
    c.lastDraw[1]=c.lastDraw[3]=now;
    heronPools.verified=std::size(HeronPools::targets);
    wildEnabled.store(true);
    for(U i=0;i<30 && !t.spawn;++i) step(now+=6001);
    assert(t.spawn==1 && c.jobs.front().wild && c.jobs.front().kind==2);
    t.loc=t.spawnAt;step(++now);step(++now);
    assert(c.flock.size()==1 && c.flock.front().wild && t.currentBird==species[2].hash);
    assert(reg.notify_int(speciesHandle,2));step(++now);
    press("清除所有测试鸟");step(++now);drain();
    assert(c.flock.size()==1 && !t.deleteCalls);
    t.playerAt={};step(++now);
    assert(c.flock.empty() && t.deleteCalls==1 && t.requests==t.releases);
    assert(reg.notify_int(speciesHandle,0));
    wildEnabled.store(false);heronPools.verified=0;
    puts("PASS daytime habitat draw, manual clear preserves wild, range cleanup");
    puts("PASS habitat, locate, all-species cleanup and in-flight preview cancellation");
    puts("PASS three species: switch, private preview, named actions and cleanup");
    puts("PASS all 84 preview clips, 2 m pin, one-shot replay, AI isolation, remove and async cancellation");
    {
        t=Test{};c={};t.list.count=1;t.ground=true;t.water=false;
        t.modelReady=false;
        for(U i=0;i<100;++i) c.spawnTick(++now,t.player,100000);
        assert(c.jobs.size()==16 && !t.spawn && t.modelRequests==1);
        c.tick(++now,t.player,true,ClearBirds);
        assert(c.jobs.empty() && t.modelRequests==t.modelReleases && !t.spawn);
        t.loc.y=166;
        c.flight.remember(t.kf,true);
        c.flight.update(now+=200,t.player,{}, {},c.whistle);
        assert(t.released==1 && c.flight.birds.empty() && !t.deleteCalls);
        c.flight.remember(t.kf,false);
        c.flight.update(now+=200,t.player,{}, {},c.whistle);
        assert(t.released==1 && c.flight.birds.empty());
        t.currentBird=species[2].hash;
        t.loc={0,132,0};
        c.selected=2;
        for(U i=0;i<6;++i) c.flock.push_back({t.kf,2,now,false,false});
        c.flockTick(now+=200,t.player,true,ViewSpawn|FindSpecies);
        assert(c.jobs.empty() && !c.locator.tracking && c.flock.size()==6);
        c.flock.clear();
        c.flock.push_back({t.kf,2,now,true,false});
        t.dead=true;c.flockTick(now+=200,t.player,true,0);
        assert(t.released==2 && c.flock.empty() && !t.deleteCalls);
        puts("PASS bounded burst, 120-145 m resident slots, dead and distant ownership released, native birds untouched");
    }
    for(U failure=0;failure<3;++failure) {
        t=Test{};c={};t.list.count=1;t.ground=true;t.water=false;
        selectedSpecies.store(3);
        t.loaded=failure!=0;
        c.tick(++now,t.player,true,CallPreview);
        for(int i=0;i<3;++i) c.tick(now+=16,t.player,true,0);
        if(failure==2) c.tick(now+=16,t.player,true,0);
        t.playing=false;
        c.tick(now+=failure==0?6100:1600,t.player,true,0);
        assert(c.preview.state==Preview::Failed && previewEntity.valid());
        const std::string reason=c.preview.info;
        for(int i=0;i<10;++i) c.tick(now+=50,t.player,true,0);
        assert(c.preview.state==Preview::Empty && !previewEntity.valid() && !c.cleanup.busy);
        assert(t.modelReleases==t.modelRequests && t.requests==t.releases && t.outfitReleases==t.outfitRequests);
        assert(t.deleteCalls==1 && !t.released && reason==c.preview.info && !c.song.playing);
    }
    selectedSpecies.store(0);
    puts("PASS failed load, start and interrupted preview retire automatically and keep the reason");
    t=Test{};c={};t.dying=true;t.water=false;
    c.flight.remember(t.kf,true);
    step(++now);step(++now);
    assert(t.starts==1 && clips::same(t.active,clips::Death[0]) && !t.moves);
    t.dead=true;step(now+=120);
    assert(t.starts==1 && c.flight.birds.empty() && t.released==1 && !t.deleteCalls);
    puts("PASS dying pose once, no steering or control over dead birds");
    panel.detach(api);assert(reg.submenu_count()==0 && !reg.invoke_action(refreshBirds.handle));
    for(U l=0;l<13;++l) {
        auto localize=[l](const gbwmenu::Word& word){return std::string(gbwglyph::safe(word[l],l));};
        assert(panel.mount(api,l) && panel.refresh(c));
        auto items=reg.snapshot_items(menu::id);
        assert(items.size()==4 && items[0].label==localize(gbwmenu::pages[0]) && items[1].label==localize(gbwmenu::pages[5]) &&
               items[2].label==localize(gbwmenu::pages[1]) && items[3].label==localize(gbwmenu::maintenance));
        assert(reg.invoke_action(items[0].handle) && panel.refresh(c));
        auto sub=reg.snapshot_items(menu::id);
        assert(sub.size()==8 && sub[1].options.size()==4 && sub[1].label==localize(gbwmenu::selectSpecies) &&
               sub[2].label==localize(gbwmenu::pages[2]) && sub[3].label==localize(gbwmenu::spawnTest) &&
               sub[4].label==localize(gbwmenu::pages[3]) && sub[5].label==localize(gbwmenu::pages[4]) &&
               sub[6].label==localize(gbwmenu::speciesState) && sub[7].label==localize(gbwmenu::label(38)));
        for(U k=0;k<4;++k) {
            assert(sub[1].options[k]==localize(gbwmenu::species[k]));
            assert(reg.notify_int(sub[1].handle,k));
            for(U index=2;index<7;++index) {
                assert(reg.invoke_action(sub[index].handle) && panel.refresh(c));
                auto currentRows=reg.snapshot_items(menu::id);
                assert(currentRows.size()>2 && currentRows.front().label==localize(gbwstd::back));
                for(const auto& item:currentRows) {
                    assert(printable(item.label) && printable(item.description) && printable(item.info_text));
                    for(const auto& value:item.options) assert(printable(value));
                    assert(item.label!=localize(gbwmenu::label(56)) && item.label!=localize(gbwstd::log));
                    if(l!=9 && l!=10 && l!=12) {
                        assert(item.label.find("鸟")==std::string::npos && item.description.find("鸟")==std::string::npos);
                    }
                    assert(std::count_if(currentRows.begin(),currentRows.end(),[&](const auto& r){return r.label==item.label;})==1);
                }
                assert(reg.invoke_action(currentRows.front().handle) && panel.refresh(c));
            }
            assert(reg.invoke_action(sub[0].handle) && panel.refresh(c));
            for(U index=1;index<4;++index) {
                assert(reg.invoke_action(items[index].handle) && panel.refresh(c));
                auto page=reg.snapshot_items(menu::id);
                assert(page.front().label==localize(gbwstd::back));
                if(index==1) {
                    assert(page.size()==3 && page[1].handle==sub[1].handle && page[2].label==localize(gbwstd::points));
                    assert(selectedSpecies.load()==k);
                } else if(index==2) assert(page.size()==1);
                else {
                    assert(page.size()==4 && page[1].label==localize(gbwstd::log) && page[2].label==localize(gbwstd::logs) &&
                           page[3].label==localize(gbwmenu::label(56)));
                    assert(reg.invoke_action(page[1].handle) && commands.exchange(0)==Report);
                    assert(reg.invoke_action(page[3].handle) && commands.exchange(0)==ReloadBirds);
                    c.reports=100+k;
                    assert(panel.refresh(c) && reg.snapshot_items(menu::id)[2].info_text==std::to_string(c.reports));
                }
                assert(reg.invoke_action(page.front().handle) && panel.refresh(c) && menu::current.load()==menu::Home);
            }
            assert(reg.invoke_action(items[0].handle) && panel.refresh(c));
        }
        panel.detach(api);
        assert(!reg.submenu_count());
    }
    puts("PASS 13 native languages x 4 species x 4 top-level and 5 bird pages, shared species, global maintenance and native callbacks");
    gbwglyph::configure("zh-CN",true);
    assert(panel.mount(api,12) && panel.refresh(c));
    assert(reg.snapshot_items(menu::id)[1].label.find("栖")==std::string::npos);
    enter("鸟类调试");
    assert(reg.snapshot_items(menu::id)[1].options[1].find("Night Heron")!=std::string::npos);
    assert(reg.notify_int(row("选择鸟种").handle,2) && panel.refresh(c));
    enter("行为与鸣声");
    assert(findVisible("乌鸫拔出并吞下蚯蚓"));
    for(auto& item:reg.snapshot_items(menu::id)) {
        assert(item.label.find("蚯")==std::string::npos && item.description.find("喙")==std::string::npos);
    }
    panel.detach(api);
    assert(panel.mount(api,8) && panel.language==0 && reg.snapshot_items(menu::id)[0].label==gbwmenu::pages[0][0]);
    panel.detach(api);
    gbwglyph::current.store(gbwglyph::Font::Unspecified);
    puts("PASS constrained VISE font, mapped species and action labels, fallback isolated to the native menu");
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
    t.languageHash=0;
    d.tick(0,refreshLanguage(0));d.tick(200,refreshLanguage(200));
    assert(t.reads==1 && !t.sets);
    t.languageHash=0x137FA7ACu;t.labelResult=VISE_ERR_UNAVAILABLE;
    d.tick(1000,refreshLanguage(1000));
    assert(!d.registered && t.sets==1);
    t.labelResult=VISE_OK;
    d.tick(2000,refreshLanguage(2000));d.tick(3500,refreshLanguage(3500));
    assert(d.registered && t.sets==2 && !std::strcmp(t.shown,"普通翠鸟"));
    constexpr U hashes[]={0x08659ED8,0xAA176149,0x64CB58DA,0x16E0B732,0xC15B10C4,0xBCC4F740,0x0FFE1DB5,
                          0xCF079985,0x05EB1317,0xC74B7D3D,0x8CC421EB,0xA39448F0,0x137FA7AC};
    for(U i=0;i<13;++i) {
        t.languageHash=hashes[i];
        const U now=4000+1000*i;
        d.tick(now,refreshLanguage(now));
        assert(d.registered && t.sets==i+3 && !std::strcmp(t.shown,gbwmenu::species[0][i]));
        t.languageHash=0;
        d.tick(now+500,refreshLanguage(now+500));
        assert(t.sets==i+3 && !std::strcmp(t.shown,gbwmenu::species[0][i]));
    }
    d.clear();d.clear();assert(t.clears==1);
    t=Test{};d=mock();t.labelResult=VISE_ERR_INVALID_ARG;
    d.tick(0,12);d.tick(1000,12);d.clear();
    assert(!t.shown && t.sets==1 && !t.clears);
    t=Test{};
    puts("PASS discovery label: delayed load, retry, 13 language changes, temporary lookup failures, conflict and unload");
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
static void testBirdRoutes() {
    using namespace kf;
    for(U scenario=0;scenario<6;++scenario) {
        Controller::BirdTransit flight;
        t=Test{};t.ground=true;t.groundZ=0;t.water=false;t.perch=false;t.loc={0,6,.078f};
        bool hunt=scenario!=1;
        U k=hunt?3:2;t.currentBird=species[k].hash;
        const V start=t.loc;
        auto end=start;
        if(scenario==1) end.y+=8;
        if(scenario==2) end.x+=13;
        t.blocked=scenario==3;
        U now=0xffffff00u;
        assert(flight.begin(t.kf,k,start,end,0,1.2f,now,2,hunt));
        for(U i=0;i<420 && flight.active;++i) {
            auto prev=t.loc;
            if(i==38) {t.flee=scenario==4;if(scenario==5) now+=2500;}
            const U probes=t.rays;
            bool active=flight.tick(t.kf,now+=33);
            assert(active==flight.active && t.rays-probes<=4 && dist(t.loc,prev)<.55f);
        }
        assert(!flight.active && t.releases==3 && t.requests==3);
        if(scenario<3) {
            assert(flight.landed && !flight.released && dist(t.loc,end)<.0001f && t.beats && t.glide==hunt);
            if(hunt) assert(t.lateral>3.f);
        } else if(scenario==3) assert(!flight.landed && !flight.released && !t.moves);
        else assert(flight.released && !flight.landed && t.moves);
    }
    t=Test{};
    puts("PASS banked nightjar pursuit, glide, landing, relocation, blocked lane, interruption and timer wrap");
}
static void testFishingHours() {
    using namespace kf;
    shore::sites=perchFixture;
    Controller c;
    auto tick=[&](U now,U cmd=0){c.tick(now,t.player,true,cmd);};
    for(U h:{0,5,6,17,18,23}) {
        c={};t=Test{};t.hour=h;
        tick(1000);tick(1020);tick(1040);
        assert((t.fishRequests>0)==(h>=6 && h<18));
    }
    puts("PASS idle hunt boundaries");
    c={};t=Test{};t.hour=18;t.list.count=1;
    tick(1000,TestHunt);
    for(U now=1016;now<35000 && !c.staying;now+=16) tick(now);
    assert(c.debug && c.meals && c.staying && !t.prop);
    puts("PASS nighttime test");
    for(bool direct:{true,false}) {
        c={};t=Test{};t.hour=5;t.list.count=1;
        tick(1000,SpawnPerched);
        U now=1016;
        for(;now<59000;now+=16) tick(now);
        assert(c.staying && c.automatic && !t.fishRequests && !t.exits && !c.flight.wild(t.kf) &&
            c.flight.owns(t.kf) && c.watch.roost && c.flight.birds.front().forager);
        t.hour=6;tick(now); now+=16;
        assert(c.watch.wait>=7000 && !c.watch.roost);
        c.watch.shortLane=direct;
        bool flutter=false,plunge=false;
        t.hour=17;
        for(;now<100000 && !c.meals;now+=16) {
            tick(now);
            if(c.caught) t.hour=18;
            flutter|=clips::same(t.active,clips::Flutter[0]);
            plunge|=clips::same(t.active,clips::Flap[2]);
        }
        assert(c.meals==1 && c.staying && c.successes==1 && !t.prop && t.hour==18 && plunge && flutter!=direct);
        for(;now<150000;now+=16) tick(now);
        assert(c.staying && c.watch.roost && t.fishRequests==1 && !c.flight.natural.count);
        puts(direct?"PASS short plunge, no flutter, 18h feeding":"PASS hover, 18h feeding");
    }
    c={};t=Test{};t.hour=18;t.list.count=1;
    tick(1000,SpawnPerched);
    for(U now=1016;now<3800;now+=16) tick(now);
    assert(c.staying && c.watch.roost && !t.pitch);
    tick(3800,TestHunt);
    for(U now=3816;now<38000 && !c.meals;now+=16) tick(now);
    assert(c.debug && c.meals==1 && t.spawn==2 && t.deleteCalls==1 && !t.prop);
    puts("PASS replace auto watcher for Test Fishing after dark");
    c={};t=Test{};t.hour=6;t.list.count=1;
    c.spawnTick(1000,t.player,1);c.spawnTick(1016,t.player,0);
    for(U now=1032;now<10500 && !c.staying;now+=16) tick(now);
    assert(c.staying && c.automatic && !c.flight.wild(t.kf) && !t.fishRequests);
    puts("PASS free manual natural spawn seeks perch");
    static constexpr shore::Point both[] = {perchFixture[0],{{6,9,1.8f},0x03006886,true,1,{{0,8,0}}}};
    shore::sites=both;
    for(bool water:{false,true}){
        c={};t=Test{};t.hour=6;t.list.count=1;t.water=water;
        c.flight.settle(t.kf,{0,8,0},1000,both,{0,1,0});
        U now=1000;
        for(;now<3800;now+=16) tick(now);
        assert(c.staying);
        c.watch.move=water;
        for(;now<55000 && !(c.staying && dist(c.branch.base,both[1].at)<.1f);now+=16) tick(now);
        assert(c.staying && dist(c.branch.base,both[1].at)<.1f && !c.successes && !t.fishRequests && !c.meals);
        puts(water?"PASS water transfer":"PASS dry transfer");
    }
    shore::sites=perchFixture;t=Test{};
}
static void testWildSpawn() {
    using namespace kf;
    const V point{624.52f,2624.50f,4.92f};
    const bool wasOn=wildEnabled.exchange(true);
    for(U scenario=0;scenario<11;++scenario) {
        t=Test{};Controller c;
        t.playerAt={600,2624,5};t.list.count=0;t.projected=false;
        t.loc=point;
        c.enqueue(point,{0,1,0},100,false,true,false,nullptr,{},scenario%2+2);
        t.modelReady=false;
        c.spawnTick(120,t.player,0);
        assert(!t.spawn && c.jobs.size()==1);
        t.modelReady=true;
        if(scenario==0) t.projected=true;
        if(scenario==1) {t.rabbit=true;t.rabbitAt=point;t.list.count=1;}
        if(scenario==2) {t.rabbit=t.carcass=true;t.rabbitAt={620,2624,4};}
        if(scenario==3) {t.hit=true;t.impact=point;}
        if(scenario==4) t.noList=true;
        if(scenario==5) t.firing=true;
        c.wildSpawn.observe(t.player,200);
        c.spawnTick(200,t.player,0);
        if(scenario<6) {
            assert(c.jobs.empty() && !t.spawn && !t.deleteCalls && !t.released && !t.claims);
            if(scenario==3) {
                c.wildSpawn.observe(t.player,8000);
                assert(!c.wildSpawn.quiet(point,8000) && c.wildSpawn.quiet({660,2624,5},8000));
                assert(c.wildSpawn.quiet(point,45200));
            }
        } else {
            assert(t.spawn==1 && c.jobs.front().task.active);
            t.holdSpawn=true;c.spawnTick(250,t.player,0);t.holdSpawn=false;
            if(scenario==6) t.projected=true;
            if(scenario==7) {t.carcass=t.rabbit=true;t.rabbitAt=point;}
            if(scenario==8) {t.dead=true;t.currentBird=t.marshRabbit;}
            if(scenario==9) {t.firing=true;c.wildSpawn.observe(t.player,320);}
            c.spawnTick(330,t.player,0);
            assert(c.jobs.empty() && !t.released && !t.claims);
            assert(t.deleteCalls==(scenario!=8 && scenario!=10));
            assert(t.visible==(scenario==10) && c.flock.size()==(scenario==10));
            if(scenario==10) {
                t.currentBird=t.cottontail;t.dead=true;
                c.flockTick(350,t.player,true,0);
                LowFlight::relinquish(t.kf);
                assert(c.flock.empty() && !t.deleteCalls && !t.released && !t.claims);
            }
        }
        assert(t.modelRequests==t.modelReleases && !t.populate && !t.deferred);
    }
    t=Test{};
    WildSpawn guard;
    t.list.count=1;t.hit=t.rabbit=true;t.rabbitAt=t.impact=point;
    guard.observe(t.player,100);
    assert(guard.witness.e==t.sparrow && !guard.witness.dead);
    t.carcass=true;guard.observe(t.player,300);
    assert(guard.witness.dead);
    t.removed=1u<<2;guard.observe(t.player,500);
    assert(!guard.witness.e.valid() && !guard.quiet(point,20000));
    t.removed=0;t.impact.y+=2;guard.observe(t.player,800);
    assert(guard.witness.dead);
    t.rabbit=false;guard.observe(t.player,1000);
    assert(!guard.witness.e.valid() && !t.deleteCalls && !t.released && !t.claims);
    wildEnabled.store(wasOn);t=Test{};
    puts("PASS wild spawn: rabbit, hidden carcass, shot, delayed task, screen, missing list and reused handle");
}
int main() {
    using namespace kf;
    vise_host_api_v1 api{};api.invoke_native=fake;api.log=quiet;game::host=&api;
    testWildSpawn();
    {
        Plumage p;
        p.subscribed=true;
        p.observe(R"([vise-textures] served the keys of data\ttdb\props\ttdb_props_1_3.ttpf)");
        p.observe(R"([vise-textures] swapped the chunk table of data\ttdb\peds\ttdb_peds_2_3.ttpf)");
        assert(p.source==Plumage::Unknown && !p.indexed);
        p.observe(R"([vise-textures] served the keys of data\ttdb\peds\ttdb_peds_2_3.ttpf)");
        assert(p.source==Plumage::Serving && !p.replied);
        Plumage::receive(&p,{},game::view("\"FfF\""));
        assert(!p.replied);
        Plumage::receive(&p,{},game::view("\"1C7\""));
        assert(p.replied && !strcmp(p.describe(2),"已加载 3/3") && !strcmp(p.describe(3),"加载中 0/3"));
        p.observe("[vise-textures] unloaded cleanly");
        p.observe("[vise-textures] vise-textures 0.1.0 loaded (GTA VI 1.0.2.1 / VISE)");
        p.observe("[vise-textures] standby: no .dgtex texture files in mods/textures (nothing hooked)");
        assert(p.source==Plumage::Offline && !p.swapped && !p.indexed);
        assert(!strcmp(p.describe(2),"服务断开，上次加载 3/3"));
        p.observe(R"([vise-textures] status: [data\ttdb\peds\ttdb_peds_2_3.ttpf: index served, table swapped, 48 reads])");
        assert(p.source==Plumage::Serving);
        Plumage::receive(&p,{},game::view("\"FFF\""));
        for(U i=0;i<speciesCount;++i) assert(!strcmp(p.describe(i),"已加载 3/3"));
        puts("PASS plumage pool, late attach, stale provider, per-species readback");
    }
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
        shore::mapMode=1;
        map.update(100,true,t.player);
        assert(map.choices.size()==7946 && std::abs(shore::nearby(t.playerAt,1000).front().d-587.3f)<.1f);
        assert(std::count(mapPayload.begin(),mapPayload.end(),'[')==25);
        struct Render {U uploads{},draws{},destroyed{};} render;
        vise_draw_api_v1 d{};d.size=sizeof d;d.viewport_width=1920;d.viewport_height=1080;d.ctx=&render;
        d.create_canvas=[](void*,U w,U h) {assert(w==666 && h==948);return 37u;};
        d.update_canvas=[](void* ctx,U id,const uint8_t* image,size_t size,U stride) {
            assert(id==37 && image && size==666*948*4 && stride==666*4);
            ++static_cast<Render*>(ctx)->uploads;return 1;
        };
        d.draw_canvas=[](void* ctx,U id,float x,float y,float w,float h,float,float,float,float) {
            assert(id==37 && x>0 && y>0 && x+w<1920 && y+h<1080);
            ++static_cast<Render*>(ctx)->draws;return 1;
        };
        d.destroy_canvas=[](void* ctx,U id){assert(id==37);++static_cast<Render*>(ctx)->destroyed;};
        d.draw_text=[](void*,float,float,vise_str_view_t s,float,float,float,float,float,int32_t){assert(s.len);};
        d.draw_rect=[](void*,float,float,float,float,float,float,float,float,float){};
        d.draw_line=[](void*,float,float,float,float,float,float,float,float,float){};
        for(U k=0;k<speciesCount;++k) {
            selectedSpecies=k;
            map.update(200+k,true,t.player);
            assert(map.choices.size()>=1600 && map.frame.total==map.choices.size() && map.frame.shown==map.frame.total);
            assert(shore::pixels.size()==666*948*4 && std::count(mapPayload.begin(),mapPayload.end(),'[')==25);
            assert(map.choices.front().key/100000==k);
            drawLocator(nullptr,&d);drawLocator(nullptr,&d);
            assert(render.uploads==k+1 && render.draws==2*(k+1) && !render.destroyed);
        }
        map.update(300,false,t.player);assert(mapPayload=="[]" && shore::pixels.empty());
        drawLocator(nullptr,&d);assert(render.destroyed==1);
        map.update(301,true,t.player);drawLocator(nullptr,&d);
        assert(shore::liveCanvas==37 && render.uploads==5);
        scriptResources=std::make_unique<ScriptResources>();
        scriptResources->map=std::move(map);
        reload::shutdown();
        // Simulate a new module generation, with no final HUD callback in
        // the previous one. Native cleanup must wait for the proper threads.
        shore::liveCanvas=shore::uploadedRevision=0;
        shore::mapMode.store(0);
        ScriptResources next;
        assert(reload::handoff(next,false,320) && mapPayload=="[]" && render.destroyed==1);
        drawLocator(nullptr,&d);drawLocator(nullptr,&d);
        assert(render.destroyed==2 && !shore::retiredCanvas.load() && shore::pixels.capacity()==0);
        puts("PASS hot reload with live HUD releases its previous canvas exactly once on the next HUD callback");
        selectedSpecies=0;shore::mapMode=0;t.playerAt={};
        puts("PASS all four spawn atlases, native blip pagination and cleanup");
    }
    shore::sites=perchFixture;
    {
        wildEnabled=false;
        U now=1000;
        for(U scenario=0;scenario<6;++scenario) {
            t=Test{};t.list.count=1;t.water=false;t.ground=true;
            t.outfitPending=scenario==0;
            t.holdSpawn=scenario==1;
            t.directFish=scenario==2;
            t.modelReady=scenario!=3;
            selectedSpecies=scenario==2?2:3;
            scriptResources=std::make_unique<ScriptResources>();
            auto& previous=scriptResources->c;
            previous.tick(++now,t.player,true,scenario==2?PullPreview:CallPreview);
            for(int i=0;i<6;++i) previous.tick(now+=25,t.player,true,0);
            if(scenario==4) previous.tick(++now,t.player,true,ClearBirds);
            if(scenario==5) {
                previous.tick(++now,t.player,true,ClearBirds);
                for(int i=0;i<3;++i) previous.tick(now+=50,t.player,true,0);
            }
            if(!scenario) assert(t.outfitRequests==1 && !t.outfitReleases);
            if(scenario==2) assert(t.prop && t.fishRequests==1);
            if(scenario==5) assert(t.deleteCalls==1 && previous.cleanup.busy);
            const auto released=t.releases,deleted=t.deleteCalls,models=t.modelReleases;
            reload::shutdown();
            assert(!scriptResources && t.releases==released && t.deleteCalls==deleted && t.modelReleases==models);
            previewEntity={};
            t.holdSpawn=false;t.modelReady=true;
            ScriptResources next;
            assert(reload::handoff(next,false,++now) && next.c.cleanup.busy);
            for(int i=0;i<12;++i) next.c.tick(now+=50,t.player,true,0);
            assert(next.c.jobs.empty() && !next.c.cleanup.busy && !t.prop && !previewEntity.valid());
            assert(t.releases==t.requests && t.modelRequests==t.modelReleases && t.outfitRequests==t.outfitReleases);
            assert(t.deleteCalls==t.spawn);
            ScriptResources again;
            assert(reload::handoff(again,false,now) && !again.c.cleanup.busy);
        }
        puts("PASS external reload during outfit, pinned or queued spawn, worm, pending stop and already-deleted test");
        DWORD before{},after{};
        assert(GetProcessHandleCount(GetCurrentProcess(),&before));
        for(U cycle=0;cycle<128;++cycle) for(const auto& action:FieldCheck::cases) {
            t=Test{};t.list.count=1;t.water=false;t.ground=true;
            t.directFish=cycle%2!=0;
            selectedSpecies=action.kind;
            ScriptResources active;
            active.c.tick(++now,t.player,true,action.command);
            for(int i=0;i<8;++i) active.c.tick(now+=25,t.player,true,0);
            assert(active.c.preview.state==Preview::Playing);
            assert(reload::handoff(active,true));
            previewEntity={};
            ScriptResources next;
            assert(reload::handoff(next,false,++now));
            for(int i=0;i<8;++i) next.c.tick(now+=50,t.player,true,0);
            assert(!t.prop && !next.c.cleanup.busy && !previewEntity.valid());
            assert(t.modelRequests==t.modelReleases && t.outfitRequests==t.outfitReleases);
            assert(t.spawn==1 && t.deleteCalls==1 && t.starts==1 && t.requests==t.releases);
        }
        assert(GetProcessHandleCount(GetCurrentProcess(),&after) && after==before);
        selectedSpecies=0;wildEnabled=true;t=Test{};
        puts("PASS 1024 simulated mid-action handoffs, balanced entity/model/clip/outfit references, zero net Windows handles");
    }
    testBirdRoutes();
    testFishingHours();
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
    for(U now=1016;now<3000;now+=16) {tick(now);if(now==1016) t.loc=t.spawnAt;}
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
    assert(c.staying && c.meals==1 && t.spawn==2 && !t.exits && dist(c.branch.base,highBank[0].at)<.01f);
    assert(!c.flight.natural.scanned && !c.locator.tracking && !c.locator.target.valid());
    assert(c.location.base.y>=47 && c.location.base.y<=53 && !c.location.base.z);
    const auto firstWater=c.location;
    tick(41000,TestHunt);
    for(U now=41016;now<49000 && c.launches<2;now+=16) tick(now);
    assert(c.plan.checks==1 && dist(c.location.base,firstWater.base)<.001f);
    assert(c.launches==2 && t.spawn==3 && t.deleteCalls==2);
    tick(49000,StopTest);
    puts("PASS 8.9 m bank, water over 35 m away, new bird per test, complete return and repeat");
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
    tick(9816,Perch);tick(9832);tick(9848);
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
    t.list.count=2;t.mission=true;c.flight.remember(t.kf,false);
    tick(1200);assert(!c.whistle.count);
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
    t.list.count=2;t.water=false;c.flight.remember(t.kf,false);
    tick(1600);t.water=true;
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
