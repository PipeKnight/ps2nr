// Step 7 of the new-game test (docs/new-game.md) for the wide camera (ps2/wide.hpp): a game without an adapter, or whose adapter does not find
// its camera, keeps the picture it had. Made-up memory and shapes, no game. Run with PS2_WIDE_CAMERA=1, which asks for the wide picture.
#include "ps2/wide.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

namespace ps2::wide {
struct Camera;  // some adapters have one that looks through the game's memory
}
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

static void fields(std::vector<unsigned char> &memory, int count) {
    for (int i = 0; i < count; ++i) wide::tick(memory.data(), static_cast<unsigned>(memory.size()));
}
[[maybe_unused]] static float number(const std::vector<unsigned char> &memory, std::size_t at) {
    float value;
    std::memcpy(&value, memory.data() + at, 4);
    return value;
}
template <class Value>
static void put(std::vector<unsigned char> &memory, std::size_t at, Value value) {
    static_assert(sizeof value == 4);
    std::memcpy(memory.data() + at, &value, 4);
}

// The player switches the wide camera off and on while the game runs.
static void switched() {
    std::vector<unsigned char> memory(32u << 20);
    wide::active = 2.f, wide::remaining = 5;  // as after a picture from a camera that the translated code widens
    wide::wanted = false;
    check(!wide::enabled() && wide::wish() == wide::original, "switched off");
    fields(memory, 1);
    check(wide::active == wide::original && !wide::remaining && wide::aspect(false) == wide::original && wide::aspect(true) == 16.f / 9.f, "off: the picture has the game's shape at once, and 16:9 can be chosen");
    wide::resize(1920, 1080);
    wide::wanted = true;
    check(wide::enabled() == wide::game::adapter && (wide::wish() > 1.7f) == wide::game::adapter, "on again: with the shape the window has got meanwhile");
    wide::loaded();
    fields(memory, 100);
    check(!wide::after_load, "a quick load is over after a while");
    wide::resize(2560, 1080);
}

// An adapter with a camera in the game's memory (Tokyo Xtreme Racer): two views, of which the first one is changed
template <class Camera>
static void views() {
    if constexpr (requires { Camera::stride; }) {
        std::vector<unsigned char> memory(32u << 20);
        const std::size_t view = 0x1a0000, other = view + Camera::stride, x = view + Camera::offset;
        // the four games' cameras: the height, and what follows the horizontal scale
        const auto bits = [](float value) { std::uint32_t word; std::memcpy(&word, &value, 4); return word; };
        const struct { std::uint32_t height, rest[4]; } kinds[] = {{448, {bits(1.f), bits(1.f), bits(65000.f), 0}}, {448, {bits(.915f), bits(1.f), bits(65000.f), 0}},
                                                                   {448, {bits(.915f), bits(2.f), bits(65000.f), bits(2000.f)}}, {224, {bits(.465f), 2048, 2048, bits(2.f)}}};
        bool known = false;
        for (const auto &kind : kinds) {
            for (const std::size_t at : {view, other}) {
                put(memory, at, 640u), put(memory, at + 4, at == view ? kind.height : kind.height / 2);
                put(memory, at + Camera::offset - 4, 500.f), put(memory, at + Camera::offset, float{Camera::horizontal});
                for (int i = 0; i < 4; ++i) put(memory, at + Camera::offset + 4 * (i + 1), kind.rest[i]);
            }
            if ((known = Camera{}.pair(memory.data() + view, false))) break;
        }
        check(known, "the made-up views are the camera's");
        const std::vector<unsigned char> before = memory;
        const auto shaped = [&](float ratio) { return number(memory, x) == Camera::horizontal * (wide::original / ratio) && wide::active == ratio; };
        const float window = wide::target;
        wide::wanted = false;
        fields(memory, 100);
        check(memory == before, "off: a camera in memory is left alone");
        wide::wanted = true;
        fields(memory, 100);
        check(shaped(window) && window > 2.f, "on: the camera has the window's shape");
        const std::vector<unsigned char> saved = memory;
        wide::wanted = false;
        fields(memory, 1);
        check(memory == before && wide::active == wide::original, "off again: the camera is as the game had it");
        memory = saved;
        wide::loaded();
        fields(memory, 100);
        check(memory == before && wide::active == wide::original, "off: a quick save made with the wide camera is put right");
        memory = saved;
        wide::wanted = true;
        wide::resize(1920, 1080);
        wide::loaded();
        fields(memory, 100);
        check(shaped(wide::target) && wide::target < 2.f, "on: a quick save from a window of another shape gets this window's");
        memory = before;
        put(memory, x, Camera::horizontal * .8f);
        fields(memory, 100);
        check(number(memory, x) == Camera::horizontal * .8f && wide::active == wide::original, "a value of the game's own is left alone");
        wide::resize(2560, 1080);
    }
}

// An adapter that follows the code of the camera to a constant (the WRC games), which the game's own option sets to 3/4 or 9/16
template <class Camera>
static void constant() {
    if constexpr (requires { Camera::match(nullptr); }) {
        std::vector<unsigned char> memory(32u << 20);
        const std::size_t code = 0x180000, value = 0x210040;
        const std::uint32_t words[][2] = {{0, 0x3c010021}, {1, 0x8e220664}, {2, 0x8444000e}, {3, 0x8442000c}, {4, 0x04400004}, {5, 0xc4220040}, {29, 0x46000803}, {30, 0x46001002}, {31, 0xe6200640}};
        for (const auto &w : words) put(memory, code + 4 * w[0], w[1]);
        check(Camera::match(memory.data() + code), "the made-up code is the camera's");
        for (const float chosen : {.75f, .5625f}) {
            put(memory, value, chosen);
            const float window = wide::target;
            wide::wanted = false;
            fields(memory, 100);
            check(number(memory, value) == chosen, "off: the game's choice is left alone");
            wide::wanted = true;
            fields(memory, 100);
            check(number(memory, value) == 1.f / window && wide::active == window && window > 2.f, "on: the camera has the window's shape");
            const std::vector<unsigned char> saved = memory;
            wide::wanted = false;
            fields(memory, 1);
            check(number(memory, value) == chosen && wide::active == wide::original, "off again: what the game had chosen");
            wide::wanted = true;
            wide::resize(3200, 1000);
            fields(memory, 1);
            check(number(memory, value) == 1.f / wide::target, "the camera follows the window");
            memory = saved;
            wide::loaded();
            fields(memory, 100);
            check(number(memory, value) == 1.f / wide::target && wide::active == wide::target, "on: a quick save from a window of another shape gets this window's");
            memory = saved;
            wide::wanted = false;
            wide::loaded();
            fields(memory, 100);
            check(number(memory, value) == chosen && wide::active == wide::original, "off: a quick save made with the wide camera is put right");
            wide::resize(2560, 1080);
        }
        put(memory, value, .6f);
        wide::wanted = true;
        fields(memory, 100);
        check(number(memory, value) == .6f && wide::active == wide::original, "a value the game's option never writes is left alone");
    }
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

    switched();
    views<wide::Camera>();
    constant<wide::Camera>();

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
