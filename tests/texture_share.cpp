// No game data: batches of hundreds of shapes that share a few dozen textures, as games draw them. tests/texture_share.py runs this with the
// textures decoded ahead (runtime/src/gs/gpu/decode_index.hpp finds the shared ones) and with every texel read in place, and compares.
#include "gs/gs.hpp"
#include "gs/gpu/gpu.hpp"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <vector>

using namespace ps2::gs;

namespace {
constexpr std::uint32_t kW = 512, kH = 256;

struct Texture {
    std::uint32_t tbp, tbw, psm, tw, th, csa;
};

State state_of(const Texture &t, bool linear) {
    State s{};
    s.prim = 6u | 0x10u | 0x100u;  // SPRITE, textured, by texel
    s.prmodecont = 1;
    s.colclamp = 1;
    s.texa = 0x80ull | (0x80ull << 32);
    Context &x = s.ctx[0];
    x.frame = std::uint64_t{kW / 64} << 16;
    x.zbuf = (0x800u / 32u) | (1ull << 32);  // not written
    x.scissor = ((kW - 1ull) << 16) | ((kH - 1ull) << 48);
    x.test = (1ull << 16) | (1ull << 17);  // depth test: always
    x.tex0 = t.tbp | (std::uint64_t{t.tbw} << 14) | (std::uint64_t{t.psm} << 20) | (std::uint64_t{t.tw} << 26) | (std::uint64_t{t.th} << 30) | (1ull << 34) | (1ull << 35) |
             (std::uint64_t{t.csa} << 56);
    x.tex1 = linear ? (1ull << 5) | (1ull << 6) : 0ull;
    return s;
}

std::uint64_t hash(const std::vector<std::uint32_t> &v) {
    std::uint64_t h = 0xCBF29CE484222325ull;
    for (std::uint32_t w : v) h = (h ^ w) * 0x100000001B3ull;
    return h;
}
}  // namespace

int main() {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    init();
    if (gpu::mode() != gpu::Mode::primary) return 77;
    std::mt19937 rng(5);
    std::vector<std::uint32_t> vram(kMemorySize / 4), clut(512);
    for (std::uint32_t &w : vram) w = static_cast<std::uint32_t>(rng());
    for (std::uint32_t &w : clut) w = static_cast<std::uint32_t>(rng());
    gpu::write_state(vram, 1, clut);
    for (int batch = 0; batch < 8; ++batch) {
        std::vector<Texture> textures;
        for (int i = 0; i < 6 + batch * 8; ++i) {
            static constexpr std::uint32_t formats[] = {PSMCT32, PSMCT16, PSMT8, PSMT4};
            const std::uint32_t psm = formats[rng() % 4], tw = 5 + rng() % 3, th = 5 + rng() % 3;
            textures.push_back({static_cast<std::uint32_t>(0x1000 + (rng() % 0x170) * 32), 2u, psm, tw, th, psm == PSMT4 ? static_cast<std::uint32_t>(rng() % 16) : 0u});
        }
        for (int i = 0; i < 300; ++i) {
            const Texture &t = textures[rng() % textures.size()];
            const State s = state_of(t, rng() % 3 == 0);
            ++g_setup_generation;
            const std::uint32_t w = 1u << t.tw, h = 1u << t.th, x = static_cast<std::uint32_t>(rng() % (kW - w)), y = static_cast<std::uint32_t>(rng() % (kH - h));
            Vertex v[2]{};
            for (std::uint32_t k = 0; k < 2; ++k) {
                v[k].x = (x + k * w) * 16;
                v[k].y = (y + k * h) * 16;
                v[k].u = k * w * 16;
                v[k].v = k * h * 16;
                v[k].r = v[k].g = v[k].b = v[k].a = 0x80;
                v[k].q = 1.0f;
            }
            gpu::draw(s, v, 2);
        }
        std::uint32_t scale = 0;
        gpu::read_state(vram, scale, clut);
        std::printf("BATCH %d scale %u memory %016llx\n", batch, scale, static_cast<unsigned long long>(hash(vram)));
    }
    gpu::stats();
    return 0;
}
