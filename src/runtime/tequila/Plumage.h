// VISE's Luau bridge owns the TTDB references. ASI generations exchange
// status only, never pointers or texture handles. Runs on the script thread.
struct Plumage {
    enum Source {Unknown, Serving, Offline} source{};
    bool swapped{}, indexed{}, subscribed{}, sent{}, replied{};
    U mask{}, last{}, response{};
    uint64_t cursor{};
    char message[100]{};
    bool native{},checking{},pending{},running{},tested{};
    uint64_t generation{};
    U heartbeat{},sampleTime{},models{};
    void resetNative(Source next) {
        source=next;
        generation=0;
        checking=pending=swapped=indexed=replied=false;
        mask=0;
    }
    void observeNative(std::string_view line) {
        constexpr std::string_view prefix="[gbw-textures] ";
        if(!line.starts_with(prefix)) return;
        line.remove_prefix(prefix.size());
        if(line.starts_with("standby") || line.starts_with("unloaded") ||
           line.starts_with("GBWTextures ")) {
            resetNative(line.starts_with("GBWTextures ")?Unknown:Offline);
            return;
        }
        if(line.starts_with("serving pid=")) {
            char tag[80];
            std::snprintf(tag,sizeof tag,"serving pid=%lu generation=",static_cast<unsigned long>(GetCurrentProcessId()));
            if(!line.starts_with(tag)) {resetNative(Unknown);return;}
            line.remove_prefix(std::strlen(tag));
            uint64_t gen{};
            const auto result=std::from_chars(line.data(),line.data()+line.size(),gen);
            if(!gen || result.ec!=std::errc{} || result.ptr!=line.data()+line.size()) {resetNative(Unknown);return;}
            if(gen!=generation) resetNative(Unknown);
            generation=gen;
            checking=true;
            pending=false;
        } else if(checking && line==R"(served the chunk table of data\ttdb\peds\ttdb_peds_2_3.ttpf)") {
            pending=true;
        } else if(checking && pending && line==R"(served the keys of data\ttdb\peds\ttdb_peds_2_3.ttpf)") {
            checking=pending=false;
            indexed=swapped=true;
            heartbeat=last;
            source=Serving;
        }
    }
    const char* waitReason() const {
        if(source!=Serving) return "等待原生羽色服务";
        if(!replied || mask!=0xFFFu) return "等待 12 张羽色贴图";
        return "等待四种鸟的模型注册";
    }
    bool ecology(U now) {
        if(!native) return true;
        if(!tested || now-sampleTime>=2000) {
            U valid{};
            for(U i=0;i<speciesCount;++i) {
                const auto id=species[i].hash;
                if(invoke<bool>(Stream::IS_MODEL_VALID,id) && invoke<bool>(Stream::IS_MODEL_A_PED,id))
                    valid|=1u<<i;
            }
            if(!tested || valid!=models) {
                char line[80];
                std::snprintf(line,sizeof line,"Tequila ped models=%X",valid);
                status(line);
            }
            tested=true;models=valid;sampleTime=now;
        }
        const bool ok=models==15 && generation && source==Serving && subscribed && replied &&
            mask==0xFFFu && now-response<=12000 && now-heartbeat<=15000;
        if(ok!=running) {
            running=ok;
            status(ok?"Tequila ecology enabled, 4 models and 12 textures":"Tequila ecology paused");
        }
        return ok;
    }

    static constexpr std::string_view pool=R"(data\ttdb\peds\ttdb_peds_2_3.ttpf)";
    void observe(std::string_view line) {
        if(line=="KingfisherPlumage: ready" || line=="KingfisherPlumage: stopped") {
            replied=false;
            mask=0;
            return;
        }
        if(native) return observeNative(line);
        constexpr std::string_view prefix="[vise-textures] ";
        if(!line.starts_with(prefix)) return;
        line.remove_prefix(prefix.size());
        if(line.starts_with("unloaded cleanly") || line.starts_with("standby") ||
           line.starts_with("DirectStorage hook not active") || line.starts_with("doing nothing:") ||
           line.starts_with("vise-textures ")) {
            swapped=indexed=false;
            source=line.starts_with("vise-textures ")?Unknown:Offline;
            return;
        }
        auto at=line.find(pool);
        if(at==line.npos) return;
        if(line.starts_with("status:")) {
            auto value=line.substr(at+pool.size());
            swapped=indexed=value.starts_with(": index served, table swapped,");
            source=indexed?Serving:Offline;
            return;
        }
        if(!line.ends_with(pool)) return;
        if(line.starts_with("swapped the chunk table of ")) swapped=true;
        if(line.starts_with("served the keys of ")) indexed=true;
        if(swapped && indexed) source=Serving;
    }
    static void VISE_CALL logEntry(void* p,uint64_t seq,vise_log_level_t,vise_str_view_t s) {
        auto& self=*static_cast<Plumage*>(p);
        if(self.cursor && seq>self.cursor+1) {
            if(self.native) self.resetNative(Unknown);
            self.swapped=self.indexed=false;
            self.source=Unknown;
        }
        self.cursor=seq;
        if(s.data) self.observe({s.data,s.len});
    }
    static void VISE_CALL receive(void* p,vise_str_view_t,vise_str_view_t json) {
        if(!p || !json.data || json.len<5 || json.data[0]!='"' || json.data[json.len-1]!='"') return;
        auto& self=*static_cast<Plumage*>(p);
        if(self.native) {
            if(!self.generation || self.source!=Serving) return;
            char prefix[40];
            std::snprintf(prefix,sizeof prefix,"\"%llu#",static_cast<unsigned long long>(self.generation));
            auto msg=std::string_view(json.data,json.len);
            if(!msg.starts_with(prefix) || json.len!=std::strlen(prefix)+4) return;
        } else if(json.len!=5) return;
        U bits=0;
        for(unsigned i=0;i<3;++i) {
            char ch=json.data[json.len-4+i];
            if(ch>='0' && ch<='9') bits=bits*16+ch-'0';
            else if(ch>='A' && ch<='F') bits=bits*16+ch-'A'+10;
            else return;
        }
        if(!self.replied || bits!=self.mask) {
            char line[128];
            if(self.native) std::snprintf(line,sizeof line,"plumage mask=%03X provider=serving generation=%llu",bits,
                          static_cast<unsigned long long>(self.generation));
            else std::snprintf(line,sizeof line,"plumage mask=%03X provider=%s",bits,
                          self.source==Serving?"serving":self.source==Offline?"offline":"unknown");
            status(line);
        }
        self.mask=bits;
        self.replied=true;
        self.response=self.last;
    }
    void connect(const vise_host_api_v1* h) {
        native=game::image.image_size==game::tequilaPCBytes;
        vise_handle_t handle{};
        subscribed=h && h->size>=offsetof(vise_host_api_v1,read_log)+sizeof(h->read_log) &&
            h->read_log && h->emit_event && h->subscribe_event &&
            h->subscribe_event(h->ctx,game::view("gbw:plumage"),receive,this,&handle)==VISE_OK;
        if(!subscribed) status("plumage status unavailable");
    }
    void tick(U now,const vise_host_api_v1* h,bool ready) {
        if(!subscribed || (sent && now-last<(!native && replied && source!=Unknown?5000u:1000u))) return;
        sent=true;
        last=now;
        const auto prev=source;
        uint64_t next=cursor;
        if(h->read_log(h->ctx,cursor,logEntry,this,&next)==VISE_OK) cursor=next;
        else if(native) resetNative(Unknown);
        else {source=Unknown;swapped=indexed=false;}
        if(native && source==Serving && now-heartbeat>15000) resetNative(Offline);
        if(prev!=source) {
            replied=false;
            status(source==Serving?"plumage provider serving":source==Offline?
                   "plumage provider offline, retain cached maps":"plumage provider unconfirmed");
        }
        if(replied && now-response>12000) replied=false;
        // Consume the small boot log before it rolls out of history, but
        // let the game finish setting up streaming before the first request.
        if(!ready && source==Serving) return;
        if(native) {
            char json[40];
            std::snprintf(json,sizeof json,"\"%llu\"",static_cast<unsigned long long>(source==Serving?generation:0));
            h->emit_event(h->ctx,game::view("gbw:tequila_pool"),game::view(json),0);
        } else h->emit_event(h->ctx,game::view("gbw:pool"),game::view(source==Serving?"1":"0"),0);
    }
    const char* describe(U kind) {
        if(!subscribed) return "当前接口不可用";
        if(native && source!=Serving) return "等待原生羽色服务";
        if(!replied || kind>=speciesCount) return "等待贴图脚本";
        const U m=(mask>>(3*kind))&7;
        const U n=(m&1)+((m>>1)&1)+(m>>2);
        const char* label=source==Serving?(n==3?"已加载":"加载中"):
                          source==Offline?"服务断开，上次加载":"服务待确认，上次加载";
        std::snprintf(message,sizeof message,"%s %u/3",label,n);
        return message;
    }
};
static Plumage plumage;
