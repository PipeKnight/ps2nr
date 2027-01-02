// What the picture looks make of a picture of a game: a PPM file as the game draws it, enlarged to a window by the present passes (blit.wgsl, fsr1.wgsl) and
// written as PPM files to look at. With a second picture of the same moment at a higher resolution it also says how close each look comes to that one.
//   ps2lookpictures <blit.wgsl> <fsr1.wgsl> <picture.ppm> <width>x<height> <output prefix> [<the same moment at a higher resolution.ppm>]
// The distance is the mean squared error of the brightness, as PSNR in dB (more is closer): of the whole picture, and of its edges alone, where looks differ.
#include "present_pass.hpp"

#include <cmath>

namespace {

struct Picture {
    std::uint32_t w = 0, h = 0;
    Pixels pixels;
};

Picture read_ppm(const char *path) {
    std::ifstream in(path, std::ios::binary);
    std::string kind;
    Picture p;
    int most = 0;
    in >> kind >> p.w >> p.h >> most;
    in.get();
    if (!in || kind != "P6" || most != 255 || !p.w || !p.h || p.w > 8192 || p.h > 8192) return {};
    std::vector<char> bytes(std::size_t{p.w} * p.h * 3);
    in.read(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    if (!in) return {};
    for (std::size_t i = 0; i < bytes.size(); i += 3)
        p.pixels.push_back(static_cast<std::uint8_t>(bytes[i]) | static_cast<std::uint8_t>(bytes[i + 1]) << 8 | static_cast<std::uint8_t>(bytes[i + 2]) << 16 | 0xFF000000u);
    return p;
}

// `p` has red in the low byte
void write_ppm(const std::string &path, const Pixels &p, std::uint32_t w, std::uint32_t h) {
    std::ofstream out(path, std::ios::binary);
    out << "P6\n" << w << ' ' << h << "\n255\n";
    std::string bytes;
    for (const std::uint32_t v : p) bytes += {static_cast<char>(v), static_cast<char>(v >> 8), static_cast<char>(v >> 16)};
    out << bytes;
}

Pixels turned(Pixels p) {  // a window has blue in the low byte
    for (std::uint32_t &v : p) v = (v & 0xFF00FF00u) | (v >> 16 & 255u) | (v & 255u) << 16;
    return p;
}

double bright(std::uint32_t v) { return 0.299 * (v & 255u) + 0.587 * (v >> 8 & 255u) + 0.114 * (v >> 16 & 255u); }

void closeness(const Pixels &a, const Pixels &truth, std::uint32_t w, std::uint32_t h, double &whole, double &edges) {
    double all = 0, edge = 0;
    std::size_t n = 0;
    for (std::uint32_t y = 1; y + 1 < h; ++y)
        for (std::uint32_t x = 1; x + 1 < w; ++x) {
            const std::size_t i = std::size_t{y} * w + x;
            const double d = bright(a[i]) - bright(truth[i]);
            all += d * d;
            if (std::abs(bright(truth[i + 1]) - bright(truth[i - 1])) + std::abs(bright(truth[i + w]) - bright(truth[i - w])) < 24) continue;
            edge += d * d, ++n;
        }
    const auto db = [](double sum, std::size_t count) { return count ? 10 * std::log10(255.0 * 255.0 / std::max(sum / static_cast<double>(count), 1e-6)) : 0.0; };
    whole = db(all, std::size_t{w - 2} * (h - 2)), edges = db(edge, n);
}

}  // namespace

int main(int argc, char **argv) {
    Size s{};
    if (argc < 6 || std::sscanf(argv[4], "%ux%u", &s.out_w, &s.out_h) != 2 || !s.out_w || !s.out_h || s.out_w > 8192 || s.out_h > 8192)
        return std::printf("usage: ps2lookpictures <blit.wgsl> <fsr1.wgsl> <picture.ppm> <width>x<height> <output prefix> [<higher resolution.ppm>]\n"), 2;
    const Picture small = read_ppm(argv[3]), large = argc > 6 ? read_ppm(argv[6]) : Picture{};
    if (small.pixels.empty() || (argc > 6 && large.pixels.empty())) return std::printf("not a picture that this can read\n"), 2;
    if (!open_device()) return std::printf("no graphics chip\n"), 2;
    WGPURenderPipeline blit = pipeline(argv[1]), easu = pipeline(argv[2], "easu"), rcas = pipeline(argv[2], "rcas");
    if (!blit || !easu || !rcas) return std::printf("a shader was refused\n"), 1;
    const auto both = [](const Pixels &p) { Pixels twice = p; twice.insert(twice.end(), p.begin(), p.end()); return twice; };  // the field before it is not read
    Pixels truth;
    if (!large.pixels.empty()) {
        const Size l{large.w, large.h, s.out_w, s.out_h};
        truth = turned(draw(blit, both(large.pixels), l, 0, 4));
        write_ppm(std::string(argv[5]) + "-higher.ppm", truth, s.out_w, s.out_h);
    }
    s.w = small.w, s.h = small.h;
    const Pixels fields = both(small.pixels);
    struct Look { const char *name; std::uint32_t options; };
    for (const Look &look : {Look{"crisp", 0}, Look{"soft", 2}, Look{"sharp", 4}, Look{"sharp_edges", 5}, Look{"fsr1-strong", 6}, Look{"fsr1-medium", 6 | 1u << 16}, Look{"fsr1-light", 6 | 2u << 16}, Look{"fsr1-off", 6 | 3u << 16}}) {
        Pixels shown;
        if ((look.options & 7u) == 6u) {
            const Pixels enlarged = turned(draw(easu, fields, s, 0, look.options));
            shown = turned(draw(rcas, fields, s, 0, look.options, &enlarged));
        } else shown = turned(draw(blit, fields, s, 0, look.options));
        write_ppm(std::string(argv[5]) + "-" + look.name + ".ppm", shown, s.out_w, s.out_h);
        std::printf("%-12s", look.name);
        if (!truth.empty()) {
            double whole = 0, edges = 0;
            closeness(shown, truth, s.out_w, s.out_h, whole, edges);
            std::printf(" %6.2f dB, edges %6.2f dB", whole, edges);
        }
        std::printf("\n");
    }
    return g_errors ? 1 : 0;
}
