#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#undef NDEBUG
#include "../../common/Native.h"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <initializer_list>

// Standalone SDK marshalling test. No generated animation/audio files required.
namespace kf {
namespace N=vise::natives;
using V=Vector3;
using U=uint32_t;
using game::invoke;
static bool valid(V p) {
    return std::abs(p.x)<32768 && std::abs(p.y)<32768 && std::abs(p.z)<2700;
}
static float dist(V a,V b) {return std::hypot(a.x-b.x,a.y-b.y,a.z-b.z);}
struct Site {
    V base{},dir{};
    V point(float x,float y,float z) const {
        return {base.x+x*dir.y+y*dir.x,base.y-x*dir.x+y*dir.y,base.z+z};
    }
};
#include "Perch.h"

constexpr Site origin{{50,70,10},{0,1,0}};
struct World {
    struct Request {V a,b;unsigned polls;U mask;float radius;};
    Request requests[1024]{};
    unsigned sent{},polled{},pending{};
    float angle{},width=.07f,normalZ=1,dy=4,height=.8f;
    Entity self{};
    bool bank{},leaves{},trunkOnly{},quay{},trunkAtHead{},refuseRetry{};
    bool trunk{},cameraWall{},waterWall{};
    float treeX{},treeY{},treeRadius=.12f;
    U material=0x8BC38D47u;
    bool blocked{},moving{},invalid{},roof{},refuse{},badPoint{};
} world;

static vise_status_t VISE_CALL mock(void*,uint64_t hash,vise_native_ctx_v1* ctx) {
    auto arg=ctx->args;
    auto put=[&](auto v) {
        std::memcpy(ctx->returns,&v,sizeof v);
        ctx->return_count=(sizeof(v)+7)/8;
    };
    if(hash==N::CAMERA::GET_FINAL_RENDERED_CAM_COORD) put(origin.point(0,-3,2));
    else if(hash==N::CAMERA::GET_FINAL_RENDERED_CAM_ROT) put(V{.78539816f,0,0});
    else if(hash==N::CAMERA::GET_FINAL_RENDERED_CAM_FOV) put(60.f);
    else if(hash==N::GRAPHICS::GET_SCREEN_COORD_FROM_WORLD_COORD) {
        *reinterpret_cast<float*>(arg[2])=.5f;
        *reinterpret_cast<float*>(arg[3])=.5f;
        put(true);
    } else if(hash==N::SHAPETEST::START_SHAPE_TEST_LOS_PROBE || hash==N::SHAPETEST::START_SHAPE_TEST_SWEPT_SPHERE) {
        const unsigned i=hash==N::SHAPETEST::START_SHAPE_TEST_SWEPT_SPHERE?5:4;
        assert(ctx->arg_count==i+4 && (arg[i]==511 || arg[i]==255));
        ++world.sent;
        assert(world.sent<1024);
        auto& req=world.requests[world.sent];
        req.mask=U(arg[i]);
        req.polls=0;req.radius=0;
        if(i==5) {
            std::memcpy(&req.radius,arg+4,sizeof(float));
            assert(req.radius>=.04f && req.radius<.15f);
        }
        std::memcpy(&req.a,arg,16);std::memcpy(&req.b,arg+2,16);
        assert(arg[i+1]==world.self.a && arg[i+2]==world.self.b && arg[i+3]==7);
        put(world.refuse || (world.refuseRetry && req.mask==255)?0u:world.sent);
    } else if(hash==N::SHAPETEST::GET_SHAPE_TEST_RESULT_INCLUDING_MATERIAL) {
        assert(ctx->arg_count==6 && arg[0]>0 && arg[0]<=world.sent);
        for(unsigned i=1;i<6;++i) assert(arg[i] && arg[i]%16==0);
        auto& req=world.requests[arg[0]];
        ++world.polled;
        if(req.polls++<world.pending) {put(1u);return VISE_OK;}
        V a=req.a,b=req.b;
        const float dx=a.x-origin.base.x,dy=a.y-origin.base.y-world.dy;
        float z=origin.base.z+world.height;
        bool vertical=a.x==b.x && a.y==b.y;
        float offset=dx*std::sin(world.angle)+dy*std::cos(world.angle);
        bool hit=!world.trunkOnly && vertical && a.z>z && b.z<z && std::abs(offset)<=world.width;
        if(world.height==9 && arg[0]==1) hit=true;
        if(!vertical && world.blocked) hit=true;
        if(world.cameraWall && dist(a,origin.point(0,-3,2))<.001f) hit=true;
        if(world.waterWall && dist(a,origin.base)<.001f && b.y<origin.base.y) hit=true;
        if(vertical && world.roof && a.z<b.z) hit=true;
        *reinterpret_cast<int*>(arg[1])=hit;
        *reinterpret_cast<V*>(arg[2])={a.x,a.y,world.badPoint?NAN:z};
        if(world.height==9 && arg[0]==1) *reinterpret_cast<V*>(arg[2])=origin.point(0,4,9);
        *reinterpret_cast<V*>(arg[3])={0,0,world.normalZ};
        if(world.trunkAtHead && !vertical && a.z==b.z && dist(a,b)<.5f && a.z>z+.1f)
            *reinterpret_cast<int*>(arg[1])=1;
        if(world.bank && a.z==b.z && dist(a,b)>1 && b.y>=origin.base.y+world.dy-.18f && std::abs(b.x-a.x)<.1f) {
            assert(a.x==origin.base.x && a.y==origin.base.y);
            *reinterpret_cast<int*>(arg[1])=1;
            *reinterpret_cast<V*>(arg[2])=origin.point(0,world.dy-.18f,a.z-origin.base.z);
            *reinterpret_cast<V*>(arg[3])={0,-1,0};
        }
        *reinterpret_cast<U*>(arg[4])=world.material;
        if(world.trunk && req.radius>0) {
            // Nearest point on this swept segment to a vertical cylinder.
            const V trunk=origin.point(world.treeX,world.treeY,0);
            float x=b.x-a.x,y=b.y-a.y;
            const float t=vertical?0:std::fmax(0.f,std::fmin(1.f,((trunk.x-a.x)*x+(trunk.y-a.y)*y)/(x*x+y*y)));
            const V p{a.x+x*t,a.y+y*t,a.z+t*(b.z-a.z)};
            if(std::hypot(p.x-trunk.x,p.y-trunk.y)<world.treeRadius+req.radius) {
                *reinterpret_cast<int*>(arg[1])=1;
                *reinterpret_cast<V*>(arg[2])=p;
            }
        }
        if(world.quay && a.y<origin.base.y+3 && b.y>=origin.base.y+3) {
            const float t=(origin.base.y+3-a.y)/(b.y-a.y);
            if(a.z+t*(b.z-a.z)<=origin.base.z-.393f+2.5f) {
                *reinterpret_cast<int*>(arg[1])=1;
                *reinterpret_cast<U*>(arg[4])=0xea6f5eadu;
            }
        }
        if(world.leaves && req.mask==511 && (!vertical || a.z<b.z || a.z-b.z>1)) {
            *reinterpret_cast<int*>(arg[1])=1;
            *reinterpret_cast<V*>(arg[2])={a.x+.1f*(b.x-a.x),a.y+.1f*(b.y-a.y),a.z+.1f*(b.z-a.z)};
            *reinterpret_cast<U*>(arg[4])=0xF6EF3AFAu;
        }
        *reinterpret_cast<Entity*>(arg[5])=world.moving?Entity{1,2}:Entity{};
        put(world.invalid?0u:2u);
    } else if(hash==N::ENTITY::IS_ENTITY_AN_OBJECT) put(true);
    else if(hash==N::ENTITY::GET_ENTITY_SPEED) put(1.f);
    else assert(false);
    return VISE_OK;
}
static bool shore(V p,float& z) {
    z=origin.base.z-.393f+(p.y>=origin.base.y+3?2.5f:0.f);
    return true;
}
static bool run(PerchSearch& search,bool wide=false,Site previous={}) {
    search.begin(origin,wide,world.self,.393f,world.quay?shore:nullptr);
    if(previous.dir.y) search.prefer(previous,false);
    assert(!search.found());
    for(unsigned i=0;i<42;++i) {
        auto n=world.sent, p=world.polled;
        search.step();
        assert(world.sent-n<=8 && world.polled-p<=8);
        if(i>=40) assert(n==world.sent && p==world.polled);
    }
    return search.found();
}
}
int main() {
    using namespace kf;
    vise_host_api_v1 api{};api.invoke_native=mock;game::host=&api;
    PerchSearch s;
    // Third-person camera looking up at a branch behind the player's shoulder.
    world.height=9;
    s.begin(origin);
    s.inView(origin.point(0,5,0),origin.point(0,-2,0));
    for(unsigned i=0;i<65 && !s.found();++i) s.step();
    auto center=world.requests[1];
    assert(dist(center.a,origin.point(0,-3,2))<.001f);
    assert(std::abs(center.b.z-center.a.z-(center.b.y-center.a.y))<.001f);
    assert(s.found() && dist(s.result().base,origin.point(0,4,9))<.001f && s.result().dir.y>.999f);
    puts("PASS rendered camera origin, upward pitch, visible high branch behind player, facing player");
    for(bool obstruction:{false,true}) {
        world=World{};world.cameraWall=true;world.waterWall=obstruction;
        s.indexed(origin,{origin.point(0,4,.8f),origin.dir},{});
        s.inView(origin.point(0,5,0),origin.point(0,-2,0));
        for(unsigned i=0;i<65 && !s.found() && !s.exhausted();++i) s.step();
        for(unsigned i=1;i<=world.sent;++i)
            assert(dist(world.requests[i].a,origin.point(0,-3,2))>.001f);
        assert(s.found()==!obstruction && s.stats.waterBlocked==unsigned(obstruction));
    }
    puts("PASS Test Fishing ignores camera obstruction but rejects a blocked water lane");
    world=World{};
    world.pending=2;
    assert(run(s) && dist(s.result().base,origin.point(0,4,.8f))<.001f);
    assert(s.result().dir.y>.999f && s.result().dir.z==0.f);
    world=World{};world.trunk=world.leaves=true;world.treeX=.19f;world.treeY=2;
    assert(run(s) && s.detour() && s.stats.blocked && s.stats.leaves);
    assert(dist(s.route(0).base,origin.base)<.001f && dist(s.route(1).base,s.result().base)<.001f);
    for(unsigned i=0;i<=100;++i) {
        const V p=s.route(i*.01f).base;
        assert(std::hypot(p.x-origin.base.x-world.treeX,p.y-origin.base.y-world.treeY)>.23f);
    }
    world=World{};world.trunk=true;world.treeY=5;
    assert(run(s) && !s.detour() && s.result().dir.y>.99f && s.departure().y<-.99f);
    puts("PASS swept wing clearance behind leaves, curved approach, reverse departure");
    world=World{};world.angle=1.57079633f;world.width=.025f;
    assert(run(s) && std::abs(s.result().dir.x)>.999f);
    world=World{};world.dy=-3.f;world.width=.125f;world.material=0xAB899303u;
    assert(run(s) && s.result().dir.y<0 && dist(origin.base,s.result().base)<=11);
    world=World{};world.height=3;assert(!run(s));
    world=World{};world.dy=24.8f;world.bank=true;world.width=.05f;world.self={3,13};
    assert(!run(s));world.sent=0;
    assert(run(s,true) && s.result().base.y>origin.base.y+24);
    world=World{};world.dy=25.3f;world.bank=true;assert(!run(s,true));
    world=World{};world.bank=true;world.dy=5.18f;world.self={3,13};world.width=.03f;
    assert(run(s) && s.stats.trees==1 && s.stats.supports==1 && s.stats.blocked==0);
    assert(dist(s.result().base,origin.point(0,5.18f,.8f))<.001f);
    Site moving=s.result();
    world.height+=.09f;world.dy+=.065f;
    for(int i=0;i<24;++i) s.follow(moving,.016f);
    assert(dist(moving.base,origin.point(0,world.dy,world.height))<.002f);
    assert(s.contactHeight.samples>=10 && s.contactHeight.high==s.contactHeight.low);
    world.height+=.01f;
    for(int i=0;i<11;++i) s.follow(moving,.016f);
    assert(std::abs(s.contactHeight.high-s.contactHeight.low-.01f)<.00001f);
    world.height-=.01f;
    for(int i=0;i<11;++i) s.follow(moving,.016f);
    world.height-=.40f; // unrelated wood below must not drop the bird
    for(int i=0;i<18;++i) s.follow(moving,.016f);
    assert(std::abs(moving.base.z-(origin.base.z+.89f))<.002f);
    assert(!s.lostSupport());
    for(int i=0;i<28;++i) s.follow(moving,.05f);
    assert(s.lostSupport());
    puts("PASS following lateral and vertical branch sway, holding through lost contact");
    world=World{};assert(run(s));
    moving=s.result();
    world.width=.003f;world.angle=1.57079633f;
    world.height+=.11f;
    for(int i=0;i<50;++i) s.follow(moving,.04f);
    assert(s.lostSupport() && s.contactHeight.samples==0 && dist(moving.base,s.result().base)<.001f);
    puts("PASS isolated wood below center cannot hold two unsupported feet");
    puts("PASS bird-centered trunk fan, 24.8 m landing, 25.3 m exclusion and close branch targeting");
    world=World{};world.quay=world.bank=true;world.dy=8.18f;world.height=3.7f;
    assert(run(s) && s.stats.bank>2.49f && s.stats.trees && !s.stats.blocked);
    const Site high=s.result();
    assert(dist(high.base,origin.point(0,8.18f,3.7f))<.01f);
    world.sent=0;assert(run(s,false,high) && s.reused() && world.sent==20);
    world.sent=0;world.dy=6.18f;
    assert(run(s,false,high) && !s.reused() && dist(s.result().base,high.base)>1.9f);
    world.sent=0;world.blocked=true;
    assert(!run(s,false,s.result()) && s.stats.blocked);
    world=World{};world.quay=true;world.height=3.7f;world.width=.005f;world.angle=.25f;
    assert(run(s) && s.estimate() && !s.stats.trees && !s.stats.leaves && s.stats.supports);
    world.sent=0;world.width=.001f;
    assert(!run(s,false,s.result()) && s.stats.rejected);
    world.sent=0;world.material=0xea6f5eadu;assert(!run(s,false,s.result()));
    puts("PASS 2.5 m concrete bank, early climb, rechecked perch, missing branch and blocked route");
    world=World{};world.leaves=true;
    assert(run(s) && !s.estimate() && s.stats.leaves && s.stats.supports);
    world=World{};world.leaves=world.refuseRetry=true;
    assert(!run(s) && s.stats.bad);
    world=World{};world.bank=true;world.trunkOnly=true;world.dy=5;
    assert(!run(s) && !s.stats.supports && s.stats.trees);
    world=World{};world.trunkAtHead=true;
    assert(!run(s) && s.stats.blocked);
    world=World{};world.trunkAtHead=world.leaves=true;
    assert(!run(s,false,Site{origin.point(0,4,.8f),origin.dir}) && s.stats.blocked);
    world=World{};world.leaves=true;world.trunkOnly=true;assert(!run(s));
    puts("PASS leaves transparent, rejecting trunk sides and head obstructions behind leaves");
    world=World{};world.material=0;
    assert(!run(s) && world.sent==288);
    world=World{};world.normalZ=.25f;assert(!run(s));
    world=World{};world.width=100;assert(!run(s));
    world=World{};world.moving=true;assert(!run(s));
    world=World{};world.blocked=true;assert(!run(s));
    world=World{};world.roof=true;assert(!run(s));
    world=World{};world.invalid=true;assert(!run(s));
    world=World{};world.refuse=true;assert(!run(s));
    world=World{};world.badPoint=true;assert(!run(s));
    world=World{};world.pending=50;assert(!run(s));
    world=World{};s.begin({{NAN,0,0},{0,1,0}});s.step();assert(!s.found() && !world.sent);
    s.begin({});s.step();assert(!s.found() && !world.sent);
    puts("PASS perch ABI, async, 360-degree search, transverse branch, path and headroom, rejection and reset");
}
