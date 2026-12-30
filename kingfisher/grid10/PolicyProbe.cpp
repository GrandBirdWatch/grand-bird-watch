#undef NDEBUG
#include "policy.hpp"
#include <cassert>
#ifdef NDEBUG
#error assertions required
#endif
#include <cstdio>
using namespace gbw;
struct Fixture {
    bool host=true, slot=true, original=true, loaded=false, loading=false;
    bool readable=true, meta=true, writable=true, stock=true, rawKnown=true;
    bool rsc=false, drift_slot=false, drift_owner=false, drift_resource=false, rawRsc=false;
    uint32_t stream=870, local=10, ownerValue=0x350002u, rawType=11, rawKey=titleKey;
    uint16_t rawIndex=7;
    int gets=0,loads=0,binds=0,sets=0,ownerReads=0,resourceReads=0,metas=0;
    bool compatible() const{return host;}
    bool lookup(uint32_t& l,uint32_t& i){++gets; l=local; i=stream+(gets==2&&drift_slot); return slot;}
    bool owner(uint32_t i,uint32_t& h){assert(i==stream); ++ownerReads; h=ownerValue+(ownerReads==2&&drift_owner); return original;}
    bool is_loaded(uint32_t i,bool& result){assert(i==stream);++loads;result=loaded||(loads==2&&loading);return readable;}
    bool resource(uint32_t i){assert(i==stream);++resourceReads;return rsc||(resourceReads==2&&drift_resource);}
    bool is_target_archive(uint32_t h){assert(h==ownerValue&&h>>16);return stock;}
    bool known_raw(uint32_t h){++metas;assert(h==ownerValue&&h<65536);return rawKnown;}
    bool bind(uint16_t& raw,StreamAssetMeta& m){++binds; raw=rawIndex;m.file_type_id=rawType;m.hash32=rawKey;m.is_resource=rawRsc;return meta;}
    bool replace(uint32_t i,uint16_t raw){assert(i==stream && raw==rawIndex && !loaded && !rsc);++sets; if(!writable)return false; ownerValue=raw;return true;}
};
int main(){
    {
        Fixture previous;
        previous.stream=316633; previous.local=280; previous.ownerValue=previous.rawIndex=4304;
        State saved;
        assert(attempt(previous,saved)==Existing && attempt(previous,saved)==Verified);
        Fixture active=previous;
        State next=saved;
        constexpr int intervals=3600;
        static_assert(observationMs==1000);
        for(int i=0;i<intervals;i++){
            // .9 called attempt on every verified poll. Compare equal numbers
            // of idle observations, independently of the slower timer.
            assert(attempt(previous,saved)==Verified);
            assert(observe(active,next)==Verified);
        }
        assert(previous.gets==3+intervals && previous.metas==2+intervals);
        assert(active.gets==3 && active.metas==2 && active.resourceReads==3);
        assert(active.ownerReads==intervals+3 && active.loads==intervals+1);
        assert(active.binds==1 && active.sets==0 && active.ownerValue==4304);
        puts("PASS stream 316633 raw 4304 already bound: 3600 idle polls, old full reads 3600, new 0, no setter");
        for(int i=0;i<8;i++){
            Fixture check=active;
            check.loaded=true;
            switch(i){
                case 0:break;
                case 1:check.ownerValue++;break;
                case 2:check.rawKnown=false;break;
                case 3:check.slot=false;break;
                case 4:check.rsc=true;break;
                case 5:check.readable=false;break;
                case 6:check.original=false;break;
                case 7:check.ownerReads=0;check.drift_owner=true;break;
            }
            const auto result=observe(check,next);
            assert(result==(i==0?Loaded:i==4?Resource:ReadbackFailed));
            assert(check.sets==0 && check.binds==1);
            if(!i) assert(check.gets==4 && check.metas==3 && check.resourceReads==4);
        }
        State idle;
        assert(observe(active,idle)==ReadbackFailed);
        puts("PASS one final ownership and metadata check at residency, seven rejection paths and uninitialized observer");
    }
    // Regression at PID 39380: 0x01c00118 is a valid tagged slot,
    // whereas gbw 1.0 compared it directly to 0x003fffff.
    constexpr uint32_t full=(7u<<22)|280u;
    Fixture f0; State s0;
    f0.stream=316633; f0.local=full; f0.ownerValue=0x00e200fd;
    assert(attempt(f0,s0)==Missing && !f0.sets);
    assert(split_slot(full,7,316353,57000,316633,f0.local) && f0.local==280u);
    assert(attempt(f0,s0)==Bound && f0.sets==1);
    assert(attempt(f0,s0)==Verified && f0.sets==1);
    for(uint32_t pool=0;pool<=63;++pool) {
        uint32_t local{};
        assert(split_slot((pool<<22)|280,pool,316353,57000,316633,local) && local==280);
        for(auto v:{0u,0x10000000u,0x80000000u}) {
            assert(!split_slot(full|v,6,316353,57000,316633,local));
            assert(local==kInvalidLocalSlot);
        }
        assert(!split_slot(full,7,316353,280,316633,local));
        assert(!split_slot(full,7,316353,57000,316634,local));
        assert(!split_slot(full,7,0x0ffffff0,57000,316633,local));
        assert(!split_slot(full,7,316353,0,316633,local));
        assert(!split_slot(full,7,316353,57000,0x0fffffff,local));
        assert(!split_slot(full|(1u<<28),7,316353,57000,316633,local));
        assert(!split_slot((7u<<22)|kInvalidLocalSlot,7,316353,57000,316633,local));
        assert(split_slot(kInvalidLocalSlot,7,316353,57000,kInvalidStrIndex,local));
        assert(local==kInvalidLocalSlot);
    }
    puts("PASS tagged local index 0x01C00118 reproduces old rejection, 64 pools, sentinel, range and wrong pool exclusions");
    for(int j=0;j<20;++j){
        State s;
        Fixture f;
        Result expected=Waiting;
        switch(j){
            case 0: f.host=false;expected=Unsupported;break;
            case 1: f.slot=false;expected=NotReady;break;
            case 2: f.stream=0x0fffffff;expected=Missing;break;
            case 3: f.local=kInvalidLocalSlot;expected=Missing;break;
            case 4: f.rsc=true;expected=Resource;break;
            case 5: f.original=false;expected=NotReady;break;
            case 6: f.readable=false;expected=Busy;break;
            case 7: f.loaded=true;expected=Busy;break;
            case 8: f.stock=false;expected=Foreign;break;
            case 9: f.ownerValue=8; f.rawKnown=false;expected=Foreign;break;
            case 10: f.ownerValue=8;expected=Foreign;break;
            case 11: f.meta=false;expected=NotReady;break;
            case 12: f.rawIndex=65535;expected=BadAsset;break;
            case 13: f.rawType=12;expected=BadAsset;break;
            case 14: f.rawKey++;expected=BadAsset;break;
            case 15: f.rawRsc=true;expected=BadAsset;break;
            case 16: f.drift_slot=true;expected=Changed;break;
            case 17: f.drift_owner=true;expected=Changed;break;
            case 18: f.drift_resource=true;expected=Changed;break;
            case 19: f.loading=true;expected=Busy;break;
        }
        assert(attempt(f,s)==expected && f.sets==0 && !s.submitted);
        if(j<10)assert(f.binds==0);
    }
    puts("PASS 20 no-write cases: missing, loaded, unavailable, foreign, invalid asset, three races and second load check");
    for(int j=0;j<7;++j){
        Fixture f;State s;
        for(int i=0;i<7;i++){f.loaded=true;assert(attempt(f,s)==Busy && !s.submitted && !f.binds);}
        f.loaded=false;
        assert(attempt(f,s)==Bound && s.submitted && f.sets==1&&f.binds==1&&s.index==870&&s.raw==7);
        Result expected=ReadbackFailed;
        switch(j){
            case 0: f.loaded=true;expected=Verified; break;
            case 1: f.slot=false;break;
            case 2: f.stream++;break;
            case 3: f.rawKnown=false;break;
            case 4: f.original=false;break;
            case 5: f.ownerValue++;break;
            case 6: f.rsc=true;expected=Resource;break;
        }
        assert(attempt(f,s)==expected&& f.sets==1&&f.binds==1);
    }
    puts("PASS original release, single write, next-tick readback, six drift cases");
    Fixture f;
    f.ownerValue=7;
    for(int j=0;j<12;j++){
        State s;
        f.loaded=j&1;
        assert(attempt(f,s)==Existing);
        assert(attempt(f,s)==Verified&&f.sets==0);
    }
    Fixture denied;
    State s;
    denied.writable=false;
    assert(attempt(denied,s)==Refused && s.submitted && denied.sets==1);
    assert(attempt(denied,s)==ReadbackFailed&&denied.sets==1);
    puts("PASS 12 repeat generations with same provider, no duplicate write on failure");
}
