#pragma once

// How the left stick and the triggers of a controller feel: their values, the lines in keys.ini, what the quick menu says about them, and the sums.
// Only rules here, no window and no SDL (tests/analog_feel.cpp).
//
// The stick of the console was loose, so many games do nothing for the first part of its way and raise the rest to a power. On a controller of
// today that feels like a hole in the middle. PS2_PAD_STICK_CURVE=<dead>,<power> says what the game does to the left and right of the left stick:
// it ignores the first <dead> of 127 steps and raises the rest to <power>. Both numbers have to be measured for each game. Only with them the menu
// offers the stick's lines, and the player can choose
//   stick_dead_zone  the part of the way that does nothing, 0 to 30 %, instead of the game's own
//   stick_response   0 % the game's own curve, 100 % in proportion to the stick
//   trigger_start, trigger_end  where a trigger begins to press and where it is fully pressed, in % of its way
// Without these lines everything is passed on as before. The keyboard, the mouse and the wheel layout stay as they are. The older line left_stick
// (original, small, direct) still counts for a stick value that has no line of its own.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>

#include "ps2/os.hpp"

namespace analog_feel {

struct Curve {
    double dead = 0, power = 1;
    bool known = false;
};

inline Curve parse(const std::string &spec) {
    Curve c;
    char more = 0;
    if (std::sscanf(spec.c_str(), "%lf,%lf%c", &c.dead, &c.power, &more) == 2 && c.dead >= 0 && c.dead <= 100 && c.power >= 1 && c.power <= 4) {
        c.known = true;
        return c;
    }
    return {};
}

inline const Curve &game() {
    static const Curve curve = [] {
        const std::string spec = ps2::os::env("PS2_PAD_STICK_CURVE");
        const Curve c = parse(spec);
        if (!spec.empty() && !c.known) std::fprintf(stderr, "[pad] PS2_PAD_STICK_CURVE=%s is not <dead 0 to 100>,<power 1 to 4>; ignored\n", spec.c_str());
        return c;
    }();
    return curve;
}

constexpr int kOwn = -1;  // dead zone: the game's own

struct Settings {
    int dead = kOwn, response = 0, start = 0, end = 100;
    bool operator==(const Settings &) const = default;
};

inline Settings now;  // what the player chose

enum Preset { original, small_zone, direct, kPresets };

inline Settings with_preset(Settings s, int preset) {
    s.dead = preset == small_zone ? 8 : preset == direct ? 3 : kOwn;
    s.response = preset == direct ? 100 : 0;
    return s;
}
inline int preset_of(const Settings &s) {  // kPresets: none of them
    for (int i = 0; i < kPresets; ++i)
        if (with_preset(s, i) == s) return i;
    return kPresets;
}

// The byte for the game (128 is the middle) from the byte of the controller's stick.
inline std::uint8_t steer(std::uint8_t x, const Curve &c, const Settings &s) {
    if (!c.known || (s.dead == kOwn && !s.response) || x == 128) return x;
    const double span = x > 128 ? 127 : 128, dead = c.dead / 127, rest = s.dead == kOwn ? dead : s.dead / 100.0, way = (std::abs(x - 128) / span - rest) / (1 - rest);
    if (way <= 0) return 128;
    const double wanted = std::pow(c.power, 1 - s.response / 100.0);  // the power that the player shall feel
    const double stick = dead + (1 - dead) * std::pow(way, wanted / c.power);
    return static_cast<std::uint8_t>(128 + std::lround(std::copysign(std::min(stick, 1.0) * span, x - 128)));
}
inline std::uint8_t steer(std::uint8_t x) { return steer(x, game(), now); }

// The pressure, 1 to 255, from the way of a trigger, 0 to 32767; 0: not pressed.
inline std::uint8_t press(int way, const Settings &s) {
    if (way <= 2000) return 0;
    if (s.start || s.end != 100) {
        way = static_cast<int>(std::lround((way / 32767.0 - s.start / 100.0) / ((s.end - s.start) / 100.0) * 32767.0));
        if (way <= 0) return 0;
        way = std::clamp(way, 129, 32767);  // the lightest press is 1
    }
    return static_cast<std::uint8_t>((way * 255 + 16383) / 32767);
}
inline std::uint8_t press(int way) { return press(way, now); }

// --- keys.ini ---

struct Lines {  // what the file says; -2: no line
    int preset = -2, dead = -2, response = -2, start = -2, end = -2;
    Settings settings() const {
        Settings s = with_preset({}, preset);
        if (dead != -2) s.dead = dead;
        if (response != -2) s.response = response;
        if (start != -2) s.start = start;
        if (end != -2) s.end = end;
        return s;
    }
};

inline const char *preset_word(int i) {
    static const char *const kWords[] = {"original", "small", "direct"};
    return kWords[i >= 0 && i < kPresets ? i : 0];
}

// One line of keys.ini, name and value in small letters, the name without its underscores. False: not one of ours. `problem` says what is wrong with the value.
inline bool read(const std::string &name, const std::string &value, Lines &l, std::string &problem) {
    if (name == "leftstick") {
        for (int i = 0; i < kPresets; ++i)
            if (value == preset_word(i)) return l.preset = i, true;
        problem = "left_stick is original, small or direct, ignored";
        return true;
    }
    const struct {
        const char *name, *shown;
        int least, most;
        int *to;
    } kinds[] = {{"stickdeadzone", "stick_dead_zone is original or 0 to 30 (percent), ignored", 0, 30, &l.dead},
                 {"stickresponse", "stick_response is 0 to 100 (percent), ignored", 0, 100, &l.response},
                 {"triggerstart", "trigger_start is 0 to 50 (percent), ignored", 0, 50, &l.start},
                 {"triggerend", "trigger_end is 60 to 100 (percent), ignored", 60, 100, &l.end}};
    for (const auto &k : kinds) {
        if (name != k.name) continue;
        int n = 0;
        char more = 0;
        if (k.to == &l.dead && value == "original") *k.to = kOwn;
        else if (std::sscanf(value.c_str(), "%d%c", &n, &more) == 1 && n >= k.least && n <= k.most) *k.to = n;
        else problem = k.shown;
        return true;
    }
    return false;
}

inline std::string dead_line(const Settings &s) { return "stick_dead_zone = " + (s.dead == kOwn ? std::string("original") : std::to_string(s.dead)); }
inline std::string response_line(const Settings &s) { return "stick_response = " + std::to_string(s.response); }
inline std::string start_line(const Settings &s) { return "trigger_start = " + std::to_string(s.start); }
inline std::string end_line(const Settings &s) { return "trigger_end = " + std::to_string(s.end); }

// --- the quick menu ---

enum class Line { preset, dead, response, start, end };

inline int own_dead(const Curve &c) { return static_cast<int>(std::lround(c.dead / 127 * 100)); }

inline Settings step(Settings s, Line line, int by, const Curve &c) {
    const auto to = [by](int from, int size, int least, int most) {  // the next multiple of size
        const int n = by > 0 ? (from / size + 1) * size : (from + size - 1) / size * size - size;
        return std::clamp(n, least, most);
    };
    switch (line) {
    case Line::preset: {
        const int p = preset_of(s);
        return with_preset(s, p == kPresets ? (by > 0 ? 0 : kPresets - 1) : (p + by + kPresets) % kPresets);
    }
    case Line::dead: s.dead = to(s.dead == kOwn ? own_dead(c) : s.dead, 2, 0, 30); break;
    case Line::response: s.response = to(s.response, 10, 0, 100); break;
    case Line::start: s.start = to(s.start, 5, 0, 50); break;
    case Line::end: s.end = to(s.end, 5, 60, 100); break;
    }
    return s;
}

inline const char *help(Line line) {
    static const char *const kHelp[] = {"As the game has it, or with less of a hole.", "The part of the way that does nothing.", "0 % as the game has it, 100 % in proportion.",
                                        "So far a trigger does nothing.", "From here on a trigger is fully pressed."};
    return kHelp[static_cast<int>(line)];
}

struct Text {
    std::string text;
    int bar = -1;  // 0 to 100, how far the bar is filled; -1: no bar
};

inline Text text(const Settings &s, Line line, const Curve &c) {
    static const char *const kNames[] = {"original", "small dead zone", "direct", "your own"};
    const auto percent = [](const char *name, int n) { return std::string(name) + ":  < " + std::to_string(n) + " % >"; };
    const int dead = s.dead == kOwn ? own_dead(c) : s.dead;
    switch (line) {
    case Line::preset: return {std::string("Left stick:  < ") + kNames[preset_of(s)] + " >"};
    case Line::dead: return {percent("Dead zone", dead) + (s.dead == kOwn ? " the game's" : ""), dead * 100 / 30};
    case Line::response: return {percent("Response", s.response) + (s.response == 0 ? " the game's" : s.response == 100 ? " direct" : ""), s.response};
    case Line::start: return {percent("Triggers begin at", s.start), s.start};
    case Line::end: return {percent("Triggers full at", s.end), s.end};
    }
    return {};
}

}  // namespace analog_feel
