#pragma once
#include "Runtime.h"

// Resolve the title TLS slot used by VISE. See THIRD_PARTY.md.
namespace birdTls {
using Ptr = uintptr_t;
using HolderFn = void (*)(void *, void *);
constexpr Ptr pinRva = 0x381a110, releaseRva = 0x205d410;
template<typename T> bool read(Ptr addr, T &out) {
    return addr >= 0x10000 && addr <= 0x7fffffffffffULL - sizeof out &&
           memRead(reinterpret_cast<const void *>(addr), &out, sizeof out);
}

// The runner replaces the game's GS:[58h] read with a call to a small
// accessor returning the shifted TLS array. Decode, never execute, that stub.
inline int mappedSlot(const uint8_t (&stub)[17], uint32_t index) {
    constexpr uint8_t prefix[] = {0x65,0x48,0x8b,0x14,0x25,0x58,0,0,0,0x48,0x8d,0x92};
    uint32_t displacement{};
    memcpy(&displacement, stub + 12, 4);
    if (memcmp(stub, prefix, sizeof prefix) || stub[16] != 0xc3 || displacement % 8 ||
        index >= 128 || displacement / 8 >= 128 - index)
        return -1;
    return int(index + displacement / 8);
}
struct Runtime {
    Ptr base{}, size{};
    int slot{-1};
    HolderFn pin{}, release{};
};
inline Runtime runtime{};
inline bool init() {
    auto base = game::image.base_address;
    if (!base || getGameVersion() != 1794606036u || game::image.image_size != 184995840u)
        return false;
    uint8_t pin[27]{}, release[19]{}, stub[17]{};
    uint32_t index{};
    if (!read(base + pinRva, pin) || !read(base + releaseRva, release) ||
        !read(base + 0x6e08b2c, index) ||
        memcmp(pin, "\x41\x57\x41\x56\x41\x54\x56\x57\x53\x48\x83\xec\x38\x48\x89\xd7\x8b\x05", 18) ||
        memcmp(release, "\x41\x57\x41\x56\x41\x54\x56\x57\x53\x48\x83\xec\x28\x83\x39\x00\x48\x89\xce", 19) ||
        pin[22] != 0xe8)
        return false;
    int32_t rel{};
    memcpy(&rel, pin + 23, 4);
    if (!read(base + pinRva + sizeof pin + rel, stub))
        return false;
    const int slot = mappedSlot(stub, index);
    if (slot < 0)
        return false;
    runtime = {base, game::image.image_size, slot, reinterpret_cast<HolderFn>(base + pinRva),
               reinterpret_cast<HolderFn>(base + releaseRva)};
    char msg[96];
    snprintf(msg, sizeof msg, "Kingfisher: Vodka TLS slot %d (PE index %u).", slot, index);
    logLine(msg);
    return true;
}
} // namespace birdTls
