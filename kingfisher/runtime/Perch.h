#pragma once
// Included inside kf immediately after Site. No global scans, forced spawns,
// synchronous probes or waits. A frame launches at most eight shape tests.
struct BirdCamera {
    Site view{};
    float pitch{},roll{},extent{};
    static BirdCamera read() {
        V eye=invoke<V>(N::CAMERA::GET_FINAL_RENDERED_CAM_COORD);
        V rot=invoke<V>(N::CAMERA::GET_FINAL_RENDERED_CAM_ROT,2);
        float fov=invoke<float>(N::CAMERA::GET_FINAL_RENDERED_CAM_FOV);
        if(!valid(eye) || !valid(rot) || !(fov>=1 && fov<=130)) {
            eye=invoke<V>(N::CAMERA::GET_GAMEPLAY_CAM_COORD);
            rot=invoke<V>(N::CAMERA::GET_GAMEPLAY_CAM_ROT,2);
            fov=60.f;
        }
        return {{eye,{-std::sin(rot.z),std::cos(rot.z),0}},rot.x,rot.y,std::tan(fov*.00872664626f)};
    }
    V center(float distance) const {
        return view.point(0,distance*std::cos(pitch),distance*std::sin(pitch));
    }
};
struct PerchSearch {
    static constexpr float radius=25.f;
    using Level=bool(*)(V,float&);
    // Only the swept flight corridor and headroom are shared with the old
    // search. An indexed route never enters Trees, Scan, Check or Feet.
    void indexed(Site start,Site destination,Entity self,bool returning=false) {
        *this={};
        origin=start;target=destination;ignore=self;fixed=true;cached=returning;
        mode=Route;
    }
    void indexedHome(Site start,Site destination,Entity self,V waterStart) {
        indexed(start,destination,self,true);
        homeOnly=true;hover=waterStart;
        bankClearance();
    }
    void indexedRest(Site destination,Entity self) {
        indexed(destination,destination,self,true);
        outbound=target.dir;mode=Ready;
    }
    void begin(Site exit,bool wider=false,Entity self={},float height=.393f,Level shore=nullptr) {
        *this={};
        float n=std::hypot(exit.dir.x,exit.dir.y);
        if(!valid(exit.base) || !std::isfinite(n) || n<.5f) return;
        origin={exit.base,{exit.dir.x/n,exit.dir.y/n,0}};
        wide=wider;
        ignore=self;
        altitude=height;
        level=shore;
        mode=Trees;
    }
    void prefer(Site previous,bool estimated) {
        const float d=std::hypot(previous.base.x-origin.base.x,previous.base.y-origin.base.y);
        if(mode!=Trees || !valid(previous.base) || d<.45f || d>radius) return;
        target=previous;
        approximate=estimated;
        mode=Recheck;
    }
    // An occupied watch perch cannot be silently swapped for another tree.
    void fromPerch(Site home,V waterStart) {
        prefer(home,false);
        homeOnly=true;hover=waterStart;
        if(mode!=Recheck) mode=Idle;
    }
    void occupied(Site perch,Entity self,float scale) {
        begin(perch,false,self);
        if(mode!=Trees) return;
        target=perch;size(scale);
        mode=Clearance;occupiedOnly=true;
    }
    bool reused() const {return found() && cached;}
    // Test Fishing searches from the camera while keeping the route anchored
    // at the water exit. Ambient searches retain their full 360-degree scan.
    void bankClearance() {
        // Keep the tested flight corridor and the animated path identical.
        if(fixed) lift=std::clamp((target.base.z-origin.base.z-2.f)*.35f,0.f,2.f);
    }
    void inView(V viewer,V waterStart) {
        visibleOnly=true;player=viewer;hover=waterStart;
        bankClearance();
        const auto camera=BirdCamera::read();
        view=camera.view;pitch=camera.pitch;roll=camera.roll;extent=camera.extent;
    }
    void ignoreBird(Entity bird) {ignore=bird;}
    void size(float scale) {footSpan=.013f*scale;}
    bool lostSupport() const {return unsupported>=1.35f && misses>=4;}
    struct Contact {
        unsigned samples{};
        float low{},high{},left{},right{};
        void observe(float l,float r) {
            const float z=(l+r)*.5f;
            if(!samples++) low=high=z;
            if(z<low) low=z;
            if(z>high) high=z;
            left=l;right=r;
        }
    } contactHeight;
    static bool onScreen(V at) {
        alignas(16) float x{},y{};
        at.z+=.10f;
        return invoke<bool>(N::GRAPHICS::GET_SCREEN_COORD_FROM_WORLD_COORD,at,&x,&y)
            && x>.005f && x<.995f && y>.01f && y<.99f;
    }
    // Gain height early on an uphill return, then flare with the clip.
    static float flightHeight(float from,float to,float t) {
        const float u=1-t;
        const float gain=to-from>1.f ? 1-u*u*u*u : t*t*(3-2*t);
        return from+gain*(to-from);
    }
    bool found() const {return mode==Ready;}
    bool estimate() const {return found() && approximate;}
    Site result() const {return found()?target:Site{};}
    bool detour() const {return found() && bend!=0;}
    V departure() const {return outbound;}
    static constexpr float exitRange=2.5f,exitLift=.48f;
    // The controller flies exactly the lateral curve tested by the sweeps.
    // Its tangent also steers the bird's body while rounding the trunk.
    Site route(float t) const {
        const V a=origin.base,b=target.base;
        const float dx=b.x-a.x,dy=b.y-a.y;
        const float offset=4*t*(1-t)*bend, slope=4*(1-2*t)*bend;
        return {{a.x+t*dx+offset*dy,a.y+t*dy-offset*dx,flightHeight(a.z,b.z,t)+4*t*(1-t)*lift},
                {dx+slope*dy,dy-slope*dx,0}};
    }
    // Track wood in a small volume around the original foothold. A miss
    // (leaves, thin geometry or a late result) keeps the last good position.
    void follow(Site& perch,float dt) {
        if(!found()) return;
        if(misses) unsupported+=dt;
        if(count) {
            bool complete=true;
            for(unsigned i=0;i<count;++i) {
                auto& ray=rays[i];
                if(!ray.poll()) complete=false;
                else if(i<5 && ray.leaf() && !ray.retried) {
                    ray.retried=true;ray.launch(ignore,255);complete=false;
                }
            }
            if(complete) {
                // Require a center and both foot contacts on every update.
                // Outer hits are candidates only: recheck before moving.
                const auto& a=rays[0];const auto& l=rays[1];const auto& r=rays[2];
                const bool clear=rays[5].empty() && rays[6].empty();
                probing=false;
                if(clear && solidFeet(a,l,r) && dist(a.point,target.base)<.23f) {
                    tracked=a.point;
                    tracked.z=std::fmin(l.point.z,r.point.z);
                    contactHeight.observe(l.point.z,r.point.z);
                    tracking=true;
                    misses=0;unsupported=0;
                } else {
                    ++misses;
                    if(clear && !checkingCandidate) for(unsigned i=3;i<5;++i) {
                        if(!rays[i].support() || dist(rays[i].point,target.base)>.23f) continue;
                        candidate=rays[i].point;probing=true;break;
                    }
                }
                count=0;
            }
        }
        if(tracking) {
            const float t=1-std::exp(-32.f*dt);
            auto& p=perch.base;
            p={p.x+t*(tracked.x-p.x),p.y+t*(tracked.y-p.y),p.z+t*(tracked.z-p.z)};
        }
        if(!count) {
            // Probe around the wood itself while the feet ease toward it.
            checkingCandidate=probing;
            const Site center{probing?candidate:tracking?tracked:perch.base,perch.dir};
            down(center.base,.25f,.25f);
            for(float x:{-footSpan,footSpan}) down(center.point(x,0,0),.25f,.25f);
            const float reach=misses?(.025f+.025f*((misses/2)%8)):.065f;
            for(float d:{-reach,reach})
                down(misses%2?center.point(d,0,0):center.point(0,d,0),.25f,.25f);
            for(float x:{-.045f,.045f})
                cast(center.point(x,-.16f,.11f),center.point(x,.2f,.11f),.055f);
        }
    }
    struct Stats {
        unsigned rays{},hits{},wood{},trees{},supports{},rejected{},blocked{},bad{},leaves{};
        unsigned offscreen{},waterBlocked{},routeBlocked{},crowded{},tooFar{};
        U material{};
        float bank{};
    } stats;
    bool exhausted() const {return mode==Idle;}
    void step() {
        if(mode==Idle || mode==Ready) return;
        // Bound slow or stuck asynchronous results too. 40 ticks at 20 fps
        // fit before the end of the dive. Never wait on a ray in this tick.
        const unsigned budget=visibleOnly?64u:40u;
        if(++frames>budget) {mode=Idle;return;}
        if(count) {
            bool all=true;
            for(unsigned i=0;i<count;++i) {
                auto& ray=rays[i];
                if(!ray.poll()) {all=false;continue;}
                // Broad canopies report VEG_LEAVES in front of the trunk.
                // Look through that layer once, without blocking the game thread.
                if(ray.leaf() && !ray.retried && mode!=Check) {
                    ++stats.leaves;
                    ray.retried=true;
                    // Re-test the entire volume. Advancing past leaves could
                    // skip thin wood or start inside the very trunk we need.
                    ray.launch(ignore,255);
                    all=false; // A refused retry also consumes this frame's budget.
                }
            }
            if(!all) return;
            for(unsigned i=0;i<count;++i) {
                auto& ray=rays[i];
                ++stats.rays;
                if(!ray.done) ++stats.bad;
                if(!ray.done || !ray.hit) continue;
                ++stats.hits;
                if(ray.wood()) ++stats.wood;
                if(mode==Trees) stats.material=ray.material;
            }
            if(mode==Recheck) {
                for(unsigned i=0;i<count;++i)
                    if(rays[i].support() && dist(rays[i].point,target.base)<.09f) {
                        target.base=rays[i].point;
                        cached=true;
                    }
                if(visibleOnly && cached && !visible(target.base)) {cached=false;++stats.offscreen;}
                if(!cached) approximate=false;
                mode=cached?Route:Trees;
            } else if(mode==Trees) {
                for(unsigned i=0;i<count && stats.trees<4;++i) {
                    auto& ray=rays[i];
                    if(!ray.stationaryWood()) continue;
                    V center=ray.point;
                    if(!visibleOnly) center.z=origin.base.z-altitude+banks[i];
                    bool duplicate=false;
                    for(unsigned j=0;j<stats.trees;++j)
                        if(dist(center,trees[j])<.8f) duplicate=true;
                    if(!duplicate) trees[stats.trees++]=center;
                }
                if(trunkRays>=(wide?96u:64u) || stats.trees==4) mode=Scan;
            } else if(mode==Scan) {
                for(unsigned i=0;i<count;++i) {
                    const auto& ray=rays[i];
                    const bool supported=ray.support();
                    if(visibleOnly) {
                        if(!supported && !(ray.normal.z>=.55f && ray.stationaryWood())) continue;
                        if(!visible(ray.point)) {++stats.offscreen;continue;}
                    }
                    if(supported || (ray.normal.z>=.55f && ray.stationaryWood())) rememberContact(ray,supported);
                    if(!supported) continue;
                    ++stats.supports;
                    const float d=std::hypot(origin.base.x-ray.point.x,origin.base.y-ray.point.y);
                    if(d<1.5f || d>(wide?radius:11.f)) {++stats.tooFar;continue;}
                    target={ray.point,origin.dir};
                    axis=0;
                    mode=Check;
                    break;
                }
            } else if(mode==Feet) {
                // Re-check even cached and approximate contacts after the final
                // facing is known. A single trunk edge cannot anchor a bird.
                const auto& a=rays[0];const auto& b=rays[1];const auto& c=rays[2];
                if(solidFeet(a,b,c) && std::abs(a.point.z-target.base.z)<.055f) {
                    target.base.z=std::fmin(b.point.z,c.point.z);
                    mode=Ready;
                } else {
                    ++stats.rejected;
                    bend=0;
                    mode=cached?Trees:approximate?Idle:Scan;
                    cached=approximate=false;
                }
            } else if(mode==Check) {
                if(usable(0)) mode=Route;
                else if(usable(4)) { target.dir=direction(axis+1);mode=Route; }
                else if((axis+=2)>=6) {++stats.rejected;mode=Scan;}
            } else {
                bool clear=true,wood=false;
                for(unsigned i=0;i<(mode==Clearance?4:count);++i) {
                    clear=clear && rays[i].empty();
                    if(mode==Route && i<7 && rays[i].wood()) wood=true;
                }
                if(visibleOnly && mode==Clearance && !clear) ++stats.crowded;
                if(mode==Clearance && clear) {
                    clear=false;
                    if(visibleOnly) {
                        if(!rays[4].empty()) ++stats.waterBlocked;
                        else if(!visible(target.base)) ++stats.offscreen;
                        else clear=true;
                    }
                    for(unsigned i=0;!visibleOnly && i<(homeOnly?3u:4u);++i) if(rays[i+4].empty()) {
                        outbound=exitDirection(i);
                        clear=true;
                        break;
                    }
                }
                if(visibleOnly && mode==Route && !clear) {
                    if(!rays[7].empty()) ++stats.crowded;
                    else ++stats.routeBlocked;
                }
                if(homeOnly && mode==Clearance) clear=clear && rays[7].empty();
                if(clear) mode=mode==Route?Clearance:fixed?Ready:Feet;
                else if(wood && bend>=0 && rounds<budget-6 && frames<budget-3) {
                    // Try either side of a trunk before abandoning a good
                    // landing. Limit the lateral shift on long flights.
                    const float d=std::hypot(target.base.x-origin.base.x,target.base.y-origin.base.y);
                    bend=bend>0?-bend:d>4.f?1.35f/d:.3375f;
                } else {
                    bend=0;
                    if(fixed) mode=Idle;
                    else if(cached) {cached=approximate=false;mode=Trees;}
                    else mode=approximate?Idle:Scan;
                }
                if(!clear) ++stats.blocked;
            }
            count=0;
        }
        if((homeOnly && mode==Trees) || (occupiedOnly && mode==Scan)) mode=Idle;
        if(mode==Ready || mode==Idle) return;
        // Reserve a route check for the best solid wood contact if the
        // tree's simplified collision mesh omits individual slender twigs.
        if(mode==Scan && haveContact && (stats.trees || stats.leaves || (level && topContact)) &&
           (rounds>=budget-12 || frames>=budget-9)) {
            target=contact;
            approximate=true;
            mode=Route;
        }
        if(++rounds>budget-4 || frames>=budget) {mode=Idle;return;}
        if(mode==Feet) {
            for(float x:{0.f,-footSpan,footSpan}) down(target.point(x,0,0),.12f,.12f);
        } else if(mode==Recheck) {
            down(target.base,.16f,.16f);
        } else if(mode==Trees) {
            // Interleave 8 spokes with angular offsets so slow frames still
            // cover all bearings around the bird, independent of the camera.
            const float reach=wide?radius:11.f;
            // Sample two sectors per tick. A quay can hide the entire trunk
            // from rays cast at water level, even within the inner ring.
            const unsigned batch=trunkRays/8;
            if(level && !visibleOnly) for(unsigned j=0;j<2;++j) {
                const unsigned i=(batch%4)+4*j;
                const float a=.78539816f*i+(batch/4)*.26f;
                const float r=wide?8.f+7.f*(batch/4):5.f+5.f*(batch/4);
                const V at=origin.point(r*std::sin(a),r*std::cos(a),6.f-altitude);
                float z{};
                if(level(at,z)) {
                    const float rise=z-(origin.base.z-altitude);
                    if(rise>banks[i] && rise<=5.f) banks[i]=rise;
                    if(banks[i]>stats.bank) stats.bank=banks[i];
                }
            }
            for(unsigned i=0;i<8;++i,++trunkRays) {
                if(visibleOnly) {
                    // Cast the first ray through the reticle, then fan out
                    // in the actual rendered camera plane, including pitch.
                    const float a=2.39996323f*trunkRays+roll;
                    const float r=std::sqrt(float(trunkRays)/(wide?96.f:64.f))*extent;
                    const float right=1.7f*r*std::cos(a),up=r*std::sin(a);
                    const float len=(reach+4.f)/std::hypot(1.f,right,up);
                    cast(view.base,view.point(len*right,len*(std::cos(pitch)-up*std::sin(pitch)),
                                              len*(std::sin(pitch)+up*std::cos(pitch))));
                    continue;
                }
                const float a=.78539816f*i+(wide?.06544985f:.09817477f)*batch;
                const float base=wide?(batch%2?4.1f:2.4f):1.55f;
                const float z=(banks[i]>.3f?banks[i]+(batch%2?2.3f:1.55f):base)-altitude;
                cast(origin.point(0,0,z),origin.point(reach*std::sin(a),reach*std::cos(a),z));
            }
        } else if(mode==Scan) {
            for(unsigned i=0;i<8;++i) {
                if(stats.trees && i<5) {
                    const unsigned n=nearSample++;
                    const V center=trees[n%stats.trees];
                    const float a=2.39996323f*n;
                    const float u=((n*37u)%101u)/100.f;
                    const float r=visibleOnly && n<stats.trees?0.f:.18f+2.15f*u;
                    V p=Site{center,origin.dir}.point(std::sin(a)*r,std::cos(a)*r,0);
                    if(visibleOnly) {
                        // Start just above the visible hit before trying higher
                        // limbs. A long vertical probe can hit another canopy.
                        const unsigned pass=n/stats.trees;
                        down(p,pass==0?.65f:pass%2?2.4f:4.5f,pass==0?.35f:2.5f);
                    }
                    else down(p,wide?4.6f:2.85f,-.35f);
                    continue;
                }
                if(visibleOnly) {
                    const unsigned n=sample++;
                    const float a=n?(((n*59u)%137u)/136.f-.5f)*1.36f:0.f;
                    const float r=n?2.f+(wide?23.f:13.f)*((n*37u)%139u)/138.f:12.f;
                    const float dz=r*std::sin(pitch)/std::max(.25f,std::cos(pitch));
                    down(view.point(r*std::sin(a),r*std::cos(a),dz),wide?7.f:5.f,wide?6.f:4.f);
                    continue;
                }
                // Spiral samples sweep both banks and the water behind the exit.
                float a=sample*2.39996323f+(wide?1.57079633f:0.f);
                float r=sample?2.25f+8.25f*((sample*37u)%101u)/100.f:4.f;
                if(wide) r=9.f+(radius-9.f)*((sample*61u+25u)%101u)/100.f;
                ++sample;
                V p=origin.point(std::sin(a)*r,std::cos(a)*r,0);
                down(p,(wide?4.6f:2.85f)+stats.bank-altitude,altitude-.25f);
            }
        } else if(mode==Check) {
            target.dir=direction(axis);
            for(unsigned j=axis;j<axis+2;++j) {
                Site s{target.base,direction(j)};
                // Require wood under both sides of the bird but no broad
                // surface fore/aft. The bird then faces across the branch.
                for(float x:{-.052f,.052f}) down(s.point(x,0,0),.14f,.12f);
                for(float y:{-.29f,.29f}) down(s.point(0,y,0),.25f,.12f);
            }
        } else if(mode==Clearance) {
            if(visibleOnly) {
                const float x=player.x-target.base.x,y=player.y-target.base.y;
                const float d=std::hypot(x,y);
                if(d<.1f) {mode=fixed?Idle:Scan;return;}
                target.dir={x/d,y/d,0};
            }
            // Cast from outside across the breast, tail and the arc of the
            // feeding strikes. Starting inside a solid trunk can miss it.
            for(float x:{-.06f,0.f,.06f})
                cast(target.point(x,-.16f,.105f),target.point(x,.20f,.105f),.06f);
            cast(target.point(-.15f,.035f,.075f),target.point(.15f,.035f,.075f),.045f);
            if(visibleOnly) {
                // The camera selects on-screen points. Only sweep the bird's path.
                cast(origin.base,hover,.115f);
                return;
            }
            // Prefer taking off across the branch. The bird may be facing
            // into the trunk, so reserve lateral and reverse exits as well.
            for(unsigned i=0;i<(homeOnly?3u:4u);++i) {
                Site s{target.base,exitDirection(i)};
                cast(s.point(0,0,.12f),s.point(0,exitRange,.12f+exitLift),.10f);
            }
            if(homeOnly) cast(origin.base,hover,.115f);
        } else {
            // Leave room for wings along the approach, narrowing as the
            // bird folds them to put its feet on the branch.
            V p=origin.base;
            for(float t:{.12f,.26f,.44f,.62f,.8f,.95f,1.f}) {
                V q=route(t).base;
                q.z+=t==1.f?.0573f:.025f+.09f*t*t;
                cast(p,q,t==1.f?.04f:t>.8f?.09f:.115f);
                p=q;
            }
            cast(target.point(0,0,.11f),target.point(0,0,.35f),.085f);
        }
    }

private:
    enum State {Idle,Recheck,Trees,Scan,Check,Route,Clearance,Feet,Ready} mode{};
    Level level{};
    bool visibleOnly{},homeOnly{},occupiedOnly{},fixed{};
    Site view{};
    V hover{},player{};
    float pitch{},roll{},extent=.55f;
    bool visible(V at) const {
        return dist(view.base,at)>.45f && std::hypot(at.x-player.x,at.y-player.y)>.1f && onScreen(at);
    }
    float banks[8]{};
    bool cached{},topContact{};
    Site origin{},target{},contact{};
    V outbound{};
    float bend{},lift{};
    V exitDirection(unsigned i) const {
        const V d=target.dir;
        if(i==0) return d;
        if(i==1) return {-d.x,-d.y,0};
        return i==2?V{d.y,-d.x,0}:V{-d.y,d.x,0};
    }
    V tracked{},candidate{};
    bool tracking{},probing{},checkingCandidate{};
    float footSpan=.013f,unsupported{};
    unsigned misses{};
    float score{};
    bool haveContact{},approximate{};
    float altitude{};
    V trees[4]{};
    unsigned trunkRays{},nearSample{};
    bool wide{};
    Entity ignore{};
    unsigned count{},rounds{},sample{},axis{},frames{};
    struct Ray {
        int handle{};
        unsigned polls{};
        V start{},end{},point{},normal{};
        Entity object{};
        U material{};
        bool hit{},done{},retried{};
        float width{};
        void launch(Entity ignore,int mask) {
            // VISE 1.0.2.1 swept sphere: v3,v3,f32,i32,handle,i32 (9 cells).
            polls=0;done=hit=false;
            handle=width>0?invoke<int>(N::SHAPETEST::START_SHAPE_TEST_SWEPT_SPHERE,
                start,end,width,mask,ignore,7):invoke<int>(N::SHAPETEST::START_SHAPE_TEST_LOS_PROBE,
                start,end,mask,ignore,7);
        }
        bool poll() {
            if(!handle) return true;
            // VISE docs/re-shards/graphics-script-tasks-1.0.2.1.md:
            // two separate output pointers in slots 4/5, not an Entity value.
            alignas(16) int flags[4]{};
            alignas(16) V p{},n{};
            alignas(16) U mat[4]{};
            alignas(16) Entity entity{};
            U status=invoke<U>(N::SHAPETEST::GET_SHAPE_TEST_RESULT_INCLUDING_MATERIAL,
                handle,flags,&p,&n,mat,&entity);
            if(status==1 && ++polls<6) return false;
            handle=0;
            done=status==2;
            hit=flags[0]!=0;
            material=mat[0];point=p;normal=n;object=entity;
            return true;
        }
        bool leaf() const {
            if(!done || !hit) return false;
            switch(material) {
                case 0xF6EF3AFAu:case 0x76A6D34Cu:case 0xD7472F3Au:case 0xB5E74207u:
                case 0x83A083B8u:case 0xB312CE26u:case 0x62372291u:case 0x915992C6u:
                case 0xA51B3F77u:return true;
                default:return false;
            }
        }
        bool empty() const {return done && (!hit || leaf());}
        bool wood() const {
            return done && hit && (material==0xAB899303u || material==0x8BC38D47u ||
                material==0x84F080FBu || material==0x54AE376Au ||
                material==0xB28B3F3Du || material==0x13C502D8u);
        }
        bool stationaryWood() const {
            return wood() && valid(point) && valid(normal) &&
                (!object.valid() || (invoke<bool>(N::ENTITY::IS_ENTITY_AN_OBJECT,object) &&
                std::abs(invoke<float>(N::ENTITY::GET_ENTITY_SPEED,object))<.03f));
        }
        bool support() const {
            // common.rpf/data/materials/materials.meta, joaat names:
            // VEG_TREE_TRUNK, VEG_TREE_TRUNK_BARK, VEG_TREE_TRUNK_PALM, VEG_TWIGS.
            if(!done || !hit || !valid(point) || !valid(normal) ||
               !(normal.z>=.74f && normal.z<=1.01f) ||
               std::hypot(point.x-start.x,point.y-start.y)>.025f ||
               point.z<end.z || point.z>start.z) return false;
            return stationaryWood();
        }
    } rays[8]{};
    bool solidFeet(const Ray& a,const Ray& l,const Ray& r) const {
        return a.support() && l.support() && r.support() &&
            std::abs(a.point.z-l.point.z)<footSpan*1.15f &&
            std::abs(a.point.z-r.point.z)<footSpan*1.15f &&
            std::abs(l.point.z-r.point.z)<footSpan*1.15f;
    }
public:
    // Check a stationary bird outside the controller without disturbing a
    // genuine ambient perch. Unknown or late collision results are inconclusive.
    struct SupportProbe {
        Ray ray{};
        Entity bird{};
        V at{};
        void begin(Entity e,V p,float height) {
            bird=e;at=p;
            ray={};ray.start=p;ray.end=p;
            ray.end.z-=height;
            ray.launch(e,255);
        }
        bool unsupported() {
            if(!bird.valid() || !ray.poll()) return false;
            bird={};
            // Mask 255 already excludes canopy where possible. A remaining
            // leaf hit cannot hold a bird up. Keep late probes inconclusive.
            return ray.empty();
        }
    };
private:
    void rememberContact(const Ray& ray,bool supported=false) {
        const float dx=origin.base.x-ray.point.x,dy=origin.base.y-ray.point.y;
        const float d=std::hypot(dx,dy);
        if(d<.45f || d>(wide?radius:11.f) || ray.normal.z<.55f ||
           std::hypot(ray.normal.x,ray.normal.y,ray.normal.z)<.8f) return;
        const float rank=ray.normal.z*18.f-d+(level && supported?radius:0.f);
        if(haveContact && rank<=score) return;
        score=rank;haveContact=true;
        topContact=supported;
        contact={ray.point,{dx/d,dy/d,0}};
    }
    V direction(unsigned i) const {
        constexpr float angles[]{0,.52359878f,-.52359878f,1.04719755f,-1.04719755f,1.57079633f};
        float a=angles[i],c=std::cos(a),s=std::sin(a);
        const V d=origin.dir;
        V f{c*d.x+s*d.y,c*d.y-s*d.x,0};
        if(f.x*(target.base.x-origin.base.x)+f.y*(target.base.y-origin.base.y)<0)
            f={-f.x,-f.y,0};
        return f;
    }
    bool usable(unsigned j) const {
        for(unsigned i=j;i<j+2;++i)
            if(!rays[i].support() || std::abs(rays[i].point.z-target.base.z)>.055f) return false;
        return rays[j+2].empty() && rays[j+3].empty();
    }
    void cast(V a,V b,float width=0) {
        Ray& ray=rays[count++];
        ray={};ray.start=a;ray.end=b;ray.width=width;
        if(valid(a) && valid(b)) ray.launch(ignore,511);
    }
    void down(V p,float up,float below) {
        cast({p.x,p.y,p.z+up},{p.x,p.y,p.z-below});
    }
};
