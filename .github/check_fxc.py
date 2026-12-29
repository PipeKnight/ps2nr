"""Exercise the actual SDK scale planner without a GPU or a Windows driver."""
import subprocess
import tempfile
from pathlib import Path


def planner(source):
    start = source.index("static void prewarm_scales() {")
    return source[start:source.index("\n}", start) + 2]


def check(planners):
    assert len(planners) == 2 and sorted(map(len, planners.values())) == [4, 17]
    with tempfile.TemporaryDirectory() as tmp:
        for body, games in planners.items():
            background = "background.plan(" in body
            assert background == (len(games) == 4)
            code = FIXTURE + body + TEST.replace("HAS_WORKER", str(background).lower())
            exe = Path(tmp) / "check"
            subprocess.run(["c++", "-std=c++17", "-Wall", "-Wextra", "-Werror", "-x", "c++",
                            "-", "-o", exe], input=code, text=True, check=True)
            run = subprocess.run([exe], stderr=subprocess.PIPE, text=True)
            if run.returncode:
                raise RuntimeError(run.stderr[-1000:])
            print("Scale planner passed:", *games, flush=True)


FIXTURE = r"""
#include <cassert>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <utility>
#include <vector>
namespace hw { bool enabled() { return false; } }
namespace hwcache { bool g_on = false; }
namespace os {
std::map<std::string, std::string> settings;
std::string env(const char *key) { return settings[key]; }
}
struct { bool configured = false; } g_bench;
unsigned g_scale;
const char *g_dx12_compiler;
bool g_gl = false, scale_invalid[9]{};
struct ScaleSet {};
ScaleSet scale_cache[9];
bool scale_fits(unsigned) { return true; }
void exchange_programs(ScaleSet &, ScaleSet &) {}
unsigned built, queued;
bool build_scale_programs(ScaleSet &, unsigned scale, bool) {
    built |= 1u << scale;
    return true;
}
struct Worker {
    void plan(std::vector<unsigned> rest) {
        for (auto scale : rest) queued |= 1u << scale;
    }
} background;
"""

TEST = r"""
int main() {
    const char *compilers[] = {nullptr, "DXC", "FXC"};
    for (auto compiler : compilers)
    for (unsigned scale : {1u, 2u, 3u, 4u, 6u, 8u})
    for (bool automatic : {false, true})
    for (bool single : {false, true})
    for (bool prime : {false, true})
    for (std::string standard : {"", "0", "1"})
    for (std::string ultra : {"", "0", "1"}) {
        g_scale = scale;
        g_dx12_compiler = compiler;
        os::settings = {{"PS2_AUTO_SCALE", automatic ? "1" : "0"},
                        {"PS2_NO_VU_THREAD", single ? "1" : "0"},
                        {"PS2_GPU_PRIME_NATIVE", prime ? "1" : "0"},
                        {"PS2_PREWARM_ULTRA", ultra}, {"PS2_PREWARM_STANDARD", standard}};
        built = queued = 0;
        prewarm_scales();
        unsigned eager = 0, later = 0;
        if (automatic) {
            if (scale == 2 && prime) eager = 2;
        } else if (ultra == "1" || !compiler || std::strcmp(compiler, "FXC") != 0) {
            if (ultra != "0" && !single) {
                if (standard == "1" && scale <= 4) eager |= 0x1e;
                if (HAS_WORKER && standard.empty()) later |= 0x1e;
            }
            if (ultra == "1" || (ultra.empty() && scale >= 6)) {
                eager |= 0x140;
                if (!HAS_WORKER && scale >= 6) eager |= 2;
            }
        }
        assert(built == (eager & ~(1u << scale)));
        assert(queued == (later & ~(1u << scale)));
    }
}
"""
