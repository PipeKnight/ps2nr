// Two faults on purpose. tests/suite.py --sanitized runs this first: a build in which they stay unseen proves nothing about the other tests.
//   ps2sanitizertest none      no fault
//   ps2sanitizertest read      the engine's own inflate_raw() is told that 20 bytes are 4096 and reads past them: AddressSanitizer has to see
//                              it inside the engine library, not only in the tests
//   ps2sanitizertest overflow  a signed sum that does not fit: UBSan has to see it, and the program still ends with 0
#include "ps2/inflate.hpp"

#include <climits>
#include <cstdio>
#include <cstring>
#include <memory>

int main(int argc, char **argv) {
    const char *fault = argc > 1 ? argv[1] : "none";
    if (!std::strcmp(fault, "overflow")) {
        volatile int large = INT_MAX;
        const int sum = large + argc;
        std::printf("overflow: %d\n", sum);
        return 0;
    }
    constexpr std::size_t kSize = 20;
    const std::unique_ptr<std::uint8_t[]> packed(new std::uint8_t[kSize]);
    for (std::size_t i = 0; i < kSize; ++i) packed[i] = i % 5 < 3 ? 0x00 : 0xFF;  // four empty stored blocks, none of them the last
    std::uint8_t out[16];
    std::size_t produced = 0;
    const char *error = nullptr;
    const bool ok = ps2::inflate_raw(packed.get(), std::strcmp(fault, "read") ? kSize : 4096, out, sizeof out, &produced, &error);
    std::printf("%s: %s\n", fault, ok ? "unpacked" : error ? error : "refused");
    return 0;
}
