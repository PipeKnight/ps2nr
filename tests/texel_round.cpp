// No game data: a 2D piece made of two triangles, drawn 1:1 from a sheet, shows exactly its own texels (runtime/src/gs/raster.cpp).
//
// A triangle's weights add up to 1 only nearly. A texture coordinate that is a whole texel came out a hair below it on some pixels, which
// then showed the texel before it: dots from the neighbouring piece of the sheet along a letter's or an icon's first row or column.
// Every texel of the sheet here has a colour of its own, so a single wrong pixel is seen. Random pieces at whole and fractional places,
// split along either diagonal, turned over or not. The software renderer only; tests/scale_edges.py does the same on a graphics card.
//   ninja ps2texelroundtest && ./ps2texelroundtest
#include "gs/gs.hpp"
#include "gs/raster.hpp"
#include "ps2/os.hpp"

#include <cstdint>
#include <cstdio>

using namespace ps2::gs;

namespace {
constexpr std::uint32_t kW = 512, kH = 256;  // the frame: PSMCT32 at block 0
constexpr std::uint32_t kTexBp = 0x2000;     // a 256x256 PSMCT32 sheet

std::uint64_t g_seed = 1;
int rnd(int n) {
    g_seed ^= g_seed << 13;
    g_seed ^= g_seed >> 7;
    g_seed ^= g_seed << 17;
    return static_cast<int>((g_seed >> 16) % static_cast<unsigned>(n));
}

constexpr std::uint32_t colour(int u, int v) { return 0x80000000u | 0x010000u | static_cast<std::uint32_t>(v) << 8 | static_cast<std::uint32_t>(u); }

State make_state() {
    State s{};
    s.prim = 3u | 0x10u | 0x100u;  // triangles, textured, UV, no blending
    s.prmodecont = 1;
    Context &x = s.ctx[0];
    x.frame = (std::uint64_t{kW / 64} << 16) | (std::uint64_t{PSMCT32} << 24);
    x.zbuf = 0x100ull | (std::uint64_t{1} << 32);  // depth not written
    x.scissor = (kW - 1ull) << 16 | ((kH - 1ull) << 48);
    x.test = (1ull << 16) | (1ull << 17);  // depth test on, always passes
    x.tex0 = kTexBp | (std::uint64_t{4} << 14) | (std::uint64_t{PSMCT32} << 20) | (std::uint64_t{8} << 26) | (std::uint64_t{8} << 30) |
             (std::uint64_t{1} << 34) | (std::uint64_t{1} << 35);  // 256x256, RGBA, decal
    x.clamp = 1 | (1 << 2);
    return s;
}

// x, y, u and v in sixteenths
Vertex vtx(int x, int y, int u, int v) {
    Vertex p{};
    p.x = static_cast<std::uint32_t>(x);
    p.y = static_cast<std::uint32_t>(y);
    p.z = 0x100;
    p.r = p.g = p.b = p.a = 0x80;
    p.q = 1.0f;
    p.u = static_cast<std::uint32_t>(u);
    p.v = static_cast<std::uint32_t>(v);
    return p;
}
}  // namespace

int main() {
    ps2::os::set_env("PS2_GS", "cpu");
    init();
    for (int v = 0; v < 256; ++v)
        for (int u = 0; u < 256; ++u) write_pixel(PSMCT32, kTexBp, 4, static_cast<std::uint32_t>(u), static_cast<std::uint32_t>(v), colour(u, v));
    const State s = make_state();
    int pieces = 0, bad_pieces = 0, bad = 0, pixels = 0;
    for (; pieces < 4000; ++pieces) {
        const int w = 1 + rnd(64), h = 1 + rnd(64), u0 = 1 + rnd(255 - w), v0 = 1 + rnd(255 - h);
        const bool turned = rnd(4) == 0;  // the picture runs from right to left
        const int x0 = rnd(static_cast<int>(kW) - 65) * 16 + (rnd(2) ? rnd(16) : 0), y0 = rnd(static_cast<int>(kH) - 65) * 16 + (rnd(2) ? rnd(16) : 0);
        const int px = (x0 + 15) / 16, py = (y0 + 15) / 16;  // the first pixel, which shows the piece's first texel
        const int fx = px * 16 - x0, fy = py * 16 - y0, x1 = x0 + w * 16, y1 = y0 + h * 16;
        const int va = v0 * 16 - fy, vb = va + h * 16;
        const int ua = turned ? (u0 + w - 1) * 16 + fx : u0 * 16 - fx, ub = turned ? ua - w * 16 : ua + w * 16;
        for (int y = py; y < py + h; ++y)
            for (int x = px; x < px + w; ++x) write_pixel(PSMCT32, 0, kW / 64, static_cast<std::uint32_t>(x), static_cast<std::uint32_t>(y), 0);
        const Vertex tl = vtx(x0, y0, ua, va), tr = vtx(x1, y0, ub, va), bl = vtx(x0, y1, ua, vb), br = vtx(x1, y1, ub, vb);
        const bool other = rnd(2) != 0;
        const Vertex a[3] = {tl, tr, other ? br : bl}, b[3] = {other ? tl : tr, br, bl};
        ++g_setup_generation;
        raster::draw(s, a, 3);
        raster::draw(s, b, 3);
        int wrong = 0;
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x) {
                const std::uint32_t got = read_pixel(PSMCT32, 0, kW / 64, static_cast<std::uint32_t>(px + x), static_cast<std::uint32_t>(py + y));
                const std::uint32_t want = colour(turned ? u0 + w - 1 - x : u0 + x, v0 + y);
                ++pixels;
                if (got == want) continue;
                if (!wrong++ && bad_pieces < 5)
                    std::printf("piece %d, %dx%d at %d/16,%d/16: pixel %d,%d shows %08x, not %08x\n", pieces, w, h, x0, y0, x, y, got, want);
            }
        bad += wrong;
        bad_pieces += wrong != 0;
    }
    std::printf("texel round: %d pieces, %d pixels, %d wrong pixels in %d pieces\ntexel round: %d failed\n", pieces, pixels, bad, bad_pieces, bad_pieces);
    return bad_pieces != 0;
}
