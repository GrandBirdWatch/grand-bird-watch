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
static std::atomic<U> mapMode{},nextPage{};
static char mapInfo[80]="Off";
static void VISE_CALL mapChanged(void*,int32_t index) {
    if(U(index)<=2) mapMode.store(U(index));
}
static void VISE_CALL next(void*) {nextPage.fetch_add(1);}
struct Map {
    U last{},mode{},page{};
    V center{};
    std::vector<Choice> choices;
    static constexpr size_t limit=24;
    void update(U now,bool active,Entity player) {
        const U selected=active?mapMode.load():0;
        const U advance=nextPage.exchange(0);
        if(mode==selected && (!selected || (now-last<1000 && !advance))) return;
        if(!game::host->emit_event) return;
        const V at=selected?pos(player):V{};
        if(!valid(at)) return;
        const bool reset=selected!=mode || dist(at,center)>50.f;
        if(reset) {page=0;center=at;}
        // Browse the same shoreline atlas as the birds, even from inland.
        // Freeze the order while paging, refresh the nearest page as we move.
        if(!selected) choices.clear();
        else if(reset || (!page && !advance && dist(at,center)>3.f)) {
            center=at;
            choices=nearby(at,INFINITY,selected==1);
        }
        last=now;mode=selected;
        page=choices.empty()?0:(page+advance)%((choices.size()+limit-1)/limit);
        const size_t first=page*limit;
        std::string json="[";
        for(size_t i=first;i<std::min(choices.size(),first+limit);++i) {
            const auto* pt=choices[i].point;
            char row[144];
            std::snprintf(row,sizeof row,"%s[%zu,%.3f,%.3f,%.3f,%d]",i==first?"":",",
                          size_t(pt-sites.data()),pt->at.x,pt->at.y,pt->at.z,int(pt->high));
            json+=row;
        }
        json+="]";
        const auto result=game::host->emit_event(game::host->ctx,game::view("kingfisher:perches"),game::view(json.c_str()),0);
        if(result!=VISE_OK) std::strcpy(mapInfo,"Map event unavailable");
        else if(!selected) std::strcpy(mapInfo,"Off");
        else if(choices.empty()) std::strcpy(mapInfo,"No indexed perches");
        else {
            const auto& point=choices[first].point->at;
            std::snprintf(mapInfo,sizeof mapInfo,"%zu-%zu / %zu | First %.0f m",
                first+1,std::min(first+limit,choices.size()),choices.size(),std::hypot(at.x-point.x,at.y-point.y));
            if(reset || advance) {
                char msg[160];
                std::snprintf(msg,sizeof msg,"perch map %s | first xyz=%.1f,%.1f,%.1f",mapInfo,point.x,point.y,point.z);
                status(msg);
            }
        }
    }
};
}
