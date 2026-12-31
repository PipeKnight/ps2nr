// The sums and rules of host/analog_feel.hpp. No window, no game.
#include "../host/analog_feel.hpp"

#include <vector>

using namespace analog_feel;

namespace {
int checks = 0, failed = 0;
void check(bool ok, const char *what) {
    ++checks;
    if (!ok) ++failed, std::printf("FAILED: %s\n", what);
}
double part(int x) { return std::abs(x - 128) / (x > 128 ? 127.0 : 128.0); }
double in_game(int x, const Curve &c) { return std::pow(std::max(0.0, part(x) - c.dead / 127) / (1 - c.dead / 127), c.power); }  // what the game makes of a byte
}  // namespace

int main() {
    const Curve c = parse("34,2");
    check(c.known && !parse("34").known && !parse("34,9").known && !parse("34,2,1").known && !parse("").known, "the game's two numbers");
    for (int x = 0; x < 256; ++x) check(steer(static_cast<std::uint8_t>(x), c, {}) == x && steer(static_cast<std::uint8_t>(x), Curve{}, {8, 50}) == x, "nothing chosen or nothing known: unchanged");
    for (int dead = kOwn; dead <= 30; ++dead)
        for (int response = 0; response <= 100; response += 10) {
            const Settings s{dead, response};
            const double rest = dead == kOwn ? c.dead / 127 : dead / 100.0, power = std::pow(c.power, 1 - response / 100.0);
            bool smooth = true, right = true, centre = true;
            int before = 0;
            for (int x = 0; x < 256; ++x) {
                const int y = steer(static_cast<std::uint8_t>(x), c, s);
                smooth = smooth && y >= before;
                before = y;
                const double way = std::max(0.0, (part(x) - rest) / (1 - rest));
                if (dead != kOwn || response) centre = centre && (way > 0 || y == 128 || (dead == kOwn && !response));
                right = right && std::abs(in_game(y, c) - std::pow(way, power)) < 0.03;
            }
            check(smooth && centre && right && steer(0, c, s) == 0 && steer(255, c, s) == 255, "every dead zone with every response: smooth, still in the middle, full at the ends, the curve as chosen");
        }
    // triggers
    for (int v = 0; v <= 32767; v += 7) {
        const int old = v <= 2000 ? 0 : (v * 255 + 16383) / 32767;
        check(press(v, {}) == old, "a trigger without a choice as before");
    }
    for (int start = 0; start <= 50; start += 5)
        for (int end = 60; end <= 100; end += 5) {
            const Settings s{kOwn, 0, start, end};
            int before = 0;
            bool smooth = true;
            for (int v = 0; v <= 32767; v += 16) smooth = smooth && press(v, s) >= before, before = press(v, s);
            check(smooth && press(32767, s) == 255 && press(32767 * end / 100 + 1, s) == 255 && press(32767 * start / 100, s) == (start ? 0 : press(0, s)) &&
                      std::abs(press(32767 * (start + end) / 200, s) - 128) <= 2, "every start with every end");
        }
    // keys.ini
    Lines l;
    std::string problem;
    check(l.settings() == Settings{} && !read("look", "sharp", l, problem), "no lines: as before; other lines are not ours");
    check(read("leftstick", "direct", l, problem) && l.settings() == Settings{3, 100} && read("stickdeadzone", "12", l, problem) && l.settings() == Settings{12, 100}, "the old line counts where no new one stands");
    check(read("stickdeadzone", "original", l, problem) && l.settings() == Settings{kOwn, 100} && problem.empty(), "the game's own dead zone");
    for (const auto &[name, value] : {std::pair{"leftstick", "wobbly"}, {"stickdeadzone", "31"}, {"stickdeadzone", "-1"}, {"stickresponse", "101"}, {"stickresponse", "5 %"}, {"triggerstart", "55"}, {"triggerend", "50"}, {"triggerend", ""}}) {
        const Settings was = l.settings();
        problem.clear();
        check(read(name, value, l, problem) && !problem.empty() && l.settings() == was, "a bad value is reported and ignored");
    }
    const auto name_of = [](std::string line) { line = line.substr(0, line.find(" =")); std::erase(line, '_'); return line; };
    for (const Settings &s : {Settings{}, Settings{0, 0, 0, 60}, Settings{30, 100, 50, 100}, Settings{14, 70, 5, 85}}) {
        Lines again;
        for (const std::string &line : {dead_line(s), response_line(s), start_line(s), end_line(s)}) check(read(name_of(line), line.substr(line.find("= ") + 2), again, problem), "a written line is ours");
        check(again.settings() == s, "what is written is read back");
    }
    // the menu
    Settings s;
    check(step(s, Line::dead, 1, c).dead == 28 && step(s, Line::dead, -1, c).dead == 26 && text(s, Line::dead, c).text == "Dead zone:  < 27 % > the game's", "from the game's own dead zone up and down");
    for (Line line : {Line::dead, Line::response, Line::start, Line::end})
        for (int by : {1, -1}) {
            Settings t = s, last = s;
            for (int i = 0; i < 40; ++i) last = t, t = step(t, line, by, c);
            check(t == last && text(t, line, c).bar >= 0 && text(t, line, c).bar <= 100, "a slider stops at its end");
        }
    for (int i = 0; i < kPresets; ++i) check(preset_of(with_preset(s, i)) == i && preset_of(step(with_preset(s, i), Line::preset, 1, c)) == (i + 1) % kPresets, "the three choices follow one another");
    s = {14, 70, 5, 85};
    check(preset_of(s) == kPresets && step(s, Line::preset, 1, c) == Settings{kOwn, 0, 5, 85} && text(s, Line::preset, c).text == "Left stick:  < your own >", "own values, and back to a choice without touching the triggers");
    std::printf("feel test: %d checks, %d failed\n", checks, failed);
    return failed != 0;
}
