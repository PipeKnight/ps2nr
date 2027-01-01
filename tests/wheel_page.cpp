// The page "Steering wheel" of F1 (host/wheel.hpp) with wheels and pedals that do not behave as in a textbook. A made-up player reads the prompt and does what it
// says, on SDL's virtual joysticks. Whatever the devices are like, the page has to come to its end, and what it stored has to work. No game, no window.
#define SDL_MAIN_HANDLED
#include <SDL.h>

#include <cstdio>
#include <functional>
#include <string>
#include <tuple>
#include <vector>

#include "ps2/os.hpp"
#include "pad_guess.hpp"
#include "wheel.hpp"

namespace {
int g_checks = 0, g_failed = 0;
void check(bool ok, const std::string &what) {
    ++g_checks, g_failed += !ok;
    std::printf("  [%s] %s\n", ok ? "ok" : "FAIL", what.c_str());
}

struct Quirk {
    const char *name;
    bool stays = false;       // nothing turns the wheel back to the middle
    int tremble = 0;          // a foot on a pedal that measures force: never quite still
    int down = -1;            // a button that is always down: a gear lever, a rotary switch
    int sticks = -1;          // the button with this place in the row stays down once it was pressed: a toggle switch
    bool hat = false;         // a hat that is held all the time
    bool noise = false;       // an axis that nobody has connected and that never rests
    bool late = false;        // the pedals tell where they are only when they are touched for the first time
    double back = 0;          // so far do the pedals stay pressed after they were let go
    bool combined = false;    // both pedals on one axis
    bool quick = false;       // the player presses pedals to the floor and lets go at once
    bool flips = false;       // released pedals are at +32767
    bool buttons_first = false;  // presses a button where an axis is asked for, as the set-up of old wanted it
    double stands = 0;        // where the wheel stands at first, -1 (left) to 1
    double turns = 1;         // how far the player turns it
    bool silent = false;      // the wheel tells where it is only when it is touched
};

struct Rig {
    SDL_Joystick *w = nullptr, *p = nullptr;
    int wi = -1, pi = -1;
    Quirk q;
    double wheel = 0, gas = 0, brake = 0;
    bool touched[2] = {}, moved = false;
    std::uint32_t random = 12345;
    int noise(int size) { return size ? static_cast<int>((random = random * 1103515245u + 12345u) >> 16) % (2 * size + 1) - size : 0; }
    explicit Rig(const Quirk &quirk) : q(quirk) {
        wi = SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_WHEEL, 3, 24, 1);
        pi = SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_THROTTLE, 3, 0, 0);
        w = SDL_JoystickOpen(wi), p = SDL_JoystickOpen(pi);
        wheel = q.stands;
        if (q.down >= 0) SDL_JoystickSetVirtualButton(w, q.down, 1);
        if (q.hat) SDL_JoystickSetVirtualHat(w, 0, SDL_HAT_LEFT);
        feed();
    }
    ~Rig() {
        SDL_JoystickClose(w), SDL_JoystickClose(p);
        while (SDL_NumJoysticks()) SDL_JoystickDetachVirtual(0);
    }
    static Sint16 raw(double v) { return static_cast<Sint16>(std::clamp(std::lround(v), -32768L, 32767L)); }
    void feed() {
        if (wheel != q.stands) moved = true;
        SDL_JoystickSetVirtualAxis(w, 0, q.silent && !moved ? 0 : raw(wheel * 32767));
        if (q.noise) SDL_JoystickSetVirtualAxis(w, 2, raw(noise(30000)));
        if (q.combined) {
            SDL_JoystickSetVirtualAxis(w, 1, raw((gas - brake) * 32767));
        } else {
            const double at[] = {gas, brake};
            for (int i = 0; i < 2; ++i) {
                if (at[i] > 0) touched[i] = true;
                const double shown = std::max(at[i], touched[i] ? q.back : 0) + (at[i] > .3 && q.tremble ? noise(q.tremble) / 65535.0 : 0);
                const double v = q.late && !touched[i] ? 0 : (shown * 65535 - 32768) * (q.flips ? -1 : 1);
                SDL_JoystickSetVirtualAxis(p, i, raw(v));
            }
        }
        SDL_JoystickUpdate();
    }
    void button(int b, bool on) { SDL_JoystickSetVirtualButton(w, b, on), SDL_JoystickUpdate(); }
};

// Does what the page asks for. Returns the line it could not get past, or -1.
int play(Rig &rig, std::uint32_t &now, int first, bool all) {
    int line = -2, t = 0, tries = 0;
    double from = 0;
    const auto to = [&](double &what, double target, int start, int time) {  // moves something from where it is
        if (t == start) from = what;
        if (t >= start && t < start + time) what = from + (target - from) * (t - start + 16) / time;
        if (t >= start + time - 16 && t < start + time) what = target;
    };
    wheel::ask(first, all, now);
    for (int step = 0; step < 20000 && wheel::asking(); ++step) {
        if (wheel::question.line != line) line = wheel::question.line, t = 0, tries = 0;
        if (t >= 8000) {
            if (++tries == 4) return line;  // four times done what was asked for, and nothing happened
            t = 0;
        }
        const int hold = line < wheel::kGas ? 1500 : rig.q.quick ? 64 : 1500, begin = 1504;
        if (rig.q.buttons_first && line < wheel::kButtons && (t == 208 || t == 400)) rig.button(5, t == 208);
        if (line == wheel::kLeft || line == wheel::kRight) {
            if (line == wheel::kLeft && rig.q.stands <= -.95) to(rig.wheel, -.2, 1104, 320);  // it cannot go further: away from the stop and back
            to(rig.wheel, line == wheel::kLeft ? -rig.q.turns : rig.q.turns, begin, 800);
            if (!rig.q.stays) to(rig.wheel, 0, begin + 800 + hold, 480);
        } else if (line == wheel::kGas || line == wheel::kBrake) {
            double &pedal = line == wheel::kGas ? rig.gas : rig.brake;
            to(pedal, 1, begin, 320), to(pedal, 0, begin + 320 + hold / 16 * 16, 160);
            if (rig.q.stays && line == wheel::kGas) to(rig.wheel, 0, 16, 480);
        } else {
            const int b = 6 + line - wheel::kButtons;
            if (t == begin) rig.button(b, true);
            if (t == begin + 96 && rig.q.sticks != line - wheel::kButtons) rig.button(b, false);
        }
        rig.feed();
        now += 16, t += 16;
        wheel::tick(now);
    }
    return wheel::asking() ? wheel::question.line : -1;
}
}  // namespace

int main() {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    SDL_SetMainReady();
    if (SDL_Init(SDL_INIT_JOYSTICK) != 0) return std::printf("SDL: %s\n", SDL_GetError()), 1;
    const auto file = std::filesystem::temp_directory_path() / ("ps2wheelpage-" + std::to_string(SDL_GetPerformanceCounter()) + ".ini");
    std::vector<Quirk> list = {{"as in a textbook"}};
    const auto add = [&](const char *name, const std::function<void(Quirk &)> &set) { Quirk q{name}; set(q); list.push_back(q); };
    add("a button is down all the time", [](Quirk &q) { q.down = 3; });
    add("a hat is held all the time", [](Quirk &q) { q.hat = true; });
    add("the wheel stays where it is let go", [](Quirk &q) { q.stays = true; });
    add("the brake measures force and trembles", [](Quirk &q) { q.tremble = 2600; });
    add("an axis never rests", [](Quirk &q) { q.noise = true; });
    add("the pedals tell where they are only once they are touched", [](Quirk &q) { q.late = true; });
    add("the same, and released is the high end", [](Quirk &q) { q.late = q.flips = true; });
    add("released is the high end", [](Quirk &q) { q.flips = true; });
    add("a switch stays down once it was pressed", [](Quirk &q) { q.sticks = 2; });
    add("the pedals do not come back all the way", [](Quirk &q) { q.back = .13; });
    add("both pedals on one axis", [](Quirk &q) { q.combined = true; });
    add("pedals pressed and let go at once", [](Quirk &q) { q.quick = true; });
    add("a button is pressed first, where an axis is asked for", [](Quirk &q) { q.buttons_first = true; });
    add("the wheel is not straight at first", [](Quirk &q) { q.stands = -.25; });
    add("the wheel stands far to the left at first", [](Quirk &q) { q.stands = -.7; });
    add("the same, and stays where it is let go", [](Quirk &q) { q.stands = -.7, q.stays = true; });
    add("the wheel stands far to the right at first", [](Quirk &q) { q.stands = .7; });
    add("the same, and stays where it is let go", [](Quirk &q) { q.stands = .7, q.stays = true; });
    add("the wheel stands at its left stop at first", [](Quirk &q) { q.stands = -1, q.stays = true; });
    add("the wheel stands at its right stop at first", [](Quirk &q) { q.stands = 1, q.stays = true; });
    add("the wheel tells where it is only once it is touched", [](Quirk &q) { q.stands = .7, q.silent = q.stays = true; });
    add("the player turns the wheel only half way", [](Quirk &q) { q.stands = .1, q.turns = .5; });
    add("all of it together", [](Quirk &q) { q.down = 3, q.hat = q.stays = q.noise = q.late = q.buttons_first = true, q.tremble = 2600, q.sticks = 2, q.back = .05; });
    std::uint32_t now = 1000;
    const int count = static_cast<int>(wheel::actions().size());
    for (const Quirk &q : list) {
        std::filesystem::remove(file);
        wheel::load(file);
        Rig rig(q);
        wheel::scan();
        const std::uint32_t start = now;
        const int stuck = play(rig, now, 0, true);
        const std::string name = std::string(q.name) + ": ";
        if (stuck >= 0) {
            check(false, name + "stuck at \"" + wheel::actions()[stuck].label + "\", the page says \"" + wheel::prompt() + "\"" + (wheel::notice.empty() ? "" : " / " + wheel::notice));
            wheel::stop();
            continue;
        }
        // what was stored has to work, after a new start too
        wheel::load(file);
        rig.wheel = 0, rig.gas = rig.brake = 0, rig.feed();
        const auto at = [&](int line) { return wheel::travel(wheel::active.map[line]); };
        std::string wrong;
        const auto expect = [&](const char *what, int line, double low, double high) {
            if (const double v = at(line); v < low || v > high) wrong += std::string(wrong.empty() ? "" : ", ") + what + " " + std::to_string(v).substr(0, 4);
        };
        if (!wheel::ready) wrong = "not complete";
        std::uint16_t pressed = 0;
        std::uint8_t lx = 128, brake = 0, gas = 0;
        wheel::read(pressed, lx, brake, gas);
        if (!wheel::armed) wrong += " the released pedals do not count as released";
        expect("left in the middle", wheel::kLeft, 0, .001), expect("right in the middle", wheel::kRight, 0, .001);
        rig.wheel = -.05, rig.feed(), expect("a little left", wheel::kLeft, .049, .051);
        rig.wheel = .05, rig.feed(), expect("a little right", wheel::kRight, .049, .051);
        rig.wheel = -.5, rig.feed(), expect("half left", wheel::kLeft, .49, .51);
        rig.wheel = .5, rig.feed(), expect("half right", wheel::kRight, .49, .51), expect("no left", wheel::kLeft, 0, 0);
        rig.wheel = -1, rig.feed(), expect("left", wheel::kLeft, .999, 1);
        rig.wheel = 1, rig.feed(), expect("right", wheel::kRight, .999, 1), rig.wheel = 0;
        rig.gas = .5, rig.feed(), expect("half accelerator", wheel::kGas, .35, .65), expect("no brake", wheel::kBrake, 0, .16);
        rig.gas = 1, rig.feed(), expect("accelerator", wheel::kGas, .85, 1), rig.gas = 0;
        rig.brake = .5, rig.feed(), expect("half brake", wheel::kBrake, .35, .65), expect("no accelerator", wheel::kGas, 0, .16);
        rig.brake = 1, rig.feed(), expect("brake", wheel::kBrake, .85, 1), rig.brake = 0, rig.feed();
        for (int i = wheel::kButtons; i < count; ++i)
            if (const auto &b = wheel::active.map[i]; b.kind != 'b' || b.index != 6 + i - wheel::kButtons) wrong += (wrong.empty() ? "" : ", ") + wheel::actions()[i].label + " is " + wheel::text(i);
        check(wrong.empty(), name + (wrong.empty() ? "set up in " + std::to_string((now - start) / 1000) + " s, everything works" : wrong));
    }
    // one line alone
    {
        Rig rig(Quirk{"one line"});
        const auto wait = [&](int ms, const std::function<void()> &each = {}) {
            for (; ms > 0; ms -= 16) {
                if (each) each();
                rig.feed(), now += 16, wheel::tick(now);
            }
        };
        wheel::scan();
        const int line = wheel::kButtons + 1;
        wheel::ask(line, false, now), wait(160), rig.button(9, true), wait(96), rig.button(9, false), wait(480);
        check(!wheel::asking() && wheel::active.map[line].index == 9, "a button that is pressed at once counts, nobody has to wait: " + wheel::text(line));
        wheel::ask(line, false, now), wait(1600), SDL_JoystickSetVirtualAxis(rig.p, 2, 32767), wait(96);
        check(wheel::asking() && wheel::received().rfind("axis 3 +", 0) == 0, "the page shows what it receives: " + wheel::received());
        SDL_JoystickSetVirtualAxis(rig.p, 2, 0), wait(480);
        check(wheel::active.map[line].kind == 'a' && wheel::active.map[line].index == 2 && wheel::active.map[line].idle == 0, "a switch that is an axis counts: " + wheel::text(line));
        wheel::ask(line, false, now), wait(1600);
        rig.gas = 1, wait(1600);
        check(wheel::question.stage == wheel::Stage::release || !wheel::asking(), "a pedal that is not let go counts");
        wait(1600);
        check(!wheel::asking(), "and the page goes on");
        rig.gas = 0, wait(160);
        // a pedal is pressed and let go before the wheel is turned
        wheel::ask(wheel::kLeft, false, now), wait(1600), rig.gas = 1, wait(320), rig.gas = 0, wait(1600), rig.gas = .3, wait(320), rig.gas = 0, wait(1600);
        const bool still = wheel::asking() && wheel::question.stage == wheel::Stage::move;
        rig.wheel = -1, wait(1200), rig.wheel = 0, wait(160);
        check(!wheel::asking() && wheel::active.map[wheel::kLeft].index == 0 && wheel::active.map[wheel::kLeft].end == -32768, std::string("a pedal that was pressed and let go is not the wheel: ") + (still ? "" : "taken, ") + wheel::text(wheel::kLeft));
        // a pedal where the wheel is asked for: first said, then taken for the wheel, never the end
        wheel::ask(wheel::kLeft, true, now), wait(1600), rig.wheel = -1, wait(1200), rig.wheel = 0, wait(160);
        rig.gas = 1, wait(1200), rig.gas = 0, wait(160);
        check(wheel::question.line == wheel::kRight && wheel::notice == "That is not the wheel's axis", "a pedal is not the wheel: " + wheel::notice);
        rig.gas = 1, wait(1200), rig.gas = 0, wait(160);
        check(wheel::question.line == wheel::kLeft, "the second time it asks for the left again: " + wheel::notice);
        wheel::stop();
        // plugged in while the page asks
        wheel::ask(line, false, now), wait(1600);
        const int extra = SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_UNKNOWN, 0, 4, 0);
        SDL_Event e{};
        e.type = SDL_JOYDEVICEADDED;
        wheel::scan();
        (void)extra;
        now = SDL_GetTicks();
        check(wheel::asking() && wheel::question.line == line && wheel::devices.size() == 3, "something is plugged in: the same line is asked for again");
        wait(1600), rig.button(9, true), wait(96), rig.button(9, false), wait(480);
        check(!wheel::asking() && wheel::active.map[line].kind == 'b', "and answered");
        check(wheel::names().rfind("Found: ", 0) == 0, wheel::names());
    }
    // a file from before, made with the wheel a third to the left: the middle is straightened, the pedals stay
    {
        const std::string id = std::string(32, 'a') + "-0";
        const auto read = [&](int left, int middle, int right) {
            std::ofstream(file) << "wheel-v2 3 100\nleft " << id << " a 0 " << middle << ' ' << left << "\nright " << id << " a 0 " << middle << ' ' << right << "\ngas " << id << " a 1 -32768 32000\nbrake " << id << " a 2 -30000 32767\n";
            wheel::load(file);
            const auto &m = wheel::active.map;
            return std::to_string(m[wheel::kLeft].idle) + " " + std::to_string(m[wheel::kLeft].end) + " " + std::to_string(m[wheel::kRight].idle) + " " + std::to_string(m[wheel::kRight].end) + " " + std::to_string(m[wheel::kGas].idle) + " " + std::to_string(m[wheel::kGas].end) + " " + std::to_string(m[wheel::kBrake].idle);
        };
        std::string got = read(-32768, -11000, 32767);
        check(got == "0 -32768 0 32767 -32768 32000 -30000", "a file from before with a shifted middle: " + got);
        got = read(2000, 20000, 32767);
        check(got == "0 -32768 0 32767 -32768 32000 -30000", "one that ends before the middle: " + got);
        got = read(32767, 300, -30000);
        check(got == "0 32767 0 -30000 -32768 32000 -30000", "an axis the other way round keeps its directions and its ends: " + got);
        got = read(12000, 900, -10000);
        check(got == "0 11100 0 -10900 -32768 32000 -30000", "a short way to full lock stays as short: " + got);
        got = read(-25000, 0, 25000);
        check(got == "0 -25000 0 25000 -32768 32000 -30000", "one with the right middle stays as it is: " + got);
    }
    // which devices are told about when the game runs with a layout for controllers
    for (const auto &[name, vendor, type, is] : std::initializer_list<std::tuple<const char *, int, SDL_JoystickType, bool>>{
             {"Something", 0, SDL_JOYSTICK_TYPE_WHEEL, true}, {"MOZA R9 Base", 0, SDL_JOYSTICK_TYPE_UNKNOWN, true}, {"USB device", 0x346E, SDL_JOYSTICK_TYPE_UNKNOWN, true},
             {"FANATEC ClubSport", 0, SDL_JOYSTICK_TYPE_UNKNOWN, true}, {"Logitech G29 Driving Force Racing Wheel", 0x046D, SDL_JOYSTICK_TYPE_UNKNOWN, true},
             {"Xbox Wireless Controller", 0x045E, SDL_JOYSTICK_TYPE_GAMECONTROLLER, false}, {"8BitDo Ultimate", 0x2DC8, SDL_JOYSTICK_TYPE_UNKNOWN, false},
             {"Logitech Dual Action", 0x046D, SDL_JOYSTICK_TYPE_UNKNOWN, false}}) {
        SDL_VirtualJoystickDesc desc;
        SDL_zero(desc);
        desc.version = SDL_VIRTUAL_JOYSTICK_DESC_VERSION, desc.type = static_cast<Uint16>(type), desc.naxes = 4, desc.nbuttons = 12, desc.name = name, desc.vendor_id = static_cast<Uint16>(vendor), desc.product_id = vendor ? 1 : 0;
        const int device = SDL_JoystickAttachVirtualEx(&desc);
        check(device >= 0 && pad_guess::is_wheel(device) == is, std::string(name) + (is ? " is a wheel" : " is no wheel"));
        SDL_JoystickDetachVirtual(device);
    }
    std::filesystem::remove(file);
    wheel::close();
    SDL_Quit();
    std::printf("wheel page test: %d checks, %d failed\n", g_checks, g_failed);
    return g_failed ? 1 : 0;
}
