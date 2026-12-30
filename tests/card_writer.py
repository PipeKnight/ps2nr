"""The memory card's writer against a disk that stands still: no game data and no card file.

    python3 tests/card_writer.py clang++

Takes the card's state and its writer out of runtime/src/iop/sio2.cpp and gives them a disk that the test holds up for 500 frames of the
game. The game must go on meanwhile, a later save must not get lost, a failed write must be tried again, and the end of the program must
wait for what is still being written. A profile with a writer of its own is left out.
"""
from pathlib import Path
import os
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
HARNESS = r"""
#include <atomic>
#include <cassert>
#include <chrono>
#include <cstdio>
#include <functional>
#include <future>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
namespace os { struct FileLock {}; }
bool ahead = false;  // run-ahead is working out a frame that may never be
namespace snapshot { bool speculating() { return ahead; } }
struct { std::function<void()> on_memcard_saved; } g_options;
using namespace std::chrono_literals;
namespace {
@card@
Card g_card;
std::promise<void> entered, resume;
std::vector<int> writes;
bool fail = false, first = true;
void test_hook(Card &) {}
bool write_card_file(Card &, const std::vector<std::uint8_t> &data, bool) {
    if (first) {
        first = false;
        entered.set_value();
        assert(resume.get_future().wait_for(5s) == std::future_status::ready);
    }
    if (fail) return false;
    assert(data.front() == data.back());
    writes.push_back(data.front());
    return true;
}
@writer@
void change(int value) {
    auto &c = g_card;
    std::lock_guard<std::mutex> hold(c.lock);
    c.data.assign(8650752, value);
    c.dirty = true;
    c.quiet = 0;
}
void frames(int count) { while (count--) flush_cards(); }
int main() {
    auto &c = g_card;
    c.present = true;
    c.file = "test.ps2";
    const auto caller = std::this_thread::get_id();
    int callbacks = 0;
    g_options.on_memcard_saved = [&] { assert(caller == std::this_thread::get_id()); callbacks++; };
    change(1);
    frames(49);
    assert(!c.pending && c.dirty);
    frames(1);
    assert(entered.get_future().wait_for(2s) == std::future_status::ready);
    assert(c.pending && !c.dirty);
    change(2);
    frames(500);
    assert(c.pending && c.dirty && callbacks == 0);
    resume.set_value();
    flush_cards_now(false);
    assert((writes == std::vector<int>{1,2}) && callbacks == 2 && !c.pending && !c.dirty);
    fail = true;
    change(3);
    frames(50);
    c.writer.wait();
    frames(1);
    assert(!c.pending && c.dirty && callbacks == 2);
    fail = false;
    frames(49);
    assert(!c.pending && c.dirty);
    frames(1);
    assert(c.pending);
    flush_cards_now(false);
    assert((writes == std::vector<int>{1,2,3}) && callbacks == 3 && !c.dirty);
    change(4);
    frames(50);
    change(5);
    c.writer.wait();
    frames(1);
    assert(c.dirty && !c.pending && callbacks == 4 && c.quiet == 1);
    flush_cards_now(true);
    flush_cards_now(false);
    assert((writes == std::vector<int>{1,2,3,4,5}) && callbacks == 5 && !c.dirty);
    change(6);
    ahead = true;
    frames(100);
    flush_cards_now(false);
    assert(writes.size() == 5 && c.dirty && !c.pending && c.quiet == 0);
    ahead = false;
    frames(50);
    flush_cards_now(false);
    assert((writes == std::vector<int>{1,2,3,4,5,6}) && callbacks == 6 && !c.dirty);
    puts("PASS quiet period, 500 frames during blocked I/O, ordered snapshots, retry, exit, callback thread, run-ahead");
}
"""


def cut(text, start, end):
    at = text.index(start)
    return text[at:text.index(end, at)]


def main():
    compiler = sys.argv[1] if len(sys.argv) > 1 else "clang++"
    text = (ROOT / "runtime/src/iop/sio2.cpp").read_text(encoding="utf-8")
    if "// Completion is reported by the caller" not in text:
        print("skipped: this profile writes the card in its own way")
        return
    source = HARNESS.replace("@card@", cut(text, "struct Card {", "// A multitap has four slots"))
    source = source.replace("@writer@", cut(text, "// Completion is reported by the caller", "// After a crash."))
    with tempfile.TemporaryDirectory() as name:
        file, exe = Path(name) / "test.cpp", Path(name) / ("test.exe" if os.name == "nt" else "test")
        file.write_text(source, encoding="utf-8")
        subprocess.run([compiler, "-std=c++20", "-pthread", "-O1", "-Wall", "-Wextra", "-Werror", file, "-o", exe], check=True)
        subprocess.run([exe], check=True, timeout=30)


if __name__ == "__main__":
    main()
