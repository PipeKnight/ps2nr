// No game data: mix_still (PS2_FIELD_MOTION) averages two fields where the picture stands still and takes the newest where it moves.
#include "gs/field_motion.hpp"

#include <cstdio>
#include <vector>

int main() {
    constexpr std::uint32_t kEven = 0xFF204060u, kOdd = 0xFFE0A060u, kNew = 0xFF00FF00u, kMixed = 0xFF807060u;
    using ps2::gs::kFieldMotion;
    int failed = 0;
    for (const std::size_t step : {std::size_t{1}, std::size_t{3}}) {
        const std::size_t width = 71 * step, height = 40 * step;
        // Text: the two kinds of field differ much, each stays the same.
        std::vector<std::uint32_t> now(width * height, kEven), last(width * height, kOdd), before = now, oldest = last, out(width * height);
        const auto at = [&](std::size_t x, std::size_t y) { return y * step * width + x * step; };
        const auto check = [&](const char *what, std::size_t x, std::size_t y, std::uint32_t want) {
            if (out[at(x, y)] == want) return;
            ++failed;
            std::printf("FAIL %s, line %zu, column %zu, step %zu: %08x instead of %08x\n", what, y, x, step, out[at(x, y)], want);
        };
        now[at(10, 10)] = kNew;                   // changed in the newest field
        last[at(30, 10)] = kNew;                  // was there for one field only
        now[at(50, 10)] = kEven + kFieldMotion;     // as much as may change
        now[at(50, 30)] = kEven + kFieldMotion + 1; // one step more, in one colour only
        now[at(70, 20)] = kNew;                   // the last column
        for (std::size_t x = 0; x < 71 * step; ++x) now[x] = before[x] = 0xFF000000u;  // a black first row in every second field
        now[at(20, 0)] = kNew;
        now[at(20, 1)] = kNew;
        ps2::gs::mix_still(out.data(), now.data(), last.data(), before.data(), oldest.data(), width, height, step);
        check("changed", 10, 10, kNew);
        for (const auto &around : ps2::gs::kAround)
            if (around[0] || around[1]) check("next to it", 10 + around[0], 10 + around[1], kEven);
        check("not asked", 11, 10, kMixed);
        check("too far", 15, 10, kMixed);
        check("gone again", 30, 10, kEven);
        check("still enough", 50, 10, kMixed + kFieldMotion / 2);
        check("just moved", 50, 30, kEven + kFieldMotion + 1);
        check("last column", 70, 20, kNew);
        check("not the next row's first", 0, 21, kMixed);
        check("black line", 40, 0, 0xFF705030u);
        check("black line, moving", 24, 0, 0xFF705030u);
        check("still", 40, 30, kMixed);
        std::vector<std::uint32_t> in_place = now;
        ps2::gs::mix_still(in_place.data(), in_place.data(), last.data(), before.data(), oldest.data(), width, height, step);
        if (in_place != out) ++failed, std::printf("FAIL in place, step %zu\n", step);
    }
    // Lettering that stands still while the picture around it moves: one row of it in the even fields, the next one in the odd fields
    {
        const std::size_t width = 40, height = 20, text = 10 * width + 20;
        std::vector<std::uint32_t> field[4], out(width * height);
        ps2::gs::StillCount still;
        const auto show = [&](int t, bool arrives) {
            field[3].swap(field[2]), field[2].swap(field[1]), field[1].swap(field[0]);
            field[0].assign(width * height, 0xFF000000u + static_cast<std::uint32_t>(t) * 0x050D11u);
            field[0][text] = t & 1 ? kOdd : kEven;                      // still in both kinds
            if (t & 1) field[0][text + width] = kOdd;                  // still in the odd fields only
            field[0][text + 5] = arrives ? kNew : 0xFF000000u;         // a flat colour, until something arrives
            if (t >= 3) ps2::gs::mix_still(out.data(), field[0].data(), field[1].data(), field[2].data(), field[3].data(), width, height, 1, &still, t & 1);
        };
        const auto expect = [&](const char *what, std::size_t i, std::uint32_t want) {
            if (out[i] != want) ++failed, std::printf("FAIL %s: %08x instead of %08x\n", what, out[i], want);
        };
        const auto mean = [](std::uint32_t a, std::uint32_t b) { return (a & b) + (((a ^ b) & 0xFEFEFEFEu) >> 1); };
        for (int t = 0; t < 10; ++t) show(t, false);
        expect("lettering, too early", text, kOdd);
        for (int t = 10; t < 60; ++t) show(t, false);
        expect("lettering", text, kMixed);
        expect("lettering in one kind of field", text + width, mean(kOdd, field[1][text + width]));
        expect("around it", text + 2, field[0][text + 2]);
        show(60, true);
        expect("lettering in the other field", text + width, mean(field[0][text + width], kOdd));
        expect("arrives", text + 5, kNew);
        show(61, false);
        expect("gone at once", text + 5, 0xFF000000u);
    }
    // Two pictures, each with other rows in the even and the odd fields, change after standing still for long: a digit (one jump) and a parked
    // car that starts to move (a step to the right every other field, then in every field). No pixel may ever hold anything of an older picture.
    for (const bool car : {false, true}) {
        const std::size_t width = 60, height = 24;
        std::vector<std::uint32_t> field[4], out(width * height);
        ps2::gs::StillCount still;
        const auto picture = [&](int t, int place, std::size_t x, std::size_t y) {  // the shape is 12 wide and 10 high, with a stripe in it
            const int u = static_cast<int>(x) - 15 - place, v = static_cast<int>(y) - 7;
            const bool in = u >= 0 && u < 12 && v >= 0 && v < 10 && !(u >= 3 && u < 8 && ((v + (t & 1)) / 2) % 2 == (car ? 0 : place & 1));
            return in ? 0xFFE0E0E0u : (t & 1) && v == 10 ? 0xFF000000u : 0xFF303030u;
        };
        const auto place = [&](int t) { return t < 60 ? 0 : !car ? 1 : t < 68 ? (t - 60) / 2 + 1 : t - 63; };
        int old = 0;
        for (int t = 0; t < 80; ++t) {
            field[3].swap(field[2]), field[2].swap(field[1]), field[1].swap(field[0]);
            field[0].resize(width * height);
            for (std::size_t y = 0; y < height; ++y)
                for (std::size_t x = 0; x < width; ++x) field[0][y * width + x] = picture(t, place(t), x, y);
            if (t < 3) continue;
            ps2::gs::mix_still(out.data(), field[0].data(), field[1].data(), field[2].data(), field[3].data(), width, height, 1, &still, t & 1);
            if (t < 60) continue;
            for (std::size_t y = 2; y + 2 < height; ++y)
                for (std::size_t x = 0; x < width; ++x) {
                    const std::uint32_t now = field[0][y * width + x], other = picture(t + 1, place(t), x, y);  // the same moment in the other kind of rows
                    const std::uint32_t got = out[y * width + x], both = (now & other) + (((now ^ other) & 0xFEFEFEFEu) >> 1);
                    old += got != now && got != both;
                }
        }
        if (old) ++failed, std::printf("FAIL %s: %d pixels hold an older picture\n", car ? "a parked car starts to move" : "a digit changes", old);
    }
    // A running digit: a pixel that keeps its colour in the even fields and changes in the odd ones. PS2_FIELD_MOTION=2 takes it from the newest field.
    for (const bool both : {false, true}) {
        const std::size_t width = 40, height = 20, digit = 10 * width + 20, text = digit + 10;
        std::vector<std::uint32_t> field[4], out(width * height);
        ps2::gs::StillCount still;
        still.both = both;
        for (int t = 0; t < 61; ++t) {
            field[3].swap(field[2]), field[2].swap(field[1]), field[1].swap(field[0]);
            field[0].assign(width * height, 0xFF000000u + static_cast<std::uint32_t>(t % 3) * 0x303030u);
            field[0][digit] = t & 1 ? (t % 3 ? kNew : kOdd) : kEven;
            field[0][text] = t & 1 ? kOdd : kEven;
            if (t >= 3) ps2::gs::mix_still(out.data(), field[0].data(), field[1].data(), field[2].data(), field[3].data(), width, height, 1, &still, t & 1);
        }
        const std::uint32_t mixed = (kEven & field[1][digit]) + (((kEven ^ field[1][digit]) & 0xFEFEFEFEu) >> 1);
        if (out[digit] != (both ? kEven : mixed)) ++failed, std::printf("FAIL running digit, both %d: %08x\n", both, out[digit]);
        if (out[text] != kMixed) ++failed, std::printf("FAIL lettering, both %d: %08x\n", both, out[text]);
    }
    // Fields that go missing: lettering that is only in the odd fields' rows stays, and nothing moving is mixed.
    {
        const std::size_t width = 40, height = 20, text = 10 * width + 20;
        ps2::gs::FieldMixer mixer;
        int wrong = 0;
        for (int t = 0; t < 200; ++t) {
            std::vector<std::uint32_t> picture(width * height, 0xFF000000u + static_cast<std::uint32_t>(t % 7) * 0x202020u);
            picture[text] = t & 1 ? kOdd : kEven;
            const std::uint32_t around = picture[text + 2];
            if (t >= 60 && (t % 7 == 3 || t % 31 < 2)) continue;  // one, or two in a row
            mixer.mix(picture, width, 1, t & 1);
            if (t > 60) wrong += picture[text] != kMixed || picture[text + 2] != around;
        }
        if (wrong) ++failed, std::printf("FAIL missing fields: %d pictures are wrong\n", wrong);
        // Only one kind is left: it is mixed with itself, never with an old field of the other kind.
        std::vector<std::uint32_t> picture;
        for (int t = 0; t < 12; ++t) picture.assign(width * height, kNew), mixer.mix(picture, width, 1, true);
        if (picture[text] != kNew) ++failed, std::printf("FAIL one kind only: %08x\n", picture[text]);
        // Another size starts anew.
        picture.assign(width * 4, kEven);
        mixer.mix(picture, width, 1, false);
        if (picture[0] != kEven) ++failed, std::printf("FAIL another size: %08x\n", picture[0]);
    }
    std::printf(failed ? "%d checks failed\n" : "field motion: all checks passed\n", failed);
    return failed != 0;
}
