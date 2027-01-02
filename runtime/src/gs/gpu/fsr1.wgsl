// AMD FidelityFX Super Resolution 1 (FSR 1) as a picture look: EASU enlarges the PS2 picture along its edges, RCAS then sharpens it. Two passes,
// because the sharpening reads the enlarged neighbours. The window's size and the picture come as in blit.wgsl (the same buffers).
//
// Written in WGSL after ffx_fsr1.h and ffx_a.h, version 1.20210629 (https://github.com/GPUOpen-Effects/FidelityFX-FSR, commit a21ffb8f6c13), the
// 32-bit forms FsrEasuF and FsrRcasF with FSR_RCAS_DENOISE, which spares single dots, as the 16-bit dither of many PS2 games makes them.
// tests/fsr1.cpp compares both passes with AMD's own text. Changed: the source is a buffer and not a texture, so the twelve pixels are read one by
// one; fields are joined as in blit.wgsl; pixels beyond the border are the border's.
//
// Copyright (c) 2021 Advanced Micro Devices, Inc. All rights reserved.
// Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated documentation files (the "Software"), to deal
// in the Software without restriction, including without limitation the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the Software is furnished to do so, subject to the following conditions:
// The above copyright notice and this permission notice shall be included in all copies or substantial portions of the Software.
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
// THE SOFTWARE.

struct Blit {
    width: u32,
    height: u32,
    current: u32,
    previous: u32,
    blend: u32,  // as in blit.wgsl
    out_width: u32,
    out_height: u32,
    options: u32,  // bits 8..10 overscan crop as in blit.wgsl, 16..17 how much less sharp than AMD's usual
}

@group(0) @binding(0) var<storage, read> pixels: array<u32>;
@group(0) @binding(1) var<uniform> blit: Blit;
@group(0) @binding(2) var enlarged: texture_2d<f32>;

// The same as in blit.wgsl. The fields of the picture: whether the one before is averaged in at this pixel of the window, and by how many rows each of them lies lower. Found once
// for each pixel of the window (find_fields).
var<private> mixing: bool = false;
var<private> lower_now: i32 = 0;
var<private> lower_last: i32 = 0;

// where a row of the picture begins
fn row_at(y: i32, lower: i32) -> u32 { return u32(clamp(y - lower, 0, i32(blit.height) - 1)) * blit.width; }

// PS2_FIELD_MOTION, the rule of field_motion.hpp: true where the picture moves, so that it comes from the newest field alone. From the marks that gs.wgsl
// (motion_marks) leaves in the fourth byte of both fields.
fn moves_at(uv: vec2<f32>) -> bool {
    let scale = i32(blit.blend >> 24u);
    let size = vec2<i32>(i32(blit.width), i32(blit.height));
    let at = clamp(vec2<i32>(floor(uv * vec2<f32>(size))), vec2<i32>(0), size - 1);
    if (at.y < 2 * scale || at.y >= size.y - 2 * scale) { return false; }
    // Lettering that has stood still for long is always averaged, whatever moves around it (StillCount::fixed). The count is stored inverted: 22 or more are 9 or less.
    let now = pixels[blit.current + row_at(at.y, lower_now) + u32(at.x)];
    let last = pixels[blit.previous + row_at(at.y, lower_last) + u32(at.x)];
    let still = ((now >> 26u) & 31u) <= 9u;
    let last_still = ((last >> 26u) & 31u) <= 9u;
    let fixed_here = select((still && (last & 0x80000000u) != 0u) || last_still, still && last_still, (blit.blend & 4u) != 0u);
    var around = array<vec2<i32>, 13>(vec2<i32>(0, 0), vec2<i32>(-2, 0), vec2<i32>(2, 0), vec2<i32>(0, -2), vec2<i32>(0, 2), vec2<i32>(-4, 0),
        vec2<i32>(4, 0), vec2<i32>(0, -4), vec2<i32>(0, 4), vec2<i32>(-4, -4), vec2<i32>(4, -4), vec2<i32>(-4, 4), vec2<i32>(4, 4));
    for (var i = 0; i < 13; i = i + 1) {
        let p = at + around[i] * scale - vec2<i32>(0, lower_now);
        if (p.x < 0 || p.x >= size.x || p.y < 0 || p.y >= size.y) { continue; }
        // bit 24 is off: marked in the newest field; bit 25, in the middle only: marked around here in the field before it
        let word = pixels[blit.current + u32(p.y) * blit.width + u32(p.x)];
        let wanted = select(0x1000000u, 0x3000000u, i == 0);
        if ((word & wanted) != wanted && !fixed_here) { return true; }
        if ((word & 0x80000000u) == 0u) { return true; }  // changed just now, after standing still for long
    }
    return false;
}

fn find_fields(uv: vec2<f32>) {
    lower_now = i32((blit.blend >> 8u) & 255u);
    lower_last = i32((blit.blend >> 16u) & 255u);
    mixing = (blit.blend & 1u) != 0u;
    if ((blit.blend & 3u) == 3u) { mixing = !moves_at(uv); }
}

struct VertexOut {
    @builtin(position) position: vec4<f32>,
    @location(0) uv: vec2<f32>,
}

@vertex
fn vs(@builtin(vertex_index) i: u32) -> VertexOut {
    let p = vec2<f32>(f32((i << 1u) & 2u), f32(i & 2u));
    var o: VertexOut;
    o.position = vec4<f32>(p * 2.0 - 1.0, 0.0, 1.0);
    o.uv = vec2<f32>(p.x, 1.0 - p.y);
    return o;
}

// ffx_a.h: APrxLoRcpF1, APrxMedRcpF1, APrxLoRsqF1
fn rcp_low(a: f32) -> f32 { return bitcast<f32>(0x7ef07ebbu - bitcast<u32>(a)); }
fn rcp_medium(a: f32) -> f32 {
    let b = bitcast<f32>(0x7ef19fffu - bitcast<u32>(a));
    return b * (-b * a + 2.0);
}
fn rsq_low(a: f32) -> f32 { return bitcast<f32>(0x5f347d74u - (bitcast<u32>(a) >> 1u)); }

fn luma2(c: vec3<f32>) -> f32 { return c.b * 0.5 + (c.r * 0.5 + c.g); }  // brightness times two

fn stored(base: u32, x: i32, y: i32, lower: i32) -> vec3<f32> {
    return unpack4x8unorm(pixels[base + row_at(y, lower) + u32(clamp(x, 0, i32(blit.width) - 1))]).rgb;
}

fn source(x: i32, y: i32) -> vec3<f32> {
    let c = stored(blit.current, x, y, lower_now);
    if (mixing) { return (c + stored(blit.previous, x, y, lower_last)) * 0.5; }
    if ((blit.blend & 3u) == 2u) { return stored(blit.current, x, y - 1, lower_now) * 0.25 + c * 0.5 + stored(blit.current, x, y + 1, lower_now) * 0.25; }
    return c;
}

struct Edge {
    dir: vec2<f32>,
    len: f32,
}

// FsrEasuSetF: the edge around one of the four nearest pixels (c, between a above, b left, d right and e below), with its bilinear weight w
fn edge_of(edge: Edge, w: f32, a: f32, b: f32, c: f32, d: f32, e: f32) -> Edge {
    var o = edge;
    let dir_x = d - b;
    var len_x = clamp(abs(dir_x) * rcp_low(max(abs(d - c), abs(c - b))), 0.0, 1.0);
    len_x = len_x * len_x;
    let dir_y = e - a;
    var len_y = clamp(abs(dir_y) * rcp_low(max(abs(e - c), abs(c - a))), 0.0, 1.0);
    len_y = len_y * len_y;
    o.dir = o.dir + vec2<f32>(dir_x, dir_y) * w;
    o.len = o.len + len_x * w + len_y * w;
    return o;
}

// FsrEasuTapF: one pixel's weight in the turned and stretched window; the colour times it, and the weight itself
fn tap(offset: vec2<f32>, dir: vec2<f32>, len: vec2<f32>, lobe: f32, clip: f32, c: vec3<f32>) -> vec4<f32> {
    let v = vec2<f32>(offset.x * dir.x + offset.y * dir.y, offset.x * -dir.y + offset.y * dir.x) * len;
    let d2 = min(v.x * v.x + v.y * v.y, clip);
    var base = 0.4 * d2 - 1.0;
    var window = lobe * d2 - 1.0;
    base = base * base;
    window = window * window;
    base = 1.5625 * base - 0.5625;
    let w = base * window;
    return vec4<f32>(c * w, w);
}

@fragment
fn easu(in: VertexOut) -> @location(0) vec4<f32> {
    let crop_index = (blit.options >> 8u) & 7u;
    var crop = 0.0;
    if (crop_index == 1u) { crop = 0.03; }
    else if (crop_index == 2u) { crop = 0.05; }
    else if (crop_index == 3u) { crop = 0.07; }
    else if (crop_index == 4u) { crop = 0.10; }
    let uv = in.uv * (1.0 - 2.0 * crop) + vec2<f32>(crop, crop);
    find_fields(uv);
    // The place in the picture comes from the whole number of the window's pixel, as in AMD's text. Taken from uv it is off by up to a ten thousandth of a
    // pixel, and where an edge has almost no direction that is enough to turn it. The viewport of this look has whole numbers, so that floor() finds the pixel.
    let size = vec2<f32>(f32(blit.width), f32(blit.height));
    let shown = vec2<f32>(f32(blit.out_width), f32(blit.out_height));
    let grid = size * (1.0 / shown) * (1.0 - 2.0 * crop);
    let at = floor(in.uv * shown) * grid + (0.5 * grid - 0.5 + size * crop);
    let whole = floor(at);
    let pp = at - whole;
    let x = i32(whole.x);
    let y = i32(whole.y);
    //    b c
    //  e f g h
    //  i j k l
    //    n o
    let b = source(x, y - 1);
    let c = source(x + 1, y - 1);
    let e = source(x - 1, y);
    let f = source(x, y);
    let g = source(x + 1, y);
    let h = source(x + 2, y);
    let i = source(x - 1, y + 1);
    let j = source(x, y + 1);
    let k = source(x + 1, y + 1);
    let l = source(x + 2, y + 1);
    let n = source(x, y + 2);
    let o = source(x + 1, y + 2);
    let fl = luma2(f);
    let gl = luma2(g);
    let jl = luma2(j);
    let kl = luma2(k);
    var edge = Edge(vec2<f32>(0.0), 0.0);
    edge = edge_of(edge, (1.0 - pp.x) * (1.0 - pp.y), luma2(b), luma2(e), fl, gl, jl);
    edge = edge_of(edge, pp.x * (1.0 - pp.y), luma2(c), fl, gl, luma2(h), kl);
    edge = edge_of(edge, (1.0 - pp.x) * pp.y, fl, luma2(i), jl, kl, luma2(n));
    edge = edge_of(edge, pp.x * pp.y, gl, jl, kl, luma2(l), luma2(o));
    var dir = edge.dir;
    let square = dir.x * dir.x + dir.y * dir.y;
    if (square < 1.0 / 32768.0) { dir = vec2<f32>(1.0, dir.y); }
    else { dir = dir * rsq_low(square); }
    var len = edge.len * 0.5;
    len = len * len;
    let stretch = (dir.x * dir.x + dir.y * dir.y) * rcp_low(max(abs(dir.x), abs(dir.y)));
    let len2 = vec2<f32>(1.0 + (stretch - 1.0) * len, 1.0 - 0.5 * len);
    let lobe = 0.5 + ((1.0 / 4.0 - 0.04) - 0.5) * len;
    let clip = rcp_low(lobe);
    var sum = tap(vec2<f32>(0.0, -1.0) - pp, dir, len2, lobe, clip, b);
    sum = sum + tap(vec2<f32>(1.0, -1.0) - pp, dir, len2, lobe, clip, c);
    sum = sum + tap(vec2<f32>(-1.0, 1.0) - pp, dir, len2, lobe, clip, i);
    sum = sum + tap(vec2<f32>(0.0, 1.0) - pp, dir, len2, lobe, clip, j);
    sum = sum + tap(vec2<f32>(0.0, 0.0) - pp, dir, len2, lobe, clip, f);
    sum = sum + tap(vec2<f32>(-1.0, 0.0) - pp, dir, len2, lobe, clip, e);
    sum = sum + tap(vec2<f32>(1.0, 1.0) - pp, dir, len2, lobe, clip, k);
    sum = sum + tap(vec2<f32>(2.0, 1.0) - pp, dir, len2, lobe, clip, l);
    sum = sum + tap(vec2<f32>(2.0, 0.0) - pp, dir, len2, lobe, clip, h);
    sum = sum + tap(vec2<f32>(1.0, 0.0) - pp, dir, len2, lobe, clip, g);
    sum = sum + tap(vec2<f32>(1.0, 2.0) - pp, dir, len2, lobe, clip, o);
    sum = sum + tap(vec2<f32>(0.0, 2.0) - pp, dir, len2, lobe, clip, n);
    // no overshoot: between the darkest and the brightest of the four nearest
    let low = min(min(f, g), min(j, k));
    let high = max(max(f, g), max(j, k));
    return vec4<f32>(min(high, max(low, sum.rgb / sum.w)), 1.0);
}

fn max3(c: vec3<f32>) -> f32 { return max(c.r, max(c.g, c.b)); }

@fragment
fn rcas(in: VertexOut) -> @location(0) vec4<f32> {
    //    b
    //  d e f
    //    h      The enlarged picture lies in its texture where it will lie in the window; a neighbour outside the picture is the pixel itself.
    let at = vec2<i32>(in.position.xy);
    let pixel = 1.0 / vec2<f32>(f32(blit.out_width), f32(blit.out_height));
    let b = textureLoad(enlarged, at - vec2<i32>(0, select(0, 1, in.uv.y > pixel.y)), 0).rgb;
    let d = textureLoad(enlarged, at - vec2<i32>(select(0, 1, in.uv.x > pixel.x), 0), 0).rgb;
    let e = textureLoad(enlarged, at, 0).rgb;
    let f = textureLoad(enlarged, at + vec2<i32>(select(0, 1, in.uv.x < 1.0 - pixel.x), 0), 0).rgb;
    let h = textureLoad(enlarged, at + vec2<i32>(0, select(0, 1, in.uv.y < 1.0 - pixel.y)), 0).rgb;
    let bl = luma2(b);
    let dl = luma2(d);
    let el = luma2(e);
    let fl = luma2(f);
    let hl = luma2(h);
    // a single dot among even neighbours is noise and gets half the sharpening
    let span = max(max(max(bl, dl), max(el, fl)), hl) - min(min(min(bl, dl), min(el, fl)), hl);
    // (without any difference in brightness AMD's text multiplies a rounding error by 3e38, and chance decides; here it is no dot)
    let lone = select(clamp(abs(0.25 * (bl + dl + fl + hl) - el) * rcp_medium(span), 0.0, 1.0), 0.0, span < 0.001);
    let noise = 1.0 - 0.5 * lone;
    let low = min(min(b, d), min(f, h));
    let high = max(max(b, d), max(f, h));
    // as much as the ring leaves room for, without going below 0 or above 1
    // (the two selects stand where AMD's text divides zero by zero, around black and white: that side then sets no limit)
    let hit_low = select(min(low, e) / (4.0 * max(high, vec3<f32>(0.0001))), vec3<f32>(9.0), high == vec3<f32>(0.0));
    let hit_high = select((1.0 - max(high, e)) / (4.0 * min(low, vec3<f32>(0.9999)) - 4.0), vec3<f32>(-9.0), low == vec3<f32>(1.0));
    var sharpness = array<f32, 4>(0.870550563, 0.5, 0.25, 0.0);  // 2^-0.2 (AMD's usual), 2^-1, 2^-2, none
    let amount = sharpness[(blit.options >> 16u) & 3u];
    if (amount == 0.0) { return vec4<f32>(e, 1.0); }  // rcp_medium(1.0) is not quite 1
    let lobe = max(-0.1875, min(max3(max(-hit_low, hit_high)), 0.0)) * amount * noise;
    return vec4<f32>(clamp((lobe * (b + d + h + f) + e) * rcp_medium(4.0 * lobe + 1.0), vec3<f32>(0.0), vec3<f32>(1.0)), 1.0);
}
