// Offline test. Pass -I with the directory containing generated wild_sites.inc.
#undef NDEBUG
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <iterator>
#include <random>
#include <span>

namespace kf {
using U=uint32_t;
struct V {float x,y,z;};
static bool valid(V p) {
    return std::abs(p.x)<32768 && std::abs(p.y)<32768 && std::abs(p.z)<2700;
}
#include "WildSites.h"

static void run() {
    V out{},dir{};
    using namespace wildSites;
    assert(locations(1,Role::Shallows).data()==heronFishing);
    assert(locations(2,Role::Ground).data()==blackbirdFeeding);
    assert(locations(3,Role::Roost).data()!=nightjarResting);
    assert(locations(1,Role::Ground).empty() && locations(2,Role::Shallows).empty());
    assert(locations(0,Role::Hawking).empty() && locations(4,Role::Roost).empty());
    for(U species=1;species<=3;++species) {
        for(Role role:{Role::Shallows,Role::Ground,Role::Roost,Role::Hawking}) {
            auto atlas=locations(species,role);
            const bool supported=role==Role::Roost || (role==Role::Shallows && species==1) ||
                (role==Role::Ground && species!=1) || (role==Role::Hawking && species==3);
            assert(atlas.empty()!=supported);
            if(!supported) continue;
            assert(std::is_sorted(atlas.begin(),atlas.end(),[](auto a,auto b){return a.at.x<b.at.x;}));
            for(auto p:atlas) {
                assert(valid(p.at) && std::abs(p.heading)<=3.142f);
                assert(p.at.x>=-10240 && p.at.x<=3080 && p.at.y>=-8720 && p.at.y<=10240);
            }
            V player=atlas[atlas.size()/2].at;
            player.x-=32.f;
            assert(locate(species,role,player,467,Search::Debug,out,dir));
            assert(std::hypot(player.x-out.x,player.y-out.y)<=38.f);
            assert(dir.x*(player.x-out.x)+dir.y*(player.y-out.y)>0.f);
            assert(!relocate(species,role,player,467,22,12,out,dir));
            assert(!relocate(species,role,player,467,-2,20,out,dir));
            assert(!relocate(species,role,player,467,2,NAN,out,dir));
            bool moved=false;
            for(auto p:atlas) {
                if(!relocate(species,role,p.at,467,3,75,out,dir)) continue;
                assert(std::hypot(out.x-p.at.x,out.y-p.at.y)>=3);
                assert(std::hypot(out.x-p.at.x,out.y-p.at.y,out.z-p.at.z)<=75);
                assert(std::abs(out.z-p.at.z)<=16);
                moved=true;
                break;
            }
            assert(moved);
        }
        for(U hour=0;hour<24;++hour) {
            const bool day=hour>=6 && hour<18;
            const Role role=species==1 ? (day?Role::Roost:Role::Shallows) :
                species==2 ? (hour>=8 && hour<16?Role::Ground:Role::Roost) :
                (day?Role::Roost:Role::Hawking);
            assert(routine(species,hour)==role);
            auto atlas=locations(species,role);
            V player=atlas[atlas.size()/2].at;
            player.x-=32.f;
            assert(wildSite(species,hour,player,467,out,dir));
            assert(std::hypot(out.x-player.x,out.y-player.y,out.z-player.z)<=90.f);
            assert(std::hypot(out.x-player.x,out.y-player.y)>=15.f);
            assert(std::abs(std::hypot(dir.x,dir.y)-1)<1.e-5f);
            V again{},forward{};
            assert(locate(species,role,player,467,Search::Wild,again,forward));
            assert(out.x==again.x && out.y==again.y && out.z==again.z);
        }
        V player=locations(species,routine(species,species==1?20:12)).front().at;
        player.x-=32.f;
        assert(!wildSite(species,24,player,467,out,dir));
        assert(debugSite(species,player,467,out,dir));
        assert(std::abs(std::hypot(dir.x,dir.y)-1)<1.e-5f);
        assert(std::hypot(player.x-out.x,player.y-out.y)<=38.f);
        assert(dir.x*(player.x-out.x)+dir.y*(player.y-out.y)>0.f);
        assert(!debugSite(species,{NAN,1,0},1,out,dir));
    }
    assert(!wildSite(0,0,{},1,out,dir) && !debugSite(4,{},1,out,dir));
    assert(!wildSite(1,20,{32000,0,10},1,out,dir));
    // Exercise actual commutes in both directions with the resident flight
    // limits. Individual isolated sites may legitimately have no neighbour.
    auto commute=[&](U species,Role source,Role target) {
        const float inner=species==1?5.f:2.f, outer=species==2?32.f:50.f;
        for(auto p:locations(species,source)) {
            if(!relocate(species,target,p.at,92,inner,outer,out,dir)) continue;
            assert(std::hypot(out.x-p.at.x,out.y-p.at.y)>=inner);
            assert(std::hypot(out.x-p.at.x,out.y-p.at.y,out.z-p.at.z)<=outer);
            assert(std::abs(std::hypot(dir.x,dir.y)-1)<1.e-5f);
            assert(relocate(species,source,out,184,inner,outer,out,dir));
            return true;
        }
        return false;
    };
    assert(commute(1,Role::Roost,Role::Shallows));
    assert(commute(2,Role::Roost,Role::Ground));
    assert(commute(3,Role::Roost,Role::Hawking));
    assert(commute(3,Role::Ground,Role::Hawking));
    const wildSites::Point sample[]={
        {{-121,0,0},0},{{-98,0,0},0},{{-12,0,0},0},{{2,0,0},0},
        {{30,0,45},0},{{90,0,0},0},{{91,0,0},0}};
    using wildSites::Search;
    assert(wildSites::choose(sample,{},1,Search::Wild,out,dir));
    assert(out.x==90 && dir.y==1);
    assert(wildSites::choose(sample,{},1,Search::Debug,out,dir));
    assert(out.x==-12 && dir.x==1);

    // Both edges are inclusive. Height must not change the acoustic range.
    for(const auto& p : {V{-231,0,0}, V{-230,0,40}, V{0,95,60}, V{0,-94,40}, V{200,200,0}}) {
        const wildSites::Point single[]={{p,0}};
        const auto distance=std::hypot(p.x,p.y);
        assert(wildSites::choose(single,{},1,Search::DistantCall,out,dir)==
               (distance>=95 && distance<=230));
    }
    V listener=wildSites::nightjarHawking[0].at;
    listener.y-=150;
    for(U seed=1;seed<=32;++seed) {
        assert(distantNightjar(listener,seed,out,dir));
        const float distance=std::hypot(out.x-listener.x,out.y-listener.y);
        assert(distance>=95 && distance<=230 && std::abs(std::hypot(dir.x,dir.y)-1)<1.e-5f);
        V again{},forward{};
        assert(distantNightjar(listener,seed,again,forward));
        assert(out.x==again.x && out.y==again.y && out.z==again.z);
    }
    assert(!distantNightjar({0,NAN,0},1,out,dir));
    assert(!distantNightjar({32000,0,10},1,out,dir));
}
}

int main() { kf::run(); }
