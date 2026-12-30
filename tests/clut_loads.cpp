// No game data: many palette loads one after the other, as a game makes that changes the palette for every sprite. The card does up to a few
// hundred in one command, cut into chunks that run at the same time (load_clut in runtime/src/gs/gpu/gs.wgsl); each chunk has to know what
// the loads before it left behind. The palette after every sequence is compared with one filled load by load. tests/clut_loads.py runs this.
#include "gs/gs.hpp"
#include "gs/gpu/gpu.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <random>
#include <vector>

using namespace ps2::gs;

namespace {
struct Load {
    std::uint32_t cbp, cpsm, csm, csa, cbw, cou, cov;
    bool eight;
};

void model(std::vector<std::uint32_t> &clut, const Load &l) {
    const std::uint32_t start = l.csm ? l.csa * 16 : l.eight ? 0 : (l.csa & 15) * 16;
    for (std::uint32_t k = 0; k < (l.eight ? 256u : 16u); ++k) {
        std::uint32_t x = k & 7, y = k >> 3, bw = 1;
        if (l.csm) {
            x = l.cou * 16 + k;
            y = l.cov;
            bw = l.cbw;
        } else if (l.eight) {  // CSM1 stores 256 colours in columns of 8
            const std::uint32_t j = (k & ~0x18u) | ((k & 0x08u) << 1) | ((k & 0x10u) >> 1);
            x = j & 15;
            y = j >> 4;
        }
        clut[(start + k) & 511] = read_pixel(l.cpsm, l.cbp, bw, x, y);
    }
}
}  // namespace

int main() {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    init();
    if (gpu::mode() != gpu::Mode::primary) return 77;
    std::mt19937 rng(11);
    std::vector<std::uint32_t> vram(kMemorySize / 4), clut(512), want(512);
    for (std::uint32_t &w : vram) w = static_cast<std::uint32_t>(rng());
    for (std::uint32_t &w : want) w = static_cast<std::uint32_t>(rng());
    std::memcpy(memory(), vram.data(), kMemorySize);
    gpu::write_state(vram, 1, want);
    int failed = 0, loads = 0;
    for (int round = 0; round < 150; ++round) {
        // around the edges of the chunks of 16, and some long ones
        const int count = round < 100 ? 1 + round : 1 + static_cast<int>(rng() % 600);
        const std::uint32_t small = static_cast<std::uint32_t>(rng() % 3);  // mostly 16 entries at a time in one round of three, so old ones stay
        for (int i = 0; i < count; ++i) {
            Load l{};
            l.eight = small ? rng() % 40 == 0 : rng() % 2 == 0;
            l.csm = rng() % 3 == 0;
            static constexpr std::uint32_t formats[] = {PSMCT32, PSMCT16, PSMCT16S};
            l.cpsm = l.csm ? static_cast<std::uint32_t>(PSMCT16) : formats[rng() % 3];
            l.csa = static_cast<std::uint32_t>(rng() % (l.csm ? 32 : 16));
            l.cbp = static_cast<std::uint32_t>(rng() % 0x3F00);
            l.cbw = 1 + static_cast<std::uint32_t>(rng() % 8);
            l.cou = static_cast<std::uint32_t>(rng() % 48);
            l.cov = static_cast<std::uint32_t>(rng() % 64);
            if (l.csm) l.cbp &= 0x1FE0;
            const std::uint64_t tex0 = (std::uint64_t{l.eight ? static_cast<std::uint32_t>(PSMT8) : static_cast<std::uint32_t>(PSMT4)} << 20) | (std::uint64_t{l.cbp} << 37) |
                                       (std::uint64_t{l.cpsm} << 51) | (std::uint64_t{l.csm} << 55) | (std::uint64_t{l.csa} << 56) | (1ull << 61);
            gpu::load_clut(tex0, l.cbw | (std::uint64_t{l.cou} << 6) | (std::uint64_t{l.cov} << 12));
            model(want, l);
        }
        loads += count;
        std::uint32_t scale = 0;
        gpu::read_state(vram, scale, clut);
        int wrong = 0, first = -1;
        for (int k = 0; k < 512; ++k)
            if (clut[k] != want[k]) {
                if (!wrong++) first = k;
            }
        if (wrong && failed++ < 5) std::printf("round %d, %d loads: %d entries differ, the first is %d: %08x, not %08x\n", round, count, wrong, first, clut[first], want[first]);
    }
    std::printf("clut loads: %d loads in 150 sequences\nclut loads: %d failed\n", loads, failed);
    return failed != 0;
}
