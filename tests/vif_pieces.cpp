// No game data: a VIF1 command list gives the same memory, registers and GS writes however the DMA cuts it up: command by command, at random
// places, or all at once. Some commands carry the interrupt bit, which stalls the unit until the game lets it go on.
// Build and run: ninja ps2vifpiecestest && build/<dir>/ps2vifpiecestest
#include "gs/gif.hpp"
#include "gs/gs.hpp"
#include "hw.hpp"
#include "ps2/vu_ops.hpp"
#include "vif.hpp"
#include "vu_micro.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <random>
#include <vector>

namespace {
using Command = std::vector<std::uint32_t>;

std::vector<Command> list(std::mt19937 &generator) {
    const auto rng = [&] { return static_cast<std::uint32_t>(generator()); };
    std::vector<Command> out;
    std::uint32_t frame = 0;
    for (int i = 0; i < 150; ++i) {
        const auto fill = [&](Command &c, std::size_t n) { while (n--) c.push_back(rng()); };
        Command c;
        switch (rng() % 10) {
        case 0: c = {0u}; break;                                        // NOP
        case 1: c = {0x01000000u | (rng() % 2 ? 0x0101u : 0x0104u)}; break;  // STCYCL: as they come, or one of four written
        case 2: c = {0x05000000u | rng() % 3}; break;                   // STMOD
        case 3: c = {0x20000000u, rng()}; break;                        // STMASK
        case 4: c = {rng() % 2 ? 0x30000000u : 0x31000000u}; fill(c, 4); break;  // STROW, STCOL
        case 5: c = {0x07000000u | (rng() & 0xFFFFu)}; break;           // MARK
        case 6: {                                                       // DIRECT with a packet that writes FRAME_1
            const std::uint32_t loops = 1 + rng() % 30;
            c = {0x50000000u | (loops + 1), loops | 0x8000u, 1u << 28, 0xEu, 0u};
            for (std::uint32_t k = 0; k < loops; ++k) c.insert(c.end(), {++frame, 0u, 0x4Cu, 0u});
            break;
        }
        default: {                                                      // UNPACK S-32, V2-16, V4-8, V4-32, V3-32, with and without the mask
            static constexpr std::uint32_t kinds[5][2] = {{0x60u, 32}, {0x65u, 32}, {0x6Eu, 32}, {0x6Cu, 128}, {0x68u, 96}};
            const auto &k = kinds[rng() % 5];
            const std::uint32_t num = 1 + rng() % 60;
            c = {(k[0] | (rng() % 3 ? 0u : 0x10u)) << 24 | num << 16 | (rng() & 0x4000u) | rng() % 900};
            fill(c, num * k[1] / 32);
        }
        }
        if (rng() % 12 == 0) c[0] |= 0x80000000u;
        out.push_back(std::move(c));
    }
    return out;
}

struct Result {
    std::vector<std::uint8_t> memory;
    std::vector<std::uint32_t> registers;
    std::uint64_t frame = 0;
    std::uint32_t stalls = 0;
    bool operator==(const Result &) const = default;
};

// late: how many further pieces arrive before the game answers a stall
Result feed(const std::vector<std::vector<std::uint32_t>> &pieces, std::uint32_t late) {
    ps2::gif::reset();
    ps2::gif::render_reset();
    ps2::vif::reset();
    std::memset(ps2::g_vu1_mem, 0, 16384);
    ps2::gs::g_state.ctx[0].frame = 0;
    Result r;
    const auto go_on = [&] {
        ++r.stalls;
        ps2::vif::write(1, 0x10, 8);  // FBRST.STC
    };
    std::uint32_t waiting = 0;
    for (const auto &p : pieces) {
        ps2::vif::transfer_words(1, p.data(), static_cast<std::uint32_t>(p.size()));
        if (ps2::vif::stalled(1) && ++waiting > late) {
            waiting = 0;
            while (ps2::vif::stalled(1)) go_on();
        }
    }
    while (ps2::vif::stalled(1)) go_on();
    ps2::vif::flush(1);
    r.memory.assign(ps2::g_vu1_mem, ps2::g_vu1_mem + 16384);
    for (std::uint32_t reg = 0; reg < 0x180; reg += 0x10) r.registers.push_back(ps2::vif::read(1, reg));
    r.frame = ps2::gs::g_state.ctx[0].frame;
    return r;
}
}  // namespace

int main() {
    int failed = 0;
    std::uint64_t cuts = 0, stalls = 0;
    ps2::vu::reset();
    for (std::uint32_t seed = 1; seed <= 400; ++seed) {
        std::mt19937 rng(seed);
        const std::vector<Command> commands = list(rng);
        const Result want = feed(commands, 0);
        stalls += want.stalls;
        std::vector<std::uint32_t> all;
        for (const Command &c : commands) all.insert(all.end(), c.begin(), c.end());
        if (!(feed({all}, 0) == want)) ++failed, std::fprintf(stderr, "FAIL: list %u at once\n", seed);
        for (std::uint32_t longest : {3u, 20u, 200u, 1500u})
            for (std::uint32_t late : {0u, 2u}) {
                std::vector<std::vector<std::uint32_t>> pieces;
                for (std::size_t at = 0; at < all.size();) {
                    const std::size_t n = std::min<std::size_t>(1 + rng() % longest, all.size() - at);
                    pieces.emplace_back(all.begin() + static_cast<std::ptrdiff_t>(at), all.begin() + static_cast<std::ptrdiff_t>(at + n));
                    at += n;
                }
                cuts += pieces.size();
                if (!(feed(pieces, late) == want)) ++failed, std::fprintf(stderr, "FAIL: list %u in pieces of up to %u words, stalls answered %u pieces later\n", seed, longest, late);
            }
    }
    if (stalls < 1000) ++failed, std::fprintf(stderr, "FAIL: only %llu stalls\n", static_cast<unsigned long long>(stalls));
    std::printf("vif pieces: 400 lists, %llu pieces, %llu stalls, %d failed\n", static_cast<unsigned long long>(cuts), static_cast<unsigned long long>(stalls), failed);
    return failed ? 1 : 0;
}
