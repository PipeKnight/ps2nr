// What the picture looks make of a picture of a game: a PPM file as the game draws it, enlarged to a window by the present passes (blit.wgsl, fsr1.wgsl) and
// written as PPM files to look at. With a second picture of the same moment at a higher resolution it also says how close each look comes to that one.
//   ps2lookpictures time <blit.wgsl> <fsr1.wgsl> <width>x<height of the game's picture> <width>x<height of the window>   what each look costs on this graphics chip
//   ps2lookpictures <blit.wgsl> <fsr1.wgsl> <picture.ppm> <width>x<height> <output prefix> [<the same moment at a higher resolution.ppm>]
// The distance is the mean squared error of the brightness, as PSNR in dB (more is closer): of the whole picture, and of its edges alone, where looks differ.
#include "present_pass.hpp"

#include <chrono>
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

struct Look { const char *name; std::uint32_t options; };
constexpr Look kLooks[] = {{"crisp", 0}, {"soft", 2}, {"sharp", 4}, {"sharp_edges", 5}, {"fsr1-strong", 6}, {"fsr1-medium", 6 | 1u << 16}, {"fsr1-light", 6 | 2u << 16}, {"fsr1-off", 6 | 3u << 16}};

// The time of one look in milliseconds: the same passes 12 times in one go, less 2 times, so that what happens once does not count; the best of five.
double cost(WGPURenderPipeline blit, WGPURenderPipeline easu, WGPURenderPipeline rcas, const Pixels &fields, const Size &s, std::uint32_t options) {
    const bool fsr = (options & 7u) == 6u;
    WGPUBuffer px = buffer(fields.size() * 4, WGPUBufferUsage_Storage | WGPUBufferUsage_CopyDst), par = buffer(32, WGPUBufferUsage_Uniform | WGPUBufferUsage_CopyDst);
    wgpuQueueWriteBuffer(g_queue, px, 0, fields.data(), fields.size() * 4);
    const std::uint32_t words[8] = {s.w, s.h, 0, s.w * s.h, 0, s.out_w, s.out_h, options};
    wgpuQueueWriteBuffer(g_queue, par, 0, words, sizeof words);
    WGPUTexture to[2];
    WGPUTextureView view[2];
    for (int i = 0; i < 2; ++i) {
        WGPUTextureDescriptor d = WGPU_TEXTURE_DESCRIPTOR_INIT;
        d.size = {s.out_w, s.out_h, 1}, d.format = WGPUTextureFormat_BGRA8Unorm, d.usage = WGPUTextureUsage_RenderAttachment | WGPUTextureUsage_TextureBinding;
        to[i] = wgpuDeviceCreateTexture(g_device, &d), view[i] = wgpuTextureCreateView(to[i], nullptr);
    }
    const auto bind = [&](WGPURenderPipeline p, bool texture) {
        WGPUBindGroupEntry be[2] = {WGPU_BIND_GROUP_ENTRY_INIT, WGPU_BIND_GROUP_ENTRY_INIT};
        if (texture) be[0].binding = 2, be[0].textureView = view[0];
        else be[0].binding = 0, be[0].buffer = px, be[0].size = fields.size() * 4;
        be[1].binding = 1, be[1].buffer = par, be[1].size = 32;
        WGPUBindGroupLayout layout = wgpuRenderPipelineGetBindGroupLayout(p, 0);
        WGPUBindGroupDescriptor d = WGPU_BIND_GROUP_DESCRIPTOR_INIT;
        d.layout = layout, d.entryCount = 2, d.entries = be;
        WGPUBindGroup group = wgpuDeviceCreateBindGroup(g_device, &d);
        wgpuBindGroupLayoutRelease(layout);
        return group;
    };
    WGPUBindGroup first = bind(fsr ? easu : blit, false), second = fsr ? bind(rcas, true) : nullptr;
    const auto run = [&](int times) {
        WGPUCommandEncoder enc = wgpuDeviceCreateCommandEncoder(g_device, nullptr);
        const auto pass = [&](WGPURenderPipeline p, WGPUBindGroup group, WGPUTextureView target) {
            WGPURenderPassColorAttachment att = WGPU_RENDER_PASS_COLOR_ATTACHMENT_INIT;
            att.view = target, att.loadOp = WGPULoadOp_Clear, att.storeOp = WGPUStoreOp_Store;
            WGPURenderPassDescriptor rd = WGPU_RENDER_PASS_DESCRIPTOR_INIT;
            rd.colorAttachmentCount = 1, rd.colorAttachments = &att;
            WGPURenderPassEncoder rp = wgpuCommandEncoderBeginRenderPass(enc, &rd);
            wgpuRenderPassEncoderSetPipeline(rp, p), wgpuRenderPassEncoderSetBindGroup(rp, 0, group, 0, nullptr);
            wgpuRenderPassEncoderDraw(rp, 3, 1, 0, 0), wgpuRenderPassEncoderEnd(rp), wgpuRenderPassEncoderRelease(rp);
        };
        for (int i = 0; i < times; ++i) {
            pass(fsr ? easu : blit, first, view[fsr ? 0 : 1]);
            if (fsr) pass(rcas, second, view[1]);
        }
        WGPUCommandBuffer cmd = wgpuCommandEncoderFinish(enc, nullptr);
        const auto began = std::chrono::steady_clock::now();
        wgpuQueueSubmit(g_queue, 1, &cmd);
        wgpuDevicePoll(g_device, true, nullptr);
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count();
        wgpuCommandBufferRelease(cmd), wgpuCommandEncoderRelease(enc);
        return ms;
    };
    run(1);
    double few = 1e9, many = 1e9;
    for (int i = 0; i < 5; ++i) few = std::min(few, run(2)), many = std::min(many, run(12));
    wgpuBindGroupRelease(first), wgpuBufferRelease(px), wgpuBufferRelease(par);
    if (second) wgpuBindGroupRelease(second);
    for (int i = 0; i < 2; ++i) wgpuTextureViewRelease(view[i]), wgpuTextureRelease(to[i]);
    return (many - few) / 10;
}

int times(char **argv) {
    Size s{};
    if (std::sscanf(argv[2], "%ux%u", &s.w, &s.h) != 2 || std::sscanf(argv[3], "%ux%u", &s.out_w, &s.out_h) != 2 || !s.w || !s.h || !s.out_w || !s.out_h || std::max({s.w, s.h, s.out_w, s.out_h}) > 8192)
        return std::printf("sizes as 640x448 1920x1080\n"), 2;
    if (!open_device()) return std::printf("no graphics chip\n"), 2;
    WGPURenderPipeline blit = pipeline(argv[0]), easu = pipeline(argv[1], "easu"), rcas = pipeline(argv[1], "rcas");
    if (!blit || !easu || !rcas) return std::printf("a shader was refused\n"), 1;
    Pixels fields;
    paint(fields, s.w, s.h, 1), paint(fields, s.w, s.h, 1);
    std::printf("%ux%u in a window of %ux%u\n", s.w, s.h, s.out_w, s.out_h);
    double sharp = 0;
    for (const Look &look : kLooks) {
        const double ms = cost(blit, easu, rcas, fields, s, look.options);
        if (look.options == 4) sharp = ms;
        std::printf("%-12s %8.3f ms", look.name, ms);
        if (sharp > 0) std::printf("   %.2f times Sharp", ms / sharp);
        std::printf("\n");
    }
    return g_errors ? 1 : 0;
}

}  // namespace

int main(int argc, char **argv) {
    if (argc == 6 && std::string(argv[1]) == "time") return times(argv + 2);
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
    for (const Look &look : kLooks) {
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
