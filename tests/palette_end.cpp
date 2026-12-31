// Games keep palettes in the last blocks of graphics memory, while their frame may lie at its start: the races of TOCA Race Driver 2 draw so in every second
// picture. Loading such a palette must not end a batch. Needs a graphics adapter, a software one is enough. No game data.
#include <cstdio>
#include <vector>

#include "gs/gpu/gpu.hpp"
#include "gs/gs.hpp"
#include "ps2/os.hpp"

using namespace ps2;

namespace {

constexpr std::uint32_t kIndices = 0x2800, kWidth = 640, kHeight = 224;

void frame(std::uint32_t block) { gs::write(0x4C, block / 32 | 10ull << 16); }
void colour(std::uint32_t rgb) { gs::write(0x01, rgb | 0x80000000ull); }
void vertex(int x, int y) { gs::write(0x05, static_cast<std::uint64_t>(x) | static_cast<std::uint64_t>(y) << 16); }
void corner(int x, int y, int u, int v) { gs::write(0x03, static_cast<std::uint64_t>(u * 16) | static_cast<std::uint64_t>(v * 16) << 16), vertex(x * 16, y * 16); }

void upload_indices() {  // 16 x 16 pixels, every entry once
    gs::write(0x50, static_cast<std::uint64_t>(kIndices) << 32 | 2ull << 48 | 0x13ull << 56), gs::write(0x51, 0), gs::write(0x52, 16 | 16ull << 32), gs::write(0x53, 0);
    for (std::uint32_t i = 0; i < 256; i += 8) {
        std::uint64_t eight = 0;
        for (std::uint32_t k = i; k < i + 8; ++k) eight |= static_cast<std::uint64_t>(k) << (k - i) * 8;
        gs::write(0x54, eight);
    }
    gs::write(0x3F, 0);
}

std::vector<std::uint32_t> show(std::uint32_t block, std::uint32_t &w, std::uint32_t &h) {
    std::vector<std::uint32_t> out;
    gs::write_privileged(0x12000000, 0xFF22), gs::write_privileged(0x12000020, 1), gs::write_privileged(0x12000090, block / 32 | 10ull << 9);
    gs::write_privileged(0x120000A0, 0x27C | 0x32ull << 12 | 3ull << 23 | (640ull * 4 - 1) << 32 | (kHeight - 1ull) << 44);
    return gs::display(out, w, h), out;
}

// Every palette has one colour, so each square says which one it was drawn with.
bool palettes_at_the_end() {
    gs::write(0x1A, 1), gs::write(0x18, 0), gs::write(0x40, 639ull << 16 | 511ull << 48), gs::write(0x3F, 0), gs::write(0x14, 0), gs::write(0x3B, 0x80ull << 32);
    gs::write(0x47, 1ull << 16 | 1ull << 17), gs::write(0x4E, 1ull << 32 | 0x30ull << 24), gs::write(0x46, 1), gs::write(0x45, 0), frame(0);
    const auto palette_colour = [](std::uint32_t n) { return 0x80000000u | (n * 11 + 20) << 16 | (250 - n * 13) << 8 | (n * 7 + 5); };
    for (std::uint32_t n = 0; n < 16; ++n) {
        gs::write(0x50, static_cast<std::uint64_t>(0x3FC0 + n * 4) << 32 | 1ull << 48), gs::write(0x51, 0), gs::write(0x52, 16 | 16ull << 32), gs::write(0x53, 0);
        for (int i = 0; i < 128; ++i) gs::write(0x54, palette_colour(n) * 0x100000001ull);
    }
    gs::write(0x00, 6), colour(0), corner(0, 0, 0, 0), corner(1, 1, 0, 0);
    const unsigned long long before = gs::gpu::batches();
    colour(0x808080);
    for (std::uint32_t i = 0; i < 280; ++i) {
        gs::write(0x06, static_cast<std::uint64_t>(kIndices) | 2ull << 14 | 0x13ull << 20 | 4ull << 26 | 4ull << 30 | 1ull << 34 | 1ull << 35 | (0x3FC0ull + i % 16 * 4) << 37 | 1ull << 61);
        const int x = static_cast<int>(i % 20 * 32), y = static_cast<int>(i / 20 * 16);
        gs::write(0x00, 6 | 0x10 | 0x100), corner(x, y, 0, 0), corner(x + 32, y + 16, 16, 16);
    }
    std::uint32_t w = 0, h = 0;
    const auto picture = show(0, w, h);
    const unsigned long long batches = gs::gpu::batches() - before;
    std::size_t wrong = 0;
    for (std::uint32_t y = 0; y < h; ++y)
        for (std::uint32_t x = 0; x < w; ++x) {
            const std::uint32_t scale = w / kWidth, i = y / scale / 16 * 20 + x / scale / 32;
            wrong += ((picture[y * w + x] ^ palette_colour(i % 16)) & 0xFFFFFFu) != 0;
        }
    const bool good = w >= kWidth && h == kHeight * (w / kWidth) && !wrong && batches > 0 && batches <= 3;
    std::printf("  [%s] %ux: 280 palettes from the end of the memory took %llu batches; %zu samples have the wrong colour\n", good ? "ok" : "FAIL", w / kWidth, batches, wrong);
    return good;
}

}  // namespace

int main() {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    os::set_env("PS2_GS", "gpu"), os::set_env("PS2_SCALE", "1");
    gs::init();
    if (gs::gpu::mode() != gs::gpu::Mode::primary) return std::printf("no graphics adapter\n"), 1;
    int failed = 0;
    for (std::uint32_t scale : {1u, 2u, 3u, 4u}) {
        gs::gpu::set_scale(scale);
        upload_indices();
        failed += !palettes_at_the_end();
    }
    return failed != 0;
}
