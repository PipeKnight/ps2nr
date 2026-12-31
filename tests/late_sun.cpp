// The late answer to the sun test of the first two WRC games (ps2/late_depth.hpp, PS2_LATE_SUN), no game data: ninja ps2latesuntest.
//
//   ps2latesuntest wrc1|wrc2      PS2_LATE_DEPTH as in the runner; exit code 0 when every answer was right
//
// Each made-up picture asks for two answers. For each it draws a row of depth that is 0 on the left and another value in every picture on the
// right, reads 32 of them back into the scratchpad, draws over them, looks at one and stores the answer as the game does: WRC 1 the value itself
// (SW, the x 8 bytes before it), WRC II Extreme whether it is 0 (SB, the x 3 bytes after it). At the start of the next picture both answers have to
// be right, whatever the scratchpad held meanwhile. Unless PS2_LATE_DEPTH=0 is set, the values also have to come late, or nothing was tested.
#include "gs/gif.hpp"
#include "gs/gs.hpp"
#include "gs/queue.hpp"
#include "ps2/cpu.hpp"
#include "ps2/late_depth.hpp"
#include "ps2/memory.hpp"
#include "ps2/system.hpp"

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

using namespace ps2;

namespace {
constexpr std::uint32_t kWidth = 256, kHeight = 64, kZbp = 32;  // the depth lies behind the picture, in pages
constexpr std::uint32_t kPackets = 0x00100000, kTable = 0x00200000, kStore = 0x00180000, kAsk = 0x00190000, kRow = 0x1000;

struct Packet {
    std::vector<std::uint64_t> q;
    void ad(std::uint32_t reg, std::uint64_t value) { q.push_back(value), q.push_back(reg); }
};

std::uint32_t g_at = kPackets;
void send(const Packet &p) {
    const std::uint32_t n = static_cast<std::uint32_t>(p.q.size() / 2);
    const std::uint64_t tag[2] = {n | (1ull << 15) | (1ull << 60), 0xE};
    std::memcpy(g_ram + g_at, tag, 16);
    std::memcpy(g_ram + g_at + 16, p.q.data(), p.q.size() * 8);
    gif::transfer(3, g_ram + g_at, n + 1);
    g_at += (n + 1) * 16;
    if (g_at > kPackets + 0x40000) g_at = kPackets;
}

void box(std::uint32_t x0, std::uint32_t y0, std::uint32_t x1, std::uint32_t y1, std::uint32_t z) {
    Packet p;
    p.ad(0x47, 1ull << 16 | 1ull << 17);  // TEST_1: the depth always passes
    p.ad(0x00, 3);                        // PRIM: triangles
    p.ad(0x01, 0xFF204060u + z);
    const auto corner = [&](std::uint32_t x, std::uint32_t y) { p.ad(0x05, x * 16ull | static_cast<std::uint64_t>(y * 16) << 16 | static_cast<std::uint64_t>(z) << 32); };
    corner(x0, y0), corner(x1, y0), corner(x0, y1), corner(x1, y0), corner(x1, y1), corner(x0, y1);
    send(p);
}

std::uint32_t word(const std::uint8_t *at) {
    std::uint32_t v;
    std::memcpy(&v, at, 4);
    return v;
}
void put(std::uint32_t at, std::uint32_t v) { std::memcpy(g_ram + at, &v, 4); }
}  // namespace

int main(int argc, char **argv) {
    const std::string game = argc > 1 ? argv[1] : "";
    if (game != "wrc1" && game != "wrc2") return std::puts("usage: ps2latesuntest wrc1|wrc2"), 2;
    const bool raw = game == "wrc1";
    const char *setting = raw ? "70001000,180000,-8,190000" : "70001000,180000,3,190000";
#ifdef _WIN32
    _putenv_s("PS2_LATE_SUN", setting);
#else
    setenv("PS2_LATE_SUN", setting, 1);
#endif
    const char *mode = std::getenv("PS2_LATE_DEPTH");
    const bool waits = mode && std::strcmp(mode, "0") == 0;
    const std::uint32_t answer = raw ? 68 : 1, x_at = raw ? 60 : 4, step = raw ? 16 : 12;
    put(kStore, (raw ? 43u : 40u) << 26 | 18u << 21 | 2u << 16 | answer);  // sw v0,68(s2) or sb v0,1(s2)

    gs::init();
    gs::start_thread();
    std::atomic<bool> stop{false};
    std::thread render([&] {
        while (!stop.load())
            if (gs::render_pending([](const gs::DisplayRegs &) {}, 8.0) == Rendered::idle) gs::queue::render().wait_for_work(4);
    });
    Packet setup;
    setup.ad(0x4C, (kWidth / 64) << 16);  // FRAME_1
    setup.ad(0x4E, kZbp);                 // ZBUF_1: 32 bits
    setup.ad(0x40, static_cast<std::uint64_t>(kWidth - 1) << 16 | static_cast<std::uint64_t>(kHeight - 1) << 48);
    setup.ad(0x18, 0);
    setup.ad(0x1A, 1);
    send(setup);

    Cpu cpu{};
    std::uint32_t expected[2] = {}, seed = 12345, late = 0, wrong = 0, zeros = 0, others = 0;
    const auto random = [&](std::uint32_t n) { return (seed = seed * 1103515245u + 12345u) / 65536u % n; };
    for (std::uint32_t picture = 0; picture < 200; ++picture) {
        late_sun_at(kAsk, cpu);  // the game asks for the answers of the picture before
        for (std::uint32_t slot = 0; slot < 2 && picture; ++slot) {
            const std::uint32_t at = kTable + slot * step + answer, seen = raw ? word(g_ram + at) : g_ram[at];
            if (seen != expected[slot] && wrong++ < 5) std::printf("picture %u, answer %u: %08X instead of %08X\n", picture, slot, seen, expected[slot]);
            (expected[slot] ? others : zeros) += 1;
        }
        for (std::uint32_t slot = 0; slot < 2; ++slot) {
            const std::uint32_t x = random(kWidth), y = random(kHeight), edge = random(kWidth - 1) + 1, z = 0x10000u + random(0x7000) * 256 + picture;
            box(0, 0, edge, kHeight, 0);
            box(edge, 0, kWidth, kHeight, z);
            Packet read;
            read.ad(0x50, kZbp * 32 | static_cast<std::uint64_t>(kWidth / 64) << 16 | static_cast<std::uint64_t>(gs::PSMZ32) << 24);
            read.ad(0x51, (x & ~31u) | y << 16);
            read.ad(0x52, 32 | 1ull << 32);
            read.ad(0x53, 1);
            send(read);
            gs::read_image(g_spr + kRow, 8);
            box(0, 0, kWidth, kHeight, 0x00ABCDEF);  // what is drawn afterwards must not come back
            const std::uint32_t value = word(g_spr + kRow + (x & 31u) * 4), right = x < edge ? 0 : z;
            late += value != right;
            put(kTable + slot * step + x_at, x);
            cpu.pc = kStore;
            cpu.r[18].w[0] = kTable + slot * step;
            late_sun_at(kStore, cpu);  // and then the instruction itself
            if (raw) put(kTable + slot * step + answer, value);
            else g_ram[kTable + slot * step + answer] = value != 0;
            expected[slot] = raw ? right : right != 0;
        }
    }
    std::printf("%s, PS2_LATE_DEPTH=%s: %u answers 0, %u others, %u of the values came late, %u answers wrong\n", game.c_str(), mode ? mode : "", zeros, others, late, wrong);
    const bool tested = zeros > 50 && others > 50 && (waits ? late == 0 : late > 50);
    if (!tested) std::puts("this was not a test of the late answer");
    std::fflush(stdout);
    late_sun_at(kAsk, cpu);
    stop = true;
    gs::queue::render().wake();
    render.join();
    return wrong || !tested;
}
