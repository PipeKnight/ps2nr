// The decision of host/slow_hint.hpp with made-up runs, and its line in the window's note panel. No window, no game.
#include "slow_hint.hpp"
#include "quickmenu.hpp"

#include <cstdio>

using slowhint::Hint;
using slowhint::Sample;
using slowhint::Watch;

namespace {

int g_checks = 0, g_failed = 0;

void check(bool ok, const char *what) {
    ++g_checks;
    if (!ok) {
        ++g_failed;
        std::printf("FAIL: %s\n", what);
    }
}

Sample sample(double rate, double card_wait, int scale = 4) {
    Sample s;
    s.frames = rate;
    s.card_wait = card_wait;
    s.scale = scale;
    return s;
}

// `n` such seconds; how often the line came
int run(Watch &w, const Sample &s, int n) {
    int said = 0;
    for (int i = 0; i < n; ++i) said += w.second(s).step != 0;
    return said;
}

int fresh(const Sample &s, int n = 60) {
    Watch w;
    return run(w, s, n);
}

}  // namespace

int main() {
    const Sample slow = sample(20, 0.8), full = sample(59.94, 0.1);
    const int soonest = slowhint::kSettleSeconds + slowhint::kSeconds;
    check(fresh(slow) == 1, "slow by the card: once in a minute, not again");
    check(fresh(slow, soonest - 1) == 0 && fresh(slow, soonest) == 1, "it takes ten seconds");
    check(fresh(sample(51, 0.6)) == 1, "51 of 60, as in the report");
    check(fresh(sample(30, 0.02)) == 0, "slow by the processor");
    check(fresh(full) == 0, "full speed");
    check(fresh(sample(59.94, 0.9)) == 0, "full speed with a busy card");

    // exactly at the limits
    check(!slowhint::slow(sample(59.94 * slowhint::kFullSpeed, 0.9)), "exactly the full-speed limit is not slow");
    check(slowhint::slow(sample(59.94 * slowhint::kFullSpeed - 0.1, 0.9)), "just under it is");
    check(fresh(sample(40, slowhint::kCardShare)) == 1, "exactly the card's share counts");
    check(fresh(sample(40, slowhint::kCardShare - 0.01)) == 0, "just under it does not");
    check(!slowhint::slow(sample(0, 0.9)), "no frame at all");
    Sample pal = sample(49, 0.6);
    pal.full_rate = 50;
    check(fresh(pal) == 0, "a PAL game at 49 of 50");
    pal.frames = 40;
    check(fresh(pal) == 1, "a PAL game at 40 of 50");

    {   // one stutter in a good run, and one good second in slow ones
        Watch w;
        int said = run(w, full, 20) + run(w, slow, 1) + run(w, full, 20);
        check(said == 0, "one stutter");
        said = 0;
        Watch u;
        run(u, full, 10);
        for (int i = 0; i < 10; ++i) said += run(u, slow, slowhint::kSeconds - 1) + run(u, full, 1);
        check(said == 0, "short slow spots");
    }
    {   // the waits jump about from second to second: their sum counts
        Watch w;
        const double waits[] = {0.12, 0.6, 0.2, 0.5, 0.17, 0.55};
        int said = 0;
        for (int i = 0; i < 30; ++i) said += w.second(sample(15, waits[i % 6], 2)).step != 0;
        check(said == 1, "uneven waits, as measured at 2x");
        Watch u;
        check(run(u, sample(30, 0.02), 20) + run(u, sample(30, 0.8), 1) + run(u, sample(30, 0.02), 20) == 0, "slow by the processor, one long wait");
        check(run(u, slow, slowhint::kSeconds) == 1, "then the card becomes the limit");
    }
    {   // loading: slow, but the card has nothing to do
        Watch w;
        check(run(w, full, 10) + run(w, sample(25, 0.0), 30) + run(w, full, 10) == 0, "loading");
    }
    {   // a pause (menu, hidden window, no limit) and a stop
        Watch w;
        Sample off = slow, stop = slow;
        off.may_show = false;
        stop.seconds = 10;
        check(run(w, slow, soonest - 1) == 0 && run(w, off, 30) == 0, "nothing while it may not show");
        check(run(w, slow, soonest - 1) == 0, "counted anew after the pause");
        check(run(w, stop, 1) == 0 && run(w, slow, soonest - 1) == 0 && run(w, slow, 1) == 1, "counted anew after a stop");
    }
    {   // switches
        Watch w;
        Sample other = slow;
        other.classic = false;
        check(run(w, other, 60) == 0, "the new renderer");
        check(run(w, slow, soonest - 1) == 0 && run(w, slow, 1) == 1, "after the switch to the classic one: not at once");
        check(run(w, other, 10) + run(w, slow, 60) == 0, "there and back: said already");
        check(run(w, sample(20, 0.8, 2), 60) == 0 && run(w, slow, 60) == 0, "another resolution: not again, once is enough for a game");
        check(fresh(sample(20, 0.8, 1)) == 0, "never at 1x");
        Watch loaded;
        run(loaded, slow, soonest - 1);
        loaded.reset();
        check(run(loaded, slow, soonest - 1) == 0, "counted anew after a state load");
    }
    {   // the screen is the limit
        Sample s = sample(50, 0.7);
        s.screen_hz = 50;
        check(fresh(s) == 0, "a 60 a second game on a 50 Hz screen");
        s.frames = 30;
        check(fresh(s) == 1, "slower than that screen");
    }

    {   // code is being compiled: the speed of those seconds says nothing
        Watch w;
        Sample compiling = slow;
        compiling.compiling = true;
        check(run(w, compiling, 60) == 0 && run(w, slow, slowhint::kSeconds - 1) == 0 && run(w, slow, 1) == 1, "ten seconds after the compiler, not during its work");
    }
    {   // more lines than the window has: 448 lines at 1x
        const auto lines = [&](int scale, int shown, int native = 448) {
            Sample s = full;
            s.scale = scale, s.lines = native, s.shown = shown;
            return s;
        };
        const auto said = [](const Sample &s) {
            Watch w;
            Hint h;
            for (int i = 0; i < 60 && !h.step; ++i) h = w.second(s);
            return h;
        };
        check(slowhint::enough(lines(8, 1080)) == 3 && slowhint::enough(lines(4, 1080)) == 3 && slowhint::enough(lines(8, 1440)) == 4 && slowhint::enough(lines(8, 2160)) == 6, "the smallest step that fills the window");
        check(!slowhint::enough(lines(4, 1440)) && !slowhint::enough(lines(2, 720)) && !slowhint::enough(lines(3, 1080)) && !slowhint::enough(lines(1, 240)), "nothing when a smaller step would not");
        check(slowhint::enough(lines(3, 896)) == 2 && !slowhint::enough(lines(3, 897)), "exactly as many lines are enough");
        check(!slowhint::enough(lines(8, 0)) && !slowhint::enough(lines(8, 1080, 0)), "nothing while either is not known");
        check(said(lines(8, 1080)).step == 3 && !said(lines(8, 1080)).slow, "said at full speed too");
        check(fresh(lines(8, 1080), soonest - 1) == 0 && fresh(lines(8, 1080), 600) == 1, "after ten seconds, and once");
        Sample both = lines(8, 1440);
        both.frames = 20, both.card_wait = 0.8;
        check(said(both).step == 4 && said(both).slow, "slow as well: that counts first, with the step that still fills the window");
        both.card_wait = 0;
        check(said(both).step == 4 && !said(both).slow, "slow by the processor: only the lines are named");
        both.classic = false;
        check(!said(both).step, "not with the other renderer");
        check(said(slow).step == 3 && said(sample(20, 0.8, 2)).step == 1 && said(sample(20, 0.8, 8)).step == 6, "only slow: the next step down");
        check(slowhint::shown_lines(1920, 1080) == 1080 && slowhint::shown_lines(960, 720) == 720 && slowhint::shown_lines(900, 1600) == 675 && !slowhint::shown_lines(0, 720), "a tall window has bars");
    }

    check(slowhint::text(4, {3, true}, true) == "The classic renderer is slow at 4x.\nPress F1 and try 3x or the new renderer.", "text, slow, two renderers");
    check(slowhint::text(2, {1, true}, false) == "The classic renderer is slow at 2x.\nPress F1 and try 1x.", "text, slow, one renderer");
    check(slowhint::text(8, {4, false}, true) == "8x draws more lines than the window shows.\nIf the game is not smooth, try 4x in F1.", "text, more lines than the window");
    const int sizes[][2] = {{640, 448}, {960, 720}, {1280, 720}, {1920, 1080}, {1920, 1200}, {3840, 2160}, {320, 224}};
    for (const auto &size : sizes) {
        for (const bool why : {true, false}) {
            quickmenu::Picture p;
            quickmenu::Menu::draw_note(size[0], size[1], slowhint::text(4, {3, why}, true), p);
            std::printf("note at %dx%d: %dx%d at %d,%d\n", size[0], size[1], p.width, p.height, p.x, p.y);
            check(p.x >= 0 && p.x + p.width <= size[0] && p.y >= 0 && p.y + p.height <= size[1] && p.rgba.size() == static_cast<std::size_t>(p.width) * p.height, "the note fits");
        }
    }
    std::printf("%d checks, %d failed\n", g_checks, g_failed);
    return g_failed != 0;
}
