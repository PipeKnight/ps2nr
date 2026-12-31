#pragma once
// Which controller port a game controller takes. One that comes back, after an empty battery or a loose cable, gets the port that it had
// before, so two players do not change places when the second controller is back first. The players can still change on purpose: quick
// menu, Change keys, Gamepad buttons, Controllers. Works for two ports and for the four of a multitap.
#include "ps2/os.hpp"
#include "ps2/system.hpp"
#include <SDL.h>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>

namespace pad_ports {
constexpr int kMost = 4;
struct Mark {
    bool set = false;
    SDL_JoystickGUID guid{};
    std::string serial, path;
};
inline Mark last[kMost];  // the controller that each port has or had

// Port 1 without its controller. The game sees an empty port for this many of its frames, half a second at full speed; then the port counts
// as plugged in again, for the keyboard. Frames and not time, because a game that runs slowly would miss it (Rumble Racing pauses after 10
// to 14 frames), and because they stand still while the quick menu holds the game. PS2_PAD_EMPTY=0 leaves the moment out, for a game that does not pause
// by itself: such a game would only lose the time it needs to set the controller up again.
inline constexpr struct EmptyFrames {  // asked when it is first needed, not before main(): a line in switches.txt would come too late
    static std::uint64_t ask() { const std::string set = ps2::os::env("PS2_PAD_EMPTY"); return set.empty() ? 30 : std::strtoull(set.c_str(), nullptr, 10); }
    operator std::uint64_t() const { static const std::uint64_t n = ask(); return n; }
} kEmptyFrames{};
inline std::uint64_t (*frames)() = ps2::frames_run;  // host/pad_test.cpp has no game and counts itself
inline bool empty = false;
inline std::uint64_t empty_until = 0;
inline bool in_use = false;  // the first player used the controller last, not the keyboard

inline Mark mark(SDL_GameController *pad) {
    const auto text = [](const char *s) { return std::string(s ? s : ""); };
    SDL_Joystick *j = SDL_GameControllerGetJoystick(pad);
    std::string path = text(SDL_JoystickPath(j));
    if (path.rfind("XInput#", 0) == 0) path.clear();  // a slot of Windows, which the next controller may get, and no socket
    return {true, SDL_JoystickGetGUID(j), text(SDL_JoystickGetSerial(j)), path};
}

// How sure it is that both are the same controller; 0: they are not. The serial counts most, but cheap pads all have the same one. The
// system's path names the USB socket on Windows, but for SDL's XInput driver (see mark); on Linux it is a number that the next device may
// get, so it never counts alone.
inline int likeness(const Mark &a, const Mark &b) {
    if (!a.set || !b.set) return 0;
    const bool both = !a.serial.empty() && !b.serial.empty();
    if (both && a.serial != b.serial) return 0;
    const bool model = !std::memcmp(&a.guid, &b.guid, sizeof a.guid);
    if (!both && !model) return 0;
    return (both ? 4 : 0) + (!a.path.empty() && a.path == b.path ? 2 : 0) + (model ? 1 : 0);
}

// The port for a controller: of the free ones the one it had, else the first; -1 without a free port.
inline int choose(const Mark &m, SDL_GameController *const *pads, int count) {
    int best = -1, most = -1;
    for (int port = 0; port < count; ++port)
        if (const int like = pads[port] ? -1 : likeness(m, last[port]); like > most) best = port, most = like;
    return best;
}

// Whether a free port has lost a controller of this model: worth a word to the player when one is plugged in that joins with a button only.
inline bool missed(const SDL_JoystickGUID &guid, SDL_GameController *const *pads, int count) {
    for (int port = 0; port < count; ++port)
        if (!pads[port] && last[port].set && !std::memcmp(&last[port].guid, &guid, sizeof guid)) return true;
    return false;
}
}  // namespace pad_ports
