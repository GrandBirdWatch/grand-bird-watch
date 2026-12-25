#pragma once

// The model registry and the population-key registry are separate in 1.0.2.1.
// POPULATION uses the latter for both model selection and bird eligibility.
// Supply missing bird definitions, without editing the shared hash table.
struct BirdDefinition {
    static constexpr U king=0xab3ffdff,sparrow=0xa65f5ac3;
    static constexpr uint64_t houseModel=0x984a14c449f3cdb2ull;
    static constexpr U robin=0x1981f959;
    static constexpr uint64_t robinModel=0x4aa229aca02a13cbull;
    struct Record {
        U key,pad;
        uint64_t name;
        unsigned char settings[272];
        U identity,unused;
        uintptr_t behavior;
    };
    static_assert(sizeof(Record)==0x130 && offsetof(Record,identity)==0x120);
    // The native returns a pointer eight bytes into the table entry.
    using Lookup=const uint64_t* (*)(U);
    struct Snapshot {Record rows[speciesCount];const uint64_t *source,*thrush;};
    static inline Lookup original{};
    static inline std::atomic<Snapshot*> active{};
    static inline int token{};
    static const uint64_t* lookup(U key) {
        const auto* found=original(key);
        if(found) return found;
        U index=0;
        while(index<speciesCount && key!=species[index].key) ++index;
        if(index==speciesCount) return nullptr;
        auto* snapshot=active.load(std::memory_order_acquire);
        if(!snapshot || original(sparrow)!=snapshot->source) return nullptr;
        if(index==2 && (!snapshot->thrush || original(robin)!=snapshot->thrush)) return nullptr;
        return &snapshot->rows[index].name;
    }
    static bool blackbirdReady() {
        const auto* row=original?lookup(species[2].key):nullptr;
        uint64_t hash{};
        return row && memRead(row,&hash,sizeof hash) && hash==species[2].hash;
    }
    static void connect() {
        static constexpr unsigned char prefix[]{
            0x56,0x48,0x8b,0x05,0xe0,0xca,0xc8,0x09,0x48,0x85,0xc0,0x0f,0x94,0xc2,0x85,0xc9};
        if(game::host->register_hook && game::host->unregister_hook && game::available("hooks"))
            token=hookInstall(reinterpret_cast<void*>(game::image.base_address+0x1a3430),
                reinterpret_cast<void*>(lookup),reinterpret_cast<void**>(&original),prefix,sizeof prefix);
        if(!token) status("population definition hook unavailable");
    }
    // Only the script thread publishes data. Population workers only read it.
    static bool prepare() {
        if(!token || !original || !DebugScale::field()) return false;
        const auto* source=original(sparrow);
        if(!source) return false;
        const auto* thrush=original(robin);
        auto* previous=active.load();
        // If a donor disappears, lookup immediately hides its row. Reuse
        // the snapshot while waiting instead of allocating one every poll.
        if(previous && previous->source==source && (!thrush || previous->thrush==thrush)) return true;
        Record donor{},robinRow{};
        if(thrush && (!memRead(reinterpret_cast<const void*>(uintptr_t(thrush)-8),&robinRow,sizeof robinRow) ||
           robinRow.key!=robin || robinRow.identity!=robin || robinRow.name!=robinModel)) return false;
        if(!memRead(reinterpret_cast<const void*>(uintptr_t(source)-8),&donor,sizeof donor) ||
           donor.key!=sparrow || donor.identity!=sparrow || donor.name!=houseModel) return false;
        auto* copy=static_cast<Snapshot*>(HeapAlloc(GetProcessHeap(),0,sizeof(Snapshot)));
        if(!copy) return false;
        copy->source=source;
        copy->thrush=thrush;
        for(U i=0;i<speciesCount;++i) {
            auto& row=copy->rows[i];
            // The blackbird uses the robin's native rig and matching behavior.
            // Keep it unavailable until the corresponding donor exists.
            if(i==2 && !thrush) {row={};continue;}
            row=i==2?robinRow:donor;
            row.key=row.identity=species[i].key;
            row.name=species[i].hash;
        }
        active.store(copy,std::memory_order_release);
        status(thrush?"Blackbird definition ready / native robin":"Waiting for robin definition");
        return true;
    }
    static void disconnect() {
        // As with the pool copies, outstanding game jobs can retain the row.
        active.store(nullptr);
        hookRemove(token);
        token=0;
    }
};

// 1.0.2.1 ambientpedmodelsets. The game reads the same pointer directory
// for population selection and for the two POPULATION query natives.
struct HeronPools {
    using Ptr=uintptr_t;
    static constexpr Ptr registry=0x0a9ec8e0;
    static constexpr U small=0x77357e99,king=BirdDefinition::king;
    static constexpr U blue=0xc2315225,tri=0x3c63bc4f,egret=0x6f4693b4;
    static constexpr U glossy=0x4d5a88bb,egretAlt=0x32faa4af;
    struct Pool {U id,count,keys[12];};
    static constexpr Pool targets[]{
        {small,12,{BirdDefinition::sparrow,0x90e2be86,0x032591dc,0xa0151516,0x289e6c94,0xd4187480,
                   0x7e585972,0x8a162a9b,0x92f7671d,0x8adb3048,0x1981f959,0x464b034c}},
        {0x3ed47e0f,1,{blue}}, {0x5bcc87af,1,{tri}}, {0x7dbe0c9d,1,{egret}},
        {0x3a93db2e,2,{blue,tri}}, {0x6ddd44ae,5,{blue,egret,tri,egretAlt,0xb8d1538e}},
        {0xdd461b86,1,{glossy}}, {0x18b9fecd,1,{egretAlt}},
        {0x0af2d822,3,{0xb4438b4f,glossy,0xb75a6647}},
        {0x3bd1b6f7,6,{0x66676627,0xb4438b4f,0x475da519,0x2bdbc0c9,glossy,0xb75a6647}}
    };
    struct Entry {
        uint64_t modelName,extra;
        float weight;
        U flags[3],key;
        unsigned char rest[36];
    };
    struct Group {
        Ptr type;
        U id,pad;
        Ptr entries;
        uint16_t count,capacity;
        unsigned char rest[52];
    };
    struct Copy {Group group;Entry members[13];};
    static_assert(sizeof(Group)==80 && offsetof(Group,count)==24);
    static_assert(sizeof(Entry)==72 && offsetof(Entry,key)==32);
    struct Link {Ptr slot{},original{},published{};};
    Link links[std::size(targets)]{};
    Ptr manager{},directory{};
    U last{},verified{};
    bool attempted{};
    unsigned failures{};
    char info[48]="Waiting for population";
    template<typename T> static bool get(Ptr p,T& out) {
        return p>=65536 && p<0x7fffffffffffULL-sizeof(T) &&
            memRead(reinterpret_cast<void*>(p),&out,sizeof out);
    }
    static Ptr current() {
        if(!game::image.base_address || game::image.image_size!=184995840 ||
           getGameVersion()!=1794606036u) return 0;
        Ptr root{};
        return get(game::image.base_address+registry,root)?root:0;
    }
    // Sorted (set hash, index) pairs for the ped category. Never call an
    // internal game function or modify the sort order or directory size.
    static Ptr find(Ptr root,U id,Ptr& address,Group& group) {
        Ptr slots{},pairs{};
        uint16_t n{};
        if(!root || !get(root+0x20,slots) || !get(root+0x38,pairs) ||
           !get(root+0x40,n) || !slots || !pairs || n<std::size(targets)) return 0;
        struct Pair {U key,index;};
        U a=0,b=n;
        while(a<b) {
            U mid=a+(b-a)/2;
            Pair pair{};
            if(!get(pairs+mid*sizeof(Pair),pair)) return 0;
            if(pair.key<id) {a=mid+1;continue;}
            if(pair.key>id) {b=mid;continue;}
            if(pair.index>=n) return 0;
            const Ptr slot=slots+pair.index*sizeof(Ptr);
            if(slot%sizeof(Ptr) || !get(slot,address) || !get(address,group) ||
               group.id!=id || !group.entries || group.count>group.capacity ||
               !group.count || group.count>64) return 0;
            return slot;
        }
        return 0;
    }
    static bool swap(Ptr slot,Ptr from,Ptr to) {
        MEMORY_BASIC_INFORMATION page{};
        if(!VirtualQuery(reinterpret_cast<void*>(slot),&page,sizeof page) ||
           page.State!=MEM_COMMIT || page.Protect!=PAGE_READWRITE) return false;
        auto ptr=reinterpret_cast<void* volatile*>(slot);
        return InterlockedCompareExchangePointer(ptr,reinterpret_cast<void*>(to),
            reinterpret_cast<void*>(from))==reinterpret_cast<void*>(from);
    }
    static bool named(U id,U index) {
        return invoke<uint64_t>(N::POPULATION::GET_PED_MODEL_NAME_IN_POPULATION_SET,id,index)==model;
    }
    static U count(U id) {
        return invoke<U>(N::POPULATION::GET_NUM_MODELS_IN_POPULATION_SET,id);
    }
    bool donor(Entry& row) {
        Ptr address{};Group group{};
        if(!find(manager,small,address,group) || count(small)!=group.count) {
            report("Waiting for small-bird pool");return false;
        }
        // Use the live sparrow as a template. Its entry and weight stay untouched.
        if(!get(group.entries,row) || row.key!=BirdDefinition::sparrow || row.weight!=1.f) {
            report("Missing sparrow template");return false;
        }
        if(!BirdDefinition::original) {report("Kingfisher key unresolved");return false;}
        auto* existing=BirdDefinition::original(king);
        if(existing && *existing!=model) {report("Kingfisher key conflict");return false;}
        if(!BirdDefinition::prepare() && !existing) {report("Kingfisher key unresolved");return false;}
        row.key=king;
        if(row.modelName==BirdDefinition::houseModel) row.modelName=model;
        return true;
    }
    struct Plan {Ptr slot{},original{};Copy copy{};};
    bool prepare(unsigned i,const Entry& row,Plan& plan) const {
        const auto& target=targets[i];
        auto& copy=plan.copy;
        plan.slot=find(manager,target.id,plan.original,copy.group);
        if(!plan.slot || copy.group.count>std::size(copy.members) ||
           count(target.id)!=copy.group.count) return false;
        for(U j=0;j<copy.group.count;++j) {
            if(!get(copy.group.entries+j*sizeof(Entry),copy.members[j])) return false;
            if(copy.members[j].key==king) {
                plan.slot=0; // Already supplied by another overlay.
                return named(target.id,j);
            }
        }
        // Refuse to overwrite an unrelated mod's version of the group.
        if(copy.group.count!=target.count) return false;
        for(U j=0;j<target.count;++j)
            if(copy.members[j].key!=target.keys[j] || copy.members[j].weight!=1.f) return false;
        copy.members[target.count]=row;
        copy.group.count=copy.group.capacity=uint16_t(target.count+1);
        return true;
    }
    bool install(unsigned i,Plan& plan) {
        if(!plan.slot) return true;
        const auto& target=targets[i];
        auto& copy=plan.copy;
        auto owned=static_cast<Copy*>(HeapAlloc(GetProcessHeap(),0,sizeof(Copy)));
        if(!owned) return false;
        copy.group.entries=Ptr(owned->members);
        std::memcpy(owned,&copy,sizeof copy);
        Ptr address{};Group group{};
        if(manager!=current() || find(manager,target.id,address,group)!=plan.slot ||
           !swap(plan.slot,plan.original,Ptr(owned))) {
            HeapFree(GetProcessHeap(),0,owned);
            return false;
        }
        links[i]={plan.slot,plan.original,Ptr(owned)};
        return count(target.id)==target.count+1 && named(target.id,target.count);
    }
    void restore() {
        if(manager && current()==manager) for(unsigned i=0;i<std::size(links);++i) {
            auto& link=links[i];
            Ptr address{};Group group{};
            if(link.published && find(manager,targets[i].id,address,group)==link.slot &&
               address==link.published && !swap(link.slot,link.published,link.original))
                status("heron pool already changed or no longer writable");
        }
        // An asynchronous population job may still hold a snapshot. Leave
        // published data on the process heap, never in the unloaded DLL.
        for(auto& link:links) link={};
        verified=0;
    }
    void report(const char* message) {
        if(std::strcmp(info,message)==0) return;
        std::snprintf(info,sizeof info,"%s",message);
        status(info);
    }
    bool intact() const {
        for(unsigned i=0;i<std::size(targets);++i) {
            Ptr address{};Group group{};
            if(!find(manager,targets[i].id,address,group)) return false;
            const U index=targets[i].count;
            if(links[i].published && (links[i].published!=address ||
                group.count!=index+1 || !named(targets[i].id,index))) return false;
            if(!links[i].published) {
                bool found=false;
                for(U j=0;j<group.count;++j) {
                    Entry e{};
                    if(get(group.entries+j*sizeof e,e) && e.key==king && named(targets[i].id,j)) {found=true;break;}
                }
                if(!found) return false;
            }
        }
        return true;
    }
    void update(U now) {
        if(attempted && now-last<2000) return;
        last=now;attempted=true;
        const Ptr root=current();
        Ptr slots{};
        if(!root || !get(root+0x20,slots) || !slots) {
            report("Waiting for population data");
            return;
        }
        if(root!=manager || slots!=directory) {
            restore();manager=root;directory=slots;failures=0;
        }
        if(verified) {
            // Population pool readback covers kingfishers only. A robin can
            // arrive later or be replaced without changing the pool slots.
            BirdDefinition::prepare();
            if(intact()) {
                if(BirdDefinition::token && !BirdDefinition::blackbirdReady())
                    report("Waiting for robin definition");
                else std::snprintf(info,sizeof info,"%u / %zu verified",verified,std::size(targets));
                return;
            }
            restore();
        }
        // Bound allocations if native readback repeatedly rejects publication.
        if(failures>=3) {report("Readback failed / reload plugin");return;}
        Entry row{};
        if(!donor(row)) return;
        Plan plans[std::size(targets)]{};
        for(unsigned i=0;i<std::size(targets);++i) {
            if(!prepare(i,row,plans[i])) {
                char msg[48];
                std::snprintf(msg,sizeof msg,"Check failed / %08X",targets[i].id);
                report(msg);
                return;
            }
        }
        for(unsigned i=0;i<std::size(targets);++i) {
            if(!install(i,plans[i])) {
                restore();++failures;
                char msg[48];
                std::snprintf(msg,sizeof msg,"Readback failed / %08X",targets[i].id);
                report(msg);
                return;
            }
            ++verified;
        }
        failures=0;
        std::snprintf(info,sizeof info,"%u / %zu verified",verified,std::size(targets));
        char line[112];
        std::snprintf(line,sizeof line,"bird pools %u/%zu verified by native population readback",
                      verified,std::size(targets));
        status(line);
    }
};
static HeronPools heronPools;
