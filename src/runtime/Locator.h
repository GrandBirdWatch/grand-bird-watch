// Included inside kf. Only the script thread reads game state.
static bool isKingfisher(Entity e) {
    return exists(e) && invoke<uint64_t>(Ent::GET_ENTITY_MODEL,e)==model;
}
struct Visibility {
    bool visible;
    int alpha;
    bool ready;
    explicit Visibility(Entity e):visible(invoke<bool>(Ent::IS_ENTITY_VISIBLE,e)),
        alpha(invoke<int>(Ent::GET_ENTITY_ALPHA,e)),ready(invoke<bool>(N::PED::IS_PED_READY_TO_RENDER,e)) {}
    const char* state() const {
        return !visible || alpha<=0?"Hidden":!ready?"Loading":"Ready";
    }
};
static void reveal(Entity e,U id,U age) {
    Visibility before(e);
    if(!age || !before.visible || before.alpha<255) {
        ENTITY::SET_ENTITY_VISIBLE(e,true);
        invoke<void>(vise_menu::natives::hash::SET_ENTITY_VISIBLE_REAL,e,true,true);
        invoke<void>(Ent::SET_ENTITY_ALPHA,e,255,false);
    }
    Visibility after(e);
    V p=pos(e);
    char line[176];
    std::snprintf(line,sizeof line,"bird #%u +%ums xyz=%.2f,%.2f,%.2f visible=%d->%d alpha=%d->%d ready=%d onScreen=%d",
        id,age,p.x,p.y,p.z,before.visible,after.visible,before.alpha,after.alpha,after.ready,
        invoke<bool>(Ent::IS_ENTITY_ON_SCREEN,e));
    status(line);
}
static V cameraForward(Entity player) {
    const float yaw=invoke<V>(N::CAMERA::GET_GAMEPLAY_CAM_ROT,2).z;
    return std::isfinite(yaw)?V{-std::sin(yaw),std::cos(yaw),0}:forward(player);
}
struct Marker {
    char text[144]{};
    float x{},y{};
    bool projected{};
};
static SRWLOCK markerLock=SRWLOCK_INIT;
static Marker marker;
static void publish(const Marker& m) {
    AcquireSRWLockExclusive(&markerLock);
    marker=m;
    ReleaseSRWLockExclusive(&markerLock);
}
static void drawSpawnMap(const vise_draw_api_v1* draw);
static void VISE_CALL drawLocator(void*,const vise_draw_api_v1* draw) {
    if(!draw || !draw->draw_text || !draw->draw_rect || !draw->draw_line) return;
    drawSpawnMap(draw);
    AcquireSRWLockShared(&markerLock);
    const Marker m=marker;
    ReleaseSRWLockShared(&markerLock);
    if(!m.text[0]) return;
    const float w=draw->viewport_width,h=draw->viewport_height;
    if(w<320 || h<180) return;
    auto ctx=draw->ctx;
    const float scale=std::clamp(h/1000.f,1.f,2.f);
    const float px=m.x*w,py=m.y*h;
    const float half=std::min(154*scale,w*.48f);
    const float x=std::clamp(px,half,w-half);
    const float side=py<80*scale?1.f:-1.f;
    const float y=std::clamp(py+side*59*scale,18*scale,h-18*scale);
    if(m.projected) {
        for(float dx : {-10.f,10.f}) {
            draw->draw_line(ctx,px+dx*scale,py+side*31*scale,px,py+side*20*scale,0,0,0,.9f,6*scale);
            draw->draw_line(ctx,px+dx*scale,py+side*31*scale,px,py+side*20*scale,.15f,1,.92f,1,3*scale);
        }
    }
    draw->draw_rect(ctx,x-half,y-15*scale,half*2,30*scale,.015f,.06f,.09f,.88f,6*scale);
    draw->draw_text(ctx,x,y-10*scale,game::view(m.text),scale,.6f,1,1,1,VISE_TEXT_ALIGN_CENTER);
}
struct Locator {
    Entity target{};
    U since{};
    bool tracking{};
    char info[64]="Off";
    U kind{};
    void start(Entity e,U now,U index=0) {
        kind=index;
        target=e;since=now;tracking=e.valid();
        if(!tracking) {publish({});std::strcpy(info,"Not found");}
    }
    void off() {
        tracking=false;target={};publish({});std::strcpy(info,"Off");
    }
    void update(Entity player,U now,bool active) {
        if(!tracking) return;
        if(now-since>=60000 || target==previewEntity || !matchesBird(target,kind) ||
           ENTITY::IS_ENTITY_DEAD(target) || ENTITY::IS_ENTITY_ATTACHED(target) ||
           invoke<bool>(N::PED::_IS_PED_DYING,target)) {
            const bool expired=now-since>=60000;
            if(!expired) status("tracked bird no longer exists");
            target={};tracking=false;publish({});
            std::strcpy(info,expired?"Off":"Bird lost");
            return;
        }
        const V at=pos(target);
        if(!active || !valid(at)) {publish({});std::strcpy(info,"Waiting");return;}
        Marker m;
        alignas(16) float x{},y{};
        m.projected=invoke<bool>(N::GRAPHICS::GET_SCREEN_COORD_FROM_WORLD_COORD,at,&x,&y)
            && x>=0 && x<=1 && y>=0 && y<=1;
        const char* direction="In view";
        if(m.projected) {m.x=x;m.y=y;}
        else {
            const V cam=invoke<V>(N::CAMERA::GET_GAMEPLAY_CAM_COORD),d=cameraForward(player);
            const float dx=at.x-cam.x,dy=at.y-cam.y;
            const float side=dx*d.y-dy*d.x,along=dx*d.x+dy*d.y;
            m.x=.5f;m.y=.5f;
            if(along<0 && std::abs(side)<-along*.25f) {direction="Behind";m.y=.95f;}
            else if(std::abs(side)>.15f*std::abs(along)) {
                direction=side>0?"Right":"Left";m.x=side>0?.95f:.05f;
            } else {direction=at.z>cam.z?"Up":"Down";m.y=at.z>cam.z?.05f:.95f;}
        }
        const float meters=dist(at,pos(player));
        const Visibility v(target);
        std::snprintf(info,sizeof info,"%s / %s / %.1f m",v.state(),direction,meters);
        const U l=gbwstd::current.load();
        std::snprintf(m.text,sizeof m.text,"%s  %s  %.1f m",gbwmenu::species[kind][l],
                      gbwstd::direction(m.projected?v.state():direction)[l],meters);
        publish(m);
    }
};
