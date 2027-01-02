#pragma once
#include <cstdint>
#include <atomic>
#include <string>

// Publish the last GPU display command as a single value across render and
// window threads. A requested scale may still be pending or may have failed.
namespace ps2::render_extent {
inline std::atomic<std::uint64_t> current{0};

inline void observe(std::uint32_t width, std::uint32_t height, std::uint32_t scale) {
    if (!width || !height || !scale || width > 65535 || height > 65535) return;
    const auto value = (std::uint64_t{scale} << 32) | (std::uint64_t{width} << 16) | height;
    if (current.load(std::memory_order_relaxed) == value) return;
    current.store(value, std::memory_order_relaxed);
}

// The lines of the picture at 1x, 0 before the first one
inline int lines() { return static_cast<int>(current.load(std::memory_order_relaxed) & 65535); }

inline std::string read() {
    const auto value = current.load(std::memory_order_relaxed);
    if (!value) return {};
    const auto scale = value >> 32;
    const auto width = (value >> 16) & 65535;
    const auto height = value & 65535;
    return std::to_string(scale) + "x " + std::to_string(width * scale) + "x" + std::to_string(height * scale);
}
}  // namespace ps2::render_extent

namespace ps2 {
// Display-only options, independent of emulated GS state and save states.
// bit 0: edge antialiasing.
// bit 2: sharp enlargement (cubic plus light contrast-adaptive sharpening), the other two bits are not used with it.
// bit 1: soft enlargement (a smooth blend everywhere) instead of the sharp one (hard pixels, only their borders blend).
void set_video_options(std::uint32_t options);
std::uint32_t video_options();
void set_video_scale(std::uint32_t scale);
std::uint32_t video_scale();
// Deinterlace mode for the Classic GPU present pass: 0 = auto (an interlaced picture's two fields
// blended), 1 = off (the field alone), 2 = blend (each picture blended over three of its own lines).
void set_deinterlace_mode(int mode);
int deinterlace_mode();
// The PCSX2 texture pack: whether one was loaded at start-up, and whether its replacements are drawn (the F1 menu switches it live).
void set_tex_pack_loaded(bool loaded);
bool tex_pack_loaded();
void set_tex_pack_on(bool on);
bool tex_pack_on();
}
