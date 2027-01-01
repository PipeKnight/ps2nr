#pragma once
// "Skip the intro films", a wish of players. Off at first. How a film is skipped only the game can say: ps2/intro_game.hpp, its adapter.
// PS2_SKIP_INTRO=1 or 0 counts for one run; otherwise the line skip_intro of keys.ini does, which F1 and the start window write.
#include <atomic>
#include <string>

#include "ps2/os.hpp"

namespace ps2::intro {
inline std::atomic<bool> kept{false};  // what keys.ini said at the start of this run

// 1 or 0 from PS2_SKIP_INTRO, -1 without it
inline int from_outside() {
    const std::string word = os::env("PS2_SKIP_INTRO");
    return word.empty() ? -1 : word != "0" && word != "off";
}
inline bool chosen(bool adapter, int outside, bool line) { return adapter && (outside < 0 ? line : outside == 1); }
}  // namespace ps2::intro

#include "ps2/intro_game.hpp"

namespace ps2::intro {
// For the adapter: whether this run skips them. The same answer for the whole run.
inline bool wanted() {
    static const int outside = from_outside();
    return chosen(game::adapter, outside, kept.load(std::memory_order_relaxed));
}
}  // namespace ps2::intro
