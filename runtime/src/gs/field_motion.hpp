// PS2_FIELD_MOTION=1, for games that draw a new picture for every field: mix two fields only where the picture stands still.
//
// The window averages the last two fields, so that text and thin lines whose rows are spread over both are complete. What moves then shows
// twice. With the setting what moves comes from the newest field alone. A pixel is marked when it differs from the field before the last,
// which has the same rows as the newest, or when the last field differs from the one two before it (it was there for one field only). A pixel
// moves when it or one of twelve around it is marked: in running digits single pixels often keep their colour while the digit changes.
// Lettering that lies still over a moving picture would lose half its lines this way, so a pixel that kept its colour for kFieldStill fields of
// its kind is mixed whatever moves around it (StillCount). Where only one of the two fields has stood still that long, they are mixed as well,
// unless something changed just now, after standing still for long, in the pixel or around it: then a digit has changed or something that moves
// has arrived, and the field before may still hold the old picture.
// The two outermost lines at the top and at the bottom are always mixed, because a game may leave them black in every second field.
// gs.wgsl (motion_marks) and blit.wgsl (moves_at) have the same rule for the window that the graphics card draws; tests/field_window.cpp compares them.
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <vector>

namespace ps2::gs {

inline constexpr int kFieldMotion = 12;  // steps of 255 a colour may change without counting as moved (gs.wgsl has the same number)

inline constexpr int kFieldStill = 22;   // fields of one kind, 44 in all, for which a pixel must keep its colour to count as fixed (gs.wgsl, blit.wgsl).
// Fewer, and a dark road or sky that stands still for a moment passes for lettering; with 30 a clock that counts seconds would never be fixed.

inline bool field_motion() {
    static const char *value = std::getenv("PS2_FIELD_MOTION");
    static const bool on = value && (std::strcmp(value, "1") == 0 || std::strcmp(value, "2") == 0);
    return on;
}

// PS2_FIELD_MOTION=2, for games whose lettering has digits that change with every picture: only where both kinds of field have stood still is
// lettering fixed. Such digits come round to the same few shapes, so a part of one can stand still in one kind of field, and mixed with the
// other kind it would show two digits at once. The price: edges of letters that lie in one kind of field only are not completed.
inline bool field_motion_both() {
    static const char *value = std::getenv("PS2_FIELD_MOTION");
    static const bool on = value && std::strcmp(value, "2") == 0;
    return on;
}

// PS2_FIELD_LINES=1, for games that draw 224 lines for every field and move every second field by half a line: a TV shows the lines of one
// field between those of the other, so that text of 16 lines, 8 in each field, is complete. The window shows both fields at the same height and
// mixes them, which blends neighbouring lines. With the setting the picture of the odd field lies half a line lower, as on a TV. It is wrong
// for a game that draws both fields alike, whose picture would then only get softer. Pictures of --frames-dir hold one field and stay as they are.
inline bool field_lines() {
    static const char *value = std::getenv("PS2_FIELD_LINES");
    static const bool on = value && std::strcmp(value, "1") == 0;
    return on;
}

// Where the marks are looked for, in lines of the picture
inline constexpr int kAround[13][2] = {{0, 0}, {-2, 0}, {2, 0}, {0, -2}, {0, 2}, {-4, 0}, {4, 0}, {0, -4}, {0, 4}, {-4, -4}, {4, -4}, {-4, 4}, {4, 4}};

// For how many fields of its kind each pixel has kept its colour, up to 31. kFresh: it changed in the newest one, after standing still for long.
struct StillCount {
    static constexpr std::uint8_t kFresh = 32;
    std::vector<std::uint8_t> kind[2];  // of the last field of each kind
    int newest = 0;                     // the kind of the newest field
    bool both = field_motion_both();

    void clear() { kind[0].clear(), kind[1].clear(); }
    void add(const std::uint32_t *now, const std::uint32_t *before, std::size_t count, bool low) {
        newest = low;
        kind[0].resize(count), kind[1].resize(count);
        std::uint8_t *n = kind[newest].data();
        for (std::size_t i = 0; i < count; ++i) {
            const auto differs = [&](int shift) {
                const int d = static_cast<int>(now[i] >> shift & 255) - static_cast<int>(before[i] >> shift & 255);
                return (d > kFieldMotion) | (d < -kFieldMotion);
            };
            const std::uint8_t was = n[i] & 31;
            n[i] = differs(0) | differs(8) | differs(16) ? (was >= kFieldStill ? kFresh : 0) : (was < 31 ? was + 1 : 31);
        }
    }
    bool fixed(std::size_t i) const {
        const std::uint8_t a = kind[newest][i], b = kind[!newest][i];
        const bool still = (a & 31) >= kFieldStill, last_still = (b & 31) >= kFieldStill;
        return both ? still && last_still : (still && b != kFresh) || (last_still && a != kFresh);
    }
};

// now, last, before and oldest: the four newest fields, a line is `step` rows high. Plain loops, so that compilers use vector instructions.
inline void mix_still(std::uint32_t *to, const std::uint32_t *now, const std::uint32_t *last, const std::uint32_t *before, const std::uint32_t *oldest, std::size_t width, std::size_t height, std::size_t step, StillCount *still = nullptr, bool low = false) {
    if (still) still->add(now, before, width * height, low);
    constexpr std::size_t kBlock = 64;
    static thread_local std::vector<std::uint8_t> marks, moves, fresh;
    const std::size_t count = width * height;
    marks.resize(count);
    std::uint8_t a[4 * kBlock], b[4 * kBlock], c[4 * kBlock], d[4 * kBlock], differ[4 * kBlock];
    for (std::size_t at = 0; at < count; at += kBlock) {
        const std::size_t n = count - at < kBlock ? count - at : kBlock;
        std::memcpy(a, now + at, n * 4), std::memcpy(b, last + at, n * 4), std::memcpy(c, before + at, n * 4), std::memcpy(d, oldest + at, n * 4);
        for (std::size_t i = 0; i < n * 4; ++i) {
            const std::uint8_t x = a[i] > c[i] ? a[i] - c[i] : c[i] - a[i], y = b[i] > d[i] ? b[i] - d[i] : d[i] - b[i];
            differ[i] = (x > y ? x : y) > kFieldMotion ? 255 : 0;
        }
        std::uint32_t m[kBlock];
        std::memcpy(m, differ, n * 4);
        for (std::size_t i = 0; i < n; ++i) marks[at + i] = m[i] ? 255 : 0;
    }
    for (std::size_t y = 0; y < height; ++y) {
        moves.assign(width, 0);
        fresh.assign(width, 0);
        if (y >= 2 * step && y + 2 * step < height)
            for (const auto &around : kAround) {
                const std::ptrdiff_t dx = around[0] * static_cast<std::ptrdiff_t>(step), row = static_cast<std::ptrdiff_t>(y) + around[1] * static_cast<std::ptrdiff_t>(step);
                const std::ptrdiff_t w = static_cast<std::ptrdiff_t>(width), first = dx < 0 ? -dx : 0, end = dx < 0 ? w : w - dx;
                if (row < 0 || row >= static_cast<std::ptrdiff_t>(height)) continue;
                const std::uint8_t *from = marks.data() + row * w;
                std::uint8_t *into = moves.data();
                for (std::ptrdiff_t x = first; x < end; ++x) into[x] |= from[x + dx];
                if (!still) continue;
                const std::uint8_t *counts = still->kind[still->newest].data() + row * w;
                std::uint8_t *changed = fresh.data();
                for (std::ptrdiff_t x = first; x < end; ++x) changed[x] |= counts[x + dx] & StillCount::kFresh;
            }
        const std::uint32_t *p = now + y * width, *q = last + y * width;
        std::uint32_t *out = to + y * width;
        for (std::size_t x = 0; x < width; ++x) {
            const std::uint32_t both = (p[x] & q[x]) + (((p[x] ^ q[x]) & 0xFEFEFEFEu) >> 1);
            out[x] = moves[x] && (!still || fresh[x] || !still->fixed(y * width + x)) ? p[x] : both;
        }
    }
}

// The last two fields of each kind. A field can be missing (the graphics card was not done with it, or the picture was skipped), and then the
// order of the fields says nothing about their kind: kept by their kind, each one is still compared with one that has the same rows.
class FieldMixer {
    std::vector<std::uint32_t> past[2][2], now;  // the newest first
    std::uint32_t shown = 0, seen[2] = {};
    StillCount still;

public:
    static constexpr std::uint32_t kTooOld = 4;  // fields; a kind that has not come for longer is no longer mixed in

    void clear() {
        for (auto &kind : past) kind[0].clear(), kind[1].clear();
        still.clear();
    }
    void mix(std::vector<std::uint32_t> &picture, std::size_t width, std::size_t step, bool odd) {
        ++shown;
        for (int k = 0; k < 2; ++k)
            if (past[k][0].size() != picture.size() || shown - seen[k] > kTooOld) past[k][0].clear(), past[k][1].clear(), still.clear();
        auto &mine = past[odd], &other = past[!odd];
        const std::size_t size = picture.size();
        now = picture;
        if (size && mine[0].size() == size && other[0].size() == size && other[1].size() == size) {
            mix_still(picture.data(), now.data(), other[0].data(), mine[0].data(), other[1].data(), width, size / width, step, &still, odd);
        } else if (const auto &last = other[0].size() == size ? other[0] : mine[0]; last.size() == size) {
            for (std::size_t i = 0; i < size; ++i) picture[i] = (now[i] & last[i]) + (((now[i] ^ last[i]) & 0xFEFEFEFEu) >> 1);
        }
        now.swap(mine[1]);  // the older one makes room
        mine[1].swap(mine[0]);
        seen[odd] = shown;
    }
};

} // namespace ps2::gs
