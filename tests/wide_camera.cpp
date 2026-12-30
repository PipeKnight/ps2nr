// Step 7 of the new-game test (docs/new-game.md) for the wide camera (ps2/wide.hpp): a game without an adapter, or whose adapter does not find
// its camera, keeps the picture it had. Made-up memory and shapes, no game. Run with PS2_WIDE_CAMERA=1, which asks for the wide picture.
#include "ps2/wide.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

namespace wide = ps2::wide;

static int failed = 0;
static void check(bool good, const char *what) {
    if (!good) ++failed, std::printf("FAIL %s\n", what);
}

struct Corner {
    std::uint32_t x, y, z;
    bool operator==(const Corner &) const = default;
};
static std::uint32_t random_word() {
    static std::uint32_t x = 2463534242u;
    x ^= x << 13, x ^= x >> 17, x ^= x << 5;
    return x;
}

// Memory that holds no camera anybody knows: nothing may be written to it, and the picture stays 4:3.
static void no_camera(const char *what, std::vector<unsigned char> memory) {
    const std::vector<unsigned char> before = memory;
    for (int i = 0; i < 300; ++i) wide::tick(memory.data(), static_cast<unsigned>(memory.size()));
    check(memory == before, what);
    check(wide::active == wide::original && wide::aspect(false) == wide::original, what);
}

int main() {
    const char *asked = std::getenv("PS2_WIDE_CAMERA");
    if (!asked || std::strcmp(asked, "1") != 0) return std::printf("run it with PS2_WIDE_CAMERA=1\n"), 2;
    check(wide::enabled() == wide::game::adapter, "only an adapter switches the wide camera on");
    check(wide::aspect(false) == wide::original, "4:3 at the start");
    if (!wide::game::adapter) check(wide::aspect(true) == 16.f / 9.f, "the stretched 16:9 stays as it was");
    wide::resize(2560, 1080);
    check((wide::target > wide::original) == wide::game::adapter, "a wide window is only a wish for a game with an adapter");

    std::vector<unsigned char> memory(32u << 20);
    no_camera("empty memory", memory);
    for (std::size_t i = 0; i < memory.size(); i += 4) {
        const std::uint32_t word = random_word();
        std::memcpy(memory.data() + i, &word, 4);
    }
    no_camera("memory full of chance", memory);
    const float likely[] = {1.f, .75f, 640.f, 448.f, 1.1f, 65000.f, 100.f, 4.f / 3.f};  // values a camera has, in no known order
    for (std::size_t i = 0; i < memory.size(); i += 4) std::memcpy(memory.data() + i, likely + random_word() % 8, 4);
    no_camera("likely values in no known order", memory);

    // Flat shapes keep their place while the picture is 4:3, whatever they look like. In a wide one they get narrower around the middle.
    int changed = 0;
    for (int i = 0; i < 2000000; ++i) {
        const std::uint32_t z[] = {0u, 1u, 0x788u, 0xfffffu, 0xffffffu, random_word()};
        Corner in[3], out[3];
        for (Corner &c : in) c = {random_word() & 0xffffu, random_word() & 0xffffu, z[random_word() % 6]};
        const std::uint64_t frame = (random_word() % 3 ? random_word() % 2 ? 8u : 10u : random_word() & 63u) << 16;
        const std::uint64_t tex0 = std::uint64_t{random_word() % 2 ? 19u + random_word() % 2 : random_word() & 63u} << 20;
        const std::uint64_t scissor = random_word() | std::uint64_t{random_word()} << 32, offset = (random_word() % 2048u) * 16u;
        const wide::Shape<Corner> shape{in, 1 + static_cast<int>(random_word() % 3), random_word() & 2047u, random_word() & 0x7ffffu, frame, tex0, scissor, 1 + static_cast<int>(random_word() % 3)};
        wide::active = wide::original;
        check(!wide::narrowed(out, shape, offset) && wide::narrowed_scissor(scissor) >> 32 == scissor >> 32, "a 4:3 picture keeps its shapes");
        wide::active = 16.f / 9.f;
        if (!wide::narrowed(out, shape, offset)) continue;
        ++changed;
        const int middle = static_cast<int>(offset) + wide::game::centre * 16;
        for (int k = 0; k < shape.count; ++k) {
            const float want = static_cast<float>(static_cast<int>(in[k].x) - middle) * .75f;
            if (want + static_cast<float>(middle) < 0.f) continue;  // left of everything the chip can show
            check(std::abs(static_cast<float>(static_cast<int>(out[k].x) - middle) - want) <= 1.f && out[k].y == in[k].y && out[k].z == in[k].z, "a flat shape gets a quarter narrower around the middle");
        }
    }
    check((changed > 0) == wide::game::adapter, "flat shapes are found with an adapter only");
    std::printf("wide camera (%s): %d failed, %d flat shapes\n", wide::game::adapter ? "with an adapter" : "without an adapter", failed, changed);
    return failed ? 1 : 0;
}
