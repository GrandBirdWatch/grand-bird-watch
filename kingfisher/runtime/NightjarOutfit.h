// One per nightjar. Drive and clear only on the script thread.
struct NightjarOutfit {
    static constexpr uint64_t requestModelOutfit=0x564953454D4F5231ull; // VISE::_REQUEST_MODEL_OUTFIT
    // kitped_definitions.zmt uses the first word of each row as a selector.
    // kit0 and kit1 share the skeleton but switch both body and eye materials.
    static constexpr U awake=0x31979dc0u, asleep=0x3f4d392bu;
    Entity owner{},request{}; // VISE carries the 12-byte request in two VM cells.
    U target{},since{};
    bool applied{},cooling{};

    void release() {
        if(request.valid()) invoke<void>(N::MISC::_RELEASE_OUTFIT_REQUEST,request);
        request={};
    }
    void clear() {
        release();
        *this={};
    }
    void retry(U now,const char* reason) {
        release();
        since=now;
        cooling=true;
        char text[112];
        std::snprintf(text,sizeof text,"Nightjar %s outfit %s, retry in 5 s",
                      target==asleep?"sleep":"awake",reason);
        status(text);
    }
    void update(Entity bird,bool sleep,U now) {
        const U selector=sleep?asleep:awake;
        if(!bird.valid()) {clear();return;}
        if(owner!=bird || target!=selector) {
            clear();
            owner=bird;
            target=selector;
        }
        if(applied || (cooling && now-since<5000)) return;
        if(!request.valid()) {
            if(!matchesBird(bird,3)) {clear();return;}
            cooling=false;
            since=now;
            request=invoke<Entity>(requestModelOutfit,species[3].hash,target);
            if(!request.valid()) {retry(now,"refused");return;}
        }
        if(now-since>=6000) {retry(now,"timed out");return;}
        if(!invoke<bool>(N::MISC::_HAS_OUTFIT_REQUEST_LOADED,request)) return;
        if(!matchesBird(bird,3)) {clear();return;}
        if(!invoke<bool>(N::PED::IS_PED_READY_TO_RENDER,bird)) return;
        if(!invoke<bool>(N::INVENTORY::_APPLY_INVENTORY_ITEM_TO_PED,bird,request,false)) {
            retry(now,"apply failed");
            return;
        }
        release();
        applied=true;
    }
};
