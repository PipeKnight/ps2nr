// A present pass (blit.wgsl, fsr1.wgsl) without a window or a game: a made-up picture is drawn into a texture and read back. For tests/blit_looks.cpp and
// tests/fsr1.cpp; uses wgpu only.
#pragma once

#include <webgpu/webgpu.h>
#include <webgpu/wgpu.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <set>
#include <string>
#include <vector>

namespace {

WGPUInstance g_instance = nullptr;
WGPUAdapter g_adapter = nullptr;
WGPUDevice g_device = nullptr;
WGPUQueue g_queue = nullptr;
int g_errors = 0, g_checks = 0, g_failed = 0;

WGPUStringView sv(const char *s) { return WGPUStringView{s, WGPU_STRLEN}; }

void on_error(WGPUDevice const *, WGPUErrorType, WGPUStringView m, void *, void *) {
    if (g_errors++ < 3) std::printf("graphics error: %.*s\n", static_cast<int>(m.length == WGPU_STRLEN ? std::strlen(m.data) : m.length), m.data);
}

bool open_device() {
    g_instance = wgpuCreateInstance(nullptr);
    bool done = false;
    WGPURequestAdapterCallbackInfo acb = WGPU_REQUEST_ADAPTER_CALLBACK_INFO_INIT;
    acb.mode = WGPUCallbackMode_AllowSpontaneous;
    acb.callback = [](WGPURequestAdapterStatus s, WGPUAdapter a, WGPUStringView, void *out, void *flag) {
        if (s == WGPURequestAdapterStatus_Success) *static_cast<WGPUAdapter *>(out) = a;
        *static_cast<bool *>(flag) = true;
    };
    acb.userdata1 = &g_adapter;
    acb.userdata2 = &done;
    wgpuInstanceRequestAdapter(g_instance, nullptr, acb);
    while (!done) wgpuInstanceProcessEvents(g_instance);
    if (!g_adapter) return false;
    WGPUAdapterInfo info = WGPU_ADAPTER_INFO_INIT;
    wgpuAdapterGetInfo(g_adapter, &info);
    std::printf("graphics chip: %.*s\n", static_cast<int>(info.device.length), info.device.data);
    wgpuAdapterInfoFreeMembers(info);
    WGPUDeviceDescriptor dd = WGPU_DEVICE_DESCRIPTOR_INIT;
    dd.uncapturedErrorCallbackInfo.callback = on_error;
    WGPURequestDeviceCallbackInfo dcb = WGPU_REQUEST_DEVICE_CALLBACK_INFO_INIT;
    dcb.mode = WGPUCallbackMode_AllowSpontaneous;
    dcb.callback = [](WGPURequestDeviceStatus s, WGPUDevice d, WGPUStringView, void *out, void *flag) {
        if (s == WGPURequestDeviceStatus_Success) *static_cast<WGPUDevice *>(out) = d;
        *static_cast<bool *>(flag) = true;
    };
    done = false;
    dcb.userdata1 = &g_device;
    dcb.userdata2 = &done;
    wgpuAdapterRequestDevice(g_adapter, &dd, dcb);
    while (!done) wgpuInstanceProcessEvents(g_instance);
    if (!g_device) return false;
    g_queue = wgpuDeviceGetQueue(g_device);
    return true;
}

WGPURenderPipeline pipeline(const char *path, const char *entry = "fs") {
    std::ifstream in(path, std::ios::binary);
    const std::string code((std::istreambuf_iterator<char>(in)), {});
    if (code.empty()) {
        std::printf("cannot read %s\n", path);
        return nullptr;
    }
    WGPUShaderSourceWGSL src = WGPU_SHADER_SOURCE_WGSL_INIT;
    src.code = WGPUStringView{code.data(), code.size()};
    WGPUShaderModuleDescriptor md = WGPU_SHADER_MODULE_DESCRIPTOR_INIT;
    md.nextInChain = &src.chain;
    WGPUShaderModule module = wgpuDeviceCreateShaderModule(g_device, &md);
    WGPUColorTargetState color = WGPU_COLOR_TARGET_STATE_INIT;
    color.format = WGPUTextureFormat_BGRA8Unorm;  // as a window's
    WGPUFragmentState fragment = WGPU_FRAGMENT_STATE_INIT;
    fragment.module = module;
    fragment.entryPoint = sv(entry);
    fragment.targetCount = 1;
    fragment.targets = &color;
    WGPURenderPipelineDescriptor rd = WGPU_RENDER_PIPELINE_DESCRIPTOR_INIT;
    rd.vertex.module = module;
    rd.vertex.entryPoint = sv("vs");
    rd.fragment = &fragment;
    WGPURenderPipeline p = wgpuDeviceCreateRenderPipeline(g_device, &rd);
    wgpuShaderModuleRelease(module);
    return g_errors ? nullptr : p;
}

WGPUBuffer buffer(std::uint64_t size, WGPUBufferUsage usage) {
    WGPUBufferDescriptor d = WGPU_BUFFER_DESCRIPTOR_INIT;
    d.size = size;
    d.usage = usage;
    return wgpuDeviceCreateBuffer(g_device, &d);
}

struct Size { std::uint32_t w, h, out_w, out_h; };
using Pixels = std::vector<std::uint32_t>;

// `fields`: the picture and the one before it, one after the other. `texture`: a picture of the output's size as binding 2 in their place (RCAS).
Pixels draw(WGPURenderPipeline p, const Pixels &fields, const Size &s, std::uint32_t blend, std::uint32_t options, const Pixels *texture = nullptr) {
    WGPUBuffer px = buffer(fields.size() * 4, WGPUBufferUsage_Storage | WGPUBufferUsage_CopyDst), par = buffer(32, WGPUBufferUsage_Uniform | WGPUBufferUsage_CopyDst);
    wgpuQueueWriteBuffer(g_queue, px, 0, fields.data(), fields.size() * 4);
    const std::uint32_t words[8] = {s.w, s.h, 0, s.w * s.h, blend, s.out_w, s.out_h, options};
    wgpuQueueWriteBuffer(g_queue, par, 0, words, sizeof words);
    WGPUBindGroupEntry be[2] = {WGPU_BIND_GROUP_ENTRY_INIT, WGPU_BIND_GROUP_ENTRY_INIT};
    be[0].binding = 0, be[0].buffer = px, be[0].size = fields.size() * 4;
    be[1].binding = 1, be[1].buffer = par, be[1].size = 32;
    WGPUTexture input = nullptr;
    WGPUTextureView input_view = nullptr;
    if (texture) {
        WGPUTextureDescriptor id = WGPU_TEXTURE_DESCRIPTOR_INIT;
        id.size = {s.out_w, s.out_h, 1}, id.format = WGPUTextureFormat_RGBA8Unorm, id.usage = WGPUTextureUsage_TextureBinding | WGPUTextureUsage_CopyDst;
        input = wgpuDeviceCreateTexture(g_device, &id);
        WGPUTexelCopyTextureInfo to = WGPU_TEXEL_COPY_TEXTURE_INFO_INIT;
        to.texture = input;
        WGPUTexelCopyBufferLayout rows = WGPU_TEXEL_COPY_BUFFER_LAYOUT_INIT;
        rows.bytesPerRow = s.out_w * 4, rows.rowsPerImage = s.out_h;
        const WGPUExtent3D all = {s.out_w, s.out_h, 1};
        wgpuQueueWriteTexture(g_queue, &to, texture->data(), texture->size() * 4, &rows, &all);
        input_view = wgpuTextureCreateView(input, nullptr);
        be[0] = WGPU_BIND_GROUP_ENTRY_INIT;
        be[0].binding = 2, be[0].textureView = input_view;
    }
    WGPUBindGroupLayout layout = wgpuRenderPipelineGetBindGroupLayout(p, 0);
    WGPUBindGroupDescriptor bd = WGPU_BIND_GROUP_DESCRIPTOR_INIT;
    bd.layout = layout, bd.entryCount = 2, bd.entries = be;
    WGPUBindGroup group = wgpuDeviceCreateBindGroup(g_device, &bd);
    WGPUTextureDescriptor td = WGPU_TEXTURE_DESCRIPTOR_INIT;
    td.size = {s.out_w, s.out_h, 1}, td.format = WGPUTextureFormat_BGRA8Unorm, td.usage = WGPUTextureUsage_RenderAttachment | WGPUTextureUsage_CopySrc;
    WGPUTexture tex = wgpuDeviceCreateTexture(g_device, &td);
    WGPUTextureView view = wgpuTextureCreateView(tex, nullptr);
    WGPUCommandEncoder enc = wgpuDeviceCreateCommandEncoder(g_device, nullptr);
    WGPURenderPassColorAttachment att = WGPU_RENDER_PASS_COLOR_ATTACHMENT_INIT;
    att.view = view, att.loadOp = WGPULoadOp_Clear, att.storeOp = WGPUStoreOp_Store;
    WGPURenderPassDescriptor rd = WGPU_RENDER_PASS_DESCRIPTOR_INIT;
    rd.colorAttachmentCount = 1, rd.colorAttachments = &att;
    WGPURenderPassEncoder rp = wgpuCommandEncoderBeginRenderPass(enc, &rd);
    wgpuRenderPassEncoderSetPipeline(rp, p);
    wgpuRenderPassEncoderSetBindGroup(rp, 0, group, 0, nullptr);
    wgpuRenderPassEncoderDraw(rp, 3, 1, 0, 0);
    wgpuRenderPassEncoderEnd(rp);
    wgpuRenderPassEncoderRelease(rp);
    const std::uint32_t row = (s.out_w * 4 + 255) / 256 * 256;
    WGPUBuffer back = buffer(std::uint64_t{row} * s.out_h, WGPUBufferUsage_CopyDst | WGPUBufferUsage_MapRead);
    WGPUTexelCopyTextureInfo from = WGPU_TEXEL_COPY_TEXTURE_INFO_INIT;
    from.texture = tex;
    WGPUTexelCopyBufferInfo to = WGPU_TEXEL_COPY_BUFFER_INFO_INIT;
    to.buffer = back, to.layout.bytesPerRow = row, to.layout.rowsPerImage = s.out_h;
    const WGPUExtent3D ext = {s.out_w, s.out_h, 1};
    wgpuCommandEncoderCopyTextureToBuffer(enc, &from, &to, &ext);
    WGPUCommandBuffer cmd = wgpuCommandEncoderFinish(enc, nullptr);
    wgpuQueueSubmit(g_queue, 1, &cmd);
    bool done = false;
    WGPUBufferMapCallbackInfo cb = WGPU_BUFFER_MAP_CALLBACK_INFO_INIT;
    cb.mode = WGPUCallbackMode_AllowProcessEvents;
    cb.callback = [](WGPUMapAsyncStatus, WGPUStringView, void *flag, void *) { *static_cast<bool *>(flag) = true; };
    cb.userdata1 = &done;
    wgpuBufferMapAsync(back, WGPUMapMode_Read, 0, std::uint64_t{row} * s.out_h, cb);
    while (!done) wgpuDevicePoll(g_device, true, nullptr);
    Pixels out(std::size_t{s.out_w} * s.out_h);
    if (const auto *m = static_cast<const std::uint8_t *>(wgpuBufferGetConstMappedRange(back, 0, std::uint64_t{row} * s.out_h)))
        for (std::uint32_t y = 0; y < s.out_h; ++y) std::memcpy(out.data() + std::size_t{y} * s.out_w, m + std::size_t{y} * row, s.out_w * 4);
    wgpuBufferUnmap(back);
    wgpuCommandBufferRelease(cmd), wgpuCommandEncoderRelease(enc), wgpuTextureViewRelease(view), wgpuTextureRelease(tex);
    wgpuBindGroupRelease(group), wgpuBindGroupLayoutRelease(layout), wgpuBufferRelease(px), wgpuBufferRelease(par), wgpuBufferRelease(back);
    if (input) wgpuTextureViewRelease(input_view), wgpuTextureRelease(input);
    return out;
}

// slanted bright shapes over a soft ramp, thin lines and some noise: edges for the edge test, flat parts and single pixels
void paint(Pixels &out, std::uint32_t w, std::uint32_t h, std::uint32_t seed) {
    std::uint32_t r = seed * 2654435761u + 1u;
    for (std::uint32_t y = 0; y < h; ++y)
        for (std::uint32_t x = 0; x < w; ++x) {
            r ^= r << 13, r ^= r >> 17, r ^= r << 5;
            std::uint32_t red = x * 255 / w, green = y * 255 / h, blue = 60;
            if ((x * 3 + y * 2 + seed * 40) % 160 < 50) red = 240, green = 230, blue = 200;
            if ((x + y * 5 + seed * 17) % 97 == 0) red = green = blue = 10;
            if (x > w * 3 / 4 && y < h / 4) red = r & 255u, green = (r >> 8) & 255u, blue = (r >> 16) & 255u;
            out.push_back(red | green << 8 | blue << 16 | 0xFF000000u);
        }
}

std::size_t different(const Pixels &a, const Pixels &b) {
    std::size_t n = 0;
    for (std::size_t i = 0; i < a.size(); ++i) n += a[i] != b[i];
    return n;
}

}  // namespace
