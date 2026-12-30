// The look-up of shared texture decodes (runtime/src/gs/gpu/decode_index.hpp) against the linear search it replaced. No game needed:
// ninja ps2decodeindextest
#include "gs/gpu/decode_index.hpp"

#include <cstdio>
#include <random>

int main() {
    using ps2::gs::gpu::DecodeIndex;
    constexpr std::size_t kStride = 28;
    std::mt19937 rng(1);
    DecodeIndex index;  // one for all batches, as in the renderer
    std::uint64_t shared = 0, total = 0;
    for (int batch = 0; batch < 2000; ++batch) {
        const std::uint32_t setups = rng() % (batch % 10 ? 40 : 900), variety = 1 + rng() % 6;
        std::vector<std::uint32_t> words(setups * kStride);
        for (std::uint32_t &w : words) w = rng() % variety;  // few values: many equal textures
        for (std::uint32_t i = 0; i < setups; ++i) {
            words[i * kStride] = rng();
            for (std::size_t k = 0; k + 1 < std::size(DecodeIndex::kKeys); ++k)
                if (rng() % 3) words[i * kStride + DecodeIndex::kKeys[k]] = 7;
        }
        std::vector<std::uint32_t> known;
        index.reset(setups);
        for (std::uint32_t i = 0; i < setups; ++i) {
            const std::uint32_t *w = words.data() + i * kStride;
            std::uint32_t want = DecodeIndex::kNone;
            for (std::uint32_t at : known)
                if (DecodeIndex::same(words.data() + at * kStride, w)) { want = at; break; }
            const std::uint32_t got = index.find(words.data(), kStride, w);
            if (got != want) {
                std::printf("batch %d setup %u: %u instead of %u\n", batch, i, got, want);
                return 1;
            }
            ++total;
            shared += want != DecodeIndex::kNone;
            if (want == DecodeIndex::kNone && rng() % 4) {  // some textures are not decoded and are asked for again
                known.push_back(i);
                index.add(words.data(), kStride, i);
            }
        }
    }
    std::printf("decode index: %llu set-ups, %llu shared, 0 differences\n", static_cast<unsigned long long>(total), static_cast<unsigned long long>(shared));
    return shared && shared < total ? 0 : 1;
}
