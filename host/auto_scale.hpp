#pragma once
#include <algorithm>
#include <array>
#include <cmath>

// Use independent one-second windows. Ignore loading stalls and pauses.
// A single downward step per launch avoids repeated VRAM reallocations.
class AutoScale {
    std::array<double, 256> samples{};
    unsigned count = 0, slow = 0;
    double elapsed = 0;
public:
    bool enabled = false;
    bool observe(double ms, bool pal) {
        if (!enabled) return false;
        if (!(ms > 0 && ms <= 100) || count == samples.size()) {
            elapsed = count = slow = 0;
            return false;
        }
        samples[count++] = ms;
        elapsed += ms;
        if (elapsed < 1000) return false;
        std::sort(samples.begin(), samples.begin() + count);
        const double median = (samples[(count - 1) / 2] + samples[count / 2]) * 0.5;
        slow = median > 1030.0 / (pal ? 50 : 60) ? slow + 1 : 0;
        elapsed = count = 0;
        if (slow < 2) return false;
        enabled = false;
        return true;
    }
};
