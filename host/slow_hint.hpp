#pragma once

// When to tell the player about a smaller resolution: the graphics card keeps the game below full speed (slow motion looks like a bug), or the
// picture has more lines than the window shows and a smaller step still fills it. Once for a game, and it only says so: nothing is changed.
// The window feeds in one Sample a second; no window and no game are needed here (tests/slow_hint_test.cpp).

#include <string>

namespace slowhint {

constexpr double kFullSpeed = 0.95;   // from here on the game counts as running at full speed
// The drawing thread stands still for the graphics card for this part of the slow seconds together: the card is the limit. God of War II's
// hall on Intel graphics: 40 to 85 % at 4x, 30 to 60 % at 2x (12 to 79 % in a single second), 0 to 12 % where the processor was the limit.
constexpr double kCardShare = 0.25;
constexpr double kStallSeconds = 3.0; // a second that took this long was a stop (the window was moved, the PC slept), not slow drawing
constexpr int kSeconds = 10;          // that many such seconds in a row
constexpr int kSettleSeconds = 3;     // not looked at after a start, a switch, a state load, a pause
constexpr double kScreenMargin = 1.5; // frames a second: as fast as the screen shows pictures, so the screen may be the limit
constexpr int kSteps[] = {1, 2, 3, 4, 6, 8};  // what F1 offers

// About one second of the run.
struct Sample {
    double seconds = 1.0;      // how long it really was
    double frames = 0;         // the console's frames (TV refreshes) emulated in it
    double full_rate = 59.94;  // the console's frames a second at full speed
    double card_wait = 0;      // seconds the drawing thread waited for the graphics card
    double screen_hz = 0;      // the screen's refresh rate, 0: not known
    int scale = 1;             // the resolution, 1x to 8x
    int lines = 0, shown = 0;  // the lines of the game's picture at 1x, and the lines that the window has for it; 0: not known, or not to be looked at
    bool classic = true;       // the classic renderer draws
    bool may_show = true;      // the window is visible, no menu is open, the speed limit is on
    bool compiling = false;    // code of the game is being compiled: such a second says nothing about the card
};

// What to say: nothing (step 0), or the step to try and why
struct Hint {
    int step = 0;
    bool slow = false;  // the card is too slow; else the picture has more lines than the window
};

inline bool slow(const Sample &s) {
    if (s.seconds <= 0 || s.frames <= 0) return false;
    const double rate = s.frames / s.seconds;
    if (rate >= s.full_rate * kFullSpeed) return false;
    return !(s.screen_hz > 0 && rate >= s.screen_hz - kScreenMargin && rate <= s.screen_hz + kScreenMargin);
}

// How many lines of a window the picture gets. A PS2 picture is never narrower than 4:3, so a tall window has bars above and below it.
inline int shown_lines(int width, int height) { return width > 0 && height > 0 ? (height < width * 3 / 4 ? height : width * 3 / 4) : 0; }

// The smallest step whose picture still has a line for every line of the window, when that is smaller than the one in use; else 0
inline int enough(const Sample &s) {
    if (s.lines <= 0 || s.shown <= 0) return 0;
    for (const int step : kSteps)
        if (step < s.scale && step * s.lines >= s.shown) return step;
    return 0;
}

inline int next_lower(int scale) {
    int lower = 1;
    for (const int step : kSteps)
        if (step < scale) lower = step;
    return lower;
}

class Watch {
public:
    // After a renderer switch, a state load, a pause: count again from the start.
    void reset() {
        settle_ = kSettleSeconds;
        slow_ = more_ = 0;
    }
    // What should be shown now; once at most.
    Hint second(const Sample &s) {
        if (s.scale != scale_ || s.classic != classic_) {
            scale_ = s.scale;
            classic_ = s.classic;
            reset();
        }
        if (told_ || !s.classic || s.scale < 2) return {};
        if (!s.may_show || s.seconds >= kStallSeconds) {
            reset();
            return {};
        }
        if (settle_ > 0) {
            --settle_;
            return {};
        }
        if (s.compiling) {
            slow_ = more_ = 0;
            return {};
        }
        const int fits = enough(s);
        more_ = fits ? more_ + 1 : 0;
        if (slow(s)) last_[slow_++ % kSeconds] = s;  // the last kSeconds slow seconds in a row
        else slow_ = 0;
        Hint hint;
        if (slow_ >= kSeconds) {
            double wait = 0, time = 0;
            for (const Sample &l : last_) wait += l.card_wait, time += l.seconds;
            if (wait >= time * kCardShare) hint = {fits ? fits : next_lower(s.scale), true};
        }
        if (!hint.step && more_ >= kSeconds) hint = {fits, false};
        told_ = hint.step != 0;
        return hint;
    }

private:
    int settle_ = kSettleSeconds, slow_ = 0, more_ = 0, scale_ = 0;
    Sample last_[kSeconds];
    bool classic_ = false, told_ = false;
};

// The line itself, in two rows so that it can be read in a small window. `new_renderer`: the program has it and the menu can switch to it.
inline std::string text(int scale, const Hint &hint, bool new_renderer) {
    const std::string now = std::to_string(scale) + "x", other = std::to_string(hint.step) + "x";
    if (hint.slow) return "The classic renderer is slow at " + now + ".\nPress F1 and try " + other + (new_renderer ? " or the new renderer." : ".");
    return now + " draws more lines than the window shows.\nIf the game is not smooth, try " + other + " in F1.";
}

}  // namespace slowhint
