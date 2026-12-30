// VISE shutdown runs after the script has stopped. Natives are unavailable
// then, and DeleteFiber does not unwind local C++ containers. Keep containers
// owned by this generation, and hand only outstanding cleanup to the next
// script tick. The ordinary GBW-only reload has already drained its resources.
struct ScriptResources {
    Controller c;
    shore::Map map;
};
static std::unique_ptr<ScriptResources> scriptResources;

namespace reload {
using Task=vise_menu::scarlett::AsyncEntityTask;
struct Item {
    Controller::RetiredTest bird{};
    Entity outfit{};
    Task task{};
    bool spawning{};
};
struct Receipt {
    // No DLL pointers, native callbacks or C++ containers.
    // AsyncEntityTask is copied in the same way as VISE retire_async_entity_task.
    static constexpr uint64_t magic=0x314C455257424747ull;
    uint64_t tag{};
    U pid{},size{},count{},dictionaries{},canvas{};
    bool markers{},pinned{};
    Entity fish{},subject{},worm{};
    PendingFish fishJob{};
    PendingProp<earthworm> wormJob{};
    U dicts[512]{};
    Item items[512]{};

    bool capture(const Controller& c,const shore::Map& map) {
        const auto& a=c.cleanup;
        const size_t total=c.jobs.size()+c.flock.size()+a.birds.size()+1+
            std::count_if(c.flight.birds.begin(),c.flight.birds.end(),[](const auto& b){return b.own;});
        if(total>std::size(items)) return false;
        auto keep=[&](U key) {
            if(dictionaries<std::size(dicts)) dicts[dictionaries]=key;
            ++dictionaries;
        };
        for(U key:a.dictionaries) keep(key);
        if(a.releaseHunt || c.requested) for(auto m:motions) keep(m.dict);
        if(c.flight.restRequested) {keep(rest.dict);keep(clips::Perch[1].dict);}
        if(c.flight.deathRequested) keep(clips::Death[0].dict);
        const auto& p=c.preview;
        if(previewEntity.valid() || p.clip.dict || p.outfit.request.valid())
            items[count++]={{previewEntity,p.kind,p.clip,true},p.outfit.request};
        for(const auto& b:c.flock) {
            const bool flying=b.flight.active;
            if(flying) for(auto m:Controller::BirdTransit::assets) keep(m.dict);
            items[count++]={{b.e,b.kind,flying?b.flight.current():b.motion,!flying},b.outfit.request};
        }
        for(const auto& b:c.flight.birds) if(b.own)
            items[count++].bird={b.e,0,b.e==c.subject?c.activeClip:b.home?b.idle:Motion{}};
        for(const auto& b:a.birds) items[count++].bird=b;
        for(const auto& job:c.jobs) {
            auto& item=items[count++];
            item.spawning=true;item.bird.kind=job.kind;item.task=job.task;
        }
        if(dictionaries>std::size(dicts)) return false;
        fish=c.fish;subject=c.subject;worm=c.worm;pinned=c.pinRequested;
        fishJob=c.pending;wormJob=c.wormJob;
        markers=map.mode!=0;
        canvas=shore::liveCanvas?shore::liveCanvas:shore::retiredCanvas.load();
        pid=GetCurrentProcessId();size=sizeof(*this);tag=magic;
        return true;
    }
    bool valid() const {
        if(tag!=magic || pid!=GetCurrentProcessId() || size!=sizeof(*this) ||
           count>std::size(items) || dictionaries>std::size(dicts)) return false;
        auto taskOk=[](const Task& t) {
            return !t.active?!t.strong_handle:!t.is_item_task && t.strong_handle &&
                U(t.holder[0])==t.strong_handle && t.tls_slot>=-1 && t.tls_slot<128;
        };
        for(U i=0;i<count;++i) if(items[i].bird.kind>=speciesCount ||
                                  !taskOk(items[i].task)) return false;
        if(!taskOk(fishJob.task) || !taskOk(wormJob.task)) return false;
        return true;
    }
    bool needed() const {
        return count || dictionaries || canvas || markers || fish.valid() || worm.valid() ||
               fishJob.waiting || wormJob.waiting;
    }
    void recover(Controller& c,shore::Map& map,U now) const {
        if(canvas) shore::retiredCanvas.store(canvas); // consumed on the HUD thread
        if(markers) {map.mode=1;map.update(now,false,{});}
        auto& a=c.cleanup;
        a.busy=a.all=true;a.since=now;
        a.dictionaries.assign(dicts,dicts+dictionaries);
        if(pinned && bait(fish) && matchesBird(subject,0) &&
           invoke<bool>(Ent::IS_ENTITY_ATTACHED_TO_ENTITY,fish,subject))
            invoke<void>(Ent::DETACH_ENTITY,fish,false,false);
        discard(fish);discard(worm,earthworm);
        c.pending=fishJob;c.wormJob=wormJob;
        a.waitFish=c.pending.waiting;a.waitWorm=c.wormJob.waiting;
        for(U i=0;i<count;++i) {
            const auto& item=items[i];
            auto b=item.bird;
            if(item.spawning) {
                // The previous generation already requested this model.
                // Normal cancellation polls a pinned task to completion and
                // drops one streaming reference per species on the last job.
                c.jobs.emplace_back();
                auto& j=c.jobs.back();
                j.kind=b.kind;j.task=item.task;j.previewTicket=~0u;
                continue;
            }
            if(item.outfit.valid()) invoke<void>(N::MISC::_RELEASE_OUTFIT_REQUEST,item.outfit);
            if(!Controller::safeTest(b.e,b.kind) || (invoke<bool>(Ent::IS_ENTITY_A_MISSION_ENTITY,b.e) &&
               !invoke<bool>(Ent::DOES_ENTITY_BELONG_TO_THIS_SCRIPT,b.e))) {
                if(b.release && b.clip.dict) a.dictionaries.push_back(b.clip.dict);
                continue;
            }
            if(b.deleted) {b.since=now;a.birds.push_back(b);}
            else if(ENTITY::IS_ENTITY_DEAD(b.e)) {
                LowFlight::relinquish(b.e);
                if(b.release && b.clip.dict) a.dictionaries.push_back(b.clip.dict);
            } else c.retireTest(b.e,b.kind,b.clip,now,b.release);
        }
        status("Recovering GBW resources left by external reload");
    }
};
static_assert(std::is_trivially_copyable_v<Receipt>);

// A private, unnamed, non-inheritable page-file mapping, held only across
// VISE's serialized stop/start. Its kernel handle is local to this process.
// Never persist a receipt to disk or use it across processes.
static bool handoff(ScriptResources& state,bool saving,U now=0) {
    char key[64],value[32]{};
    std::snprintf(key,sizeof key,"GBW_RELOAD_V1_%lu",GetCurrentProcessId());
    const auto len=GetEnvironmentVariableA(key,value,sizeof value);
    if(len>=sizeof value) return false;
    HANDLE h{};
    if(saving) {
        if(len) return false;
        h=CreateFileMappingW(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,sizeof(Receipt),nullptr);
    } else {
        if(!len) return true;
        char* end{};
        const auto handle=std::strtoull(value,&end,16);
        if(!handle || *end) return false;
        h=reinterpret_cast<HANDLE>(uintptr_t(handle));
    }
    if(!h) return false;
    auto* view=static_cast<Receipt*>(MapViewOfFile(h,FILE_MAP_WRITE,0,0,sizeof(Receipt)));
    bool ok=false,close=saving;
    if(view) {
        if(saving) {
            new(view) Receipt{};
            ok=view->capture(state.c,state.map) && view->valid();
            if(ok && view->needed()) {
                std::snprintf(value,sizeof value,"%llx",static_cast<unsigned long long>(uintptr_t(h)));
                ok=SetEnvironmentVariableA(key,value)!=0;
                close=!ok;
            }
        } else if(view->valid() && SetEnvironmentVariableA(key,nullptr)) {
            view->tag=0;
            view->recover(state.c,state.map,now);
            ok=close=true;
        }
        UnmapViewOfFile(view);
    }
    if(close) CloseHandle(h);
    return ok;
}
static void shutdown() {
    if(!scriptResources) return;
    if(!handoff(*scriptResources,true)) status("GBW outstanding resources could not be handed off");
    scriptResources.reset();
    shore::Map::hide();
}
}
