// What a window shows of an interlaced picture (PS2_OFFSCREEN_WINDOW, no game data): made-up fields are drawn by the graphics card and presented, and each
// picture must be what the rule of gs/field_motion.hpp makes of the same fields on the processor. The rule stands three times, there, in gs.wgsl and in
// blit.wgsl; this compares them. PS2_FIELD_MOTION from outside: without it two fields are averaged everywhere, and so they are when the card has room for
// two only (PS2_TEST_REJECT_FOUR=1). PS2_FIELD_LINES=1: the odd field lies half a line lower. With both settings the card looks for what moved in the field
// before half a line away from where the processor does, so a few pixels may differ then. PS2_SCALE as in a game.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "gs/field_motion.hpp"
#include "gs/gpu/gpu.hpp"
#include "gs/gs.hpp"
#include "ps2/os.hpp"
#include "ps2/system.hpp"
#include "ps2/video.hpp"

using namespace ps2;

namespace {

int g_failed = 0;
constexpr int kWidth = 640, kHeight = 480, kFields = 130, kCompared = 74;  // the counts of the rule need 62 fields and a few more where one is missing

void check(bool good, const std::string &what) {
    if (!good) ++g_failed;
    std::printf("  [%s] %s\n", good ? "ok" : "FAIL", what.c_str());
}

void box(int x0, int y0, int x1, int y1, std::uint32_t rgb) {
    gs::write(0x01, (rgb & 0xFFFFFFu) | 0x80ull << 24);
    gs::write(0x05, static_cast<std::uint64_t>(x0 * 16) | static_cast<std::uint64_t>(y0 * 16) << 16);
    gs::write(0x05, static_cast<std::uint64_t>(x1 * 16) | static_cast<std::uint64_t>(y1 * 16) << 16);
}

// A field of 240 lines. Lettering has its odd lines in one kind of field and its even ones in the other; behind it a picture moves, and a counter runs.
void field(int n, bool odd) {
    gs::write(0x1A, 1), gs::write(0x18, 0), gs::write(0x40, 0 | 639ull << 16 | 0ull << 32 | 511ull << 48);
    gs::write(0x47, 1ull << 16 | 1ull << 17), gs::write(0x4E, 0x1ull << 32 | 0x30ull << 24), gs::write(0x46, 1), gs::write(0x45, 0);
    gs::write(0x4C, 10ull << 16), gs::write(0x00, 6);
    box(0, 0, kWidth, kHeight / 2, 0x403020);
    for (int i = 0; i < 20; ++i) box(i * 32, 20, i * 32 + 16, 60, 0x804020 + i * 0x0A0408);            // stands still
    if (n >= 40)
        for (int i = 0; i < 6; ++i) box((n * 6 + i * 110) % 640, 70, (n * 6 + i * 110) % 640 + 40, 150, 0x20C060 + i * 0x200000);  // passes
    for (int i = 0; i < 24; ++i)
        for (int y = 0; y < 8; ++y)
            if ((i * 5 + y * 3 + (odd ? 1 : 0)) % 4 < 2) box(60 + i * 20, 90 + y, 72 + i * 20, 91 + y, 0xF0F0F0);  // lettering over it
    const int digit = n / 2 % 10;
    for (int y = 0; y < 8; ++y)
        if ((digit * 7 + y * 5 + (odd ? 1 : 0)) % 3) box(300, 180 + y, 300 + 4 + (digit * 3 + y) % 9, 181 + y, 0xFFFF40);  // a counter
    if (n >= 90) box(500, 170, 560, 200, 0x2040F0);                                                       // arrives and stays
}

std::vector<std::uint32_t> shown(const std::string &folder, int n, int &width, int &height) {
    char name[64];
    std::snprintf(name, sizeof name, "/picture_%06d.ppm", n);
    std::ifstream in(folder + name, std::ios::binary);
    std::string kind;
    int most = 0;
    in >> kind >> width >> height >> most;
    in.get();
    if (!in || kind != "P6" || width < 1 || height < 1 || width > 8192 || height > 8192) return {};
    std::vector<char> bytes(static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 3);
    in.read(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    std::vector<std::uint32_t> out;
    for (std::size_t i = 0; in && i < bytes.size(); i += 3)
        out.push_back(static_cast<std::uint8_t>(bytes[i]) | static_cast<std::uint32_t>(static_cast<std::uint8_t>(bytes[i + 1])) << 8 | static_cast<std::uint32_t>(static_cast<std::uint8_t>(bytes[i + 2])) << 16 | 0xFF000000u);
    return out;
}

int distance(std::uint32_t a, std::uint32_t b) {
    int most = 0;
    for (int ch = 0; ch < 24; ch += 8) most = std::max(most, std::abs(static_cast<int>(a >> ch & 255u) - static_cast<int>(b >> ch & 255u)));
    return most;
}

}  // namespace

int main() {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    const std::string folder = "field-window-pictures";
    std::error_code ec;
    std::filesystem::remove_all(folder, ec);
    os::set_env("PS2_GS", "gpu"), os::set_env("PS2_PRESENT_SKIP", "0"), os::set_env("PS2_WINDOW_PICTURES", folder);
    gs::init();
    if (gs::gpu::mode() != gs::gpu::Mode::primary) return std::printf("no graphics card\n"), 2;
    const int scale = static_cast<int>(gs::gpu::scale());
    if (!gs::attach_window(static_cast<int>(gs::gpu::SurfaceTarget::Offscreen), nullptr, 0, nullptr, nullptr, static_cast<std::uint32_t>(kWidth * scale), static_cast<std::uint32_t>(kHeight * scale)))
        return std::printf("FAIL no window off the screen\n"), 1;
    const bool motion = gs::field_motion() && os::env("PS2_TEST_REJECT_FOUR") != "1";
    std::printf("field window test: %dx, %s\n", scale, !motion ? "two fields averaged everywhere" : gs::field_motion_both() ? "PS2_FIELD_MOTION=2" : "PS2_FIELD_MOTION=1");
    gs::write_privileged(0x12000000, 0xFF22), gs::write_privileged(0x12000020, 3);
    gs::write_privileged(0x12000090, 10ull << 9);
    gs::write_privileged(0x120000A0, 0x27C | 0x32ull << 12 | 3ull << 23 | (640ull * 4 - 1) << 32 | static_cast<std::uint64_t>(kHeight - 1) << 44);

    gs::FieldMixer mixer;
    std::vector<std::vector<std::uint32_t>> expected;
    std::vector<std::uint32_t> before;
    std::size_t moving = 0;  // pixels that the rule takes from one field
    set_video_options(0);  // Crisp: in a window of the picture's size every pixel is the picture's own
    for (int n = 0; n < kFields; ++n) {
        gs::vblank(true);
        if (n % 17 == 16) continue;  // a field that is missing
        const bool odd = gs::interlaced_odd_field();
        field(n, odd);
        gs::flush_and_wait();
        std::vector<std::uint32_t> picture;
        std::uint32_t w = 0, h = 0;
        if (!gs::display(picture, w, h) || w != static_cast<std::uint32_t>(kWidth * scale) || h != static_cast<std::uint32_t>(kHeight * scale)) return std::printf("FAIL the field is %ux%u\n", w, h), 1;
        if (!gs::present()) return std::printf("FAIL no picture presented\n"), 1;
        if (const std::size_t down = static_cast<std::size_t>(w) * static_cast<std::size_t>(scale); odd && gs::field_lines()) std::memmove(picture.data() + down, picture.data(), (picture.size() - down) * 4);
        std::vector<std::uint32_t> average = picture;
        if (before.size() == picture.size())
            for (std::size_t i = 0; i < picture.size(); ++i) average[i] = (picture[i] & before[i]) + (((picture[i] ^ before[i]) & 0xFEFEFEFEu) >> 1);
        before = picture;
        if (motion) mixer.mix(picture, w, static_cast<std::size_t>(scale), odd);
        else picture = average;
        for (std::size_t i = 0; n >= kCompared && i < picture.size(); ++i) moving += distance(picture[i], average[i]) > 1;
        expected.push_back(n >= kCompared ? std::move(picture) : std::vector<std::uint32_t>{});
    }
    gs::gpu::wait_idle();
    int compared = 0, wrong = 0, worst = 0;
    std::size_t pixels = 0;
    for (int i = 0; i < static_cast<int>(expected.size()); ++i) {
        if (expected[static_cast<std::size_t>(i)].empty()) continue;
        int w = 0, h = 0;
        const std::vector<std::uint32_t> got = shown(folder, i, w, h);
        const auto &want = expected[static_cast<std::size_t>(i)];
        ++compared;
        if (got.size() != want.size()) {
            ++wrong;
            std::printf("  picture %d is %dx%d\n", i, w, h);
            continue;
        }
        std::size_t off = 0, first = 0;
        for (std::size_t p = 0; p < want.size(); ++p)
            if (const int d = distance(got[p], want[p]); d > 1) {
                if (!off++) first = p;
                worst = std::max(worst, d);
            }
        pixels += off;
        if (off && wrong++ < 5)
            std::printf("  picture %d: %zu pixels, the first at line %zu, column %zu: %06x instead of %06x\n", i, off, first / static_cast<std::size_t>(w), first % static_cast<std::size_t>(w), got[first] & 0xFFFFFFu, want[first] & 0xFFFFFFu);
    }
    const bool near = motion && gs::field_lines();  // see above
    check(compared >= 40 && (near ? pixels <= static_cast<std::size_t>(compared) * static_cast<std::size_t>(kWidth * scale) * static_cast<std::size_t>(kHeight * scale) / 200 : !wrong), std::to_string(compared) + " pictures of the window are what the rule makes of the fields; " + std::to_string(wrong) + " are not, " + std::to_string(pixels) + " pixels, by " + std::to_string(worst) + " at most");
    check(motion == (moving > 10000), "the pictures have something to tell: " + std::to_string(moving) + " pixels come from one field alone");
    std::filesystem::remove_all(folder, ec);
    std::printf("field window test: %d failed\n", g_failed);
    return g_failed != 0;
}
