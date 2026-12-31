// Windows: a virus scanner holds the file that a save replaces, or the new one beside it, for two seconds. The save has to wait for it.
// A target that stays held still gives an error, and the old file stays. A read-only file or a folder with the name gives it at once.
#include "ps2/os.hpp"
#include <chrono>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>
#include <thread>
#include <windows.h>

namespace fs = std::filesystem;

static std::string read(const fs::path &p) {
    std::ifstream in(p, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}

int main() {
    const fs::path dir = fs::current_path() / ("held file " + std::to_string(GetCurrentProcessId()));
    if (!fs::create_directory(dir)) return 1;
    const fs::path target = dir / "card.ps2";
    std::ofstream(target) << "old";
    const HANDLE held = CreateFileW(target.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (held == INVALID_HANDLE_VALUE) return 1;
    std::thread scanner([held] {
        std::this_thread::sleep_for(std::chrono::seconds(2));
        CloseHandle(held);
    });
    std::string why;
    const bool saved = ps2::os::replace_file(ps2::os::utf8(target), "new", 3, &why);
    scanner.join();
    if (!saved || read(target) != "new") {
        std::printf("FAIL: a file held for two seconds was not replaced: %s\n", why.c_str());
        return 1;
    }
    const HANDLE kept = CreateFileW(target.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (kept == INVALID_HANDLE_VALUE) return 1;
    const auto start = std::chrono::steady_clock::now();
    const bool forced = ps2::os::replace_file(ps2::os::utf8(target), "bad", 3, &why);
    const double waited = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    CloseHandle(kept);
    if (forced || why.empty() || waited > 20 || read(target) != "new") {
        std::printf("FAIL: a file that stays held: replaced %d, %.1f s, %s\n", forced, waited, why.c_str());
        return 1;
    }
    const auto at_once = [&](const fs::path &p, const char *word) {
        const auto begin = std::chrono::steady_clock::now();
        why.clear();
        const bool replaced = ps2::os::replace_file(ps2::os::utf8(p), "bad", 3, &why);
        const double took = std::chrono::duration<double>(std::chrono::steady_clock::now() - begin).count();
        if (!replaced && took < 2 && why.find(word) != std::string::npos) return true;
        std::printf("FAIL: %s: replaced %d, %.1f s, %s\n", word, replaced, took, why.c_str());
        return false;
    };
    fs::create_directory(dir / "folder");
    if (!SetFileAttributesW(target.c_str(), FILE_ATTRIBUTE_READONLY)) return 1;
    const bool quick = at_once(target, "read-only") && at_once(dir / "folder", "folder");
    SetFileAttributesW(target.c_str(), FILE_ATTRIBUTE_NORMAL);
    if (!quick || read(target) != "new") return 1;
    fs::remove_all(dir);
    std::printf("PASS: waited for a held file, gave up after %.1f s on one that stays held\n", waited);
}
