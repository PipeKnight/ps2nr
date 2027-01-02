// The present pass (runtime/src/gs/gpu/blit.wgsl) without a window or a game: a made-up picture is enlarged and reduced into a texture and
// read back.
//   - With nothing switched on (Deinterlace and Bilinear filter on auto) every look must give the pixels of the reference shader, e.g. the
//     blit.wgsl before a change; the reference is the second argument, without one this part is skipped.
//   - Bilinear filter: smooth is what the soft looks do, sharp what the crisp ones do, off gives source pixels only.
//   - Deinterlace blend (blend word 2) never reads the previous field, in every look and in a picture bigger than the window.
// Needs a graphics chip, uses wgpu only: ninja ps2blitlookstest && ./ps2blitlookstest <blit.wgsl> [<reference.wgsl>]
#include "present_pass.hpp"

namespace {

void check(bool ok, const char *what, const Size &s, std::uint32_t look, std::uint32_t blend, std::size_t n) {
    ++g_checks;
    if (ok) return;
    ++g_failed;
    std::printf("FAIL %s: %ux%u to %ux%u, look %u, blend %u: %zu pixels differ\n", what, s.w, s.h, s.out_w, s.out_h, look, blend, n);
}

}  // namespace

int main(int argc, char **argv) {
    if (argc < 2) return std::printf("usage: ps2blitlookstest <blit.wgsl> [<reference.wgsl>]\n"), 2;
    if (!open_device()) return std::printf("no graphics chip\n"), 2;
    WGPURenderPipeline now = pipeline(argv[1]), before = argc > 2 ? pipeline(argv[2]) : nullptr;
    if (!now || (argc > 2 && !before)) return std::printf("a shader was refused\n"), 1;
    constexpr Size kSizes[] = {{640, 448, 1280, 960}, {640, 224, 1280, 960}, {512, 448, 1440, 1080}, {1280, 896, 1280, 960}, {1280, 896, 960, 720}, {1920, 1344, 960, 720}};
    for (const Size &s : kSizes) {
        const bool reduced = s.w > s.out_w + s.out_w / 16;
        Pixels fields, other;
        paint(fields, s.w, s.h, 1);
        other = fields;
        paint(fields, s.w, s.h, 2);
        paint(other, s.w, s.h, 77);
        Pixels auto_look[6];
        for (std::uint32_t look = 0; look < 6; ++look) {
            for (std::uint32_t blend = 0; blend < 2; ++blend)
                for (std::uint32_t crop = 0; crop < 5; crop += 2) {
                    const Pixels a = draw(now, fields, s, blend, look | crop << 8);
                    if (!crop && !blend) auto_look[look] = a;
                    if (!before) continue;
                    const std::size_t n = different(a, draw(before, fields, s, blend, look | crop << 8));
                    check(n == 0, "nothing switched on, same as the reference", s, look, blend, n);
                }
            const Pixels one = draw(now, fields, s, 2, look);
            std::size_t n = different(one, draw(now, other, s, 2, look));
            check(n == 0, "Deinterlace blend does not read the previous field", s, look, 2, n);
            n = different(one, auto_look[look]);
            check(reduced ? n == 0 : n != 0, reduced ? "a reduced picture stays as it is with Deinterlace blend" : "Deinterlace blend changes the picture", s, look, 2, n);
        }
        for (std::uint32_t look = 0; look < 4; ++look) {
            const Pixels off = draw(now, fields, s, 0, look | 1u << 12), smooth = draw(now, fields, s, 0, look | 2u << 12), sharp = draw(now, fields, s, 0, look | 3u << 12);
            std::size_t n = different(smooth, auto_look[look | 2u]);
            check(n == 0, "Bilinear smooth is the soft look", s, look, 0, n);
            n = different(sharp, auto_look[look & 1u]);
            check(n == 0, "Bilinear sharp is the crisp look", s, look, 0, n);
            if (look & 1u || reduced) continue;  // plain enlargement only: with edge smoothing the blends mix colours again
            const std::set<std::uint32_t> source(fields.begin(), fields.begin() + s.w * s.h);
            n = 0;
            for (std::uint32_t v : off) n += !source.count((v & 0xFF00FF00u) | (v >> 16 & 255u) | (v & 255u) << 16);
            check(n == 0, "Bilinear off shows source pixels only", s, look, 0, n);
        }
    }
    std::printf("blit looks test: %d checks, %d failed, %d graphics errors%s\n", g_checks, g_failed, g_errors, before ? "" : " (no reference shader given)");
    return g_failed || g_errors ? 1 : 0;
}
