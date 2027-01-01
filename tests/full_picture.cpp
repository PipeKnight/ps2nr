// PS2_FULL_PICTURE (gs/full_picture.hpp) with made-up drawing: a picture of 640x448 is shrunk into a field the way Enthusia does it, and the display shows
// the whole picture. What is drawn over the field afterwards (a dashboard) shows as it is; everything that only looks similar leaves the field on the screen.
// No game data. `--cpu`: the software renderer; else the graphics card as well when there is one, against the same expected pixels. `--scale 2` or 4: the card draws
// finer. A field then has finer lines of its own, so the checks that tell a field from the whole picture are left out.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "gs/gpu/gpu.hpp"
#include "gs/gs.hpp"
#include "ps2/os.hpp"
#include "ps2/system.hpp"

using namespace ps2;

namespace {

int g_failed = 0, g_checks = 0;
std::uint32_t g_scale = 1;
bool g_async = false;  // ask for the picture the way a window without WebGPU does
void check(bool good, const char *what) {
    ++g_checks;
    if (!good) ++g_failed;
    std::printf("  [%s] %s\n", good ? "ok" : "FAIL", what);
}

// Something that only the field shows, and that looks the same as the whole picture when the card draws finer
void check_field(bool good, const char *what) {
    if (g_scale == 1) check(good, what);
}

constexpr std::uint32_t kField = 0x000, kPicture = 0xA00, kOther = 0x2000, kSpare = 0x2800, kSecond = 0x2E80;
constexpr std::uint32_t kPink = 0xFF8020F8u;  // a dashboard (its bits survive a 16-bit buffer)
std::uint32_t g_height = 448, g_shown = 448;

void frame(std::uint32_t block, std::uint32_t psm) { gs::write(0x4C, block / 32 | 10ull << 16 | static_cast<std::uint64_t>(psm) << 24); }
void colour(std::uint32_t rgb, std::uint32_t a) { gs::write(0x01, (rgb & 0xFFFFFFu) | static_cast<std::uint64_t>(a) << 24); }
void corner(int x, int y, int u, int v) {  // sixteenths
    gs::write(0x03, static_cast<std::uint64_t>(u) | static_cast<std::uint64_t>(v) << 16);
    gs::write(0x05, static_cast<std::uint64_t>(x) | static_cast<std::uint64_t>(y) << 16);
}
void setup() {
    gs::write(0x1A, 1), gs::write(0x18, 0), gs::write(0x40, 0 | 639ull << 16 | 0ull << 32 | 511ull << 48);
    gs::write(0x47, 1ull << 16 | 1ull << 17), gs::write(0x4E, 0x1ull << 32 | 0x30ull << 24), gs::write(0x46, 1), gs::write(0x42, 0x44), gs::write(0x45, 0);
}
void box(std::uint32_t block, int x0, int y0, int x1, int y1, std::uint32_t rgb) {
    frame(block, 1), gs::write(0x00, 6), colour(rgb, 0x80), corner(x0 * 16, y0 * 16, 0, 0), corner(x1 * 16, y1 * 16, 0, 0);
}
// The picture: each line one colour, so that a missing line shows
std::uint32_t line_colour(std::uint32_t y, std::uint32_t salt) { return ((y * 7 + salt) & 127) | ((y & 1 ? 100u : 20u) << 8) | ((y >> 2 & 127) << 16); }
void picture(std::uint32_t salt, std::uint32_t block = kPicture) {
    frame(block, 0);
    gs::write(0x00, 6);
    for (std::uint32_t y = 0; y < g_height; ++y) colour(line_colour(y, salt), 0x80), corner(0, y * 16, 0, 0), corner(640 * 16, (y + 1) * 16, 0, 0);
}
struct Shrink {
    std::uint32_t from = kPicture, to = kField, rgb = 0x888888;
    int ratio = 200, columns = 10, odd = 0, passes = 2, aside = 0;
    bool fixed = false, never = false, turned = false;
    std::uint32_t weight = 0x80;  // less: the picture is laid over the last one
    bool together = true;         // both passes piece by piece, as Enthusia does it; else one after the other
};
void shrink(const Shrink &k) {
    frame(k.to, 1);
    gs::write(0x06, k.from | 10ull << 14 | 1ull << 20 | 10ull << 26 | 9ull << 30), gs::write(0x14, 0x60);
    gs::write(0x00, 6 | 0x10 | 0x40 | 0x100);
    if (k.fixed) gs::write(0x42, 0x64 | static_cast<std::uint64_t>(k.weight) << 32);
    if (k.never) gs::write(0x47, 1ull | 1ull << 12 | 1ull << 16 | 1ull << 17);
    const int up = k.aside;
    if (up) gs::write(0x18, 16ull | 16ull << 32);  // drawing half a pixel up and to the left needs an offset
    const auto piece = [&](int x, int y, int pass) {
        colour(k.rgb, pass ? 0x40 : k.weight);
        const int v0 = y * k.ratio / 100 * 16 + (k.odd + pass) * 16, v1 = (y + 16) * k.ratio / 100 * 16 + (k.odd + pass) * 16;
        if (up) corner(x * 1024 + 16 - up, y * 16 + 16 - up, x * 1024, v0), corner(x * 1024 + 1040 - up, y * 16 + 272 - up, x * 1024 + 1024, v1);
        else if (k.turned && x % 2) corner(x * 1024 + 1016, (y + 16) * 16, x * 1024 + 1024, v1), corner(x * 1024, y * 16, x * 1024 + 8, v0);
        else corner(x * 1024, y * 16, x * 1024 + 8, v0), corner(x * 1024 + 1016, (y + 16) * 16, x * 1024 + 1024, v1);
    };
    for (int first = 0; first < (k.together ? 1 : k.passes); ++first)
        for (int x = 0; x < k.columns; ++x)
            for (int y = 0; y < static_cast<int>(g_shown) / 2; y += 16)
                for (int pass = first; pass < (k.together ? k.passes : first + 1); ++pass) piece(x, y, pass);
    if (up) gs::write(0x18, 0);
    gs::write(0x42, 0x44), gs::write(0x47, 1ull << 16 | 1ull << 17);
}
void screen(std::uint32_t block, std::uint32_t fields = 3) {
    gs::write_privileged(0x12000000, 0xFF22);
    gs::write_privileged(0x12000020, fields);
    gs::write_privileged(0x12000090, block / 32 | 10ull << 9 | 1ull << 15);
    gs::write_privileged(0x120000A0, 0x27C | 0x32ull << 12 | 3ull << 23 | (640ull * 4 - 1) << 32 | static_cast<std::uint64_t>(g_shown - 1) << 44);
}
std::vector<std::uint32_t> look() {
    std::vector<std::uint32_t> rgba;
    std::uint32_t w = 0, h = 0;
    if (!g_async) gs::display(rgba, w, h);
    else  // pictures come back a few calls later: the last of several of the same
        for (int i = 0; i < 12; ++i) gs::copy_frame(rgba, w, h), gs::flush_and_wait();
    if (w != 640 * g_scale || h != g_shown * g_scale) return {};
    if (g_scale > 1) {  // the first pixel of each
        for (std::uint32_t y = 0; y < g_shown; ++y)
            for (std::uint32_t x = 0; x < 640; ++x) rgba[y * 640 + x] = rgba[static_cast<std::size_t>(y) * g_scale * w + x * g_scale];
        rgba.resize(static_cast<std::size_t>(640) * g_shown);
    }
    return rgba;
}
std::uint32_t bright(std::uint32_t c, std::uint32_t gain) {
    std::uint32_t out = 0xFF000000u;
    for (int ch = 0; ch < 24; ch += 8) out |= std::min((c >> ch & 255u) * gain >> 7, 255u) << ch;
    return out;
}
struct Box {
    std::uint32_t x0 = 0, y0 = 0, x1 = 0, y1 = 0;  // of the field
};
// The field read back and written anew in pieces of 8 x 32, each colour times `rgb`: how Tourist Trophy looks up its colours. `down`: from other lines.
void refill(std::uint32_t rgb, int down = 0) {
    const auto pieces = [](int w, int h, int v) {
        for (int y = 0; y < 224; y += h)
            for (int x = 0; x < 640; x += w) corner(x * 16, y * 16, x * 16, (y + v) * 16), corner((x + w) * 16, (y + h) * 16, (x + w) * 16, (y + v + h) * 16);
    };
    gs::write(0x14, 0), frame(kSpare, 0), gs::write(0x06, kField | 10ull << 14 | 1ull << 20 | 10ull << 26 | 9ull << 30), colour(0x808080, 0x80), gs::write(0x00, 6 | 0x10 | 0x100);
    pieces(64, 32, 0);
    frame(kField, 1), gs::write(0x06, kSpare | 10ull << 14 | 10ull << 26 | 9ull << 30), colour(rgb, 0x80), gs::write(0x00, 6 | 0x10 | 0x100);
    pieces(8, 32, down);
}
std::uint32_t g_curve = 0x80, g_near = 0;  // what refill() did to the colours; how far off a colour may be
bool near(std::uint32_t a, std::uint32_t b) {
    for (int ch = 0; ch < 24; ch += 8)
        if (std::max(a >> ch & 255u, b >> ch & 255u) - std::min(a >> ch & 255u, b >> ch & 255u) > g_near) return false;
    return true;
}
// The whole picture everywhere but in the box, which is pink
bool whole(std::uint32_t salt, std::uint32_t gain = 0x88, Box b = {}) {
    const std::vector<std::uint32_t> rgba = look();
    if (rgba.empty()) return false;
    for (std::uint32_t y = 0; y < g_shown; ++y)
        for (std::uint32_t x : {0u, 63u, 64u, 100u, 120u, 300u, 639u}) {
            const bool in = x >= b.x0 && x < b.x1 && y / 2 >= b.y0 && y / 2 < b.y1;
            const std::uint32_t got = rgba[y * 640 + x];
            if (in ? got != kPink : !near(got, bright(bright(line_colour(y, salt), gain), g_curve))) return false;
        }
    return true;
}
bool halves() {  // what a field looks like: every line twice
    const std::vector<std::uint32_t> rgba = look();
    if (rgba.empty()) return false;
    for (std::uint32_t y = 0; y + 1 < g_shown; y += 2)
        if (rgba[y * 640 + 5] != rgba[(y + 1) * 640 + 5]) return false;
    return true;
}
// Something on every other line only, as Enthusia's ghost car: two shapes one over the other, columns 100 to 299, lines 100 to 299. `strip`: as one
// run of a triangle strip, the way meshes reach the GS
constexpr std::uint32_t kGhost = 0x30C0F0;
void strip(int x0, int y0, int x1, int y1, std::uint32_t rgb) {
    std::uint32_t words[4 * 3 * 4] = {};
    for (std::uint32_t i = 0; i < 4; ++i) {
        std::uint32_t *const w = words + i * 12;
        w[2] = 0x3F800000u;                                                                               // ST, Q
        w[4] = rgb & 255u, w[5] = rgb >> 8 & 255u, w[6] = rgb >> 16 & 255u, w[7] = 0x80;                  // RGBA
        w[8] = static_cast<std::uint32_t>(i & 1 ? x1 : x0) * 16, w[9] = static_cast<std::uint32_t>(i & 2 ? y1 : y0) * 16;  // XYZ2
    }
    std::vector<std::uint8_t> bytes(sizeof words);
    std::memcpy(bytes.data(), words, sizeof words);
    gs::write(0x00, 4), gs::write_packed_run(bytes.data(), 12, 0x512, 3, 0);
}
void ghost(int odd, std::uint32_t block = kPicture, bool strips = false) {
    frame(block, 0), gs::write(0x22, odd ? 2 : 3);
    if (strips) strip(100, 100, 200, 200, 0x123456), strip(100, 100, 300, 300, kGhost);
    else {
        gs::write(0x00, 6);
        colour(0x123456, 0x80), corner(1600, 1600, 0, 0), corner(3200, 3200, 0, 0);
        colour(kGhost, 0x80), corner(1600, 1600, 0, 0), corner(4800, 4800, 0, 0);
    }
    gs::write(0x22, 0);
}
// Such shapes count only where a whole picture was made within the last displays, and look() can take more of them than that
void made(std::uint32_t from = kPicture) {
    Shrink k;
    k.from = from;
    picture(1, from), shrink(k);
}
enum class Ghost { none, half, lines, solid };
bool ghostly(std::uint32_t salt, Ghost kind, int odd = 0) {
    const std::vector<std::uint32_t> rgba = look();
    if (rgba.empty()) return false;
    for (std::uint32_t y = 0; y < g_shown; ++y)
        for (std::uint32_t x : {0u, 99u, 100u, 199u, 200u, 299u, 300u, 639u}) {
            const bool in = x >= 100 && x < 300 && y >= 100 && y < 300 && kind != Ghost::none && (kind != Ghost::lines || (y & 1) == static_cast<std::uint32_t>(odd));
            const std::uint32_t old = line_colour(y, salt), mixed = (old & kGhost) + (((old ^ kGhost) >> 1) & 0x7F7F7Fu);
            if (rgba[y * 640 + x] != bright(in ? kind == Ghost::half ? mixed : kGhost : old, 0x88)) return false;
        }
    return true;
}
// What the screen is to show after a picture that was laid over the last one
bool trail(std::vector<std::uint32_t> &kept, std::uint32_t salt, std::uint32_t weight) {
    const std::vector<std::uint32_t> rgba = look();
    kept.resize(g_shown, 0);
    bool good = !rgba.empty();
    for (std::uint32_t y = 0; y < g_shown; ++y) {
        const std::uint32_t is = bright(line_colour(y, salt), 0x88);
        std::uint32_t want = 0xFF000000u;
        for (int ch = 0; ch < 24; ch += 8) {
            const int now = static_cast<int>(is >> ch & 255u), old = static_cast<int>(kept[y] >> ch & 255u);
            want |= static_cast<std::uint32_t>(old + ((now - old) * static_cast<int>(weight) >> 7)) << ch;
        }
        kept[y] = want;
        for (std::uint32_t x : {0u, 64u, 639u}) good = good && rgba[y * 640 + x] == want;
    }
    return good;
}
std::uint32_t both(std::uint32_t weight) { return 0x80 - ((0x80 - weight) * (0x80 - 0x40) >> 7); }  // the filter takes away from the last picture as well
void fresh(std::uint32_t salt) {
    picture(salt), shrink({});
    check(whole(salt), "the whole picture is back");
}

void all() {
    gs::reset();
    g_options.pal = false, g_shown = 448;
    setup(), screen(kField), halves();
    for (int i = 0; i < 4; ++i) {
        Shrink k;
        k.odd = i & 1;
        picture(i), shrink(k);
        check(whole(i), i & 1 ? "odd field: the whole picture is shown, 6 % brighter" : "even field: the whole picture is shown, 6 % brighter");
        picture(50 + i);
        check(whole(i), "while the game draws the next one the finished picture stays");
    }
    for (int i = 0; i < 3; ++i) { Shrink k; k.together = false; picture(40 + i), shrink(k); check(whole(40 + i), "both passes one after the other: the whole picture is shown"); }
    { Shrink k; k.rgb = 0x404040, k.passes = 1; picture(9), shrink(k); check(whole(9, 0x40), "one pass, darker: a fade is kept"); }
    { Shrink k; k.aside = 8; picture(7), shrink(k); check(whole(7), "drawn half a pixel aside, as Tourist Trophy does"); }
    { Shrink k; k.fixed = true, k.passes = 1; picture(5), shrink(k); check(whole(5), "blended with a fixed factor of one, as Battle Gear 3 does"); }
    { Shrink k; k.never = true, k.passes = 1; picture(6), shrink(k); check(whole(6), "with a test that only spares the depth, as Sega Rally does"); }
    { Shrink k; k.turned = true, k.passes = 1; picture(8), shrink(k); check(whole(8), "every second piece from the bottom up, as WRC (2001) does"); }
    fresh(10);
    // shapes on every other line
    for (int i = 0; i < 8; ++i) {
        made(), picture(60 + i), ghost(i & 1, kPicture, i >= 4), shrink({});
        check(ghostly(60 + i, Ghost::half), i >= 4 ? "a strip on every other line is half transparent on all lines, the rest unchanged" : "a shape on every other line is half transparent on all lines, the rest unchanged");
    }
    made(), picture(70), ghost(0), box(kPicture, 100, 100, 300, 300, kGhost), shrink({});
    check(ghostly(70, Ghost::solid), "a solid shape drawn afterwards stays solid");
    made(), picture(71), ghost(1, kOther), shrink({});
    check(ghostly(71, Ghost::none), "lines left out in another buffer do not touch the picture");
    picture(71), shrink({}), picture(72), ghost(0), check(whole(71), "a picture shown in between is the old one"), shrink({});
    check(ghostly(72, Ghost::half), "and the shape is half transparent in the next");
    for (int i = 0; i < 12; ++i) look();
    picture(73), ghost(1), shrink({});
    check(ghostly(73, Ghost::lines, 1), "the first whole picture after a pause: the game's own lines");
    for (int i = 0; i < 4; ++i) {  // the game draws into two pictures in turn
        Shrink k;
        k.from = i & 1 ? kPicture : kSecond;
        made(kPicture), made(kSecond), picture(74 + i, k.from), ghost(i & 1, k.from), shrink(k);
        check(ghostly(74 + i, Ghost::half), "two pictures in turn: the shape is half transparent");
    }
    // a picture laid over the last one
    std::vector<std::uint32_t> kept;
    fresh(80), check(trail(kept, 80, 0x80), "a picture to start from");
    std::uint32_t salt = 80;
    for (const std::uint32_t weight : {0x7Fu, 0x7Fu, 0x40u, 0x30u, 0x0Eu}) {
        Shrink k;
        k.weight = weight, k.odd = salt & 1;
        picture(salt += 9), shrink(k);
        check(trail(kept, salt, both(weight)), weight == 0x7F ? "laid over the last one with 127 of 128: the new picture is shown" : "laid over the last one with less: the last one shows through");
        k.together = false, picture(salt += 9), shrink(k);
        check(trail(kept, salt, weight), "  the same with one pass after the other");
    }
    { Shrink k; k.fixed = true, k.passes = 1, k.weight = 0x50; picture(salt += 9), shrink(k); check(trail(kept, salt, 0x50), "  the same with a fixed strength"); }
    { Shrink k; k.weight = 0x7F; picture(85), box(kField, 0, 0, 640, 224, 0xFF), shrink(k); check(whole(85), "127 of 128 with nothing kept: the new picture alone"); }
    { Shrink k; k.weight = 0x40; picture(86), box(kField, 0, 0, 640, 224, 0xFF), shrink(k); check_field(!whole(86), "half strength with nothing kept: the field"); }
    fresh(10);
    // a dashboard over the field
    const Box dash{96, 100, 160, 140};
    picture(10), shrink({});
    box(kField, 96, 100, 160, 140, kPink);
    check(whole(10, 0x88, dash), "a box over the field: the box shows, the rest is the whole picture");
    picture(10), shrink({}), gs::write(0x00, 4), frame(kField, 1), strip(96, 100, 160, 140, kPink);
    check(whole(10, 0x88, dash), "the box as a strip: it shows, the rest is the whole picture");
    box(kField, 290, 10, 310, 20, 0x000000), box(kField, 290, 10, 310, 20, kPink);
    check_field(!whole(10, 0x88, dash), "a second box over the field shows too");
    picture(11), shrink({});
    gs::write(0x50, static_cast<std::uint64_t>(kField) << 32 | 10ull << 48 | 1ull << 56), gs::write(0x51, 96ull << 32 | 100ull << 48), gs::write(0x52, 64 | 40ull << 32), gs::write(0x53, 0);
    for (int i = 0; i < 64 * 40 * 3 / 8; ++i) {
        std::uint64_t v = 0;
        for (int b = 0; b < 8; ++b) v |= static_cast<std::uint64_t>(kPink >> ((i * 8 + b) % 3 * 8) & 255u) << (b * 8);
        gs::write(0x54, v);
    }
    check(whole(11, 0x88, dash), "a box uploaded into the field: the box shows, the rest is the whole picture");
    fresh(12);
    box(kField, 0, 0, 640, 224, kPink);
    check_field(halves() && !whole(12), "the field painted over completely: the field is shown");
    fresh(13);
    box(kField, 96, 100, 160, 140, kPink);
    for (int i = 0; i < 10; ++i) look();
    box(kField, 96, 100, 160, 140, kPink);
    check_field(halves(), "drawn on for long without a new picture: the field is shown");
    picture(14), shrink({});
    for (int i = 0; i < 10; ++i) look();
    gs::write(0x50, static_cast<std::uint64_t>(kField) << 32 | 10ull << 48 | 1ull << 56), gs::write(0x51, 0), gs::write(0x52, 8 | 1ull << 32), gs::write(0x53, 0);
    for (int i = 0; i < 3; ++i) gs::write(0x54, 0);
    check_field(!whole(14), "uploaded to for long without a new picture: the field is shown");
    // a curve over all colours of the field, then the dashboard
    g_near = 2, g_curve = 0x60;
    picture(15), shrink({}), refill(0x606060);
    check(whole(15), "every colour of the field looked up in a curve: the whole picture gets the curve");
    picture(16), shrink({}), refill(0x606060), box(kField, 96, 100, 160, 140, kPink);
    check(whole(16, 0x88, dash), "a curve and a box after it: the box shows, the rest is the whole picture with the curve");
    g_near = 0, g_curve = 0x80;
    picture(17), shrink({}), refill(0x808080, 5);
    check_field(halves(), "the field filled from other lines is no curve: the field is shown");
    // two field buffers in turn; the second is known once the display has shown it
    screen(kOther), look(), screen(kField), look();
    for (int i = 0; i < 4; ++i) {
        Shrink k;
        k.to = i & 1 ? kOther : kField;
        picture(20 + i), shrink(k), box(k.to, 96, 100, 160, 140, kPink);
        if (i) check(whole(19 + i, 0x88, dash), "two field buffers in turn: the one before still shows");
        screen(k.to);
        check(whole(20 + i, 0x88, dash), "two field buffers in turn: the new one shows");
    }
    std::vector<std::uint32_t> trails[2];
    for (int i = 0; i < 6; ++i) {  // each field buffer holds a picture of its own, and that is what the next one goes over
        Shrink k;
        k.to = i & 1 ? kOther : kField, k.weight = i < 2 ? 0x80 : 0x40;
        picture(90 + i * 5), shrink(k), screen(k.to);
        check(trail(trails[i & 1], 90 + i * 5, i < 2 ? 0x80 : both(0x40)), "two field buffers in turn, each picture laid over the one in its own buffer");
    }
    screen(kField), look();
    if (!g_async) {  // the picture as a window without WebGPU gets it: what comes from fields is mixed with the one before, the rest is not
        g_async = true;
        std::vector<std::uint32_t> rgba;
        std::uint32_t w = 0, h = 0;
        if (gs::gpu::mode() != gs::gpu::Mode::primary) {
            picture(28), shrink({}), box(kField, 96, 100, 160, 140, 0x202020), gs::copy_frame(rgba, w, h);
            picture(29), shrink({}), box(kField, 96, 100, 160, 140, 0x606060), gs::copy_frame(rgba, w, h);
            check(g_scale > 1 || (rgba.size() == 640 * 448 && rgba[240 * 640 + 120] == 0xFF404040u && rgba[240 * 640 + 300] == bright(line_colour(240, 29), 0x88) && rgba[241 * 640 + 120] == 0xFF404040u),
                  "the box is mixed with the one of the picture before, the whole picture is not");
        }
        g_async = false;
    }
    // what only looks similar
    { Shrink k; box(kField, 0, 0, 640, 224, 0), k.columns = 9; picture(30), shrink(k); check_field(halves(), "nine of ten columns are not taken for a copy"); }
    fresh(31);
    { Shrink k; box(kField, 0, 0, 640, 224, 0), k.ratio = 100; picture(32), shrink(k); check_field(halves(), "a copy one to one leaves the field"); }
    fresh(33);
    { Shrink k; k.to = 0x1400; picture(34), shrink(k); check(whole(33), "a copy into a buffer that is not shown changes nothing"); }
    screen(kPicture), check_field(!whole(33), "the display reads another buffer");
    screen(kField, 1), check_field(!whole(33), "the display is not in fields of 224 lines");
    screen(kField), gs::reset(), setup(), screen(kField);
    check_field(!whole(33) && halves(), "after a reset nothing is kept");
    fresh(35);
    // 50 Hz: the same 448 lines in fields of 256
    g_options.pal = true, g_shown = 512, screen(kField), look();
    Shrink k;
    k.ratio = 175, k.odd = 1;
    picture(36), shrink(k);
    const std::vector<std::uint32_t> pal = look();
    bool good = !pal.empty();
    for (std::uint32_t y = 0; good && y < 512; ++y) {  // each line lies between two lines of the picture
        const int at = static_cast<int>((2 * y + 1) * 448 * 128 / 512) - 128;
        const std::uint32_t y0 = static_cast<std::uint32_t>(std::max(at, 0)) >> 8, a = bright(line_colour(y0, 36), 0x88), b = bright(line_colour(std::min(y0 + 1, 447u), 36), 0x88), got = pal[y * 640 + 120];
        for (int ch = 0; ch < 24; ch += 8) good = good && (got >> ch & 255u) + 1 >= std::min(a >> ch & 255u, b >> ch & 255u) && (got >> ch & 255u) <= std::max(a >> ch & 255u, b >> ch & 255u);
    }
    check(good && (g_scale > 1 || !halves()), "50 Hz: 448 lines on a display of 512");
}

}

int main(int argc, char **argv) {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    const bool cpu_only = argc > 1 && std::strcmp(argv[1], "--cpu") == 0;
    if (argc > 2 && std::strcmp(argv[1], "--scale") == 0) g_scale = static_cast<std::uint32_t>(std::clamp(std::atoi(argv[2]), 1, 4));
    os::set_env("PS2_GS", cpu_only ? "cpu" : "gpu"), os::set_env("PS2_SCALE", std::to_string(g_scale)), os::set_env("PS2_FULL_PICTURE", "1");
    gs::init();
    const bool card = !cpu_only && gs::gpu::mode() == gs::gpu::Mode::primary;
    if (card && gs::gpu::scale() != g_scale) return std::printf("full picture test: this card cannot draw %u times as fine with two pictures kept\n", g_scale), 2;
    std::printf("full picture test: %s\n", card ? "the graphics card" : "the software renderer");
    all();
    if (card) std::printf("the picture by way of the processor\n"), g_async = true, all();
    std::printf("full picture test: %d checks, %d failed\n", g_checks, g_failed);
    return g_failed != 0;
}
