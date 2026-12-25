// Sorted by X. Generated locally from Animal_*_perched records in the game.
namespace shore {
struct Point {
    V at; U kind; bool high;
    U waterCount{};
    V water[8]{};
};
static constexpr Point atlas[]={
#include "perches.inc"
};
static_assert(std::size(atlas)==7946);
static std::span<const Point> sites{atlas};
struct Choice {const Point* point;float d;};
static std::vector<Choice> nearby(V center,float reach,bool highOnly=false) {
    std::vector<Choice> result;
    const auto first=std::lower_bound(sites.begin(),sites.end(),center.x-reach,
        [](const Point& p,float x){return p.at.x<x;});
    for(auto it=first;it!=sites.end() && it->at.x<=center.x+reach;++it) {
        if(highOnly && !it->high) continue;
        const float d=std::hypot(it->at.x-center.x,it->at.y-center.y);
        if(d<=reach) result.push_back({&*it,d});
    }
    std::stable_sort(result.begin(),result.end(),[](Choice a,Choice b){return a.d<b.d;});
    return result;
}
static bool dry(V at) {
    float z=NAN;
    V probe=at;probe.z+=2.f;
    return !invoke<bool>(N::WATER::GET_WATER_HEIGHT,probe,&z) || !std::isfinite(z) || at.z>=z+.02f;
}
}
