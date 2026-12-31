// No game data: a mesh that draws a picture kept in the memory of its own depth buffer, with depth writing on (a speed blur). Shapes whose pages
// of depth memory lie apart from the pages the texture is read from may stay in one batch (depth_pages_hit in gpu.cpp); the others must be cut.
// Every scene is drawn on the card in one go and shape by shape: the whole of the GS memory has to be the same, byte for byte.
// ninja ps2depthpagestest. It runs at 1x, 2x and 3x; PS2_SCALE=4 tries that one alone. Without a graphics adapter it says so and ends well; --need-card makes that a failure.
#include "gs/gpu/gpu.hpp"
#include "gs/gs.hpp"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

using namespace ps2::gs;

namespace {

std::uint32_t seed = 1;
std::uint32_t rnd(std::uint32_t n) {
    seed = seed * 1664525u + 1013904223u;
    return static_cast<std::uint32_t>((std::uint64_t{seed >> 4} * n) >> 28);
}

struct Scene {
    const char *name;
    std::uint32_t tbp, tbw, tpsm, zpsm;  // the depth buffer is at block 4480, ten pages wide, below a picture of 640 x 448
    bool apart;                          // shapes only where their depth is apart from the texture
    std::uint32_t most;                  // batches there may be; 0: only the pictures count
};

struct Shape {
    Vertex v[3];
};

State state_of(const Scene &c) {
    State s{};
    s.prim = 3u | 0x8u | 0x10u | 0x100u;  // triangle, shaded, textured, UV
    s.prmodecont = 1;
    Context &x = s.ctx[0];
    x.frame = std::uint64_t{10} << 16;
    x.zbuf = 4480 / 32 | (std::uint64_t{c.zpsm & 0xFu} << 24);
    x.scissor = 639ull << 16 | (447ull << 48);
    x.test = 1ull << 16 | (2ull << 17);  // depth: greater or equal
    x.tex0 = c.tbp | (std::uint64_t{c.tbw} << 14) | (std::uint64_t{c.tpsm} << 20) | (std::uint64_t{8} << 26) | (std::uint64_t{7} << 30) | (std::uint64_t{1} << 34) | (std::uint64_t{1} << 35);
    x.tex1 = 0x60;  // bilinear, one level
    x.clamp = 5;
    return s;
}

std::vector<Shape> shapes_of(const Scene &c, int count) {
    std::vector<Shape> out;
    for (int i = 0; i < count; ++i) {
        Shape t{};
        const std::uint32_t x0 = c.apart ? 200 + rnd(300) : rnd(500), y0 = c.apart ? 140 + rnd(200) : rnd(300), u0 = rnd(100), v0 = rnd(60);
        for (int k = 0; k < 3; ++k) {
            Vertex &v = t.v[k];
            v.x = (x0 + rnd(120)) * 16;
            v.y = (y0 + rnd(90)) * 16;
            v.z = 0x100u + rnd(0x7000);
            v.u = (u0 + rnd(58)) * 16;
            v.v = (v0 + rnd(50)) * 16;
            v.q = 1.0f;
            v.r = v.g = v.b = v.a = 128;
        }
        out.push_back(t);
    }
    return out;
}

std::vector<std::uint8_t> draw(const Scene &c, const std::vector<std::uint32_t> &start, const std::vector<Shape> &shapes, int mode, bool one_by_one, unsigned long long &batches) {
    std::vector<std::uint32_t> clut(512, 0);
    for (std::size_t i = 0; i < clut.size(); ++i) clut[i] = static_cast<std::uint32_t>(i * 0x9E3779B1u) >> 8;
    gpu::write_state(start, 1, clut);
    gpu::set_depth_pages(mode);
    ++g_setup_generation;
    const State s = state_of(c);
    std::vector<std::uint8_t> memory(kMemorySize);
    const unsigned long long before = gpu::batches();
    for (const Shape &t : shapes) {
        gpu::draw(s, t.v, 3);
        if (one_by_one) gpu::flush();
    }
    gpu::download(memory.data());
    batches = gpu::batches() - before;
    return memory;
}

int differ(const std::vector<std::uint8_t> &a, const std::vector<std::uint8_t> &b) {
    int n = 0;
    for (std::size_t i = 0; i < a.size(); i += 4) n += std::memcmp(&a[i], &b[i], 4) ? 1 : 0;
    return n;
}

}

int main(int argc, char **argv) {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
#ifdef _WIN32
    _putenv_s("PS2_GS", "gpu");
#else
    setenv("PS2_GS", "gpu", 1);
#endif
    init();
    if (gpu::mode() != gpu::Mode::primary) {
        std::printf("no graphics adapter: nothing tried\n");
        return argc > 1 && !std::strcmp(argv[1], "--need-card") ? 1 : 0;
    }
    std::vector<std::uint32_t> start(kMemorySize / 4);
    for (std::size_t i = 0; i < start.size(); ++i) start[i] = (rnd(256) | rnd(256) << 8 | rnd(256) << 16) & (i % 7 ? 0x000000FFu : 0x00FFFFFFu);  // low values: most shapes pass the depth test
    const Scene scenes[] = {
        {"32-bit texture at the start of 32-bit depth, apart", 4480, 10, PSMCT32, PSMZ32, true, 3},
        {"the same, with shapes over the texture too", 4480, 10, PSMCT32, PSMZ32, false, 0},
        {"narrow texture, its pages in the first rows", 4480, 3, PSMCT32, PSMZ32, true, 3},
        {"the same, with shapes over the texture too", 4480, 3, PSMCT32, PSMZ32, false, 0},
        {"24-bit depth", 4480, 10, PSMCT32, PSMZ24, false, 0},
        {"texture that begins inside a page", 4491, 10, PSMCT32, PSMZ32, false, 0},
        {"texture in 16 bits, depth in 32", 4480, 10, PSMCT16, PSMZ32, false, 0},
        {"texture in 8 bits, depth in 32", 4512, 4, PSMT8, PSMZ32, false, 0},
    };
    int failed = 0;
    const char *only = std::getenv("PS2_SCALE");
    for (const std::uint32_t scale : {1u, 2u, 3u}) {
        if (only && *only) { if (scale != 1u) break; }
        else gpu::set_scale(scale);
        std::printf("%ux\n", gpu::scale());
        int control = 0;
        for (const Scene &c : scenes) {
            const std::vector<Shape> shapes = shapes_of(c, 240);
            unsigned long long one, rough, now, blind;
            const auto right = draw(c, start, shapes, 0, true, one);
            const int old_way = differ(right, draw(c, start, shapes, 0, false, rough)), new_way = differ(right, draw(c, start, shapes, 1, false, now));
            const int never = differ(right, draw(c, start, shapes, 2, false, blind));  // control: never cut
            const int drawn = [&] {
                std::vector<std::uint8_t> before(kMemorySize);
                std::memcpy(before.data(), start.data(), kMemorySize);
                return differ(right, before);
            }();
            const bool ok = !old_way && !new_way && now <= rough && (!c.most || now <= c.most) && drawn > 1000 && one >= shapes.size() / 2 && (!c.apart || !never);
            if (!c.apart) control += never ? 1 : 0;
            failed += ok ? 0 : 1;
            std::printf("%s %-52s %d words drawn; batches: shape by shape %llu, ranges %llu, pages %llu; wrong words: ranges %d, pages %d, never cut %d\n", ok ? "ok  " : "FAIL", c.name, drawn, one, rough, now, old_way, new_way, never);
        }
        if (control < 3) {
            std::printf("FAIL the control: never cutting has to draw wrong pictures, it did in %d scenes\n", control);
            ++failed;
        }
    }
    std::printf("depth pages: %d failed\n", failed);
    return failed ? 1 : 0;
}
