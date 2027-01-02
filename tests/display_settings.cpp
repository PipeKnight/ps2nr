// VSync, less input lag, the speed display and the window size: values, what counts first, and the lines of the quick menu (host/display_settings.hpp). No window, no game data.
#include "../host/display_settings.hpp"
#include "ps2/intro.hpp"

#include <cstdio>

using namespace display_settings;

int failed = 0;
void check(bool ok, const char *what) {
    if (!ok) ++failed, std::printf("FAILED %s\n", what);
}

int main() {
    const auto hd = offered({1920, 1040}, false), wide = offered({1920, 1040}, true), tiny = offered({400, 300}, false), uhd = offered({3840, 2100}, true);
    check(hd.front() == Size{640, 480} && hd.back() == Size{1280, 960}, "4:3 on a full HD screen: 640x480 to 1280x960");
    check(wide.back() == Size{1706, 960} || wide.back() == Size{1708, 960}, "16:9 on a full HD screen ends at 960 lines");
    check(uhd.back().h == 1800, "a 4K screen with a task bar");
    check(tiny.size() == 1 && tiny[0] == Size{640, 480}, "a tiny screen still has one size");
    for (const auto &list : {hd, wide, uhd})
        for (const Size &s : list) check(s.w % 2 == 0 && s.w <= 3840 && s.h <= 2100, "even widths that fit");
    check(next(hd, {640, 480}, 1) == Size{800, 600} && next(hd, {800, 600}, -1) == Size{640, 480}, "one step up and down");
    check(next(hd, {1280, 960}, 1) == Size{640, 480} && next(hd, {640, 480}, -1) == Size{1280, 960}, "round at the ends");
    check(next(hd, {1000, 700}, 1) == Size{960, 720} && next(hd, {1000, 700}, -1) == Size{800, 600}, "on from a size pulled by hand");
    Size s{1, 1};
    check(parse("1280x960", s) && s == Size{1280, 960} && text(s) == "1280x960", "reads and writes a size");
    for (const char *bad : {"", "big", "1280", "1280x", "100x100", "9000x960", "1280x960p", "-640x480"}) check(!parse(bad, s) && s == Size{1280, 960}, bad);

    Values v;
    std::string problem;
    check(!read("look", "sharp", v, problem) && problem.empty(), "leaves other lines alone");
    check(present_mode("", v).empty() && present_mode("fifo", v) == "fifo", "without a line the program chooses, a word from outside is handed on");
    check(read("vsync", "off", v, problem) && v.vsync == 0 && tears(present_mode("", v)) && present_mode("mailbox", v) == "mailbox", "off, and what comes from outside counts first");
    check(read("vsync", "on", v, problem) && present_mode("", v) == "vsync" && !tears("vsync"), "on is the program's own mode that does not tear");
    Values strict;
    check(read("vsync", "strict", strict, problem) && strict.vsync == kVsyncStrict && present_mode("", strict) == "strict" && !tears("strict") && present_mode("immediate", strict) == "immediate" && problem.empty(), "strict");
    check(next_vsync(kVsyncOff, 1, true, true) == kVsyncOn && next_vsync(kVsyncOn, 1, true, true) == kVsyncStrict && next_vsync(kVsyncStrict, 1, true, true) == kVsyncOff && next_vsync(kVsyncOff, -1, true, true) == kVsyncStrict, "three choices");
    check(next_vsync(kVsyncOn, 1, true, false) == kVsyncOff && next_vsync(kVsyncOff, 1, true, false) == kVsyncOn && next_vsync(kVsyncOn, 1, false, true) == kVsyncStrict && next_vsync(kVsyncStrict, 1, false, true) == kVsyncOn, "two, where the system has no more");
    check(next_vsync(kVsyncOn, 1, false, false) == kVsyncOn && vsync_state(false, kVsyncOn, false) == State::unavailable && vsync_state(false, kVsyncOn, false, true) == State::live && vsync_state(false, kVsyncOff, false) == State::live, "one only: nothing to choose");
    check(strict.resolution_hint && read("resolutionhint", "off", strict, problem) && !strict.resolution_hint && read("resolutionhint", "on", strict, problem) && strict.resolution_hint && problem.empty(), "the hint about the resolution: may come until the file says off");
    check(read("resolutionhint", "maybe", strict, problem) && problem == "resolution_hint is on or off, ignored" && read("vsync", "maybe", strict, problem) && problem == "vsync is off, on or strict, ignored" && strict.vsync == kVsyncStrict, "and their complaints");
    problem.clear();
    check(read("showspeed", "1", v, problem) && v.show_speed && read("windowsize", "800x600", v, problem) && v.window == Size{800, 600} && problem.empty(), "speed and size");
    check(!v.less_lag && picture_queue(v.less_lag) == 2 && read("lesslag", "on", v, problem) && v.less_lag && picture_queue(true) == 0 && problem.empty(), "less lag: off at first, then no picture waits");
    for (const char *name : {"vsync", "lesslag", "showspeed", "windowsize"}) {
        problem.clear();
        check(read(name, "maybe", v, problem) && !problem.empty() && v.vsync == 1 && v.less_lag && v.show_speed && v.window == Size{800, 600}, "an unknown value changes nothing and is reported");
    }
    check(v.hz == 0 && read("hz", "60", v, problem = "") && v.hz == 60 && problem.empty() && read("hz", "59", v, problem) && v.hz == 60 && !problem.empty() && read("hz", "50", v, problem) && v.hz == 50, "pictures a second");
    problem.clear();
    check(!v.skip_intro && read("skipintro", "on", v, problem) && v.skip_intro && problem.empty() && read("skipintro", "maybe", v, problem) && v.skip_intro && problem.rfind("skip_intro is on or off", 0) == 0, "skip the intro films: off at first");
    problem.clear();
    using ps2::intro::chosen;
    check(chosen(true, -1, true) && !chosen(true, -1, false) && chosen(true, 1, false) && !chosen(true, 0, true) && !chosen(false, 1, true), "the run skips them: a word from outside first, then the line, never without an adapter");
    Shown film;
    check(intro_line(film) == "Skip the intro films:  < off >" && std::string(intro_help(film)).size() <= kPageChars, "its line");
    film.skip_intro = true, film.intro_state = State::locked;
    check(intro_line(film) == "Skip the intro films: on" && intro_line(film).size() <= kPageChars, "and when it is set from outside");
    Shown rate;
    rate.sixty_next = true;
    check(rate_line(rate) == "Pictures a second:  < 60 >" && std::string(rate_help(rate)) == "From the next start on.", "another rate waits for the next start");
    rate.rate_state = State::locked;
    check(rate_line(rate) == "Pictures a second: 50" && rate_line(rate).size() <= kPageChars && std::string(rate_help(Shown{})).size() <= kPageChars, "a rate from outside");
    problem.clear();
    check(v.fullscreen == -1 && read("fullscreen", "on", v, problem) && v.fullscreen == 1 && read("fullscreen", "0", v, problem) && v.fullscreen == 0 && problem.empty(), "full screen");
    check(read("fullscreen", "maybe", v, problem) && v.fullscreen == 0 && problem == "fullscreen is on or off, ignored", "full screen with an unknown word");
    problem.clear();
    Values autos = v;
    check(read("vsync", "auto", autos, problem) && read("windowsize", "auto", autos, problem) && autos.vsync == -1 && autos.window == Size{}, "auto is the same as no line");
    const Size own{960, 720}, screen{1920, 1040};
    check(window_at_start("", Values{}, screen, own) == own && window_at_start("", v, screen, own) == Size{800, 600}, "the size at the start: own, keys.ini");
    check(window_at_start("1280x960", v, screen, own) == Size{1280, 960} && window_at_start("huge", v, screen, own) == own, "the size at the start: from outside");
    v.window = {3840, 2160};
    check(window_at_start("", v, screen, own) == own && window_at_start("", v, {}, own) == v.window, "a saved size larger than the screen");
    Shown s2;
    s2.window = own;
    check(vsync_line(s2) == "VSync:  < on >" && lag_line(s2) == "Less input lag:  < off >" && speed_line(s2) == "Show speed:  < off >" && window_line(s2) == "Window size:  < 960x720 >", "lines that can be changed");
    check(std::string(lag_help(s2)) == "Less input lag; can cost speed on slow PCs.", "the price of less lag is beside it");
    check(format_line(kOriginal, State::live) == "Picture format:  < 4:3 >" && format_line(kStretched, State::live) == "Picture format:  < 16:9 stretched >" &&
              format_line(kWideCamera, State::locked) == "Picture format: wide camera" && format_line(kStretched, State::live, true) == "Picture format:  < 16:9 >" &&
              format_line(kOriginal, State::live, false, "as set in the game") == "Picture format:  < as set in the game >", "the lines of the picture format");
    check(next_format(kOriginal, 1, true) == kStretched && next_format(kStretched, 1, true) == kWideCamera && next_format(kWideCamera, 1, true) == kOriginal && next_format(kOriginal, -1, true) == kWideCamera, "three formats with a camera adapter");
    check(next_format(kOriginal, 1, false) == kStretched && next_format(kStretched, 1, false) == kOriginal && next_format(kOriginal, -1, false) == kStretched, "two without");
    s2.vsync_state = vsync_state(false, true, false);
    s2.window_state = State::unavailable;
    check(vsync_line(s2) == "VSync: on" && window_line(s2) == "Window size: 960x720" && std::string(vsync_help(s2)) == "This system offers nothing else.", "lines that cannot, with the reason");
    s2.vsync_state = vsync_state(true, false, true);
    s2.vsync = kVsyncOff;
    s2.window_state = s2.lag_state = State::locked;
    check(vsync_line(s2) == "VSync: off" && lag_line(s2) == "Less input lag: off" && std::string(lag_help(s2)) == "Set at the start, outside this menu.", "locked lines");
    Shown three;
    three.strict_offered = true;
    check(std::string(vsync_help(three)) == "Little delay. If it still tears: strict.", "on, with strict beside it");
    three.vsync = kVsyncStrict;
    check(vsync_line(three) == "VSync:  < strict >" && std::string(vsync_help(three)).size() <= kPageChars, "strict");
    for (const State state : {State::live, State::locked, State::unavailable}) {
        s2.vsync_state = s2.lag_state = s2.window_state = state;
        for (const std::string &l : {vsync_line(s2), lag_line(s2), speed_line(s2), window_line(s2), std::string(vsync_help(s2)), std::string(lag_help(s2)), std::string(speed_help()), std::string(window_help(s2))})
            check(static_cast<int>(l.size()) <= kPageChars, "a line fits on the page");
    }
    std::printf(failed ? "%d checks FAILED\n" : "display settings: all checks passed\n", failed);
    return failed != 0;
}
