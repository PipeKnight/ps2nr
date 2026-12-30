// No game data: texture data that waits for PATH3 (MSKPATH3) goes out in order, once, and at the right moment, however the DMA cuts it up.
// Random packets, cuts and masks against a plain model that keeps every waiting quadword in a queue; every quadword writes its own number
// into FRAME_1. Then the same with run-ahead's checkpoint taken in the middle and gone back to, and with more than 8 MiB waiting.
// Build and run: ninja ps2path3heldtest && build/<dir>/ps2path3heldtest
#include "gs/gif.hpp"
#include "gs/gs.hpp"
#include "ps2/state.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <deque>
#include <random>
#include <vector>

namespace {
int failed = 0;
void check(bool ok, const char *what) {
    if (ok) return;
    if (++failed <= 10) std::fprintf(stderr, "FAIL: %s\n", what);
}

struct Memory final : ps2::state::Stream {
    std::vector<std::uint8_t> &data;
    std::size_t at = 0;
    Memory(std::vector<std::uint8_t> &d, bool saving) : Stream(saving, true), data(d) {}
    void bytes(void *p, std::size_t n) override {
        if (!n) return;
        if (saving()) data.insert(data.end(), static_cast<std::uint8_t *>(p), static_cast<std::uint8_t *>(p) + n);
        else {
            std::memcpy(p, data.data() + at, n);
            at += n;
        }
    }
};

struct Quad {
    std::uint64_t d[2];
    std::uint64_t id;  // what it writes into FRAME_1, 0 for a tag
    bool end;          // the packet's last one
};

struct Model {
    std::deque<Quad> held;
    bool masked = false, mid = false, flowing = false;
    std::uint64_t last = 0;
    void release(bool one) {
        while (!held.empty() && (!masked || mid)) {
            const Quad q = held.front();
            held.pop_front();
            if (q.id) last = q.id;
            mid = !q.end;
            if (one && !mid) break;
        }
    }
    void data(const std::vector<Quad> &quads) {
        if (flowing && !masked) {
            flowing = false;
            release(false);
        }
        const bool straight = held.empty();
        held.insert(held.end(), quads.begin(), quads.end());
        if (straight) release(false);
    }
    void mask(bool on) {
        const bool was = masked;
        masked = on;
        if (was && !on && !held.empty()) {
            release(true);
            flowing = !held.empty();
        }
    }
    void idle() {
        flowing = false;
        if (!masked) release(false);
    }
};

std::uint64_t next_id = 0;
void packet(std::vector<Quad> &out, std::mt19937 &rng, std::uint32_t longest) {
    for (std::uint32_t tags = 1 + rng() % 3; tags--;) {
        const std::uint32_t loops = tags ? rng() % longest : 1 + rng() % longest;
        const bool eop = tags == 0;
        out.push_back({{loops | (eop ? 1ull << 15 : 0) | 1ull << 60, 0xE}, 0, false});
        for (std::uint32_t i = 0; i < loops; ++i) {
            ++next_id;
            out.push_back({{next_id, 0x4C}, next_id, eop && i + 1 == loops});
        }
    }
}

void send(const std::vector<Quad> &quads) {
    std::vector<std::uint64_t> raw;
    for (const Quad &q : quads) raw.insert(raw.end(), q.d, q.d + 2);
    ps2::gif::transfer(3, reinterpret_cast<const std::uint8_t *>(raw.data()), static_cast<std::uint32_t>(quads.size()));
}
std::uint64_t written() { return ps2::gs::g_state.ctx[0].frame; }

struct Run {
    Model model;
    std::vector<Quad> stream;  // made but not sent
    std::mt19937 rng;
    std::uint32_t longest;
    std::uint64_t seen = 0;    // steps at which data was waiting
    void step() {
        switch (rng() % 8) {
        case 0: case 1: model.mask(true); ps2::gif::set_path3_masked(true); break;
        case 2: case 3: model.mask(false); ps2::gif::set_path3_masked(false); break;
        case 4: model.idle(); ps2::gif::vif1_idle(); break;
        default: {
            while (stream.size() < longest * 2) packet(stream, rng, longest);
            const std::size_t n = 1 + rng() % (longest * 2);
            const std::vector<Quad> part(stream.begin(), stream.begin() + static_cast<std::ptrdiff_t>(n));
            stream.erase(stream.begin(), stream.begin() + static_cast<std::ptrdiff_t>(n));
            model.data(part);
            send(part);
        }
        }
        seen += !model.held.empty();
        check(written() == model.last, "the last quadword that reached the GS is the model's");
    }
};

void clean() {
    ps2::gif::reset();
    ps2::gif::drop_held();
    ps2::gif::set_path3_masked(false);
    ps2::gs::g_state.ctx[0].frame = 0;
}
}  // namespace

int main() {
    std::uint64_t waited = 0, back_with_data = 0;
    for (std::uint32_t seed = 1; seed <= 60; ++seed) {
        clean();
        Run run{{}, {}, std::mt19937(seed), seed % 3 ? 12u : 300u, 0};
        for (int i = 0; i < 1500; ++i) run.step();
        waited += run.seen;
    }
    check(waited > 10000, "data was waiting often enough to prove something");

    // Run-ahead: a checkpoint, some steps on, back, and the same steps again as if nothing had happened.
    for (std::uint32_t seed = 100; seed < 160; ++seed) {
        clean();
        Run run{{}, {}, std::mt19937(seed), 40u, 0};
        for (int round = 0; round < 60; ++round) {
            for (int i = 0; i < 12; ++i) run.step();
            back_with_data += !run.model.held.empty();
            std::vector<std::uint8_t> saved;
            Memory out(saved, true);
            ps2::gif::state(out);
            const std::uint64_t frame = written();
            const Run before = run;
            for (int i = 0; i < 9; ++i) run.step();
            run = before;
            Memory in(saved, false);
            ps2::gif::state(in);
            ps2::gs::g_state.ctx[0].frame = frame;
        }
        for (int i = 0; i < 200; ++i) run.step();
    }
    check(back_with_data > 1000, "checkpoints were taken with data waiting");

    // A whole frame's textures at once, let through one packet at a time: more than the 8 MiB after which the front is cleared.
    clean();
    Model model;
    std::mt19937 rng(7);
    std::vector<Quad> frame;
    while (frame.size() < (24u << 20) / 16) packet(frame, rng, 20000);
    model.mask(true);
    ps2::gif::set_path3_masked(true);
    model.data(frame);
    send(frame);
    std::uint32_t packets = 0;
    while (!model.held.empty() && packets < 100000) {
        for (bool on : {false, true}) {
            model.mask(on);
            ps2::gif::set_path3_masked(on);
        }
        ++packets;
        check(written() == model.last, "packet by packet out of 24 MiB");
    }
    check(packets > 20 && written() == next_id, "all of it went out");
    std::printf("path3 held: %llu steps with data waiting, %llu checkpoints with data, %u packets out of 24 MiB, %d failed\n", static_cast<unsigned long long>(waited),
                static_cast<unsigned long long>(back_with_data), packets, failed);
    return failed ? 1 : 0;
}
