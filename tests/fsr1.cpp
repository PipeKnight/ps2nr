// The picture look FSR 1 (runtime/src/gs/gpu/fsr1.wgsl) against AMD's own text compiled for the processor, pass by pass and pixel by pixel: no colour may
// differ by more than one step of 255. The one exception: a pixel and its four neighbours of exactly the same brightness, but not of the same colour. There the
// sharpening in AMD's text multiplies a rounding error by 3e38 to find out whether the pixel is a lone dot, so chance decides; fsr1.wgsl always says no. Also without a reference: fields are joined, the previous field is read only then, and no strength changes flat colours.
// Needs a graphics chip or a software one: ninja ps2fsrtest && ./ps2fsrtest <fsr1.wgsl>
#include "fsr1_amd.hpp"
#include "present_pass.hpp"

#include <algorithm>
#include <cstdlib>

namespace {

void check(bool ok, const std::string &what) {
    ++g_checks;
    if (ok) return;
    ++g_failed;
    std::printf("FAIL %s\n", what.c_str());
}

Pixels red_low(Pixels p) {  // the output is a window's: blue in the low byte
    for (std::uint32_t &v : p) v = (v & 0xFF00FF00u) | (v >> 16 & 255u) | (v & 255u) << 16;
    return p;
}

// The largest difference of a colour, and how many pixels have any
void compare(const Pixels &a, const Pixels &b, const std::string &what, const Pixels *sharpened = nullptr, std::size_t width = 0) {
    int most = 0;
    std::size_t other = 0, far = 0, chance = 0, first = 0;
    const auto even = [&](std::size_t i) {  // the same brightness all around
        const auto bright = [&](std::size_t at) { const std::uint32_t p = (*sharpened)[at]; return (p & 255u) + 2 * (p >> 8 & 255u) + (p >> 16 & 255u); };
        const std::size_t x = i % width, here = bright(i);
        return i >= width && i + width < a.size() && x && x + 1 < width && bright(i - 1) == here && bright(i + 1) == here && bright(i - width) == here && bright(i + width) == here;
    };
    for (std::size_t i = 0; i < a.size(); ++i) {
        if (a[i] == b[i]) continue;
        ++other;
        int here = 0;
        for (const int shift : {0, 8, 16}) here = std::max(here, std::abs(static_cast<int>(a[i] >> shift & 255u) - static_cast<int>(b[i] >> shift & 255u)));
        if (here > 1 && sharpened && even(i)) {
            ++chance;
            continue;
        }
        far += here > 1;
        if (here > most) most = here, first = i;
    }
    std::printf("note: %s: %zu of %zu pixels differ, %zu of them by more than one step, by %d at most; %zu of even brightness by more\n", what.c_str(), other, a.size(), far, most, chance);
    check(a.size() == b.size() && !far, what + ", pixel " + std::to_string(first) + " of " + std::to_string(a.size()));
}

// every pixel of a picture as a mix of two others
Pixels mixed(const Pixels &a, const Pixels &b, std::size_t from) {
    Pixels out;
    for (std::size_t i = 0; i < a.size(); ++i) {
        std::uint32_t v = 0xFF000000u;
        for (const int shift : {0, 8, 16}) v |= (((a[i] >> shift & 255u) + (b[from + i] >> shift & 255u)) / 2) << shift;
        out.push_back(v);
    }
    return out;
}

}  // namespace

int main(int argc, char **argv) {
    if (argc < 2) return std::printf("usage: ps2fsrtest <fsr1.wgsl>\n"), 2;
    if (!open_device()) return std::printf("no graphics chip\n"), 2;
    WGPURenderPipeline easu = pipeline(argv[1], "easu"), rcas = pipeline(argv[1], "rcas");
    if (!easu || !rcas) return std::printf("a shader was refused\n"), 1;
    // the sizes of PS2 pictures at 1x and 2x in windows of 720 to 2160 lines: across and down never grow alike
    constexpr Size kSizes[] = {{640, 448, 960, 720}, {640, 448, 1440, 1080}, {512, 448, 1920, 1080}, {640, 224, 960, 720}, {1280, 896, 1440, 1080}, {640, 512, 1441, 1083}};
    for (const Size &s : kSizes) {
        const std::string size = std::to_string(s.w) + "x" + std::to_string(s.h) + " to " + std::to_string(s.out_w) + "x" + std::to_string(s.out_h);
        const std::size_t count = std::size_t{s.w} * s.h;
        Pixels fields, other, expected;
        paint(fields, s.w, s.h, 1);
        const Pixels picture = fields;
        other = fields;
        paint(fields, s.w, s.h, 2);
        paint(other, s.w, s.h, 77);
        const Pixels enlarged = red_low(draw(easu, fields, s, 0, 6));
        amd_easu(picture, static_cast<int>(s.w), static_cast<int>(s.h), static_cast<int>(s.out_w), static_cast<int>(s.out_h), expected);
        compare(enlarged, expected, "EASU " + size);
        const float stops[] = {0.2f, 1.0f, 2.0f};
        for (std::uint32_t strength = 0; strength < 3; ++strength) {
            amd_rcas(enlarged, static_cast<int>(s.out_w), static_cast<int>(s.out_h), stops[strength], expected);
            compare(red_low(draw(rcas, fields, s, 0, 6 | strength << 16, &enlarged)), expected, "RCAS " + size + ", strength " + std::to_string(strength), &enlarged, s.out_w);
        }
        check(red_low(draw(rcas, fields, s, 0, 6 | 3u << 16, &enlarged)) == enlarged, "no sharpening leaves the picture alone, " + size);
        check(draw(easu, other, s, 0, 6) == draw(easu, fields, s, 0, 6) && draw(easu, other, s, 2, 6) == draw(easu, fields, s, 2, 6), "the previous field is not read without joining, " + size);
        // joined fields: the same as the picture of their means, but for the rounding of those means
        const Pixels joined = red_low(draw(easu, fields, s, 1, 6));
        amd_easu(mixed(picture, fields, count), static_cast<int>(s.w), static_cast<int>(s.h), static_cast<int>(s.out_w), static_cast<int>(s.out_h), expected);
        double sum = 0;
        for (std::size_t i = 0; i < joined.size(); ++i) sum += std::abs(static_cast<int>(joined[i] >> 8 & 255u) - static_cast<int>(expected[i] >> 8 & 255u));
        check(sum / static_cast<double>(joined.size()) < 1.0 && joined != enlarged, "two fields are joined before the enlargement, " + size);
        check(draw(easu, fields, s, 0, 6 | 2u << 8) != draw(easu, fields, s, 0, 6), "the overscan crop works, " + size);
    }
    for (const std::uint32_t colour : {0xFF000000u, 0xFFFFFFFFu, 0xFF336699u}) {  // black and white are where the sharpening divides by nothing
        const Size s{64, 64, 200, 150};
        const Pixels flat(64 * 64 * 2, colour), large(200 * 150, colour);
        check(red_low(draw(easu, flat, s, 0, 6)) == large && red_low(draw(rcas, flat, s, 0, 6, &large)) == large, "a flat colour stays as it is");
    }
    std::printf("fsr test: %d checks, %d failed, %d graphics errors\n", g_checks, g_failed, g_errors);
    return g_failed || g_errors ? 1 : 0;
}
