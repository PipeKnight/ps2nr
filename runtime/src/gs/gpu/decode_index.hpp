#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

// Finds the set-up of a batch that already has a decode of the same texture. A batch can hold hundreds of set-ups and textures, and
// comparing each set-up with every texture took a tenth of the graphics thread. Valid for one batch: reset() before each.
namespace ps2::gs::gpu {
struct DecodeIndex {
    static constexpr int kKeys[] = {12, 13, 14, 15, 16, 17, 20, 22};  // the words that say which texels a decode holds
    static constexpr std::uint32_t kNone = ~0u;
    std::vector<std::uint32_t> slots;
    static bool same(const std::uint32_t *a, const std::uint32_t *b) {
        if ((a[0] ^ b[0]) & 32768u) return false;
        for (int k : kKeys) if (a[k] != b[k]) return false;
        return true;
    }
    static std::uint32_t hash(const std::uint32_t *w) {
        std::uint32_t x = w[0] & 32768u;
        for (int k : kKeys) x = (x ^ w[k]) * 16777619u;
        x ^= x >> 16;
        x *= 0x85EBCA6Bu;
        return x ^ (x >> 13);
    }
    void reset(std::size_t setups) {
        std::size_t size = 32;
        while (size < setups * 2) size *= 2;
        slots.assign(size, kNone);
    }
    // The set-up with the same texture, or kNone.
    std::uint32_t find(const std::uint32_t *setups, std::size_t stride, const std::uint32_t *w) const {
        return slots[slot_of(setups, stride, w)];
    }
    void add(const std::uint32_t *setups, std::size_t stride, std::uint32_t setup) {
        std::uint32_t &at = slots[slot_of(setups, stride, setups + setup * stride)];
        if (at == kNone) at = setup;  // the first one stays, as in a search from the front
    }
    std::uint32_t slot_of(const std::uint32_t *setups, std::size_t stride, const std::uint32_t *w) const {
        const std::uint32_t mask = static_cast<std::uint32_t>(slots.size() - 1);
        std::uint32_t slot = hash(w) & mask;
        while (slots[slot] != kNone && !same(setups + slots[slot] * stride, w)) slot = (slot + 1) & mask;
        return slot;
    }
};
}
