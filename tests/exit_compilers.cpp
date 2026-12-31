// A window run ends the program with _Exit, which runs no exit handlers (host/window.cpp). The compilers of the live translation must be
// gone then too: host/main.cpp calls ps2::live::stop_all() first. On Linux and macOS they used to go on after the game was closed; on
// Windows they belong to a job that ends with the program, so there is nothing to check.
//   clang++ -std=c++20 -Iruntime/include -Iruntime/src tests/exit_compilers.cpp runtime/src/live_build.cpp -o exit_compilers && ./exit_compilers
// The program is its own compiler: it is started with "-c" and only sleeps. No game, no disc and no real compiler needed.
#include "live_build.hpp"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <string>
#include <thread>
#include <vector>

#ifdef _WIN32
int main() {
    std::printf("exit compilers test: nothing to check on Windows\n");
    return 0;
}
#else
#include <csignal>
#include <unistd.h>

namespace fs = std::filesystem;
using namespace std::chrono_literals;

static constexpr int kFiles = 3;

static fs::path source(const fs::path &dir, int n) { return dir / ("part" + std::to_string(n) + ".cpp"); }

static bool runs(pid_t pid) {
    if (kill(pid, 0) != 0) return false;
    std::ifstream stat("/proc/" + std::to_string(pid) + "/stat");  // Linux: one that ended and was not collected yet does not run
    std::string text;
    if (stat && std::getline(stat, text))
        if (const std::size_t at = text.rfind(") "); at != std::string::npos && text[at + 2] == 'Z') return false;
    return true;
}

static pid_t compiler_of(const fs::path &dir, int n) {
    std::ifstream in(source(dir, n).string() + ".pid");
    long pid = 0;
    return in >> pid ? static_cast<pid_t>(pid) : 0;
}

static int compiler(int argc, char **argv) {
    for (int i = 1; i + 1 < argc; ++i)
        if (std::strcmp(argv[i], "-c") == 0) {
            const std::string name = std::string(argv[i + 1]) + ".pid";
            std::ofstream(name + ".new") << getpid() << '\n';
            fs::rename(name + ".new", name);
        }
    std::this_thread::sleep_for(60s);
    return 1;
}

static int game(const std::string &self, const std::string &mode, const fs::path &dir) {
    std::thread([&] {
        ps2::live::Job job;
        for (int n = 0; n < kFiles; ++n) job.sources.push_back(source(dir, n));
        job.include_dir = job.work = dir;
        job.library = dir / "library.so";
        job.compiler = self;
        job.jobs = kFiles;
        ps2::live::Timing timing;
        ps2::live::compile_and_link(job, timing);
    }).detach();
    for (int n = 0; n < kFiles; ++n)
        for (int i = 0; !compiler_of(dir, n); ++i) {
            if (i == 3000) std::_Exit(9);
            std::this_thread::sleep_for(10ms);
        }
    if (mode == "stop") ps2::live::stop_all();
    std::_Exit(0);
}

static bool check(const std::string &self, const char *mode, int want) {
    std::error_code error;
    const fs::path dir = fs::temp_directory_path() / ("ps2-exit-compilers-" + std::to_string(getpid()) + "-" + mode);
    fs::create_directories(dir);
    const int status = std::system(("\"" + self + "\" game " + mode + " \"" + dir.string() + "\"").c_str());
    int left = 0;
    for (int i = 0; i < 100; ++i) {  // up to 5 s for the ends to arrive; the control case needs no more than one look
        left = 0;
        for (int n = 0; n < kFiles; ++n)
            if (const pid_t pid = compiler_of(dir, n)) left += runs(pid);
        if (left == want) break;
        std::this_thread::sleep_for(50ms);
    }
    for (int n = 0; n < kFiles; ++n)
        if (const pid_t pid = compiler_of(dir, n); pid && runs(pid)) kill(pid, SIGKILL);
    fs::remove_all(dir, error);
    const bool ok = status == 0 && left == want;
    std::printf("%s %-5s: %d of %d compilers left after the end (want %d), status %d\n", ok ? "PASS" : "FAIL", mode, left, kFiles, want, status);
    return ok;
}

int main(int argc, char **argv) {
    if (argc == 4 && std::strcmp(argv[1], "game") == 0) return game(argv[0], argv[2], argv[3]);
    if (argc > 2) return compiler(argc, argv);
    const std::string self = fs::absolute(argv[0]).string();
    const bool stops = check(self, "stop", 0);
    const bool control = check(self, "keep", kFiles);  // without stop_all() they do go on: the test sees the fault
    return stops && control ? 0 : 1;
}
#endif
