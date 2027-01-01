// No game data: a vector program the build does not know is compiled in the background (runtime/src/vu_live.cpp), and drain() returns only when
// the worker has written its last line about it. The program may end as soon as drain() returns; before, the line could be lost or cut.
//
// The test holds the lock of stderr from before the build until half a second after the library is loaded. A worker that reports the end first
// and writes afterwards lets drain() return while its line still waits for that lock.
//   ps2vulivetest <empty folder for the libraries>
// tests/slow_compiler.py starts it with "slow", and as its own compiler.
#include "ps2/os.hpp"
#include "ps2/vu_live.hpp"
#include "live_build.hpp"

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <thread>
#include <vector>

namespace {
namespace live = ps2::vu::live;
using Clock = std::chrono::steady_clock;

#ifdef _WIN32
void hold(std::FILE *f) { _lock_file(f); }
void release(std::FILE *f) { _unlock_file(f); }
#else
void hold(std::FILE *f) { flockfile(f); }
void release(std::FILE *f) { funlockfile(f); }
#endif

int failed = 0;
void check(bool ok, const char *what) {
    failed += !ok;
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
}

// What is in the file by now, with every line end as \n: Windows writes \r\n through stderr.
std::string text_of(const std::filesystem::path &path) {
    std::ifstream in(path, std::ios::binary);
    std::string text{std::istreambuf_iterator<char>(in), {}};
    std::erase(text, '\r');
    return text;
}

// This program in the place of the compiler: it takes PS2_TEST_STAND_IN seconds for a file, and refuses to link.
int stand_in(int argc, char **argv, double seconds) {
    for (int i = 1; i < argc; ++i)
        if (std::string(argv[i]) == "-shared") return 3;
    std::this_thread::sleep_for(std::chrono::duration<double>(seconds));
    for (int i = 1; i + 1 < argc; ++i)
        if (std::string(argv[i]) == "-o") std::ofstream(argv[i + 1]) << "nothing";
    return 0;
}

// Sixty-four programs in one batch of eight files, one file at a time (tests/slow_compiler.py sets that): how long drain() waits for them.
int slow(const std::filesystem::path &folder) {
    live::start((folder / "cache").string());
    if (!live::active()) return 2;
    for (std::uint32_t n = 1; n <= 64; ++n) {
        std::vector<std::uint8_t> code(16384);
        for (std::size_t at = 0; at < code.size(); at += 8) {
            const std::uint32_t pair[2] = {at == 0 ? 0x10060000u | n : 0x8000033Cu, 0x000002FFu | (at == 0 ? 1u << 30 : 0u)};  // vi6 = n, the end
            std::copy_n(reinterpret_cast<const std::uint8_t *>(pair), 8, code.data() + at);
        }
        live::unknown(ps2::vu::program_key_moved(code.data(), ps2::vu::reachable(code.data(), 16383u, 0), 0, 16383u), 0, code.data());
    }
    const auto began = Clock::now();
    live::drain();
    std::printf("waited %.1f s\n", std::chrono::duration<double>(Clock::now() - began).count());
    std::fflush(stdout);
    std::_Exit(0);
}

// How long something may take and how long it may stand still, without waiting for it.
void patience() {
    ps2::live::Patience slow_one(600, 0);
    bool ended = false;
    for (unsigned second = 1; second <= 8 * 3600; ++second) ended |= slow_one.over(second / 599);
    check(!ended, "eight hours with a step every 599 seconds are not too long");
    unsigned more = 1;
    while (!slow_one.over(8 * 3600 / 599)) ++more;
    check(more <= 600 && more > 500, "then it stands still, and 600 seconds after its last step it is given up");
    ps2::live::Patience still(600, 7);
    unsigned waited = 1;
    while (!still.over(7)) ++waited;
    check(waited == 600, "without any step it is given up after 600 seconds");
}
}  // namespace

int main(int argc, char **argv) {
    if (argc == 3 && std::string(argv[1]) == "slow") return slow(argv[2]);
    if (const std::string seconds = ps2::os::env("PS2_TEST_STAND_IN"); !seconds.empty()) return stand_in(argc, argv, std::atof(seconds.c_str()));
    patience();
    const std::filesystem::path folder = argc > 1 ? argv[1] : ".", log = folder / "stderr.txt";
    ps2::os::set_env("PS2_VU_LIVE_DELAY_MS", "0");
    ps2::os::set_env("PS2_VU_LIVE_STARVE_S", "0");  // no line about a slow compiler: it would wait for the held stderr before the library is there
    if (!std::freopen(log.string().c_str(), "w", stderr)) return 2;
    std::setvbuf(stderr, nullptr, _IONBF, 0);
    live::start((folder / "cache").string());
    if (!live::active()) {
        std::printf("FAIL no compiler: %s\n", text_of(log).c_str());
        return 1;
    }

    // The control: a held stderr makes another thread's line wait. Without that the check below would find nothing.
    hold(stderr);
    std::thread writer([] { std::fprintf(stderr, "control line\n"); });
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    const bool early = text_of(log).find("control line\n") != std::string::npos;
    release(stderr);
    writer.join();
    check(!early && text_of(log).ends_with("control line\n"), "a held stderr makes a writer wait");

    std::vector<std::uint8_t> code(16384);
    for (std::size_t at = 0; at < code.size(); at += 8) {
        const std::uint32_t pair[2] = {0x8000033Cu, 0x000002FFu | (at == 0 ? 1u << 30 : 0u)};  // no operation; the first one ends the program
        std::copy_n(reinterpret_cast<const std::uint8_t *>(pair), 8, code.data() + at);
    }
    std::atomic<bool> held{false}, loaded{false};
    std::thread holder([&] {
        hold(stderr);
        held = true;
        for (const auto end = Clock::now() + std::chrono::seconds(120); !live::ready() && Clock::now() < end;) std::this_thread::sleep_for(std::chrono::milliseconds(1));
        loaded = live::ready();
        std::this_thread::sleep_for(std::chrono::milliseconds(500));
        release(stderr);
    });
    while (!held) std::this_thread::yield();
    // the key as the vector unit works it out from the code; the generator does the same again
    const std::uint64_t key = ps2::vu::program_key_moved(code.data(), ps2::vu::reachable(code.data(), 16383u, 0), 0, 16383u);
    live::unknown(key, 0, code.data());
    const bool drained = live::drain();
    const std::string said = text_of(log);  // at once: this is what is left if the program ends here
    holder.join();
    check(drained, "the program was compiled");
    check(loaded, "the library was loaded while stderr was held");
    check(said.find("1 new vector programs compiled") != std::string::npos && said.ends_with("switched in\n"), "its line was complete when drain() returned");
    const std::vector<ps2::vu::Program> programs = live::take();
    check(programs.size() == 1 && programs[0].key == key && programs[0].function, "the vector unit gets it");
    check(!live::ready() && live::take().empty(), "once");
    live::unknown(key, 0, code.data());
    check(live::drain() && live::take().empty(), "a known program is not compiled again");
    if (failed) std::printf("%s", text_of(log).c_str());
    std::printf("vu live drain: %d failed\n", failed);
    std::fflush(stdout);
    std::_Exit(failed ? 1 : 0);
}
