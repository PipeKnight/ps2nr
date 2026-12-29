// ninja ps2snapshottest && python tests/run_ahead.py <path to ps2snapshottest>
#include "gs/gs.hpp"
#include "dispatch_cache.hpp"
#include "hw.hpp"
#include "iop/sio2.hpp"
#include "ps2/generated.hpp"
#include "ps2/snapshot.hpp"
#include "ps2/system.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

void test_snapshot_gs();
void test_snapshot_iop();

namespace {
using namespace ps2;
constexpr std::uint32_t entry = 0x100000;
// Disk states store Cpu verbatim. The temporary branch target has to fit in
// the original alignment gap before VU0.
static_assert(offsetof(Cpu, vu0) == 704 && sizeof(Cpu) == 1456);

void check(bool ok, const char *why) {
    if (ok) return;
    std::fprintf(stderr, "snapshot failed: %s\n", why);
    std::abort();
}

void memory_test() {
    std::uint64_t previous = 0;
    std::uint8_t dma[32];
    std::fill_n(dma, sizeof dma, 0xA5);
    std::uint8_t *const locations[] = {
        g_ram + 4095, g_ram + 4096, g_ram + kRamSize - 1, g_spr,
        g_vu0_code, g_vu0_mem + 4095, g_vu1_code + 8192, g_vu1_mem + 16383,
    };
    for (unsigned round = 0; round < 32; ++round) {
        // Include writes to previously clean pages between checkpoints.
        auto &fresh = g_ram[0x200000 + round * 4096];
        fresh = round + 1;
        for (auto *p : locations) *p = round;
        g_cpu.r[5].w[0] = round;
        const auto epoch = *soft_epoch_ptr();
        check(snapshot::save() && !snapshot::save(), "single active checkpoint");
        check(*soft_epoch_ptr() != epoch && *soft_epoch_ptr() != previous, "reused validation epoch");
        bump_soft_epoch();
        previous = *soft_epoch_ptr();
        fresh = 0;
        g_cpu.r[5].w[0] = 100;
        std::memcpy(g_ram + 0x3FFFF0, dma, sizeof dma);
        for (auto *p : locations) *p ^= 255;
        snapshot::restore();
        check(*soft_epoch_ptr() == epoch, "committed validation epoch");
        check(g_ram[0x3FFFFF] == 0 && g_ram[0x400000] == 0, "DMA crossing a page boundary");
        check(fresh == round + 1 && g_cpu.r[5].w[0] == round, "committed write or CPU register");
        for (auto *p : locations) check(*p == round, "EE, scratchpad or VU write");
    }
    check(snapshot::save(), "prepare early termination");
    halt("predicted end");
    check(halted(), "guest did not stop");
    snapshot::discard();
    check(!halted() && !snapshot::speculating(), "predicted end stopped the real timeline");
}

void benchmark(unsigned pages) {
    using Clock = std::chrono::steady_clock;
    std::vector<double> us;
    for (int i = -20; i < 300; ++i) {
        const auto start = Clock::now();
        check(snapshot::save(), "benchmark save");
        const auto saved = Clock::now();
        for (unsigned j = 0; j < pages; ++j) g_ram[0x400000 + 4096 * j] ^= 1;
        const auto written = Clock::now();
        snapshot::restore();
        const auto end = Clock::now();
        check(snapshot::dirty_pages() == pages && !g_ram[0x400000], "dirty page count or restore");
        if (i >= 0) us.push_back(std::chrono::duration<double, std::micro>((saved - start) + (end - written)).count());
    }
    std::sort(us.begin(), us.end());
    std::printf("machine save + restore, %u pages, median %.1f us, p95 %.1f us\n", pages, us[150], us[285]);
    snapshot::discard();
}

std::vector<unsigned> exchange(unsigned port, std::vector<unsigned> command) {
    namespace pad = iop::sio2;
    pad::write(0x1F808268, 0xC);
    const unsigned size = static_cast<unsigned>(command.size());
    pad::write(0x1F808200, port | (size << 8) | (size << 18));
    for (unsigned byte : command) pad::write(0x1F808260, byte);
    for (auto &byte : command) byte = pad::read(0x1F808264);
    return command;
}

void check_multitap(unsigned frame) {
    for (unsigned slot : {1u, 2u, 3u, 0u}) {
        const auto select = exchange(2, {0x21, 0x21, slot, 0, 0, 0, 0});
        check(select[5] == slot && select[6] == 0x5A, "multitap slot select");
        if (!slot) break;  // leave player one selected for the next game poll
        if (frame == 1) {
            exchange(0, {1, 0x43, 0, 1, 0, 0, 0, 0, 0});
            exchange(0, {1, 0x44, 0, 1, 3, 0, 0, 0, 0});
            exchange(0, {1, 0x4F, 0, 255, 255, 3, 0, 0, 0});
            exchange(0, {1, 0x43, 0, 0, 0, 0, 0, 0, 0});
        }
        std::vector<unsigned> poll(21);
        poll[0] = 1;
        poll[1] = 0x42;
        const auto reply = exchange(0, poll);
        if (slot == 3 && frame == 30) {
            check(reply[1] == 0xFF, "player four disconnect");
            continue;
        }
        check(reply[1] == 0x79 && reply[7] == 80 + slot, "independent pressure pads and sticks");
        if (slot == 2) {
            const bool down = frame >= 10 && frame < 20;
            check(reply[4] == (down ? 0x3F : 0xFF), "player three simultaneous buttons");
            check(reply[15] == (down ? (frame < 15 ? 32 : 255) : 0) &&
                  reply[16] == (down ? 191 : 0), "player three Cross and Square pressure");
        }
    }
}

// A small stand-in for a translated unit. Poll the controller once per
// refresh, queue the colour, then draw the previous poll's colour to VRAM.
void game(Cpu &c, std::uint32_t, std::uint32_t) {
    for (;;) {
        auto &last = c.r[8].w[0];
        if (frame_count() != last) {
            last = frame_count();
            gs::write_pixel(gs::PSMCT32, 0, 1, 0, 0, g_ram[0x300000]);
            const auto reply = exchange(0, {1, 0x42, 0, 0, 0, 0, 0, 0, 0});
            g_ram[0x300000] = (reply[3] & 1) ? 0 : 255;
            c.r[9].w[0] = c.r[9].w[0] * 33 + g_ram[0x300000];
        }
        c.budget = -1;
        if (preempt_at(c, entry)) {
            c.pc = entry | kUnwind;
            return;
        }
    }
}

int playback(int depth, const char *inputs, const char *state) {
    static std::uint16_t entries[1024] = {1};
    const UnitInfo unit{entry, 4096, game, entries};
    register_units(&unit, 1);
    g_options.max_frames = 60;
    g_options.save_state_frame = 45;
    g_options.save_state_path = state;
    g_options.rtc_epoch = 1700000000;
    gs::write_privileged(0, 1);
    gs::write_privileged(0x70, 1u << 9);
    gs::write_privileged(0x80, (7ull << 32) | (7ull << 44));
    unsigned polls = 0;
    if (depth == 0) {
        g_options.before_latch = [&] {
            check(!snapshot::speculating() && ++polls == frame_count(), "extra input poll");
            set_pad_buttons(polls >= 10 && polls < 15 ? 1 : 0);
            if (pad_count() == 4) {
                for (int slot = 1; slot < 4; ++slot) {
                    set_pad_connected(slot, slot != 3 || polls != 30);
                    set_pad_axis(2, 80 + slot, slot);
                }
                const bool down = polls >= 10 && polls < 20;
                set_pad_buttons(down ? 0xC000 : 0, 2);
                set_pad_pressure(14, down ? (polls < 15 ? 32 : 255) : 0, 2);
                set_pad_pressure(15, down ? 191 : 0, 2);
            }
        };
        g_options.record_path = inputs;
        record_begin_run();
    } else {
        g_options.replay_path = inputs;
        check(replay_begin(), "recording");
    }
    unsigned first = 0, calls = 0;
    g_options.on_vblank = [&] {
        check(!snapshot::speculating() && ++calls == frame_count(), "extra host vblank");
        if (pad_count() == 4) check_multitap(calls);
        std::vector<std::uint32_t> pixels;
        std::uint32_t w, h;
        check(display_frame(pixels, w, h) && w == 8 && h == 8, "presentation");
        if (!first && (pixels.front() & 255)) first = calls;
        const bool real = gs::read_pixel(gs::PSMCT32, 0, 1, 0, 0) != 0;
        check(real == (calls >= 12 && calls < 17), "committed VRAM changed");
    };
    run();
    std::printf("depth %d, input frame 10, visible frame %u, latency %d\n", depth, first, int(first) - 10);
    check(calls == 60 && int(first) == 12 - depth && (!depth || !replay_status()), "replay or input latency");
    return 0;
}
} // namespace

int main(int argc, char **argv) {
    check(argc == 1 || argc == 4, "usage: ps2snapshottest [depth inputs state]");
    g_options.run_ahead = argc == 1 ? 1 : std::atoi(argv[1]);
    iop::sio2::read_switches();
    init_graphics();
    boot(entry, {});
    if (argc == 4) return playback(g_options.run_ahead, argv[2], argv[3]);
    memory_test();
    for (unsigned n : {8, 64, 256, 1024}) benchmark(n);
    test_snapshot_gs();
    test_snapshot_iop();
    snapshot::discard();
    std::puts("machine rollback OK");
}
