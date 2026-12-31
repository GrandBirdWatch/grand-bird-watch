#pragma once
#include "Bindings.h"
#include <cstdio>
#include <initializer_list>


namespace game {
inline vise_target_image_info_v1 image{};
// Both VISE hosts expose the same 1.0.2.1 title span. Native LMB 0.9.1
// appends its own sections. Never treat those sections as title data.
inline constexpr uint64_t titleBytes = 0x0b06d000u;
inline constexpr uint64_t tequilaPCBytes = 0x0b073000u;
inline constexpr uint64_t lmb091Bytes = 0x0b545000u;
inline bool supportedImage() {
    if (!image.base_address || image.coff_timestamp != 0x6af783d4u) return false;
#ifdef GBW_TEQUILA_NATIVE
    if (image.image_size == tequilaPCBytes) return true;
#endif
    return image.image_size == titleBytes || image.image_size == lmb091Bytes;
}
inline vise_str_view_t view(const char *s) { return {s, std::strlen(s)}; }

inline bool available(const char *feature) {
    int32_t present{};
    return host->query_capability(host->ctx, view(feature), &present) == VISE_OK && present;
}

template<void (*run)()> void VISE_CALL script(void *) { run(); }

inline vise_status_t start(const vise_host_api_v1 *api, vise_plugin_info_v1 *info,
                           const char *name, const char *version,
                           std::initializer_list<vise_script_fn> scripts,
                           vise_key_fn keyboard = nullptr, bool needsHooks = true) {
    if (!vise_host_compatible(api))
        return VISE_ERR_ABI_MISMATCH;
    if (!info || !api->query_capability || !api->target_image || !api->register_script ||
        !api->script_wait || !api->is_menu_open || !api->invoke_native || !api->log)
        return VISE_ERR_INVALID_ARG;
    host = api;
    *info = {sizeof(*info), VISE_ABI_MAJOR, VISE_ABI_MINOR, view(name), view(version), view("Kingfisher contributors")};
    if (!available("fibers") || !available("natives") ||
        (needsHooks && (!api->register_hook || !api->unregister_hook || !available("hooks"))) ||
        (keyboard && (!api->register_key || !available("keyboard"))))
        return VISE_ERR_NOT_SUPPORTED;
    image.size = sizeof image;
    if (api->target_image(api->ctx, &image) != VISE_OK || !supportedImage())
        return VISE_ERR_NOT_SUPPORTED;

    // VISE owns registrations, including rollback on a failed init.
    vise_handle_t handle{};
    for (auto run : scripts) {
        auto status = api->register_script(api->ctx, run, nullptr, &handle);
        if (status != VISE_OK)
            return status;
    }
    return keyboard ? api->register_key(api->ctx, keyboard, nullptr, &handle) : VISE_OK;
}
} // namespace game

inline void logLine(const char *message) {
    if (game::host)
        game::host->log(game::host->ctx, VISE_LOG_INFO, game::view(message));
}
inline void scriptWait(unsigned ms) {
    game::host->script_wait(game::host->ctx, ms);
}
inline void *getGameImage(size_t *bytes) {
    *bytes = game::supportedImage() ? game::titleBytes : 0;
    return reinterpret_cast<void *>(game::image.base_address);
}
inline uint32_t getGameVersion() { return game::image.coff_timestamp; }
inline bool memRead(const void *p, void *out, size_t n) {
    SIZE_T copied{};
    return p && ReadProcessMemory(GetCurrentProcess(), p, out, n, &copied) && copied == n;
}
inline bool memWrite(void *p, const void *src, size_t n) {
    SIZE_T copied{};
    return p && WriteProcessMemory(GetCurrentProcess(), p, src, n, &copied) && copied == n;
}

// Call sites use positive tokens to roll back a partially installed group.
// Keep the full VISE handle (including its generation) for each token.
namespace game {
inline vise_handle_t hooks[96]{};
}
inline int hookInstall(void *target, void *detour, void **original,
                       const void *expected, size_t length) {
    const auto rva = uintptr_t(target) - game::image.base_address;
    if (!game::supportedImage() || rva >= game::titleBytes || !length ||
        length > VISE_HOOK_MAX_EXPECTED_BYTES || length > game::titleBytes - rva)
        return 0;
    vise_hook_desc_v1 desc{sizeof desc, 0, rva, detour, original, static_cast<const uint8_t *>(expected), uint32_t(length), 0};
    int token = 0;
    for (auto &handle : game::hooks) {
        ++token;
        if (vise_handle_valid(handle))
            continue;
        auto status = game::host->register_hook(game::host->ctx, &desc, &handle);
        if (status == VISE_OK)
            return token;
        char msg[100];
        snprintf(msg, sizeof msg, "VISE hook +0x%llx: %s", (unsigned long long)rva, vise_status_name(status));
        logLine(msg);
        return 0;
    }
    return 0;
}
inline void hookRemove(int token) {
    if (token <= 0 || size_t(token) > sizeof game::hooks / sizeof *game::hooks)
        return;
    auto &handle = game::hooks[token - 1];
    if (vise_handle_valid(handle) && game::host->unregister_hook(game::host->ctx, handle) == VISE_OK)
        handle = {};
}
