// No game data: a loud reverb keeps its sign (mul15() in runtime/src/iop/spu2.cpp). The four echoes and the two all-pass filters add up to about
// five times the 16-bit range before the result is cut, and the product of such a sum with a volume does not fit into 32 bits. It then
// wrapped around: where the echo should stand at the rail, the output was close to silence, a click whenever a sum crossed that line.
//
// The whole reverb memory holds one value and nothing it writes is read again within this run, so every step makes the same numbers and the
// result can be worked out by hand; expected() does it with 64 bits. Cases, on both cores and with both signs: a quiet set-up whose products
// fit into 32 bits (the same before and after the change) and a loud one. Left and right may differ by a few steps of rounding.
#include "iop/iop.hpp"
#include "iop/kernel.hpp"
#include "iop/spu2.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <vector>

namespace {
namespace iop = ps2::iop;
namespace spu2 = ps2::iop::spu2;

constexpr std::uint32_t kSpu2 = 0x1F900000u, kRing = 0x40000u;
void reg(std::uint32_t offset, std::uint32_t value) { spu2::write(kSpu2 + offset, value & 0xFFFFu, 2); }

struct Volumes {
    std::uint16_t comb, apf1, apf2;
};

int expected(std::int64_t cell, const Volumes &v) {
    const auto times = [](std::int64_t sample, std::uint16_t volume) { return sample * static_cast<std::int16_t>(volume) >> 15; };
    const std::int64_t first = 4 * times(cell, v.comb) - times(cell, v.apf1), second = cell + times(first, v.apf1) - times(cell, v.apf2);
    return static_cast<int>(std::clamp<std::int64_t>(cell + times(second, v.apf2), -32768, 32767));
}

struct Result {
    int left, right;
};

Result play(unsigned core, std::int16_t cell, const Volumes &v) {
    iop::reset();
    std::vector<std::int16_t> out;
    spu2::set_sink([&out](const std::int16_t *s, std::size_t frames) { out.insert(out.end(), s, s + frames * 2); });
    std::fill_n(spu2::ram() + kRing, 0x10000, static_cast<std::uint16_t>(cell));
    const std::uint32_t k = core * 0x400u, master = 0x760u + core * 0x28u;
    const auto address = [k](std::uint32_t offset, std::uint32_t value) { reg(k + offset, value >> 16); reg(k + offset + 2, value); };
    address(0x2E0, kRing);
    reg(k + 0x33C, kRing >> 16);
    // read at 0x1000 to 0x2000, written from 0x8000 on: a written cell comes round after 0x6000 steps, a quarter of a second
    for (std::uint32_t i = 0; i < 22; ++i) address(0x2E4 + i * 4, 0x2000);
    for (std::uint32_t i : {0u, 1u}) address(0x2E4 + i * 4, 0x7000 + i * 0x800);                           // how far back the filters read
    for (std::uint32_t i : {2u, 3u, 10u, 11u, 18u, 19u, 20u, 21u}) address(0x2E4 + i * 4, 0x8000 + i * 0x80);  // what is written
    for (std::uint32_t i = 0; i < 10; ++i) reg(master + 0x14 + i * 2, i >= 1 && i <= 4 ? v.comb : i == 6 ? v.apf1 : i == 7 ? v.apf2 : 0);
    for (std::uint32_t side : {0u, 2u}) {
        reg(master + side, 0x3FFF);
        reg(master + 4 + side, 0x7FFF);     // the echo's volume
        reg(0x788u + side, 0x3FFF);         // core 0 is heard through core 1
        reg(0x788u + 8 + side, 0x7FFF);
    }
    for (std::uint32_t c = 0; c < 2; ++c) reg(c * 0x400u + 0x19A, c == core ? 0x8080u : 0x8000u);
    reg(0x400u + 0x198, 0x0FFF);            // core 1 passes everything on
    iop::run(3'000'000);
    spu2::set_sink(nullptr);
    if (out.size() < 2) return {1000000, 1000000};  // no sound at all
    return {out[out.size() - 2], out[out.size() - 1]};
}

}  // namespace

int main() {
    int failed = 0;
    constexpr Volumes kQuiet{0x1000, 0x2000, 0x2000}, kLoud{0x7FFF, 0x8000, 0x7FFF};
    for (unsigned core = 0; core < 2; ++core)
        for (const Volumes *v : {&kQuiet, &kLoud})
            for (int cell : {12000, -12000, 32767, -32768}) {
                const int want = expected(cell, *v);
                const Result got = play(core, static_cast<std::int16_t>(cell), *v);
                // The filter and up to four volumes just below 1 (core 0 is heard through core 1) take a few steps each. A product that wraps
                // around is off by thousands.
                const bool ok = std::abs(got.left - want) <= 16 && std::abs(got.right - want) <= 16;
                failed += !ok;
                std::printf("%s core %u, %s, memory %6d: output %6d %6d, by hand %6d\n", ok ? "ok  " : "FAIL", core, v == &kLoud ? "loud " : "quiet", cell, got.left, got.right, want);
            }
    std::printf("spu2 reverb loud: %d failed\n", failed);
    return failed ? 1 : 0;
}
