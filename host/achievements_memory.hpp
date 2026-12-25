#pragma once

#include "ps2/memory.hpp"

#include <algorithm>
#include <cstdint>
#include <cstring>

namespace achievements {
// Call on the guest thread at a frame boundary. Only the two flat RAM
// regions are visible. Never forward a client address to a guest MMIO read.
// https://github.com/RetroAchievements/rcheevos/blob/master/src/rcheevos/consoleinfo.c
inline std::uint32_t read(std::uint32_t address, std::uint8_t* out, std::uint32_t count) {
    static_assert(ps2::kRamSize == 0x02000000 && ps2::kScratchpadSize == 0x4000);
    static_assert(ps2::kScratchpadBase == 0x70000000);
    constexpr auto end = ps2::kRamSize + ps2::kScratchpadSize;
    if (!out || !count || address >= end) return 0;
    const auto length = std::min(count, end - address);
    const auto main = address < ps2::kRamSize ? std::min(length, ps2::kRamSize - address) : 0u;
    if (main) std::memcpy(out, ps2::g_ram + address, main);
    if (main < length) {
        const auto offset = address + main - ps2::kRamSize;
        std::memcpy(out + main, ps2::g_spr + offset, length - main);
    }
    return length;
}
}  // namespace achievements
