// A relocatable module (SNR2 or xff2 header) found by the backwards header scan must answer for a missing entry the same way on the
// first lookup as on every later one. And of several images of one code window, the one in memory serves it, whatever was there before.
// No game needed: ninja ps2dispatchmoduletest.
#include "ps2/generated.hpp"
#include "ps2/system.hpp"

#include <cstdio>
#include <cstring>
#include <vector>

namespace ps2 { void invalidate_window_instances(); }

namespace {
int g_calls = 0;
int g_calls_entry_zero = 0;
void unit_fn(ps2::Cpu &c, std::uint32_t entry, std::uint32_t) {
    ++g_calls;
    if (!entry) ++g_calls_entry_zero;
    ps2::set32(c.r[2], entry);
    c.pc = c.r[31].w[0];
}

constexpr std::uint32_t kBase = 0x01000000;
constexpr std::uint32_t kSize = 0x100;
constexpr std::uint32_t kKnown = 0x40, kHole = 0x48;   // the entry at +0x40 exists, +0x48 is inside that function but has no entry
std::uint16_t g_entries[kSize / 4];
std::uint32_t g_checks[8];
ps2::UnitInfo g_unit{0, kSize, unit_fn, g_entries};

int g_failed = 0;
void check(bool ok, const char *what, const char *format) {
    std::printf("  %s %s: %s\n", ok ? "ok  " : "FAIL", format, what);
    if (!ok) ++g_failed;
}

void run(const char *format, std::uint32_t magic, std::uint32_t size_at) {
    std::memset(ps2::g_ram + kBase, 0, kSize);
    std::memcpy(ps2::g_ram + kBase, &magic, 4);
    const std::uint32_t size = kSize;
    std::memcpy(ps2::g_ram + kBase + size_at, &size, 4);
    const std::uint32_t code = 0x03E00008;   // jr ra, so the "code" is not all zero
    std::memcpy(ps2::g_ram + kBase + kKnown, &code, 4);
    std::memset(g_entries, 0, sizeof g_entries);
    g_entries[kKnown / 4] = 1;
    g_checks[0] = 0;       g_checks[1] = magic;
    g_checks[2] = kKnown;  g_checks[3] = code;
    const ps2::ModuleInfo module{"synthetic", 0, kSize, g_checks, 2, &g_unit, 1};
    const ps2::UnitInfo none{};

    // cold, the entry exists
    ps2::register_units(&none, 0);
    ps2::register_modules(&module, 1);
    check(ps2::has_code(kBase + kKnown), "cold lookup of a known entry has code", format);
    check(ps2::has_code(kBase + kKnown), "warm lookup of a known entry has code", format);

    // cold, the hole: the first lookup is the one that finds the module
    ps2::register_modules(&module, 1);
    const bool cold = ps2::has_code(kBase + kHole);
    const bool warm = ps2::has_code(kBase + kHole);
    check(!cold, "cold lookup of a missing entry says no", format);
    check(!warm, "warm lookup of a missing entry says no", format);

    // the hole through dispatch, cold: it must take the miss path, not call the unit with entry 0
    ps2::register_modules(&module, 1);
    g_calls = g_calls_entry_zero = 0;
    ps2::Cpu c{};
    c.pc = kBase + kHole;
    c.r[31].w[0] = 0x00100000;
    ps2::dispatch(c, 0, 0);
    check(g_calls == 0 && g_calls_entry_zero == 0, "cold dispatch into the hole does not run the unit", format);
    check(c.pc == ((kBase + kHole) | ps2::kUnwind), "cold dispatch into the hole takes the miss path (nothing translates it, the call unwinds)", format);

    // the known entry through dispatch, cold: runs the unit with its entry number
    ps2::register_modules(&module, 1);
    g_calls = g_calls_entry_zero = 0;
    ps2::Cpu d{};
    d.pc = kBase + kKnown;
    d.r[31].w[0] = 0x00100000;
    ps2::dispatch(d, 0, 0);
    check(g_calls == 1 && g_calls_entry_zero == 0 && d.r[2].w[0] == 1, "cold dispatch to the known entry runs the unit with entry 1", format);
}

// A window that the game fills with one of two programs, which differ in a single word far behind
int g_served = 0;
void serve(ps2::Cpu &c, int which) { g_served = which, c.pc = c.r[31].w[0]; }
void first_fn(ps2::Cpu &c, std::uint32_t, std::uint32_t) { serve(c, 1); }
void second_fn(ps2::Cpu &c, std::uint32_t, std::uint32_t) { serve(c, 2); }

void window() {
    constexpr std::uint32_t base = 0x01100000, words = 3000, far_word = 2000;
    static std::uint16_t entries[words];
    entries[4] = 1;
    std::vector<std::uint32_t> first, second;
    const auto word = [](std::uint32_t k) { return 0x24020000u + k; };
    for (std::uint32_t k = 0; k < words; ++k) {
        first.insert(first.end(), {4 * k, word(k)});
        second.insert(second.end(), {4 * k, word(k) + (k == far_word)});
    }
    const ps2::UnitInfo none{}, units[] = {{0, words * 4, first_fn, entries}, {0, words * 4, second_fn, entries}};
    const ps2::ModuleInfo modules[] = {{"first", base, words * 4, first.data(), words, &units[0], 1}, {"second", base, words * 4, second.data(), words, &units[1], 1}};
    ps2::register_units(&none, 0);
    ps2::register_modules(modules, 2);
    const auto put = [&](std::uint32_t k, std::uint32_t value) { std::memcpy(ps2::g_ram + base + 4 * k, &value, 4); };
    const auto serves = [&] {
        ps2::invalidate_window_instances();  // as when the game says that it has written code
        g_served = 0;
        ps2::Cpu c{};
        c.pc = base + 16;
        c.r[31].w[0] = 0x00100000;
        ps2::dispatch(c, 0, 0);
        return g_served;
    };
    for (std::uint32_t k = 0; k < words; ++k) put(k, word(k));
    check(serves() == 1, "the first program is known", "window");
    put(far_word, word(far_word) + 1);
    check(serves() == 2 && serves() == 2, "the second one, which differs in one word", "window");
    put(3, 0);
    check(serves() == 0 && serves() == 0, "neither, when another word differs too", "window");
    put(far_word, word(far_word));
    check(serves() == 0, "nor when the first difference is gone and the other one is left", "window");
    put(3, word(3));
    check(serves() == 1, "and the first again when it is whole", "window");
    put(words - 1, 0);
    check(serves() == 0, "the last word counts too", "window");
    put(words - 1, word(words - 1)), put(far_word, word(far_word) + 1);
    check(serves() == 2, "and the second again", "window");
    ps2::register_modules(modules, 1);
    check(serves() == 0, "a module that is gone serves nothing", "window");
}
}

int main() {
    std::printf("relocatable module lookup, missing entry:\n");
    run("SNR2", 0x32524E53u, 0x2C);
    run("xff2", 0x32666678u, 0x14);
    window();
    if (g_failed) {
        std::printf("dispatch module entry: %d checks FAILED\n", g_failed);
        return 1;
    }
    std::printf("dispatch module entry: PASS\n");
    return 0;
}
