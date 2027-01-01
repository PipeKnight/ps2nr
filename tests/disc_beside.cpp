// The disc image read beside the game (PS2_DISC_BESIDE, runtime/src/disc_beside.hpp). No game data: the image is made up, and its reader waits at a gate
// that the test opens, so nothing here depends on how fast this computer is.
//   - the thread itself: what is fetched ahead, for how many rows, and that every byte is right
//   - the machine: the IOP's sceCdRead, its disc stream, files read through ioman and the EE's read through cdvdfsv. With a slow disk it has to see exactly
//     what it sees without the setting, tick by tick: the first forms let it see that a read was late, and the film players of some games hung for ever.
//   - a disk that stops answering (it slept, a virus scanner, a network folder) is not felt where the game reads on in a row.
// Build: ninja ps2discbesidetest (prints "disc beside: 0 failed").
#include "disc_beside.hpp"
#include "iop/io.hpp"
#include "iop/iop.hpp"
#include "iop/kernel.hpp"
#include "iop/sif.hpp"
#include "ps2/disc.hpp"
#include "ps2/memory.hpp"
#include "ps2/os.hpp"
#include "ps2/state.hpp"
#include "ps2/system.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace {
namespace disc = ps2::disc;
namespace iop = ps2::iop;
namespace kernel = ps2::iop::kernel;
namespace sif = ps2::sif;
using Clock = std::chrono::steady_clock;

int failed = 0;
void check(bool ok, const char *what) {
    failed += !ok;
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    std::fflush(stdout);
}
double ms(Clock::time_point from) { return std::chrono::duration<double, std::milli>(Clock::now() - from).count(); }

// The image: sector 16 describes the disc, 20 is its only folder, DATA.BIN begins at sector 30. Every byte of the rest follows from its place.
constexpr std::uint32_t kSectors = 8192, kFile = 30, kFileSectors = 640;
std::uint8_t byte_at(std::uint64_t at) { return static_cast<std::uint8_t>(at * 31 + (at >> 11) * 7 + 1); }
std::vector<std::uint8_t> g_image;
void make_image() {
    g_image.resize(std::size_t{kSectors} * disc::kSector);
    for (std::size_t i = 0; i < g_image.size(); ++i) g_image[i] = byte_at(i);
    const auto put = [](std::size_t at, std::uint32_t v) { std::memcpy(&g_image[at], &v, 4); };
    const auto record = [&](std::size_t at, std::uint32_t sector, std::uint32_t size, bool folder, const char *name, std::size_t length) {
        g_image[at] = static_cast<std::uint8_t>(33 + length + (length % 2 ? 0 : 1));
        put(at + 2, sector), put(at + 10, size);
        g_image[at + 25] = folder ? 2 : 0;
        g_image[at + 32] = static_cast<std::uint8_t>(length);
        std::memcpy(&g_image[at + 33], name, length);
        return at + g_image[at];
    };
    std::memset(&g_image[16 * disc::kSector], 0, disc::kSector);
    std::memcpy(&g_image[16 * disc::kSector], "\x01" "CD001", 6);
    put(16 * disc::kSector + 80, kSectors);
    record(16 * disc::kSector + 156, 20, disc::kSector, true, "\0", 1);
    std::memset(&g_image[20 * disc::kSector], 0, disc::kSector);
    std::size_t at = record(20 * disc::kSector, 20, disc::kSector, true, "\0", 1);
    at = record(at, 20, disc::kSector, true, "\1", 1);
    record(at, kFile, kFileSectors * disc::kSector, false, "DATA.BIN;1", 10);
}

// Waits for an event. The limit is only there so that a fault ends in a failed check and not in a test that hangs.
template <class Event> bool within_a_minute(Event event) {
    for (const auto end = std::chrono::steady_clock::now() + std::chrono::minutes(1); !event();) {
        if (std::chrono::steady_clock::now() > end) return false;
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    return true;
}

// The image and the gate are gone at the end of the program, and the thread that reads them has to have stopped before.
std::atomic<bool> g_gone{false};
struct AtTheEnd {
    ~AtTheEnd() { g_gone = true; }
};

struct Gate {
    std::mutex mutex;
    std::condition_variable wake;
    bool open = true, forced = false;
    int pause = 0, half = 0, at_once = 0, most = 0;  // milliseconds of a read; how many more come back short; how many read at the same time
    std::chrono::milliseconds patience{20000};  // a read on the machine's own thread would wait for ever: it goes on after this and is noted
    std::vector<std::uint64_t> reads;           // where each read began
    std::vector<std::uint64_t> ends;            // and where it ends
    std::uint64_t bytes = 0;                    // of all reads that have ended
    std::vector<bool> ended = std::vector<bool>(kSectors);  // the sectors they brought
    int again = 0;                              // how many sectors were read a second time
    bool late = false;                          // the computer is busy: every seventh read gets its turn late
    int late_ones = 0;

    std::size_t read(std::uint64_t offset, void *out, std::size_t size) {
        std::unique_lock lock(mutex);
        most = std::max(most, ++at_once);
        reads.push_back(offset / disc::kSector), ends.push_back((offset + size) / disc::kSector);
        if (!wake.wait_for(lock, forced ? std::chrono::milliseconds(0) : patience, [&] { return open; })) forced = true;  // once for each time it is closed
        const int nap = late && reads.size() % 7 == 0 && late_ones++ < 30 ? 80 : pause;
        if (nap) {
            lock.unlock();
            std::this_thread::sleep_for(std::chrono::milliseconds(nap));
            lock.lock();
        }
        if (g_gone) {
            std::puts("FAIL the image is still read while the program ends");
            std::fflush(stdout);
            std::_Exit(1);
        }
        --at_once;
        bytes += size;
        if (half > 0) --half, size /= 2;
        const std::size_t got = offset >= g_image.size() ? 0 : std::min<std::size_t>(size, g_image.size() - static_cast<std::size_t>(offset));
        std::memcpy(out, g_image.data() + offset, got);
        for (std::size_t i = 0; i + disc::kSector <= got; i += disc::kSector) {
            const std::size_t sector = static_cast<std::size_t>(offset + i) / disc::kSector;
            again += ended[sector];
            ended[sector] = true;
        }
        return got;
    }
    void set(bool to) {
        {
            const std::lock_guard lock(mutex);
            open = to;
            if (!to) forced = false;
        }
        wake.notify_all();
    }
    int times(std::uint64_t sector) {
        const std::lock_guard lock(mutex);
        return static_cast<int>(std::count(reads.begin(), reads.end(), sector));
    }
    // These bytes have been read, by whichever thread.
    bool brought(std::uint64_t offset, std::uint64_t size) {
        return within_a_minute([&] {
            const std::lock_guard lock(mutex);
            for (std::uint64_t at = offset / disc::kSector; at * disc::kSector < offset + size; ++at)
                if (!ended[static_cast<std::size_t>(at)]) return false;
            return true;
        });
    }
    // The gate is closed and a read hangs there.
    bool holds_one() {
        return within_a_minute([&] {
            const std::lock_guard lock(mutex);
            return at_once > 0;
        });
    }
    void forget() {
        const std::lock_guard lock(mutex);
        reads.clear(), ends.clear(), bytes = 0, forced = false, late_ones = 0, again = 0;
        ended.assign(kSectors, false);
    }
    bool was_forced() {
        const std::lock_guard lock(mutex);
        return forced;
    }
} g_gate;

bool open_image(const char *beside) {
    ps2::os::set_env("PS2_DISC_BESIDE", beside);
    return disc::open("made-up", g_image.size(), [](std::uint64_t offset, void *out, std::size_t size) { return g_gate.read(offset, out, size); });
}

// An IOP module that only imports: cdvdman's sceCdRead, sceCdSync, sceCdBreak, sceCdStInit, sceCdStRead and sceCdStStart.
constexpr std::uint32_t kRead = 0x14, kSync = 0x1C, kBreak = 0x24, kStInit = 0x2C, kStRead = 0x34, kStStart = 0x3C;
constexpr std::uint32_t kStack = 0x18400, kMode = 0x18100, kBuffer = 0x19000;
std::vector<std::uint8_t> module() {
    std::vector<std::uint8_t> elf(0x500);
    const auto put = [&](std::size_t at, auto value) { std::memcpy(elf.data() + at, &value, sizeof value); };
    std::memcpy(elf.data(), "\177ELF\1\1\1", 7);
    put(16, std::uint16_t{0xFF80}), put(18, std::uint16_t{8}), put(20, 1u);
    put(28, 52u), put(40, std::uint16_t{52}), put(42, std::uint16_t{32}), put(44, std::uint16_t{2});
    put(52, 0x70000080u), put(56, 0x80u);
    put(84, 1u), put(88, 0x100u), put(100, 0x400u), put(104, 0x400u);
    put(0x84, 0x300u), put(0x8C, 0x400u);
    put(0x100, 0x41E00000u), put(0x108, 0x101u);
    std::memcpy(elf.data() + 0x10C, "cdvdman", 7);
    const unsigned functions[] = {6, 11, 39, 56, 57, 59};
    for (std::size_t i = 0; i < std::size(functions); ++i) put(0x114 + i * 8, 0x03E00008u), put(0x118 + i * 8, 0x24000000u | functions[i]);
    put(0x400, 0x03E00008u);
    return elf;
}
std::uint32_t g_base = 0;
std::uint32_t call(std::uint32_t offset, std::uint32_t a0 = 0, std::uint32_t a1 = 0, std::uint32_t a2 = 0, std::uint32_t a3 = 0) {
    iop::Cpu c{};
    c.r[4] = a0, c.r[5] = a1, c.r[6] = a2, c.r[7] = a3, c.r[29] = kStack, c.r[31] = 0x1000;
    iop::call_hle(c, iop::ram32(g_base + offset) & 0x03FFFFFFu);
    return c.r[2];
}
void run_ms(std::uint64_t n) {
    for (std::uint64_t i = 0; i < n * 10; ++i) iop::run(29491);  // a tenth of a millisecond of the EE's clock
}
bool busy() { return call(kSync, 1) != 0; }

void blank(std::uint32_t at, std::uint32_t sectors) {
    for (std::uint32_t i = 0; i < sectors * disc::kSector; ++i) *iop::ram_ptr(at + i) = 0xAA;
}
bool is_blank(std::uint32_t at, std::uint32_t sectors) {
    for (std::uint32_t i = 0; i < sectors * disc::kSector; ++i)
        if (*iop::ram_ptr(at + i) != 0xAA) return false;
    return true;
}
bool right(const std::uint8_t *data, std::uint32_t sector, std::uint32_t sectors) {
    return std::memcmp(data, &g_image[std::size_t{sector} * disc::kSector], std::size_t{sectors} * disc::kSector) == 0;
}
bool iop_right(std::uint32_t at, std::uint32_t sector, std::uint32_t sectors) { return right(iop::ram_ptr(at), sector, sectors); }
// Lets the machine and the reader run until it holds; the reader needs real time.
template <class F> bool until(F &&holds) {
    for (const auto from = Clock::now(); ms(from) < 15000;) {
        if (holds()) return true;
        run_ms(1);
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    return false;
}

struct MemoryStream : ps2::state::Stream {
    std::vector<std::uint8_t> data;
    std::size_t at = 0;
    explicit MemoryStream(bool saving) : Stream(saving) {}
    void bytes(void *p, std::size_t n) override {
        if (saving()) {
            data.insert(data.end(), static_cast<std::uint8_t *>(p), static_cast<std::uint8_t *>(p) + n);
            return;
        }
        if (n) std::memcpy(p, data.data() + at, n);
        at += n;
    }
};

// The EE's sceCdRead: a call to cdvdfsv's N server, its two transfers made by hand as in sif_held_calls.cpp.
constexpr std::uint32_t kXor = 0xACACACACu, kCmdBuffer = 0x0001E000u, kList = 0x1E00000, kSetRecv = 0x1E00100, kRecvBuf = 0x1E00800, kClient = 0x1E01000,
                        kPacket = 0x1E01200, kData = 0x1E01400, kRecv = 0x1E01900, kTarget = 0x1E10000;
void wr(std::uint32_t a, std::uint32_t v) { std::memcpy(ps2::g_ram + a, &v, 4); }
void ee_read(std::uint32_t sector, std::uint32_t sectors) {
    const std::uint32_t set_recv[6] = {24, 0, 0x80000002u, 0, kRecvBuf, 0}, first[4] = {kSetRecv, kCmdBuffer, sizeof set_recv, 0};
    std::memcpy(ps2::g_ram + kSetRecv, set_recv, sizeof set_recv);
    std::memcpy(ps2::g_ram + kList, first, sizeof first);
    sif::set_dma(kList, 1);
    std::memset(ps2::g_ram + kData, 0, 0x40);
    wr(kData, sector), wr(kData + 4, sectors), wr(kData + 8, kTarget);
    std::memset(ps2::g_ram + kTarget, 0xAA, std::size_t{sectors} * disc::kSector);
    wr(kClient, kPacket), wr(kClient + 4, 0x40u), wr(kClient + 8, 0xFFFFFFFFu);
    const std::uint32_t words[14] = {56, 0, 0x8000000Au, 0, 0, kPacket, 0x40u, kClient, 1, 24, kRecv, 4, 1, 0x80000595u ^ kXor};
    std::memcpy(ps2::g_ram + kPacket, words, sizeof words);
    const std::uint32_t list[8] = {kData, 0xDEADBEF0u, 24, 0, kPacket, kCmdBuffer, sizeof words, 0};
    std::memcpy(ps2::g_ram + kList, list, sizeof list);
    sif::set_dma(kList, 2);
}

// --- the thread alone
void thread_alone() {
    constexpr std::size_t kSize = 8192;
    const auto reader = [](std::uint64_t offset, void *out, std::size_t size) { return g_gate.read(offset, out, size); };
    std::vector<std::uint8_t> data;
    const auto get = [&](disc::Beside &d, std::uint64_t offset, std::size_t size) {
        data.assign(size, 0);
        return d.read(offset, data.data(), size) == size && std::memcmp(data.data(), &g_image[static_cast<std::size_t>(offset)], size) == 0;
    };
    const auto count = [] {
        const std::lock_guard lock(g_gate.mutex);
        return g_gate.reads.size();
    };
    const auto idle = [](disc::Beside &d) { return within_a_minute([&] { return d.idle(); }); };
    {
        disc::Beside d(reader, g_image.size());
        g_gate.set(false);
        d.announce(4096, kSize);
        check(!g_gate.was_forced(), "the game does not stand still when it asks");
        g_gate.set(true);
        check(get(d, 4096, kSize) && g_gate.times(2) == 1, "a read that is under way is not repeated");
        d.announce(1 << 20, 4 * kSize);
        check(idle(d), "the thread comes to rest");
        const std::size_t before = count();
        g_gate.set(false);
        bool parts = true;
        for (std::uint64_t i = 0; i < 4; ++i) parts = parts && get(d, (1 << 20) + i * kSize, kSize);
        check(parts && count() == before && !g_gate.was_forced(), "a large request serves the small reads in it");
        g_gate.set(true);
        check(get(d, 3 << 20, kSize), "what nobody asked for is read at once");

        // a film: one request behind the other, and music from another place; then the disk stops
        std::uint64_t film = 2 << 20, music = 9 << 20;
        bool good = true;
        for (int i = 0; i < 430; ++i, film += kSize, music += 4096) d.announce(film, kSize), good = good && get(d, film, kSize), d.announce(music, 4096), good = good && get(d, music, 4096);
        good = good && idle(d);
        g_gate.set(false);
        for (int i = 0; i < 400; ++i, film += kSize, music += 4096) d.announce(film, kSize), good = good && get(d, film, kSize), d.announce(music, 4096), good = good && get(d, music, 4096);
        check(good && !g_gate.was_forced(), "a film and music go on for 400 reads each while the disk stands still");
        g_gate.set(true);
        // pieces of a file that begin and end in the middle of a sector
        std::uint64_t at = 5 << 20;
        const auto piece = [&] {
            const std::uint64_t from = at / disc::kSector * disc::kSector, to = (at + 5000 + disc::kSector - 1) / disc::kSector * disc::kSector;
            d.announce(from, static_cast<std::size_t>(to - from));
            at += 5000;
            return get(d, from, static_cast<std::size_t>(to - from));
        };
        for (int i = 0; i < 430; ++i) good = good && piece();
        // A piece that was read at once, because the lead was not there yet, leaves nothing behind, and its last sector is asked for again. So one more.
        good = good && idle(d) && piece() && idle(d);
        g_gate.set(false);
        for (int i = 0; i < 400; ++i) good = good && piece();
        check(good && !g_gate.was_forced(), "pieces that share a sector are one row");
        g_gate.set(true);

        for (std::uint64_t i = 3; i; --i) d.announce(g_image.size() - i * kSize, kSize), good = good && get(d, g_image.size() - i * kSize, kSize);
        good = good && idle(d);
        check(good && g_gate.times(kSectors) == 0, "nothing is read behind the end of the image");
    }
    // The thread hangs in its first read and has a row of others ahead in its list. What the game asks for now comes before those, whether it is one of them or not.
    for (const std::uint64_t place : {std::uint64_t{15} << 20, std::uint64_t{520} << 10}) {
        g_gate.forget();
        g_gate.set(false);
        disc::Beside d(reader, g_image.size());
        for (std::uint64_t i = 0; i < 40; ++i) {
            d.announce(i * kSize, kSize);
            if (!i) check(g_gate.holds_one(), "the thread stands at the gate");
        }
        d.announce(place, kSize);
        g_gate.set(true);
        check(idle(d), "the thread comes to rest");
        const std::uint64_t sector = place / disc::kSector;
        const std::lock_guard lock(g_gate.mutex);
        const auto there = std::find_if(g_gate.reads.begin(), g_gate.reads.end(), [&](std::uint64_t first) { return first <= sector && sector < first + 32; });
        const bool ahead = there == g_gate.reads.end() || std::any_of(g_gate.reads.begin(), there, [](std::uint64_t first) { return first >= 40 * kSize / disc::kSector; });
        check(!ahead, "what the game asks for comes before everything fetched ahead");
    }
    g_gate.forget();
    {
        disc::Beside d(reader, g_image.size());
        g_gate.half = 1;
        d.announce(1 << 20, kSize);
        check(idle(d) && get(d, 1 << 20, kSize) && g_gate.half == 0, "a read that came back short is tried again");
        g_gate.half = 2;
        d.announce(4 << 20, kSize);
        check(idle(d) && d.read(4 << 20, data.data(), kSize) == kSize / 4 * 3, "and is short if it stays short");
        g_gate.half = 0;
    }
    g_gate.forget();
    {  // a film that asks for another amount each time, so that hardly any request ends where a piece ends (Initial D)
        disc::Beside d(reader, g_image.size());
        std::uint64_t at = 100 * disc::kSector;
        bool good = true;
        const auto next = [&](std::size_t sectors) {
            const std::size_t size = sectors * disc::kSector;
            d.announce(at, size);
            good = good && get(d, at, size);
            at += size;
        };
        for (std::size_t i = 0; i < 20; ++i) next(178 + i * 7 % 24);
        good = good && idle(d);
        g_gate.set(false);
        for (std::size_t i = 20; i < 28; ++i) next(178 + i * 7 % 24);
        check(good && !g_gate.was_forced(), "a film with another amount each time goes on while the disk stands still");
        g_gate.set(true);
        check(idle(d) && g_gate.again == 0, "and nothing of it is read twice");
    }
    {  // The thread hangs in a piece, and the game needs more: the next one, which is only in the list, and a part of the one behind it. The game then reads
       // these itself. What is behind them has to stay in the list, or the film stops there later: Initial D's first form dropped it with the piece.
       // Nobody can see from here whether the game waits already when the gate opens, so it gets more time at every try, until a read ends where the game's
       // request does: no piece ends there.
        bool met = false, good = true, whole = true;
        for (int pause = 1; pause <= 4096 && good && !met; pause *= 2) {
            g_gate.forget();
            disc::Beside d(reader, g_image.size());
            constexpr std::uint64_t kStart = 100;
            std::uint64_t at = kStart * disc::kSector;
            const auto next = [&](std::size_t sectors) {
                const std::size_t size = sectors * disc::kSector;
                d.announce(at, size);
                good = good && get(d, at, size);
                at += size;
            };
            for (std::size_t i = 0; i < 12; ++i) next(178 + i * 7 % 24), good = good && idle(d);  // at rest each time, or the same could happen here unseen
            g_gate.set(false);
            for (std::size_t i = 12; i < 18; ++i) next(178 + i * 7 % 24);
            good = good && g_gate.holds_one() && !g_gate.was_forced();
            std::uint64_t end = 0;
            {
                const std::lock_guard lock(g_gate.mutex);
                end = g_gate.reads.back() + 475;  // in the third piece of 178 to 201 sectors
            }
            const std::size_t size = static_cast<std::size_t>(end * disc::kSector - at);
            bool right = false;
            d.announce(at, size);
            std::thread game([&] { right = get(d, at, size); });
            std::this_thread::sleep_for(std::chrono::milliseconds(pause));
            g_gate.set(true);
            game.join();
            good = good && right && idle(d);
            const std::lock_guard lock(g_gate.mutex);
            met = std::find(g_gate.ends.begin(), g_gate.ends.end(), end) != g_gate.ends.end();
            const auto last = static_cast<std::ptrdiff_t>(*std::max_element(g_gate.ends.begin(), g_gate.ends.end()));
            good = good && g_gate.again == 0 && last > static_cast<std::ptrdiff_t>(end);
            whole = whole && std::all_of(g_gate.ended.begin() + kStart, g_gate.ended.begin() + last, [](bool there) { return there; });
        }
        check(met && good, "the game reads a part of a piece that is only in the list, and nothing twice");
        check(whole, "and the rest of that piece is still fetched");
    }
    g_gate.forget();
    {  // requests that grow faster than the lead: a part is there, the rest is not
        disc::Beside d(reader, g_image.size());
        std::uint64_t at = 50 * disc::kSector;
        bool good = true;
        for (const std::size_t sectors : {1, 1, 5, 17, 60, 200, 700, 2400}) {
            d.announce(at, sectors * disc::kSector);
            good = good && idle(d) && get(d, at, sectors * disc::kSector);
            at += sectors * disc::kSector;
        }
        check(good && idle(d) && g_gate.again == 0, "only the missing part of a request is read");
    }
    g_gate.forget();
    {  // a short row, as most of a loading screen are
        disc::Beside d(reader, g_image.size());
        for (std::uint64_t i = 0; i < 3; ++i) d.announce((1 << 20) + i * 65536, 65536), get(d, (1 << 20) + i * 65536, 65536);
        const bool rest = idle(d);
        const std::lock_guard lock(g_gate.mutex);
        check(rest && g_gate.bytes <= 6 * 65536, "a row of three requests has no more than three others read ahead");
    }
    g_gate.forget();
    {  // without a pause, in rows, with jumps, gaps and changing sizes
        disc::Beside d(reader, g_image.size(), std::size_t{1} << 18);
        bool all = true;
        std::uint64_t place = 0, last = 0;
        for (std::uint64_t i = 0; i < 20000; ++i) {
            const std::size_t size = (1 + (i / 500 % 2 ? i * 5 % 7 : i / 50 % 4)) * disc::kSector;
            place = i % 37 == 0 ? (i * 7919 % 6000) * disc::kSector : place + last;
            last = size;
            if (i % 5) d.announce(place, size);
            if (i % 11) all = all && get(d, place, size);
        }
        check(all, "20000 requests in any order give the right bytes");
    }
    check(g_gate.most == 1, "the image is read by one thread at a time");
    g_gate.forget();
}

// --- the machine
// What the machine sees of a few hundred reads, tick by tick
std::string watch(const char *beside, int pause) {
    std::string seen;
    if (!open_image(beside)) return "no disc";
    g_gate.pause = pause;
    const auto note = [&](std::uint32_t at, std::uint32_t sectors) {
        std::uint32_t sum = 0;
        for (std::uint32_t i = 0; i < sectors * disc::kSector; ++i) sum = sum * 31 + *iop::ram_ptr(at + i);
        seen += std::to_string(sum) + ";";
    };
    const std::uint64_t start = kernel::now();
    for (std::uint32_t i = 0; i < 24; ++i) {
        const std::uint32_t sector = i < 16 ? 1000 + i * 2 : 3000 + i * 50;
        blank(kBuffer, 2);
        call(kRead, sector, 2, kBuffer, kMode);
        if (i == 20) run_ms(1), call(kBreak);
        for (int ms_gone = 0; ms_gone < 400; ++ms_gone) {
            const bool still = busy();
            seen += still ? 'b' : '.';
            if (!still) break;
            run_ms(1);
        }
        note(kBuffer, 2);
    }
    for (std::uint32_t i = 0; i < 6; ++i) {
        ee_read(1500 + i * 2, 2);
        const std::uint8_t *target = ps2::g_ram + kTarget;
        int ticks = 0;
        for (; ticks < 400 && target[2 * disc::kSector - 1] == 0xAA && target[100] == 0xAA; ++ticks) run_ms(1);
        seen += std::to_string(ticks) + (right(target, 1500 + i * 2, 2) ? "right;" : "WRONG;");
        run_ms(5);
    }
    g_gate.pause = 0;
    return seen + std::to_string(kernel::now() - start);
}

void machine() {
    iop::reset();
    const int id = iop::load_module_buffer(module(), "driver.irx", "");
    if (id <= 0) return check(false, "the made-up IOP module loads");
    g_base = kernel::modules().at(id).base;
    iop::run(8192);

    const std::string plain = watch("0", 0);
    check(plain.find("WRONG") == std::string::npos && plain.size() > 200, "24 reads of the IOP and 6 of the EE without the setting");
    check(watch("1", 0) == plain, "the machine sees the same with the setting");
    check(watch("1", 4) == plain, "and the same when every read of the disk takes longer");

    // a read whose bytes are not there: the machine waits as it does without the setting, and gets them
    check(open_image("1") && disc::find("cdrom0:\\DATA.BIN;1").has_value(), "the disc is opened again");
    g_gate.forget();
    g_gate.patience = std::chrono::milliseconds(300);
    blank(kBuffer, 2);
    g_gate.set(false);
    call(kRead, 1100, 2, kBuffer, kMode);
    run_ms(200);
    check(!busy() && iop_right(kBuffer, 1100, 2) && g_gate.was_forced() && g_gate.times(1100) == 1, "a single read while the disk stands still: the game waits, the disk is asked once");
    g_gate.set(true);
    g_gate.patience = std::chrono::milliseconds(20000);

    // a state saved and loaded while a read is under way
    blank(kBuffer, 2);
    call(kRead, 1400, 2, kBuffer, kMode);
    MemoryStream out(true);
    iop::state(out);
    check(until([] { return !busy(); }) && iop_right(kBuffer, 1400, 2), "the run that saved a state gets its bytes");
    MemoryStream in(false);
    in.data = out.data;
    iop::state(in);
    check(busy() && is_blank(kBuffer, 2), "the loaded state is from before the read ended");
    check(until([] { return !busy(); }) && iop_right(kBuffer, 1400, 2), "and its read ends as well");

    // in a row the disk may stand still
    g_gate.forget();
    bool good = true;
    std::uint32_t at = 2000;
    const auto one = [&] {
        call(kRead, at, 2, kBuffer, kMode);
        good = good && until([] { return !busy(); }) && iop_right(kBuffer, at, 2);
        at += 2;
    };
    for (int i = 0; i < 90; ++i) one();
    good = good && g_gate.brought(std::uint64_t{at} * disc::kSector, 60 * 2 * disc::kSector);
    g_gate.set(false);
    for (int i = 0; i < 60; ++i) one();
    check(good && !g_gate.was_forced(), "sceCdRead: 60 reads in a row while the disk stands still");
    g_gate.set(true);

    call(kStInit, 16, 4, 0x1A000);
    call(kStStart, 4000);
    at = 4000;
    const auto stream = [&] { good = good && call(kStRead, 4, kBuffer, 0, 0) == 4 && iop_right(kBuffer, at, 4), at += 4; };
    for (int i = 0; i < 120; ++i) stream();
    good = good && g_gate.brought(std::uint64_t{at} * disc::kSector, 100 * 4 * disc::kSector);
    g_gate.set(false);
    for (int i = 0; i < 100; ++i) stream();
    check(good && !g_gate.was_forced(), "the disc stream: 100 reads in a row while the disk stands still");
    g_gate.set(true);

    const int fd = iop::io::open("cdrom0:\\DATA.BIN;1", 1);
    std::vector<std::uint8_t> part(5000);
    std::size_t place = 0;
    const auto file = [&] {
        const std::size_t want = std::min(part.size(), std::size_t{kFileSectors} * disc::kSector - place);
        good = good && iop::io::read(fd, part.data(), static_cast<std::uint32_t>(part.size())) == static_cast<int>(want) &&
               std::memcmp(part.data(), &g_image[std::size_t{kFile} * disc::kSector + place], want) == 0;
        place += want;
    };
    for (int i = 0; i < 140; ++i) file();
    good = good && g_gate.brought(std::uint64_t{kFile} * disc::kSector + place, 110 * part.size());
    file();  // as above: from here on no piece shares a sector with one that was read at once
    good = good && g_gate.brought(std::uint64_t{kFile} * disc::kSector + place, 110 * part.size());
    g_gate.set(false);
    for (int i = 0; i < 110; ++i) file();
    check(good && fd >= 0 && !g_gate.was_forced(), "a file: 110 pieces in a row while the disk stands still");
    g_gate.set(true);
    while (good && place < std::size_t{kFileSectors} * disc::kSector) file();
    check(good && iop::io::read(fd, part.data(), 1) == 0, "and its end is where it was");
    iop::io::close(fd);
}
}  // namespace

int main(int argc, char **) {
    static const AtTheEnd at_the_end;  // made after everything of the engine, so it goes first
    make_image();
    g_gate.late = argc > 1;  // any argument: as on a busy computer
    thread_alone();
    machine();
    std::printf("disc beside: %d failed\n", failed);
    // The program ends in the middle of a read that is fetched ahead.
    {
        const std::lock_guard lock(g_gate.mutex);  // the thread may be reading
        g_gate.pause = 100;
    }
    for (std::uint32_t i = 0; i < 4; ++i) disc::announce(6000 + i * 32, 32);
    check(g_gate.holds_one(), "the thread is reading when the program ends");
    std::fflush(stdout);
    return failed ? 1 : 0;
}
