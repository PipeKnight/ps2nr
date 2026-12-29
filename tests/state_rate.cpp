// Exercise the disk format in memory, including the pending V-blank deadline.
#include "hw.hpp"
#include "ps2/state.hpp"
#include "ps2/system.hpp"
#include <cstdio>

namespace ps2 { void machine_state(state::Stream &); }

namespace {
using namespace ps2;
int failed = 0;
constexpr std::uint64_t pal = 5898240, ntsc = 4920115;  // field zero

void check(const char *name, unsigned mode, bool saved_pal, bool force, bool selected_pal, bool expected_pal, unsigned divisor = 1) {
    g_options.rate_forced = true;
    g_options.pal = saved_pal;
    hw::gs_set_crt(1, mode, 1);
    const auto period = saved_pal ? pal : ntsc;
    schedule(hw::kEventVblank, now() + period / divisor, [] {});
    state::Writer bytes;
    machine_state(bytes);

    // The host and the game can both be in a different mode before loading.
    hw::gs_set_crt(1, mode == 3 ? 2 : 3, 1);
    g_options.rate_forced = force;
    g_options.pal = selected_pal;
    const bool loaded = load_state(bytes.out.data(), bytes.out.size());
    const auto remaining = scheduled_at(hw::kEventVblank) - now();
    const auto expected = (expected_pal ? pal : ntsc) / divisor;
    const bool ok = loaded && hw::crt_mode() == mode && g_options.pal == expected_pal &&
                    remaining == expected && hblank_cycles() == (expected_pal ? 18874u : 18743u);
    std::printf("%s %s: %s, %llu cycles left (expected %llu)\n", ok ? "ok" : "FAIL", name,
                g_options.pal ? "PAL" : "NTSC", static_cast<unsigned long long>(remaining), static_cast<unsigned long long>(expected));
    failed += !ok;
}
}

int main() {
    ps2::boot(0x100000, {});
    check("no CRT mode", 0, true, false, false, true);
    check("NTSC saved under --pal", 2, true, false, true, false);
    check("PAL saved under --ntsc", 3, false, false, false, true);
    check("progressive", 0x50, true, false, true, false);
    check("PAL unchanged", 3, true, false, false, true);
    check("NTSC unchanged", 2, false, false, true, false);
    check("--pal wins", 2, false, true, true, true);
    check("--ntsc wins", 3, true, true, false, false);
    check("half a PAL field left", 2, true, false, true, false, 2);
    std::printf("state rate: %d failed\n", failed);
    return failed != 0;
}
