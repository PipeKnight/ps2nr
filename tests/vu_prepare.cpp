// Vector programs prepared before the game starts them, for two made-up editions of one game (PS2_VU_PREPARE). No game data.
//
// A setup that prepared only one edition's programs left the others to be compiled while the player drove, and the picture stuttered. Here the two
// editions hold different programs at different addresses. With only the first one prepared, the second one's program has to be noticed
// (PS2_VU_STRICT=1, code 6). With its own programs prepared, nothing may be left over.
//   ps2vupreparetest <empty folder>
#include "ps2/os.hpp"
#include "ps2/vu_find.hpp"
#include "ps2/vu_live.hpp"
#include "hw.hpp"
#include "vu_micro.hpp"

#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

using namespace ps2;

namespace {
int failed = 0;
void check(bool ok, const char *what) {
    failed += !ok;
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
}

using Bytes = std::vector<std::uint8_t>;
void put(Bytes &out, std::uint32_t w) {
    for (int i = 0; i < 4; ++i) out.push_back(static_cast<std::uint8_t>(w >> 8 * i));
}

// One program for each number, one behind the other: vi6 = number, then the end. XTOP exists on vector unit 1 only; without it the code can be for either unit.
Bytes code_of(const std::vector<std::uint32_t> &numbers, bool either = false) {
    Bytes code;
    for (const std::uint32_t n : numbers) {
        put(code, either ? 0x8000033Cu : 0x800106BCu), put(code, 0x000002FFu);
        put(code, 0x10060000u | n), put(code, 0x000002FFu);  // IADDIU vi6, vi0, n
        put(code, 0x8000033Cu), put(code, 0x400002FFu);      // the end
        put(code, 0x8000033Cu), put(code, 0x000002FFu);      // the pair that still runs
    }
    return code;
}

// A boot program: other data, data that only looks like an upload, and the code in two uploads that follow each other.
Bytes boot_program(const Bytes &code, std::uint32_t to) {
    Bytes p(260, 0x55);
    put(p, 0x4A040000u);
    for (std::uint32_t i = 0; i < 8; ++i) put(p, 0x12345678u + i * 0x01010101u);
    while (p.size() % 8 != 4) put(p, 0);
    const std::size_t half = code.size() / 16 * 8;
    for (const std::size_t at : {std::size_t{0}, half}) {
        const std::size_t size = at ? code.size() - half : half;
        put(p, 0x4A000000u | static_cast<std::uint32_t>(size / 8) << 16 | static_cast<std::uint32_t>((to + at) / 8));
        p.insert(p.end(), code.begin() + static_cast<std::ptrdiff_t>(at), code.begin() + static_cast<std::ptrdiff_t>(at + size));
        put(p, 0);
    }
    p.insert(p.end(), 64, 0x33);
    return p;
}

std::uint32_t play(const Bytes &code, std::uint32_t to, std::uint32_t entry) {
    std::memset(g_vu1_code, 0, sizeof g_vu1_code);
    std::memcpy(g_vu1_code + to, code.data(), code.size());
    vu::code_changed(1);
    Vu0Regs &r = vu::regs(1);
    std::memset(&r, 0, sizeof r);
    r.vf[0].w[3] = 0x3F800000u;
    vu::run(1, entry);
    return r.vi[6];
}

std::string text_of(const std::filesystem::path &path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}
}  // namespace

int main(int argc, char **argv) {
    const std::filesystem::path folder = argc > 1 ? argv[1] : ".", log = folder / "stderr.txt";
    os::set_env("PS2_VU_LIVE_DELAY_MS", "0");
    os::set_env("PS2_VU_STRICT", "1");
    if (!std::freopen(log.string().c_str(), "w", stderr)) return 2;
    std::setvbuf(stderr, nullptr, _IONBF, 0);

    constexpr std::uint32_t kFirst = 0, kSecond = 0x100, kStep = 32;
    const Bytes first = code_of({11, 12}), second = code_of({21, 22, 23}), third = code_of({31});
    const Bytes first_boot = boot_program(first, kFirst), second_boot = boot_program(second, kSecond);

    const auto found = vu::find::modules(second_boot);
    check(found.size() == 1 && found[0].start == kSecond && found[0].code == second, "the code is found whole, and data that looks like an upload is left out");
    check(found.size() == 1 && vu::find::starts(found[0]) == std::vector<std::uint32_t>({kSecond, kSecond + kStep, kSecond + 2 * kStep}), "and the places where its programs start");
    bool cut = true;  // a boot program that ends anywhere, for the address checks of a sanitized build
    for (std::size_t n = 0; n <= second_boot.size(); ++n) {
        const Bytes part(second_boot.begin(), second_boot.begin() + static_cast<std::ptrdiff_t>(n));
        for (const auto &m : vu::find::modules(part)) cut = cut && m.start + m.code.size() <= vu::find::kMemory;
    }
    check(cut, "a boot program that is cut off is read to its end and no further");

    vu::live::start((folder / "cache").string());
    if (!vu::live::active()) {
        std::printf("FAIL no compiler: %s\n", text_of(log).c_str());
        return 1;
    }
    check(vu::prepare_programs("boot", first_boot, "FIRST") == 2 && vu::live::drain(), "the first edition's two programs are compiled");
    check(play(first, kFirst, 0) == 11 && play(first, kFirst, kStep) == 12 && vu::unprepared(1) == 0, "it plays them and nothing is left over");
    check(vu::report_unprepared(0) == 0 && vu::report_unprepared(3) == 3, "the strict run passes, and another result stays");

    check(play(second, kSecond, kSecond) == 21 && vu::unprepared(1) == 1, "the second edition starts a program that nobody prepared");
    check(play(second, kSecond, kSecond) == 21 && vu::unprepared(1) == 1, "which is counted once");
    check(vu::report_unprepared(0) == 6 && text_of(log).find("1 of the 3 vector programs") != std::string::npos, "the strict run fails and says how many");

    check(vu::prepare_programs("boot", second_boot, "SECOND") == 3 && vu::live::drain(), "the second edition's programs are compiled");
    check(play(second, kSecond, kSecond + kStep) == 22 && play(second, kSecond, kSecond + 2 * kStep) == 23 && vu::unprepared(1) == 1, "now nothing more is left over");

    check(vu::prepare_programs("boot", Bytes(5000, 0x55), "PACKED") == 0 && text_of(log).find("PACKED holds no vector programs") != std::string::npos,
          "a boot program without vector code is named");

    const std::filesystem::path recorded = folder / "recorded";
    std::filesystem::create_directories(recorded);
    Bytes memory(vu::find::kMemory);
    std::copy(third.begin(), third.end(), memory.begin() + 0x200);
    std::ofstream(recorded / "0_0200.bin", std::ios::binary).write(reinterpret_cast<const char *>(memory.data()), static_cast<std::streamsize>(memory.size()));
    std::ofstream(recorded / "1_0200.bin", std::ios::binary).write("short", 5);
    std::ofstream(recorded / "notes.txt") << "not a program";
    check(vu::prepare_programs(recorded.string(), {}, "") == 1 && vu::live::drain(), "a folder of recorded programs works as well");
    check(play(third, 0x200, 0x200) == 31 && vu::unprepared(1) == 1, "and its program is there when it starts");

    // Vector unit 0 has code of its own. What can be for it is prepared for both units, and the count knows both.
    const Bytes either = code_of({41, 42}, true);
    const auto play0 = [&](const Bytes &code, std::uint32_t entry) {
        std::memset(g_vu0_code, 0, sizeof g_vu0_code);
        std::copy(code.begin(), code.end(), g_vu0_code);
        vu::code_changed(0);
        vu::regs(0).vf[0].w[3] = 0x3F800000u;
        vu::run(0, entry);
        return vu::regs(0).vi[6];
    };
    const auto both = vu::find::modules(boot_program(either, 0)), high = vu::find::modules(boot_program(either, 0xFE0));
    check(both.size() == 1 && vu::find::fits_unit0(both[0]) && high.size() == 1 && !vu::find::fits_unit0(high[0]) && !vu::find::fits_unit0(found[0]), "small code without an instruction of unit 1 can be for unit 0");
    check(vu::prepare_programs("boot", boot_program(either, 0), "EITHER") == 4 && vu::live::drain(), "its two programs are compiled for both units");
    check(play0(either, 0) == 41 && play0(either, kStep) == 42 && vu::unprepared(0) == 0, "unit 0 plays them and nothing is left over");
    check(play(either, 0, 0) == 41 && play(either, 0, kStep) == 42 && vu::unprepared(1) == 1, "and so does unit 1");
    check(play0(code_of({31}, true), 0) == 31 && vu::unprepared(0) == 1 && vu::unprepared(1) == 1, "a program of the other vector unit is counted too");

    if (failed) std::printf("%s", text_of(log).c_str());
    std::printf("vu prepare: %d failed\n", failed);
    std::fflush(stdout);
    std::_Exit(failed ? 1 : 0);
}
