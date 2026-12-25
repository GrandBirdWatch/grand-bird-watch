// Only ask VISE to reload our own SDK plugin. Reloading all eligible modules
// tears down the game's open texture pool, including other mods' textures.
struct HotReload {
    using Request=int(VISE_CALL*)(const char*);
    static Request resolve() {
        const auto core=GetModuleHandleW(L"vise_core.dll");
        return core?reinterpret_cast<Request>(GetProcAddress(core,"vise_core_reload_plugin")):nullptr;
    }
    enum Phase {Running,Draining,Waiting} phase{};
    U since{},frames{};
    bool tick(Controller& c,shore::Map& map,U now,bool ready,bool requested,Request queue) {
        if(phase==Running) {
            if(!requested) return false;
            if(!queue || !ready || c.cleanup.busy || !c.jobs.empty() || c.pending.waiting || c.wormJob.waiting || c.refresh.busy()) {
                c.feedback=queue?"请等待生成和清理完成":"当前无法单独重载";
                status(c.feedback);
                return false;
            }
            phase=Draining; since=now; frames=0;
            c.locator.off();
            c.whistle.stop(); c.thrush.stop(); c.song.stop();
            shore::mapMode.store(0); map.update(now,false,{});
            c.preview.clear();
            c.checks.clear();
            if(c.mode!=Mode::Idle) c.finish(now,"Ending hunt for GBW reload");
            c.wormTick(now,false);
            for(auto& b:c.flock) {
                const bool ours=matchesBird(b.e,b.kind) && !ENTITY::IS_ENTITY_ATTACHED(b.e) && !PED::IS_PED_A_PLAYER(b.e);
                b.flight.stop(ours?b.e:Entity{});
                b.outfit.clear();
                if(ours) Preview::remove(b.e,b.kind);
                b.release();
            }
            c.flock.clear();
            for(const auto& b:c.flight.birds)
                if(b.own && matchesBird(b.e,0) && !ENTITY::IS_ENTITY_ATTACHED(b.e) && !PED::IS_PED_A_PLAYER(b.e))
                    Preview::remove(b.e);
            c.flight.birds.clear();
            if(c.flight.restRequested) {
                invoke<void>(Stream::REMOVE_ANIM_DICT,rest.dict);
                invoke<void>(Stream::REMOVE_ANIM_DICT,clips::Perch[1].dict);
                c.flight.restRequested=false;
            }
            if(c.flight.deathRequested) {
                invoke<void>(Stream::REMOVE_ANIM_DICT,clips::Death[0].dict);
                c.flight.deathRequested=false;
            }
            c.feedback="正在结束鸟类任务";
            return true;
        }
        if(phase==Draining && (++frames<4 || now-since<250)) return true;
        if(phase==Waiting && now-since<5000) return true;
        if(phase==Draining && queue && queue("Kingfisher.asi")) {
            phase=Waiting; since=now;
            c.feedback="已请求重载观鸟模组";
            status(c.feedback);
            return true;
        }
        phase=Running;
        c.feedback="重载失败，请查看日志";
        status(c.feedback);
        return false;
    }
};
