// PS2_FULL_PICTURE=1: some games draw a whole picture, 448 lines, and then shrink it into a buffer of 224 lines (256 at 50 Hz), one field for the TV. Every line of
// the field mixes neighbouring lines of the picture, so on a screen that shows all lines half of the height is lost, at every inner resolution.
// With the setting the window shows the whole picture instead.
//
// The step is recognised by what it does, so no game has to be named: sprites fill the field buffer from another buffer, one to one across and up to
// two to one down, with one colour. When the last piece is in, the picture they were made from is still whole and is kept. More passes over the same
// picture (a filter) are allowed. The colour of the pieces is kept as well: Enthusia makes the picture 6 % brighter in this step.
//
// Many games then draw over the field: a dashboard, a map. Before the first such draw or upload the field is kept too. Where the field that is shown is still
// what it was then, the whole picture shows; where it is not, something was drawn there, and the field shows (display in gs.wgsl). A field buffer that is
// painted over completely, or drawn on without a new picture for kStale displays, is a field like any other again. Whatever does not fit leaves everything
// as it was: menus and films that are drawn as fields, games with other sizes, half a copy.
//
// A picture can also be laid over the last one with less than full strength, so that something of it stays: a trail behind what moves. Enthusia does so while
// the camera of its car selection swings (127 of 128 at first, 14 in the fastest part). The whole picture is then mixed with the same strength into the one
// that was kept for the same field buffer, because that is what the console mixes as well.
//
// Tourist Trophy, after the shrinking, looks up every colour of the field in a curve and writes the field anew, page by page. That is no dashboard: when a game
// has read the field back and then filled all of it with pieces of one kind, the curve is worked out from the field before and after, and the whole
// picture gets it too (curve() here, in gs.wgsl for the graphics card). Pixels that do not follow one curve count as drawn over.
//
// Two are kept, for games that take turns with two field buffers.
// To see whether a game does it, run some pictures of a saved state with PS2_FULL_PICTURE=1 and look for the line "[gs] full picture:".
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>
#include <utility>

#include "gs.hpp"
#include "ps2/os.hpp"

namespace ps2::gs {

class FullPicture {
public:
    struct Source {
        std::uint32_t fbp = 0, fbw = 0, psm = 0, width = 0, height = 0, gain = 0, weight = 0x80;  // weight: 0x80 is the picture alone, less mixes it into the one before
    };
    struct Kept {
        bool on = false, over = false;  // over: something was drawn on the field since
        std::uint32_t target = 0, fbw = 0, psm = 0, shown_height = 0, age = 0;  // the field buffer; the lines the display asked for; displays since it was made
        Source source;
        enum class Curve : std::uint8_t { none, read, running } curve = Curve::none;  // read: the game has used the field as a texture
        std::uint64_t kind = 0;    // what the pieces that fill the field anew have in common
        std::uint32_t filled = 0;  // pixels of them
    };
    // over: the field is about to be drawn on for the first time; curved: it has been written anew after that, all of it; gone: it is a field like any other now
    enum class Found { nothing, whole, over, curved, gone };
    static constexpr int kSlots = 2;
    static constexpr std::uint32_t kStale = 8;

    static bool on() {
        static const bool set = [] {
            const std::string v = ps2::os::env("PS2_FULL_PICTURE");
            return !v.empty() && v != "0";
        }();
        return set;
    }

    // What the display reads: the field buffer (block, width in 64 pixels) and the size of the picture. Two are remembered, for games that take turns.
    void shown(bool fields, std::uint32_t fbp, std::uint32_t fbw, std::uint32_t width, std::uint32_t height) {
        for (Kept &k : kept_) ++k.age;
        for (Made &m : made_) m.left -= m.left != 0;
        if (++idle_ > 2) covered_ = 0;  // half a copy that nobody finished
        if (!fields || !fbw || height % 2) return void(fbw_ = 0);
        if (fbp != target_[0]) target_[1] = target_[0], target_[0] = fbp;
        if (fbw_ == 0) target_[1] = fbp;
        if (fbw_ != fbw || width_ != width || height_ != height) seen_ = ~seen_;
        fbw_ = fbw, width_ = width, height_ = height;
    }

    // Before a shape is drawn. `generation` changes with every register write that is not a vertex. `slot`: which of the kept ones the answer is about.
    Found draw(const State &s, std::uint32_t generation, int &slot) {
        if (generation != seen_) seen_ = generation, look(s);
        if (what_ == Drawing::elsewhere) [[likely]] return Found::nothing;
        return what_ == Drawing::copy ? piece(s, slot) : other(s, slot);
    }
    // Whether shapes of this state have to be shown to draw() one by one: they copy the picture or go over a field that is kept or shown.
    bool watches(const State &s, std::uint32_t generation) {
        if (generation != seen_) seen_ = generation, look(s);
        return what_ != Drawing::elsewhere;
    }
    // The picture that the game has made at this place within the last few displays, so what it draws there now goes into the next one. Null: none.
    const Source *making(std::uint32_t fbp, std::uint32_t fbw) const {
        for (const Made &m : made_)
            if (m.left && m.source.fbp == fbp && m.source.fbw == fbw) return &m.source;
        return nullptr;
    }
    // Something is written into the memory from block `at` on, by an upload or a copy. Ask until it says nothing.
    Found write(std::uint32_t at, int &slot) {
        for (slot = 0; slot < kSlots; ++slot)
            if (Kept &k = kept_[slot]; k.on && (!k.over || k.curve == Kept::Curve::running) && inside(k, at)) {
                covered_ = 0;
                if (k.over) {
                    if (finish(k)) return Found::curved;
                    continue;
                }
                if (k.age > kStale) return k.on = false, Found::gone;
                k.over = true;
                return Found::over;
            }
        return Found::nothing;
    }

    // The display is about to show the field: true when it has just been filled anew and nothing was drawn since.
    bool settle(int slot) {
        Kept &k = kept_[slot];
        return k.on && k.target == target_[0] && k.curve == Kept::Curve::running && finish(k);
    }

    // One curve per colour, from the pixels `before` and `after`: 256 values each for red, green and blue. False when more than a quarter do not follow it.
    // Colours that do not occur lie between their neighbours, those past the darkest or brightest one go on in proportion. `after` becomes 0 where a pixel does not follow the curve.
    static bool curve(const std::vector<std::uint32_t> &before, std::vector<std::uint32_t> &after, std::vector<std::uint32_t> &table) {
        std::vector<std::uint64_t> sum(768), count(768);
        for (std::size_t i = 0; i < before.size(); ++i)
            for (std::uint32_t ch = 0; ch < 3; ++ch) {
                const std::uint32_t at = ch * 256 + (before[i] >> ch * 8 & 255u);
                sum[at] += after[i] >> ch * 8 & 255u, ++count[at];
            }
        table.assign(768, 0);
        for (std::uint32_t i = 0; i < 768; ++i) {
            const auto value = [&](std::uint32_t at) { return static_cast<int>((sum[at] + count[at] / 2) / count[at]); };
            const std::uint32_t first = i & ~255u;
            std::uint32_t lo = i, hi = i;
            while (lo > first && !count[lo]) --lo;
            while (hi < first + 255 && !count[hi]) ++hi;
            int v = static_cast<int>(i - first);
            if (count[i]) v = value(i);
            else if (count[lo] && count[hi]) v = (value(lo) * static_cast<int>(hi - i) + value(hi) * static_cast<int>(i - lo)) / static_cast<int>(hi - lo);
            else if (count[lo] && lo > first) v = value(lo) * v / static_cast<int>(lo - first);
            else if (count[hi]) v = value(hi) * v / static_cast<int>(hi - first);
            table[i] = static_cast<std::uint32_t>(std::clamp(v, 0, 255));
        }
        std::size_t wrong = 0;
        std::vector<std::uint32_t> kept(after);
        for (std::size_t i = 0; i < before.size(); ++i)
            for (std::uint32_t ch = 0; ch < 3; ++ch)
                if (std::abs(static_cast<int>(table[ch * 256 + (before[i] >> ch * 8 & 255u)]) - static_cast<int>(after[i] >> ch * 8 & 255u)) > 4) {
                    kept[i] = 0, ++wrong;
                    break;
                }
        if (wrong * 4 > before.size()) return false;
        after.swap(kept);
        return true;
    }

    void forget() {
        for (Kept &k : kept_) k = Kept{};
        for (Made &m : made_) m = Made{};
        covered_ = 0, seen_ = ~seen_, what_ = Drawing::elsewhere;
    }
    const Kept &kept(int slot) const { return kept_[slot]; }

private:
    enum class Drawing { elsewhere, copy, over };

    int find(std::uint32_t target) const {
        for (int i = 0; i < kSlots; ++i)
            if (kept_[i].on && kept_[i].target == target) return i;
        return -1;
    }

    static bool inside(const Kept &k, std::uint32_t block) { return block >= k.target && block < k.target + k.fbw * ((k.shown_height / 2 + 31) / 32) * 32; }
    static bool finish(Kept &k) {
        k.curve = Kept::Curve::none;
        return k.filled >= k.source.width * (k.shown_height / 2);
    }
    void fill(Kept &k, const State &s) const {
        const Vertex &a = s.queue[0], &b = s.queue[1];
        if ((s.prim & 7u) == 6 && b.x > a.x && b.y > a.y) k.filled += static_cast<std::uint32_t>((b.x - a.x) / 16) * static_cast<std::uint32_t>((b.y - a.y) / 16);
    }

    Found other(const State &s, int &slot) {
        covered_ = 0;
        slot = find(fbp_);
        if (slot < 0) return Found::nothing;
        Kept &k = kept_[slot];
        if (k.age > kStale || covers(s)) return k.on = false, Found::gone;
        if (k.curve == Kept::Curve::running) {
            if (k.kind == kind_) return fill(k, s), Found::nothing;
            return finish(k) ? Found::curved : Found::nothing;
        }
        if (k.over) return Found::nothing;
        k.over = true;
        if (k.curve == Kept::Curve::read) k.curve = Kept::Curve::running, k.kind = kind_, k.filled = 0, fill(k, s);
        return Found::over;
    }

    bool covers(const State &s) const {  // one sprite over all of the field that lets nothing through
        if (!opaque_ || (s.prim & 7u) != 6) return false;
        const Vertex &a = s.queue[0], &b = s.queue[1];
        const int x0 = static_cast<int>(a.x) - ofx_, x1 = static_cast<int>(b.x) - ofx_, y0 = static_cast<int>(a.y) - ofy_, y1 = static_cast<int>(b.y) - ofy_;
        return std::min(x0, x1) <= 0 && std::min(y0, y1) <= 0 && std::max(x0, x1) >= static_cast<int>(width_) * 16 && std::max(y0, y1) >= static_cast<int>(height_ / 2) * 16;
    }

    void look(const State &s) {
        what_ = Drawing::elsewhere;
        if (!fbw_) return;
        const std::uint64_t attr = s.prmodecont & 1u ? s.prim : (s.prim & 7u) | (s.prmode & ~7ull);
        const Context &c = s.ctx[(attr >> 9) & 1u];
        const std::uint32_t fbp = static_cast<std::uint32_t>(c.frame & 0x1FFu) * 32;
        if (attr & 0x10u)
            for (Kept &k : kept_)
                if (k.on && !k.over && fbp != k.target && inside(k, static_cast<std::uint32_t>(c.tex0 & 0x3FFFu))) k.curve = Kept::Curve::read;
        if (fbp != target_[0] && fbp != target_[1] && find(fbp) < 0) return;
        what_ = Drawing::over;
        kind_ = (c.tex0 & 0x1FFFFFFFFFull) | (attr & 0x7FFull) << 40;  // all of the texture but its palette, and how it is drawn
        fbp_ = fbp, fpsm_ = static_cast<std::uint32_t>(c.frame >> 24) & 0x3Fu;
        ofx_ = static_cast<int>(c.xyoffset & 0xFFFFu), ofy_ = static_cast<int>(c.xyoffset >> 32 & 0xFFFFu);
        const std::uint32_t tbp = static_cast<std::uint32_t>(c.tex0 & 0x3FFFu), tbw = static_cast<std::uint32_t>(c.tex0 >> 14) & 0x3Fu, psm = static_cast<std::uint32_t>(c.tex0 >> 20) & 0x3Fu;
        const bool textured = (s.prim & 7u) == 6 && (attr & 0x10u) && (attr & 0x100u);                       // a sprite with its texture in pixels
        // no fog, no tests that leave pixels out; "never, but write the colour" (Sega Rally) only leaves the depth alone
        const std::uint32_t test = static_cast<std::uint32_t>(c.test), pass = test >> 1 & 7u, fail = test >> 12 & 3u;
        const bool every = !(test & 1u) || pass == 1 || (pass == 0 && (fail == 1 || fail == 3));
        const bool plain = !(attr & 0x20u) && every && !(test & 0x4000u) && ((test >> 17) & 3u) == 1;
        const bool all_bits = !(static_cast<std::uint32_t>(c.frame >> 32) & 0xFFFFFFu);
        const bool same_width = ((c.frame >> 16) & 0x3Fu) == fbw_ && tbw == fbw_ && all_bits;
        const bool colours = psm == 0x00 || psm == 0x01 || psm == 0x02 || psm == 0x0A;
        const std::uint32_t tfx = static_cast<std::uint32_t>(c.tex0 >> 35) & 3u;
        opaque_ = plain && all_bits && !(attr & 0x40u);
        if (!textured || !plain || !same_width || !colours || tbp == fbp || tbp % 32 || tfx > 1) return;
        what_ = Drawing::copy;
        tbp_ = tbp, psm_ = psm, decal_ = tfx == 1;
        const std::uint32_t alpha = static_cast<std::uint32_t>(c.alpha & 0xFFu);
        // (source - there) * alpha + there covers all where alpha is 0x80: a fixed one (Battle Gear 3), or that of the shape
        blend_ = (attr & 0x40u) != 0;
        fixed_ = alpha == 0x64 ? static_cast<std::uint32_t>(c.alpha >> 32) & 0xFFu : 0u;
        solid_ = alpha == 0x44 && !(c.tex0 >> 34 & 1u);
    }

    Found piece(const State &s, int &slot) {
        Vertex a = s.queue[0], b = s.queue[1];
        const Vertex &last = s.queue[1];  // it has the colour
        if (a.x > b.x) std::swap(a.x, b.x), std::swap(a.u, b.u);  // WRC (2001) draws every second piece from the bottom up
        if (a.y > b.y) std::swap(a.y, b.y), std::swap(a.v, b.v);
        const int x0 = static_cast<int>(a.x) - ofx_, x1 = static_cast<int>(b.x) - ofx_, y0 = static_cast<int>(a.y) - ofy_, y1 = static_cast<int>(b.y) - ofy_;
        const int du = static_cast<int>(a.u) - x0;  // sixteenths of a pixel; half a pixel or a line aside is the filter
        if (x1 <= x0 || y1 <= y0 || b.v <= a.v) return other(s, slot);
        // lines of the picture: 448 for 224 or 256 of the field
        const std::uint32_t lines = static_cast<std::uint32_t>(std::lround(static_cast<double>(b.v - a.v) / (y1 - y0) * (height_ / 2)));
        const double aside = a.v - static_cast<double>(y0) * lines / (height_ / 2);
        const bool fits = x0 >= -16 && y0 >= -16 && std::abs(du) <= 16 && aside >= -16 && aside <= 48 && std::abs(static_cast<int>(b.u) - x1 - du) <= 8 && lines % 2 == 0 && lines * 4 >= height_ / 2 * 5 && lines <= height_;
        if (!fits) return other(s, slot);
        const int held = find(fbp_);
        std::uint32_t weight = !blend_ ? 0x80u : fixed_ ? std::min(fixed_, 0x80u) : solid_ ? std::min<std::uint32_t>(last.a, 0x80u) : 0u;
        if (!weight || (weight < 0x80 && held >= 0 && kept_[held].age == 0)) return Found::nothing;  // a second pass over the same picture
        if (weight < 0x80 && held < 0) {  // nothing to mix it with
            if (weight < 0x60) return Found::nothing;
            weight = 0x80;
        }
        const std::uint32_t gain = decal_ ? 0x808080u : last.r | static_cast<std::uint32_t>(last.g) << 8 | static_cast<std::uint32_t>(last.b) << 16;
        Source now{tbp_, fbw_, psm_, width_, lines, gain, weight};
        const std::uint32_t whole = width_ * (height_ / 2);
        // Enthusia draws both passes piece by piece: a piece, and at once the filter over it. The first piece tells the strength of the picture; the filter shows
        // the same picture a line lower, so it takes away from the one before as well.
        const int place[4] = {x0, y0, x1, y1};
        if (covered_ && covered_ < whole && (weight != filling_.weight || std::memcmp(place, place_, sizeof place) == 0) && fbp_ == fill_ && tbp_ == filling_.fbp) return filter_ = weight, Found::nothing;
        idle_ = 0;
        std::memcpy(place_, place, sizeof place);
        if ((x0 < 16 && y0 < 16) || fbp_ != fill_ || std::memcmp(&now, &filling_, sizeof now)) covered_ = 0, filter_ = 0, fill_ = fbp_, filling_ = now;
        const auto first = [](int v) { return std::max((v + 15) / 16, 0); };
        const int right = std::min(first(x1), static_cast<int>(width_)), bottom = std::min(first(y1), static_cast<int>(height_ / 2));
        if (covered_ >= whole) return Found::nothing;
        covered_ += static_cast<std::uint32_t>(std::max(right - first(x0), 0) * std::max(bottom - first(y0), 0));
        if (covered_ < whole) return Found::nothing;
        now.weight = 0x80 - ((0x80 - weight) * (0x80 - filter_) >> 7);
        Made &made = made_[made_[0].source.fbp == now.fbp || (made_[1].source.fbp != now.fbp && made_[0].left <= made_[1].left) ? 0 : 1];
        made = Made{now, kStale};
        slot = held;
        if (slot < 0) slot = !kept_[0].on ? 0 : !kept_[1].on ? 1 : kept_[0].age >= kept_[1].age ? 0 : 1;
        kept_[slot] = Kept{true, false, fbp_, fbw_, fpsm_, height_, 0, now};
        return Found::whole;
    }

    struct Made {
        Source source;
        std::uint32_t left = 0;  // displays for which it counts
    };

    Kept kept_[kSlots];
    Made made_[kSlots];
    std::uint32_t filter_ = 0, fixed_ = 0;  // the strength of the second pass; a fixed one of the pieces, 0: that of the shape
    std::uint32_t idle_ = 0;                // displays since the last piece
    int place_[4] = {};                     // where the last piece went
    std::uint32_t target_[2] = {}, fbw_ = 0, width_ = 0, height_ = 0, seen_ = 0, fbp_ = 0, fpsm_ = 0, tbp_ = 0, psm_ = 0, covered_ = 0, fill_ = 0;
    std::uint64_t kind_ = 0;
    int ofx_ = 0, ofy_ = 0;
    bool decal_ = false, blend_ = false, solid_ = false, opaque_ = false;
    Drawing what_ = Drawing::elsewhere;
    Source filling_;
};

}
