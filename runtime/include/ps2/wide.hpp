#pragma once
// A wide picture from the game's own 3D camera (PS2_WIDE_CAMERA=1): the scene gets wider, nothing is stretched, and flat shapes such as
// instruments keep their form. Where the camera is and which shapes are flat only the game can say: ps2/wide_game.hpp, its adapter.
// Without an adapter all of this is off and compiles away, and the picture stays as the game made it.
#include <atomic>
#include <cstdint>
#include <cstdlib>
#include <cstring>

namespace ps2::wide {
constexpr float original = 4.f / 3.f;

bool enabled();
float aspect(bool legacy);  // width by height of the picture; legacy: the 4:3 picture stretched to 16:9

// The window, EE and renderer may all run on different threads.
inline std::atomic<float> target{original};   // the window's shape
inline std::atomic<float> active{original};   // the shape the camera draws for now
inline std::atomic<bool> game_wide{false};    // the player chose 16:9 in the game's own options
inline unsigned remaining = 0;                // EE thread only: vblanks until a camera that is no longer seen counts as gone

// What an adapter looks at to tell a flat shape from the scene
template <class Vertex>
struct Shape {
    const Vertex *corners;
    int count;
    unsigned attr;  // PRIM's bits
    std::uint64_t test, frame, tex0, scissor;
    int path;       // of the GIF
};

inline float scalar(std::uint32_t bits) {
    float x;
    std::memcpy(&x, &bits, sizeof(x));
    return x;
}
}  // namespace ps2::wide

#include "ps2/wide_game.hpp"

namespace ps2::wide {
inline bool enabled() {
    if constexpr (!game::adapter) return false;
    static const bool on = [] {
        const char *value = std::getenv("PS2_WIDE_CAMERA");
        return value && std::strcmp(value, "1") == 0;
    }();
    return on;
}

inline void resize(int width, int height) {
    if (!enabled() || width <= 0 || height <= 0) return;
    const float ratio = static_cast<float>(width) / height;
    target.store(ratio < original ? original : ratio > 32.f / 9.f ? 32.f / 9.f : ratio, std::memory_order_relaxed);
}

// Every vblank, on the EE thread
inline void tick(unsigned char *ram, unsigned size) {
    // Allow interlaced fields and a short gap between camera updates.
    if (remaining && !--remaining) active.store(original, std::memory_order_relaxed);
    game::tick(ram, size);
}

inline float aspect(bool legacy) {
    if (!enabled()) return legacy || game_wide.load(std::memory_order_relaxed) ? 16.f / 9.f : original;
    return active.load(std::memory_order_relaxed);
}

// A flat shape for the picture as it is now: its corners move towards the middle. False: the shape is drawn as it came.
template <class Vertex>
inline bool narrowed(Vertex *out, const Shape<Vertex> &shape, std::uint64_t xyoffset) {
    if (!game::flat(shape)) return false;
    const float ratio = active.load(std::memory_order_relaxed);
    if (ratio <= original) return false;
    const int center = static_cast<int>(xyoffset & 65535u) + game::centre * 16;
    for (int i = 0; i < shape.count; ++i) {
        out[i] = shape.corners[i];
        const float corrected = center + (static_cast<int>(shape.corners[i].x) - center) * (original / ratio);
        out[i].x = static_cast<unsigned>(corrected + 0.5f);
    }
    return true;
}

// The scissor of such a shape, which counts in pixels of the frame just like its corners. The same value: it stays.
inline std::uint64_t narrowed_scissor(std::uint64_t scissor) {
    const unsigned left = scissor & 2047u, right = (scissor >> 16) & 2047u;
    if (right <= left || !game::clips(left, right)) return scissor;
    const float scale = original / aspect(false);
    const auto fit = [scale](float x) { return static_cast<unsigned>(game::centre + .5f + (x - game::centre) * scale); };
    return (scissor & ~0x07ff07ffull) | fit(static_cast<float>(left)) | ((fit(static_cast<float>(right + 1)) - 1) << 16);
}
}  // namespace ps2::wide
