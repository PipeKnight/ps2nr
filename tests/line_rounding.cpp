// No game data: lines must light the same pixels in the software renderer and on the graphics card, and a horizontal line of a whole
// number of pixels must have no holes. Lines that start on half a pixel are the hard case: every pixel is decided by a tie, and the
// card's float division is not exact, so dots of the line went missing. ninja ps2linetest. Without a card only the holes are checked.
// Then lines that follow one another, of any length and slant, as a car's aerial is made of: from the first pixel to the last there must be
// one pixel in every column (or row, for steep ones). Exact diagonals are left out: they have no longer side. Not covered: which pixels a real console lights on a slanted line.
#include "gs/gs.hpp"
#include "gs/raster.hpp"
#include "gs/gpu/gpu.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <vector>

using namespace ps2::gs;

namespace {

constexpr std::uint32_t kW = 640, kH = 448;
constexpr int kOffset = 1728 * 16 + 8;  // a usual XYOFFSET, on half a pixel
constexpr int kLines = 40, kRounds = 120;

State make_state() {
    State s{};
    s.prim = 1;  // a line, flat, no texture, no blending
    s.prmodecont = 1;
    Context &x = s.ctx[0];
    x.xyoffset = static_cast<std::uint64_t>(kOffset) | (static_cast<std::uint64_t>(kOffset) << 32);
    x.frame = (std::uint64_t{kW / 64} << 16) | (std::uint64_t{PSMCT32} << 24);
    x.zbuf = 0x100ull | (std::uint64_t{1} << 32);
    x.scissor = (kW - 1ull) << 16 | ((kH - 1ull) << 48);
    x.test = (1ull << 16) | (1ull << 17);
    return s;
}

struct Line { int x0, y0, x1, y1; };  // sixteenths of a pixel

void vertices(const Line &l, std::uint32_t colour, Vertex *v) {
    for (int i = 0; i < 2; ++i) {
        v[i] = Vertex{};
        v[i].x = static_cast<std::uint32_t>((i ? l.x1 : l.x0) + kOffset);
        v[i].y = static_cast<std::uint32_t>((i ? l.y1 : l.y0) + kOffset);
        v[i].z = 0x100;
        v[i].r = colour & 0xFF;
        v[i].g = (colour >> 8) & 0xFF;
        v[i].b = 0xFF;
        v[i].a = 0x80;
        v[i].q = 1.0f;
    }
}

std::vector<std::uint32_t> picture(const std::uint32_t *words, std::uint32_t samples) {
    std::vector<std::uint32_t> out;
    for (std::uint32_t y = 0; y < kH; ++y)
        for (std::uint32_t x = 0; x < kW; ++x) out.push_back(words[static_cast<std::size_t>(address32(0, kW / 64, x, y) / 4) * samples] & 0xFFFFFFu);
    return out;
}

}  // namespace

int main() {
#ifdef _WIN32
    _putenv_s("PS2_GS", "gpu");
    _putenv_s("PS2_SCALE", "1");
#else
    setenv("PS2_GS", "gpu", 1);
    setenv("PS2_SCALE", "1", 1);
#endif
    init();
    const bool card = gpu::mode() == gpu::Mode::primary;
    const State s = make_state();
    std::mt19937 random(20261224);
    auto pick = [&](int low, int high) { return low + static_cast<int>(random() % static_cast<unsigned>(high - low + 1)); };
    std::uint64_t differ = 0, holes = 0, lit = 0;
    for (int round = 0; round < kRounds; ++round) {
        std::vector<Line> lines;
        for (int i = 0; i < kLines; ++i) {
            const int x = pick(0, 500 * 16), y = (i * 11 + 4) * 16 + pick(0, 15), length = pick(16, 130 * 16);
            const int kind = round % 4;
            if (kind == 0) lines.push_back({x / 16 * 16 + 8, y, x / 16 * 16 + 8 + length / 16 * 16, y});  // whole length from half a pixel
            else if (kind == 1) lines.push_back({x + length, y, x, y});                                   // leftwards, any place
            else if (kind == 2) lines.push_back({(i * 15 + 5) * 16 + pick(0, 15), y / 4, (i * 15 + 5) * 16 + 8, y / 4});
            else lines.push_back({x, y, pick(0, 639 * 16), pick(0, 447 * 16)});
            if (kind == 2) lines.back().x1 = lines.back().x0, lines.back().y1 = lines.back().y0 + length;  // downwards
        }
        std::vector<std::uint32_t> words(kMemorySize / 4, 0), clut(512, 0);
        std::memset(memory(), 0, kMemorySize);
        if (card) gpu::write_state(words, 1, clut);
        ++g_setup_generation;
        for (std::size_t i = 0; i < lines.size(); ++i) {
            Vertex v[2];
            vertices(lines[i], static_cast<std::uint32_t>(i * 5 + 1), v);
            raster::draw(s, v, 2);
            if (card) gpu::draw(s, v, 2);
        }
        std::memcpy(words.data(), memory(), kMemorySize);
        const std::vector<std::uint32_t> soft = picture(words.data(), 1);
        for (std::uint32_t p : soft) lit += p != 0;
        std::vector<std::vector<std::uint32_t>> all{soft};
        if (card) {
            std::uint32_t scale = 1;
            gpu::read_state(words, scale, clut);
            all.push_back(picture(words.data(), scale * scale));
            for (std::size_t i = 0; i < soft.size(); ++i) differ += soft[i] != all[1][i];
        }
        if (round % 4 == 0)
            for (const auto &p : all)
                for (std::size_t i = 0; i < lines.size(); ++i) {
                    const std::uint32_t colour = static_cast<std::uint32_t>(i * 5 + 1) | 0xFF0000u;
                    std::vector<int> along;
                    for (std::uint32_t y = 0; y < kH; ++y)
                        for (std::uint32_t x = 0; x < kW; ++x)
                            if (p[y * kW + x] == colour) along.push_back(static_cast<int>(x));
                    if (along.empty()) { ++holes; continue; }
                    const auto [low, high] = std::minmax_element(along.begin(), along.end());
                    holes += static_cast<std::uint64_t>(*high - *low + 1 - static_cast<int>(along.size()));
                }
    }
    std::uint64_t gaps = 0;
    for (int round = 0; round < kRounds; ++round) {
        constexpr int kChains = 7, kParts = 6;
        const bool steep = round & 1, back = round & 2;
        std::vector<std::uint32_t> words(kMemorySize / 4, 0), clut(512, 0);
        std::memset(memory(), 0, kMemorySize);
        if (card) gpu::write_state(words, 1, clut);
        ++g_setup_generation;
        int first[kChains], last[kChains];
        const auto pixel = [](int at) { return (at + 8) >> 4; };  // positive places only
        for (int c = 0; c < kChains; ++c) {
            const int middle = (c * 60 + 30) * 16;  // each chain keeps to a lane of its own
            int along = 20 * 16 + pick(0, 15), side = middle;
            std::vector<Line> parts;
            for (int i = 0; i < kParts; ++i) {
                const int length = pick(17, 60 * 16), far = along + length;
                const int most = std::min(length - 1, 20 * 16), aside = std::clamp(side + pick(-most, most), middle - 25 * 16, middle + 25 * 16);
                parts.push_back(steep ? Line{side, along, aside, far} : Line{along, side, far, aside});
                along = far, side = aside;
            }
            first[c] = pixel(steep ? parts.front().y0 : parts.front().x0), last[c] = pixel(along) - 1;
            if (back) {
                first[c] += 1, last[c] += 1;  // the end that is left out is the other one
                for (Line &l : parts) l = {l.x1, l.y1, l.x0, l.y0};
            }
            for (const Line &l : parts) {
                Vertex v[2];
                vertices(l, static_cast<std::uint32_t>(c + 1), v);
                raster::draw(s, v, 2);
                if (card) gpu::draw(s, v, 2);
            }
        }
        std::memcpy(words.data(), memory(), kMemorySize);
        std::vector<std::vector<std::uint32_t>> all{picture(words.data(), 1)};
        if (card) {
            std::uint32_t scale = 1;
            gpu::read_state(words, scale, clut);
            all.push_back(picture(words.data(), scale * scale));
            for (std::size_t i = 0; i < all[0].size(); ++i) differ += all[0][i] != all[1][i];
        }
        for (const auto &p : all)
            for (int c = 0; c < kChains; ++c)
                for (int at = first[c]; at <= last[c] && at < static_cast<int>(steep ? kH : kW); ++at) {
                    int found = 0;
                    for (int side = c * 60; side < c * 60 + 60; ++side) found += p[static_cast<std::size_t>(steep ? at : side) * kW + static_cast<std::size_t>(steep ? side : at)] != 0;
                    gaps += found != 1;
                }
    }
    std::printf("line chains: %llu places without exactly one pixel\n", static_cast<unsigned long long>(gaps));
    std::printf("lines: %llu pixels lit, %llu holes, %llu pixels differ between software and card%s\n", static_cast<unsigned long long>(lit),
                static_cast<unsigned long long>(holes), static_cast<unsigned long long>(differ), card ? "" : " (no card, not compared)");
    return lit == 0 || holes || gaps || differ;
}
