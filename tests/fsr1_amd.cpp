// AMD's own FSR 1, compiled for the processor: the reference of tests/fsr1.cpp. The text is tests/fsr1/ffx_fsr1.h (MIT, its licence is in the file and beside
// it); here are only the vector types and the few functions of a shading language that it needs, and the three approximations of ffx_a.h.
#include "fsr1_amd.hpp"

#include <algorithm>
#include <bit>
#include <cmath>

namespace {

using AF1 = float;
using AU1 = std::uint32_t;
using AP1 = bool;
using std::abs;
// as graphics chips do it: a value that is no number loses (AMD's text divides zero by zero around black and white)
AF1 max(AF1 a, AF1 b) { return std::fmax(a, b); }
AF1 min(AF1 a, AF1 b) { return std::fmin(a, b); }

struct AU2 {
    AU1 x = 0, y = 0;
};
struct AF2 {
    AF1 x = 0, y = 0;
    AF2() = default;
    AF2(AF1 a, AF1 b) : x(a), y(b) {}
    explicit AF2(AF1 a) : x(a), y(a) {}
    explicit AF2(AU2 a) : x(static_cast<AF1>(a.x)), y(static_cast<AF1>(a.y)) {}
    AF2 operator+(AF2 o) const { return {x + o.x, y + o.y}; }
    AF2 operator-(AF2 o) const { return {x - o.x, y - o.y}; }
    AF2 operator*(AF2 o) const { return {x * o.x, y * o.y}; }
    AF2 &operator-=(AF2 o) { return *this = *this - o; }
    AF2 &operator*=(AF2 o) { return *this = *this * o; }
};
struct AF3 {
    AF1 r = 0, g = 0, b = 0;
    AF3() = default;
    AF3(AF1 x, AF1 y, AF1 z) : r(x), g(y), b(z) {}
    explicit AF3(AF1 a) : r(a), g(a), b(a) {}
    AF3 operator*(AF3 o) const { return {r * o.r, g * o.g, b * o.b}; }
    AF3 operator*(AF1 o) const { return {r * o, g * o, b * o}; }
    AF3 &operator+=(AF3 o) { return r += o.r, g += o.g, b += o.b, *this; }
};
struct AF4 {
    AF1 x, y, z, w;
    AF3 rgb;
    AF4(AF1 x1, AF1 y1, AF1 z1, AF1 w1) : x(x1), y(y1), z(z1), w(w1), rgb(x1, y1, z1) {}
    explicit AF4(AF1 v) : AF4(v, v, v, v) {}
    AF4 operator+(AF4 o) const { return {x + o.x, y + o.y, z + o.z, w + o.w}; }
    AF4 operator*(AF4 o) const { return {x * o.x, y * o.y, z * o.z, w * o.w}; }
};
struct AU4 {
    AU2 xy, zw;
    AU1 x = 0;  // the same as xy.x: AMD's constants write [0], the two filters read x or xy
    struct Any {
        AU4 &c;
        int i;
        AU1 operator=(AU1 v) {
            (i == 0 ? c.xy.x : i == 1 ? c.xy.y : i == 2 ? c.zw.x : c.zw.y) = v;
            c.x = c.xy.x;
            return v;
        }
    };
    Any operator[](int i) { return {*this, i}; }
};
struct ASU2 {
    int x, y;
    ASU2(int a, int b) : x(a), y(b) {}
    explicit ASU2(AU2 a) : x(static_cast<int>(a.x)), y(static_cast<int>(a.y)) {}
    ASU2 operator+(ASU2 o) const { return {x + o.x, y + o.y}; }
};

AF2 floor(AF2 a) { return {std::floor(a.x), std::floor(a.y)}; }
AF3 min(AF3 a, AF3 b) { return {min(a.r, b.r), min(a.g, b.g), min(a.b, b.b)}; }
AF3 max(AF3 a, AF3 b) { return {max(a.r, b.r), max(a.g, b.g), max(a.b, b.b)}; }

#define A_GPU 1
#define A_STATIC static
#define FSR_EASU_F 1
#define FSR_RCAS_F 1
#define FSR_RCAS_DENOISE 1
#define outAU4 AU4 &
#define varAF2(name) AF2 name
#define initAF2(a, b) AF2(a, b)
#define AF1_(a) static_cast<AF1>(a)
#define AF2_(a) AF2(static_cast<AF1>(a))
#define AF3_(a) AF3(static_cast<AF1>(a))
#define AF4_(a) AF4(static_cast<AF1>(a))
#define AU1_(a) static_cast<AU1>(a)

AF1 AF1_AU1(AU1 a) { return std::bit_cast<AF1>(a); }
AU1 AU1_AF1(AF1 a) { return std::bit_cast<AU1>(a); }
AF2 AF2_AU2(AU2 a) { return {AF1_AU1(a.x), AF1_AU1(a.y)}; }
AU1 AU1_AH2_AF2(AF2) { return 0; }  // only the half precision form reads it
AF1 ARcpF1(AF1 a) { return 1.0f / a; }
AF1 ASatF1(AF1 a) { return min(1.0f, max(0.0f, a)); }
AF1 AExp2F1(AF1 a) { return std::exp2(a); }
AF1 AMin3F1(AF1 a, AF1 b, AF1 c) { return min(a, min(b, c)); }
AF1 AMax3F1(AF1 a, AF1 b, AF1 c) { return max(a, max(b, c)); }
AF3 AMin3F3(AF3 a, AF3 b, AF3 c) { return min(a, min(b, c)); }
AF3 AMax3F3(AF3 a, AF3 b, AF3 c) { return max(a, max(b, c)); }
AF1 APrxLoRcpF1(AF1 a) { return AF1_AU1(AU1_(0x7ef07ebb) - AU1_AF1(a)); }
AF1 APrxMedRcpF1(AF1 a) { const AF1 b = AF1_AU1(AU1_(0x7ef19fff) - AU1_AF1(a)); return b * (-b * a + AF1_(2.0)); }
AF1 APrxLoRsqF1(AF1 a) { return AF1_AU1(AU1_(0x5f347d74) - (AU1_AF1(a) >> AU1_(1))); }

#include "ffx_fsr1_cpp.h"

// the callbacks: a picture of 8 bits a colour; beyond the border stands the border
const std::uint32_t *g_pixels = nullptr;
int g_width = 0, g_height = 0;

AF1 colour(int x, int y, int shift) {
    const std::uint32_t p = g_pixels[std::clamp(y, 0, g_height - 1) * g_width + std::clamp(x, 0, g_width - 1)];
    return static_cast<AF1>(p >> shift & 255u) / 255.0f;
}

// textureGather: the four pixels around p, which lies on a corner between them, in the order of the graphics interfaces
AF4 gather(AF2 p, int shift) {
    const int x = static_cast<int>(std::lround(p.x * static_cast<AF1>(g_width))) - 1, y = static_cast<int>(std::lround(p.y * static_cast<AF1>(g_height))) - 1;
    return {colour(x, y + 1, shift), colour(x + 1, y + 1, shift), colour(x + 1, y, shift), colour(x, y, shift)};
}
AF4 FsrEasuRF(AF2 p) { return gather(p, 0); }
AF4 FsrEasuGF(AF2 p) { return gather(p, 8); }
AF4 FsrEasuBF(AF2 p) { return gather(p, 16); }
AF4 FsrRcasLoadF(ASU2 p) { return {colour(p.x, p.y, 0), colour(p.x, p.y, 8), colour(p.x, p.y, 16), 1.0f}; }
void FsrRcasInputF(AF1 &, AF1 &, AF1 &) {}

std::uint32_t packed(AF1 r, AF1 g, AF1 b) {
    const auto eight = [](AF1 v) { return static_cast<std::uint32_t>(std::floor(ASatF1(v) * 255.0f + 0.5f)); };
    return eight(r) | eight(g) << 8 | eight(b) << 16 | 0xFF000000u;
}

}  // namespace

void amd_easu(const std::vector<std::uint32_t> &picture, int width, int height, int out_width, int out_height, std::vector<std::uint32_t> &out) {
    g_pixels = picture.data(), g_width = width, g_height = height;
    AU4 con0, con1, con2, con3;
    const auto w = static_cast<AF1>(width), h = static_cast<AF1>(height);
    FsrEasuCon(con0, con1, con2, con3, w, h, w, h, static_cast<AF1>(out_width), static_cast<AF1>(out_height));
    out.clear();
    for (int y = 0; y < out_height; ++y)
        for (int x = 0; x < out_width; ++x) {
            AF3 pix;
            FsrEasuF(pix, AU2{static_cast<AU1>(x), static_cast<AU1>(y)}, con0, con1, con2, con3);
            out.push_back(packed(pix.r, pix.g, pix.b));
        }
}

void amd_rcas(const std::vector<std::uint32_t> &picture, int width, int height, float stops, std::vector<std::uint32_t> &out) {
    g_pixels = picture.data(), g_width = width, g_height = height;
    AU4 con;
    FsrRcasCon(con, stops);
    out.clear();
    for (int y = 0; y < height; ++y)
        for (int x = 0; x < width; ++x) {
            AF1 r = 0, g = 0, b = 0;
            FsrRcasF(r, g, b, AU2{static_cast<AU1>(x), static_cast<AU1>(y)}, con);
            out.push_back(packed(r, g, b));
        }
}
