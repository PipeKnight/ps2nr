// The GS message ring (runtime/src/gs/queue.cpp) under two threads, no game needed: ninja ps2queuestresstest
//
// A producer posts numbered messages of random sizes into a small ring (so it wraps and fills all the time), sometimes in held
// batches, sometimes pausing so the consumer goes to sleep; a consumer checks every message (number, type, size, every payload
// byte), sometimes slowly so the producer waits for space. A third thread calls wake() now and then. Fails on any wrong message and
// on a lost wake-up: a consumer sleep that ran to its limit (kLimit) although work was there. Some runs hold long batches with a small wake
// amount (Ring::set_wake_bytes), so a sleeping consumer is often left asleep by a held publish and must be woken by the flush or the wait
// for space that follows; now and then the producer flushes and waits until the ring is empty (a flush that forgot the wake it owed would
// leave the consumer asleep until its limit). lend_case below checks passing data on as
// pointers between two rings.
//
// A machine with other work, or a virtual one, can stop any of the test's threads for a while. A woken thread then runs late, which is no
// fault of the ring and is told apart by how the sleep ended (see kLimit). For lend_case a ticker thread, at the test's own priority, notes
// when it was kept waiting; a limit that runs out while it was is not counted (the run says how many were let off).
//
// On macOS before 14.4, or with PS2_QUEUE_SLEEP=1, the rings send no wake-up: the threads sleep a millisecond and look again. There the test
// checks only the messages and their order, with fewer of them, because every handover takes so long.

#include "gs/queue.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <thread>
#include <vector>

using namespace ps2::gs::queue;

namespace {

std::uint8_t pattern(std::uint32_t n, std::uint32_t i) { return static_cast<std::uint8_t>(n * 131u + i * 7u + (i >> 8)); }

std::int64_t now_ms() { return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

// The ticker sleeps 1 ms at a time (about 16 ms on Windows without a finer timer) and keeps the end of its last wait that took over
// kStallMs. stalled_since(t) says whether the test's threads were kept off the processor at some point after t (or are right now).
class Ticker {
public:
    static constexpr std::int64_t kStallMs = 50;
    void start() {
        last_.store(now_ms());
        thread_ = std::thread([this] {
            while (!stop_.load()) {
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
                const std::int64_t t = now_ms();
                if (t - last_.load() > kStallMs) stall_end_.store(t);
                last_.store(t);
            }
        });
    }
    void stop() {
        stop_.store(true);
        thread_.join();
    }
    bool stalled_since(std::int64_t t) const { return stall_end_.load() >= t || now_ms() - last_.load() > kStallMs; }

private:
    std::thread thread_;
    std::atomic<bool> stop_{false};
    std::atomic<std::int64_t> last_{0}, stall_end_{-1};
};
Ticker g_ticker;
// How long a consumer sleeps at most. Whether a wake-up was lost shows in how a sleep ends, not in its length alone: a thread that was woken
// but got no processor time returns late, yet before this limit; one that nobody woke sleeps until the limit. Nothing else may end such a
// sleep first, so the third thread's wake() keeps off while the ring holds work.
constexpr int kLimit = 5000;
const bool g_wakes = [] {
#ifdef __APPLE__
    if (std::getenv("PS2_QUEUE_SLEEP")) return false;
    if (__builtin_available(macOS 14.4, *)) return true;
    return false;
#else
    return true;
#endif
}();
bool ran_out(std::int64_t slept) { return g_wakes && slept >= kLimit - 20; }
std::atomic<std::uint64_t> g_let_off{0};   // limits that ran out while the ticker was kept waiting: not counted

int run(std::size_t capacity, std::uint32_t messages, std::uint32_t seed, std::uint64_t wake_bytes = Ring::kWakeBytes, std::uint32_t flush_every = 16) {
    Ring ring;
    ring.start(capacity);
    ring.set_wake_bytes(wake_bytes);
    std::atomic<bool> done{false};
    std::atomic<std::uint32_t> errors{0};
    std::atomic<std::uint64_t> lost{0}, sleeps{0};
    // A system can stop one thread and let the others run, as a virtual machine or a busy one does. That is no fault of the ring. So only a
    // sleep that ran to its limit counts, and only if its message had been there for long and the producer had not just gone on after a
    // stop of its own. The other long sleeps are reported, not counted.
    std::vector<std::atomic<std::int64_t>> written(65536);
    std::atomic<std::int64_t> went_on{-1};
    std::uint64_t stops = 0, stop_ms = 0, late = 0, slow = 0, slow_ms = 0;

    std::thread consumer([&] {
        std::mt19937 rng(seed * 7 + 1);
        std::uint32_t expect = 0;
        while (expect < messages) {
            Header h;
            const std::uint8_t *payload = nullptr;
            if (!ring.peek(h, payload)) {
                const std::int64_t t0 = now_ms();
                ring.wait_for_work(kLimit);
                sleeps.fetch_add(1);
                if (const std::int64_t t1 = now_ms(); t1 - t0 > 100) {
                    if (!ring.peek(h, payload) || t1 - written[expect % written.size()].load() <= 100 || went_on.load() >= t0) ++late;   // the producer was late
                    else if (!ran_out(t1 - t0)) ++slow, slow_ms = std::max(slow_ms, static_cast<std::uint64_t>(t1 - t0));   // woken, but it ran late
                    else if (static const long most = std::getenv("PS2_STRESS_MOST") ? std::atol(std::getenv("PS2_STRESS_MOST")) : 4; lost.fetch_add(1) + 1 == static_cast<std::uint64_t>(most)) {
                        std::printf("FAIL: the consumer slept to its limit with work posted %ld times (lost wake-ups), at message %u\n", most, expect);
                        std::fflush(stdout);
                        std::_Exit(1);
                    }
                }
                continue;
            }
            const std::uint32_t n = h.arg0, bytes = h.bytes;
            bool ok = n == expect && h.type == static_cast<std::uint32_t>(kGif) + (n % 3) && h.arg1 == (n ^ 0x5A5A5A5Au);
            for (std::uint32_t i = 0; ok && i < bytes; ++i) ok = payload[i] == pattern(n, i);
            if (!ok && errors.fetch_add(1) < 5) std::fprintf(stderr, "wrong message: expected %u, got %u (%u bytes, type %u)\n", expect, n, bytes, h.type);
            ring.pop(h);
            ++expect;
            if (rng() % 4096 == 0) std::this_thread::sleep_for(std::chrono::microseconds(rng() % 3000));   // let the ring fill up
        }
        done.store(true);
    });

    std::thread waker([&] {
        while (!done.load()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(250));
            if (ring.empty()) ring.wake();
        }
    });

    std::mt19937 rng(seed);
    // Now and then a message bigger than a quarter of the ring, up to twice the ring: it must go through the heap copy (Ring::kSpilled)
    // and arrive in order like any other.
    std::vector<std::uint8_t> data(capacity * 2);
    std::uint32_t spilled = 0;
    std::int64_t before = now_ms();
    for (std::uint32_t n = 0; n < messages; ++n) {
        const std::int64_t step = now_ms();
        if (step - before > Ticker::kStallMs) {
            went_on.store(step);
            ++stops, stop_ms = std::max(stop_ms, static_cast<std::uint64_t>(step - before));
        }
        before = step;
        if (rng() % 64 == 0) ring.hold();
        const std::uint32_t r = rng() % 100;
        const bool huge = r == 99 && rng() % 8 == 0;
        const std::uint32_t bytes = r < 10 ? 0 : r < 80 ? rng() % 512 : r < 98 ? rng() % 4096 : huge ? static_cast<std::uint32_t>(capacity / 4 + rng() % (capacity * 7 / 4))
                                                                                      : rng() % static_cast<std::uint32_t>(capacity / 4);
        spilled += 16 + ((bytes + 15) & ~15u) > capacity / 4;
        for (std::uint32_t i = 0; i < bytes; ++i) data[i] = pattern(n, i);
        written[n % written.size()].store(now_ms());
        ring.post(static_cast<Type>(kGif + n % 3), n, n ^ 0x5A5A5A5Au, data.data(), bytes);
        if (rng() % flush_every == 0) ring.flush();
        if (static const long stall = std::getenv("PS2_STRESS_STALL") ? std::atol(std::getenv("PS2_STRESS_STALL")) : 0; stall && n % 300000 == 299999)
            std::this_thread::sleep_for(std::chrono::milliseconds(stall));   // as if the system had stopped only the producer
        if (rng() % 1024 == 0) {
            ring.flush();
            std::this_thread::sleep_for(std::chrono::microseconds(rng() % 200));   // let the consumer go to sleep
        }
        if (rng() % 32768 == 0) {   // the producer runs out of work: after its flush the consumer must finish everything without more posts
            ring.flush();
            std::this_thread::sleep_for(std::chrono::milliseconds(30));
            while (!ring.empty()) std::this_thread::sleep_for(std::chrono::milliseconds(1));   // nothing rescues a consumer left asleep: its limit runs out
        }
    }
    ring.flush();
    consumer.join();
    waker.join();
    std::printf(g_wakes ? "ring %zu KiB, wake after %llu KiB, %u messages (%u through the heap): %u wrong, %llu consumer sleeps, %llu lost wake-ups\n"
                        : "ring %zu KiB, wake after %llu KiB, %u messages (%u through the heap): %u wrong, %llu consumer sleeps\n", capacity >> 10, static_cast<unsigned long long>(wake_bytes >> 10), messages, spilled, errors.load(),
                static_cast<unsigned long long>(sleeps.load()), static_cast<unsigned long long>(lost.load()));
    if (slow) std::printf("  %llu times the consumer was woken but ran late, %llu ms after it went to sleep at most (not counted)\n", static_cast<unsigned long long>(slow), static_cast<unsigned long long>(slow_ms));
    if (stops || late)
        std::printf("  the producer stood still %llu times, %llu ms at most; %llu long sleeps ended with its next step (not counted)\n", static_cast<unsigned long long>(stops), static_cast<unsigned long long>(stop_ms), static_cast<unsigned long long>(late));
    return errors.load() || lost.load() ? 1 : 0;
}

// The case the deferred wake must get right, made on purpose: the consumer is asleep, a held batch reaches Ring::kBatchBytes and is
// published without a wake (less than the wake amount), then the producer flushes with nothing new written and stops. The flush must
// wake the consumer: its sleep must not run to the limit.
int deferred_wake_case() {
    Ring ring;
    ring.start(1u << 20);
    constexpr std::uint32_t kRounds = 200;
    std::atomic<std::uint32_t> got{0}, late{0};
    std::thread consumer([&] {
        while (got.load() < kRounds) {
            Header h;
            const std::uint8_t *payload = nullptr;
            if (!ring.peek(h, payload)) {
                const std::int64_t t0 = now_ms();
                ring.wait_for_work(kLimit);
                if (ran_out(now_ms() - t0) && ring.peek(h, payload)) late.fetch_add(1);
                continue;
            }
            ring.pop(h);
            got.fetch_add(1);
        }
    });
    std::vector<std::uint8_t> data(Ring::kBatchBytes + 4096, 0x5A);
    for (std::uint32_t n = 0; n < kRounds; ++n) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));   // the consumer goes to sleep
        ring.hold();
        ring.post(kGif, n, 0, data.data(), static_cast<std::uint32_t>(data.size()));   // over kBatchBytes: published at once, held
        ring.flush();                                                                   // nothing new: only the owed wake is left
        while (!ring.empty()) std::this_thread::yield();
        if (late.load() == 4) {
            std::printf("FAIL: a flush left the consumer asleep until its limit 4 times, at round %u\n", n);
            std::fflush(stdout);
            std::_Exit(1);
        }
    }
    consumer.join();
    std::printf("deferred wake: %u rounds, %u left asleep after the flush\n", kRounds, late.load());
    return late.load() ? 1 : 0;
}

}  // namespace

// Lending (Ring::lend_into) with three threads, as the vector-unit thread uses it: a producer fills ring A, a middle
// thread reads A and passes each message on into ring B (whole, in pieces, as a copy from its own buffer, or only partly), holding
// batches as that thread does, and a consumer checks every message of B. The pieces that lie in A's message go as pointers, so A must
// keep that space until the consumer has popped them: the producer writes new patterns as soon as A gives space back, so a message
// given back too early shows as wrong bytes. The consumer is sometimes slow (A then keeps more than a quarter of itself and the middle
// thread must wait for the consumer) and the producer sometimes pauses (the middle thread sleeps with messages still kept). Fails on any
// wrong message or when nothing moves for 3 s (a hang, or a sleep that only its time limit ended).
int lend_case(std::size_t cap_a, std::size_t cap_b, std::uint32_t messages, std::uint32_t seed) {
    Ring a, b;
    a.start(cap_a);
    b.start(cap_b);
    std::atomic<std::uint32_t> errors{0}, got{0};
    std::atomic<bool> done{false};
    std::atomic<std::uint64_t> lent{0}, copied{0};

    std::thread middle([&] {
        a.lend_into(b);
        std::mt19937 rng(seed * 3 + 2);
        std::vector<std::uint8_t> own(cap_a);
        std::uint32_t seen = 0;
        while (seen < messages) {
            Header h;
            const std::uint8_t *payload = nullptr;
            b.hold();
            while (a.peek(h, payload)) {
                const std::uint32_t n = h.arg0, bytes = h.bytes, way = rng() % 8;
                // each message of A becomes one or more messages of B: (number, offset) in the arguments, the bytes in the payload
                if (way == 0 && bytes) {   // through a copy of its own (must be copied)
                    std::memcpy(own.data(), payload, bytes);
                    b.post(kGif, n, 0, own.data(), bytes);
                    copied.fetch_add(1, std::memory_order_relaxed);
                } else if (way == 1 && bytes > 64) {   // in three pieces
                    const std::uint32_t c1 = bytes / 3 & ~15u, c2 = bytes * 2 / 3 & ~15u;
                    b.post(kGif, n, 0, payload, c1);
                    b.post(kGif, n, c1, payload + c1, c2 - c1);
                    b.post(kGif, n, c2, payload + c2, bytes - c2);
                } else if (way == 2 && bytes > 32) {   // only its middle
                    b.post(kGif, n, 16, payload + 16, bytes - 32);
                } else {
                    b.post(kGif, n, 0, payload, bytes);
                }
                if (bytes >= Ring::kLendMin && way != 0) lent.fetch_add(1, std::memory_order_relaxed);
                a.pop(h);
                ++seen;
                if (rng() % 16 == 0) {
                    b.flush();
                    b.hold();
                }
            }
            b.flush();
            if (seen < messages) a.wait_for_work(kLimit);
        }
        b.post(kVblank, ~0u, 0, nullptr, 0);   // the end
        b.flush();
    });

    std::thread consumer([&] {
        std::mt19937 rng(seed * 5 + 3);
        for (;;) {
            Header h;
            const std::uint8_t *payload = nullptr;
            if (!b.peek(h, payload)) {
                b.wait_for_work(kLimit);
                continue;
            }
            if (h.type == kVblank) break;
            const std::uint32_t n = h.arg0, off = h.arg1;
            bool ok = h.type == kGif;
            for (std::uint32_t i = 0; ok && i < h.bytes; ++i) ok = payload[i] == pattern(n, off + i);
            if (!ok && errors.fetch_add(1) < 5) std::fprintf(stderr, "lend: wrong bytes in message %u (offset %u, %u bytes)\n", n, off, h.bytes);
            b.pop(h);
            got.store(n, std::memory_order_relaxed);
            if (rng() % 2048 == 0) std::this_thread::sleep_for(std::chrono::microseconds(rng() % 4000));   // let A keep a lot
        }
        done.store(true);
    });

    std::thread watchdog([&] {
        std::uint32_t last = ~0u;
        std::int64_t moved = now_ms();   // when the consumer was last seen to move on
        for (int still = 0; !done.load(); std::this_thread::sleep_for(std::chrono::milliseconds(100))) {
            const std::uint32_t now = got.load();
            still = now == last ? still + 1 : 0;
            if (!still) moved = now_ms();
            last = now;
            if (still == 30 && g_ticker.stalled_since(moved)) {   // the test's threads were kept off the processor: say nothing yet
                g_let_off.fetch_add(1);
                still = 0;
                moved = now_ms();
            }
            if (still == 30) {   // the middle thread sleeps at most kLimit at a time: a stall of 3 s means it slept with work to do
                std::printf("FAIL: lending stood still for 3 s at message %u\n", now);
                std::fflush(stdout);
                std::_Exit(1);
            }
        }
    });

    std::mt19937 rng(seed);
    std::vector<std::uint8_t> data(cap_a / 4);
    for (std::uint32_t n = 0; n < messages; ++n) {
        const std::uint32_t r = rng() % 100;
        const std::uint32_t bytes = r < 10 ? 0 : r < 60 ? rng() % 1024 : r < 95 ? rng() % 8192 : rng() % static_cast<std::uint32_t>(cap_a / 4 - 32);
        for (std::uint32_t i = 0; i < bytes; ++i) data[i] = pattern(n, i);
        a.post(kGif, n, 0, data.data(), bytes);
        if (rng() % 2048 == 0) std::this_thread::sleep_for(std::chrono::microseconds(rng() % 500));   // the middle thread sleeps
    }
    middle.join();
    consumer.join();
    watchdog.join();
    std::printf("lend: rings %zu and %zu KiB, %u messages (%llu passed on as pointers, %llu copied first): %u wrong\n", cap_a >> 10, cap_b >> 10, messages,
                static_cast<unsigned long long>(lent.load()), static_cast<unsigned long long>(copied.load()), errors.load());
    return errors.load() ? 1 : 0;
}

int main() {
    if (!g_wakes) std::printf("the rings send no wake-up here (macOS before 14.4 or PS2_QUEUE_SLEEP): only messages and their order are checked, lost wake-ups are not judged\n");
    g_ticker.start();
    if (const char *e = std::getenv("PS2_STRESS_ROUNDS")) {  // only the two cases with the default wake amount, several times
        int bad = 0;
        for (long n = std::atol(e), i = 0; i < n; ++i) bad += run(64u << 10, 1000000, 1 + 2 * static_cast<std::uint32_t>(i)) + run(256u << 10, 1000000, 2 + 2 * static_cast<std::uint32_t>(i));
        g_ticker.stop();
        std::printf("%llu long sleeps while all threads were kept waiting (not counted)\n%s\n", static_cast<unsigned long long>(g_let_off.load()), bad ? "FAIL" : "PASS");
        return bad ? 1 : 0;
    }
    const std::uint32_t part = g_wakes ? 1 : 8;
    int failed = deferred_wake_case();
    failed |= lend_case(256u << 10, 64u << 10, 400000 / part, 7);
    failed |= lend_case(1u << 20, 256u << 10, 400000 / part, 8);
    failed |= lend_case(256u << 10, 1u << 20, 400000 / part, 9);
    failed |= run(64u << 10, 2000000 / part, 1);
    failed |= run(256u << 10, 2000000 / part, 2);
    failed |= run(1u << 20, 1000000 / part, 3);
    failed |= run(64u << 10, 2000000 / part, 4, 4u << 10, 256);   // held batches that find the consumer asleep and do not wake it
    failed |= run(256u << 10, 2000000 / part, 5, 1u << 10, 256);
    failed |= run(1u << 20, 1000000 / part, 6, 0, 256);            // 0: every held publish wakes, as before
    g_ticker.stop();
    if (g_let_off.load())
        std::printf("%llu time limits ran out while the test's threads were kept off the processor (not counted)\n", static_cast<unsigned long long>(g_let_off.load()));
    std::printf(failed ? "FAIL\n" : "PASS\n");
    return failed;
}
