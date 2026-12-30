// No game data: a vector program the build does not know is compiled in the background (runtime/src/vu_live.cpp), and drain() returns only when
// the worker has written its last line about it. The program may end as soon as drain() returns; before, the line could be lost or cut.
//
// The test holds the lock of stderr from before the build until half a second after the library is loaded. A worker that reports the end first
// and writes afterwards lets drain() return while its line still waits for that lock.
//   ps2vulivetest <empty folder for the libraries>
#include "ps2/os.hpp"
#include "ps2/vu_live.hpp"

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
}  // namespace

int main(int argc, char **argv) {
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
