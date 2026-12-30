// The small-bird shader has no per-instance metallic control. Add a frame-only
// blue highlight over the dorsal feathers, oriented by the animated skeleton.
namespace sheen {
inline V delta(V a,V b) {return {a.x-b.x,a.y-b.y,a.z-b.z};}
inline float dot(V a,V b) {return a.x*b.x+a.y*b.y+a.z*b.z;}
inline V unit(V v) {
    const float length=std::sqrt(dot(v,v));
    return length>.00001f?V{v.x/length,v.y/length,v.z/length}:V{};
}
inline bool draw(Entity e,bool scripted,bool owned) {
    if(!bird(e,owned) || (!scripted && !invoke<bool>(Ent::IS_ENTITY_IN_AIR,e)) ||
       ENTITY::IS_ENTITY_IN_WATER(e) || !invoke<bool>(Ent::IS_ENTITY_ON_SCREEN,e)) return false;
    const V camera=invoke<V>(N::CAMERA::GET_FINAL_RENDERED_CAM_COORD),at=pos(e);
    if(!valid(camera) || !valid(at) || dist(camera,at)>65.f) return false;
    auto bone=[&](U key,V& point) {
        const int i=ENTITY::GET_ENTITY_BONE_INDEX_BY_NAME(e,int(key));
        if(i<=0 || i>=126) return false;
        point=invoke<V>(Ent::GET_WORLD_POSITION_OF_ENTITY_BONE,e,i);
        return valid(point) && dist(point,at)<1.2f;
    };
    V rear,front,l,r;
    // SKEL_Spine0, SKEL_Spine2, SKEL_L_UpperArm and SKEL_R_UpperArm.
    if(!bone(0x41e5d6a1,rear) || !bone(0xf242374f,front) ||
       !bone(0x3363e579,l) || !bone(0x0295d8f8,r)) return false;
    const float scale=dist(l,r)/.0268f;
    if(!((scale>.7f && scale<1.3f) || (scale>7.f && scale<13.f)) ||
       std::abs(dist(front,rear)/scale-.0355f)>.009f) return false;
    const V axis=unit(delta(front,rear));
    V normal{(l.x+r.x)*.5f-front.x,(l.y+r.y)*.5f-front.y,(l.z+r.z)*.5f-front.z};
    const float along=dot(normal,axis);
    normal=unit({normal.x-axis.x*along,normal.y-axis.y*along,normal.z-axis.z*along});
    const V view=unit(delta(camera,front));
    const float facing=ease((dot(view,normal)+.34f)/.65f);
    if(facing<=0 || normal.z<.05f) return false;
    const float hour=float(invoke<int>(N::CLOCK::GET_CLOCK_HOURS))+
                     float(invoke<int>(N::CLOCK::GET_CLOCK_MINUTES))/60.f;
    const float day=ease((hour-5.5f)/2.f)*ease((20.f-hour)/2.f);
    if(day<=0) return false;
    const V halfVector=unit({view.x,view.y,view.z+1.f});
    const float spec=std::pow(std::max(0.f,dot(halfVector,normal)),12.f);
    const float height=.045f*scale;
    const V glint{(rear.x+front.x)*.5f+normal.x*height,
                  (rear.y+front.y)*.5f+normal.y*height,
                  (rear.z+front.z)*.5f+normal.z*height};
    invoke<void>(N::GRAPHICS::DRAW_LIGHT_WITH_RANGE,glint,65,185,255,.058f*scale,
                 day*facing*(.28f+1.25f*spec));
    return true;
}
static bool update(const Controller& c) {
    const bool moving=(c.mode==Mode::Playing || c.mode==Mode::Starting) &&
                      !c.lastGrip && playback(c.current).dict==seek.dict;
    bool lit=moving && draw(c.subject,true,c.flight.owns(c.subject));
    for(const auto& b:c.flight.birds) {
        if(!b.home && b.e!=c.subject && b.e!=c.testBird && draw(b.e,false,b.own)) lit=true;
    }
    return lit;
}
}
