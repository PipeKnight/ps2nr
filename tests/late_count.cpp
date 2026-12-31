// The late share of a visible sun in Racing Battle: C1 Grand Prix (ps2/late_depth.hpp, PS2_LATE_COUNT), no game data: ninja ps2latecounttest.
//
//   ps2latecounttest      PS2_LATE_DEPTH as in the runner; exit code 0 when every share was right
//
// Each made-up picture draws a depth of 1 on the left and another value on the right, reads up to 16 x 16 of them back into 512 bytes filled with 0xFF,
// draws over them, counts the ones and stores their share as the game does. At the start of the next picture the share has to be right. In some pictures the
// values are asked for between the read and the store, as a saved state does. Unless PS2_LATE_DEPTH=0 is set, the values also have to come late.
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
#include <thread>
#include <vector>

using namespace ps2;

namespace {
constexpr std::uint32_t kWidth = 256, kHeight = 64, kZbp = 16;  // the depth lies behind the picture, in pages
constexpr std::uint32_t kPackets = 0x00200000, kPlace = 0x00180000, kAnswer = 0x00180004, kBuffer = 0x00190000, kStore = 0x00100100, kBegin = 0x00100000, kUse = 0x00100200;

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

float share_at(std::uint32_t at) {
    float v;
    std::memcpy(&v, g_ram + at, 4);
    return v;
}
}  // namespace

int main() {
#ifdef _WIN32
    _putenv_s("PS2_LATE_COUNT", "180000,180004,100100,100000,100200");
#else
    setenv("PS2_LATE_COUNT", "180000,180004,100100,100000,100200", 1);
#endif
    const char *mode = std::getenv("PS2_LATE_DEPTH");
    const bool waits = mode && std::strcmp(mode, "0") == 0;
    std::memcpy(g_ram + kPlace, &kBuffer, 4);

    gs::init();
    gs::start_thread();
    std::atomic<bool> stop{false};
    std::thread render([&] {
        while (!stop.load())
            if (gs::render_pending([](const gs::DisplayRegs &) {}, 8.0) == Rendered::idle) gs::queue::render().wait_for_work(4);
    });
    Packet setup;
    setup.ad(0x4C, (kWidth / 64) << 16 | 0xAull << 24);  // FRAME_1: 16 bits, the kind that goes with the depth
    setup.ad(0x4E, kZbp | 0xAull << 24);                 // ZBUF_1: 16 bits
    setup.ad(0x40, static_cast<std::uint64_t>(kWidth - 1) << 16 | static_cast<std::uint64_t>(kHeight - 1) << 48);
    setup.ad(0x18, 0);
    setup.ad(0x1A, 1);
    send(setup);

    Cpu cpu{};
    float expected = 0;
    std::uint32_t seed = 12345, late = 0, wrong = 0, none = 0, part = 0, whole = 0, small = 0, asked = 0;
    const auto random = [&](std::uint32_t n) { return (seed = seed * 1103515245u + 12345u) / 65536u % n; };
    for (std::uint32_t picture = 0; picture < 400; ++picture) {
        late_count_at(kUse, cpu);  // the game uses the share of the picture before
        if (picture && share_at(kAnswer) != expected && wrong++ < 5) std::printf("picture %u: %g instead of %g\n", picture, share_at(kAnswer), expected);
        const std::uint32_t w = random(3) ? 16 : random(16) + 1, h = random(3) ? 16 : random(16) + 1, x = random(kWidth - 16), y = random(kHeight - 16);
        const std::uint32_t kind = random(4), edge = kind == 0 ? 1 : kind == 1 ? kWidth - 1 : x + random(16) + 1;
        box(0, 0, edge, kHeight, 1);
        box(edge, 0, kWidth, kHeight, 2 + random(0x7000));
        late_count_at(kBegin, cpu);
        std::memset(g_ram + kBuffer, 0xFF, 512);
        Packet read;
        read.ad(0x50, kZbp * 32 | static_cast<std::uint64_t>(kWidth / 64) << 16 | static_cast<std::uint64_t>(gs::PSMZ16S) << 24);
        read.ad(0x51, x | y << 16);
        read.ad(0x52, w | static_cast<std::uint64_t>(h) << 32);
        read.ad(0x53, 1);
        send(read);
        const std::uint32_t qwords = (w * h * 2 + 15) / 16, first = qwords > 1 && random(2) ? qwords - 1 : qwords;  // in one piece or the last quadword alone
        gs::read_image(g_ram + kBuffer, first);
        if (first < qwords) {
            alignas(16) std::uint8_t last[16];
            gs::read_image(last, 1);
            std::memcpy(g_ram + kBuffer + first * 16, last, 16);
        }
        box(0, 0, kWidth, kHeight, 1);  // what is drawn afterwards must not come back
        const std::uint32_t before = edge <= x ? 0 : std::min(w, edge - x);
        const float right = static_cast<float>(before * h) / 256.0f;
        const auto count = [&](std::uint32_t from, std::uint32_t to) {
            std::uint32_t n = 0;
            for (std::uint32_t i = from; i < to; ++i) {
                std::uint16_t v;
                std::memcpy(&v, g_ram + kBuffer + i * 2, 2);
                n += v == 1;
            }
            return n;
        };
        std::uint32_t ones = count(0, 100);
        if (random(5) == 0) gs::finish_late_depth(), ++asked;  // in the middle of the count
        ones += count(100, 256);
        const float found = static_cast<float>(ones) / 256.0f;
        late += found != right;
        std::memcpy(&cpu.f[0], &found, 4);
        late_count_at(kStore, cpu);
        std::memcpy(g_ram + kAnswer, &cpu.f[0], 4);  // the store itself
        expected = right;
        (right == 0 ? none : right == 1 ? whole : part) += 1;
        small += w * h < 256;
    }
    std::printf("PS2_LATE_DEPTH=%s: hidden %u, partly visible %u, visible %u, smaller reads %u, asked for early %u; %u shares came late, %u wrong\n", mode ? mode : "", none, part, whole, small, asked, late, wrong);
    const bool tested = none > 30 && part > 50 && whole > 20 && small > 50 && asked > 30 && (waits ? late == 0 : late > 50);
    if (!tested) std::puts("this was not a test of the late share");
    std::fflush(stdout);
    late_count_at(kUse, cpu);
    stop = true;
    gs::queue::render().wake();
    render.join();
    return wrong || !tested;
}
