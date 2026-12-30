// VISE v1.2.0, letilav0, MIT. See LICENSE-VISE.txt. Selected late-binding helpers only.
constexpr uintptr_t kRvaRawStreamerInstancePtr      = 0x07BC7FC0u; // RawStreamer* global
constexpr uintptr_t kRvaRawStreamerVtable           = 0x0631CDD0u; // RawStreamer primary vtable
constexpr uintptr_t kRvaRawIsResource               = 0x000F63B0u;
constexpr uintptr_t kRvaRawGetResourceInfo          = 0x02A89A40u;
constexpr uintptr_t kRvaPackIsResource              = 0x05523DB0u;
constexpr uintptr_t kRvaPackGetResourceInfo         = 0x04EFCA60u;
constexpr uintptr_t kRvaFiCollectionRegistryPtr     = 0x098D4B30u; // fiCollection registry global ptr
constexpr uintptr_t kRvaGetCollection               = 0x04EFC9F0u; // fiCollection::GetCollection

constexpr uintptr_t kRvaGetStreamingModuleByTypeId  = 0x055AEC90u;
constexpr uintptr_t kRvaMakeStrIndex                = 0x04D9EDB0u;
constexpr uintptr_t kRvaIsLoaded                    = 0x04E51F40u;
constexpr uintptr_t kRvaSetObjectHandle             = 0x05561790u;
constexpr uintptr_t kRvaSetResourceFlag             = 0x055AEC40u;
constexpr uintptr_t kRvaResourceFlagsPtr            = 0x0ABCC5B0u; // uint32_t*: one bit per str_index, written by SetResourceFlag

// RawStreamer / fiCollection shared virtual table byte offsets.
constexpr std::size_t kVtableOffGetEntryIndex   = 0x2A8u;
constexpr std::size_t kVtableOffGetHash32       = 0x2B0u;
constexpr std::size_t kVtableOffGetHash64       = 0x2B8u;
constexpr std::size_t kVtableOffGetFileTypeId   = 0x2C0u;
constexpr std::size_t kVtableOffIsResource      = 0x308u;
constexpr std::size_t kVtableOffGetResourceInfo = 0x318u;
constexpr std::size_t kRawStreamerProbeSlots    = 100u; // 0x320 bytes (covers through +0x318)

// strStreamingModule field & vtable byte offsets.
constexpr std::size_t kModOffBaseIndex          = 0x08u;
constexpr std::size_t kModOffPoolId             = 0x0Cu;
constexpr std::size_t kModVtableOffFindSlot     = 0x10u;
constexpr std::size_t kModVtableOffUsesHash64   = 0xC8u;
constexpr uint32_t kLookupKindHash32            = 3u;
constexpr uint32_t kLookupKindHash64            = 4u;

struct StreamingLookupKey {
    uint32_t kind; // 3 = hash32, 4 = hash64
    uint32_t pad;
    uint64_t hash;
};
static_assert(sizeof(StreamingLookupKey) == 16u, "StreamingLookupKey must be 16 bytes");

using GetEntryIndexFn         = uint16_t (*)(void* self, const char* filename);
using GetHash32Fn             = uint32_t (*)(void* self, uint32_t handle);
using GetHash64Fn             = uint64_t (*)(void* self, uint32_t handle);
using GetFileTypeIdFn         = uint32_t (*)(void* self, uint32_t handle);
using IsResourceFn            = uint8_t  (*)(void* self, uint32_t handle);
using GetResourceInfoFn       = void*    (*)(void* self, uint32_t* out_info, uint32_t handle);
using GetCollectionFn         = void*    (*)(void* registry, uint32_t handle);

using GetStreamingModuleFn    = void*    (*)(uint32_t type_id);
using ModUsesHash64Fn         = uint8_t  (*)(void* mod);
using ModFindSlotFn           = void     (*)(void* mod, uint32_t* out_local_idx, const StreamingLookupKey* key);
using MakeStrIndexFn          = uint32_t* (*)(uint32_t base_index, uint32_t* out_str_index, uint32_t local_idx);
using IsLoadedFn              = uint8_t  (*)(uint32_t str_index);
using SetObjectHandleFn       = void     (*)(uint32_t* str_index, uint32_t handle);
using SetResourceFlagFn       = void     (*)(uint32_t str_index, uint8_t is_resource);

using GetHandleFn = void (*)(uint32_t*, uint32_t);

template <typename Fn>
Fn addr_to_fn(uintptr_t addr) noexcept {
    Fn fn = nullptr;
    static_assert(sizeof(Fn) == sizeof(uintptr_t), "Function pointer size mismatch");
    std::memcpy(&fn, &addr, sizeof(fn));
    return fn;
}

ReadableRegions g_readable_regions;

RegionAnswer query_region(uintptr_t addr) noexcept {
    MEMORY_BASIC_INFORMATION mbi{};
    if (!VirtualQuery(reinterpret_cast<const void*>(addr), &mbi, sizeof(mbi))) {
        return {};
    }
    const auto base = reinterpret_cast<uintptr_t>(mbi.BaseAddress);
    return {mbi.State == MEM_COMMIT && (mbi.Protect & (PAGE_GUARD | PAGE_NOACCESS)) == 0u, base,
            base + mbi.RegionSize};
}

bool is_readable_region(uintptr_t addr, size_t bytes) noexcept {
    return g_readable_regions.check(addr, bytes, GetTickCount64(), query_region);
}

bool safe_read_bytes(uintptr_t addr, void* dst, size_t len) noexcept {
    if (!is_readable_region(addr, len)) {
        return false;
    }
#if defined(_MSC_VER)
    __try {
        std::memcpy(dst, reinterpret_cast<const void*>(addr), len);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_readable_regions.forget();
        return false;
    }
#else
    std::memcpy(dst, reinterpret_cast<const void*>(addr), len);
    return true;
#endif
}

bool safe_read_ptr(uintptr_t addr, uintptr_t& out) noexcept {
    out = 0u;
    return safe_read_bytes(addr, &out, sizeof(out));
}

template <typename Fn>
Fn vtable_slot_fn(uintptr_t vtable_addr, std::size_t byte_offset) noexcept {
    uintptr_t slot_addr = 0u;
    if (vtable_addr > std::numeric_limits<uintptr_t>::max() - byte_offset ||
        !safe_read_ptr(vtable_addr + byte_offset, slot_addr)) {
        return nullptr;
    }
    return addr_to_fn<Fn>(slot_addr);
}

bool safe_read_u32(uintptr_t addr, uint32_t& out) noexcept {
    out = 0u;
    return safe_read_bytes(addr, &out, sizeof(out));
}

bool read_verified_raw_streamer(uintptr_t game_base,
                                void*& out_instance,
                                uintptr_t& out_vtable) noexcept {
    out_instance = nullptr;
    out_vtable = 0u;
    if (game_base == 0u) {
        return false;
    }

    uintptr_t inst_addr = 0u;
    if (!safe_read_ptr(game_base + kRvaRawStreamerInstancePtr, inst_addr) || inst_addr == 0u) {
        return false;
    }

    uintptr_t observed_vt = 0u;
    const uintptr_t expected_vt = game_base + kRvaRawStreamerVtable;
    if (!safe_read_ptr(inst_addr, observed_vt) || observed_vt != expected_vt) {
        return false;
    }

    std::array<uintptr_t, kRawStreamerProbeSlots> vt_probe{};
    if (!safe_read_bytes(expected_vt, vt_probe.data(), sizeof(vt_probe))) {
        return false;
    }

    out_instance = reinterpret_cast<void*>(inst_addr);
    out_vtable = expected_vt;
    return true;
}

// Pure-POD SEH helpers (no C++ objects with destructors so MSVC __try compiles cleanly).

bool seh_bind_raw_file(void* raw_streamer,
                       uintptr_t raw_vtable,
                       const char* local_utf8_path,
                       uint16_t* out_raw_idx,
                       StreamAssetMeta* out_meta) noexcept {
    *out_raw_idx = kInvalidRawEntryIndex;
    *out_meta = StreamAssetMeta{};
    if (raw_streamer == nullptr || raw_vtable == 0u || local_utf8_path == nullptr) {
        return false;
    }

    auto fn_get_entry_idx = vtable_slot_fn<GetEntryIndexFn>(raw_vtable, kVtableOffGetEntryIndex);
    auto fn_get_hash32    = vtable_slot_fn<GetHash32Fn>(raw_vtable, kVtableOffGetHash32);
    auto fn_get_hash64    = vtable_slot_fn<GetHash64Fn>(raw_vtable, kVtableOffGetHash64);
    auto fn_get_type_id   = vtable_slot_fn<GetFileTypeIdFn>(raw_vtable, kVtableOffGetFileTypeId);
    auto fn_is_resource   = vtable_slot_fn<IsResourceFn>(raw_vtable, kVtableOffIsResource);

    if (fn_get_entry_idx == nullptr || fn_get_hash32 == nullptr ||
        fn_get_hash64 == nullptr || fn_get_type_id == nullptr || fn_is_resource == nullptr) {
        return false;
    }

#if defined(_MSC_VER)
    __try {
#endif
        const uint16_t raw_idx = fn_get_entry_idx(raw_streamer, local_utf8_path);
        *out_raw_idx = raw_idx;
        if (raw_idx == kInvalidRawEntryIndex) {
            return true;
        }
        const uint32_t raw_handle = static_cast<uint32_t>(raw_idx);
        out_meta->file_type_id = fn_get_type_id(raw_streamer, raw_handle);
        if (out_meta->file_type_id >= kInvalidFileTypeId) {
            return true;
        }
        out_meta->hash32 = fn_get_hash32(raw_streamer, raw_handle);
        out_meta->hash64 = fn_get_hash64(raw_streamer, raw_handle);
        out_meta->is_resource = (fn_is_resource(raw_streamer, raw_handle) != 0u);
        return true;
#if defined(_MSC_VER)
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        *out_raw_idx = kInvalidRawEntryIndex;
        *out_meta = StreamAssetMeta{};
        return false;
    }
#endif
}

bool seh_query_collection_asset(GetCollectionFn fn_get_collection,
                                uintptr_t game_base,
                                uint32_t handle,
                                StreamAssetMeta* out_meta,
                                bool read_resource_version = false,
                                void** out_collection = nullptr) noexcept {
    *out_meta = StreamAssetMeta{};
    if (out_collection != nullptr) {
        *out_collection = nullptr;
    }
    if (fn_get_collection == nullptr || game_base == 0u) {
        return false;
    }

    uintptr_t reg_addr = 0u;
    if (!safe_read_ptr(game_base + kRvaFiCollectionRegistryPtr, reg_addr) || reg_addr == 0u) {
        return false;
    }

#if defined(_MSC_VER)
    __try {
#endif
        void* col = fn_get_collection(reinterpret_cast<void*>(reg_addr), handle);
        if (col == nullptr) {
            return false;
        }
        uintptr_t col_vt = 0u;
        if (!safe_read_ptr(reinterpret_cast<uintptr_t>(col), col_vt) || col_vt == 0u) {
            return false;
        }
        auto fn_get_type_id = vtable_slot_fn<GetFileTypeIdFn>(col_vt, kVtableOffGetFileTypeId);
        auto fn_get_hash32  = vtable_slot_fn<GetHash32Fn>(col_vt, kVtableOffGetHash32);
        auto fn_get_hash64  = vtable_slot_fn<GetHash64Fn>(col_vt, kVtableOffGetHash64);
        if (fn_get_type_id == nullptr || fn_get_hash32 == nullptr || fn_get_hash64 == nullptr) {
            return false;
        }

        const uint32_t type_id = fn_get_type_id(col, handle);
        if (type_id >= kInvalidFileTypeId) {
            return false;
        }
        out_meta->file_type_id = type_id;
        out_meta->hash32 = fn_get_hash32(col, handle);
        out_meta->hash64 = fn_get_hash64(col, handle);
        if (read_resource_version) {
            const bool packfile = (handle >> 16u) != 0u;
            const auto fn_is_resource = vtable_slot_fn<IsResourceFn>(col_vt, kVtableOffIsResource);
            const auto fn_resource_info = vtable_slot_fn<GetResourceInfoFn>(
                col_vt, kVtableOffGetResourceInfo);
            const auto expected_is_resource = addr_to_fn<IsResourceFn>(
                game_base + (packfile ? kRvaPackIsResource : kRvaRawIsResource));
            const auto expected_resource_info = addr_to_fn<GetResourceInfoFn>(
                game_base + (packfile ? kRvaPackGetResourceInfo : kRvaRawGetResourceInfo));
            if (fn_is_resource != expected_is_resource || fn_resource_info != expected_resource_info) {
                return false;
            }
            if (fn_is_resource(col, handle) != 0u) {
                uint32_t info[2]{};
                fn_resource_info(col, info, handle);
                // RegisterStreamingFile takes the high and low version nibbles
                // from the virtual and physical size words respectively.
                out_meta->is_resource = (info[0] & 0x7FFFFFF0u) != 0u;
                out_meta->resource_version = ((info[0] & 0xFu) << 4u) | (info[1] & 0xFu);
            }
        }
        if (out_collection != nullptr) {
            *out_collection = col;
        }
        return true;
#if defined(_MSC_VER)
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        *out_meta = StreamAssetMeta{};
        return false;
    }
#endif
}

bool seh_find_existing_slot(GetStreamingModuleFn fn_get_module,
                            MakeStrIndexFn fn_make_str_index,
                            uint32_t file_type_id,
                            uint32_t hash32,
                            uint64_t hash64,
                            uint32_t* out_local_idx,
                            uint32_t* out_str_index) noexcept {
    *out_local_idx = kInvalidLocalSlot;
    *out_str_index = kInvalidStrIndex;
    if (fn_get_module == nullptr || fn_make_str_index == nullptr) {
        return false;
    }

#if defined(_MSC_VER)
    __try {
#endif
        void* mod = fn_get_module(file_type_id);
        if (mod == nullptr) {
            return false;
        }
        const uintptr_t mod_addr = reinterpret_cast<uintptr_t>(mod);
        uintptr_t mod_vt = 0u;
        uint32_t base_index = 0u;
        if (!safe_read_ptr(mod_addr, mod_vt) || mod_vt == 0u ||
            !safe_read_u32(mod_addr + kModOffBaseIndex, base_index)) {
            return false;
        }

        auto fn_uses_hash64 = vtable_slot_fn<ModUsesHash64Fn>(mod_vt, kModVtableOffUsesHash64);
        auto fn_find_slot   = vtable_slot_fn<ModFindSlotFn>(mod_vt, kModVtableOffFindSlot);
        if (fn_uses_hash64 == nullptr || fn_find_slot == nullptr) {
            return false;
        }

        const uint8_t uses_hash64 = fn_uses_hash64(mod);
        StreamingLookupKey key{};
        if (uses_hash64 != 0u) {
            key.kind = kLookupKindHash64;
            key.pad = 0u;
            key.hash = hash64;
        } else {
            key.kind = kLookupKindHash32;
            key.pad = 0u;
            key.hash = static_cast<uint64_t>(hash32);
        }

        uint32_t local_idx = kInvalidLocalSlot;
        fn_find_slot(mod, &local_idx, &key);
        *out_local_idx = local_idx;

        if (local_idx != kInvalidLocalSlot) {
            uint32_t str_index = kInvalidStrIndex;
            (void)fn_make_str_index(base_index, &str_index, local_idx);
            *out_str_index = str_index;
        }
        return true;
#if defined(_MSC_VER)
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        *out_local_idx = kInvalidLocalSlot;
        *out_str_index = kInvalidStrIndex;
        return false;
    }
#endif
}

bool seh_check_is_loaded(IsLoadedFn fn_is_loaded,
                         uint32_t str_index,
                         bool* out_loaded) noexcept {
    *out_loaded = true; // Fail closed: never risk mutating an asset if check fails
    if (fn_is_loaded == nullptr) {
        return false;
    }
#if defined(_MSC_VER)
    __try {
#endif
        *out_loaded = (fn_is_loaded(str_index) != 0u);
        return true;
#if defined(_MSC_VER)
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        *out_loaded = true;
        return false;
    }
#endif
}

// The bit SetResourceFlag writes. An unreadable one counts as set, so a raw file
// never takes the place of what may be a resource.
bool slot_is_resource(uintptr_t game_base, uint32_t str_index) noexcept {
    const uint32_t bit = str_index & 0x0FFFFFFFu;
    uintptr_t flags = 0u;
    uint32_t word = 0u;
    if (!safe_read_bytes(game_base + kRvaResourceFlagsPtr, &flags, sizeof(flags)) || flags == 0u ||
        !safe_read_bytes(flags + static_cast<uintptr_t>(bit >> 5u) * sizeof(word), &word, sizeof(word))) {
        return true;
    }
    return ((word >> (bit & 31u)) & 1u) != 0u;
}

bool seh_replace_object_handle(SetObjectHandleFn fn_set_handle,
                               SetResourceFlagFn fn_set_resource,
                               uint32_t str_index,
                               uint32_t raw_handle,
                               uint8_t is_resource) noexcept {
    if (fn_set_handle == nullptr || fn_set_resource == nullptr) {
        return false;
    }
#if defined(_MSC_VER)
    __try {
#endif
        uint32_t idx_copy = str_index;
        fn_set_handle(&idx_copy, raw_handle);
        fn_set_resource(str_index, is_resource);
        return true;
#if defined(_MSC_VER)
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
#endif
}
