// One index feeds both the complete HUD atlas and the small page of native
// waypoint pins. No game natives, menu calls or mutable game state on Present.
namespace shore {
static std::atomic<U> mapMode{},mapView{},nextPage{};
static std::atomic<bool> elevated{};
static void VISE_CALL heightChanged(void*,int32_t on) {elevated.store(on!=0);}
static char mapInfo[96]="Off";
static void VISE_CALL mapChanged(void*,int32_t on) {mapMode.store(on!=0);}
static void VISE_CALL zoomChanged(void*,int32_t view) {if(U(view)<4) mapView.store(view);}
static void VISE_CALL next(void*) {nextPage.fetch_add(1);}
struct Terrain {
    static constexpr int width=666,height=948;
    static constexpr uint8_t land[]={
#include "spawn_terrain.inc"
    };
    static_assert(sizeof land*8==width*height);
    static bool dryCell(float x,float y) {
        int i=int(std::floor((x+10240)/20)),j=int(std::floor((10240-y)/20));
        if(i<0 || i>=width || j<0 || j>=height) return false;
        int p=j*width+i;
        return (land[p/8] & (128>>(p%8)))!=0;
    }
};
struct SitePin {V at; U key; bool green;};
struct Frame {
    U kind{},zoom{},total{},shown{},revision{};
    bool waypoint{};
    V focus{},player{},anchor{};
    float scale{}; // metres per canvas pixel
    float x(V p) const {return (p.x-anchor.x)/scale+Terrain::width*.5f;}
    float y(V p) const {return (anchor.y-p.y)/scale+Terrain::height*.5f;}
};
static SRWLOCK atlasLock=SRWLOCK_INIT;
static Frame atlasFrame;
static std::vector<uint8_t> pixels;
// VISE drains all outstanding HUD callbacks before plugin shutdown. A
// forced reload can occur while the map is open, without a final HUD draw.
static U liveCanvas{},uploadedRevision{};
static std::atomic<U> retiredCanvas{};

struct Map {
    U last{},mode{},kind{},page{},revision{};
    V center{};
    bool waypoint{},highOnly{};
    Frame frame{};
    std::vector<SitePin> choices;
    static constexpr size_t limit=24;
    static void hide() {
        AcquireSRWLockExclusive(&atlasLock);
        atlasFrame={};
        std::vector<uint8_t>().swap(pixels);
        ReleaseSRWLockExclusive(&atlasLock);
    }
    void collect(U k) {
        choices.clear();
        if(!k) {
            for(const auto& s:sites) if(!highOnly || s.high)
                choices.push_back({s.at,U(&s-sites.data()+1),s.high});
        } else {
            using R=wildSites::Role;
            const R active=k==1?R::Shallows:k==2?R::Ground:R::Hawking;
            for(const auto role:{active,R::Roost})
                for(const auto& s:wildSites::locations(k,role))
                    choices.push_back({s.at,0,role==R::Roost});
            if(k==3) for(const auto& s:wildSites::locations(k,R::Ground)) choices.push_back({s.at,0,true});
            // A surveyed perch can serve both roles. Count one physical site.
            std::sort(choices.begin(),choices.end(),[](const SitePin& a,const SitePin& b) {
                if(a.at.x!=b.at.x) return a.at.x<b.at.x;
                if(a.at.y!=b.at.y) return a.at.y<b.at.y;
                if(a.at.z!=b.at.z) return a.at.z<b.at.z;
                return a.green<b.green;
            });
            choices.erase(std::unique(choices.begin(),choices.end(),[](const SitePin& a,const SitePin& b){
                return a.at.x==b.at.x && a.at.y==b.at.y && a.at.z==b.at.z;
            }),choices.end());
            for(U i=0;i<choices.size();++i) choices[i].key=k*100000+i+1;
        }
    }
    void paint(U zoom,V focus,V at,bool rebuild) {
        constexpr int w=Terrain::width,h=Terrain::height;
        bool redraw=rebuild || !frame.total || frame.zoom!=zoom ||
            (zoom && zoom<3 && std::hypot(frame.anchor.x-focus.x,frame.anchor.y-focus.y)>frame.scale*48);
        frame.kind=kind;frame.zoom=zoom;frame.total=U(choices.size());
        frame.player=at;frame.focus=focus;frame.waypoint=waypoint;
        if(zoom==3) {if(redraw) hide();return;}
        std::vector<uint8_t> image;
        if(redraw) {
            frame.scale=!zoom?20.f:zoom==1?2000.f/w:500.f/w;
            frame.anchor=!zoom?V{-3580,760,0}:focus;
            frame.shown=0;frame.revision=++revision;
            image.resize(w*h*4);
            auto write=[&](int i,int j,uint8_t r,uint8_t g,uint8_t b) {
                auto p=&image[4*(i+w*j)];p[0]=r;p[1]=g;p[2]=b;p[3]=255;
            };
            for(int j=0;j<h;++j) for(int i=0;i<w;++i) {
                float x=frame.anchor.x+(i+.5f-w*.5f)*frame.scale;
                float y=frame.anchor.y-(j+.5f-h*.5f)*frame.scale;
                if(Terrain::dryCell(x,y)) write(i,j,49,79,76);
                else write(i,j,14,38,57);
            }
            const int r=zoom?5:2;
            for(const auto& p:choices) {
                const int x=int(std::floor(frame.x(p.at))),y=int(std::floor(frame.y(p.at)));
                if(x<0 || y<0 || x>=w || y>=h) continue;
                ++frame.shown;
                for(int j=std::max(0,y-r);j<=std::min(y+r,h-1);++j)
                    for(int i=std::max(0,x-r);i<=std::min(x+r,w-1);++i)
                        if((i-x)*(i-x)+(j-y)*(j-y)<=r*r)
                            write(i,j,p.green?104:255,p.green?243:199,p.green?158:70);
            }
        }
        AcquireSRWLockExclusive(&atlasLock);
        if(redraw) pixels.swap(image);
        atlasFrame=frame;
        ReleaseSRWLockExclusive(&atlasLock);
    }
    void update(U now,bool active,Entity player) {
        const U on=active?mapMode.load():0,k=selectedSpecies.load(),zoom=mapView.load();
        const U advance=nextPage.exchange(0);
        const bool high=k==0 && elevated.load();
        if(mode==on && (!on || (kind==k && high==highOnly && frame.zoom==zoom && now-last<800 && !advance))) return;
        const V at=on?pos(player):V{};
        if(on && !valid(at)) return;
        bool wp=on && invoke<bool>(N::MAP::IS_WAYPOINT_ACTIVE);
        V focus=wp?invoke<V>(N::MAP::_GET_WAYPOINT_COORDS):at;
        if(!valid(focus)) {wp=false;focus=at;}
        const bool rebuild=mode!=on || k!=kind || high!=highOnly;
        highOnly=high;
        float moved=std::hypot(focus.x-center.x,focus.y-center.y);
        const bool reset=rebuild || wp!=waypoint || moved>50.f || (wp && moved>1.f);
        if(reset) page=0;
        if(!on) {std::vector<SitePin>().swap(choices);hide();frame={};}
        else {
            if(rebuild) collect(k);
            if(reset || (!page && !advance && moved>5.f)) {
                center=focus;
                auto distance=[&](V v){float dx=v.x-focus.x,dy=v.y-focus.y;return dx*dx+dy*dy;};
                std::sort(choices.begin(),choices.end(),[&](const SitePin& a,const SitePin& b){
                    float x=distance(a.at),y=distance(b.at);
                    return x!=y?x<y:a.key<b.key;
                });
            }
        }
        last=now;mode=on;kind=k;waypoint=wp;
        if(on) paint(zoom,focus,at,reset && (rebuild || zoom!=0));
        page=choices.empty()?0:(page+advance)%((choices.size()+limit-1)/limit);
        const size_t first=page*limit,end=std::min(choices.size(),first+limit);
        std::string json="[";
        for(size_t i=first;i<end;++i) {
            const auto& p=choices[i];
            char row[144];
            std::snprintf(row,sizeof row,"%s[%u,%.3f,%.3f,%.3f,%d]",i==first?"":",",
                          p.key,p.at.x,p.at.y,p.at.z,int(p.green));
            json+=row;
        }
        json+="]";
        if(!on) std::strcpy(mapInfo,"Off");
        else if(choices.empty()) std::strcpy(mapInfo,"No indexed sites");
        else std::snprintf(mapInfo,sizeof mapInfo,"%s | %zu-%zu / %zu | %.0f m",
            wp?"Waypoint":"Player",first+1,end,choices.size(),
            std::hypot(choices[first].at.x-focus.x,choices[first].at.y-focus.y));
        if((!game::host->emit_event ||
            game::host->emit_event(game::host->ctx,game::view("kingfisher:perches"),game::view(json.c_str()),0)!=VISE_OK) && on)
            std::strcpy(mapInfo,"Native pins unavailable");
    }
};
}

static void drawSpawnMap(const vise_draw_api_v1* d) {
    using namespace shore;
    if(d->size<offsetof(vise_draw_api_v1,destroy_canvas)+sizeof(d->destroy_canvas) ||
       !d->create_canvas || !d->update_canvas || !d->draw_canvas || !d->destroy_canvas) return;
    U& canvas=liveCanvas;
    U& uploaded=uploadedRevision;
    static ULONGLONG retry{};
    auto ctx=d->ctx;
    if(const U old=retiredCanvas.exchange(0);old && old!=canvas) d->destroy_canvas(ctx,old);
    if(!canvas && GetTickCount64()<retry) return;
    constexpr int w=Terrain::width,h=Terrain::height;
    AcquireSRWLockShared(&atlasLock);
    const Frame f=atlasFrame;
    const bool show=mapMode.load() && f.total && f.kind==selectedSpecies.load() && !pixels.empty();
    if(show && (!canvas || f.revision!=uploaded)) {
        if(!canvas) canvas=d->create_canvas(ctx,w,h);
        if(canvas && d->update_canvas(ctx,canvas,pixels.data(),pixels.size(),4*w)==1) uploaded=f.revision;
    }
    ReleaseSRWLockShared(&atlasLock);
    if(!show || !canvas || f.revision!=uploaded) {
        if(canvas) {d->destroy_canvas(ctx,canvas);canvas=uploaded=0;}
        if(show) retry=GetTickCount64()+2000;
        return;
    }
    const float view=d->viewport_height;
    const float scale=std::clamp(view/1100.f,.8f,2.f);
    const float s=std::min(view*.68f/h,d->viewport_width*.4f/w);
    const float x=d->viewport_width-w*s-36*scale,y=view*.14f;
    if(s<=0) return;
    d->draw_rect(ctx,x-10*scale,y-39*scale,w*s+20*scale,h*s+103*scale,.025f,.065f,.087f,.97f,9*scale);
    if(d->draw_canvas(ctx,canvas,x,y,w*s,h*s,1,1,1,1)!=1) {
        d->destroy_canvas(ctx,canvas);canvas=uploaded=0;retry=GetTickCount64()+2000;return;
    }
    auto label=[&](float u,float v,const char* text,float r,float g,float b) {
        d->draw_text(ctx,u,v,game::view(text),scale,r,g,b,1,VISE_TEXT_ALIGN_LEFT);
    };
    const U l=gbwstd::current.load();
    char title[96];
    std::snprintf(title,sizeof title,"%s    %u / %u",gbwmenu::species[f.kind][l],f.shown,f.total);
    label(x,y-29*scale,title,1,1,1);
    label(x+w*s-21*scale,y+6*scale,"N",1,1,1);
    auto cross=[&](V p,float r,float g,float b) {
        float i=f.x(p),j=f.y(p);
        if(i<0 || j<0 || i>=w || j>=h) return;
        float cx=x+i*s,cy=y+j*s,a=9*scale;
        for(float line:{5.f,2.5f}) {
            float f=line==5?0.f:1.f;
            d->draw_line(ctx,cx-a,cy,cx+a,cy,f*r,f*g,f*b,1,line*scale);
            d->draw_line(ctx,cx,cy-a,cx,cy+a,f*r,f*g,f*b,1,line*scale);
        }
    };
    cross(f.player,1,1,1);
    if(f.waypoint) cross(f.focus,1,.34f,.67f);
    const float bottom=y+h*s;
    const char* active[]={gbwstd::shore[l],gbwstd::shallows[l],gbwstd::ground[l],gbwstd::edge[l]};
    label(x,bottom+7*scale,active[f.kind],1,.78f,.28f);
    label(x+w*s*.52f,bottom+7*scale,f.kind?gbwstd::roost[l]:gbwstd::elevated[l],.4f,.95f,.62f);
    label(x,bottom+32*scale,f.zoom==0?"13.32 km":f.zoom==1?"2 km":"500 m",.79f,.85f,.89f);
    std::snprintf(title,sizeof title,"+ %s",gbwmenu::player[l]);
    label(x+w*s*.28f,bottom+32*scale,title,1,1,1);
    if(f.waypoint) {
        std::snprintf(title,sizeof title,"+ %s",gbwmenu::waypoint[l]);
        label(x+w*s*.60f,bottom+32*scale,title,1,.4f,.69f);
    }
}
