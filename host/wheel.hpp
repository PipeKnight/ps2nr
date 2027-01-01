#pragma once
#include <SDL.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "ps2/memory.hpp"
#include "ps2/os.hpp"

// The game still sees a DualShock 2. Keep raw SDL joysticks out of the
// GameController path so that one physical axis cannot be applied twice.
//
// What the wheel, the pedals and the buttons do is chosen on the page "Steering wheel" of the quick menu (F1 or F6), one line for each action of the
// game. The page asks and shows what it recognised; this file has the rules, host/window.cpp feeds them and host/quickmenu.cpp draws the page.
namespace wheel {

// --- the actions ---
// The first four are steering and pedals. The others press one button of the console's pad. Without a table every button of the pad has a line
// with its own name; a program can name what they do in its game:
//   PS2_WHEEL_ACTIONS=<word>|<label>|<button>|<where>;...
//   word: the name in wheel.ini
//   button: 1 Select, 2 L3, 3 R3, 4 Start, 5 up, 6 right, 7 down, 8 left, 9 L2, 10 R2, 11 L1, 12 R1, 13 Triangle, 14 Circle, 15 Cross, 16 Square
//   where: empty (always this button), "menu" (only while the player does not drive), or a place in memory (hex) with the number of the button that
//   the game's own controller menu has for this action: it counts while the player drives. "gas" and "brake" can be given a place as well.
// "menu" and a place need to know when the player drives. A game's profile that knows it sets player_drives; without it the usual button counts.
struct Action {
    std::string word, label;
    int button = 0;
    std::uint32_t place = 0;
    bool menu = false;
};
constexpr int kLeft = 0, kRight = 1, kGas = 2, kBrake = 3, kButtons = 4;
inline bool (*player_drives)() = nullptr;
inline bool driving() { return player_drives && player_drives(); }

inline std::vector<Action> read_actions(const std::string &spec) {
    std::vector<Action> list{{"left", "Steer left"}, {"right", "Steer right"}, {"gas", "Accelerator", 15}, {"brake", "Brake", 16}};
    std::istringstream all(spec);
    for (std::string one; std::getline(all, one, ';');) {
        std::istringstream in(one);
        Action a;
        std::string button, where;
        if (!std::getline(in, a.word, '|') || !std::getline(in, a.label, '|') || !std::getline(in, button, '|')) continue;
        std::getline(in, where, '|');
        a.button = std::atoi(button.c_str());
        if (a.word.empty() || a.word.find_first_of(" \t") != std::string::npos || a.button < 1 || a.button > 16) continue;
        if (where == "menu") a.menu = true;
        else a.place = static_cast<std::uint32_t>(std::strtoul(where.c_str(), nullptr, 16));
        if (a.place % 4 || a.place >= ps2::kRamSize - 4) a.place = 0;
        const auto known = std::find_if(list.begin(), list.end(), [&](const Action &b) { return b.word == a.word; });
        if (known == list.end()) list.push_back(a);
        else known->place = a.place;
    }
    return list;
}
inline const std::vector<Action> &actions() {
    static const std::vector<Action> list = [] {
        const std::string spec = ps2::os::env("PS2_WHEEL_ACTIONS");
        return read_actions(!spec.empty() ? spec : "l1|L1|11;r1|R1|12;l2|L2|9;r2|R2|10;cross|Cross|15;circle|Circle|14;triangle|Triangle|13;square|Square|16;start|Start|4;select|Select|1;"
                                                   "up|D-pad up|5;down|D-pad down|7;dleft|D-pad left|8;dright|D-pad right|6;l3|L3|2;r3|R3|3");
    }();
    return list;
}
// The button of an action now: 0 for none. Only the game's own table can name another one than the usual.
inline int button_now(const Action &a, bool driving) {
    if (a.menu && driving) return 0;
    if (!driving || !a.place) return a.button;
    std::uint32_t number = 0;
    std::memcpy(&number, &ps2::g_ram[a.place], 4);
    return number >= 1 && number <= 16 ? static_cast<int>(number) : 0;
}

struct Axis {
    int rest = 0, from = 0;       // released; where it stood when the line was asked for
    int last = 0, turned = 0;     // at the last look; where it last turned round
    int way = 0, turns = 0;       // an axis that nobody has connected goes up and down all the time
    std::uint32_t turn_time = 0;
    int first = 0;                // the first thing it ever said, when that was a jump away from the middle
    bool inwards = false;         // has been nearer to the middle by a quarter since the line was asked for
    bool silent = true;           // has said nothing yet
    bool restless() const { return turns >= 8; }
};
struct Device {
    SDL_Joystick *handle;
    std::string id;
    std::vector<Axis> axes;
    bool looked = false;          // the released places are known
};
struct Binding {
    std::string id = "-";
    int index = -1, idle = 0, end = 0;
    char kind = 'a';  // a: axis, from idle to end; b: button; h: a direction of a hat, index = hat * 16 + SDL_HAT_...
    bool set() const { return index >= 0; }
    bool same(const Binding &b) const { return id == b.id && index == b.index && kind == b.kind; }
    bool same_way(const Binding &b) const { return same(b) && (kind != 'a' || (end < idle) == (b.end < b.idle)); }
};
struct Profile {
    std::vector<Binding> map = std::vector<Binding>(actions().size());
    int dead = 3, range = 100;
    bool valid() const {  // steering and both pedals: enough to drive
        if (dead < 0 || dead > 20 || range < 25 || range > 100) return false;
        for (int i = 0; i < kButtons; ++i)
            if (const auto &b = map[i]; !b.set() || b.kind != 'a' || std::abs(b.end - b.idle) < 4096) return false;
        return problem(kRight).empty() && problem(kGas).empty() && problem(kBrake).empty();
    }
    // Why the binding of this line cannot stay; empty when it can
    std::string problem(int line) const {
        const Binding &b = map[line];
        if (!b.set()) return {};
        if (line == kRight && map[kLeft].set()) {
            if (!b.same(map[kLeft])) return "That is not the wheel's axis";
            if (b.same_way(map[kLeft])) return "The other way, please";
        }
        if (line == kGas || line == kBrake) {
            if (b.same(map[kLeft])) return "That is the steering";
            if (b.same_way(map[line == kGas ? kBrake : kGas])) return line == kGas ? "That is the brake" : "That is the accelerator";
        }
        return {};
    }
    // Another line that uses the same button or pedal; -1 for none
    int twin(int line) const {
        for (int i = 0; i < static_cast<int>(map.size()); ++i)
            if (i != line && map[line].set() && map[line].same_way(map[i])) return i;
        return -1;
    }
};

inline std::vector<Device> devices;
inline Profile active;
inline std::filesystem::path file;
inline bool ready = false, armed = false;
// The steering counts from the middle of its axis to the end, as the device tells it: 0 is straight. Where the wheel happened to stand when it was asked for does not
// matter. A pedal is different: its released place is at one end, and not at the same one for every device, so that place is measured.
inline Binding steering(const std::string &id, int index, int place) { return {id, index, 0, place < 0 ? -32768 : 32767, 'a'}; }
// Files from before may have the place of the wheel at that time as its middle. Who set a short way to full lock keeps that way: they have driven with it.
inline void straighten(Profile &p) {
    Binding &l = p.map[kLeft], &r = p.map[kRight];
    if (!l.set() || !l.same(r) || l.kind != 'a' || l.same_way(r) || (!l.idle && !r.idle)) return;
    if (std::abs(l.end - l.idle) < 4096 || std::abs(r.end - r.idle) < 4096) return;  // nothing to steer with: asked for again
    for (Binding *b : {&l, &r}) {
        const int way = b->end < b->idle ? -1 : 1, travel = (b->end - b->idle) * way;
        if (b->end * way < 16384) b->end = travel < 16384 ? travel * way : way < 0 ? -32768 : 32767;
        b->idle = 0;
    }
}
inline std::string notice;  // the message line of the page
inline bool enabled() {
    static const bool use = ps2::os::env("PS2_PAD_PROFILE") == "wheel";
    return use;
}

// wheel.ini has two parts. The released games read the first and stop there, so a player can go back to them: "wheel-v1 <dead zone> <range>", then nine
// lines in a fixed order, without words and with buttons only: left, right, throttle, brake, L1, R1, Circle, Cross, Start. The second part has everything
// and counts here: "wheel-v2 <dead zone> <range>", then a line for each action that has something: word, device, kind, number, released, pressed.
constexpr int kOldButtons[] = {11, 12, 14, 15, 4};
inline bool parse(std::istream &in, Profile &p) {
    std::string version;
    if (!(in >> version >> p.dead >> p.range)) return false;
    const auto sound = [](const Binding &b) { return b.id.size() >= 33 && b.id.size() <= 40 && b.index >= 0 && b.index <= 255 && std::abs(b.idle) <= 32768 && std::abs(b.end) <= 32768; };
    if (version == "wheel-v1") {
        for (int i = 0; i < 9; ++i) {
            Binding b;
            if (!(in >> b.id >> b.index >> b.idle >> b.end)) return false;
            if (!sound(b)) continue;
            if (i < kButtons) p.map[i] = b;
            else
                for (std::size_t n = kButtons; n < p.map.size(); ++n)
                    if (actions()[n].button == kOldButtons[i - kButtons]) {
                        b.kind = 'b', p.map[n] = b;
                        break;
                    }
        }
        if (!(in >> version) || version != "wheel-v2") return true;  // written by a released version
        p = {};
        if (!(in >> p.dead >> p.range)) return false;
    }
    if (version != "wheel-v2") return false;
    std::string word;
    for (Binding b; in >> word >> b.id >> b.kind >> b.index >> b.idle >> b.end; b = {})
        for (std::size_t n = 0; n < p.map.size(); ++n)
            if (actions()[n].word == word && sound(b) && (b.kind == 'a' || (n >= kButtons && (b.kind == 'b' || b.kind == 'h')))) p.map[n] = b;
    return true;
}
inline void load(const std::filesystem::path &path) {
    file = path;
    armed = ready = false;
    active = {};
    std::ifstream in(file);
    if (Profile p; parse(in, p)) straighten(p), active = p, ready = p.valid();
}
inline bool save() {
    auto tmp = file;
    tmp += ".tmp";
    std::ofstream out(tmp);
    const auto old_line = [&](Binding b) { out << b.id << ' ' << b.index << ' ' << b.idle << ' ' << b.end << '\n'; };
    out << "wheel-v1 " << active.dead << ' ' << active.range << '\n';
    for (int i = 0; i < kButtons; ++i) {
        Binding b = active.map[i];
        // the released versions want one resting place for both ways of an axis; lines asked for one by one can differ by a little
        if (const int other = i == kRight ? kLeft : kGas; (i == kRight || i == kBrake) && b.same(active.map[other])) b.idle = active.map[other].idle;
        old_line(b);
    }
    for (const int button : kOldButtons) {
        Binding b;
        for (std::size_t n = kButtons; n < active.map.size() && !b.set(); ++n)
            if (actions()[n].button == button && active.map[n].kind == 'b') b = active.map[n];
        old_line(b);
    }
    out << "wheel-v2 " << active.dead << ' ' << active.range << '\n';
    for (std::size_t i = 0; i < active.map.size(); ++i)
        if (const auto &b = active.map[i]; b.set()) out << actions()[i].word << ' ' << b.id << ' ' << b.kind << ' ' << b.index << ' ' << b.idle << ' ' << b.end << '\n';
    out.close();
    if (!out) return false;
    std::error_code ec;
    std::filesystem::rename(tmp, file, ec);
    return !ec;
}

// --- asking for a line ---
// Nothing here waits for the devices to be as they should. Some buttons are down all the time (a gear lever, a rotary switch), a strong wheel without
// forces stays where it is let go, a pedal that measures force is never still, others tell where they are only once they are touched. So what is down
// already is left out, waiting for rest and for letting go has an end, and the furthest place counts, not a still one.
enum class Stage { rest, move, release };  // hands off for a moment; do it; let go again
struct Question {
    int line = -1;
    bool all = false;       // the next line follows by itself
    Stage stage = Stage::rest;
    std::uint32_t since = 0, begun = 0;
    Binding seen;           // the axis that is being moved, as far as it has been
    std::vector<Binding> held;  // buttons that were down already
    int refused = 0;
    int reached = 0;        // how far the wheel has been turned ("far" is a macro of Windows)
};
constexpr std::uint32_t kQuiet = 1000, kQuietLimit = 2500, kLetGoLimit = 1500;  // milliseconds
inline Question question;
inline bool asking() { return question.line >= 0; }

inline void close() {
    for (auto &d : devices) SDL_JoystickClose(d.handle);
    devices.clear();
    question = {};
    armed = false;
}
// What is plugged in, for the page
inline std::string names() {
    std::string out;
    for (auto &d : devices) {
        const char *name = SDL_JoystickName(d.handle);
        out += (out.empty() ? "Found: " : ", ") + std::string(name && *name ? name : "a device without a name");
    }
    return out.empty() ? "No wheel is plugged in" : out;
}
inline void ask(int line, bool all, std::uint32_t now);
inline void scan() {
    const Question before = question;
    close();
    for (int i = 0; i < SDL_NumJoysticks(); ++i) {
        auto *j = SDL_JoystickOpen(i);
        if (!j) continue;
        char guid[33] = {};
        SDL_JoystickGetGUIDString(SDL_JoystickGetGUID(j), guid, sizeof(guid));
        int ordinal = 0;
        for (auto &d : devices) if (d.id.compare(0, 32, guid) == 0) ++ordinal;
        devices.push_back({j, std::string(guid) + "-" + std::to_string(ordinal), {}, false});
    }
    static std::string logged;  // for a player's log: what is there, and what it says before anybody touches it
    std::string found = devices.empty() ? "[wheel] nothing is plugged in\n" : "";
    for (auto &d : devices) {
        char text[96];
        std::snprintf(text, sizeof text, " (%04x:%04x), %d axes at", SDL_JoystickGetVendor(d.handle), SDL_JoystickGetProduct(d.handle), SDL_JoystickNumAxes(d.handle));
        const char *name = SDL_JoystickName(d.handle);
        found += std::string("[wheel] found ") + (name ? name : "a device without a name") + text;
        for (int i = 0; i < SDL_JoystickNumAxes(d.handle); ++i) found += " " + std::to_string(SDL_JoystickGetAxis(d.handle, i));
        found += ", " + std::to_string(SDL_JoystickNumButtons(d.handle)) + " buttons, down:";
        for (int i = 0; i < SDL_JoystickNumButtons(d.handle); ++i)
            if (SDL_JoystickGetButton(d.handle, i)) found += " " + std::to_string(i + 1);
        found += ", " + std::to_string(SDL_JoystickNumHats(d.handle)) + " hats\n";
    }
    notice = names();
    if (found != logged) std::fputs(found.c_str(), stderr), logged = found;
    if (before.line >= 0) {  // asked again by itself, whatever came or went
        ask(before.line, before.all, SDL_GetTicks());
        if (question.line >= 0) notice = "The devices have changed, once more please";
    }
}
inline Device *find(const Binding &b) {
    for (auto &d : devices)
        if (d.id == b.id && SDL_JoystickGetAttached(d.handle)) return &d;
    return nullptr;
}
inline bool connected() {
    for (int i = 0; i < kButtons; ++i) {
        const auto &b = active.map[i];
        auto *d = find(b);
        if (!d || b.index >= SDL_JoystickNumAxes(d->handle)) return false;
    }
    return true;
}
// How far a binding is pressed, 0 to 1
inline double travel(const Binding &b) {
    const Device *d = b.set() ? find(b) : nullptr;
    if (!d) return 0;
    if (b.kind == 'b') return b.index < SDL_JoystickNumButtons(d->handle) && SDL_JoystickGetButton(d->handle, b.index);
    if (b.kind == 'h') return b.index / 16 < SDL_JoystickNumHats(d->handle) && (SDL_JoystickGetHat(d->handle, b.index / 16) & (b.index & 15));
    if (b.index >= SDL_JoystickNumAxes(d->handle) || b.end == b.idle) return 0;
    return std::clamp(double(SDL_JoystickGetAxis(d->handle, b.index) - b.idle) / (b.end - b.idle), 0.0, 1.0);
}

inline std::string title() {
    if (!ready) return "Wheel | F6 to set it up";
    if (!connected()) return "Wheel | reconnect wheel and pedals | F6 to set them up";
    if (!armed) return "Wheel | release both pedals to enable";
    return {};
}

// What the page shows for a line: "axis 2 +   57 %", "button 5   pressed", "-"
inline std::string text(int line) {
    const Binding &b = active.map[line];
    if (!b.set()) return "-";
    std::string out;
    if (b.kind == 'a') out = "axis " + std::to_string(b.index + 1) + (b.end < b.idle ? " -" : " +");
    else if (b.kind == 'b') out = "button " + std::to_string(b.index + 1);
    else out = std::string("hat ") + (b.index & SDL_HAT_UP ? "up" : b.index & SDL_HAT_DOWN ? "down" : b.index & SDL_HAT_LEFT ? "left" : "right");
    if (!find(b)) return out + "   not plugged in";
    const double t = travel(b);
    if (const int percent = static_cast<int>(std::lround(100 * t)); b.kind == 'a' && percent >= 3) out += "   " + std::to_string(percent) + " %";
    else if (b.kind != 'a' && t > 0) out += "   pressed";
    if (const int other = active.twin(line); other >= 0) out += "   also: " + actions()[other].label;
    return out;
}

inline std::string prompt() {
    const Action &a = actions()[question.line];
    if (question.stage == Stage::release) return "Good. Let go.";
    if (question.stage == Stage::rest) return "One moment: hands and feet off, please";
    switch (question.line) {
    case kLeft: return "Turn the wheel to the left and hold it";
    case kRight: return "Now turn the wheel to the right and hold it";
    case kGas: return "Press the accelerator to the floor";
    case kBrake: return "Press the brake to the floor";
    default: return a.label + ": press its button, paddle or pedal";
    }
}

inline std::vector<Binding> down_now() {
    std::vector<Binding> list;
    for (auto &d : devices) {
        for (int i = 0; i < SDL_JoystickNumButtons(d.handle); ++i)
            if (SDL_JoystickGetButton(d.handle, i)) list.push_back({d.id, i, 0, 0, 'b'});
        for (int i = 0; i < SDL_JoystickNumHats(d.handle); ++i)
            for (const int way : {SDL_HAT_UP, SDL_HAT_RIGHT, SDL_HAT_DOWN, SDL_HAT_LEFT})
                if (SDL_JoystickGetHat(d.handle, i) & way) list.push_back({d.id, i * 16 + way, 0, 0, 'h'});
    }
    return list;
}

// Follows the axes of a device. A place counts as turned round when the axis comes back by more than a twelfth of its way.
inline void look(Device &d, std::uint32_t now) {
    const bool fresh = d.axes.empty();
    d.axes.resize(static_cast<std::size_t>(std::max(0, SDL_JoystickNumAxes(d.handle))));
    for (int i = 0; i < static_cast<int>(d.axes.size()); ++i) {
        Axis &a = d.axes[i];
        const int v = SDL_JoystickGetAxis(d.handle, i);
        if (fresh) a.rest = a.from = a.last = a.turned = v, a.turn_time = now;
        if (a.silent && std::abs(v) > 400) {
            a.silent = false;
            if (!fresh && std::abs(v - a.last) > 16000) a.first = v;
        }
        if (a.way * (v - a.turned) >= 0 && (a.way || std::abs(v - a.turned) > 2700)) {
            if (!a.way) a.way = v > a.turned ? 1 : -1;
            a.turned = v;
        } else if (a.way && std::abs(v - a.turned) > 2700) a.way = -a.way, a.turned = v, ++a.turns, a.turn_time = now;
        if (now - a.turn_time > 700) {
            if (a.restless()) a.rest = a.from = v;  // it has come to rest after all
            a.turns = 0;
        }
        a.last = v;
    }
}
// From now on what moves counts for the line that is asked for
inline void start_moving(std::uint32_t now) {
    question.stage = Stage::move;
    question.since = now;
    question.seen = {};
    question.reached = 0;
    question.held = down_now();
    for (auto &d : devices) {
        look(d, now);
        for (auto &a : d.axes) a.from = std::abs(a.last - a.rest) < 4096 ? a.rest : a.last, a.inwards = false;
    }
}
inline void take_rest() {
    for (auto &d : devices) {
        for (auto &a : d.axes) a.rest = a.last, a.first = 0;
        d.looked = true;
    }
}
inline void ask(int line, bool all, std::uint32_t now) {
    if (line < 0 || line >= static_cast<int>(actions().size())) return;
    notice.clear();
    if (devices.empty()) {
        notice = "No wheel is plugged in";
        return;
    }
    question = {line, all, Stage::rest, now, now, {}, down_now(), 0};
    for (auto &d : devices) {
        d.looked = false;
        look(d, now);
        for (auto &a : d.axes) a.from = a.last;
    }
    armed = false;
}
inline void stop() { question = {}; }
inline void go_on(std::uint32_t now) {
    if (!question.all || question.line + 1 >= static_cast<int>(actions().size())) {
        if (question.all) notice = ready ? "Done. Release both pedals before you drive." : "Steering and pedals are not complete yet";
        stop();
        return;
    }
    question = {question.line + 1, true, Stage::move, now, now, {}, {}, 0};  // the rest is known
    start_moving(now);
}
inline void skip(std::uint32_t now) {
    if (!asking()) return;
    if (question.stage == Stage::rest) take_rest();
    go_on(now);
}
inline void clear(int line) {
    if (line < 0 || line >= static_cast<int>(active.map.size())) return;
    active.map[line] = {};
    ready = active.valid();
    armed = false;
    notice = save() ? actions()[line].label + ": nothing" : "Could not be saved, it counts until you quit";
}

inline void accept(const Binding &b, std::uint32_t now) {
    const Binding before = active.map[question.line];
    active.map[question.line] = b;
    if (question.all && question.line == kGas && b.same_way(active.map[kBrake])) active.map[kBrake] = {};
    if (question.line == kLeft && active.map[kRight].set() && !active.problem(kRight).empty()) active.map[kRight] = {};  // another wheel, or turned round
    if (const std::string why = active.problem(question.line); !why.empty()) {
        active.map[question.line] = before;
        const int refused = question.refused + (question.line == kRight && !b.same(active.map[kLeft]));
        if (refused > 1) {  // twice the same other axis: the one before was not the wheel
            active.map[kLeft] = {};
            ready = false;
            question.line = kLeft;
            question.refused = 0;
            start_moving(now);
            notice = "Another axis than before. So once more:";
            return;
        }
        start_moving(now);
        question.refused = refused;
        notice = why;
        return;
    }
    if (question.all)  // what comes later in the row is asked anyway
        for (int i = question.line + 1; i < static_cast<int>(active.map.size()); ++i)
            if (b.same_way(active.map[i]) || (i < kButtons && question.line == kRight && b.same(active.map[i]))) active.map[i] = {};
    ready = active.valid();
    armed = false;
    const int other = active.twin(question.line);
    notice = !save() ? "Could not be saved, it counts until you quit" : other >= 0 ? "This is used for " + actions()[other].label + " as well" : std::string();
    std::fprintf(stderr, "[wheel] %s: %s %d, %d to %d\n", actions()[question.line].word.c_str(), b.kind == 'a' ? "axis" : b.kind == 'b' ? "button" : "hat", b.index + 1, b.idle, b.end);
    if (Device *d = b.kind == 'a' ? find(b) : nullptr) d->axes[b.index].first = 0;
    question.stage = Stage::release;
    question.since = now;
    question.seen = {};
}

// What the page receives while it asks, for the line that is asked for
inline std::string received() {
    std::string out;
    int most = 1500;
    for (auto &d : devices)
        for (int i = 0; i < static_cast<int>(d.axes.size()); ++i)
            if (const Axis &a = d.axes[i]; !a.restless() && std::abs(a.last - a.rest) > most) {
                most = std::abs(a.last - a.rest);
                const int zero = question.line < kGas ? 0 : a.rest;  // the steering counts from the middle
                out = "axis " + std::to_string(i + 1) + (a.last < zero ? " -" : " +") + std::to_string(std::abs(a.last - zero) * 100 / (a.last < zero ? zero + 32769 : 32768 - zero)) + " %";
            }
    int more = 0;
    for (const Binding &b : down_now())
        if (std::none_of(question.held.begin(), question.held.end(), [&](const Binding &h) { return h.same(b); }) && ++more <= 2)
            out += (out.empty() ? "" : ", ") + (b.kind == 'b' ? "button " + std::to_string(b.index + 1) : std::string("hat"));
    return out.empty() ? "..." : out;
}

// Looks at the devices while the page is open. True when something changed that the page shows.
inline bool tick(std::uint32_t now) {
    static std::string shown;
    if (asking()) {
        SDL_JoystickUpdate();
        const auto down = down_now();
        for (auto &d : devices) look(d, now);
        std::erase_if(question.held, [&](const Binding &h) { return std::none_of(down.begin(), down.end(), [&](const Binding &b) { return b.same(h); }); });
        const auto pressed = std::find_if(down.begin(), down.end(), [&](const Binding &b) { return std::none_of(question.held.begin(), question.held.end(), [&](const Binding &h) { return h.same(b); }); });
        const bool axis_only = question.line < kButtons;
        if (question.stage != Stage::release && pressed != down.end()) {
            if (axis_only) notice = question.line < kGas ? "That is a button. Please turn the wheel" : "That is a button. Please press the pedal";
            else {
                if (question.stage == Stage::rest) take_rest();
                accept(*pressed, now);
            }
        } else if (question.stage == Stage::rest) {
            for (auto &d : devices)
                for (auto &a : d.axes)
                    if (std::abs(a.last - a.from) > 1200) {
                        if (!a.restless()) question.since = now;
                        a.from = a.last;
                    }
            if (now - question.since >= kQuiet || now - question.begun >= kQuietLimit) take_rest(), start_moving(now);
        } else if (question.stage == Stage::move) {
            const int distance = axis_only ? 8191 : 14000;
            Binding best, stop;
            int most = distance, stop_at = 0;
            for (auto &d : devices)
                for (int i = 0; i < static_cast<int>(d.axes.size()); ++i) {
                    Axis &a = d.axes[i];
                    if (question.line < kGas) {
                        // To one side of the middle and further out than it stood. A wheel that stood at its stop already has to come away from it and back;
                        // for the right lock that is the left one once more, and the page says so.
                        const int side = a.last < 0 ? -1 : 1, out = a.last * side;
                        if (a.from * side < 0) a.from = 0;  // it came over the middle
                        const int start = a.from * side;
                        // back where it was released, like a pedal that was pressed by mistake; the wheel itself may have stood at its right stop
                        const bool other_end = question.line == kRight && active.map[kLeft].id == d.id && active.map[kLeft].index == i;  // the axis that was turned left
                        const bool back = std::abs(a.last - a.rest) < 4096 && !other_end;
                        if (a.from * (a.from < 0 ? -1 : 1) - a.last * (a.from < 0 ? -1 : 1) >= 8192) a.inwards = true;
                        if (a.restless() || out <= distance) continue;
                        if (a.first * side > 0 && out < 24000 && out - a.first * side < 4096) continue;  // it has only just told where it is
                        if (out - start >= 4096 && !back) {
                            if (out > most) most = out, best = steering(d.id, i, a.last);
                        } else if ((question.line == kLeft || other_end) && a.inwards && start >= 24000 && out >= start - 1200 && out > stop_at) stop_at = out, stop = steering(d.id, i, a.last);
                        continue;
                    }
                    if (a.first && std::abs(a.last) > 4096 && (a.last < 0) != (a.first < 0)) a.rest = a.from = a.first, a.first = 0;  // it had been released there
                    if (std::abs(a.last - a.rest) < 4096) a.from = a.rest;
                    const Binding b{d.id, i, a.rest, a.last, 'a'};
                    const int way = std::abs(a.last - a.rest);
                    if (a.restless() || way <= most || std::abs(a.last - a.from) <= distance / 2) continue;
                    if (question.line >= kGas && b.same(active.map[kLeft])) {  // a wheel that is not quite straight
                        if (way > 20000) notice = "That is the axis of the steering";
                        continue;
                    }
                    most = way, best = b;
                }
            if (!best.set() && stop.set()) best = stop, most = stop_at;
            Binding &seen = question.seen;
            const auto reach = [](const Binding &b) { return std::abs(b.end - b.idle); };
            bool gone = !best.set() && seen.set();  // let go again
            if (const Device *d = gone ? find(seen) : nullptr; d && d->axes[seen.index].first) {  // a pedal on its way through the middle, or a switch that is back in it?
                if (std::abs(d->axes[seen.index].last) > 400) question.since = now;
                gone = now - question.since >= 150;
                if (!gone) return false;
            }
            if (best.set() && (!best.same_way(seen) || best.idle != seen.idle)) seen = best, question.since = now, question.reached = most;
            else if (best.set() && question.line < kGas) {
                if (most > question.reached + 700) question.since = now, question.reached = most;  // still turning
            } else if (best.set() && reach(best) > reach(seen)) {
                if (reach(best) > reach(seen) + 700) question.since = now;
                seen = best;
            }
            // held at its end, or a pedal that went to the floor and was let go
            if ((best.set() && now - question.since >= (axis_only ? 900u : 250u)) ||
                (gone && question.line >= kGas && reach(seen) > (axis_only ? (std::abs(seen.idle) > 16000 ? 39000 : 19000) : distance))) {
                Binding b = seen;
                if (!axis_only) b.end = b.end > b.idle ? std::max(b.end, 32767 * 3 / 4) : std::min(b.end, -32768 * 3 / 4);
                accept(b, now);
            } else if (gone) seen = {};
        } else if (question.line < kGas || now - question.since >= kLetGoLimit || (travel(active.map[question.line]) < 0.1 && now - question.since >= 250)) go_on(now);
    }
    std::string all = notice + (asking() ? prompt() + received() : std::string()) + std::to_string(question.line);
    for (int i = 0; i < static_cast<int>(actions().size()); ++i) all += '\n' + text(i);
    if (all == shown) return false;
    shown.swap(all);
    return true;
}

// The joystick events of a program with the wheel layout. F6 and the page's keys are the window's.
inline bool event(const SDL_Event &e) {
    if (!enabled()) return false;
    if (e.type == SDL_JOYDEVICEADDED || e.type == SDL_JOYDEVICEREMOVED) {
        scan();
        return true;
    }
    return e.type == SDL_CONTROLLERDEVICEADDED || e.type == SDL_CONTROLLERDEVICEREMOVED || e.type == SDL_CONTROLLERBUTTONDOWN ||
           e.type == SDL_CONTROLLERBUTTONUP || e.type == SDL_CONTROLLERAXISMOTION;
}

// The buttons of the pad that the pedals press now, the brake first
inline std::array<std::uint16_t, 2> pedal_buttons() {
    const bool driving = wheel::driving();
    const auto bit = [&](int line) {
        const Action &a = actions()[line];
        const int button = button_now(a, driving);
        return static_cast<std::uint16_t>(1u << ((button ? button : a.button) - 1));
    };
    return {bit(kBrake), bit(kGas)};
}

inline void read(std::uint16_t &pressed, std::uint8_t &lx, std::uint8_t &brake, std::uint8_t &gas) {
    if (!ready || asking() || !connected()) { armed = false; return; }
    auto axis = [](int i) {
        const double low = active.dead / 100.0, high = i < 2 ? active.range / 100.0 : 1.0;
        return std::clamp((travel(active.map[i]) - low) / (high - low), 0.0, 1.0);
    };
    const int throttle = std::lround(255 * axis(kGas)), stop = std::lround(255 * axis(kBrake));
    if (!armed && (throttle > 40 || stop > 40)) return;  // a pedal need not come back all the way
    armed = true;
    const bool driving = wheel::driving();
    const double steering = axis(kRight) - axis(kLeft);
    if (steering != 0) lx = static_cast<std::uint8_t>(128 + std::lround(steering * (steering > 0 ? 127 : 128)));
    for (std::size_t i = kButtons; i < active.map.size(); ++i)
        if (const int button = button_now(actions()[i], driving); button && travel(active.map[i]) > 0.5) pressed |= static_cast<std::uint16_t>(1u << (button - 1));
    const auto [brake_bit, gas_bit] = pedal_buttons();
    if (throttle && !(pressed & gas_bit)) { gas = throttle; pressed |= gas_bit; }
    if (stop && !(pressed & brake_bit)) { brake = stop; pressed |= brake_bit; }
}
} // namespace wheel
