// ps2run --check-disc without a game: tests/disc_check.py gives it made-up images and a made-up capability report.
#include "disc_check.hpp"

#include <cstdio>
#include <fstream>
#include <iterator>

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    std::ifstream in(argv[2], std::ios::binary);
    const std::string report((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    if (!ps2::disc::open(argv[1])) return 3;
    const ps2::host::DiscCheck found = ps2::host::check_disc(ps2::host::known_game(report));
    std::printf("%s\t%s\t%s\t%s\n", ps2::host::verdict_name(found.verdict), found.serial.c_str(), found.version.c_str(), found.text.c_str());
    return ps2::host::usable(found.verdict) ? 0 : 1;
}
