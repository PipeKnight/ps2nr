// VSync, less input lag, the speed display and the window size: their values, what counts first, and what the quick menu says about them.
// Only rules here, no window and no SDL (tests/display_settings.cpp); host/window.cpp applies them. Order: the environment word or the command line
// (then the line in the menu is locked), the line in keys.ini, the program's own choice.
#pragma once

#include <cstdio>
#include <string>
#include <vector>

namespace display_settings {

struct Size {
    int w = 0, h = 0;
    bool operator==(const Size &o) const { return w == o.w && h == o.h; }
    bool operator!=(const Size &o) const { return !(*this == o); }
};

constexpr Size kSmallest{320, 240}, kLargest{7680, 4320};  // the limits of PS2_WINDOW_SIZE

inline std::string text(Size s) { return std::to_string(s.w) + "x" + std::to_string(s.h); }

// "1280x960"; false, and nothing changed, for anything else
inline bool parse(const std::string &word, Size &out) {
    Size s;
    char tail = 0;
    if (std::sscanf(word.c_str(), "%4dx%4d%c", &s.w, &s.h, &tail) != 2 || s.w < kSmallest.w || s.w > kLargest.w || s.h < kSmallest.h || s.h > kLargest.h) return false;
    out = s;
    return true;
}

// room: what the screen has for the inside of a window (without the task bar and the window's own frame). The smallest size is always there.
inline std::vector<Size> offered(Size room, bool wide) {
    std::vector<Size> list;
    for (const int h : {480, 600, 720, 960, 1080, 1200, 1440, 1800, 2160}) {
        const Size s{wide ? (h * 16 / 9 + 1) / 2 * 2 : h * 4 / 3, h};
        if (list.empty() || (s.w <= room.w && s.h <= room.h)) list.push_back(s);
    }
    return list;
}

// The next larger (step 1) or smaller (-1) one, round at the ends. A window pulled to another size goes on from there.
inline Size next(const std::vector<Size> &list, Size now, int step) {
    if (list.empty()) return now;
    if (step > 0) {
        for (const Size &s : list)
            if (s.h > now.h || (s.h == now.h && s.w > now.w)) return s;
        return list.front();
    }
    for (auto s = list.rbegin(); s != list.rend(); ++s)
        if (s->h < now.h || (s->h == now.h && s->w < now.w)) return *s;
    return list.back();
}

// The shape of the picture: as the game has it, the whole picture at 16:9, or the game's own camera made wider (only with an adapter,
// ps2/wide_game.hpp). In keys.ini and PS2_PICTURE_FORMAT: 4:3, 16:9 and wide.
enum Format { kOriginal, kStretched, kWideCamera, kFormats };
inline constexpr const char *kFormatWords[kFormats] = {"4:3", "16:9", "wide"};
inline bool parse_format(const std::string &word, int &out) {
    for (int i = 0; i < kFormats; ++i)
        if (word == kFormatWords[i]) return out = i, true;
    return false;
}
// The next one (step 1) or the one before (-1), round at the ends
inline int next_format(int now, int step, bool camera) {
    const int count = camera ? kFormats : kWideCamera;
    return (now + (step < 0 ? count - 1 : 1)) % count;
}

// VSync. Off: shown at once, it may tear. On: no tearing and little delay, in the mode that the start chose (Mailbox where the system has it).
// Strict: every picture waits its turn (Fifo), for a system that tears all the same. In keys.ini: off, on and strict.
enum Vsync { kVsyncOff, kVsyncOn, kVsyncStrict };
inline constexpr const char *kVsyncWords[] = {"off", "on", "strict"};
// The next one (step 1) or the one before (-1) among those that the system has, round at the ends. On is always there.
inline int next_vsync(int now, int step, bool off_offered, bool strict_offered) {
    for (int i = 0; i < 3; ++i) {
        now = (now + (step < 0 ? 2 : 1)) % 3;
        if (now == kVsyncOn || (now == kVsyncOff ? off_offered : strict_offered)) break;
    }
    return now;
}

// What keys.ini says. The start values are the program's own choice.
struct Values {
    int hz = 0;               // 50 or 60 pictures a second in a game that can do both, 0 no line
    int vsync = -1;           // one of Vsync, -1 no line
    int fullscreen = -1;      // 1 on, 0 off, -1 no line
    bool less_lag = false, show_speed = false, skip_intro = false;
    bool resolution_hint = true;  // the one hint about a smaller resolution (slow_hint.hpp) may still come
    Size window;              // 0x0: no line
};

// One line of keys.ini, name and value without blanks and in small letters. False: not one of ours. `problem` says what is wrong with the value,
// which is then left alone here and in the file. "auto" (R: Racing Evolution's word) is the same as no line.
inline bool read(const std::string &name, const std::string &value, Values &v, std::string &problem) {
    if (name == "windowsize") {
        if (value == "auto") v.window = {};
        else if (!parse(value, v.window)) problem = "window_size is a size such as 1280x960, ignored";
        return true;
    }
    if (name == "hz") {
        if (value == "50" || value == "60") v.hz = value == "60" ? 60 : 50;
        else problem = "hz is 50 or 60, ignored";
        return true;
    }
    if (name != "vsync" && name != "fullscreen" && name != "lesslag" && name != "showspeed" && name != "skipintro" && name != "resolutionhint") return false;
    if (name == "vsync" && (value == "auto" || value == "strict")) {
        v.vsync = value == "auto" ? -1 : kVsyncStrict;
        return true;
    }
    const bool on = value == "on" || value == "1", off = value == "off" || value == "0";
    if (!on && !off) problem = name == "vsync" ? "vsync is off, on or strict, ignored" : (name == "fullscreen" ? "fullscreen" : name == "lesslag" ? "less_lag" : name == "skipintro" ? "skip_intro" : name == "resolutionhint" ? "resolution_hint" : "show_speed") + std::string(" is on or off, ignored");
    else if (name == "vsync") v.vsync = on;
    else if (name == "fullscreen") v.fullscreen = on;
    else if (name == "lesslag") v.less_lag = on;
    else if (name == "skipintro") v.skip_intro = on;
    else if (name == "resolutionhint") v.resolution_hint = on;
    else v.show_speed = on;
    return true;
}

inline const char *word(bool on) { return on ? "on" : "off"; }

// PS2_PRESENT_MODE for the start, "" for the program's own choice. "vsync" is the mode that the program itself takes among those that do not tear,
// "strict" is Fifo, and the menu can still go back to "on".
inline std::string present_mode(const std::string &from_outside, const Values &v) {
    return !from_outside.empty() || v.vsync < 0 ? from_outside : v.vsync == kVsyncStrict ? "strict" : v.vsync ? "vsync" : "immediate";
}
inline bool tears(const std::string &present_mode) { return present_mode == "immediate"; }

// The size of a new window: one from outside as it is, one from keys.ini only when the screen has room for it (screen 0x0: not known).
inline Size window_at_start(const std::string &from_outside, const Values &v, Size screen, Size own) {
    if (!from_outside.empty()) parse(from_outside, own);
    else if (v.window.w && (!screen.w || (v.window.w <= screen.w && v.window.h <= screen.h))) own = v.window;
    return own;
}

// How many pictures may wait to be drawn while the game goes on (PS2_PICTURE_QUEUE). Each one is a picture between a press and the screen when
// drawing is slower than the game; without any the game waits for every picture, which can cost speed.
constexpr int kUsualQueue = 2, kShortQueue = 0;
inline int picture_queue(bool less_lag) { return less_lag ? kShortQueue : kUsualQueue; }

// The lines of the "Display settings" page and the help below them, each at most kPageChars letters
enum class State { live, locked, unavailable };  // locked: set from outside for this run
struct Shown {
    int vsync = kVsyncOn;
    bool strict_offered = false, less_lag = false, show_speed = false, skip_intro = false;
    Size window;
    State vsync_state = State::live, lag_state = State::live, window_state = State::live, rate_state = State::live, intro_state = State::live;
    bool sixty_now = false, sixty_next = false;
};
constexpr int kPageChars = 48;

inline State vsync_state(bool from_outside, int now, bool off_offered, bool strict_offered = false) {
    return from_outside ? State::locked : next_vsync(now, 1, off_offered, strict_offered) == now ? State::unavailable : State::live;
}

inline std::string line(const char *name, const std::string &value, State state) {
    return std::string(name) + (state == State::live ? ":  < " + value + " >" : ": " + value);
}
inline std::string vsync_line(const Shown &s) { return line("VSync", kVsyncWords[s.vsync], s.vsync_state); }
inline std::string lag_line(const Shown &s) { return line("Less input lag", word(s.less_lag), s.lag_state); }
inline std::string speed_line(const Shown &s) { return line("Show speed", word(s.show_speed), State::live); }
// real: the game itself draws a 16:9 picture then (its patch or its own option), so nothing is stretched
inline std::string format_line(int format, State state, bool real = false, const char *original = "4:3") {
    return line("Picture format", format == kOriginal ? original : format == kWideCamera ? "wide camera" : real ? "16:9" : "16:9 stretched", state);
}
inline std::string window_line(const Shown &s) { return line("Window size", text(s.window), s.window_state); }

inline std::string rate_line(const Shown &s) { return line("Pictures a second", s.rate_state == State::locked ? (s.sixty_now ? "60" : "50") : s.sixty_next ? "60" : "50", s.rate_state); }
inline std::string intro_line(const Shown &s) { return line("Skip the intro films", word(s.skip_intro), s.intro_state); }

inline const char *help(State state, const char *live, const char *unavailable = "") {
    return state == State::live ? live : state == State::locked ? "Set at the start, outside this menu." : unavailable;
}
inline const char *vsync_help(const Shown &s) { return help(s.vsync_state, s.vsync == kVsyncStrict ? "Every picture waits its turn: some more delay." : s.vsync && s.strict_offered ? "Little delay. If it still tears: strict." : "Off: less delay, but the picture may tear.", "This system offers nothing else."); }
inline const char *lag_help(const Shown &s) { return help(s.lag_state, "Less input lag; can cost speed on slow PCs."); }
inline const char *speed_help() { return "Pictures a second in the corner: now / full."; }
inline const char *rate_help(const Shown &s) { return help(s.rate_state, s.sixty_now != s.sixty_next ? "From the next start on." : "50 as on the disc. A change needs a new start."); }
inline const char *intro_help(const Shown &s) { return help(s.intro_state, "Counts from the next start on."); }
inline const char *window_help(const Shown &s) { return help(s.window_state, "It changes at once.", "Only when the game does not fill the screen."); }

}  // namespace display_settings
