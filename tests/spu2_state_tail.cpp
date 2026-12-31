// What a quick save keeps of the sound chip behind its old end mark: the end flags of the sound blocks and the history of the reverb filter
// (iop/spu2.cpp, disk_tail), no game needed: ninja ps2spu2statetailtest.
#include "iop/spu2.hpp"
#include "ps2/state.hpp"

#include <cstdio>
#include <cstring>
#include <stdexcept>
#include <vector>

using namespace ps2;
using Bytes = std::vector<std::uint8_t>;

namespace {
int failed = 0;
void check(bool ok, const char *what) {
    if (!ok) std::printf("FAIL: %s\n", what), ++failed;
}
// as machine_state() does it: the chip, the old end mark, the tail
Bytes save(std::uint32_t version) {
    state::Writer w;
    w.set_version(version);
    iop::spu2::state(w);
    w.tag("end");
    iop::spu2::disk_tail(w);
    return w.out;
}
bool load(const Bytes &data, std::uint32_t version) {
    state::Reader r(data.data(), data.size());
    r.set_version(version);
    try {
        iop::spu2::state(r);
        r.tag("end");
        iop::spu2::disk_tail(r);
    } catch (const std::exception &) {
        return false;
    }
    return r.remaining() == 0;
}
}

int main() {
    constexpr std::size_t kFlags = 2 * 24 * 2, kHistory = 2 * (2 * 39 + 2 * 19) * 2;
    iop::spu2::reset();
    const Bytes old = save(12), fresh = save(13);
    check(fresh.size() == old.size() + 8 + kFlags + kHistory + 8, "the tail has its flags, its history and two marks");
    state::Writer other;
    other.set_version(14);
    iop::spu2::disk_tail(other);
    check(other.out.empty(), "a game with a save version of its own keeps its own format");
    check(!std::memcmp(fresh.data(), old.data(), old.size()), "the part that older programs read is the same");
    check(!std::memcmp(fresh.data() + fresh.size() - 8, "end\0\0\0\0", 8), "a quick save still ends with the mark that is looked for before a load");

    Bytes full = fresh;
    const std::size_t flags = old.size() + 8;
    for (std::size_t i = 0; i < kFlags; ++i) full[flags + i] = i * 7 % 3 == 0;
    for (std::size_t i = 0; i < kHistory; ++i) full[flags + kFlags + i] = static_cast<std::uint8_t>(i * 37 + 11);
    check(load(full, 13), "a save with a full tail loads");
    check(save(13) == full, "the flags and the reverb come back as they were saved");

    check(load(old, 13), "a save from before the tail loads");
    // the flags come from the blocks in the chip's memory then: every voice stands at the idle block, which has its end flag set
    Bytes start = fresh;
    std::memset(start.data() + flags, 1, kFlags);
    check(save(13) == start, "it starts with an empty reverb and takes the flags from the blocks, whatever was playing before");

    check(load(full, 13), "a save with a full tail loads again");
    Bytes bad = full;
    bad[flags + 5] = 2;
    check(!load(bad, 13), "a flag that is neither 0 nor 1 is refused");
    bad = full;
    bad.resize(bad.size() - 20);
    check(!load(bad, 13), "a tail that was cut off is refused");
    bad = full;
    bad.push_back(0);
    check(!load(bad, 13), "data behind the tail is refused");
    std::printf("state tail: %d failed\n", failed);
    return failed ? 1 : 0;
}
