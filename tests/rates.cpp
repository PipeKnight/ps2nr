// --rates (runtime/src/system.cpp): the file, the two rates, and the words that are written for them. No game needed.
#include "ps2/system.hpp"

#include <cstdio>
#include <filesystem>
#include <fstream>

namespace {
int failed = 0;
void check(bool ok, const char *what) {
    if (!ok) ++failed, std::printf("FAIL: %s\n", what);
}
}  // namespace

int main() {
    using ps2::g_options;
    const auto near = [](double a, double b) { return a > b * 0.999 && a < b * 1.001; };
    const auto path = std::filesystem::temp_directory_path() / "ps2nr-rates-test.txt";
    const auto file = [&](const char *text) {
        std::ofstream(path, std::ios::binary) << text;
        return ps2::load_rates(path.string());
    };
    g_options.pal = true;
    ps2::choose_rate(true);
    check(!ps2::has_rates() && !g_options.sixty && near(ps2::pictures_a_second(), 50), "without a file nothing changes");
    check(!ps2::load_rates((path.string() + ".gone")) && !file("") && !file("the clocks\n"), "a file without a line is refused");
    check(file("FFF00 3CA3D70A 3C888889\n0010A000 32 3C\n") && ps2::has_rates(), "two words");
    const auto lines = ps2::hblank_cycles();
    ps2::choose_rate(false);
    check(near(ps2::pictures_a_second(), 50) && ps2::hblank_cycles() == lines && g_options.patches.size() == 2 && g_options.patches[0].value == 0x3CA3D70Au && g_options.patches[1].value == 0x32u, "50: the values for 50");
    ps2::choose_rate(true);
    check(near(ps2::pictures_a_second(), 59.94) && g_options.patches.size() == 2, "60: chosen again, the words are not listed twice");
    check(g_options.patches[0].place == 2 && g_options.patches[0].bytes == 4 && g_options.patches[0].address == 0xFFF00u && g_options.patches[0].value == 0x3C888889u && g_options.patches[1].value == 0x3Cu, "60: the values for 60");
    check(g_options.pal && near(static_cast<double>(ps2::hblank_cycles()), 4920115.2 * 2 / 525), "the video mode stays, its lines come faster");
    g_options.pal = false;
    check(near(ps2::pictures_a_second(), 59.94), "a 60 Hz mode is 59.94 whatever was chosen");
    std::filesystem::remove(path);
    std::printf("rates: %d failed\n", failed);
    return failed != 0;
}
