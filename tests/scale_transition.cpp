// Changes of the internal resolution while the program runs. Each read is compared to the original guest
// words, including a depth transfer queued at the previous resolution. Needs a graphics adapter; tests/suite.txt lists the cases:
// The cases above 4x end with 77 (skipped) on an adapter without room for them, such as lavapipe.
//   PS2_SCALE=N ps2scaletransitiontest          up and down from the scale it starts with
//   PS2_TEST_SCALE_CASE=high                    also 6x and 8x
//   PS2_TEST_SCALE_CASE=allocation, pipeline    6x is refused (PS2_TEST_REJECT_ULTRA, PS2_TEST_REJECT_PIPELINE): the old scale and memory stay
//   PS2_TEST_SCALE_CASE=fallback                the scale at the start is refused: the program starts at 1x
//   PS2_TEST_SCALE_FAIL=boot:STEP, live:STEP    a step fails at the start or at a change: allocation, bindings, shader
#include "gs/gpu/gpu.hpp"
#include "ps2/os.hpp"
#include <cstdarg>
#include <cstdio>
#include <random>
#include <string>

namespace {
// Says what was compared and returns the exit code.
[[gnu::format(printf, 2, 3)]] int failed(int code, const char *format, ...) {
    std::printf("FAIL %d: ", code);
    va_list args;
    va_start(args, format);
    std::vprintf(format, args);
    va_end(args);
    std::printf("\n");
    return code;
}
}  // namespace

int main() {
    using namespace ps2::gs;
    const auto fault = ps2::os::env("PS2_TEST_SCALE_FAIL");
    init();
    if (gpu::mode() != gpu::Mode::primary) return failed(13, "no graphics adapter");
    const auto initial = gpu::scale();
    const auto test = ps2::os::env("PS2_TEST_SCALE_CASE");
    const auto start = ps2::os::env("PS2_SCALE");
    const unsigned highest = test == "high" ? 8u : test == "allocation" || test == "pipeline" || test == "fallback" ? 6u : 4u;
    if (highest > 4 && !gpu::scale_fits(highest)) {
        std::printf("SKIP: no %ux here (the limits of this adapter, or a game without that scale)\n", highest);
        return 77;
    }
    const unsigned expected_start = test == "fallback" || fault.starts_with("boot:") ? 1u :
                                    start == "8" ? 8u : start == "6" ? 6u : start == "2" ? 2u : 1u;
    if (initial != expected_start) return failed(1, "started at %ux, expected %ux (PS2_SCALE=\"%s\", case \"%s\")", initial, expected_start, start.c_str(), test.c_str());
    std::mt19937 rnd(586);
    std::vector<std::uint32_t> vram(kMemorySize / 4 * initial * initial), clut(512), raw(kMemorySize / 4);
    for (auto &v : clut) v = rnd();
    for (auto &v : vram) v = rnd();
    for (unsigned i = 0; i < raw.size(); ++i) raw[i] = vram[i * initial * initial];
    gpu::write_state(vram, initial, clut);
    gpu::trip_save(0, 0, kMemorySize);
    std::string wrong = "nothing";  // the first difference verify() saw
    auto verify = [&](unsigned expected, bool original) {
        std::vector<std::uint32_t> read, palette;
        unsigned scale = 0;
        gpu::read_state(read, scale, palette);
        if (scale != expected) wrong = "the scale is " + std::to_string(scale) + ", not " + std::to_string(expected);
        else if (palette != clut) wrong = "the palette differs";
        else if (read.size() != raw.size() * scale * scale) wrong = std::to_string(read.size()) + " words, not " + std::to_string(raw.size() * scale * scale);
        else {
            for (unsigned i = 0; i < read.size(); ++i)
                if (const std::uint32_t want = original ? vram[i] : raw[i / (scale * scale)]; read[i] != want) {
                    wrong = "word " + std::to_string(i) + " is " + std::to_string(read[i]) + ", not " + std::to_string(want);
                    return false;
                }
            return true;
        }
        return false;
    };
    auto change = [](unsigned value) {
        gpu::set_scale(value);
        return gpu::scale() == value;
    };
    if (change(0) || change(5) || !verify(initial, true)) return failed(2, "0x and 5x must be refused and change nothing: at %ux, %s", gpu::scale(), wrong.c_str());
    if (test == "allocation" || test == "pipeline") {
        if (change(6) || !verify(initial, true)) return failed(10, "6x must be refused and change nothing: at %ux, %s", gpu::scale(), wrong.c_str());
        if (test == "allocation") {
            ps2::os::set_env("PS2_TEST_REJECT_ULTRA", "");
            if (!change(6) || !verify(6, false)) return failed(11, "6x must work once there is room: at %ux, %s", gpu::scale(), wrong.c_str());
        } else {
            ps2::os::set_env("PS2_TEST_REJECT_PIPELINE", "");
            if (change(6) || !verify(initial, true)) return failed(12, "6x must stay refused after its programs failed: at %ux, %s", gpu::scale(), wrong.c_str());
        }
    }
    if (test == "fallback") {
        ps2::os::set_env("PS2_TEST_REJECT_ULTRA", "");
        ps2::os::set_env("PS2_TEST_REJECT_PIPELINE", "");
    }
    if (fault.starts_with("live:")) {
        if (change(3) || !verify(initial, true)) return failed(3, "3x must fail and change nothing: at %ux, %s", gpu::scale(), wrong.c_str());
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
        if (!change(scale) || !verify(scale, false)) return failed(4, "to %ux: at %ux, %s", scale, gpu::scale(), wrong.c_str());
        if (display(src)) return failed(5, "to %ux: a picture of the scale before was shown", scale);
        gpu::wait_idle();
        if (!display(src) || w != 64 * scale || h != 32 * scale) return failed(6, "at %ux: the picture is %ux%u, not %ux%u", scale, w, h, 64 * scale, 32 * scale);
        gpu::trip_read(0, kMemorySize, reinterpret_cast<std::uint8_t *>(depth.data()));
        if (depth != raw) return failed(7, "at %ux: the depth ticket from the start differs", scale);
        if (scale == 3) {
            // Nine samples per word do not divide the staging buffer size.
            gpu::trip_save(1, 0, kMemorySize);
            gpu::trip_save(2, 0, kMemorySize);
            gpu::trip_save(2, 0, 64);
        }
        if (scale == 2) {
            gpu::trip_read(1, kMemorySize, reinterpret_cast<std::uint8_t *>(depth.data()));
            if (depth != raw) return failed(8, "at %ux: the depth ticket of 3x differs", scale);
            gpu::trip_read(2, 128, reinterpret_cast<std::uint8_t *>(depth.data()));
            for (unsigned j = 0; j < 32; ++j)
                if (depth[j]) return failed(9, "at %ux: word %u of the replaced depth ticket is %08x, not 0", scale, j, depth[j]);
        }
    }
    gpu::wait_idle();
    std::printf("PASS scale transitions, VRAM, CLUT, old depth ticket, SDL ring, fault=%s\n", fault.c_str());
}
