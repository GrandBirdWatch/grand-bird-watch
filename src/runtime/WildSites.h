#pragma once
// Included in kf. Return the native point of contact, not a scaled ped origin.
// The caller owns occupancy checks, foot offsets and the asynchronous spawn.
namespace wildSites {
struct Point {V at; float heading;};
#include "wild_sites.inc"
static_assert(std::size(heronFishing)==1651 && std::size(blackbirdFeeding)==13670 &&
              std::size(nightjarResting)==8275);

static std::span<const Point> sites(U species) {
    switch(species) {
    case 1: return heronFishing;
    case 2: return blackbirdFeeding;
    case 3: return nightjarResting;
    default: return {};
    }
}

enum class Search { Wild, Debug, DistantCall };
enum class Role { Shallows, Ground, Roost, Hawking };

static std::span<const Point> locations(U kind,Role role) {
    switch(kind) {
    case 1:
        if(role==Role::Shallows) return heronFishing;
        if(role==Role::Roost) return heronRoost;
        break;
    case 2:
        if(role==Role::Ground) return blackbirdFeeding;
        if(role==Role::Roost) return blackbirdRoost;
        break;
    case 3:
        if(role==Role::Ground) return nightjarGround;
        if(role==Role::Roost) return nightjarRoost;
        if(role==Role::Hawking) return nightjarHawking;
        break;
    }
    return {};
}

static Role routine(U kind,U hour) {
    const bool day=hour>=6 && hour<18;
    switch(kind) {
    case 1: return day?Role::Roost:Role::Shallows;
    case 2: return hour>=8 && hour<16?Role::Ground:Role::Roost;
    case 3: return day?Role::Roost:Role::Hawking;
    default: return Role::Roost;
    }
}

static bool within(std::span<const Point> points,V player,U seed,Search mode,
                   float inner,float outer,V& out,V& dir) {
    if(points.empty() || !valid(player) || !std::isfinite(outer) ||
       !(inner>=0.f && inner<=outer)) return false;
    const bool debug=mode==Search::Debug, distant=mode==Search::DistantCall;
    // Each array is sorted by X. Bound the strip before computing distances.
    auto it=std::lower_bound(points.begin(),points.end(),player.x-outer,
        [](const Point& p,float x){return p.at.x<x;});
    std::minstd_rand rng(seed);
    const Point* selected=nullptr;
    U seen=0;
    float best=INFINITY;
    for(;it!=points.end() && it->at.x<=player.x+outer;++it) {
        const V p=it->at;
        const float dx=p.x-player.x, dy=p.y-player.y, dz=p.z-player.z;
        const float flat=dx*dx+dy*dy;
        // A distant call uses horizontal range only. A physical spawn also
        // needs to be within reach vertically and in three dimensions.
        if(flat==0 || flat<inner*inner || flat>outer*outer) continue;
        if(!distant && (flat+dz*dz>outer*outer || std::abs(dz)>(debug?24.f:16.f))) continue;
        if(debug) {
            // Vary repeated tests without choosing a distant, hard-to-see bird.
            const float score=std::sqrt(flat+dz*dz)+std::uniform_real_distribution<float>(0,6)(rng);
            if(score<best) {best=score;selected=&*it;}
        } else if(std::uniform_int_distribution<U>(0,seen++)(rng)==0) {
            // Reservoir sampling gives each eligible point the same probability.
            selected=&*it;
        }
    }
    if(!selected) return false;
    out=selected->at;
    if(debug) {
        const float dx=player.x-out.x,dy=player.y-out.y;
        const float d=std::hypot(dx,dy);
        dir={dx/d,dy/d,0};
    } else {
        dir={-std::sin(selected->heading),std::cos(selected->heading),0};
    }
    return true;
}

static bool choose(std::span<const Point> points,V player,U seed,Search mode,V& out,V& dir) {
    const bool debug=mode==Search::Debug, distant=mode==Search::DistantCall;
    const float inner=distant?95.f:debug?3.f:15.f, outer=distant?230.f:debug?120.f:90.f;
    return within(points,player,seed,mode,inner,outer,out,dir);
}

static bool locate(U kind,Role role,V player,U seed,Search mode,V& out,V& dir) {
    return choose(locations(kind,role),player,seed,mode,out,dir);
}

static bool relocate(U kind,Role role,V from,U seed,float inner,float outer,V& out,V& dir) {
    return within(locations(kind,role),from,seed,Search::Wild,inner,outer,out,dir);
}
}

static bool wildSite(U species,U hour,V player,U seed,V& out,V& dir) {
    if(hour>=24) return false;
    const auto role=wildSites::routine(species,hour);
    if(wildSites::locate(species,role,player,seed,wildSites::Search::Wild,out,dir)) return true;
    return species==3 && role==wildSites::Role::Roost &&
        wildSites::locate(species,wildSites::Role::Ground,player,seed,wildSites::Search::Wild,out,dir);
}

static bool debugSite(U species,V player,U seed,V& out,V& dir) {
    const auto role=wildSites::routine(species,species==1?20:12);
    return wildSites::locate(species,role,player,seed,wildSites::Search::Debug,out,dir);
}

// The caller checks night hours and whether a live nightjar can provide the call.
static bool distantNightjar(V player,U seed,V& out,V& dir) {
    return wildSites::locate(3,wildSites::Role::Hawking,player,seed,wildSites::Search::DistantCall,out,dir);
}
