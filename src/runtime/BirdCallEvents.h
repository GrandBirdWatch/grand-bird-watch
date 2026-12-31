#pragma once
// Included inside kf after Controller. Bird ID reads three 40-byte records
// on gbw:bird_calls_7. Only the wire format is fixed across controller builds.
struct BirdCallEvents {
    struct Packet {
        struct {
            Entity caller;
            U started, reserved[2], notes, unused, voice;
        } kingfisher;
        struct {
            Entity source;
            U voice, playing, since, reserved[2], take;
        } blackbird;
        struct {
            Entity source;
            float x,y,z;
            U reserved, playing, since;
        } nightjar;
    };
    static_assert(sizeof(Packet)==120 && sizeof(Entity)==16 && sizeof(U)==4);
    static_assert(U(Voice::Call)==0 && U(Voice::Sing)==1 && U(Voice::Blackbird)==3 && U(Voice::Alarm)==4);
    static constexpr char channel[]="gbw:bird_calls_7";
    static bool available(const vise_host_api_v1* host) {
        return host && host->size>=offsetof(vise_host_api_v1,emit_event)+sizeof(host->emit_event)
            && host->emit_event;
    }
    static void encode(const Controller& c,char (&json)[243]) {
        Packet packet{};
        const auto& w=c.whistle;
        const auto& b=c.thrush;
        const auto& n=c.song;
        if(w.caller.valid()) packet.kingfisher={w.caller,w.started,{},w.notes,0,U(w.voice)};
        if(b.playing) packet.blackbird={b.source,U(b.voice),1,b.since,{},b.take};
        if(n.playing) packet.nightjar={n.source,n.at.x,n.at.y,n.at.z,0,1,n.since};
        const auto* bytes=reinterpret_cast<const unsigned char*>(&packet);
        constexpr char hex[]="0123456789abcdef";
        json[0]='"';
        for(U i=0;i<sizeof packet;++i) {
            json[2*i+1]=hex[bytes[i]>>4];
            json[2*i+2]=hex[bytes[i]&15];
        }
        json[241]='"';json[242]=0;
    }

    U last{},wall{};
    bool connected{},sounding{};
    void tick(const Controller& c,U now,const vise_host_api_v1* host) {
        if(!available(host)) return;
        const bool active=c.whistle.caller.valid() || c.thrush.playing || c.song.playing;
        // Keep the subscription alive even while the game clock is paused.
        const U clock=U(GetTickCount64());
        if(connected && active==sounding && now-last<(active?80u:1000u) && clock-wall<1000u) return;
        char json[243];
        if(active) encode(c,json);
        // A silent but connected source leaves the last unconsumed call intact.
        if(host->emit_event(host->ctx,game::view(channel),game::view(active?json:"true"),0)!=VISE_OK) return;
        if(!connected) status("Bird ID voice source ready gbw:bird_calls_7");
        last=now;wall=clock;connected=true;sounding=active;
    }
    void shutdown(const vise_host_api_v1* host) {
        if(connected && available(host))
            host->emit_event(host->ctx,game::view(channel),game::view("false"),0);
        *this={};
    }
};
static BirdCallEvents birdCallEvents;
