// Depth values the game reads back and looks at in its next picture (ps2/late_depth.hpp, --late-depth), no game data.
//
//   ps2latedepthtest        one place, 8 x 8 values of 24 bits
//   ps2latedepthviewstest   two places, 8 x 5 values of 32 bits in each (built with TWO_VIEWS)
//
// PS2_LATE_DEPTH as in the runner: 0 waits at the read, test leaves a wrong pattern until the values are there. The exit code is 0 when all were right.
// Use the same PATH3 setup, drawing and transfer helpers as the depth-trip test.
#define main depth_trip_main
#include "depth_trip.cpp"
#undef main
#include "ps2/late_depth.hpp"
#include <algorithm>
#include <array>

int main() {
#ifdef TWO_VIEWS
    constexpr unsigned addr = 0x2451d0, bytes = 160, step = 256;
#else
    constexpr unsigned addr = 0x4ec8b0, bytes = 192;
#endif
    const std::string mode = std::getenv("PS2_LATE_DEPTH") ? std::getenv("PS2_LATE_DEPTH") : "";
    const bool late = mode != "0";
    start_gs();
    gs::start_thread();
    std::atomic<bool> stop{false};
    std::thread render([&] {
        while (!stop.load())
            if (gs::render_pending([](const gs::DisplayRegs &) {}, 8.0) == Rendered::idle)
                gs::queue::render().wait_for_work(4);
    });
    unsigned failed = 0, checks = 0;
    auto check = [&](bool ok, const char *what) {
        ++checks;
        if (!ok) std::fprintf(stderr, "FAIL %u: %s\n", checks, what), ++failed;
    };
    auto begin = [](unsigned x, unsigned y, unsigned h = 8, unsigned psm = gs::PSMZ24) {
        transfer(bitbltbuf(kZbp * 32, kWidth / 64, psm, 0, 0, 0), x, y, 8, h, 1);
    };
    auto *home = ram(addr);
    std::array<std::uint8_t, bytes> exact{};
#ifdef TWO_VIEWS
    const auto rect = [&](unsigned view) { begin(view ? 60 : 16, view ? 30 : 10, 5, gs::PSMZ32); };
    auto other = exact;
    scene(gs::PSMZ32);
    rect(0);
    gs::read_image(exact.data(), bytes / 16);
    rect(1);
    gs::read_image(other.data(), bytes / 16);
    check(exact != other, "two different views");
    late_depth(addr, bytes, step);
    for (unsigned first : {0u, 1u}) {
        for (unsigned split = 1; split <= bytes / 16; ++split) {
            std::memset(home, 0x61, step + bytes);
            scene(gs::PSMZ32);
            for (unsigned view : {first, 1 - first}) {
                rect(view);
                auto *dst = home + step * view;
                gs::read_image(dst, split);
                if (split < bytes / 16) gs::read_image(dst + 16 * split, bytes / 16 - split);
                if (late)
                    check(std::all_of(dst, dst + bytes, [&](auto b) { return b == (mode == "test" ? 0xa5 : 0); }), "deferred view");
                else check(!std::memcmp(dst, (view ? other : exact).data(), bytes), "immediate view");
            }
            quad(0, 0, kWidth, kHeight, 0x777777, 0x777777, 0xff00ff00, 1);
            late_depth(addr, bytes, step);
            check(!std::memcmp(home, exact.data(), bytes), "first view before later draws");
            check(!std::memcmp(home + step, other.data(), bytes), "second view before later draws");
            check(std::all_of(home + bytes, home + step, [](auto b) { return b == 0x61; }), "gap untouched");
            check(!gs::finish_late_depth(), "both settled once");
        }
    }
    scene(gs::PSMZ32);
    rect(0);
    gs::read_image(home, 10);
    rect(1);
    gs::read_image(home + step, 4);
    check(gs::finish_late_depth() == late, "whole and partial state fence");
    check(!std::memcmp(home, exact.data(), bytes) && !std::memcmp(home + step, other.data(), 64), "both segments");
    gs::read_image(home + step + 64, 6);
    check(!std::memcmp(home + step, other.data(), bytes), "partial continuation");
    rect(1);
    gs::read_image(home, 4);
    rect(0);
    gs::read_image(home + step, 10);
    check(!std::memcmp(home, other.data(), 64), "replacement after a partial read");
    check(gs::finish_late_depth() == late && !std::memcmp(home + step, exact.data(), bytes), "replacement view");
    rect(0);
    gs::read_image(home + step, 10);
    rect(1);
    gs::read_image(home + step, 10);
    late_depth(addr, bytes, step);
    // PS2_LATE_DEPTH_AGE=1: the read before the last one, on purpose
    const char *const age = std::getenv("PS2_LATE_DEPTH_AGE");
    const bool older = late && age && std::atoi(age) == 1;
    check(!std::memcmp(home + step, (older ? exact : other).data(), bytes), older ? "the view before the newest" : "newest view replaces previous");
    transfer(bitbltbuf(kZbp * 32, kWidth / 64, gs::PSMZ32, 0, 0, 0), 16, 10, 10, 4, 1);
    gs::read_image(home, 10);
    check(!gs::finish_late_depth(), "unrelated rectangle of same byte length");
    begin(60, 28, 5, gs::PSMZ24);
    gs::read_image(home, 8);
    check(!gs::finish_late_depth(), "wrong depth format");
#else
    scene(gs::PSMZ24);
    begin(60, 28);
    gs::read_image(home, 12);
    check(std::any_of(home, home + bytes, [](auto b) { return b != 0; }), "depth slope before installation");
    late_depth(addr, bytes);
    for (unsigned y : {20u, 28u, 2038u, 2044u}) {
        for (unsigned x : {24u, 60u, 2044u}) {
            scene(gs::PSMZ24);
            begin(x, y);
            gs::read_image(exact.data(), 12);
            check(!gs::finish_late_depth(), "different destination");
            if (x != 2044 && y < 64)
                check(std::any_of(exact.begin(), exact.end(), [](auto b) { return b != 0; }), "visible reference");
            for (unsigned split : {1u, 5u, 11u, 12u}) {
                scene(gs::PSMZ24);
                begin(x, y);
                gs::read_image(home, split);
                if (split != 12) {
                    std::array<std::uint8_t, bytes> fifo{};
                    gs::read_image(fifo.data(), 12 - split);
                    std::memcpy(home + 16 * split, fifo.data(), bytes - 16 * split);
                }
                if (late)
                    check(std::all_of(home, home + bytes, [&](auto b) { return b == (mode == "test" ? 0xa5 : 0); }), "deferred bytes");
                else check(!std::memcmp(home, exact.data(), bytes), "immediate bytes");
                quad(0, 0, kWidth, kHeight, 0x777777, 0x777777, 0xff00ff00, 1);
                late_depth(addr, bytes);
                check(!std::memcmp(home, exact.data(), bytes), "read retained its original position in drawing order");
                check(!gs::finish_late_depth(), "single completion");
            }
        }
    }
    scene(gs::PSMZ24);
    begin(60, 28);
    gs::read_image(exact.data(), 12);
    begin(60, 28);
    gs::read_image(home, 5);
    check(gs::finish_late_depth() == late, "partial state fence");
    check(!std::memcmp(home, exact.data(), 80), "partial first segment");
    gs::read_image(home + 80, 7);
    check(!std::memcmp(home, exact.data(), bytes), "partial continuation");
    begin(60, 28);
    gs::read_image(home, 5);
    begin(10, 4, 4);
    gs::read_image(home + 256, 6);
    check(!std::memcmp(home, exact.data(), 80), "replacement after a partial read");
    begin(60, 28);
    gs::read_image(home, 12);
    check(gs::finish_late_depth() == late, "whole state fence");
    check(!std::memcmp(home, exact.data(), bytes), "whole state contents");
    begin(60, 28, 4);
    gs::read_image(home, 6);
    check(!gs::finish_late_depth(), "short rectangle");
    begin(60, 28, 6, gs::PSMZ32);
    gs::read_image(home, 12);
    check(!gs::finish_late_depth(), "32-bit transfer of same byte length");
#endif
    stop.store(true);
    render.join();
    std::printf("late depth: %u checks, %u failed\n", checks, failed);
    return failed ? 1 : 0;
}
