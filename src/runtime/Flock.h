// Members of Controller. Keep wetland hunting, prey and sheen confined to kingfishers.
// All entity work runs on the script thread, including delayed task cancellation.
#include "Worm.h"
#include "BirdTransit.h"
using Role=wildSites::Role;
struct Resident {
    Entity e;
    U kind, born;
    bool wild, anchored;
    V at;
    float yaw;
    Motion motion{};
    U since{};
    bool started{};
    Role role{},target{};
    V destination{};
    float endYaw{},turn{},turnFrom{};
    U turnAt{},turnLength{},lastMove{},moveAfter{},lastFeed{},lastVoice{},lastStep{};
    bool walked{},retreat{},alert{},sang{},period{};
    BirdTransit flight{};
    NightjarOutfit outfit{};
    WalkSurface route{};
    TakeOrder<std::size(walkTakes)> walks{};
#ifdef GBW_TEQUILA_NATIVE
    uint64_t arrived{};
#endif
    void release() {
        if(motion.dict) {
            motionStatus("Habitat released",kind,motion);
            invoke<void>(Stream::REMOVE_ANIM_DICT,motion.dict);
        }
        motion={};started=false;
    }
};
std::list<Resident> flock;
U selected{},generation[speciesCount]{},scanTime{},lastDraw[speciesCount]{};
std::minstd_rand dice{U(GetTickCount64())|1u};
TakeOrder<std::size(songClips)> songs{};
TakeOrder<std::size(alarmTakes)> alarms{};
char census[speciesCount][64]{};

void rememberBird(Entity e,const SpawnJob& job,U now) {
    const U k=job.kind;
    flock.push_back({e,k,now,job.wild,job.anchored,job.point,job.heading});
    auto& b=flock.back();
#ifdef GBW_TEQUILA_NATIVE
    b.arrived=++arrivalSerial;
#endif
    b.period=nightTime(invoke<U>(N::CLOCK::GET_CLOCK_HOURS));
    b.role=job.role;b.lastMove=b.lastFeed=b.lastVoice=now;
    b.moveAfter=k==1?45000+dice()%55001:k==2?18000+dice()%35001:10500+dice()%12001;
    // A manual sighting is marked only on a Find Bird request.
    invoke<void>(N::FLOCK::_ALLOW_ANIMAL_WILD_BEHAVIOUR,e,true);
    char line[160];
    std::snprintf(line,sizeof line,"%s / %s / %.2f %.2f %.2f",species[k].name,
        job.wild?"wild":job.anchored?"habitat test":"camera test",job.point.x,job.point.y,job.point.z);
    status(line);
}
#include "BlackbirdSound.h"
struct NightSound {
    Entity source{};
    V at{};
    bool playing{},test{},scheduled{};
    U since{},base{},delay{},count{},repeats{};
    bool twilight{};
    void stop() {
#ifndef KF_TEST
        if(playing) nightAudio.stop();
#endif
        playing=false;source={};test=false;
    }
    static CallMix mix(V at) {
        return mixNightjar(at,invoke<V>(N::CAMERA::GET_GAMEPLAY_CAM_COORD),
                           invoke<V>(N::CAMERA::GET_GAMEPLAY_CAM_ROT,2).z);
    }
    void start(Entity e,V point,U now,bool preview=false) {
        if(!Whistle::audible()) return;
        if(preview) stop();
        if(playing) return;
        const auto level=mix(point);
        if(level.left+level.right<=0) return;
#ifndef KF_TEST
        if(!nightAudio.play(level,Voice::Nightjar)) {status("Nightjar sound unavailable");return;}
#endif
        source=e;at=point;playing=true;test=preview;since=now;++count;
        status(preview?"Nightjar preview":e.valid()?"Nightjar roost call":"Nightjar distant call");
    }
} song;

bool nightTime(U hour) const {return hour<24 && (hour>=18 || hour<6);}
// Nightjars leave the roost at dusk but only call from 22:00 until 06:00.
static bool nightjarCallTime(U hour) {return hour<6 || (hour>=22 && hour<24);}
void armSong(U now,U delay) {
    song.base=now;song.delay=delay;song.scheduled=true;
}
void updateNightSound(U now,bool active) {
    const bool demo=preview.kind==3 && preview.clip.dict==nightCall.dict && preview.state==Preview::Playing;
    if(demo && preview.since!=lastDemo) {
        lastDemo=preview.since;
        song.start(previewEntity,preview.at,now,true);
    }
    if(!song.playing) return;
    bool keep=active && now-song.since<nightCall.ms && Whistle::audible();
    if(song.test) keep=keep && demo;
    else {
        keep=keep && nightjarCallTime(invoke<U>(N::CLOCK::GET_CLOCK_HOURS));
        if(song.source.valid()) {
            keep=keep && std::any_of(flock.begin(),flock.end(),[&](const Resident& b) {
                return b.e==song.source && b.anchored && b.started && b.motion.dict==nightCall.dict;
            });
        } else keep=keep && wildEnabled.load();
    }
    if(!keep) {song.stop();return;}
    const auto level=NightSound::mix(song.at);
    if(level.left+level.right<=0) {song.stop();return;}
#ifndef KF_TEST
    if(!nightAudio.move(level)) {song.stop();nightAudio.close();}
#endif
}
U lastDemo{};
static bool peak(U hour) {return hour==5 || hour==18 || hour==19;}
void nextCall(U now,U hour) {
    if(song.repeats) {--song.repeats;armSong(now,7200+dice()%3801);}
    else {
        song.repeats=peak(hour)?dice()%3:0;
        armSong(now,peak(hour)?26000+dice()%33001:70000+dice()%90001);
    }
}
static U odds(U k,U hour) {
    const bool day=hour>=6 && hour<18;
    if(k==1) return day?15:hour<2 || hour>=18?47:33;
    if(k==2) return !day?9:hour<=8 || hour>=16?58:39;
    return day?16:peak(hour)?57:29;
}
static void interrupt(Resident& b) {
    if(b.started && ENTITY::IS_ENTITY_PLAYING_ANIM(b.e,b.motion.dict,b.motion.clip,1))
        invoke<void>(N::TASK::STOP_ANIM_TASK,b.e,b.motion.dict,b.motion.clip,.08f);
    b.release();b.turnLength=0;
}
static V feet(U k,V at,V dir) {
    const float s=species[k].scale;
    return Site{at,dir}.point(0,.0057f*s,(k==1?.0628f:.0538f)*s);
}
bool safeSite(Role role,V& at,Entity self={}) const {
    if(!valid(at)) return false;
    if(role==Role::Shallows) {
        float z=NAN;
        if(!invoke<bool>(N::WATER::GET_WATER_HEIGHT,V{at.x,at.y,at.z+2},&z) ||
           !std::isfinite(z) || std::abs(z-at.z)>.25f) return false;
        at.z=z;
    } else {
        // Terrestrial scenarios may sit slightly above or below the streamed
        // collision mesh. Never project a tree perch down to the ground.
        if(role==Role::Ground || role==Role::Hawking) {
            alignas(16) V normal{};float z=NAN;
            if(invoke<bool>(N::MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD,
                            V{at.x,at.y,at.z+1.9f},&z,&normal)) {
                if(!std::isfinite(z) || std::abs(z-at.z)>1.8f) return false;
                at.z=z;
            }
        }
        if(!shore::dry(at)) return false;
    }
    return !taken(at,self);
}
bool travel(Resident& b,Role role,U now,bool hunt) {
    b.lastMove=now;
    b.moveAfter=6000+dice()%9001;
    V target{},dir{};
    // Never swap coordinates on a change of hour. A failed search leaves
    // the bird in place, without enabling actions from the missing habitat.
    const bool loop=hunt && b.role==role && dice()%100<65;
    bool found=false;
    for(int n=0;n<4 && !loop && !found;++n) {
        if(!wildSites::relocate(b.kind,role,b.at,dice(),b.kind==1?5.f:2.f,
                                 hunt?22.f:b.kind==2?32.f:50.f,target,dir)) break;
        if(!safeSite(role,target,b.e)) continue;
        target=feet(b.kind,target,dir);
        found=true;
    }
    if(!found && !hunt) {
        if(b.kind==3 && role==Role::Roost) return travel(b,Role::Ground,now,false);
        return false;
    }
    b.destination=found?target:b.at;b.target=found?role:b.role;
    b.endYaw=found?std::atan2(-dir.x,dir.y):b.yaw;
    if(!b.flight.begin(b.e,b.kind,b.at,b.destination,b.yaw,b.endYaw,now,dice(),hunt)) return false;
    b.walked=false;b.sang=false;
    return true;
}
void fly(Resident& b,U now,U hour) {
    if(b.flight.tick(b.e,now)) return;
    b.lastMove=now;
    if(b.flight.released) {b.anchored=false;return;}
    if(!b.flight.landed) return;
    b.at=b.destination;b.yaw=b.endYaw;b.role=b.target;
    b.moveAfter=b.kind==1?45000+dice()%65001:
        b.kind==2?(b.role==Role::Ground?29000+dice()%49001:9000+dice()%23001):
        peak(hour)?7500+dice()%15001:22000+dice()%45001;
}
void turnTo(Resident& b,float yaw,U now) {
    const float delta=std::remainder(yaw-b.yaw,6.28318531f);
    if(std::abs(delta)<.04f) return;
    b.turnFrom=b.yaw;b.turn=delta;b.turnAt=now;
    b.turnLength=140+U(std::abs(delta)*(b.kind==1?900:230));
}
bool route(Resident& b,float yaw,const WalkTake& take) {
    if(!b.route.probe(b.at,yaw,take)) return false;
    for(U i=1;i<=WalkSurface::segments;++i) {
        const V p=WalkSurface::point(b.at,yaw,b.route.length()*i/WalkSurface::segments,b.route.rise[i]);
        if(!shore::dry(p) || taken(p,b.e)) return false;
    }
    return true;
}
Motion forage(Resident& b,U now,V player) {
    const bool away=b.retreat;
    b.retreat=false;
    if(!away && b.walked) {
        b.walked=false;
        if(now-b.lastFeed>11500 && dice()%100<32 && !wormJob.waiting && !worm.valid()) {
            b.lastFeed=now;return wormPull;
        }
        if(dice()%100<43) return rest;
    }
    // Turn while stationary. Only plant the feet on a continuous dry route.
    const auto dir=toward(player,b.at,{0,1,0});
    const float yaw=away?std::atan2(-dir.x,dir.y):b.yaw;
    const auto& take=walkTakes[b.walks.draw(dice)];
    for(int i=0;i<5;++i) {
        const float a=yaw+(i || (!away && b.lastStep)?
            std::uniform_real_distribution<float>(-1.f,1.f)(dice)*(away?.65f:i?2.5f:.72f):0.f);
        if(!route(b,a,take)) continue;
        turnTo(b,a,now);return take.clip;
    }
    return rest;
}
Motion choose(Resident& b,U now,U hour,V player,bool call) {
    const bool night=nightTime(hour),move=now-b.lastMove>=b.moveAfter;
    const Role routine=wildSites::routine(b.kind,hour);
    if(b.kind==1) {
        if(b.role!=routine) {
            if(move && travel(b,routine,now,false)) return {};
        } else if(night && b.role==Role::Shallows) {
            if(move && dice()%100<19 && travel(b,Role::Shallows,now,false)) return {};
            V water=b.at;water.z-=.0628f*species[1].scale;
            if(now-b.lastFeed>=30000 && dice()%100<16 && safeSite(Role::Shallows,water,b.e)) {
                b.lastFeed=now;return species[1].display;
            }
        }
        if(dice()%100<(night?22u:8u)) turnTo(b,b.yaw+(dice()%2?1:-1)*.19f,now);
        return heronIdle;
    }
    if(b.kind==2) {
        const bool prime=hour==6 || hour==7 || hour==16 || hour==17;
        if(night) {
            if(b.role!=Role::Roost && move && travel(b,Role::Roost,now,false)) return {};
            return rest;
        }
        if(b.role==Role::Roost) {
            if(move && (b.sang || !prime) && travel(b,Role::Ground,now,false)) return {};
            if(!thrush.playing && now-b.lastVoice>=(b.sang?18500u:3000u) && dice()%100<(prime?81u:22u)) {
                b.sang=true;b.lastVoice=now;return songClips[songs.draw(dice)];
            }
            return rest;
        }
        if(!b.retreat && move) {
            if(dice()%100<(prime?65u:18u) && travel(b,Role::Roost,now,false)) return {};
            b.lastMove=now;b.moveAfter=17000+dice()%27001;
        }
        return forage(b,now,player);
    }
    if(!night) {
        if(b.role==Role::Hawking && move && travel(b,Role::Roost,now,false)) return {};
        return daySleep;
    }
    if(call) return nightCall;
    if(move && travel(b,Role::Hawking,now,true)) return {};
    if(dice()%100<12 && now-b.lastVoice>=20000) {
        b.lastVoice=now;return species[3].display;
    }
    return rest;
}
void poseResident(Resident& b,U now,U hour,V player,bool& due) {
    if(!b.anchored) return;
    // A clock jump can leave a call playing or waiting on its animation dictionary.
    if(b.kind==3 && b.motion.dict==nightCall.dict && !nightjarCallTime(hour)) interrupt(b);
    if(hour>=24) return;
    if(b.flight.active) {fly(b,now,hour);return;}
    const bool sleep=b.kind==3 && !nightTime(hour);
    const bool call=b.kind==3 && nightjarCallTime(hour) && due && b.motion.dict!=nightCall.dict;
    // Stop the feeding loop at night. A pull or a strike already in progress
    // can finish.
    if(b.motion.dict && ((b.kind==3 && ((sleep!=(b.motion.dict==daySleep.dict)) || call)) ||
       (b.kind==2 && nightTime(hour) && songIndex(b.motion)!=~0u)))
        interrupt(b);
    if(!b.motion.dict) {
        b.motion=choose(b,now,hour,player,call);
        // A resting forager is still on soil. Only a roost grips a branch.
        if(b.kind==2 && b.role==Role::Ground && clips::same(b.motion,rest))
            b.motion=clips::Idle[0];
        if(!b.motion.dict) return;
        if(b.motion.dict==nightCall.dict) {b.lastVoice=now;nextCall(now,hour);due=false;}
        b.since=now;
        invoke<void>(Stream::REQUEST_ANIM_DICT,b.motion.dict);
    }
    if(b.turnLength) {
        const float t=std::min(1.f,float(now-b.turnAt)/b.turnLength);
        b.yaw=b.turnFrom+b.turn*ease(t);
        invoke<void>(Ent::SET_ENTITY_HEADING,b.e,b.yaw);
        if(t<1) return;
        b.turnLength=0;
    }
    if(!b.started) {
        if(now-b.since>6000) {b.release();b.anchored=false;status("habitat animation timeout");return;}
        if(!clips::ready(b.motion) || !invoke<bool>(N::PED::IS_PED_READY_TO_RENDER,b.e)) return;
        b.started=sleep?clips::start(b.e,{b.motion,1.f,true},-1):
                        clips::start(b.e,{b.motion},int(b.motion.ms));
        if(!b.started) return;
        motionStatus("Habitat started",b.kind,b.motion);
        b.since=now;
    }
    if(!sleep && now-b.since>=b.motion.ms) {
        if(b.kind==2 && walkTake(b.motion)) {
            b.at=b.route.at(b.at,b.yaw,b.motion.ms);b.walked=true;b.lastStep=now;
            ENTITY::SET_ENTITY_COORDS_NO_OFFSET(b.e,b.at,true,true,false,0.f);
        }
        b.release();return;
    }
    if(b.kind==2 && songIndex(b.motion)!=~0u && !thrush.playing && now-b.since<250 &&
       ENTITY::IS_ENTITY_PLAYING_ANIM(b.e,b.motion.dict,b.motion.clip,1))
        thrush.start(b.e,b.at,now,Voice::Blackbird,songIndex(b.motion));
    if(b.motion.dict==nightCall.dict && !song.playing && now-b.since<250 &&
       ENTITY::IS_ENTITY_PLAYING_ANIM(b.e,b.motion.dict,b.motion.clip,1))
        song.start(b.e,b.at,now);
    if(now-b.since>300 && !ENTITY::IS_ENTITY_PLAYING_ANIM(b.e,b.motion.dict,b.motion.clip,1)) {
        b.release();b.anchored=false;return;
    }
    const V position=b.kind==2 && walkTake(b.motion)?b.route.at(b.at,b.yaw,clipMillis(b.e,b.motion,now-b.since)):b.at;
    ENTITY::SET_ENTITY_COORDS_NO_OFFSET(b.e,position,true,true,false,0.f);
    invoke<void>(Ent::SET_ENTITY_VELOCITY,b.e,V{});
    invoke<void>(Ent::SET_ENTITY_HEADING,b.e,b.yaw);
}
#include "ResidentSpawn.h"
