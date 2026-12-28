// Optional hardware test. Each read is compared to the original guest
// words, including a depth transfer queued at the previous resolution.
#include "gs/gpu/gpu.hpp"
#include "ps2/os.hpp"
#include <cstdio>
#include <random>
#include <string>

int main() {
    using namespace ps2::gs;
    const auto fault = ps2::os::env("PS2_TEST_SCALE_FAIL");
    init();
    if (gpu::mode() != gpu::Mode::primary) return 77;
    const auto initial = gpu::scale();
    const auto test = ps2::os::env("PS2_TEST_SCALE_CASE");
    const auto start = ps2::os::env("PS2_SCALE");
    const unsigned expected_start = test == "fallback" || fault.starts_with("boot:") ? 1u :
                                    start == "8" ? 8u : start == "6" ? 6u : 2u;
    if (initial != expected_start) return 1;
    std::mt19937 rnd(586);
    std::vector<std::uint32_t> vram(kMemorySize / 4 * initial * initial), clut(512), raw(kMemorySize / 4);
    for (auto &v : clut) v = rnd();
    for (auto &v : vram) v = rnd();
    for (unsigned i = 0; i < raw.size(); ++i) raw[i] = vram[i * initial * initial];
    gpu::write_state(vram, initial, clut);
    gpu::trip_save(0, 0, kMemorySize);
    auto verify = [&](unsigned expected, bool original) {
        std::vector<std::uint32_t> read, palette;
        unsigned scale = 0;
        gpu::read_state(read, scale, palette);
        if (scale != expected || palette != clut || read.size() != raw.size() * scale * scale) return false;
        if (original) return read == vram;
        for (unsigned i = 0; i < read.size(); ++i)
            if (read[i] != raw[i / (scale * scale)]) return false;
        return true;
    };
    auto change = [](unsigned value) {
        gpu::set_scale(value);
        return gpu::scale() == value;
    };
    if (change(0) || change(5) || !verify(initial, true)) return 2;
    if (test == "allocation" || test == "pipeline") {
        if (change(6) || !verify(initial, true)) return 10;
        if (test == "allocation") {
            ps2::os::set_env("PS2_TEST_REJECT_ULTRA", "");
            if (!change(6) || !verify(6, false)) return 11;
        } else {
            ps2::os::set_env("PS2_TEST_REJECT_PIPELINE", "");
            if (change(6) || !verify(initial, true)) return 12;
        }
    }
    if (test == "fallback") {
        ps2::os::set_env("PS2_TEST_REJECT_ULTRA", "");
        ps2::os::set_env("PS2_TEST_REJECT_PIPELINE", "");
    }
    if (fault.starts_with("live:")) {
        if (change(3) || !verify(initial, true)) return 3;
        ps2::os::set_env("PS2_TEST_SCALE_FAIL", "");
    }
    std::vector<std::uint32_t> picture, depth(raw.size());
    unsigned w = 0, h = 0;
    // Field-aware profiles return the field offset with the completed picture.
    auto display = [&](const auto &src) {
        bool low = false;
        if constexpr (requires { gpu::display_async(src, low, picture, w, h); })
            return gpu::display_async(src, low, picture, w, h);
        else
            return gpu::display_async(src, picture, w, h);
    };
    std::vector<unsigned> scales{1u, 3u, 4u, 2u, 1u};
    if (test == "high") scales.insert(scales.end(), {6u, 8u, 6u, 1u});
    for (auto scale : scales) {
        if (scale == gpu::scale()) continue;
        gpu::DisplaySource src{0, 1, 0, 0, 0, 64, 32, true, {}};
        display(src);
        if (!change(scale) || !verify(scale, false)) return 4;
        if (display(src)) return 5;
        gpu::wait_idle();
        if (!display(src) || w != 64 * scale || h != 32 * scale) return 6;
        gpu::trip_read(0, kMemorySize, reinterpret_cast<std::uint8_t *>(depth.data()));
        if (depth != raw) return 7;
        if (scale == 3) {
            // Nine samples per word do not divide the staging buffer size.
            gpu::trip_save(1, 0, kMemorySize);
            gpu::trip_save(2, 0, kMemorySize);
            gpu::trip_save(2, 0, 64);
        }
        if (scale == 2) {
            gpu::trip_read(1, kMemorySize, reinterpret_cast<std::uint8_t *>(depth.data()));
            if (depth != raw) return 8;
            gpu::trip_read(2, 128, reinterpret_cast<std::uint8_t *>(depth.data()));
            for (unsigned j = 0; j < 32; ++j) if (depth[j]) return 9;
        }
    }
    gpu::wait_idle();
    std::printf("PASS scale transitions, VRAM, CLUT, old depth ticket, SDL ring, fault=%s\n", fault.c_str());
}
