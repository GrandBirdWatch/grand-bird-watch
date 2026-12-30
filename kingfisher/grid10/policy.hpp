#pragma once
#include "stream_index.hpp"
namespace gbw {
using namespace vise_vfs;
constexpr uint32_t type=11u, titleKey=0x35659497u;
constexpr uint64_t titleKey64=0xbb07e51b07f62c2dull;
constexpr const char* filename="progressdataset_core_kf_w94sfza.zmt";
constexpr const char* version="1.1.0+tequila.10";
enum Result : int {
    Waiting, Busy, Bound, Existing, Verified, NotReady, Unsupported, Resource,
    Foreign, BadAsset, Missing, Changed, Refused, ReadbackFailed, Loaded, Fault
};
inline const char* state_name(Result s) {
    constexpr const char* labels[]={"waiting","skipped_loaded","submitted","already_ours",
        "verified","catalog_not_ready","unsupported","resource_or_unreadable",
        "foreign_owner","wrong_raw_asset","stock_slot_absent","slot_changed",
        "setter_failed","readback_failed","loaded","guarded_fault"};
    return labels[s];
}
inline bool pending(Result s) {return s==Waiting || s==Busy || s==NotReady || s==Missing || s==Bound || s==Existing;}
struct State {
    uint32_t index=kInvalidStrIndex;
    uint16_t raw=kInvalidRawEntryIndex;
    bool submitted=false;
};
inline bool raw_valid(uint16_t raw,const StreamAssetMeta& m){
    return raw!=kInvalidRawEntryIndex && m.file_type_id==type && m.hash32==titleKey && !m.is_resource;
}
// VISE's GetStreamingModule(type=11) returns a module with a base index,
// a 6-bit pool id and capacity. Its FindSlot returns (pool<<22)|local.
// MakeStrIndex discards the pool tag; validate it separately and give the
// existing policy only a checked, untagged slot. No new slot is allowed.
inline bool split_slot(uint32_t packed,uint32_t pool,uint32_t origin,uint32_t count,
                       uint32_t stream,uint32_t& local) noexcept {
    local=kInvalidLocalSlot;
    if(packed==kInvalidLocalSlot && stream==kInvalidStrIndex) return true;
    const uint32_t n=packed&kInvalidLocalSlot;
    if(pool>63u || packed>>22!=pool || n==kInvalidLocalSlot || !count ||
       count>kInvalidLocalSlot || n>=count || !valid_stream_index(origin) ||
       !valid_stream_index(stream) || uint64_t(origin)+n!=stream) return false;
    local=n;
    return true;
}
// Uses the same policy for the live title callback and the synthetic fixture.
// Never register a new entry. A successful write must be followed by a separate
// fresh lookup and handle readback. Do not write twice, even on failure.
template<class Backend> Result attempt(Backend& b,State& s) {
    if(!b.compatible()) return Unsupported;
    uint32_t local=kInvalidLocalSlot, index=kInvalidStrIndex;
    if(!b.lookup(local,index)) return s.submitted ? ReadbackFailed : NotReady;
    if(local>=kInvalidLocalSlot || !valid_stream_index(index)) return s.submitted ? ReadbackFailed : Missing;
    if(b.resource(index)) return Resource;
    uint32_t owner=UINT32_MAX;
    if(!b.owner(index,owner)) return s.submitted ? ReadbackFailed : NotReady;
    if(s.submitted) {
        if(index!=s.index || owner!=s.raw || !b.known_raw(owner)) return ReadbackFailed;
        return Verified;
    }
    bool loaded=true;
    if(!b.is_loaded(index,loaded)) return Busy;
    if((owner>>16)!=0u){
        if(loaded || plan_stream_sync(local,index,loaded).action!=StreamSyncAction::ReplaceLate) return Busy;
        if(!b.is_target_archive(owner)) return Foreign;
    } else if(!b.known_raw(owner)) return Foreign;
    StreamAssetMeta candidate{};
    uint16_t raw=kInvalidRawEntryIndex;
    if(!b.bind(raw,candidate)) return NotReady;
    if(!raw_valid(raw,candidate)) return BadAsset;
    if((owner>>16)==0u && owner!=raw) return Foreign;
    uint32_t again=UINT32_MAX, sameLocal=kInvalidLocalSlot, sameIndex=kInvalidStrIndex;
    if(!b.lookup(sameLocal,sameIndex) || local!=sameLocal || index!=sameIndex ||
       !b.owner(index,again) || again!=owner || b.resource(index)) return Changed;
    if(owner!=raw && (!b.is_loaded(index,loaded) || loaded)) return Busy;
    s.index=index;
    s.raw=raw;
    s.submitted=true;
    if(owner==raw) return Existing;
    return b.replace(index,raw) ? Bound : Refused;
}

// Only after the initial full readback succeeded. Idle observations bypass
// lookup, resource flags and fiCollection metadata entirely. Those paths
// refresh ReadableRegions after 10 s and can walk a very large heap.
constexpr uint64_t observationMs=1000;
template<class Backend> Result observe(Backend& b,State& s) {
    if(!s.submitted || !valid_stream_index(s.index) || s.raw==kInvalidRawEntryIndex)
        return ReadbackFailed;
    uint32_t owner=UINT32_MAX;
    bool loaded=false;
    if(!b.owner(s.index,owner) || owner!=s.raw || !b.is_loaded(s.index,loaded))
        return ReadbackFailed;
    if(!loaded) return Verified;
    // A positive bit is a hint. Confirm identity and residency together
    // once. This branch cannot bind or set anything (submitted is true).
    Result checked=attempt(b,s);
    if(checked!=Verified) return checked;
    return b.is_loaded(s.index,loaded) && loaded ? Loaded : ReadbackFailed;
}
}
