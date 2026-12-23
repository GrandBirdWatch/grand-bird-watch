// Compiled locally from the installed game's dictionary index.
namespace clips {
struct Group {const char* name;const Motion* items;U count;};
#include "sparrow.inc"
struct Pose {
    Motion m;
    float rate=1.f;
    bool loop=false;
    float start=0.f;
};
static bool same(Motion a,Motion b) {return a.dict==b.dict && a.clip==b.clip;}
static bool ready(Motion m) {return invoke<bool>(Stream::HAS_ANIM_DICT_LOADED,m.dict);}
static bool start(Entity e,Pose pose,int duration,bool hold=false) {
    vise_menu::anims::AnimPlaybackOptions opts{};
    opts.loop=pose.loop;
    opts.hold_last_frame=hold;
    opts.blend_in=hold?.015f:.055f;
    opts.blend_out=.045f;
    auto p=vise_menu::anims::build_scripted_anim_params(pose.m.dict,pose.m.clip,opts);
    p.playback_rate=pose.rate;
    p.start_phase=pose.start;
    p.duration_ms=duration;
    game::Call call;call.push(e);call.push(&p);
    return call.submit(N::TASK::PLAY_ENTITY_SCRIPTED_ANIM);
}
// Keep route time independent of the stock clips. Short wing cycles repeat,
// while the launch and braking sections play once and crossfade into the next.
static Pose flight(Motion route,U ms,bool leaving,float rise) {
    if(route.dict==hunt.dict) {
        if(ms<1030) return {Flutter[0],4,true};
        if(ms<1580) return {Flap[2],4,true};
        if(ms<1920) return {Accelerate[1],4,true};
        return {Flap[1],4,true};
    }
    const bool inbound=route.dict==carry.dict;
    if(inbound && ms+500>=route.ms) return {Landing[0],2,false,1.f-1000.f/Landing[0].ms};
    if(leaving && ms<420) return {Takeoff[rise>.65f],2};
    if(ms<(leaving?730u:290u)) return {Accelerate[rise>.65f],4,true};
    if(route.ms>2400 && ms>=route.ms/2 && ms<route.ms/2+260) return {Bound[0],2};
    return {Flap[0],4,true};
}
static Motion idle(U& cursor) {
    const Motion m=Perch[cursor++%4];
    return ready(m)?m:Perch[0];
}
}
constexpr Motion seek=clips::Flap[0],rest=clips::Perch[0];
// One request per dictionary. Debug-only animations stream on demand.
constexpr Motion motions[]{seek,rest,clips::Takeoff[0],clips::Accelerate[0],clips::Bound[0],
                           clips::Flutter[0],clips::Landing[0],clips::Perch[1]};
constexpr Motion playback(Motion m) {
    return m.dict==eat.dict ? rest : m.dict==hunt.dict || m.dict==carry.dict ? seek : m;
}
constexpr U flightLimit=6600+hunt.ms+6200+1500;
