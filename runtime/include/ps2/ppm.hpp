#pragma once
#include <cstddef>
#include <cstdint>
#include <cstdio>

namespace ps2::ppm {
// The caller owns the stream. Keep RGB packing independent of host byte order
// and use a fixed amount of stack space even for high-resolution captures.
inline bool write(std::FILE *file, const std::uint32_t *rgba, std::uint32_t width, std::uint32_t height) {
    if (std::fprintf(file, "P6\n%u %u\n255\n", width, height) < 0) return false;
    constexpr std::size_t chunk = 4096;
    std::uint8_t rgb[3 * chunk];
    std::size_t remaining = static_cast<std::size_t>(width) * height;
    while (remaining) {
        const auto count = remaining < chunk ? remaining : chunk;
        for (std::size_t i = 0; i < count; ++i) {
            const auto pixel = rgba[i];
            rgb[3 * i] = static_cast<std::uint8_t>(pixel);
            rgb[3 * i + 1] = static_cast<std::uint8_t>(pixel >> 8);
            rgb[3 * i + 2] = static_cast<std::uint8_t>(pixel >> 16);
        }
        if (std::fwrite(rgb, 3, count, file) != count) return false;
        rgba += count;
        remaining -= count;
    }
    return true;
}
}  // namespace ps2::ppm
