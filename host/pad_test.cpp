// Tests the game controller path without a controller: SDL virtual controllers go through host/window.cpp (the code a window
// run uses) into the console's controller ports (runtime/src/iop/sio2.cpp), and the test reads back the bytes a game's pad
// driver gets, the way the IOP asks for them. No game is needed.
//
//   ninja -C build/native-<game> ps2padtest && build/native-<game>/ps2padtest
//
// A real controller that is plugged in would take a port from the test's own virtual ones; PS2_PAD_NO_HARDWARE=1 keeps it out
// (host/window.cpp), and the test then uses ports 1-4 as it likes. The multitap part turns PS2_MULTITAP on by itself.
//
// It prints every check and ends with "pad test: N checks, M failed"; the exit code is 1 when one failed.

#define SDL_MAIN_HANDLED
#include "iop/sio2.hpp"
#include "keymap.hpp"
#include "quickmenu.hpp"
#include "ps2/os.hpp"
#include "ps2/system.hpp"
#include "window.hpp"

#include <SDL.h>
#include "ps2/os.hpp"
#include "wheel.hpp"
#include "../tests/released_wheel.hpp"
#include "pad_ports.hpp"
#include "start_hint.hpp"

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <cstring>
#include <initializer_list>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace {

int g_checks = 0, g_failed = 0;

// One pass of the window's input code, then the frame boundary the emulation would reach: the host's pad state only goes on to the
// console's ports when the emulation takes it over once per frame (latch_pads in runtime/src/system.cpp, since 2026-10-25).
std::uint64_t g_test_frames = 0;
void pump() {
    pad_ports::frames = [] { return g_test_frames; };
    poll_input();
    ps2::latch_pads_now();
    ++g_test_frames;
}

void check(bool ok, const char *format, ...) {
    ++g_checks;
    if (!ok) ++g_failed;
    std::printf("  [%s] ", ok ? "ok" : "FAIL");
    va_list args;
    va_start(args, format);
    std::vprintf(format, args);
    va_end(args);
    std::printf("\n");
}

// One exchange with the controller in `port` (0 or 1) as the IOP's pad driver makes it: the command bytes go into the SIO2
// FIFO and the same number of bytes comes back.
std::vector<std::uint8_t> exchange(int port, std::vector<std::uint8_t> command) {
    namespace sio2 = ps2::iop::sio2;
    sio2::write(0x1F808268u, 0xCu);
    const auto n = static_cast<std::uint32_t>(command.size());
    sio2::write(0x1F808200u, static_cast<std::uint32_t>(port) | (n << 8) | (n << 18));
    for (std::uint8_t b : command) sio2::write(0x1F808260u, b);
    std::vector<std::uint8_t> answer;
    for (std::uint32_t i = 0; i < n; ++i) answer.push_back(static_cast<std::uint8_t>(sio2::read(0x1F808264u)));
    return answer;
}

// the PS2 pad's state request (0x42) in pressure mode: 21 bytes back, buttons active low in 3 and 4, then the sticks (right
// x, right y, left x, left y) and twelve pressures (right left up down triangle circle cross square L1 R1 L2 R2)
std::vector<std::uint8_t> poll_state(int port, std::uint8_t small = 0, std::uint8_t large = 0) {
    std::vector<std::uint8_t> command(21, 0);
    command[0] = 0x01;
    command[1] = 0x42;
    command[3] = small;
    command[4] = large;
    return exchange(port, command);
}

std::uint16_t buttons(const std::vector<std::uint8_t> &a) { return static_cast<std::uint16_t>(~(a[3] | (a[4] << 8))); }

// what a game's pad library does at start: config mode, analog and locked, all pressures on, motors 0 and 1, config off
void set_up_pad(int port) {
    exchange(port, {0x01, 0x43, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00});
    exchange(port, {0x01, 0x44, 0x00, 0x01, 0x03, 0x00, 0x00, 0x00, 0x00});
    exchange(port, {0x01, 0x4F, 0x00, 0xFF, 0xFF, 0x03, 0x00, 0x00, 0x00});
    exchange(port, {0x01, 0x4D, 0x00, 0x00, 0x01, 0xFF, 0xFF, 0xFF, 0xFF});
    exchange(port, {0x01, 0x43, 0x00, 0x00, 0x5A, 0x5A, 0x5A, 0x5A, 0x5A});
}

struct Virtual {
    SDL_Joystick *joystick = nullptr;
    Uint16 low = 0, high = 0;
    int rumbles = 0;
};
Virtual g_virtual[4];
bool g_as_dualsense = false;  // plug() says the numbers of Sony's DualSense on a cable

int SDLCALL on_rumble(void *user, Uint16 low, Uint16 high) {
    Virtual &v = *static_cast<Virtual *>(user);
    v.low = low;
    v.high = high;
    ++v.rumbles;
    return virtual_rumble_success();
}

void plug(int n, const char *name = nullptr) {  // two with the same name are the same model for SDL (one GUID)
    g_virtual[n] = Virtual{};
    SDL_VirtualJoystickDesc desc;
    SDL_zero(desc);
    desc.version = SDL_VIRTUAL_JOYSTICK_DESC_VERSION;
    desc.type = SDL_JOYSTICK_TYPE_GAMECONTROLLER;
    desc.naxes = SDL_CONTROLLER_AXIS_MAX;
    desc.nbuttons = SDL_CONTROLLER_BUTTON_DPAD_RIGHT + 1;
    desc.name = name ? name : n == 0 ? "pad test controller A" : n == 1 ? "pad test controller B" : n == 2 ? "pad test controller C" : "pad test controller D";
    desc.userdata = &g_virtual[n];
    if (g_as_dualsense) desc.vendor_id = 0x054C, desc.product_id = 0x0CE6;
    desc.Rumble = on_rumble;
    const int device = SDL_JoystickAttachVirtualEx(&desc);
    g_virtual[n].joystick = device >= 0 ? SDL_JoystickOpen(device) : nullptr;
    if (!g_virtual[n].joystick) {
        std::printf("cannot attach a virtual controller: %s\n", SDL_GetError());
        return;
    }
    SDL_JoystickSetVirtualAxis(g_virtual[n].joystick, SDL_CONTROLLER_AXIS_TRIGGERLEFT, SDL_JOYSTICK_AXIS_MIN);
    SDL_JoystickSetVirtualAxis(g_virtual[n].joystick, SDL_CONTROLLER_AXIS_TRIGGERRIGHT, SDL_JOYSTICK_AXIS_MIN);
}

void unplug(int n) {
    const SDL_JoystickID id = SDL_JoystickInstanceID(g_virtual[n].joystick);
    SDL_JoystickClose(g_virtual[n].joystick);
    g_virtual[n].joystick = nullptr;
    for (int i = 0; i < SDL_NumJoysticks(); ++i)
        if (SDL_JoystickGetDeviceInstanceID(i) == id) {
            SDL_JoystickDetachVirtual(i);
            break;
        }
}

void button(int n, SDL_GameControllerButton b, bool down) {
    SDL_JoystickSetVirtualButton(g_virtual[n].joystick, b, down ? SDL_PRESSED : SDL_RELEASED);
    pump();
}

void axis(int n, SDL_GameControllerAxis a, int value) {
    SDL_JoystickSetVirtualAxis(g_virtual[n].joystick, a, static_cast<Sint16>(value));
    pump();
}

// a trigger value as the game controller layer gives it (0..32767) set on the virtual joystick's whole range
void trigger(int n, SDL_GameControllerAxis a, int value) { axis(n, a, value >= 32767 ? 32767 : std::max(value, 0) * 2 - 32768); }

struct Expect {
    SDL_GameControllerButton sdl;
    const char *name;
    int bit;
    int pressure;  // index in the pressure bytes, -1 for buttons without one
};

constexpr Expect kButtons[] = {
    {SDL_CONTROLLER_BUTTON_A, "A -> cross", 14, 6},
    {SDL_CONTROLLER_BUTTON_B, "B -> circle", 13, 5},
    {SDL_CONTROLLER_BUTTON_X, "X -> square", 15, 7},
    {SDL_CONTROLLER_BUTTON_Y, "Y -> triangle", 12, 4},
    {SDL_CONTROLLER_BUTTON_LEFTSHOULDER, "LB -> L1", 10, 8},
    {SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, "RB -> R1", 11, 9},
    {SDL_CONTROLLER_BUTTON_LEFTSTICK, "left stick press -> L3", 1, -1},
    {SDL_CONTROLLER_BUTTON_RIGHTSTICK, "right stick press -> R3", 2, -1},
    {SDL_CONTROLLER_BUTTON_BACK, "Back/View -> select", 0, -1},
    {SDL_CONTROLLER_BUTTON_START, "Start/Menu -> start", 3, -1},
    {SDL_CONTROLLER_BUTTON_DPAD_UP, "d-pad up -> up", 4, 2},
    {SDL_CONTROLLER_BUTTON_DPAD_DOWN, "d-pad down -> down", 6, 3},
    {SDL_CONTROLLER_BUTTON_DPAD_LEFT, "d-pad left -> left", 7, 1},
    {SDL_CONTROLLER_BUTTON_DPAD_RIGHT, "d-pad right -> right", 5, 0},
};

}

// The page "Steering wheel" (wheel.hpp) with a virtual wheel of 2 axes, 14 buttons and a hat, and pedals with 3 axes. PS2_WHEEL_ACTIONS names the lines.
int test_wheel() {
    auto file = std::filesystem::temp_directory_path() / ("ps2padtest-" + std::to_string(SDL_GetPerformanceCounter()) + ".ini");  // not the player's
    wheel::load(file);
    int wi = SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_WHEEL, 2, 14, 1);
    int pi = SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_THROTTLE, 3, 0, 0);
    auto *w = SDL_JoystickOpen(wi), *p = SDL_JoystickOpen(pi);
    if (!w || !p) { std::printf("Virtual device failure: %s\n", SDL_GetError()); return 1; }
    Uint32 now = 1000;
    const auto move = [](SDL_Joystick *j, int index, int value) {
        SDL_JoystickSetVirtualAxis(j, index, static_cast<Sint16>(value));
        pump();
    };
    const auto press = [&](int button, bool down) {
        SDL_JoystickSetVirtualButton(w, button, down);
        pump();
    };
    const auto hat = [&](int way) {
        SDL_JoystickSetVirtualHat(w, 0, static_cast<Uint8>(way));
        pump();
    };
    const auto wait = [&](int ms) {
        for (; ms > 0; ms -= 50) now += 50, wheel::tick(now);
    };
    const int count = static_cast<int>(wheel::actions().size());
    const auto line = [&](int button, bool menu = false) {  // the line for a button of the console's pad
        for (int i = wheel::kButtons; i < count; ++i)
            if (wheel::actions()[i].button == button && (!menu || wheel::actions()[i].menu)) return i;
        return -1;
    };
    const auto idle = [&] { move(p, 0, 32767), move(p, 1, -32768), move(p, 2, -32768), move(w, 0, 0), move(w, 1, 0), hat(0); };
    static bool driving = false;
    wheel::player_drives = [] { return driving; };
    const auto drive = [](bool on) { driving = on; };
    pump();
    set_up_pad(0);
    idle();
    check(buttons(poll_state(0)) == 0 && !wheel::ready, "a wheel that is not set up does nothing");

    // everything, one after the other
    wheel::ask(0, true, now);
    wait(500);
    check(wheel::asking() && wheel::question.stage == wheel::Stage::rest, "first the hands go off");
    wait(1000);
    check(wheel::question.stage == wheel::Stage::move, "then it asks for the left lock");
    move(w, 0, 12000), wait(300), move(w, 0, 20000), wait(300), move(w, 0, 32767), wait(400);
    check(wheel::question.line == wheel::kLeft && wheel::question.stage == wheel::Stage::move, "a wheel on its way is not taken too early");
    wait(700);
    check(wheel::question.line == wheel::kRight, "held left: taken, and the right lock is next at once, for a wheel that does not turn back by itself");
    wait(1000);
    check(wheel::question.line == wheel::kRight && wheel::notice.empty(), "it can stay where it is");
    move(w, 0, 0), wait(400);
    move(w, 0, 32767), wait(1200);
    check(wheel::question.line == wheel::kRight && wheel::notice == "The other way, please", "left again is refused: %s", wheel::notice.c_str());
    move(p, 1, 32767), move(w, 0, 0), wait(1200);
    check(wheel::question.line == wheel::kRight && wheel::notice == "That is not the wheel's axis", "a pedal is refused: %s", wheel::notice.c_str());
    move(p, 1, -32768), move(w, 0, -32768), wait(1200), move(w, 0, 0), wait(400);
    check(wheel::question.line == wheel::kGas, "right taken, the accelerator is next");
    move(p, 0, -32768), wait(1200), move(p, 0, 32767), wait(400);
    move(p, 0, -32768), wait(1200);
    check(wheel::question.line == wheel::kBrake && wheel::notice == "That is the accelerator", "the accelerator again is refused: %s", wheel::notice.c_str());
    move(p, 0, 32767), wait(100), move(p, 1, 32767), wait(1200), move(p, 1, -32768), wait(400);
    check(wheel::ready && wheel::question.line == wheel::kButtons, "steering and pedals are there, the buttons follow");
    std::vector<int> made(count, -1);
    int next = 0;
    const int clutch = line(11);
    for (int i = wheel::kButtons; i < count; ++i) {
        const auto &a = wheel::actions()[i];
        bool right = wheel::question.line == i;
        const int way = a.button == 5 ? SDL_HAT_UP : a.button == 6 ? SDL_HAT_RIGHT : a.button == 7 ? SDL_HAT_DOWN : a.button == 8 ? SDL_HAT_LEFT : 0;
        if (i == clutch) move(p, 2, 32767), wait(400), move(p, 2, -32768);
        else if (way) hat(way), wait(100), hat(0);
        else made[i] = next++, press(made[i], true), wait(100), press(made[i], false);
        wait(400);
        right = right && wheel::active.map[i].set() && wheel::active.map[i].kind == (i == clutch ? 'a' : way ? 'h' : 'b');
        check(right, "%s: %s", a.label.c_str(), wheel::text(i).c_str());
    }
    check(!wheel::asking() && wheel::ready, "all %d lines are done: %s", count, wheel::notice.c_str());

    // a released version reads the same file: steering, pedals and the five buttons that it knows
    const auto released_reads = [&] {
        released_wheel::load(file);
        bool same = released_wheel::ready && released_wheel::active.dead == wheel::active.dead && released_wheel::active.range == wheel::active.range;
        for (int i = 0; i < wheel::kButtons; ++i) {
            const auto &a = released_wheel::active.map[i];
            const auto &b = wheel::active.map[i];
            same = same && a.id == b.id && a.index == b.index && std::abs(a.idle - b.idle) <= 1200 && a.end == b.end;
        }
        constexpr int buttons[] = {11, 12, 14, 15, 4};
        for (int i = 0; i < 5; ++i) {
            const auto &a = released_wheel::active.map[4 + i];
            const int n = line(buttons[i]);
            const bool has = n >= 0 && wheel::active.map[n].set() && wheel::active.map[n].kind == 'b';
            same = same && a.index == (has ? wheel::active.map[n].index : -1) && (!has || a.id == wheel::active.map[n].id);
        }
        return same;
    };
    check(released_reads(), "a released version reads what was set up");

    // after a new start every line does its button, in menus and while driving
    wheel::load(file);
    pump();
    check(wheel::ready && poll_state(0)[7] == 128 && wheel::armed, "read again after a new start, straight and released");
    const auto expect = [&](int i, bool driving) {
        const int button = wheel::button_now(wheel::actions()[i], driving);
        return button ? 1u << (button - 1) : 0u;
    };
    for (int i = 0; i < count; ++i)  // the game's controller menu as it is at first
        if (const auto &a = wheel::actions()[i]; a.place) {
            const std::uint32_t number = static_cast<std::uint32_t>(a.button);
            std::memcpy(&ps2::g_ram[a.place], &number, 4);
        }
    for (const bool driving : {false, true}) {
        drive(driving);
        for (int i = wheel::kButtons; i < count; ++i) {
            const auto &b = wheel::active.map[i];
            const auto set = [&](bool on) {
                if (b.kind == 'a') move(p, b.index, on ? 32767 : -32768);
                else if (b.kind == 'h') hat(on ? b.index & 15 : 0);
                else press(b.index, on);
            };
            set(true);
            const unsigned got = buttons(poll_state(0));
            set(false);
            check(got == expect(i, driving), "%s %s: %04X", driving ? "driving," : "menu,", wheel::actions()[i].label.c_str(), got);
        }
    }
    drive(false);
    // the game's own controller menu, when its places are known: gas on R2, brake on L2, gear up on Circle
    int up = -1;
    for (int i = wheel::kButtons; i < count; ++i)
        if (wheel::actions()[i].place && wheel::actions()[i].button == 10) up = i;
    if (up >= 0) {
        const auto table = [](int i, std::uint32_t v) { std::memcpy(&ps2::g_ram[wheel::actions()[i].place], &v, 4); };
        for (int i = 0; i < count; ++i)
            if (wheel::actions()[i].place) table(i, static_cast<std::uint32_t>(wheel::actions()[i].button));
        table(wheel::kGas, 10), table(wheel::kBrake, 9), table(up, 14);
        drive(true);
        move(p, 0, 0), press(wheel::active.map[up].index, true);
        auto a = poll_state(0);
        check(buttons(a) == ((1u << 9) | (1u << 13)) && a[20] > 20 && a[20] < 140 && !a[15], "driving with a changed KEY CONFIG: gas on R2 half (%d), gear up on Circle", a[20]);
        drive(false), pump(), a = poll_state(0);
        check(buttons(a) == ((1u << 14) | (1u << 9)), "in a menu they are Cross and R2: %04X", buttons(a));
        press(wheel::active.map[up].index, false), move(p, 0, 32767);
        for (int i = 0; i < count; ++i)
            if (wheel::actions()[i].place) table(i, static_cast<std::uint32_t>(wheel::actions()[i].button));
    }

    // a single line, an empty one, the same button twice, stopping
    const int pause = line(4), first = line(12);
    wheel::clear(pause);
    press(made[pause], true);
    check(!buttons(poll_state(0)) && wheel::text(pause) == "-", "an emptied line does nothing");
    press(made[pause], false);
    wheel::ask(pause, false, now), wait(1200), press(made[first], true), wait(100), press(made[first], false), wait(400);
    check(!wheel::asking() && wheel::active.twin(pause) == first && wheel::text(pause).find("also: ") != std::string::npos, "the same button twice is said: %s", wheel::text(pause).c_str());
    wheel::ask(pause, false, now), wait(1200), press(made[pause], true), wait(100), press(made[pause], false), wait(400);
    check(wheel::active.twin(pause) < 0, "and another one puts it right");
    const auto before = wheel::active.map[pause];
    wheel::ask(pause, false, now), wait(1200), wheel::skip(now);
    check(!wheel::asking() && wheel::active.map[pause].same(before), "left as it is");
    wheel::ask(0, true, now), wait(1200), wheel::stop();
    check(!wheel::asking() && wheel::ready, "stopped: the old setting stays");
    pump(), poll_state(0);

    // steering
    move(w, 0, 600);
    check(poll_state(0)[7] == 128, "dead zone");
    move(w, 0, 32767);
    check(poll_state(0)[7] == 0, "inverted steering left");
    move(w, 0, -32768);
    check(poll_state(0)[7] == 255, "inverted steering right");
    {
        // PS2_PAD_WHEEL_CURVE: a game that ignores <dead> steps and raises the rest to <power> gets back the position of the wheel.
        // PS2_PAD_WHEEL_CURVE_BAD=1: the window code has to refuse the value and pass the wheel on unchanged.
        double dead = 0, power = 1;
        const char *spec = SDL_getenv("PS2_PAD_WHEEL_CURVE");
        if (spec && !SDL_getenv("PS2_PAD_WHEEL_CURVE_BAD")) std::sscanf(spec, "%lf,%lf", &dead, &power);
        double worst = 0;
        int last = 256, back = 0, centre = 0;
        for (int raw = -32768; raw <= 32767; raw += 257) {  // this wheel is set up the wrong way round: right is negative
            move(w, 0, raw);
            const int x = poll_state(0)[7];
            if (x > last) ++back;
            last = x;
            const double turn = std::clamp((std::abs(raw) / 32767.5 - 0.03) / 0.97, 0.0, 1.0), stick = std::abs(x - 128) / (x > 128 ? 127.0 : 128.0);
            const double game = std::pow(std::max(0.0, stick - dead / 127) / (1 - dead / 127), power);
            worst = std::max(worst, std::abs(game - turn));
            if (turn == 0 && x != 128) ++centre;
        }
        check(worst < 0.02, "steering in the game follows the wheel (dead %g, power %g), largest difference %.3f of full lock", dead, power, worst);
        check(back == 0 && centre == 0, "steering never goes back and rests at the centre");
    }
    move(w, 0, 0);
    // pedals. PS2_PAD_PEDAL_STICK: in this game they move the right stick
    if (const char *spec = SDL_getenv("PS2_PAD_PEDAL_STICK")) {
        int r[4] = {};
        check(std::sscanf(spec, "%d-%d,%d-%d", &r[0], &r[1], &r[2], &r[3]) == 4, "readable range");
        const auto half = [&](int i) { return r[i] + 123 * (r[i + 1] - r[i]) / 254.0; };
        move(p, 0, 0);
        auto a = poll_state(0);
        check(!buttons(a) && std::abs(a[6] - half(0)) <= 1, "half throttle: no button, stick at %d", a[6]);
        press(made[line(15)], true);
        a = poll_state(0);
        check(buttons(a) == 0x4000 && a[15] == 255 && std::abs(a[6] - 128) <= 1, "digital Cross wins over the pedal");
        press(made[line(15)], false);
        move(p, 1, 0);
        a = poll_state(0);
        check(!buttons(a) && std::abs(a[6] - half(2)) <= 1, "both half: the stick brakes at %d", a[6]);
        move(p, 0, -32768), move(p, 1, 32767);
        a = poll_state(0);
        check(buttons(a) == 0x4000 && a[6] == r[3], "both down: Cross, and the stick brakes at %d", a[6]);
        move(p, 1, -32768);
        a = poll_state(0);
        check(!buttons(a) && a[6] == r[1], "full throttle: stick at %d", a[6]);
        move(p, 0, 32767);
        a = poll_state(0);
        check(!buttons(a) && std::abs(a[6] - 128) <= 1, "released pedals");
        wheel::close();
        std::filesystem::remove(file);
        std::printf("wheel test: %d checks, %d failed\n", g_checks, g_failed);
        return g_failed != 0;
    }
    int gas_low = 1, gas_high = 255, brake_low = 1, brake_high = 255;
    if (const char *range = SDL_getenv("PS2_PAD_PEDAL_RANGE"); range && !SDL_getenv("PS2_PAD_PEDAL_RANGE_BAD"))
        check(std::sscanf(range, "%d-%d,%d-%d", &gas_low, &gas_high, &brake_low, &brake_high) == 4, "test pedal range");
    // the middle of each virtual pedal gives raw pressure 124
    const int gas_mid = gas_low + static_cast<int>((gas_high - gas_low) * (123.0 / 254.0) + 0.5);
    const int brake_mid = brake_low + static_cast<int>((brake_high - brake_low) * (123.0 / 254.0) + 0.5);
    move(p, 0, 0), move(p, 1, 0);
    auto a = poll_state(0);
    check(a[1] == 0x79 && buttons(a) == 0xc000 && a[15] == gas_mid && a[16] == brake_mid && !a[19] && !a[20], "both pedals half, no L2 or R2: %d %d", a[15], a[16]);
    if (const int choose = line(15); choose >= 0) {
        press(made[choose], true);
        check(poll_state(0)[15] == 255 && poll_state(0)[16] == brake_mid, "the button for Cross wins over the pedal");
        press(made[choose], false);
        check(poll_state(0)[15] == gas_mid, "then the pedal's pressure is back");
    }
    move(p, 0, -32768), move(p, 1, 32767);
    check(poll_state(0)[15] == gas_high && poll_state(0)[16] == brake_high, "full pedal pressure");
    move(p, 0, 32767), move(p, 1, -32768);
    a = poll_state(0);
    check(!buttons(a) && !a[15] && !a[16], "released pedals");

    // steering asked for once more, with the wheel resting a little to the side: the middle of the axis is straight all the same
    move(w, 0, 900), wheel::ask(wheel::kRight, false, now), wait(1200), move(w, 0, -32768), wait(1200), move(w, 0, 0), wait(400);
    check(!wheel::asking() && wheel::ready && !wheel::active.map[wheel::kRight].idle && !wheel::active.map[wheel::kLeft].idle, "a line that was asked for alone counts from the middle");
    check(released_reads(), "a released version also reads a line that was asked for alone");
    const auto asked = wheel::active.map;
    wheel::load(file);
    {
        bool same = wheel::ready;
        for (std::size_t i = 0; i < asked.size(); ++i) same = same && wheel::active.map[i].same(asked[i]) && wheel::active.map[i].idle == asked[i].idle && wheel::active.map[i].end == asked[i].end;
        check(same, "this version reads its own part");
    }

    // what players have from the released versions: the wheel stood a little to the side, and full lock is at the end of the axis or after a third of it
    for (const bool sooner : {false, true}) {
        std::string kept;
        {
            std::ifstream in(file);
            kept.assign(std::istreambuf_iterator<char>(in), {});
        }
        {
            std::ofstream old(file);
            old << "wheel-v1 3 100\n";
            for (int i = 0; i < 4; ++i)
                old << asked[i].id << ' ' << asked[i].index << ' ' << (i < wheel::kGas ? 900 : asked[i].idle) << ' '
                    << (i >= wheel::kGas || !sooner ? asked[i].end : i == wheel::kLeft ? 12000 : -10000) << '\n';
            for (int i = 0; i < 5; ++i) old << "- -1 0 0\n";
        }
        released_wheel::load(file);
        move(w, 0, 0), wheel::load(file), pump(), poll_state(0);
        const int left = sooner ? 11100 : 32767, right = sooner ? -10900 : -32768;
        const auto at = [&](int raw) { return move(w, 0, raw), static_cast<int>(poll_state(0)[7]); };
        const int straight = at(0), full_left = at(left), full_right = at(right), half_left = at(left / 2), half_right = at(right / 2);
        check(released_wheel::ready && wheel::ready && straight == 128 && full_left == 0 && full_right == 255 && half_left > 0 && half_left < 128 && half_right > 128 && half_right < 255,
              "a released version's file, full lock %s: %d %d %d %d %d", sooner ? "after a third" : "at the end", full_left, half_left, straight, half_right, full_right);
        move(w, 0, 0);
        std::ofstream(file) << kept;
    }

    // a file of the version before
    wheel::load(file);
    {
        const auto &m = wheel::active.map;
        std::ofstream old(file);
        old << "wheel-v1 3 100\n";
        for (int i = 0; i < 4; ++i) old << m[i].id << ' ' << m[i].index << ' ' << m[i].idle << ' ' << m[i].end << '\n';
        for (int i = 0; i < 5; ++i) old << (i == 2 ? "-" : m[0].id) << ' ' << (i == 2 ? -1 : i) << " 0 0\n";
    }
    wheel::load(file);
    pump(), poll_state(0);
    constexpr int bits[] = {10, 11, -1, 14, 3};
    for (int i = 0; i < 5; ++i) {
        press(i, true);
        const unsigned got = buttons(poll_state(0));
        press(i, false);
        if (i != 3 || line(15) >= 0) check(got == (bits[i] < 0 ? 0u : 1u << bits[i]), "wheel.ini of the version before, button %d: %04X", i + 1, got);
    }

    move(p, 0, -32768);
    SDL_JoystickClose(p);
    SDL_JoystickDetachVirtual(pi), pump();
    check(!buttons(poll_state(0)) && !wheel::armed, "unplugging the pedals releases the accelerator");
    // both pedals on one axis of the wheel, everything else left out
    wheel::ask(0, true, now), wait(1200);
    move(w, 0, 32767), wait(1200), move(w, 0, 0), wait(400), move(w, 0, -32768), wait(1200), move(w, 0, 0), wait(400);
    move(w, 1, 32767), wait(1200), move(w, 1, 0), wait(400), move(w, 1, -32768), wait(1200), move(w, 1, 0), wait(400);
    while (wheel::asking()) wheel::skip(now);
    pump(), poll_state(0);
    move(w, 1, 32767);
    check(wheel::ready && buttons(poll_state(0)) == 0x4000 && poll_state(0)[15] == gas_high, "one axis for both pedals: accelerator");
    move(w, 1, -32768);
    check(buttons(poll_state(0)) == 0x8000 && poll_state(0)[16] == brake_high, "one axis for both pedals: brake");
    SDL_JoystickClose(w);
    SDL_JoystickDetachVirtual(wi), pump();
    check(!buttons(poll_state(0)) && poll_state(0)[7] == 128, "wheel unplugged: nothing pressed, straight");
    wheel::ask(0, true, now);
    check(!wheel::asking() && !wheel::notice.empty(), "without a wheel: %s", wheel::notice.c_str());
    wheel::close();
    std::filesystem::remove(file);
    SDL_Quit();
    std::printf("wheel test: %d checks, %d failed\n", g_checks, g_failed);
    return g_failed ? 1 : 0;
}

SDL_Joystick *plug_unknown(int axes, int buttons, int hats, std::initializer_list<int> triggers, SDL_JoystickType type);
void unplug_unknown(SDL_Joystick *j);

// Which port a controller gets when it comes back, and what the game sees meanwhile (host/pad_ports.hpp).
void test_ports() {
    std::printf("controllers that come back\n");
    using pad_ports::Mark;
    SDL_JoystickGUID one{}, two{};
    one.data[0] = 1, two.data[0] = 2;
    const auto like = [](const Mark &a, const Mark &b) { return pad_ports::likeness(a, b); };
    check(!like({}, {}) && !like({true, one, "", ""}, {true, two, "", ""}), "another model is another controller");
    check(like({true, one, "s1", ""}, {true, two, "s1", ""}), "the same serial by cable and by radio: the same controller");
    check(!like({true, one, "s1", "p"}, {true, one, "s2", "p"}), "two of one model with their own serials are told apart");
    check(like({true, one, "s", "p1"}, {true, one, "s", "p1"}) > like({true, one, "s", "p1"}, {true, one, "s", "p2"}), "a serial that all have: the socket decides");
    check(!like({true, one, "", "p"}, {true, two, "", "p"}), "another model in the same socket is another controller");

    const auto on = [](int port) { return exchange(port, {0x01, 0x42, 0x00, 0x00, 0x00})[1] != 0xFF; };
    const auto drives = [](int n, int port) {  // Circle on controller n arrives in this port and in no other
        button(n, SDL_CONTROLLER_BUTTON_B, true);
        const bool here = buttons(poll_state(port)) == (1u << 13), there = buttons(poll_state(1 - port)) == (1u << 13);
        button(n, SDL_CONTROLLER_BUTTON_B, false);
        return here && !there;
    };
    const auto in = [](int n) { plug(n), pump(); };
    const auto out = [](int n) { unplug(n), pump(); };
    const auto later = [] { for (std::uint64_t i = 0; i <= pad_ports::kEmptyFrames; ++i) pump(); };
    const auto key = [](SDL_Scancode code) {
        SDL_Event e{};
        e.type = SDL_KEYDOWN;
        e.key.keysym.scancode = code;
        SDL_PushEvent(&e);
        pump();
    };
    const auto swap = [&] {  // quick menu, Change keys, the last line above "Restore"
        key(SDL_SCANCODE_F1);
        for (SDL_Scancode k : {SDL_SCANCODE_UP, SDL_SCANCODE_UP, SDL_SCANCODE_RETURN, SDL_SCANCODE_UP, SDL_SCANCODE_UP, SDL_SCANCODE_UP, SDL_SCANCODE_RETURN}) key(k);
        key(SDL_SCANCODE_F1);
        pump();
    };
    in(0), in(1);
    set_up_pad(1);
    check(drives(0, 0) && drives(1, 1), "A is player 1, B player 2");
    button(0, SDL_CONTROLLER_BUTTON_BACK, true), button(0, SDL_CONTROLLER_BUTTON_START, true);
    button(0, SDL_CONTROLLER_BUTTON_START, false), button(0, SDL_CONTROLLER_BUTTON_BACK, false);
    check(!drives(0, 0) && drives(0, 0), "Select and Start together open the quick menu: Circle closes it and is not the game's, the next one is");
    out(1), out(0);
    check(on(0) == !pad_ports::kEmptyFrames && !on(1), "both pulled out: port 1 follows PS2_PAD_EMPTY, port 2 is empty");
    in(1);
    check(drives(1, 1), "B comes back first and is player 2 again");
    in(0);
    check(on(0) && drives(0, 0) && drives(1, 1), "A comes back and is player 1 again");
    out(0);
    check(on(0) == !pad_ports::kEmptyFrames && on(1), "A pulled out: port 1 follows PS2_PAD_EMPTY, port 2 is not disturbed");
    in(0);
    check(on(0) && drives(0, 0), "A back at once: port 1 has it again");
    unplug(0), plug(0), pump();
    check(on(0), "a break shorter than one picture is not shown to the game");
    drives(0, 0), out(0), later();
    tt_test_keys[SDL_SCANCODE_RETURN] = 1, pump();
    check(buttons(poll_state(0)) == 0x4000, "a moment later the keyboard has port 1");
    tt_test_keys[SDL_SCANCODE_RETURN] = 0, pump();
    in(0), drives(0, 0);
    tt_test_keys[SDL_SCANCODE_RETURN] = 1, pump();
    tt_test_keys[SDL_SCANCODE_RETURN] = 0, pump();
    out(0);
    check(on(0), "player 1 used the keyboard last: a controller that goes to sleep does not empty the port");
    in(0), drives(0, 0);
    key(SDL_SCANCODE_F1);
    unplug(0);
    for (std::uint64_t i = 0; i < 2 * pad_ports::kEmptyFrames; ++i) poll_input();  // no frame of the game
    key(SDL_SCANCODE_F1);
    check(on(0) == !pad_ports::kEmptyFrames, "unplugging in the quick menu honours PS2_PAD_EMPTY");
    later();
    check(on(0), "and then the keyboard");
    in(0), swap();
    check(drives(0, 1) && drives(1, 0), "swapped in the quick menu: A is player 2, B player 1");
    out(1), out(0), in(0), in(1);
    check(drives(0, 1) && drives(1, 0), "both come back to the ports that the player chose");
    out(1), later(), swap();
    check(on(0) && !on(1) && drives(0, 0), "alone with A, swapped: A is player 1");
    out(0), later(), in(1);
    check(drives(1, 1), "B had port 2 last");
    in(0);
    check(drives(0, 0), "A had port 1 last");
    out(1);
    if (ps2::os::env("PS2_PAD_GUESS") != "0") {
        const auto join = [] {  // a pad without a layout takes its port with its first button
            SDL_Joystick *j = plug_unknown(6, 24, 1, {}, SDL_JOYSTICK_TYPE_UNKNOWN);
            SDL_JoystickSetVirtualButton(j, 0, SDL_PRESSED), pump();
            SDL_JoystickSetVirtualButton(j, 0, SDL_RELEASED), pump();
            return j;
        };
        SDL_GameController *none[pad_ports::kMost] = {};
        SDL_Joystick *u = join();
        check(on(0) && on(1), "one without a layout is player 2");
        const SDL_JoystickGUID model = SDL_JoystickGetGUID(u);
        unplug_unknown(u), pump();
        check(!on(1) && pad_ports::missed(model, none, 2) && !pad_ports::missed(two, none, 2), "pulled out: its model is missed, another one is not");
        out(0), later();
        u = join();
        check(on(1), "back before player 1: player 2 again");
        unplug_unknown(u), pump();
    } else {
        out(0);
    }
    later();
}

// Pads without a layout in SDL (host/pad_guess.hpp), as Windows shows them: a number of buttons, axes and hats, and no more.
SDL_Joystick *plug_unknown(int axes, int buttons, int hats, std::initializer_list<int> triggers, SDL_JoystickType type = SDL_JOYSTICK_TYPE_UNKNOWN) {
    SDL_VirtualJoystickDesc desc;
    SDL_zero(desc);
    desc.version = SDL_VIRTUAL_JOYSTICK_DESC_VERSION;
    desc.type = static_cast<Uint16>(type);
    desc.naxes = static_cast<Uint16>(axes);
    desc.nbuttons = static_cast<Uint16>(buttons);
    desc.nhats = static_cast<Uint16>(hats);
    desc.vendor_id = 0x2DC8;  // 8BitDo; the product number tells the cases of this test apart
    desc.product_id = static_cast<Uint16>(0x7000 + axes * 256 + buttons + static_cast<int>(triggers.size() ? *triggers.begin() : 0) * 32);
    desc.name = "Controller with some axes, buttons and a hat";
    const int device = SDL_JoystickAttachVirtualEx(&desc);
    SDL_Joystick *j = device >= 0 ? SDL_JoystickOpen(device) : nullptr;
    if (!j) return nullptr;
    for (int a : triggers) SDL_JoystickSetVirtualAxis(j, a, SDL_JOYSTICK_AXIS_MIN);
    pump();
    return j;
}

void unplug_unknown(SDL_Joystick *j) {
    const SDL_JoystickID id = SDL_JoystickInstanceID(j);
    SDL_JoystickClose(j);
    for (int i = 0; i < SDL_NumJoysticks(); ++i)
        if (SDL_JoystickGetDeviceInstanceID(i) == id) {
            SDL_JoystickDetachVirtual(i);
            break;
        }
    pump();
}

void test_unknown_pads(bool classic) {
    struct Case { const char *name; int axes, buttons, hats; std::initializer_list<int> triggers; int cross, circle, square, triangle, l1, r1, start, r2_axis, r2_button, stick_x; };
    const Case cases[] = {
        {"6 axes, 24 buttons, hat, triggers on 2 and 5 (8BitDo, D-input)", 6, 24, 1, {2, 5}, 0, 1, 3, 4, 6, 7, 11, 5, -1, 3},
        {"6 axes, 16 buttons, hat, triggers on 3 and 4", 6, 17, 1, {3, 4}, 0, 1, 3, 4, 6, 7, 11, 4, -1, 2},
        {"6 axes, 24 buttons, hat, only trigger buttons", 6, 25, 1, {}, 0, 1, 3, 4, 6, 7, 11, -1, 9, 3},
        {"4 axes, 12 buttons, hat", 4, 12, 1, {}, 1, 2, 0, 3, 4, 5, 9, -1, 7, 2},
        {"5 axes, 10 buttons, hat", 5, 10, 1, {}, 0, 1, 2, 3, 4, 5, 7, -1, -1, 3},
        {"2 axes, 10 buttons (d-pad only)", 2, 10, 0, {}, 0, 1, 2, 3, 4, 5, 7, -1, -1, -1},
    };
    for (const Case &c : cases) {
        std::printf("unknown pad: %s\n", c.name);
        SDL_Joystick *j = plug_unknown(c.axes, c.buttons, c.hats, c.triggers);
        check(j && !SDL_IsGameController(SDL_NumJoysticks() - 1), "SDL knows no layout for it");
        if (!j) continue;
        auto press = [&](int b, bool down) { SDL_JoystickSetVirtualButton(j, b, down ? SDL_PRESSED : SDL_RELEASED); pump(); };
        press(c.cross, true);
        check(buttons(poll_state(0)) == 0, "the first press only lets it join");
        press(c.cross, false);
        poll_state(0);
        const std::pair<int, int> map[] = {{c.cross, 14}, {c.circle, 13}, {c.square, 15}, {c.triangle, 12}, {c.l1, 10}, {c.r1, 11}, {c.start, 3}};
        for (const auto &[b, bit] : map) {
            press(b, true);
            check(buttons(poll_state(0)) == (1u << bit), "button %d: %04X, expected bit %d", b, buttons(poll_state(0)), bit);
            press(b, false);
        }
        if (c.hats) SDL_JoystickSetVirtualHat(j, 0, SDL_HAT_UP);
        else SDL_JoystickSetVirtualAxis(j, 1, SDL_JOYSTICK_AXIS_MIN);
        pump();
        check(buttons(poll_state(0)) & 0x10, "d-pad up: %04X", buttons(poll_state(0)));
        if (c.hats) SDL_JoystickSetVirtualHat(j, 0, SDL_HAT_CENTERED);
        else SDL_JoystickSetVirtualAxis(j, 1, 0);
        SDL_JoystickSetVirtualAxis(j, 0, SDL_JOYSTICK_AXIS_MIN);
        pump();
        check(poll_state(0)[7] < 8, "left stick to the left: %02X", poll_state(0)[7]);
        SDL_JoystickSetVirtualAxis(j, 0, 0);
        if (classic && c.stick_x >= 0) {
            SDL_JoystickSetVirtualAxis(j, c.stick_x, SDL_JOYSTICK_AXIS_MAX);
            pump();
            check(poll_state(0)[5] > 0xF0, "right stick to the right: %02X", poll_state(0)[5]);
            SDL_JoystickSetVirtualAxis(j, c.stick_x, 0);
        }
        if (classic && c.r2_axis >= 0) {
            SDL_JoystickSetVirtualAxis(j, c.r2_axis, 0);
            pump();
            const int half = poll_state(0)[20];
            check(half > 0x50 && half < 0xB0, "right trigger half pressed: R2 pressure %02X", half);
            SDL_JoystickSetVirtualAxis(j, c.r2_axis, SDL_JOYSTICK_AXIS_MIN);
        }
        pump();
        if (classic && c.r2_button >= 0) {
            press(c.r2_button, true);
            check(buttons(poll_state(0)) == (1u << 9), "right trigger button: %04X", buttons(poll_state(0)));
            press(c.r2_button, false);
        }
        unplug_unknown(j);
    }
    std::printf("devices that nobody touches\n");
    SDL_Joystick *phantom = plug_unknown(6, 32, 1, {}), *wheel_like = plug_unknown(4, 14, 1, {}, SDL_JOYSTICK_TYPE_WHEEL);
    plug(0);
    pump();
    button(0, SDL_CONTROLLER_BUTTON_A, true);
    check(buttons(poll_state(0)) == (1u << 14), "a known pad plugged in later is still player 1: %04X", buttons(poll_state(0)));
    button(0, SDL_CONTROLLER_BUTTON_A, false);
    check(exchange(1, {0x01, 0x42, 0x00, 0x00, 0x00})[1] == 0xFF, "port 2 is empty");
    unplug(0);
    unplug_unknown(wheel_like);
    unplug_unknown(phantom);
}

// The list of layouts (PS2_PAD_LIST): every 8BitDo entry for Windows on a virtual pad with that product number, each button, hat and axis it
// names pressed alone. Virtual pads have a connection of their own, so this takes the way of an entry for another connection.
int test_list(const std::string &path) {
    std::FILE *f = ps2::os::open(path, "rb");
    check(f != nullptr, "the list can be read");
    if (!f) return 1;
    struct Target { const char *field; int bit; int at; bool low; };  // at: the byte of the answer that a stick moves
    const Target targets[] = {{"a", 14, 0, false}, {"b", 13, 0, false}, {"x", 15, 0, false}, {"y", 12, 0, false}, {"leftshoulder", 10, 0, false}, {"rightshoulder", 11, 0, false},
        {"leftstick", 1, 0, false}, {"rightstick", 2, 0, false}, {"start", 3, 0, false}, {"lefttrigger", 8, 0, false}, {"righttrigger", 9, 0, false}, {"dpup", 4, 0, false}, {"dpdown", 6, 0, false},
        {"dpleft", 7, 0, false}, {"dpright", 5, 0, false}, {"leftx", 0, 7, false}, {"lefty", 0, 8, false}, {"rightx", 0, 5, false}, {"righty", 0, 6, false}};
    char line[2048];
    int entries = 0, last = -1;
    while (std::fgets(line, sizeof line, f)) {
        const std::string s = line;
        if (s.size() < 40 || s.compare(8, 8, "c82d0000") || s.find("platform:Windows,") == std::string::npos) continue;
        const int product = static_cast<int>(std::strtol((s.substr(18, 2) + s.substr(16, 2)).c_str(), nullptr, 16));
        if (product == last) continue;
        last = product;
        ++entries;
        SDL_VirtualJoystickDesc desc;
        SDL_zero(desc);
        desc.version = SDL_VIRTUAL_JOYSTICK_DESC_VERSION;
        desc.naxes = 6;
        desc.nbuttons = 24;
        desc.nhats = 1;
        desc.vendor_id = 0x2DC8;
        desc.product_id = static_cast<Uint16>(product);
        desc.name = "Controller with some axes, buttons and a hat";
        const int device = SDL_JoystickAttachVirtualEx(&desc);
        SDL_Joystick *j = device >= 0 ? SDL_JoystickOpen(device) : nullptr;
        if (entries == 1) {  // two pads of one model at once, as when both are connected before the game starts
            desc.name = "The same model with another name";
            const int second = SDL_JoystickAttachVirtualEx(&desc);
            SDL_Joystick *k = second >= 0 ? SDL_JoystickOpen(second) : nullptr;
            pump();
            const std::size_t at = s.find(",a:b");
            const int cross = at == std::string::npos ? 0 : std::atoi(s.c_str() + at + 4);
            if (k) SDL_JoystickSetVirtualButton(k, cross, SDL_PRESSED);
            pump();
            check(buttons(exchange(0, {0x01, 0x42, 0x00, 0x00, 0x00})) == 0, "two pads of one model: the first one is still");
            check(buttons(exchange(1, {0x01, 0x42, 0x00, 0x00, 0x00})) == 0x4000, "two pads of one model: the second one joins too and presses cross");
            if (k) unplug_unknown(k);
        }
        pump();
        const std::string name = s.substr(33, s.find(',', 33) - 33);
        int right = 0, wrong = 0;
        std::string which;
        poll_state(0);
        for (const Target &t : targets) {
            const std::string key = std::string(",") + t.field + ":";
            const std::size_t at = s.find(key);
            if (at == std::string::npos) continue;
            std::string v = s.substr(at + key.size(), s.find(',', at + 1) - at - key.size());
            const char sign = v[0] == '+' || v[0] == '-' ? v[0] : ' ';
            if (sign != ' ') v.erase(0, 1);
            const int n = std::atoi(v.c_str() + 1), rest = t.at || sign != ' ' ? 0 : SDL_JOYSTICK_AXIS_MIN;
            auto set = [&](bool on) {
                if (v[0] == 'b') SDL_JoystickSetVirtualButton(j, n, on ? SDL_PRESSED : SDL_RELEASED);
                else if (v[0] == 'h') SDL_JoystickSetVirtualHat(j, n, static_cast<Uint8>(on ? std::atoi(v.c_str() + v.find('.') + 1) : SDL_HAT_CENTERED));
                else SDL_JoystickSetVirtualAxis(j, n, static_cast<Sint16>(on ? (sign == '-' ? SDL_JOYSTICK_AXIS_MIN : SDL_JOYSTICK_AXIS_MAX) : rest));
                pump();
            };
            if (v[0] == 'a' && rest) set(false);
            set(true);
            const auto a = poll_state(0);
            const bool ok = t.at ? a[t.at] > 0xF0 || a[t.at] < 0x10 : (buttons(a) >> t.bit & 1) != 0;
            set(false);
            if (v[0] == 'a' && rest) SDL_JoystickSetVirtualAxis(j, n, 0);
            pump();
            ok ? ++right : ++wrong;
            if (!ok) which += std::string(" ") + t.field;
        }
        check(j && right >= 8 && !wrong, "%04x %-24s %2d right, %d wrong%s", product, name.c_str(), right, wrong, which.c_str());
        if (j) unplug_unknown(j);
    }
    std::fclose(f);
    check(entries > 50, "%d entries tried", entries);
    std::printf("list test: %d checks, %d failed\n", g_checks, g_failed);
    SDL_Quit();
    return g_failed ? 1 : 0;
}

void test_start_hint() {
    const auto shown = [](int pictures, bool wanted, int menu_at, int other_until) {
        start_hint::Hint hint;
        int times = 0, first = 0;
        for (int i = 1; i <= pictures; ++i)
            if (hint.due(wanted, i == menu_at, i < other_until) && ++times == 1) first = i;
        return std::pair<int, int>{times, first};
    };
    const int n = start_hint::kPictures;
    check(shown(1000, true, 0, 0) == std::pair<int, int>{1, n}, "the start hint comes once, after the first second of pictures");
    check(shown(1000, true, 0, 700) == std::pair<int, int>{1, 700}, "it waits for another note to go");
    check(shown(1000, true, 10, 0).first == 0, "not after the player has opened the menu");
    check(shown(1000, false, 0, 0).first == 0, "PS2_START_HINT=0 leaves it out");
}

// What a game reads from a controller of each kind, for the same movements: a DualSense has to be read like any other.
std::vector<std::vector<std::uint8_t>> movements(bool dualsense) {
    g_as_dualsense = dualsense;
    plug(0, dualsense ? "DualSense Wireless Controller" : "a plain controller");
    g_as_dualsense = false;
    pump();
    set_up_pad(0);
    if (dualsense) check(SDL_GameControllerTypeForIndex(SDL_NumJoysticks() - 1) == SDL_CONTROLLER_TYPE_PS5, "SDL knows it as a DualSense");
    std::vector<std::vector<std::uint8_t>> read{poll_state(0)};
    for (const int value : {-32768, -16384, 16384, 32767, 0}) axis(0, SDL_CONTROLLER_AXIS_LEFTX, value), read.push_back(poll_state(0));
    for (const SDL_GameControllerAxis side : {SDL_CONTROLLER_AXIS_TRIGGERLEFT, SDL_CONTROLLER_AXIS_TRIGGERRIGHT})
        for (const int value : {8192, 16384, 32767, 0}) trigger(0, side, value), read.push_back(poll_state(0));
    for (const Expect &k : kButtons)
        for (const bool down : {true, false}) button(0, k.sdl, down), read.push_back(poll_state(0));
    unplug(0);
    pump();
    return read;
}

void test_dualsense() {
    std::printf("a DualSense (SDL's virtual controller with its numbers)\n");
    const auto plain = movements(false), sony = movements(true);
    std::size_t kinds = 0;
    for (std::size_t i = 1; i < plain.size(); ++i) kinds += plain[i] != plain[0];
    check(kinds >= std::size(kButtons) + 6, "%zu of %zu movements are seen by the game", kinds, plain.size() - 1);
    check(plain == sony, "steering, triggers and buttons reach the game as from any other controller");
}

// tests/dualsense.py: a controller from outside this program. What a game reads from port 1, whenever it changes; ends when it is stopped.
int watch() {
    std::vector<std::uint8_t> before;
    for (bool found = false;; SDL_Delay(2)) {
        pump();
        if (!found) {
            for (int i = 0; i < SDL_NumJoysticks() && !found; ++i) {
                SDL_GameController *pad = SDL_GameControllerFromInstanceID(SDL_JoystickGetDeviceInstanceID(i));
                if (!pad) continue;
                const char *path = SDL_GameControllerPath(pad);
                std::printf("controller %s %s %s\n", SDL_GameControllerGetType(pad) == SDL_CONTROLLER_TYPE_PS5 ? "DualSense" : "other", path ? path : "?", SDL_GameControllerName(pad));
                set_up_pad(0);
                found = true;
            }
            continue;
        }
        const auto now = poll_state(0);
        if (now == before) continue;
        before = now;
        std::printf("reads %04X", buttons(now));
        for (std::size_t i = 5; i < now.size(); ++i) std::printf(" %02X", now[i]);
        std::printf("\n");
    }
}

int main(int argc, char **argv) {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    SDL_SetMainReady();
    if (SDL_Init(SDL_INIT_GAMECONTROLLER) != 0) {
        std::printf("SDL: %s\n", SDL_GetError());
        return 1;
    }
    SDL_version v;
    SDL_GetVersion(&v);
    std::printf("SDL %d.%d.%d\n", v.major, v.minor, v.patch);
    for (int i = 0; i < SDL_NumJoysticks(); ++i)
        std::printf("note: a real controller is connected (%s); the checks below assume it is idle\n", SDL_JoystickNameForIndex(i));
    ps2::iop::sio2::reset();
    if (wheel::enabled()) return test_wheel();
    if (argc > 1 && !std::strcmp(argv[1], "watch")) return watch();
    pump();

    std::printf("port 1 with no controller (the keyboard drives it)\n");
    {
        const auto a = exchange(0, {0x01, 0x42, 0x00, 0x00, 0x00});
        check(a[1] == 0x41 && a[2] == 0x5A, "port 1 answers as a digital pad: %02X %02X", a[1], a[2]);
        check(buttons(a) == 0, "no button pressed: %04X", buttons(a));
    }

    std::printf("controller A plugged in\n");
    plug(0);
    pump();
    check(SDL_NumJoysticks() >= 1 && SDL_IsGameController(SDL_NumJoysticks() - 1), "SDL sees it as a game controller");
    set_up_pad(0);
    {
        const auto a = poll_state(0);
        check(a[1] == 0x79, "the pad driver switched port 1 to analog with pressure: mode %02X", a[1]);
        check(buttons(a) == 0 && a[5] == 0x80 && a[6] == 0x80 && a[7] == 0x80 && a[8] == 0x80, "at rest: buttons %04X, sticks %02X %02X %02X %02X",
              buttons(a), a[5], a[6], a[7], a[8]);
    }

    std::printf("the window goes to the background while a button and the stick are held\n");
    {
        const auto focus = [](Uint8 event) {
            SDL_Event e{};
            e.type = SDL_WINDOWEVENT;
            e.window.event = event;
            SDL_PushEvent(&e);
            pump();
        };
        const auto quiet = [] {  // no button, the sticks in the middle, no pressure
            const auto a = poll_state(0);
            return !buttons(a) && std::all_of(a.begin() + 5, a.begin() + 9, [](int v) { return v == 0x80; }) && std::all_of(a.begin() + 9, a.end(), [](int v) { return !v; });
        };
        SDL_JoystickSetVirtualAxis(g_virtual[0].joystick, SDL_CONTROLLER_AXIS_LEFTX, SDL_JOYSTICK_AXIS_MAX);
        button(0, SDL_CONTROLLER_BUTTON_A, true);
        check(!quiet(), "in front the game gets them");
        focus(SDL_WINDOWEVENT_FOCUS_LOST);
        check(quiet(), "in the background it gets nothing");
        focus(SDL_WINDOWEVENT_FOCUS_GAINED);
        check(quiet(), "in front again, a button that is still held stays blocked");
        SDL_JoystickSetVirtualAxis(g_virtual[0].joystick, SDL_CONTROLLER_AXIS_LEFTX, 0);
        button(0, SDL_CONTROLLER_BUTTON_A, false);
        pump();
        button(0, SDL_CONTROLLER_BUTTON_A, true);
        check(!quiet(), "let go and pressed again, it works");
        button(0, SDL_CONTROLLER_BUTTON_A, false);
        check(quiet(), "and is released");
    }

    std::printf("each button\n");
    for (const Expect &e : kButtons) {
        button(0, e.sdl, true);
        // the window holds Select back for 300 ms (the quick menu is Select, then Start), then gives it to the game
        if (e.sdl == SDL_CONTROLLER_BUTTON_BACK) {
            SDL_Delay(320);
            pump();
        }
        const auto a = poll_state(0);
        const bool pressure_ok = e.pressure < 0 || a[9 + e.pressure] == 0xFF;
        int others = 0;
        for (int i = 0; i < 12; ++i)
            if (i != e.pressure && a[9 + i]) ++others;
        check(buttons(a) == (1u << e.bit) && pressure_ok && !others, "%-24s buttons %04X%s", e.name, buttons(a),
              e.pressure < 0 ? "" : (std::string(", pressure ") + std::to_string(a[9 + e.pressure])).c_str());
        button(0, e.sdl, false);
        // a Select that was let go is still given to the game for 80 ms
        if (e.sdl == SDL_CONTROLLER_BUTTON_BACK) {
            SDL_Delay(120);
            pump();
        }
        check(buttons(poll_state(0)) == 0, "%-24s released", e.name);
    }
    button(0, SDL_CONTROLLER_BUTTON_GUIDE, true);
    // the Guide / Xbox / PS button has no PS2 button; it opens the quick menu (since 2026-10-26), which keeps every button from the game
    // until it is closed, and pressing Guide again closes it
    check(buttons(poll_state(0)) == 0, "Guide/Xbox/PS button: no PS2 button (it has none; it opens the quick menu)");
    button(0, SDL_CONTROLLER_BUTTON_GUIDE, false);
    button(0, SDL_CONTROLLER_BUTTON_A, true);
    check(buttons(poll_state(0)) == 0, "quick menu open: the game gets no button");
    button(0, SDL_CONTROLLER_BUTTON_A, false);
    button(0, SDL_CONTROLLER_BUTTON_GUIDE, true);
    button(0, SDL_CONTROLLER_BUTTON_GUIDE, false);

    const char *profile = SDL_getenv("PS2_PAD_PROFILE");
    const bool racing = profile && std::string(profile) == "racing-triggers";
    std::printf("triggers with pressure (%s layout)\n", racing ? "racing" : "classic");
    for (const auto &[sdl, name, bit, index] : {
             std::tuple{SDL_CONTROLLER_AXIS_TRIGGERLEFT, racing ? "LT -> square" : "LT -> L2", racing ? 15 : 8, racing ? 16 : 19},
             std::tuple{SDL_CONTROLLER_AXIS_TRIGGERRIGHT, racing ? "RT -> cross" : "RT -> R2", racing ? 14 : 9, racing ? 15 : 20}}) {
        for (const int value : {1000, 8192, 16384, 32767}) {
            trigger(0, sdl, value);
            const auto a = poll_state(0);
            const bool down = value > 2000;
            const int want = down ? std::max(1, value * 255 / 32767) : 0;
            const int got = a[index];
            check(buttons(a) == (down ? (1u << bit) : 0u) && (value == 32767 ? got == 255 : std::abs(got - want) <= 2), "%s at %5d: %s, pressure %3d (expected about %d)", name, value,
                  (buttons(a) >> bit) & 1u ? "pressed" : "not pressed", got, want);
        }
        trigger(0, sdl, 0);
        const auto released = poll_state(0);
        check(buttons(released) == 0 && released[index] == 0, "%s released", name);
    }

    if (racing) {
        trigger(0, SDL_CONTROLLER_AXIS_TRIGGERRIGHT, 16384);
        button(0, SDL_CONTROLLER_BUTTON_A, true);
        const auto combined = poll_state(0);
        check(buttons(combined) == (1u << 14) && combined[15] == 255, "face button takes precedence over partial trigger");
        button(0, SDL_CONTROLLER_BUTTON_A, false);
        const auto trigger_only = poll_state(0);
        check(buttons(trigger_only) == (1u << 14) && std::abs(trigger_only[15] - 127) <= 2, "releasing face button restores trigger pressure");
        trigger(0, SDL_CONTROLLER_AXIS_TRIGGERRIGHT, 0);
    }

    std::printf("sticks\n");
    struct StickCase {
        SDL_GameControllerAxis sdl;
        const char *name;
        int byte;
    };
    for (const StickCase &s : {StickCase{SDL_CONTROLLER_AXIS_LEFTX, "left stick x", 7}, StickCase{SDL_CONTROLLER_AXIS_LEFTY, "left stick y", 8},
                               StickCase{SDL_CONTROLLER_AXIS_RIGHTX, "right stick x", 5}, StickCase{SDL_CONTROLLER_AXIS_RIGHTY, "right stick y", 6}}) {
        std::string seen;
        bool ok = true;
        for (const auto &[value, want] : {std::pair{-32768, 0x00}, std::pair{-16384, 0x40}, std::pair{0, 0x80}, std::pair{16384, 0xC0}, std::pair{32767, 0xFF}}) {
            axis(0, s.sdl, value);
            const auto a = poll_state(0);
            ok = ok && a[s.byte] == want && buttons(a) == 0;
            for (int b = 5; b <= 8; ++b)
                if (b != s.byte && a[b] != 0x80) ok = false;
            char text[16];
            std::snprintf(text, sizeof text, " %02X", a[s.byte]);
            seen += text;
        }
        axis(0, s.sdl, 0);
        check(ok, "%-14s from full left/up to full right/down:%s (expected 00 40 80 C0 FF, the others stay 80)", s.name, seen.c_str());
    }

    if (racing) {
        // Keep throttle and brake pressure independent of the original shoulder actions.
        for (const auto &[bumper, bit, index] : {
                 std::tuple{SDL_CONTROLLER_BUTTON_LEFTSHOULDER, 8, 19},
                 std::tuple{SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, 9, 20}}) {
            trigger(0, SDL_CONTROLLER_AXIS_TRIGGERRIGHT, 16384);
            button(0, SDL_CONTROLLER_BUTTON_BACK, true);
            button(0, bumper, true);
            const auto chord = poll_state(0);
            check(buttons(chord) == ((1u << bit) | (1u << 14)) && chord[index] == 255 &&
                  std::abs(chord[15] - 127) <= 2, "Back + bumper sends pressure on bit %d while driving", bit);
            button(0, SDL_CONTROLLER_BUTTON_BACK, false);
            check(buttons(poll_state(0)) == ((1u << bit) | (1u << 14)), "Back released first keeps bit %d", bit);
            button(0, bumper, false);
            trigger(0, SDL_CONTROLLER_AXIS_TRIGGERRIGHT, 0);
            check(buttons(poll_state(0)) == 0, "no delayed Select or shift after bit %d", bit);
        }
        button(0, SDL_CONTROLLER_BUTTON_BACK, true);
        button(0, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, true);
        button(0, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, false);
        SDL_Delay(325);
        pump();
        check(buttons(poll_state(0)) == 0, "releasing RB first consumes held Back");
        button(0, SDL_CONTROLLER_BUTTON_BACK, false);
        check(buttons(poll_state(0)) == 0, "no delayed Select after releasing Back last");
    }

    std::printf("rumble\n");
    {
        poll_state(0, 1, 0xC0);
        pump();
        check(g_virtual[0].rumbles > 0 && g_virtual[0].high == 0xFFFF && std::abs(g_virtual[0].low - static_cast<int>(std::sqrt(0xC0 / 255.0) * 65535.0)) < 64,
              "game asks for small motor on, large motor 0xC0: the controller gets low %u high %u", g_virtual[0].low, g_virtual[0].high);
        poll_state(0, 0, 0);
        pump();
        check(g_virtual[0].low == 0 && g_virtual[0].high == 0, "game stops the motors: low %u high %u", g_virtual[0].low, g_virtual[0].high);
        poll_state(0, 1, 0xFF);
        pump();
        unplug(0);
        pump();
        const int before = g_virtual[0].rumbles;
        poll_state(0, 1, 0xFF);
        pump();
        check(g_virtual[0].rumbles == before, "rumble request after the controller was pulled out: nothing sent, no crash");
        poll_state(0, 0, 0);
    }

    std::printf("hot-plug\n");
    {
        plug(0);
        pump();
        button(0, SDL_CONTROLLER_BUTTON_A, true);
        check(buttons(poll_state(0)) == (1u << 14), "plugged in again while running: A -> cross works");
        unplug(0);
        pump();
        check((poll_state(0)[1] == 0xFF) == (pad_ports::kEmptyFrames != 0), "pulled out while A was held: PS2_PAD_EMPTY");
        for (std::uint64_t i = 0; i <= pad_ports::kEmptyFrames; ++i) pump();
        const auto a = poll_state(0);
        check(a[1] != 0xFF && buttons(a) == 0 && a[7] == 0x80, "then the keyboard has the port: no button stays stuck (%04X)", buttons(a));
        plug(0);
        pump();
        axis(0, SDL_CONTROLLER_AXIS_LEFTX, -32768);
        check(poll_state(0)[7] == 0x00, "plugged in a third time: the left stick works");
        axis(0, SDL_CONTROLLER_AXIS_LEFTX, 0);
    }

    std::printf("second controller\n");
    {
        const auto before = exchange(1, {0x01, 0x42, 0x00, 0x00, 0x00});
        check(before[1] == 0xFF, "port 2 is empty before: %02X", before[1]);
        plug(1);
        pump();
        const auto digital = exchange(1, {0x01, 0x42, 0x00, 0x00, 0x00});
        check(digital[1] == 0x41, "controller B plugged in: port 2 answers (%02X)", digital[1]);
        set_up_pad(1);
        button(1, SDL_CONTROLLER_BUTTON_B, true);
        const auto a = poll_state(1), b = poll_state(0);
        check(buttons(a) == (1u << 13) && buttons(b) == 0, "B on controller B: port 2 circle (%04X), port 1 nothing (%04X)", buttons(a), buttons(b));
        button(1, SDL_CONTROLLER_BUTTON_B, false);
        button(0, SDL_CONTROLLER_BUTTON_Y, true);
        check(buttons(poll_state(0)) == (1u << 12) && buttons(poll_state(1)) == 0, "Y on controller A: port 1 triangle, port 2 nothing");
        button(0, SDL_CONTROLLER_BUTTON_Y, false);
        poll_state(1, 1, 0x80);
        pump();
        check(g_virtual[1].rumbles > 0 && g_virtual[0].low == 0, "rumble for port 2 goes to controller B only: B low %u high %u, A low %u", g_virtual[1].low,
              g_virtual[1].high, g_virtual[0].low);
        poll_state(1, 0, 0);
        unplug(1);
        pump();
        check(exchange(1, {0x01, 0x42, 0x00, 0x00, 0x00})[1] == 0xFF, "controller B pulled out: port 2 is empty again");
        check(buttons(poll_state(0)) == 0 && poll_state(0)[1] == 0x79, "port 1 is not disturbed");
    }

    // The quick menu's Change keys page, worked with the controller itself as a player does it: which button does what, "Controller"
    // mode, and which controller is player 1's.
    std::printf("quick menu: remap the controller, choose the mode and the controller\n");
    {
        const auto press = [](std::initializer_list<SDL_GameControllerButton> list, int pad = 0) {
            for (const SDL_GameControllerButton b : list) {
                button(pad, b, true);
                if (b == SDL_CONTROLLER_BUTTON_GUIDE) SDL_Delay(260);  // SDL makes every press of this button last 250 ms or more
                button(pad, b, false);
            }
        };
        constexpr auto kUp = SDL_CONTROLLER_BUTTON_DPAD_UP, kDown = SDL_CONTROLLER_BUTTON_DPAD_DOWN, kRight = SDL_CONTROLLER_BUTTON_DPAD_RIGHT,
                       kA = SDL_CONTROLLER_BUTTON_A, kB = SDL_CONTROLLER_BUTTON_B, kX = SDL_CONTROLLER_BUTTON_X, kY = SDL_CONTROLLER_BUTTON_Y,
                       kGuide = SDL_CONTROLLER_BUTTON_GUIDE;
        // what the game sees of one button of controller `pad` on `port`
        const auto seen = [](int pad, SDL_GameControllerButton b, int port) {
            button(pad, b, true);
            const std::uint16_t bits = buttons(poll_state(port));
            button(pad, b, false);
            return bits;
        };
        const auto key = [](SDL_Scancode k, bool down) {  // SDL has no virtual keyboard: its table of held keys is written
            tt_test_keys[k] = down;
            pump();
        };
        const auto keys_page = [&](int down) {  // Guide, up over Quit to Change keys, and `down` lines into the page
            press({kGuide, kUp, kUp, kA});
            for (int i = 0; i < down; ++i) press({kDown});
        };
        constexpr std::uint16_t cross = 1u << 14, circle = 1u << 13, square = 1u << 15;

        key(SDL_SCANCODE_SPACE, true);
        button(0, kB, true);
        check(buttons(poll_state(0)) == (cross | circle), "default mode: Space and B of the controller together (%04X)", buttons(poll_state(0)));
        button(0, kB, false);
        key(SDL_SCANCODE_SPACE, false);

        keys_page(1 + keymap::Cross);
        press({kRight, kA, kX, kGuide});
        check(seen(0, kX, 0) == cross && seen(0, kA, 0) == square, "Cross put on X: X is cross, A is square now");
        keys_page(1 + keymap::Cross);
        press({kRight, kA, kGuide, kB, kGuide});  // the first Guide is refused and the row goes on waiting, B is taken, Guide closes
        check(seen(0, kB, 0) == cross && seen(0, kX, 0) == circle, "Guide is refused, the row still waits and takes B");
        keys_page(1 + keymap::LeftUp);
        press({kRight, kA, kY, kGuide});
        check(seen(0, kY, 0) == 1u << 12, "a stick row does not take Y away from triangle");
        keys_page(0);
        press({kUp, kUp, kA, kRight, kA, kGuide});  // Back, Restore Defaults, its question: Yes
        check(seen(0, kA, 0) == cross && seen(0, kB, 0) == circle && seen(0, kX, 0) == square, "Restore Defaults puts the controller's buttons back");

        keys_page(0);
        press({kRight, kGuide});
        key(SDL_SCANCODE_SPACE, true);
        check(buttons(poll_state(0)) == 0, "Controller mode: the keyboard stays out");
        key(SDL_SCANCODE_SPACE, false);
        check(seen(0, kA, 0) == cross, "Controller mode: the controller plays");
        keys_page(0);
        press({kRight, kGuide});
        key(SDL_SCANCODE_SPACE, true);
        check(buttons(poll_state(0)) == cross, "one step on is the first mode again: there are two");
        key(SDL_SCANCODE_SPACE, false);

        // two controllers of the same model
        unplug(0);
        pump();
        plug(0, "twin");
        pump();
        plug(1, "twin");
        pump();
        set_up_pad(1);
        check(seen(0, kA, 0) == cross && seen(1, kA, 1) == cross, "two of one model: the first is player 1, the second player 2");
        keys_page(0);
        press({kRight, kDown, kRight, kGuide});  // Controller mode, its second line, the next controller
        check(seen(1, kA, 0) == cross && seen(0, kA, 1) == cross, "the second one chosen for player 1: they change places");
        unplug(0);
        pump();
        check(seen(1, kA, 0) == cross, "player 2's pulled out: player 1 keeps his");
        plug(0, "twin");
        pump();
        pump();
        check(seen(1, kA, 0) == cross && seen(0, kA, 1) == cross, "plugged in again: no swap");
        unplug(1);
        pump();
        pump();
        check(seen(0, kA, 0) == cross, "player 1's pulled out: the other one takes over");
        plug(1, "twin");
        pump();
        pump();
        check(seen(0, kA, 0) == cross && seen(1, kA, 1) == cross, "plugged in again: it is player 2's, no swap");
        unplug(1);
        pump();
        keys_page(0);
        press({kRight, kGuide});  // back to the first mode
    }

    std::printf("multitap off (the default)\n");
    {
        const auto a = exchange(2, {0x21, 0x12, 0x00, 0x00, 0x00, 0x00});
        const auto b = exchange(3, {0x21, 0x13, 0x00, 0x00, 0x00, 0x00});
        const std::vector<std::uint8_t> none(6, 0xFF);
        check(a == none && b == none, "no multitap on either port until PS2_MULTITAP=1: %02X%02X %02X%02X", a[0], a[1], b[0], b[1]);
        check(ps2::pad_count() == 2, "the host has two pads: %d", ps2::pad_count());
    }

    std::printf("multitap on (PS2_MULTITAP=1)\n");
    {
        ps2::os::set_env("PS2_MULTITAP", "1");
        ps2::iop::sio2::read_switches();
        check(ps2::pad_count() == 4, "the host has four pads: %d", ps2::pad_count());

        // A game that wants the extra slots asks the multitap on the port's memory card side (ports 3 and 4 in SEND3) and
        // selects the slot that port's pads then come from. All four are always there: the test's four controllers fill them.
        const auto slots = exchange(2, {0x21, 0x12, 0x00, 0x00, 0x00, 0x00});
        check(slots[0] == 0xFF && slots[1] == 0x80 && slots[2] == 0x5A && slots[3] == 0x04 && slots[4] == 0x00 && slots[5] == 0x5A,
              "port 1 has a multitap with four slots: %02X %02X %02X %02X %02X %02X", slots[0], slots[1], slots[2], slots[3], slots[4], slots[5]);
        const auto other = exchange(3, {0x21, 0x13, 0x00, 0x00, 0x00, 0x00});
        check(other == slots, "the second port answers the same: %02X %02X %02X %02X %02X %02X", other[0], other[1], other[2], other[3], other[4],
              other[5]);

        plug(1);
        pump();
        plug(2);
        pump();
        plug(3);
        pump();

        // every controller presses a button of its own, so a poll says which slot answered
        struct SlotCase {
            int slot;
            int pad;
            SDL_GameControllerButton sdl;
            const char *name;
            int bit;
        };
        const SlotCase cases[] = {
            {0, 0, SDL_CONTROLLER_BUTTON_A, "slot 1 -> controller A", 14},
            {1, 1, SDL_CONTROLLER_BUTTON_B, "slot 2 -> controller B", 13},
            {2, 2, SDL_CONTROLLER_BUTTON_X, "slot 3 -> controller C", 15},
            {3, 3, SDL_CONTROLLER_BUTTON_Y, "slot 4 -> controller D", 12},
        };
        for (const SlotCase &c : cases) {
            const auto sel = exchange(2, {0x21, 0x21, static_cast<std::uint8_t>(c.slot), 0x00, 0x00, 0x00, 0x00});
            button(c.pad, c.sdl, true);
            const auto a = poll_state(0);
            button(c.pad, c.sdl, false);
            check(sel[5] == c.slot && sel[6] == 0x5A && buttons(a) == (1u << c.bit), "%s: select %02X %02X, buttons %04X", c.name, sel[5], sel[6],
                  buttons(a));
            check(buttons(poll_state(0)) == 0, "%s: released", c.name);
        }

        const auto bad = exchange(2, {0x21, 0x21, 0x04, 0x00, 0x00, 0x00, 0x00});
        check(bad[5] == 0xFF && bad[6] == 0x66, "a slot that is not there is refused: %02X %02X", bad[5], bad[6]);
        button(3, SDL_CONTROLLER_BUTTON_Y, true);
        check(buttons(poll_state(0)) == (1u << 12), "the refused select keeps the slot that was there (controller D)");
        button(3, SDL_CONTROLLER_BUTTON_Y, false);

        // the second port has one controller of its own in its first slot; its extra slots stay empty
        const auto sel_b = exchange(3, {0x21, 0x21, 0x01, 0x00, 0x00, 0x00, 0x00});
        check(sel_b[5] == 0x01 && exchange(1, {0x01, 0x42, 0x00, 0x00, 0x00})[1] == 0xFF, "the second port's slot 2 is empty");
        exchange(3, {0x21, 0x21, 0x00, 0x00, 0x00, 0x00, 0x00});
        button(1, SDL_CONTROLLER_BUTTON_B, true);
        check(buttons(poll_state(1)) == (1u << 13), "the second port's slot 1 is controller B");
        button(1, SDL_CONTROLLER_BUTTON_B, false);
        button(3, SDL_CONTROLLER_BUTTON_Y, true);
        check(buttons(poll_state(0)) == (1u << 12), "the first port keeps its own slot (controller D)");
        button(3, SDL_CONTROLLER_BUTTON_Y, false);

        // and back to the first slot
        exchange(2, {0x21, 0x21, 0x00, 0x00, 0x00, 0x00, 0x00});
        check(poll_state(0)[1] == 0x79, "slot 1 answers the first port again: %02X", poll_state(0)[1]);
        // The layout tests that follow expect no controller in the second port.
        for (int n = 3; n >= 1; --n) {
            unplug(n);
            pump();
        }
        check(exchange(1, {0x01, 0x42, 0x00, 0x00, 0x00})[1] == 0xFF, "port 2 empty after multitap teardown");
    }

    std::printf("keys.ini: renderer and scale\n");
    {
        const auto read = [](const std::string &text, std::size_t &bad) {
            keymap::Config c = keymap::defaults();
            std::vector<std::string> problems;
            keymap::parse(text, c, problems);
            bad = problems.size();
            return c;
        };
        std::size_t bad = 0;
        keymap::Config c = read(keymap::default_file_text(), bad);
        check(!bad && c.renderer == -1 && c.scale == 0, "the file of the first start chooses neither");
        std::string text = keymap::with_scale(keymap::with_renderer(keymap::default_file_text(), 1), 8);
        c = read(text, bad);
        check(!bad && c.renderer == 1 && c.scale == 8, "written and read again: renderer %d, scale %d", c.renderer, c.scale);
        c = read(keymap::with_renderer(text, 0), bad);
        check(!bad && c.renderer == 0 && c.scale == 8, "back to classic: the scale of 8 stays in the file");
        c = read("renderer = PCSX2\r\nscale = 5\r\n", bad);
        check(!bad && c.renderer == 1 && c.scale == 5, "any letter case, Windows line ends");
        c = read("renderer = fast\nscale = 9\n", bad);
        check(bad == 2 && c.renderer == -1 && c.scale == 0, "what is neither is reported and left out: %zu problems", bad);
    }

    std::printf("quick menu: the renderer's entry\n");
    for (const bool two : {true, false}) {
        quickmenu::Menu menu;
        menu.open();
        menu.set_renderer_entry(two);
        bool seen = false;
        for (int i = 0; i < 20; ++i, menu.move(1)) seen = seen || menu.side() == quickmenu::Command::renderer;
        check(seen == two, two ? "reached in a program with two renderers" : "passed over in a program with one");
    }

    unplug(0);
    pump();
    ps2::os::set_env("PS2_MULTITAP", "0");
    ps2::iop::sio2::read_switches();
    check(ps2::pad_count() == 2, "back to two ports");
    if (const std::string list = ps2::os::env("PS2_PAD_LIST"); !list.empty()) return test_list(list);
    if (const std::string guess = ps2::os::env("PS2_PAD_GUESS"); guess != "0") {
        const std::string profile = ps2::os::env("PS2_PAD_PROFILE");
        test_unknown_pads(profile.empty() || profile == "classic");
    }
    test_ports();
    test_start_hint();
    test_dualsense();
    std::printf("pad test: %d checks, %d failed\n", g_checks, g_failed);
    SDL_Quit();
    return g_failed ? 1 : 0;
}
