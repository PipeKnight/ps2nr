// ERCPR, the reciprocal of the elementary-function unit, in the form this game's profile chose (kReciprocalAsDivide, ps2/vu_ops.hpp). No game data.
//   false: the console's last digit
//   true:  the number that DIV gives with 1 above the line, to the last bit. A game drew a road with the one and the bright layer on it with the other:
//          the layer fell behind the road for single pictures, which showed as dark shapes.
// Build: ninja ps2reciprocaltest (prints "reciprocal: 0 failed").
#include "ps2/vu_ops.hpp"

#include <cstdint>
#include <cstdio>

int main() {
    using namespace ps2;
    Vu0Regs r{};
    int failed = 0;
    unsigned long long checked = 0, apart = 0, wrong = 0;
    const auto check = [&](std::uint32_t x) {
        r.vf[1].w[0] = x;
        vuops::efu(r, 0x7A, 1, 0);
        const std::uint32_t reciprocal = r.p, divided = fp::div(fp::kOne, x).value, want = vuops::kReciprocalAsDivide ? divided : vuops::efu_reciprocal(x);
        ++checked, apart += divided != vuops::efu_reciprocal(x);
        if (reciprocal != want && wrong++ < 10) std::printf("FAIL 1 / %08X: ERCPR %08X, want %08X\n", x, reciprocal, want);
    };
    // the corner from the game, zeros, a denormal, the largest and the smallest numbers, one, and values beyond a PC float's range
    for (const std::uint32_t x : {0x41455940u, 0u, 0x80000000u, 0x00000001u, 0x00800000u, 0x7F7FFFFFu, 0x7FFFFFFFu, 0xFFFFFFFFu, 0x7F800000u, 0x3F800000u, 0xBF800000u}) check(x);
    std::uint64_t s = 1;
    for (int i = 0; i < 1000000; ++i) {
        s = s * 6364136223846793005ull + 1442695040888963407ull;
        check(static_cast<std::uint32_t>(s >> 32));
    }
    failed += wrong != 0;
    if (!apart) ++failed, std::printf("FAIL the two forms never differ, so this test shows nothing\n");
    std::printf("ERCPR as %s: %llu numbers, the two forms differ for %llu\nreciprocal: %d failed\n", vuops::kReciprocalAsDivide ? "DIV" : "the console", checked, apart, failed);
    return failed != 0;
}
