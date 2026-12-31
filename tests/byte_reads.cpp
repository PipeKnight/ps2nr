// A game that reads its own picture back byte by byte, to look up each colour in a curve (Tourist Trophy, Gran Turismo 4), at a higher resolution: every
// sample of a pixel has to give what the pixel gives at the console's resolution. In a picture read as an indexed texture the bytes of one pixel lie
// apart, so a sample taken between two of them is another colour. Needs a graphics adapter, a software one is enough. No game data.
#include <cstdio>
#include <vector>

#include "gs/gpu/gpu.hpp"
#include "gs/gs.hpp"
#include "ps2/os.hpp"

using namespace ps2;

namespace {

constexpr std::uint32_t kPicture = 0x000, kOut = 0x1400, kPalette = 0x2800, kWidth = 640, kHeight = 448;

void frame(std::uint32_t block, std::uint32_t psm, std::uint32_t mask = 0) { gs::write(0x4C, block / 32 | 10ull << 16 | static_cast<std::uint64_t>(psm) << 24 | static_cast<std::uint64_t>(mask) << 32); }
void colour(std::uint32_t rgb) { gs::write(0x01, rgb | 0x80000000ull); }
void corner(int x, int y, int u, int v) { gs::write(0x03, static_cast<std::uint64_t>(u * 16) | static_cast<std::uint64_t>(v * 16) << 16), gs::write(0x05, static_cast<std::uint64_t>(x * 16) | static_cast<std::uint64_t>(y * 16) << 16); }
void sprite(int x0, int y0, int x1, int y1, int u0, int v0, int u1, int v1) { corner(x0, y0, u0, v0), corner(x1, y1, u1, v1); }

void draw() {
    gs::write(0x1A, 1), gs::write(0x18, 0), gs::write(0x40, 0 | 639ull << 16 | 0ull << 32 | 511ull << 48);
    gs::write(0x47, 1ull << 16 | 1ull << 17), gs::write(0x4E, 1ull << 32 | 0x30ull << 24), gs::write(0x46, 1), gs::write(0x45, 0), gs::write(0x3B, 0x80ull << 32);
    // the picture: strips whose red, green and blue lie far apart
    frame(kPicture, 0), gs::write(0x00, 6);
    for (int y = 0; y < 224; y += 2)
        for (int x = 0; x < 640; x += 32) colour(static_cast<std::uint32_t>(x / 8 + y / 8) | static_cast<std::uint32_t>(100 + y / 4) << 8 | static_cast<std::uint32_t>(200 + x / 16) << 16), sprite(x, y, x + 32, y + 2, 0, 0, 0, 0);
    // a palette: entry i is grey i
    gs::write(0x50, static_cast<std::uint64_t>(kPalette) << 32 | 1ull << 48), gs::write(0x51, 0), gs::write(0x52, 16 | 16ull << 32), gs::write(0x53, 0);
    for (std::uint32_t i = 0; i < 128; ++i) {
        const auto grey = [](std::uint32_t at) { const std::uint32_t e = (at & ~0x18u) | (at & 8u) << 1 | (at & 16u) >> 1; return 0x80000000u | e * 0x010101u; };
        gs::write(0x54, grey(2 * i) | static_cast<std::uint64_t>(grey(2 * i + 1)) << 32);
    }
    // each page of the picture as 128 x 64 bytes: columns of eight, one row of four or of two, or all of them
    gs::write(0x3F, 0), frame(kOut, 0), colour(0x808080);
    for (int page = 0; page < 10; ++page) {
        gs::write(0x06, static_cast<std::uint64_t>(kPicture + page * 32) | 2ull << 14 | 0x13ull << 20 | 7ull << 26 | 6ull << 30 | 1ull << 34 | static_cast<std::uint64_t>(kPalette) << 37 | 1ull << 61);
        gs::write(0x14, 0), gs::write(0x00, 6 | 0x10 | 0x100);
        for (int x = 0; x < 64; x += 8) {
            const int at = page * 64 + x;
            sprite(at, 0, at + 8, 16, x * 2, 0, x * 2 + 8, 64), sprite(at, 16, at + 8, 48, x * 2, 0, x * 2 + 8, 64), sprite(at, 48, at + 8, 112, x * 2, 0, x * 2 + 8, 64), sprite(at, 112, at + 4, 128, x * 2, 0, x * 2 + 8, 64);
        }
    }
    gs::write_privileged(0x12000000, 0xFF22), gs::write_privileged(0x12000020, 1), gs::write_privileged(0x12000090, kOut / 32 | 10ull << 9);
    gs::write_privileged(0x120000A0, 0x27C | 0x32ull << 12 | 3ull << 23 | (640ull * 4 - 1) << 32 | (kHeight - 1ull) << 44);
}

}

int main() {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    os::set_env("PS2_GS", "gpu"), os::set_env("PS2_SCALE", "1");
    gs::init();
    if (gs::gpu::mode() != gs::gpu::Mode::primary) return std::printf("no graphics adapter\n"), 1;
    std::vector<std::uint32_t> one;
    std::uint32_t w = 0, h = 0;
    draw(), gs::display(one, w, h);
    std::size_t kinds = 0;
    for (std::size_t i = 1; i < one.size(); ++i) kinds += one[i] != one[i - 1];
    int failed = w != kWidth || h != kHeight || kinds < 1000;
    std::printf("  [%s] the console's resolution shows the bytes of the picture (%u x %u, %zu changes of colour)\n", failed ? "FAIL" : "ok", w, h, kinds);
    for (std::uint32_t scale : {2u, 3u, 4u}) {
        if (failed) break;
        gs::gpu::set_scale(scale);
        if (gs::gpu::scale() != scale) { std::printf("  [FAIL] %ux cannot be set\n", scale), ++failed; continue; }
        std::vector<std::uint32_t> big;
        draw(), gs::display(big, w, h);
        std::size_t wrong = 0;
        for (std::size_t y = 0; w == kWidth * scale && y < h; ++y)
            for (std::size_t x = 0; x < w; ++x) wrong += big[y * w + x] != one[y / scale * kWidth + x / scale];
        const bool good = w == kWidth * scale && h == kHeight * scale && !wrong;
        std::printf("  [%s] %ux: %zu of %zu samples are another colour than at the console's resolution\n", good ? "ok" : "FAIL", scale, wrong, big.size());
        failed += !good;
    }
    return failed != 0;
}
