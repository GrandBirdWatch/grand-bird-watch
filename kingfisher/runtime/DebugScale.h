// GTA VI 1.0.2.1. Read the model registry on the script thread. The game's
// ped factory copies Scale from this record when creating a new instance.
struct DebugScale {
    using Ptr=uintptr_t;
    static constexpr Ptr table=0x76d5cd0, pool=0x76d5c98;
    bool enabled=false;
    Ptr owned{};
    ULONGLONG next{};
    template<class T> static T read(Ptr p) {
        T value{};
        if(p<0x10000 || p>0x7fffffffffffULL-sizeof(T) ||
           !memRead(reinterpret_cast<const void*>(p),&value,sizeof value)) return {};
        return value;
    }
    static Ptr field() {
        const Ptr base=game::image.base_address;
        if(!base || game::image.image_size!=184995840 || getGameVersion()!=1794606036u ||
           read<U>(base+table+4)!=10007 || read<U>(base+pool+8)!=8) return 0;
        const Ptr bucket=base+table+8+(model%10007)*88;
        const U count=read<U>(bucket+4);
        const Ptr keys=read<Ptr>(bucket+8),ids=read<Ptr>(bucket+24);
        if(!keys || !ids || count>1024 || read<U>(bucket+36)) return 0;
        for(U i=0;i<count;++i) {
            if(read<uint64_t>(keys+i*8)!=model) continue;
            const U index=read<U>(ids+i*4)&0x3fffff;
            const Ptr bits=read<Ptr>(base+pool+40),entries=read<Ptr>(base+pool);
            if(!entries || !bits || index==0x3fffff ||
               !(read<uint8_t>(bits+index/8)&(1u<<(index%8)))) return 0;
            const Ptr p=read<Ptr>(entries+8*index);
            if(!p || read<Ptr>(p)!=base+0x65053a0 || read<uint64_t>(p+0x60)!=model ||
               read<U>(p+0x68)!=0xe8649257 || read<U>(p+0x218)!=0xab3ffdff ||
               read<uint64_t>(p+0x220)!=model || read<float>(p+0x1d0)!=.05f) return 0;
            return p+0x1cc;
        }
        return 0;
    }
    void sync(bool immediate=false) {
        const auto now=GetTickCount64();
        if(!immediate && (now<next || (!enabled && !owned))) return;
        next=now+1500;
        const Ptr p=field();
        if(!p) return;
        if(p!=owned) owned=0;
        if(enabled==bool(owned)) return;
        const float before=enabled?1.f:10.f, after=enabled?10.f:1.f;
        if(read<float>(p)!=before) return;
        if(!memWrite(reinterpret_cast<void*>(p),&after,sizeof after) || read<float>(p)!=after) {
            status("model scale update failed");return;
        }
        owned=enabled?p:0;
        status(enabled?"model Scale=10 verified for new kingfishers":"model Scale=1 restored");
    }
    void shutdown() {enabled=false;sync(true);}
};
static DebugScale debugScale;
