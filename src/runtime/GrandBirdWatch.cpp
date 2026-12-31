// Kingfisher, single-player 1.0.2.1. Scene ownership remains with the ambient pool.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "../common/Runtime.h"
#ifndef KF_TEST
#include "../common/BirdTls.h"
#endif
#include <vise/game_ui.hpp>
#include <anim_player.hpp>
#include <scarlett_runtime.hpp>
#include <list>
#include <memory>
#include <atomic>
#include <cmath>
#include <cstring>
#include <charconv>
#include <algorithm>
#include <array>
#include <iterator>
#include <random>
#include <span>
#include <string_view>
#include "Call.h"
#ifdef KF_MENU_TEST
#include <plugin_menu_registry.hpp>
#else
#include "menu_abi.inc"
#endif

#include "StandardText.h"
#include "../phone/MenuText20.h"
#include "../phone/GlyphCompat20.h"

namespace kf {
#ifndef KF_TEST
// Resolve the relocated Vodka TLS slot only for the validated game image.
int32_t taskSlot(uintptr_t base,int32_t peSlot) noexcept {
    const auto& mapped=birdTls::runtime;
    return mapped.base==base && mapped.slot>=0 ? mapped.slot : peSlot;
}
int32_t activeSlot(uintptr_t base) noexcept;
#endif
namespace N=vise::natives;
namespace Ent=N::ENTITY;
namespace Stream=N::STREAMING;
using V=Vector3;
using U=uint32_t;
using game::invoke;
constexpr uint64_t model=0x735D8FC33BE110F2ull, tigerShark=0x1FE8F873149DE3C7ull; // VISE add-on: gbw_kingfisher_prey
constexpr uint64_t earthworm=0xe30cd03295958f4aull;
constexpr uint64_t queueObject=0x5649534543524F31ull;
struct Sample { float x,y,z,fx,fy,fz,rx,ry,rz; };
struct Motion { U dict,clip,ms; };
#include "flight.inc"
#include "nightjar.inc"
#include "blackbird.inc"
#include "nightheron.inc"
static_assert(nightCall.ms==duration(Voice::Nightjar));
#include "Clips.h"
struct Species { const char *name,*zh,*action; float scale; uint64_t hash; U key,label; Motion display; };
constexpr Species species[]{
    {"Common Kingfisher","普通翠鸟","Test Fishing",1.f,model,0xab3ffdffu,0x2eb683eau,hunt},
#include "species.inc"
};
constexpr U speciesCount=std::size(species);
static_assert(std::size(songTakes)==std::size(songClips) && songClips[0].dict==species[2].display.dict);
static_assert([]{
    for(U i=0;i<std::size(songClips);++i)
        if(songClips[i].ms!=duration(Voice::Blackbird,3,i)) return false;
    for(const auto& w:walkTakes)
        if(w.frames<2 || (w.frames-1)*1000!=60*w.clip.ms || w.metres[w.frames-1]<=0) return false;
    return true;
}());
static std::atomic<U> selectedSpecies{};
static bool speciesModel(uint64_t hash) {
    for(const auto& s:species) if(s.hash==hash) return true;
    return false;
}
#ifdef GBW_TEQUILA_NATIVE
static bool acceptWild=true;
#endif
static std::atomic<bool> wildEnabled{true};
static_assert(std::size(path)==415 && hunt.ms==2300);
static_assert(LAND<hits[0] && hits[std::size(hits)-1]<=STUN && STUN<TURN &&
              TURN<SWALLOW && SWALLOW<REST && REST<std::size(meal));
// Stretch only the rests between strokes. Keep the strike, rebound and
// swallow at the original 60 Hz even when the native idle loops.
struct MealTiming {
    // Reference at 50 fps: contacts at 2.70, 4.86, 7.32 and 10.84 s.
    static constexpr U gaps[]={2160,2460,3520},jitter[]={100,100,140};
    static constexpr U maxGap=gaps[2]+jitter[2];
    static constexpr U turnHold=550,firstHold=600,secondHold=650;
    // Allow even the largest catch to settle back to level after the gulp.
    static constexpr U playMs=((STUN-LAND)*1000+30)/60+2000+turnHold+firstHold+secondHold;
    U wait[std::size(hits)-1]{},length{};
    static constexpr U timeAt(U frame) {return ((frame-LAND)*1000+30)/60;}
    void start(U seed) {
        std::minstd_rand generator(seed);
        length=playMs;
        for(unsigned i=0;i<std::size(wait);++i) {
            const U ms=std::uniform_int_distribution<U>(gaps[i]-jitter[i],gaps[i]+jitter[i])(generator);
            wait[i]=ms-(timeAt(hits[i+1])-timeAt(hits[i]));
            length+=wait[i];
        }
        static_assert(std::size(hits)==4);
        char line[96];
        std::snprintf(line,sizeof line,"Kingfisher: strike intervals ms=%u,%u,%u",
                      interval(0),interval(1),interval(2));
        logLine(line);
    }
    U interval(unsigned i) const {
        return timeAt(hits[i+1])-timeAt(hits[i])+wait[i];
    }
    U clipTime(U elapsed) const {
        for(unsigned i=0;i<std::size(wait);++i) {
            const U pause=timeAt(hits[i]+7);
            if(elapsed<=pause) break;
            elapsed-=std::min(elapsed-pause,wait[i]);
        }
        return std::min(elapsed,playMs);
    }
};
enum Command : U { TestHunt=1, Report=2, Spawn=4, PreviewCall=8, StopTest=16, Locate=32, Perch=64, ToggleScale=128, PreviewSing=256, RespawnNearby=512, SpawnPerched=1024, PlayPreview=2048, ClearPreview=4096, StrikePreview=8192, ClearBirds=16384, SiteSpawn=32768, FindSpecies=65536, ViewSpawn=131072, SleepPreview=262144, CallPreview=524288, WatchPreview=1048576, WalkPreview=2097152, PullPreview=4194304, AlarmPreview=8388608, ReloadBirds=16777216, SongPreview=33554432, WingPreview=67108864, FindLatest=134217728 };
static std::atomic<U> commands{},spawnClicks{},perchClicks{};
constexpr U animations=PlayPreview|StrikePreview|SongPreview|WingPreview|SleepPreview|CallPreview|WatchPreview|WalkPreview|PullPreview;
constexpr U testActions=animations|PreviewCall|PreviewSing|AlarmPreview|TestHunt|Perch;
constexpr U exclusiveActions=testActions|ClearBirds|ClearPreview|StopTest;
#ifdef GBW_TEQUILA_NATIVE
constexpr U findActions=Locate|FindLatest;
constexpr U fieldCommands=findActions|Report|ReloadBirds;
static uint64_t arrivalSerial{}; // Only advanced on the script thread.
constexpr U menuCommands=fieldCommands|exclusiveActions;
constexpr U observation(U cmd) { return cmd & menuCommands; }
static void queueCommand(U command) {
    // Overlay callbacks enqueue only one preview. Report, locate and reload
    // are independent; free spawning, scale and refresh stay unavailable.
    const U next=observation(command);
    U previous=commands.load();
    const U replace=(next&exclusiveActions?exclusiveActions:0)|(next&findActions?findActions:0);
    while(!commands.compare_exchange_weak(previous,(previous&~replace)|next)) {}

}
#else
static void queueCommand(U command) {
    // UI and keyboard producers share one replaceable test slot. Keep
    // unrelated requests (report, map, etc.) intact in the same frame.
    U old=commands.load();
    const U replace=command&(exclusiveActions|ViewSpawn|SiteSpawn)?exclusiveActions|ViewSpawn|SiteSpawn:0;
    while(!commands.compare_exchange_weak(old,(old&~replace)|command)) {}
}
#endif
static void VISE_CALL key(void*,U vk,int32_t down,U modifiers) {
    if (down && modifiers==(VISE_KEY_MOD_CTRL|VISE_KEY_MOD_SHIFT)) {
#ifndef GBW_TEQUILA_NATIVE
        if (vk=='K') queueCommand(TestHunt);
#endif
        if (vk=='J') commands.fetch_or(Report);
    }
}
static bool valid(V p) {
    return std::abs(p.x)<32768 && std::abs(p.y)<32768 && std::abs(p.z)<2700;
}
static float dist(V a,V b) {
    return std::hypot(a.x-b.x,a.y-b.y,a.z-b.z);
}
static V pos(Entity e) {return invoke<V>(Ent::GET_ENTITY_COORDS,e,false);}
static bool exists(Entity e) {return e.valid() && ENTITY::DOES_ENTITY_EXIST(e);}
static Entity previewEntity{};
static bool matchesBird(Entity e,U index) {
    return exists(e) && invoke<uint64_t>(Ent::GET_ENTITY_MODEL,e)==species[index].hash;
}
static bool bird(Entity e,bool spawnedHere=false) {
    return e!=previewEntity && exists(e) && invoke<uint64_t>(Ent::GET_ENTITY_MODEL,e)==model &&
        invoke<bool>(Ent::IS_ENTITY_A_PED,e) && !PED::IS_PED_A_PLAYER(e) &&
        !ENTITY::IS_ENTITY_DEAD(e) && !invoke<bool>(N::PED::_IS_PED_DYING,e) && !ENTITY::IS_ENTITY_ATTACHED(e) &&
        (spawnedHere || (!invoke<bool>(Ent::IS_ENTITY_A_MISSION_ENTITY,e) &&
        invoke<U>(Ent::GET_ENTITY_POPULATION_TYPE,e)!=7)) && !invoke<bool>(N::PED::IS_PED_RAGDOLL,e);
}
static bool bait(Entity e,uint64_t hash=tigerShark) {
    return exists(e) && invoke<uint64_t>(Ent::GET_ENTITY_MODEL,e)==hash &&
           invoke<bool>(Ent::IS_ENTITY_AN_OBJECT,e);
}
static float ease(float t) {t=std::clamp(t,0.f,1.f);return t*t*(3-2*t);}
#include "kingfisher/Feeding.h"
static V forward(Entity e) {
    V d=ENTITY::GET_ENTITY_FORWARD_VECTOR(e);
    float r=std::hypot(d.x,d.y);
    return r>.1f && std::isfinite(r)? V{d.x/r,d.y/r,0}: V{};
}
struct Site {
    V base{},dir{};
    V point(float right,float along,float up) const {
        return {base.x+right*dir.y+along*dir.x,base.y-right*dir.x+along*dir.y,base.z+up};
    }
};
#include "Perch.h"
static bool surface(V at,float &z) {
    if(!valid(at)) return false;
    at.z+=2;
    z=NAN;
    if(!invoke<bool>(N::WATER::GET_WATER_HEIGHT,at,&z) || !std::isfinite(z)) return false;
    alignas(16) V normal{};
    float floor=NAN;
    if(invoke<bool>(N::MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD,at,&floor,&normal)
        && std::isfinite(floor) && floor>z-.22f) return false;
    return true;
}
static bool site(V p,V dir,bool debug,Site &out) {
    if(!valid(p) || !valid(dir) || std::hypot(dir.x,dir.y)<.95f) return false;
    Site s{p,dir};
    for(float lead : {0.f,.8f,1.6f}) {
        V at=s.point(0,lead,0);
        float z{}, end{};
        if(!surface(at,z) || (!debug && (p.z-z<.18f || p.z-z>3.3f)) ||
           (debug && std::abs(p.z-z)>5.f)) continue;
        if(!surface(s.point(0,lead+.58f,0),end) || std::abs(end-z)>.12f) continue;
        float away{};
        if(!surface(s.point(0,lead+2.1f,0),away) || std::abs(away-z)>.16f) continue;
        at.z=end;
        out={at,dir};
        return true;
    }
    return false;
}
static unsigned nearby(Entity player,Entity (&out)[64],bool* readable=nullptr) {
    if(readable) *readable=false;
    // Copy the VM-owned array before yielding or dispatching any other native.
    alignas(16) uintptr_t reply[8]{};
    invoke<void>(N::PED::GET_PED_NEARBY_PEDS,player,reply,-1);
    auto ptr=reinterpret_cast<const unsigned char*>(reply[0]);
    struct Header {uint64_t type; U count,capacity,stride,flags;} h{};
    if(!ptr || !memRead(ptr,&h,sizeof h)) return 0;
    unsigned n=h.count;
    if(h.stride!=sizeof(Entity) || h.flags&1 || n>h.capacity || h.capacity>2048) {
        // Some script arrays expose a single 64-bit length at +0x10.
        if(h.capacity || h.flags || h.stride>64 || n) return 0;
        n=h.stride;
    }
    n=std::min(n,64u);
    if(n && !memRead(ptr+0x28,out,n*sizeof(Entity))) return 0;
    if(previewEntity.valid()) n=U(std::remove(out,out+n,previewEntity)-out);
    if(readable) *readable=true;
    return n;
}
static void status(const char* s) {
    char msg[192]; std::snprintf(msg,sizeof msg,"Kingfisher: %s",s); logLine(msg);
}
// Record only transitions. The loader log may lack wall-clock times, while
// the host's crash journal identifies a run by its PID and local time.
static void motionStatus(const char* text,U kind,Motion m) {
    SYSTEMTIME t{};
    GetLocalTime(&t);
    char msg[176];
    std::snprintf(msg,sizeof msg,"%s [%02u:%02u:%02u.%03u pid=%lu %s dict=%08X]",
                  text,U(t.wHour),U(t.wMinute),U(t.wSecond),U(t.wMilliseconds),
                  GetCurrentProcessId(),species[kind].name,m.dict);
    status(msg);
}
#include "kingfisher/DebugScale.h"
#include "HeronPools.h"
#include "Locator.h"
#include "NightjarOutfit.h"
#include "Preview.h"

// VISE's text_set can serve a new hash. _SET_TEXT_LABEL only changes
// existing entries. Never replace an entire language archive for this name.
struct DiscoveryName {
    U index{};
    U language=13;
    vise_gameui_api_v1 ui{};
    U last{};
    unsigned attempts{};
    bool registered{}, stopped{};

    bool connect() {
        using GetApi=int(VISE_CALL *)(void*,uint32_t);
        auto core=GetModuleHandleW(L"vise_core.dll");
        auto get=core?reinterpret_cast<GetApi>(GetProcAddress(core,"vise_core_get_gameui_api")):nullptr;
        return get && get(&ui,sizeof ui) && ui.version==VISE_GAMEUI_API_VERSION &&
            ui.size>=offsetof(vise_gameui_api_v1,text_clear)+sizeof(ui.text_clear) &&
            ui.ctx && ui.text_set && ui.text_clear;
    }
    void tick(U now,U locale) {
        if(locale>=13 || !ui.ctx || !ui.text_set) return;
        if(language!=locale) {
            language=locale;
            attempts=0;
            stopped=false;
        }
        if(stopped || (attempts && now-last<1000)) return;
        last=now;
        ++attempts;
        const char* name=gbwmenu::species[index][language];
        auto result=ui.text_set(ui.ctx,species[index].label,name);
        if(result==VISE_ERR_UNAVAILABLE) return;
        stopped=true;
        if(result==VISE_OK) registered=true;
        if(result==VISE_OK) {char text[96];std::snprintf(text,sizeof text,"discovery name: %s",name);status(text);}
        else status("discovery name unavailable; leaving existing labels intact");
    }
    void clear() {
        if(registered) ui.text_clear(ui.ctx,species[index].label);
        *this={};
    }
};
static DiscoveryName discovery,additionalNames[speciesCount-1];
static U refreshLanguage(U now) {
    static U last{}, language=13;
    static bool checked{};
    if(!checked || now-last>=500) {
        checked=true;
        last=now;
        const U next=gbwlang::index(invoke<U>(N::LOCALIZATION::GET_CURRENT_LANGUAGE));
        if(next<13) {
            language=next;
            gbwstd::current.store(next);
        }
    }
    return language;
}

#ifndef KF_TEST
static CallPlayer audio,nightAudio,blackbirdAudio;
#endif
struct Whistle {
    Entity caller{};
    U started{}, interval{}, count{},notes{};
    std::minstd_rand cadence{U(GetTickCount64())|1u};
    Voice voice=Voice::Call;
    bool warned{},ownCaller{};
    U previewStarted{},previewLength{};
    static bool audible() {
#ifdef KF_TEST
        return true;
#else
        // VISE's debug overlay stays open during Test Fishing.
        DWORD pid{};
        return GetWindowThreadProcessId(GetForegroundWindow(),&pid) && pid==GetCurrentProcessId();
#endif
    }
    static CallMix mix(V at) {
        return mixCall(at,invoke<V>(N::CAMERA::GET_GAMEPLAY_CAM_COORD),
                       invoke<V>(N::CAMERA::GET_GAMEPLAY_CAM_ROT,2).z);
    }
    void stop() {
        if(!caller.valid()) return;
#ifndef KF_TEST
        audio.stop();
#endif
        caller={};
    }
    bool start(Entity e,V at,U now,Voice kind,bool own) {
        const bool flight=kind==Voice::Call;
        if(caller.valid() || now-previewStarted<previewLength || (!flight && now-started<interval) ||
           (warned && now-started<1500) || !audible()) return false;
        const auto level=mix(at);
        if(level.left+level.right<=0) return false;
        started=now;
        notes=flight?std::uniform_int_distribution<U>(2,4)(cadence):1;
        interval=flight?4500+now%2501:14000+now%12001;
#ifndef KF_TEST
        if(!audio.play(level,kind,notes)) {
            if(!warned) status("call audio unavailable; will retry on next call");
            warned=true;
            return false;
        }
#endif
        warned=false;caller=e;ownCaller=own;voice=kind;
        if(count<3 || count%10==0) {
            char line[64];
            std::snprintf(line,sizeof line,"flight call x%u (XC476785)",notes);
            status(flight?line:"perched sing playing (XC758306)");
        }
        ++count;
        return true;
    }
    void update(U now,bool ready,Entity controlled) {
        if(!caller.valid()) return;
        if(!ready || now-started>=duration(voice,notes) || !audible() || !bird(caller,ownCaller) ||
           ENTITY::IS_ENTITY_IN_WATER(caller) || (caller!=controlled && voice==Voice::Call &&
           !invoke<bool>(Ent::IS_ENTITY_IN_AIR,caller))) {stop();return;}
        const auto level=mix(pos(caller));
        if(level.left+level.right<=0) {stop();return;}
#ifndef KF_TEST
        if(!audio.move(level)) {stop();audio.close();}
#endif
    }
};
static float birdScale(Entity e) {
    // The menu toggle only affects newly created birds. A previously
    // spawned bird may still have the other scale.
    const int a=ENTITY::GET_ENTITY_BONE_INDEX_BY_NAME(e,0x34c53e77);
    const int b=ENTITY::GET_ENTITY_BONE_INDEX_BY_NAME(e,0xbf347eb6);
    if(a>0 && b>0 && a<126 && b<126) {
        const float d=dist(invoke<V>(Ent::GET_WORLD_POSITION_OF_ENTITY_BONE,e,a),
                           invoke<V>(Ent::GET_WORLD_POSITION_OF_ENTITY_BONE,e,b));
        if(d>.010f && d<.018f) return 1.f;
        if(d>.10f && d<.18f) return 10.f;
    }
    return debugScale.owned?10.f:1.f;
}
#include "Shore.h"
#include "LowFlight.h"
#include "Respawn.h"
#include "Habitat.h"
#include "WildSites.h"
#include "WildSpawn.h"
#include "SpawnMap.h"
static Entity findBait(V origin,uint64_t hash=tigerShark) {
    for(bool mission : {false,true}) {
        Entity e=invoke<Entity>(N::OBJECT::GET_CLOSEST_OBJECT_OF_TYPE,origin,.75f,hash,uint64_t{},mission);
        if(bait(e,hash) && !ENTITY::IS_ENTITY_ATTACHED(e) && dist(pos(e),origin)<.75f) return e;
    }
    return {};
}
static void discard(Entity e,uint64_t hash=tigerShark) {
    if(bait(e,hash) && !ENTITY::IS_ENTITY_ATTACHED(e)) {
        alignas(16) Entity item=e;
        invoke<void>(N::OBJECT::DELETE_OBJECT,&item);
    }
}
template<uint64_t hash> struct PendingProp {
    V spawn{};
    U submitted{};
    bool waiting{},direct{};
    vise_menu::scarlett::AsyncEntityTask task{};
    void request(V at,U now) {
        if(waiting || findBait(at,hash).valid()) return;
        spawn=at;submitted=now;
        waiting=true;
        direct=invoke<int>(queueObject,hash,at,false)!=1;
        if(direct) invoke<void>(Stream::REQUEST_MODEL,hash,false);
    }
    Entity poll(U now) {
        if(!waiting) return {};
        if(direct) {
            // On Vodka the core object helper can miss the relocated TLS
            // slot. Use the same mapped VISE task path as bird creation.
            namespace sdk=vise_menu::scarlett;
            if(!task.active && now-submitted<1400) {
                if(!invoke<bool>(Stream::HAS_MODEL_LOADED,hash)) return {};
                vise_menu::natives::Invoker inv;
                inv.bind(game::host);
                std::string reason;
                if(sdk::submit_object_create_task(inv,hash,{spawn.x,spawn.y,spawn.z},
                                                   false,false,0,task,&reason)) return {};
                if(sdk::is_transient_task_token_reason(reason)) return {};
                status(reason.empty()?"prey task submission failed":reason.c_str());
            } else if(!task.active) status("prey model not ready; check VFS stream override");
            Entity result{};
            if(task.active) {
                vise::NativeHandle handle{};
                bool refused{};
                const int state=sdk::poll_async_entity_task(task,handle,refused);
                if(!state) return {};
                Entity e{handle.lo,handle.hi};
                if(state>0 && bait(e,hash) && !ENTITY::IS_ENTITY_ATTACHED(e)) result=e;
                else status("prey task did not return a valid prey");
            }
            invoke<void>(Stream::SET_MODEL_AS_NO_LONGER_NEEDED,hash);
            waiting=direct=false;
            return result;
        }
        auto f=findBait(spawn,hash);
        if(f.valid() || now-submitted>12000) waiting=false;
        return f;
    }
};
using PendingFish=PendingProp<tigerShark>;
enum class Mode {Idle,Finding,DebugSpawn,Loading,Starting,Playing};
struct Controller {
    const char* feedback="就绪";
    U reports{};
    Mode mode{};
    Preview preview;
    Motion current=hunt,activeClip{};
    U idleCursor{},switchAt{};
    bool switching{},fallback{};
    PerchSearch search{};
    std::vector<shore::Choice> candidates;
    size_t candidate{};
    Site launch{},branch{};
    Site lastPerch{};
    U landedAt{},lastGrip{},lastContactLog{};
    bool lastEstimated{};
    U meals{}, strikes{};
    bool swallowed{};
    Site lastTestWater{};
    float preyScale=1.f; // Bird scale used for bones, grip and perch geometry.
    float fishRatio=1.f;
    float fishScale() const {return preyScale*fishRatio;}
    bool caught{};
    const char* lastCatch="None";
    Entity subject{},fish{};
    bool pinRequested{},pinChecked{},pinFallback{},automatic{},levelFeed{};
    U pinTime{},feedStart{},caughtAt{};
    MealTiming mealTiming{};
    U resumeMeal{};
    static constexpr float seat=.0035f;
    float footHeight=meal[LAND].z-seat;
    V levelGrip{};
    bool relocating{},wasStaying{},adopting{};
    struct Watch {
        U since{},wait{},probe{},attempt{};
        bool checking{},outbound{},direct{},shortLane{},roost{},move{},changing{};
        U glance{4100};
        Site water{},exit{};
        PerchSearch route{};
    } watch;
    bool fromBranch() const {return branchTest || watch.outbound;}
    bool pinned() const {
        return pinRequested && invoke<bool>(Ent::IS_ENTITY_ATTACHED_TO_ENTITY,fish,subject);
    }
    bool holding() const {return bait(fish) && (!ENTITY::IS_ENTITY_ATTACHED(fish) || pinned());}
    void unpin() {
        if(pinRequested && bait(fish) && pinned()) invoke<void>(Ent::DETACH_ENTITY,fish,false,false);
        pinRequested=false;
    }
    Site location{};
    PendingFish pending{};
    Whistle whistle{};
    LowFlight flight{};
    bool perchOnly{},outer{};
    bool branchTest{},opening{},staying{},withPrey{};
    bool restoreCollision{},wet{};
    V begin{},expected{};
    U started{}, lastScan{},lastEnd{},cooldown{},lastPoll{};
    U scans{}, findRequests{}, sightings{}, launches{}, successes{};
    float phase{};
    float pitch{};
    unsigned probes{};
    bool debug{},requested{};
    // Stable storage for every task until VISE unpins it and returns the actual bird.
    struct SpawnJob {
        V point;
        float heading;
        U queued;
        bool fishing,wild,refill;
        const shore::Point* home{};
        V water{};
        U previewTicket{},kind{},generation{};
        bool anchored{},perching{};
        wildSites::Role role{};
        vise_menu::scarlett::AsyncEntityTask task{};
    };
    std::list<SpawnJob> jobs;
    Respawn refresh;
    Habitat habitat;
    WildSpawn wildSpawn;
    // Find is a one-shot command. The only persistent work is projection
    // of one selected entity. A missing bird never triggers another search.
    void findKingfisher(Entity player,V p,U now) {
        ++findRequests;
        flight.survey(player,p);
        habitat.census(now,player,p,flight,true);
        Entity best=habitat.closest;
        if(!best.valid()) {
            float nearest=Respawn::radius;
            for(const auto& b:flight.birds) if(isKingfisher(b.e) && !ENTITY::IS_ENTITY_DEAD(b.e)) {
                const float d=dist(pos(b.e),p);
                if(d<=nearest) {best=b.e;nearest=d;}
            }
        }
        locator.start(best,now);
        feedback=best.valid()?"正在标记翠鸟":"120 米内没有找到翠鸟";
    }
    struct Check {Entity e;U id,created;bool checked{};U kind{},previewTicket{};};
    std::list<Check> checks;
    Locator locator;
    U spawned{},failed{};
    Entity testBird{};
    #include "Flock.h"
    #include "TestCleanup.h"
#ifdef GBW_TEQUILA_NATIVE
    #include "tequila/FindBird.h"
#endif
    void enqueue(V at,V dir,U now,bool fishing,bool wild=false,bool refill=false,
                 const shore::Point* home=nullptr,V water={},U kind=0) {
        if(std::none_of(jobs.begin(),jobs.end(),[&](auto& j){return j.kind==kind;}))
            invoke<void>(Stream::REQUEST_MODEL,species[kind].hash);
        jobs.push_back({at,std::atan2(-dir.x,dir.y),now,fishing,wild,refill,home,water});
        jobs.back().kind=kind;
        jobs.back().generation=generation[kind];
        if(refill) ++refresh.pending;
        if(!wild) feedback=fishing || home?"等待在栖枝生成":"等待生成";
    }
    U manualKingSlots(U wanted) {
        if(!wanted) return 0;
        // Include unsubmitted and pinned requests so a burst cannot create
        // an unbounded list before the first result is visible.
        constexpr U limit=16;
        U held=0;
        for(const auto& b:flight.birds) if(b.own && !b.wild) ++held;
        for(const auto& j:jobs) if(!j.kind && !j.wild && !j.previewTicket) ++held;
        const U available=limit-std::min(held,limit);
        if(wanted>available) feedback="测试翠鸟已达上限，请先清除";
        return std::min(wanted,available);
    }
    void spawnTick(U now,Entity player,U clicks) {
        namespace sdk=vise_menu::scarlett;
        for(auto it=checks.begin();it!=checks.end();) {
            // A preview can be deleted and another one spawned before
            // the delayed visibility check. Reject stale ownership first.
            const bool owned=it->previewTicket?
                (it->previewTicket==preview.ticket && it->e==previewEntity):
                (!it->kind ? flight.owns(it->e) : std::any_of(flock.begin(),flock.end(),[&](const Resident& b) {
                    return b.kind==it->kind && b.e==it->e;
                }));
            if(!owned) {it=checks.erase(it);continue;}
            const U age=now-it->created;
            if(age<(it->checked?1000u:200u)) {++it;continue;}
            if(matchesBird(it->e,it->kind)) {
                reveal(it->e,it->id,age);
                if(age<1000) {it->checked=true;++it;continue;}
            } else status("spawned bird lost during visibility check");
            it=checks.erase(it);
        }
        clicks=manualKingSlots(clicks);
        if(clicks) {
            if(!exists(player)) {
                feedback="玩家暂不可用";failed+=clicks;
            } else {
                const auto camera=BirdCamera::read();
                const V p=pos(player);
                V at=camera.center(4.5f);
                if(dist(at,p)<1.5f) at=camera.center(6.f);
                float ground{};
                if(LowFlight::level(at,ground)) at.z=std::max(at.z,ground+.35f);
                const V d=toward(at,p,camera.view.dir);
                if(!valid(at)) {feedback="坐标无效";failed+=clicks;}
                else for(U i=0;i<clicks;++i) enqueue(at,d,now,false);
            }
        }
        if(jobs.empty()) return;
        vise_menu::natives::Invoker inv;
        inv.bind(game::host);
        auto drop=[&](auto it) {
            const U kind=it->kind;
            auto next=jobs.erase(it);
            if(std::none_of(jobs.begin(),jobs.end(),[&](auto& j){return j.kind==kind;}))
                invoke<void>(Stream::SET_MODEL_AS_NO_LONGER_NEEDED,species[kind].hash);
            return next;
        };
        for(auto it=jobs.begin();it!=jobs.end();) {
            auto& job=*it;
            std::string reason;
            Entity created{};
            const auto hash=species[job.kind].hash;
            const bool loaded=invoke<bool>(Stream::HAS_MODEL_LOADED,hash);
            const bool cancelled=job.previewTicket?job.previewTicket!=preview.ticket:
#ifdef GBW_TEQUILA_NATIVE
                job.wild?(!acceptWild || (job.kind && !wildEnabled.load())):job.generation!=generation[job.kind];
#else
                job.wild?(job.kind && !wildEnabled.load()):job.generation!=generation[job.kind];
#endif
            if(cancelled && !job.task.active) {
                it=drop(it);continue;
            }
            if(!job.task.active) {
                if(job.wild && (!exists(player) || dist(pos(player),job.point)>Respawn::radius)) {
                    reason="shoreline perch out of range";
                } else if(job.kind==2 && BirdDefinition::token && !BirdDefinition::blackbirdReady()) {
                    if(now-job.queued<18000) {
                        if(!job.wild) feedback="等待乌鸫模型就绪";
                        ++it;continue;
                    }
                    reason="robin definition unavailable";
                } else if(!loaded) {
                    if(now-job.queued<18000) {++it;continue;}
                    reason="model load timed out";
                } else if(job.wild && !wildSpawn.clear(player,job.point,now)) {
                    WildSpawn::trace("blocked before submit",job.kind,job.point);
                    if(job.refill) refresh.complete({});
                    it=drop(it);continue;
                } else {
                    auto p=job.point;
                    if(sdk::submit_ped_create_task(inv,hash,{p.x,p.y,p.z},job.heading,job.task,&reason)) {
                        status("ped task submitted");++it;continue;
                    }
                    if(sdk::is_transient_task_token_reason(reason)) {
                        if(now-job.queued<18000) {
                            feedback="等待脚本就绪";++it;continue;
                        }
                    }
                }
            } else {
                vise::NativeHandle handle{};
                bool refused{};
                int result=sdk::poll_async_entity_task(job.task,handle,refused);
                if(!result) {++it;continue;}
                Entity e{handle.lo,handle.hi};
                if(result>0 && matchesBird(e,job.kind)) created=e;
                else reason=refused?"game refused spawn":"no matching entity";
            }
            if(job.wild && created.valid()) {
                const V actual=pos(created);
                // Never reveal, claim or delete a mismatched or repurposed
                // task result. A host-created ped should be at the requested site.
                if(!valid(actual) || dist(actual,job.point)>3.f ||
                   !invoke<bool>(Ent::IS_ENTITY_A_PED,created) || PED::IS_PED_A_PLAYER(created) ||
                   ENTITY::IS_ENTITY_ATTACHED(created) || ENTITY::IS_ENTITY_DEAD(created) ||
                   invoke<bool>(N::PED::_IS_PED_DYING,created)) {
                    WildSpawn::trace("rejected result",job.kind,actual,created);
                    if(job.refill) refresh.complete({});
                    it=drop(it);continue;
                }
                if(!cancelled && (!wildSpawn.clear(player,actual,now,created) ||
                   !wildSpawn.candidate(job.point,now) || invoke<bool>(Ent::IS_ENTITY_ON_SCREEN,created))) {
                    WildSpawn::trace("blocked after submit",job.kind,actual,created);
                    Preview::remove(created,job.kind);
                    if(job.refill) refresh.complete({});
                    it=drop(it);continue;
                }
                if(!cancelled) WildSpawn::trace("accepted",job.kind,actual,created);
            }
            if(cancelled) {
                if(created.valid()) {
                    if(job.wild) Preview::remove(created,job.kind);
                    else retireTest(created,job.kind,{},now);
                }
            } else if(job.previewTicket) {
                if(created.valid() && job.previewTicket==preview.ticket) {
                    reveal(created,++spawned,0);
                    checks.push_back({created,spawned,now,false,job.kind,job.previewTicket});
                    feedback="已生成预览鸟";
                }
                if(!created.valid() && job.previewTicket==preview.ticket) {++failed;status(reason.c_str());}
                preview.created(job.previewTicket,created,job.heading,now);
            } else if(created.valid()) {
                ++spawned;if(!job.wild && job.kind==selected) feedback="已生成，可单次查找";
                reveal(created,spawned,0);
                checks.push_back({created,spawned,now,false,job.kind});
                if(job.kind) {
                    rememberBird(created,job,now);
                } else if(job.wild) {
                    ++habitat.created;
                    habitat.checked=0;
                    invoke<void>(N::FLOCK::_ALLOW_ANIMAL_WILD_BEHAVIOUR,created,true);
                    const V dir{-std::sin(job.heading),std::cos(job.heading),0};
                    flight.settle(created,job.home?job.water:job.point,now,job.home,dir);
                    if(!job.home) LowFlight::guide(created,{job.point,dir},job.point.z-1.65f);
                    status("habitat: live mod kingfisher created");
                } else {
                    if(job.fishing || job.perching) flight.remember(created,true);
                    else flight.settle(created,job.water,now,job.home,{-std::sin(job.heading),std::cos(job.heading),0},false);
                    // Manual spawns do not enable the 120 m locator.
                }
                if(job.home) {
                    char msg[144];const auto at=job.home->at;
                    std::snprintf(msg,sizeof msg,"native perch spawn kind=%08x xyz=%.3f,%.3f,%.3f elevated=%d",
                                  job.home->kind,at.x,at.y,at.z,job.home->high);
                    status(msg);
                }
                if(job.fishing) testBird=created;
                if(job.perching && mode==Mode::Idle && eligible(created)) startPerch(created,now,false);
            } else {
                ++failed;
                if(job.wild && !job.kind) ++habitat.failures;
                if(job.fishing) finish(now,"branch spawn failed");
                feedback=!loaded?"模型加载超时":reason=="no_tls_prog"?"Script unavailable":
                    sdk::is_transient_task_token_reason(reason)?"No spawn task":"Spawn failed - see log";
                status(reason.empty()?"spawn failed":reason.c_str());
            }
            if(job.refill) refresh.complete(created);
            it=drop(it);
        }
    }
    bool playing() const {
        return ENTITY::IS_ENTITY_PLAYING_ANIM(subject,activeClip.dict,activeClip.clip,1);
    }
    bool loaded(Motion m) const {return clips::ready(playback(m));}
    void transition(Mode to,U now) {mode=to;started=now;}
    clips::Pose wingPose(Motion route,U elapsed) const {
        if(route.dict==hunt.dict && watch.direct) elapsed+=plungeAt;
        const bool leaving=route.dict==seek.dict && fromBranch() && !relocating;
        const float rise=route.dict==carry.dict?branch.base.z-launch.base.z:launch.base.z-begin.z;
        auto pose=clips::flight(route,elapsed,leaving,rise);
        if(fallback || !clips::ready(pose.m)) return {seek,4,true};
        return pose;
    }
    bool setWings(Motion route,U elapsed,U now) {
        const auto pose=wingPose(route,elapsed);
        if(clips::same(activeClip,pose.m) && playing()) return true;
        if(!clips::start(subject,pose,flightLimit,!pose.loop)) return false;
        activeClip=pose.m;switchAt=now;switching=true;
        return true;
    }
    bool play(Motion next,U now) {
        switching=fallback=false;
        if(playback(next).dict==seek.dict) {
            if(!setWings(next,0,now)) {
                fallback=true;
                if(!setWings(next,0,now)) return false;
            }
        } else {
            const bool feeding=next.dict==eat.dict;
            auto clip=staying && !feeding?clips::idle(idleCursor):rest;
            if(!clips::start(subject,{clip,feeding?.3f:1.f,feeding},feeding?mealTiming.length+1000:clip.ms)) return false;
            activeClip=clip;
        }
        current=next;
        phase=0;
        transition(Mode::Starting,now);
        return true;
    }
    bool eligible(Entity e) const {return bird(e,flight.owns(e));}
    void finish(U now,const char* reason,bool completed=false) {
        if(debug) feedback=completed?(swallowed?"Meal complete":current.dict==rest.dict?"Rested on branch":
            caught?"Caught fish - no perch":"Low flight, no perch"):"Interrupted - see log";
        if(mode==Mode::DebugSpawn) {
            for(auto& job:jobs) job.fishing=false;
            testBird={};
        }
        if(whistle.caller==subject) whistle.stop();
        if((mode==Mode::Playing || mode==Mode::Starting) && eligible(subject)) {
            const auto clip=activeClip;
            if(playing()) invoke<void>(N::TASK::STOP_ANIM_TASK,subject,clip.dict,clip.clip,.08f);
            if(pitch!=0 || lastGrip) ENTITY::SET_ENTITY_ROTATION(subject,{0,0,yaw(lastGrip?branch.dir:location.dir)},2,false);
            if(completed && !branchTest && lastGrip && !invoke<bool>(N::PED::IS_PED_FLEEING,subject)) {
                // Give the native flight task a takeoff impulse before the next
                // physics frame, including on trees without a solid branch.
                const V d=search.departure();
                const V to=Site{expected,d}.point(0,PerchSearch::exitRange,PerchSearch::exitLift);
                invoke<void>(Ent::SET_ENTITY_HEADING,subject,yaw(d));
                invoke<void>(Ent::SET_ENTITY_VELOCITY,subject,V{2.f*d.x,2.f*d.y,.40f});
                invoke<void>(N::TASK::TASK_FLY_TO_COORD,subject,2.f,to,false,false);
                flight.takeoff(subject,expected,now,whistle);
                status("taking off from branch");
            }
            if(completed && !branchTest && !perchOnly && (current.dict==hunt.dict || current.dict==seek.dict)
               && !invoke<bool>(N::PED::IS_PED_FLEEING,subject)) {
                LowFlight::guide(subject,{pos(subject),launch.dir},location.base.z);
                flight.takeoff(subject,pos(subject),now,whistle);
            }
        }
        if(restoreCollision && isKingfisher(subject)) ENTITY::SET_ENTITY_COLLISION(subject,false,true,false);
        restoreCollision=wet=false;
        pitch=0;probes=0;
        unpin();
        pinFallback=pinChecked=false;
        feedStart=resumeMeal=0;automatic=relocating=wasStaying=adopting=false;watch={};
        footHeight=meal[LAND].z-seat;
        discard(fish);
        if(requested) for(auto m : motions) invoke<void>(Stream::REMOVE_ANIM_DICT,m.dict);
        if(completed && !perchOnly) ++successes;
        if(completed && swallowed && !staying) ++meals;
        current=hunt;activeClip={};idleCursor=0;swallowed=false;strikes=0;branchTest=opening=staying=false;withPrey=false;caught=false;
        requested=false; subject={};fish={};phase=0;perchOnly=outer=false;lastGrip=0;
        lastEnd=now;cooldown=completed ? 28000+(now%19001) : 5300;
        transition(Mode::Idle,now);
        status(reason);
    }
    void report() const {
        reportResources();
        char line[171];
        std::snprintf(line,sizeof line,"mode=%u fishLists=%u findClicks=%u sightings=%u calls=%u started=%u finished=%u meals=%u hits=%u clip=%08x loaded=%d phase=%.3f",
            unsigned(mode),scans,findRequests,sightings,whistle.count,launches,successes,meals,strikes,
            activeClip.clip,int(loaded(current)),phase);
        status(line);
        std::snprintf(line,sizeof line,"waterbird pools=%s natural=%u scanned=%d readable=%d unknown=%d respawn=%s rate=%.1fx",
            heronPools.info,flight.natural.count,flight.natural.scanned,flight.natural.readable,flight.natural.unknown,
            refresh.info,Habitat::rates[Habitat::rateIndex.load()]*.5);
        status(line);
    }
    bool select(Entity e,V player,U now) {
        for(const auto& b:flight.birds) if(b.e==e && (b.home ||
            (b.forager && !b.wild && b.perchTry==b.born))) return false;
        if(!eligible(e)) return false;
        ++sightings;
        V p=pos(e);
        if(!valid(p) || dist(p,player)<2.4f || dist(p,player)>43.f ||
           ENTITY::IS_ENTITY_IN_WATER(e) || invoke<bool>(N::PED::IS_PED_FLEEING,e)) return false;
        Site s;
        if(!invoke<bool>(Ent::IS_ENTITY_IN_AIR,e) || invoke<bool>(N::PED::IS_PED_USING_ANY_SCENARIO,e) ||
           !site(p,forward(e),false,s) || dist(s.base,player)<2.4f) {
            return false;
        }
        loadHunt(e,s,false,now);
        return true;
    }
    void loadHunt(Entity e,Site s,bool test,U now) {
        if(whistle.caller==e) whistle.stop();
        debug=test;subject=e;location=s;
        preyScale=birdScale(e);
        caught=false;lastCatch="None";
        flight.remember(e,false);
        for(auto m : motions) invoke<void>(Stream::REQUEST_ANIM_DICT,m.dict);
        requested=true;
        transition(Mode::Loading,now);
        status(test?"debug candidate, requesting clip":"ambient bird over water, requesting clip");
    }
    void perchNearby(Entity player,V p,U now) {
        if(mode!=Mode::Idle) {feedback="Busy - stop current test";return;}
        const auto camera=BirdCamera::read();
        auto at=camera.center(4.5f);
        if(dist(at,p)<1.5f) at=camera.center(6.f);
        if(!valid(at)) {feedback="坐标无效";return;}
        enqueue(at,toward(at,p,camera.view.dir),now,false);
        jobs.back().perching=true;
        feedback="正在生成翠鸟并寻找落脚点";
    }
    void startPerch(Entity e,U now,bool autonomous) {
        const V at=pos(e);
        if(!valid(at)) {feedback="Bird position unavailable";return;}
        V direction=forward(e);
        if(std::hypot(direction.x,direction.y)<.95f) direction={0,1,0};
        float z{};
        if(!LowFlight::level(at,z)) z=at.z-1.35f;
        location={{at.x,at.y,z},direction};
        subject=e;debug=!autonomous;perchOnly=true;outer=false;
        automatic=autonomous;
        preyScale=birdScale(e);
        // Locating a bird is independent of starting a perch test.
        for(auto m:motions) invoke<void>(Stream::REQUEST_ANIM_DICT,m.dict);
        requested=true;
        transition(Mode::Loading,now);
        if(debug) feedback="Searching around bird";
        status(automatic?"kingfisher seeking branch":"manual perch requested");
    }
    // Only discover new fishing candidates occasionally. The frequent hunt
    // check uses known handles, without a nearby-ped query or debug census.
    U lastDiscovery{};
    V discoveryAt{};
    void discoverFishers(Entity player,V p,U now) {
        if(scans && now-lastDiscovery<4500 &&
           (now-lastDiscovery<1500 || dist(discoveryAt,p)<15.f)) return;
        if(!fishingHours()) return;
        lastDiscovery=now;discoveryAt=p;++scans;
        Entity list[64]{};
        const unsigned n=nearby(player,list);
        for(unsigned i=0;i<n;i++) {
            const Entity e=list[i];
            if(e!=player && isKingfisher(e) && dist(pos(e),p)<=43.f)
                flight.remember(e,false);
        }
    }
    static V toward(V from,V to,V fallback) {
        const float x=to.x-from.x,y=to.y-from.y,d=std::hypot(x,y);
        return d>.1f?V{x/d,y/d,0}:fallback;
    }
    V perchPoint() const {
        const auto& foot=meal[LAND];
        return branch.point(foot.x*preyScale,(foot.y-6.f)*preyScale,footHeight*preyScale);
    }
    V hoverPoint() const {return location.point(path[0].x,path[0].y,path[0].z);}
    bool taken(V at,Entity self={}) const {
        if(subject.valid() && subject!=self && (lastGrip || fromBranch()) && dist(branch.base,at)<.6f) return true;
        for(const auto& b:flight.birds)
            if(b.e!=self && isKingfisher(b.e) && dist(pos(b.e),at)<.6f) return true;
        for(const auto& b:flock) if(b.e!=self && matchesBird(b.e,b.kind) &&
            (dist(pos(b.e),at)<.6f || (b.flight.active && dist(b.destination,at)<.6f))) return true;
        for(const auto& j:jobs) if(dist(j.point,at)<.6f) return true;
        return false;
    }
    static std::vector<V> perchOccupants(Entity player) {
        Entity list[64]{};
        const auto n=nearby(player,list);
        std::vector<V> others;
        for(unsigned i=0;i<n;++i) if(list[i]!=player && exists(list[i])) others.push_back(pos(list[i]));
        return others;
    }
    bool freePerch(const shore::Point& point,V p,const std::vector<V>& others,bool wild) const {
        const V at=point.at;
        const float d=dist(p,at);
        if(d>Respawn::radius-.1f || d<(wild?6.f:1.f) || taken(at) || !shore::dry(at)) return false;
        if(std::any_of(others.begin(),others.end(),[&](V other){return dist(other,at)<.6f;})) return false;
        if(!wild) return PerchSearch::onScreen(at);
        if(PerchSearch::onScreen(at)) return false;
        return std::none_of(jobs.begin(),jobs.end(),[&](const auto& j){
            return j.wild && Habitat::samePatch(at,j.point);});
    }
    void queuePerch(const shore::Point& point,V target,U now,bool wild,bool refill) {
        const V dir=toward(point.at,target,{0,1,0});
        enqueue(LowFlight::standing(point,dir,debugScale.owned?10.f:1.f),dir,now,false,wild,refill,&point,target);
    }
    bool spawnOnPerch(Entity player,V p,U now) {
        const auto choices=shore::nearby(p,Respawn::radius);
        const auto others=perchOccupants(player);
        for(bool high:{true,false}) for(const auto& choice:choices) {
            const auto& point=*choice.point;
            if(point.high!=high || !freePerch(point,p,others,false)) continue;
            queuePerch(point,p,now,false,false);
            return true;
        }
        return false;
    }
    void samplePerches(U now,Entity player,V p,const std::vector<Respawn::Bird>& birds,bool refill) {
        const auto others=perchOccupants(player);
        habitat.sample(now,player,p,birds,flight,
            [&](const shore::Point& point){return freePerch(point,p,others,true);},
            [&](const shore::Point& point){
                V water=point.water[0];
                water.z+=1.65f;
                queuePerch(point,water,now,true,refill);
            });
    }
    void nextPerch(Entity self) {
        search={};
        while(candidate<candidates.size()) {
            const auto& choice=candidates[candidate++];
            const V at=choice.point->at;
            if(taken(at,self) || !shore::dry(at)) continue;
            Site target{at,toward(at,launch.base,launch.dir)};
            const bool reuse=landedAt && dist(at,lastPerch.base)<.01f;
            search.indexed(launch,target,self,reuse);
            return;
        }
    }
    void choosePerches(Entity self,bool wide) {
        candidates=shore::nearby(launch.base,wide?PerchSearch::radius:11.f);
        std::erase_if(candidates,[&](const auto& choice){
            const auto at=choice.point->at;
            return choice.d<.45f || std::abs(at.z-launch.base.z)>5.f;
        });
        std::stable_sort(candidates.begin(),candidates.end(),[](auto a,auto b){
            return a.point->high>b.point->high;
        });
        candidate=0;
        nextPerch(self);
    }
    void routeTick() {
        search.step();
        if(search.exhausted() && candidate<candidates.size()) nextPerch(subject);
    }
#include "kingfisher/TestFishing.h"
    static float yaw(V dir) {return std::atan2(-dir.x,dir.y);}
    static float turn(float a,float b,float t) {
        return a+std::remainder(b-a,6.2831853f)*ease(t);
    }
    Site approach(const Sample& s) const {
        // The animation supplies the timing of braking and the flare.
        // Map only the long flight to the chosen branch, preserving foot offsets in metres.
        const float progress=std::clamp(s.y/6.f,0.f,1.f);
        Site route=search.route(progress);
        const float bearing=yaw(route.dir);
        const float angle=turn(turn(yaw(launch.dir),bearing,progress*4.f),yaw(branch.dir),
                               (progress-.67f)/.30f);
        route.dir={-std::sin(angle),std::cos(angle),0};
        const float landing=ease((progress-.85f)/.15f);
        route.base=route.point(s.x,(s.y-progress*6.f)*(1+(preyScale-1)*landing),
                               s.z+landing*(footHeight*preyScale-meal[LAND].z));
        return route;
    }
    bool joint(U hash,V& p) const {
        const int i=ENTITY::GET_ENTITY_BONE_INDEX_BY_NAME(subject,int(hash));
        if(i<0 || i>=126) return false;
        p=invoke<V>(Ent::GET_WORLD_POSITION_OF_ENTITY_BONE,subject,i);
        return valid(p) && dist(p,expected)<.22f*preyScale;
    }
    bool bill(V& out,V* head=nullptr,float* bank=nullptr) const {
        V h,j,n;
        if(!joint(0x34c53e77,h) || !joint(0xbf347eb6,j) || !joint(0x43809ad9,n)) return false;
        // Closed bill in the SKEL_Head, FACIAL_C_Jaw, MH_Nape_End basis.
        // The two offsets are measured in metres at 1x in the exported rig.
        if(std::abs(dist(j,h)/preyScale-.01395f)>.003f ||
           std::abs(dist(n,h)/preyScale-.01461f)>.003f) return false;
        const V a{j.x-h.x,j.y-h.y,j.z-h.z},b{n.x-h.x,n.y-h.y,n.z-h.z};
        if(head) *head=h;
        // Midpoint of the opposing mandible surfaces at 53.55 mm in
        // the bind mesh, 8.1 mm farther inside than the previous bite.
        const V cross{(a.y*b.z-a.z*b.y)/preyScale,(a.z*b.x-a.x*b.z)/preyScale,
                      (a.x*b.y-a.y*b.x)/preyScale};
        out={h.x+3.11226f*a.x+1.60071f*b.x-2.76454f*cross.x,
             h.y+3.11226f*a.y+1.60071f*b.y-2.76454f*cross.y,
             h.z+3.11226f*a.z+1.60071f*b.z-2.76454f*cross.z};
        if(bank) *bank=std::asin(std::clamp((-.00102f*a.z-.03044f*b.z-49.05443f*cross.z)
                                           /(.010f*preyScale),-1.f,1.f));
        return std::abs(dist(out,h)/preyScale-.04855f)<.006f;
    }
    void probeFlight(unsigned sample) const {
        V h,l,r,tip;
        const bool head=joint(0x34c53e77,h);
        const bool wings=joint(0xa49bbd43,l) && joint(0xb35aba83,r);
        char msg[148];
        std::snprintf(msg,sizeof msg,"native flap sample=%u scale=%.0f head_m=%.4f wrist_span_m=%.4f grip=%s",
            sample,preyScale,head?dist(h,expected):-1.f,wings?dist(l,r):-1.f,bill(tip)?"bones":"estimated");
        status(msg);
    }
    V poseFish(U now,Site anchor,const Sample& s,float scale,float grip=1.f) {
        auto target=anchor.point(s.fx*scale,s.fy*scale,s.fz*scale);
        if(grip>0 && playback(current).dict==seek.dict) {
            V tip;
            if(!bill(tip)) {
                // Mean closed grip sampled from the native sparrow flap.
                const float c=std::cos(pitch),d=std::sin(pitch);
                tip=anchor.point(.001f*preyScale,(.05051f*c-.03589f*d)*preyScale,
                                 (.05051f*d+.03589f*c)*preyScale);
            }
            target={target.x+(tip.x-target.x)*grip,target.y+(tip.y-target.y)*grip,
                    target.z+(tip.z-target.z)*grip};
        }
        V rotation{s.rx,s.ry,yaw(anchor.dir)+s.rz};
        if(caught) {
            // Blend out the baked swim once. Keep one clock through the
            // climb, search and return so a route change cannot restart it.
            const U age=now-caughtAt;
            const auto kick=strikes?FishKick{}:FishKick::flight(age,fishRatio);
            const float across=turn(s.rz,3.14159265f,age/210.f);
            rotation={s.rx*(1-ease(age/210.f)),s.ry*(1-ease(age/210.f))-kick.lift,
                      std::remainder(yaw(anchor.dir)+across+kick.sweep,6.2831853f)};
        }
        // In ZXY order the first column is the world-space tail axis.
        const auto axis=Feeding::tailAxis(rotation);
        const float offset=Feeding::bite*fishScale()*grip;
        target={target.x-axis.x*offset,target.y-axis.y*offset,target.z-axis.z*offset};
        ENTITY::SET_ENTITY_COORDS_NO_OFFSET(fish,target,true,true,false,0.f);
        ENTITY::SET_ENTITY_ROTATION(fish,rotation,2,false);
        return target;
    }
    // Keep the native stance pivoted at the feet without writing joint angles.
    V feedPose(Feeding& pose) {
        if(pose.contactWeight>0 && levelGrip.y>0) {
            const float correction=pose.contactPitch(footHeight,levelGrip)
                -pose.contactPitch(footHeight,{0,Feeding::gripY,Feeding::gripZ});
            pose.tilt+=pose.contactWeight*std::clamp(correction,-.32f,.32f);
        }
        const float tilt=pose.tilt,roll=pose.roll,side=pose.side;
        levelFeed=std::abs(tilt)+std::abs(roll)+std::abs(side)<.001f;
        const V rot{tilt,roll,yaw(branch.dir)+side};
        const float z=footHeight*preyScale,y=(meal[LAND].y-6.f)*preyScale;
        expected=Site{branch.base,{-std::sin(rot.z),std::cos(rot.z),0}}.point(
            z*std::sin(roll),y*std::cos(tilt)-z*std::cos(roll)*std::sin(tilt),
            z*std::cos(roll)*std::cos(tilt)+y*std::sin(tilt));
        return rot;
    }
    void feedFish(Feeding pose,U now,V rot,bool impact) {
        // Actual SKEL_Head-local midpoint of the two grip vertices, converted
        // from the stock perch's glTF bind axes to native XYZ in metres.
        const V mount{.04404f,-.02043f,-.00047f-Feeding::bite*fishRatio};
        constexpr V across{.26613f,-1.74659f,1.16912f};
        // Hand off to the live grip before the first regrip so the tail
        // can pivot independently during the blows.
        const bool settling=now-feedStart<230;
        if(settling && !pinFallback && !pinRequested) {
            const int head=ENTITY::GET_ENTITY_BONE_INDEX_BY_NAME(subject,0x34c53e77);
            if(head>0 && head<126) {
                invoke<void>(Ent::ATTACH_ENTITY_TO_ENTITY,fish,subject,head,mount,across,
                             false,false,false,false,2);
                pinTime=now;pinRequested=true;
            } else pinFallback=true;
        }
        V tip{},head{};
        float bank{};
        const bool measured=bill(tip,&head,&bank);
        if(measured && levelFeed && !pose.turn) {
            const V delta{(tip.x-expected.x)/preyScale,(tip.y-expected.y)/preyScale,(tip.z-expected.z)/preyScale};
            const auto d=branch.dir;
            const V local{d.y*delta.x-d.x*delta.y,d.x*delta.x+d.y*delta.y,delta.z};
            if(local.y>.022f && local.y<.085f && std::abs(local.z)<.06f && std::abs(local.x)<.07f)
                levelGrip=local;
        }
        if(pinRequested) {
            if(settling) {
                if(now-pinTime<80) return;
                if(pinned() && (!measured || dist(pos(fish),tip)<.009f*preyScale)) {
                    if(!pinChecked) status("fish pinned to SKEL_Head on landing");
                    pinChecked=true;
                    return;
                }
                pinFallback=true;
                status("fish pin missed; following live bill");
            }
            unpin();
        }
        V outward{};
        if(measured) {
            outward={tip.x-head.x,tip.y-head.y,tip.z-head.z};
        } else {
            const float c=std::cos(rot.x),d=std::sin(rot.x);
            const V dir{-std::sin(rot.z),std::cos(rot.z),0};
            tip=Site{expected,dir}.point(-.00181f*preyScale,(Feeding::gripY*c-Feeding::gripZ*d)*preyScale,
                                         (Feeding::gripY*d+Feeding::gripZ*c)*preyScale);
            const float angle=rot.x-.013f;
            bank=rot.y;
            outward={dir.x*std::cos(angle),dir.y*std::cos(angle),std::sin(angle)};
        }
        pose.meetPerch((tip.z-branch.base.z)/preyScale);
        const auto target=pose.prey(tip,outward,preyScale,bank*(1-ease(-pose.tilt/.55f))*(1-pose.contactWeight));
        if(target.scale<fishScale())
            invoke<void>(N::OBJECT::_SET_OBJECT_SCALE,fish,target.scale);
        ENTITY::SET_ENTITY_COORDS_NO_OFFSET(fish,target.origin,true,true,false,0.f);
        ENTITY::SET_ENTITY_ROTATION(fish,target.rotation,2,false);
        if(debug && impact) {
            const auto axis=Feeding::tailAxis(target.rotation);
            const float noseZ=target.origin.z-(Feeding::nose-Feeding::bite)*target.scale*axis.z;
            char line[144];
            std::snprintf(line,sizeof line,"strike %u %s grip, target nose above perch %.1f mm, pitch %.1f deg",
                          strikes,measured?"live":"estimated",1000*(noseZ-branch.base.z)/preyScale,rot.x*57.29578f);
            status(line);
        }
    }
    void grip(U now) {
        lastGrip=now;
        // Measure the feet relative to the entity, not its previous target.
        // Only sample the level pose so a strike cannot change the pivot.
        const bool levelMeal=current.dict==eat.dict && now-feedStart>240 && levelFeed;
        if(((current.dict==rest.dict && (!automatic || levelFeed)) || levelMeal) && mode==Mode::Playing && now-started>180) {
            V left{},right{};
            bool feet=joint(0x3ec3bb37,left) && joint(0xafce3373,right);
            if(feet) {
                const float h=(pos(subject).z-std::max(left.z,right.z))/preyScale;
                const float span=dist(left,right)/preyScale;
                feet=span>.014f && span<.041f && h>.032f && h<.082f;
                if(feet) footHeight+=.25f*(h-seat-footHeight);
            }
            expected=perchPoint();
            if((debug || automatic) && feet && now-lastContactLog>=4000) {
                char line[160];
                std::snprintf(line,sizeof line,"native perch %s foot offset L/R=%.1f/%.1f mm",
                    debug?"test":"wild",(left.z-branch.base.z)*1000,(right.z-branch.base.z)*1000);
                status(line);
                lastContactLog=now;
            }
        }
        // Per-frame only. Interruption or hot reload must not leave a frozen bird.
        invoke<void>(Ent::SET_ENTITY_VELOCITY,subject,V{});
    }
    void recoverPerch(U now) {
        status("foot support lost; seeking nearby wood");
        if(whistle.caller==subject) whistle.stop();
        unpin();
        resumeMeal=current.dict==eat.dict?now-feedStart:0;
        wasStaying=staying;
        staying=opening=false;lastGrip=0;
        watch={};relocating=perchOnly=true;
        withPrey=holding();
        begin=expected=pos(subject);
        location={begin,branch.dir};
        location.base.z-=1.35f;
        launch={begin,branch.dir};
        launch.base.z+=.2f;
        ENTITY::SET_ENTITY_ROTATION(subject,{0,0,yaw(branch.dir)},2,false);
        if(!play(seek,now)) {finish(now,"perch recovery unavailable");return;}
        if(!withPrey) flight.takeoff(subject,begin,now,whistle);
        beginSearch(false,now);
    }
#include "kingfisher/Watch.h"
    void postCatch(U now) {
        if(current.dict==seek.dict) {
            if(fromBranch() && !relocating) {
                // Only the hovering route crosses the last two metres over
                // water. The direct strike has its own swept approach.
                const bool single=watch.direct || watch.changing;
                const float u=single?phase*phase*(2.f-phase):ease(phase/.77f);
                const float v=single?0.f:ease((phase-.77f)/.23f);
                const Site route=(watch.direct?watch.route:search).route(1-u);
                const V end=hoverPoint();
                expected={route.base.x+(end.x-launch.base.x)*v+(begin.x-branch.base.x)*(1-u),
                          route.base.y+(end.y-launch.base.y)*v+(begin.y-branch.base.y)*(1-u),
                          route.base.z+(end.z-launch.base.z)*v+(begin.z-branch.base.z)*(1-u)+.10f*u*(1-u)};
                const float heading=turn(turn(yaw(branch.dir),yaw({-route.dir.x,-route.dir.y,0}),phase*6),
                                         yaw(location.dir),(phase-.78f)/.22f);
                ENTITY::SET_ENTITY_COORDS_NO_OFFSET(subject,expected,true,true,false,0.f);
                if(watch.direct) {
                    pitch=-.48f*ease((phase-.68f)/.32f);
                    ENTITY::SET_ENTITY_ROTATION(subject,{pitch,0,heading},2,false);
                } else invoke<void>(Ent::SET_ENTITY_HEADING,subject,heading);
                if(phase<1) return;
                if(watch.changing) {
                    search=watch.route;watch.outbound=false;
                    advance(now);
                } else if(!debug && !fishingHours()) {
                    // Dusk during departure. Retrace the cleared path without fishing.
                    if(watch.direct) {
                        search=watch.route;launch={expected,location.dir};
                        pitch=0;
                        ENTITY::SET_ENTITY_ROTATION(subject,{0,0,heading},2,false);
                    }
                    else if(dist(expected,launch.base)>.15f) {
                        LowFlight::guide(subject,{expected,location.dir},location.base.z);
                        finish(now,"dusk before fishing");return;
                    }
                    perchOnly=true;advance(now);
                } else if(!play(hunt,now)) finish(now,"dive unavailable");
                return;
            }
            const float gain=ease(phase*4);
            expected={begin.x+(launch.base.x-begin.x)*gain,begin.y+(launch.base.y-begin.y)*gain,
                      begin.z+(launch.base.z-begin.z)*gain};
            ENTITY::SET_ENTITY_COORDS_NO_OFFSET(subject,expected,true,true,false,0.f);
            if(withPrey && holding())
                poseFish(now,{expected,launch.dir},meal[0],preyScale);
            else withPrey=false;
            if(!search.found()) routeTick();
            if((phase>=.25f && (search.found() || search.exhausted())) || phase>=1) advance(now);
            return;
        }
        if(current.dict==rest.dict) {
            ENTITY::SET_ENTITY_COORDS_NO_OFFSET(subject,expected,true,true,false,0.f);
            invoke<void>(Ent::SET_ENTITY_HEADING,subject,yaw(branch.dir));
            if(!opening && lastGrip && !fish.valid() && now-started>=800)
                whistle.start(subject,expected,now,Voice::Sing,flight.owns(subject));
            if(opening && now-started>=1250) {
                depart(now);
            } else if(phase>=1.f && !branchTest) finish(now,"rested on branch",true);
            return;
        }
        const bool flying=current.dict==carry.dict;
        const U frame=flying?U(std::round(phase*LAND)):
            LAND+U(std::round(phase*(std::size(meal)-1-LAND)));
        const auto& s=meal[frame];
        const U elapsed=now-feedStart;
        const U clock=flying?0:mealTiming.clipTime(elapsed);
        const bool impact=!flying && strikes<std::size(hits) && clock>=MealTiming::timeAt(hits[strikes]);
        // Present contact for one frame even if a slow tick crossed the
        // entire low pose. The rest of the meal stays on its original clock.
        U poseTime=elapsed;
        if(impact) {
            U hit=MealTiming::timeAt(hits[0]);
            for(unsigned i=0;i<strikes;++i) hit+=mealTiming.interval(i);
            if(elapsed-hit<220) poseTime=hit;
        }
        auto feeding=flying?Feeding{}:Feeding::sample(mealTiming,poseTime,fishRatio,footHeight);
        Site anchor=branch;
        V rotation{};
        if(flying) {
            anchor=approach(s);
            expected=anchor.base;
        } else rotation=feedPose(feeding);
        if(!valid(expected)) {finish(now,"invalid perch target");return;}
        if(withPrey && !swallowed && !holding()) {
            finish(now,"lost prey before swallowing");return;
        }
        ENTITY::SET_ENTITY_COORDS_NO_OFFSET(subject,expected,true,true,false,0.f);
        if(flying) invoke<void>(Ent::SET_ENTITY_HEADING,subject,yaw(anchor.dir));
        else ENTITY::SET_ENTITY_ROTATION(subject,rotation,2,false);
        while(!flying && strikes<std::size(hits) &&
              clock>=MealTiming::timeAt(hits[strikes])) {
            ++strikes;
            if(strikes==std::size(hits)) status("prey stilled");
        }
        if(withPrey && !swallowed) {
            if(flying) poseFish(now,anchor,s,preyScale);
            else if(!feeding.consumed) feedFish(feeding,now,rotation,impact);
            else {
                unpin();
                discard(fish);fish={};swallowed=true;
                lastCatch="Swallowed";status("fish swallowed head first");
            }
        }
        if(phase<1.f) return;
        if(flying) {
            if(whistle.caller==subject) whistle.stop();
            lastPerch=branch;
            landedAt=now;
            lastEstimated=search.estimate();
            lastGrip=now;
            grip(now);
        }
        if(flying && withPrey && loaded(eat)) {
            if(!resumeMeal) {
                levelGrip={};
                mealTiming.start(now^U(subject.a)^U(subject.b)^U(GetTickCount64()));
            }
            if(!play(eat,now)) {finish(now,"feeding clip unavailable");return;}
            feedStart=now-resumeMeal;resumeMeal=0;
            status("landed with fish: native sparrow perch");
        } else {
            expected=perchPoint();
            ENTITY::SET_ENTITY_ROTATION(subject,{0,0,yaw(branch.dir)},2,false);
            if(loaded(rest) && play(rest,now)) {
                if(perchOnly) feedback="已落枝";
                if(branchTest || perchOnly || !debug) {
                    staying=true;
                    if(!perchOnly && !wasStaying) ++successes;
                    if(swallowed && !wasStaying) ++meals;
                    if(restoreCollision) ENTITY::SET_ENTITY_COLLISION(subject,false,true,false);
                    restoreCollision=false;
                    if(branchTest) feedback=swallowed?"已吞下鱼，停在枝头":"已返回栖枝";
                    if(debug) status("test complete: holding native perch until Stop Test");
                    else beginWatch(now);
                }
                status("resting on branch");
            }
            else finish(now,"landed; resting clip unavailable",true);
        }
    }
    void beginSearch(bool wide,U now) {
        outer=wide;
        choosePerches(subject,wide);
    }
    void advance(U now) {
        if(!eligible(subject) || invoke<bool>(N::PED::IS_PED_FLEEING,subject)) {
            finish(now,"bird lost during transfer");return;
        }
        withPrey=holding();
        const auto& r=search.stats;
        char msg[224];
        std::snprintf(msg,sizeof msg,"native perch route checked=%zu candidates=%zu blocked=%u found=%d reused=%d",
            candidate,candidates.size(),r.blocked,search.found(),search.reused());
        status(msg);
        if(!search.found() && !outer && loaded(seek) && play(seek,now)) {
            begin=expected;
            launch.base.z=location.base.z+1.35f;
            beginSearch(true,now);
            if(debug) feedback="Searching out to 25 m";
            status("hovering low; searching around bird out to 25 m");
            return;
        }
        if(!search.found() || !loaded(carry)) {
            if(perchOnly) {
                if(automatic || relocating) {
                    LowFlight::guide(subject,{expected,launch.dir},location.base.z);
                    finish(now,"no suitable branch; guiding above ground");return;
                }
                const char* message=search.found()?"Landing clip unavailable":
                    r.blocked?"Perch path blocked":"No native perch within 25 m";
                finish(now,message);feedback=message;return;
            }
            finish(now,search.found()?"landing clip unavailable; low flight":"no safe branch; low flight",true);return;
        }
        if(!branchTest || relocating) branch=search.result();
        // Reverse across the same foothold when the pond is behind the bird.
        if(!debug && !perchOnly && !watch.outbound) {
            const V d=toward(branch.base,location.base,branch.dir);
            if(d.x*branch.dir.x+d.y*branch.dir.y<0) branch.dir={-branch.dir.x,-branch.dir.y,0};
        }
        if(search.detour()) status("curving around wood on approach");
        if(!valid(branch.base) || !valid(branch.dir) ||
           std::hypot(branch.base.x-launch.base.x,branch.base.y-launch.base.y)>
               (fromBranch()?(branchTest?testWaterReach:watchWaterReach)+2.2f:PerchSearch::radius) ||
           std::hypot(branch.dir.x,branch.dir.y)<.95f) {
            finish(now,"invalid perch; leaving water",true);return;
        }
        Motion inbound=carry;
        if(fromBranch()) inbound.ms=U(std::clamp(dist(launch.base,branch.base)*105.f,float(carry.ms),6200.f));
        if(!play(inbound,now)) {finish(now,"return flight unavailable");return;}
        std::snprintf(msg,sizeof msg,"branch xyz=%.2f,%.2f,%.2f from=%.2f,%.2f,%.2f",
            branch.base.x,branch.base.y,branch.base.z,launch.base.x,launch.base.y,launch.base.z);
        status(msg);
        status(withPrey?"carrying catch to perch":"returning to branch without fish");
    }
    void tick(U now,Entity player,bool ready,U cmd,U clicks=0,U perched=0) {
#ifdef GBW_TEQUILA_NATIVE
#ifndef KF_TEST
        cmd=observation(cmd);
        clicks=perched=0;
#endif
        // The existing controller can finish a resident's motion if the
        // Tequila texture lease expires. Never start a new test until ready.
        if(!acceptWild) {
            cmd&=~U(testActions);
            cleanup.next&=~U(testActions);
            if(std::any_of(jobs.begin(),jobs.end(),[](const auto& job){return !job.wild;}))
                cmd|=ClearBirds;
        }
#else
        if(cmd&SpawnPerched) ++perched;
        if(cmd&ToggleScale) debugScale.enabled=!debugScale.enabled;
        debugScale.sync(clicks || perched || (cmd&(ToggleScale|TestHunt)));
        if(cmd&ToggleScale) feedback=debugScale.owned?"10x - spawn a new bird":
            debugScale.enabled?"Waiting for model":"1x - spawn a new bird";
#endif
        const bool active=ready && exists(player) && !ENTITY::IS_ENTITY_DEAD(player);
        if(active) wildSpawn.observe(player,now);
        const U kind=selectedSpecies.load();
        const bool switched=kind!=selected;
        if(switched) {
            selected=kind;locator.off();
            flight.natural={};census[kind][0]=0;
            feedback="就绪";
        }
        if((cmd&StopTest) && std::any_of(jobs.begin(),jobs.end(),[](const auto& j){return j.perching;}))
            cmd=ClearBirds|(cmd&Report);
        testTick(now,active,switched,cmd,clicks,perched);
        if(previewMenu::hold.load() && (cmd&(ViewSpawn|SiteSpawn))) {
            if(active) fixedSpawn(player,now,cmd&SiteSpawn);
            else feedback="玩家暂不可用";
            cmd&=~U(ViewSpawn|SiteSpawn);
        }
        if(!selected && (cmd&ViewSpawn)) ++clicks;
        if(active && (cmd&animations) && preview.request(selected,cmd,cleanup.anchor,dice)) {
            enqueue(preview.at,preview.direction,now,false,false,false,nullptr,{},selected);
            jobs.back().previewTicket=preview.ticket;
            feedback="等待生成预览鸟";
        }
        flockTick(now,player,active,cmd);
        spawnTick(now,player,clicks);
        preview.tick(now);
        updateNightSound(now,active);
        updateBlackbirdSound(now,active,cmd);
        wormTick(now,active);
        if(cmd&Report) {report();++reports;}
        if(pending.waiting && (pending.direct || now-lastPoll>=65)) {
            lastPoll=now;
            Entity result=pending.poll(now);
            if(result.valid()) {
                if(mode==Mode::Playing && current.dict==hunt.dict && phase<.71f) {
                    fish=result;
                    static std::minstd_rand sizes(U(GetTickCount64())^now);
                    fishRatio=drawFishRatio(sizes);
                    ENTITY::SET_ENTITY_COLLISION(fish,false,false,false);
                    invoke<void>(N::OBJECT::_SET_OBJECT_SCALE,fish,fishScale());
                    ENTITY::SET_ENTITY_VISIBLE(fish,true);
                    invoke<void>(vise_menu::natives::hash::SET_ENTITY_VISIBLE_REAL,fish,true,true);
                    invoke<void>(Ent::SET_ENTITY_ALPHA,fish,255,false);
                    char line[100];
                    std::snprintf(line,sizeof line,"tiger shark spawned at %.0fx, fish %.0f%% (%.1f mm)",
                                  preyScale,fishRatio*100,73.416f*fishScale());
                    status(line);
                } else discard(result);
            }
        }
        const U priorPhase=refresh.phase;
        refresh.update(now,player,active,flight);
        const bool checkpoint=priorPhase!=refresh.phase && !refresh.stopped;
#ifdef GBW_TEQUILA_NATIVE
        if(!active && !exists(player)) {clearSightings();locator.off();}
        if(cmd&findActions) {
            if(active) findBird(player,pos(player),now,(cmd&FindLatest)!=0);
            else locator.off();
        }
        locator.update(player,now,active);
        if((cmd&(findActions|Report)) && locator.tracking)
            status(locator.info);
#else
        if(active && (cmd&Locate) && !selected) findKingfisher(player,pos(player),now);
        locator.update(player,now,active);
        if(((cmd&(Locate|Report)) || (locator.tracking && now==locator.since)) && locator.tracking)
            status(locator.info);
#endif
        whistle.update(now,active,subject);
        if(!active) {
            flight.natural={};
            if(mode!=Mode::Idle) finish(now,"player inactive");
            if(perched || (cmd&~Report)) feedback="请进入自由探索";
            return;
        }
        V p=pos(player);
        if(!valid(p)) {
            flight.natural={};
            whistle.stop();
            if(mode!=Mode::Idle) finish(now,"invalid player coordinates");
            feedback="Invalid player position";
            return;
        }
        bool began=false;
#if !defined(GBW_TEQUILA_NATIVE) || defined(KF_TEST)
        if(cmd&RespawnNearby) {
            if(checkpoint || refresh.busy() || std::any_of(jobs.begin(),jobs.end(),[](const auto& j){return j.wild && !j.kind;}))
                feedback="正在刷新";
            else {
                if(!debug && subject.valid() && (flight.wild(subject) || Respawn::ambient({subject,model},player,p,flight)))
                    finish(now,"ambient hunt ended for bird refresh");
                habitat.reset(now);
                locator.off();
                refresh.begin(now,player,p,flight);
                began=true;
                feedback="正在刷新附近野生鸟";
            }
        }
#endif
        if(heronPools.verified==std::size(HeronPools::targets) && !began) {
            if(checkpoint && priorPhase>=2) {
                samplePerches(now,player,p,refresh.observed,true);
            } else if(Habitat::autoScan.load() && !refresh.busy() && now-habitat.last>=4500) {
                samplePerches(now,player,p,Respawn::scan(player,p,flight),false);
            }
        }
        // The last scan can still queue a bird. Wait for the actual task result.
        if(checkpoint && !began) refresh.report();
        if(mode==Mode::Idle && !cleanup.busy && preview.state==Preview::Empty && !refresh.busy() &&
           !pending.waiting && !(cmd&(Locate|FindSpecies|FindLatest|TestHunt|Perch))) discoverFishers(player,p,now);
        flight.update(now,player,p,subject.valid()?subject:testBird,whistle);
        perched=manualKingSlots(perched);
        for(U i=0;i<perched;++i) if(!spawnOnPerch(player,p,now)) {
            feedback="镜头内没有空闲栖枝";break;
        }
        if(cmd&StopTest) {
            if(debug && mode!=Mode::Idle) {
                finish(now,"debug test cancelled");
                feedback="测试已停止";
                return;
            }
            bool released=false;
            for(auto& b:flight.birds) if(b.home && !b.wild) {
                b.home=nullptr;
                if(bird(b.e,b.own) && ENTITY::IS_ENTITY_PLAYING_ANIM(b.e,b.idle.dict,b.idle.clip,1))
                    invoke<void>(N::TASK::STOP_ANIM_TASK,b.e,b.idle.dict,b.idle.clip,.08f);
                released=true;
            }
            feedback=released?"已解除栖枝固定":"没有进行中的测试";
        }
        if(cmd&(PreviewCall|PreviewSing)) {
            const Voice kind=cmd&PreviewSing?Voice::Sing:Voice::Call;
            const bool busy=whistle.caller.valid();
#ifndef KF_TEST
            const bool played=!busy && audio.play({.32f,.32f},kind);
#else
            const bool played=!busy;
#endif
            if(played) {whistle.previewStarted=now;whistle.previewLength=duration(kind);}
            feedback=busy?"翠鸟正在鸣叫":!played?"录音暂不可用":kind==Voice::Sing?"已播放翠鸟枝头鸣声":"已播放翠鸟飞行叫声";
        }
        if((automatic && (cmd&Perch)) || ((cmd&TestHunt) && mode!=Mode::Idle && !debug && !pending.waiting))
            finish(now,"ambient controller released for manual test");
        if(cmd&Perch) {perchNearby(player,p,now);return;}
        if(cmd&TestHunt) {
            if(mode!=Mode::Idle || pending.waiting) {
                feedback="当前动作未结束，请稍后再试";
            } else {
                lastScan=now;
                feedback="正在测试捕鱼";
                testFishing(player,p,now);return;
            }
        }
        if(mode==Mode::Idle) {
            if(refresh.phase==1 || cleanup.busy || std::any_of(jobs.begin(),jobs.end(),[](const auto& j){return j.perching;})) return;
            if(!pending.waiting && flight.perched.valid() && eligible(flight.perched)) {
                startPerch(flight.perched,now,true);
                if(mode==Mode::Loading) {
                    adopting=true;
                    expected=pos(subject);
                    if(std::hypot(flight.perchFacing.x,flight.perchFacing.y)>.95f) location.dir=flight.perchFacing;
                    search.indexedRest({flight.contact,location.dir},subject);
                }
                return;
            }
            if(!pending.waiting && flight.grounded.valid() && eligible(flight.grounded)) {
                startPerch(flight.grounded,now,true);
                flight.grounded={};
                return;
            }
            if(pending.waiting || now-lastScan<480) return;
            lastScan=now;
            if(now-lastEnd>=cooldown && fishingHours() && preview.state==Preview::Empty) {
                for(auto& b:flight.birds) if(select(b.e,p,now)) break;
            }
            if(mode==Mode::Idle) {
                const Entity next=flight.lookout(p,now);
                if(next.valid()) startPerch(next,now,true);
            }
            return;
        }
        if(mode==Mode::Finding) {searchTick(player,p,now);return;}
        if(mode==Mode::DebugSpawn) {
            if(testBird.valid()) {
                const auto e=testBird;
                testBird={};
                if(!eligible(e)) {finish(now,"branch test bird unavailable");return;}
                search.ignoreBird(e);
                branch.dir=toward(branch.base,p,branch.dir);
                expected=perchPoint();
                ENTITY::SET_ENTITY_COORDS_NO_OFFSET(e,expected,true,true,false,0.f);
                invoke<void>(Ent::SET_ENTITY_HEADING,e,yaw(branch.dir));
                loadHunt(e,location,true,now);
            }
            return;
        }
        if(!eligible(subject) || (!(branchTest && lastGrip) && ((!perchOnly && dist(p,location.base)<2) ||
           dist(p,location.base)>(branchTest?180:perchOnly?80:53) || invoke<bool>(N::PED::IS_PED_FLEEING,subject) ||
           invoke<bool>(N::PED::IS_PED_SHOOTING,player)))) {
            finish(now,"bird gone, frightened or out of range");return;
        }
        if(mode==Mode::Loading) {
            if(now-started>4500) {finish(now,"animation dictionary timed out");return;}
            if(adopting) {
                search.step();
                if(search.exhausted() || dist(expected,pos(subject))>.08f) {
                    finish(now,"native perch changed during validation");return;
                }
                if(!search.found() || !loaded(rest) || !loaded(seek)) return;
                branch=lastPerch=search.result();
                expected=perchPoint();
                if(!play(rest,now)) {finish(now,"watch pose unavailable");return;}
                adopting=false;staying=true;
                landedAt=lastGrip=now;lastEstimated=false;
                beginWatch(now);return;
            }
            if(perchOnly) {
                if(!loaded(seek) || !loaded(rest)) return;
                begin=expected=pos(subject);
                location.base.x=begin.x;location.base.y=begin.y;
                float z{};
                if(LowFlight::level(begin,z)) location.base.z=z;
                launch={location.point(0,0,1.35f),location.dir};
                if(!play(seek,now)) {finish(now,"perch flight unavailable");return;}
                beginSearch(false,now);
                flight.takeoff(subject,begin,now,whistle);
                return;
            }
            if(branchTest) {
                branch.dir=toward(branch.base,p,branch.dir);
                expected=perchPoint();
                ENTITY::SET_ENTITY_COORDS_NO_OFFSET(subject,expected,true,true,false,0.f);
                invoke<void>(Ent::SET_ENTITY_VELOCITY,subject,V{});
                invoke<void>(Ent::SET_ENTITY_HEADING,subject,yaw(branch.dir));
                if(!loaded(rest) || !loaded(seek) || !loaded(eat)) return;
                opening=true;
                lastGrip=now;
                if(!play(rest,now)) {finish(now,"starting perch unavailable");return;}
                feedback="已到起飞点";
                return;
            }
            if(!debug && !fishingHours()) {finish(now,"dusk before launch");return;}
            if(!loaded(hunt)) return;
            begin=pos(subject);
            if(!site(begin,forward(subject),false,location)) {finish(now,"left open water");return;}
            if(!play(hunt,now)) finish(now,"play request failed");
            return;
        }
        const bool diving=current.dict==hunt.dict;
        if(branchTest && (lastGrip || current.dict==carry.dict))
            branch.dir=toward(branch.base,p,branch.dir);
        if(lastGrip) {
            grip(now);
            ENTITY::SET_ENTITY_COORDS_NO_OFFSET(subject,expected,true,true,false,0.f);
        }
        if(lastGrip && current.dict==eat.dict) {
            // The script owns the foothold and meal clock. A native idle clip
            // ending early must never drop the bird or replay a strike.
            if(playing()) mode=Mode::Playing;
            else if(mode==Mode::Playing || now-started>500) {
                status("restoring native perch during feeding");
                if(!play(eat,now)) started=now;
            }
            phase=mealTiming.clipTime(now-feedStart)/float(MealTiming::playMs);
            postCatch(now);
            return;
        }
        if(staying) {
            if(automatic && watchWater(now,p)) return;
            if(lastGrip && !fish.valid() && now-landedAt>=800 &&
               (!automatic || (!watch.roost && now-watch.since+2100<watch.wait)))
                whistle.start(subject,expected,now,Voice::Sing,flight.owns(subject));
            expected=perchPoint();
            if(automatic && !watch.roost) {
                const U elapsed=now-watch.since;
                const float clock=float(elapsed%watch.glance);
                const float glance=ease(clock/260.f)*ease((1270.f-clock)/310.f);
                const float focus=ease((float(elapsed)-float(watch.wait)+950.f)/720.f);
                Feeding pose{};
                pose.tilt=-.10f*glance-.14f*focus;
                ENTITY::SET_ENTITY_ROTATION(subject,feedPose(pose),2,false);
            } else if(automatic) ENTITY::SET_ENTITY_ROTATION(subject,{0,0,yaw(branch.dir)},2,false);
            else invoke<void>(Ent::SET_ENTITY_HEADING,subject,yaw(branch.dir));
            ENTITY::SET_ENTITY_COORDS_NO_OFFSET(subject,expected,true,true,false,0.f);
            // Renew a finite rest so unloading the ASI cannot leave an endless task.
            const bool activeRest=playing();
            if(activeRest) mode=Mode::Playing;
            if(now-started>=activeClip.ms-60 || (mode==Mode::Playing && !activeRest) ||
               (mode==Mode::Starting && now-started>1250)) {
                if(!play(rest,now)) {transition(Mode::Starting,now);status("retrying native perch");}
            }
            return;
        }
        if(mode==Mode::Starting) {
            if(now-started>1250) {finish(now,"clip did not start");return;}
            if(!playing()) {
                if(switching && !fallback && now-switchAt>220) {
                    fallback=true;
                    if(!setWings(current,0,now)) finish(now,"flap unavailable");
                }
                return;
            }
            switching=false;
            if(diving) {
                if(!debug && !fishingHours()) {finish(now,"dusk before dive");return;}
                begin=pos(subject);
                if(!fromBranch() && !site(begin,forward(subject),false,location)) {finish(now,"lost water at launch");return;}
                expected=begin;
                ++launches;
                restoreCollision=ENTITY::GET_ENTITY_COLLISION_DISABLED(subject);
                if(restoreCollision) ENTITY::SET_ENTITY_COLLISION(subject,true,true,false);
                if(whistle.caller==subject) whistle.stop();
                pending.request(location.point(path[0].fx,path[0].fy,path[0].fz),now);
                const auto& tail=path[std::size(path)-1];
                launch={location.point(tail.x,tail.y,tail.z),location.dir};
                if(!fromBranch()) beginSearch(false,now);
                status(debug?"debug clip started: native sparrow flight":"ambient clip started: native sparrow flight");
            } else if(current.dict==carry.dict && !withPrey) {
                flight.takeoff(subject,expected,now,whistle);
            }
            transition(Mode::Playing,now);
        }
        const U elapsed=now-started;
        if(elapsed>current.ms+500 || dist(pos(subject),expected)>1.8f) {finish(now,"playback diverged");return;}
        if(playback(current).dict==seek.dict) {
            // A fresh task can take a frame to replace the previous one.
            // Switching poses never rewinds the dive, prey or route clock.
            if(playing()) switching=false;
            else if(!switching || now-switchAt>220) {
                if(!switching || fallback) {finish(now,"flight interrupted");return;}
                fallback=true;
            }
            if((fallback || !switching) && !clips::same(activeClip,wingPose(current,elapsed).m) &&
               !setWings(current,elapsed,now)) {
                fallback=true;
                if(!setWings(current,elapsed,now)) {finish(now,"wing transition failed");return;}
            }
            const U clock=elapsed+(diving && watch.direct?plungeAt:0);
            phase=std::clamp(clock/float(current.ms),phase,1.f);
        } else if(!playing()) {
            if(phase<.92f || elapsed+100<current.ms) {finish(now,"clip interrupted");return;}
            phase=1.f;
        } else {
            float clock=elapsed/float(current.ms);
            float actual=invoke<float>(Ent::GET_ENTITY_ANIM_CURRENT_TIME,subject,activeClip.dict,activeClip.clip);
            float f=std::isfinite(actual) && actual>0 && actual<=1 && std::abs(actual-clock)<.15f?actual:clock;
            phase=std::clamp(f,phase,1.f);
            if(phase>=.998f) phase=1.f;
        }
        if(!diving) {postCatch(now);return;}
        if(elapsed<2100 && !search.found()) routeTick();
        unsigned i=unsigned(std::round(phase*(std::size(path)-1)));
        const auto &sample=path[i];
        auto at=location.point(sample.x,sample.y,sample.z);
        float gain=ease(phase*hunt.ms/420.f);
        expected={begin.x+(at.x-begin.x)*gain,begin.y+(at.y-begin.y)*gain,begin.z+(at.z-begin.z)*gain};
        if(!valid(expected)) {finish(now,"invalid target");return;}
        if(!wet && sample.z<.25f && ENTITY::IS_ENTITY_IN_WATER(subject)) {
            wet=true;
            status("water contact confirmed by engine");
        }
        ENTITY::SET_ENTITY_COORDS_NO_OFFSET(subject,expected,true,true,false,0.f);
        // Pitch the whole bird. Never mix raptor joints into a sparrow skeleton.
        const float ms=phase*hunt.ms;
        pitch=-.48f*ease(ms/280.f)*(1-ease((ms-1610.f)/240.f))
              -.99f*ease((ms-1040.f)/438.f)*(1-ease((ms-1540.f)/160.f))
              +.24f*ease((ms-1650.f)/185.f)*(1-ease((ms-1840.f)/460.f));
        ENTITY::SET_ENTITY_ROTATION(subject,{pitch,0,yaw(location.dir)},2,false);
        if(debug && probes<3 && ms>=(probes==0?400.f:probes==1?1500.f:1950.f)) probeFlight(++probes);
        // Supply the true velocity at the waterline for native physics.
        // No particle emitters or water-grid edits.
        if(sample.z<.30f && i>0 && i+1<std::size(path)) {
            const auto& a=path[i-1];
            const auto& b=path[i+1];
            constexpr float hz=(std::size(path)-1)*500.f/hunt.ms;
            const V velocity=Site{{},location.dir}.point((b.x-a.x)*hz,(b.y-a.y)*hz,(b.z-a.z)*hz);
            invoke<void>(Ent::SET_ENTITY_VELOCITY,subject,velocity);
        }
        if(holding()) {
            // Only the local grip grows. The fish's swim path and water
            // surface stay in world metres until contact.
            Sample local=sample;
            local.fx-=sample.x;local.fy-=sample.y;local.fz-=sample.z;
            const float grip=ease((float(i)-float(GRAB)+6.f)/6.f);
            const V target=poseFish(now,{at,location.dir},local,1.f,grip);
            if(i>=GRAB && !caught && dist(pos(fish),target)<.015f*preyScale) {
                caught=true;caughtAt=now;lastCatch=preyScale>1?"Caught 10x":"Caught 1x";
                V tip;
                status(bill(tip)?"fish reached measured bill":"fish reached estimated grip");
            }
        }
        if(phase>=1.f) {
            if(!wet) status("dive ended without engine water contact");
            advance(now);
        }
    }
};

#include "kingfisher/FlightSheen.h"
#ifdef GBW_TEQUILA_NATIVE
#include "tequila/Plumage.h"
#include "BirdCallEvents.h"
#else
#include "Plumage.h"
#endif
#include "DebugMenu.h"
#include "FieldCheck.h"
#include "HotReload.h"
#include "ReloadResources.h"

static void run() {
    if(!discovery.connect()) {
        discovery.stopped=true;
        status("game UI text API unavailable; skipping discovery name");
    }
    status("Blackbird song / Bo Shunqi / xeno-canto.org/1180530 / 0-4.9 s mono excerpt / CC BY-NC-SA 4.0 https://creativecommons.org/licenses/by-nc-sa/4.0/");
    status("Blackbird songs / Bo Shunqi / xeno-canto.org/1172794 (42.26-44.76), /1174967 (7.9-11.5), /1104727 (36.77-42.07) / mono, fades / CC BY-NC-SA 4.0");
    status("Blackbird alarm / Bo Shunqi / xeno-canto.org/1136970 / 95.1-96.8, 60.18-61.58, 77.6-78.7 s mono excerpts / CC BY-NC-SA 4.0 https://creativecommons.org/licenses/by-nc-sa/4.0/");
    status("Nightjar: Tiantian Zhao, xeno-canto.org/815589, 1.75-6.85 s, filtered, CC BY-NC-SA 4.0 https://creativecommons.org/licenses/by-nc-sa/4.0/");
    status("Call: Marie-Lan Taÿ Pamart, xeno-canto.org/476785, excerpt 4.06-6.10s, filtered, CC BY-SA 4.0 https://creativecommons.org/licenses/by-sa/4.0/");
    status("Sing: Jairam Vijayan, xeno-canto.org/758306, excerpt 8.43-9.32s, filtered, CC BY-SA 4.0 https://creativecommons.org/licenses/by-sa/4.0/");
#ifdef GBW_TEQUILA_NATIVE
    status("Animation previews enabled. Ctrl+Shift+J status");
#else
    status("ambient hunting enabled; Ctrl+Shift+K test near water, Ctrl+Shift+J status");
#endif
    for(U i=1;i<speciesCount;++i) {
        auto& d=additionalNames[i-1];
        d.index=i;d.stopped=discovery.stopped;d.ui=discovery.ui;
    }
    scriptResources=std::make_unique<ScriptResources>();
    auto& c=scriptResources->c;
#ifdef GBW_TEQUILA_NATIVE
    bool established=false;
#else
    FieldCheck check;check.configure();
#endif
    auto& map=scriptResources->map;
    if(!reload::handoff(*scriptResources,false,invoke<U>(N::MISC::GET_GAME_TIMER)))
        status("GBW ignored an incompatible previous cleanup receipt");
    HotReload update;
    status("native perch spawn ready: 7946 shoreline / 2698 elevated / default 3x");
    for(;;) {
        const U now=invoke<U>(N::MISC::GET_GAME_TIMER);
        const U language=refreshLanguage(now);
        discovery.tick(now,language);
        for(auto& d:additionalNames) d.tick(now,language);
        Entity player=PLAYER::PLAYER_PED_ID();
        bool ready=invoke<bool>(N::CAMERA::IS_SCREEN_FADED_IN) && exists(player)
                && !invoke<bool>(N::ANIMSCENE::_IS_CUTSCENE_PLAYING);
        plumage.tick(now,game::host,ready);
#ifdef GBW_TEQUILA_NATIVE
        auto cmd=observation(commands.exchange(0));
#else
        auto cmd=commands.exchange(0);
        const U clicks=spawnClicks.exchange(0),perched=perchClicks.exchange(0);
#endif
        if((cmd&ReloadBirds) || update.phase!=HotReload::Running) {
            if(update.tick(c,map,now,ready,(cmd&ReloadBirds)!=0,HotReload::resolve())) {
                menu::poll(c,true);scriptWait(0);continue;
            }
            cmd&=~U(ReloadBirds);
        }
#ifdef GBW_TEQUILA_NATIVE
        if(ready) {
            acceptWild=plumage.ecology(now);
            if(acceptWild) {
                heronPools.update(now);
                established=established || heronPools.verified==std::size(HeronPools::targets);
            }
            else if(heronPools.verified) heronPools.restore();
        }
        // Existing residents keep their motion and can retire normally while
        // new ambient requests are blocked. Loss of the file provider is not
        // a player fade, and must not abort a fish or a perch in progress.
        c.tick(now,player,ready && (acceptWild || established),cmd);
        if(ready && !acceptWild) c.feedback=plumage.waitReason();
        birdCallEvents.tick(c,now,game::host);
#else
        if(ready) heronPools.update(now);
        cmd=check.tick(c,now,ready,cmd);
        c.tick(now,player,ready,cmd,clicks,perched);
#endif
        // Fading into the pause map should not remove the markers it displays.
        map.update(now,ready || (map.mode && exists(player)),player);
#ifdef GBW_TEQUILA_NATIVE
        const bool lit=ready && (acceptWild || established) && sheen::update(c);
        menu::poll(c,cmd!=0);
#else
        const bool lit=ready && sheen::update(c);
        menu::poll(c,cmd!=0 || clicks!=0 || perched!=0);
#endif
        scriptWait((!c.cleanup.busy || c.cleanup.blocked) && !previewEntity.valid() && !c.needsFlockFrames() && !lit && !c.flight.restRequested && c.mode==Mode::Idle && c.jobs.empty() && !c.locator.tracking?(c.whistle.caller.valid()?40:100):0);
    }
}
}
#ifndef KF_TEST
#include "version.inc"
VISE_PLUGIN_ENTRY(const vise_host_api_v1 *host, vise_plugin_info_v1 *info) {
    const auto result=game::start(host,info,"Grand Bird Watch",projectVersion,{game::script<kf::run>},nullptr,false);
    if(result!=VISE_OK) return result;
    // The pinned task helper expects the title span even for an extended host PE.
    vise_menu::scarlett::set_host_target_image(game::image.base_address,game::titleBytes,game::image.coff_timestamp);
    birdTls::runtime={};
    const bool mapped=birdTls::init();
    char line[96];
    std::snprintf(line,sizeof line,"%s spawn TLS slot %d (%s) pid=%lu",projectVersion,kf::activeSlot(game::image.base_address),
                  mapped?"Vodka":game::image.image_size==game::lmb091Bytes?"LMB native":game::image.image_size==game::tequilaPCBytes?"Tequila PC":"default",
                  static_cast<unsigned long>(GetCurrentProcessId()));
    kf::status(line);
    kf::BirdDefinition::connect();
#ifdef GBW_TEQUILA_NATIVE
    kf::acceptWild=game::image.image_size!=game::tequilaPCBytes;
#endif
    kf::plumage.connect(host);
    vise_handle_t handle{};
    if(host->register_hud && game::available("overlay_draw") &&
       host->register_hud(host->ctx,kf::drawLocator,nullptr,&handle)==VISE_OK)
        kf::status("locator HUD ready");
    else kf::status("locator HUD unavailable; check menu for direction");
    if(!host->register_key || !game::available("keyboard") ||
       host->register_key(host->ctx,kf::key,nullptr,&handle)!=VISE_OK)
        kf::status("keyboard unavailable; ambient hunting remains active");
    return result;
}
VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1*) {
#ifdef GBW_TEQUILA_NATIVE
    kf::birdCallEvents.shutdown(game::host);
#endif
    kf::reload::shutdown();
    kf::heronPools.restore();
    kf::BirdDefinition::disconnect();
    kf::debugScale.shutdown();
    kf::publish({});
    kf::menu::shutdown();
    for(auto& d:kf::additionalNames) d.clear();
    kf::discovery.clear();
    kf::audio.close();
    kf::nightAudio.close();
    kf::blackbirdAudio.close();
}
#endif
