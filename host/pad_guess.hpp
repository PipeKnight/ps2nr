#pragma once
// Controllers for which SDL knows no button layout, for example an 8BitDo pad in its D-input mode on Windows. They used to be ignored. Now such a
// pad gets the usual layout for its number of buttons, axes and hats. It takes a port only when a button on it is pressed: many other devices
// also call themselves joysticks and must not take the first player's place. PS2_PAD_GUESS=0 turns it off.
#include <SDL.h>
#include "ps2/os.hpp"
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace pad_guess {
struct Waiting {
    SDL_JoystickID id;
    SDL_Joystick *handle;
};
inline std::vector<Waiting> waiting;

// The name for a message on the screen, whose font has ASCII only. Windows calls most such pads "Controller with 6 axes and 24 buttons".
inline std::string label(int vendor, const char *name) {
    if (vendor == 0x2DC8) return "8BitDo controller";
    std::string out;
    for (const char *c = name ? name : ""; *c && out.size() < 32; ++c)
        if (*c >= 32 && *c < 127) out += *c;
    return out.empty() ? "Unknown controller" : out;
}

inline std::string label(SDL_Joystick *j) { return label(SDL_JoystickGetVendor(j), SDL_JoystickName(j)); }

// Wheels, flight sticks and the like: made for playing, but no pad.
inline bool is_other(SDL_JoystickType type) { return type >= SDL_JOYSTICK_TYPE_WHEEL && type <= SDL_JOYSTICK_TYPE_THROTTLE; }

// A steering wheel, as far as its kind, its maker or its name tells. SDL knows the kind of few models only.
inline bool is_wheel(int device) {
    if (SDL_JoystickGetDeviceType(device) == SDL_JOYSTICK_TYPE_WHEEL) return true;
    const int vendor = SDL_JoystickGetDeviceVendor(device);
    if (vendor == 0x346E || vendor == 0x0EB7 || vendor == 0x3416 || vendor == 0x2433) return true;  // Moza, Fanatec, Cammus, Asetek
    const char *given = SDL_JoystickNameForIndex(device);
    std::string name = given ? given : "";
    std::transform(name.begin(), name.end(), name.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    for (const char *word : {"wheel", "driving force", "moza", "fanatec", "simucube", "simagic", "cammus", "asetek", "simsteering", "directforce", "g25 ", "g27 ", "g29 ", "g920 ", "g923 ", "pedals"})
        if (name.find(word) != std::string::npos) return true;
    return false;
}

inline bool is_pad(SDL_Joystick *j) {
    switch (SDL_JoystickGetType(j)) {
    case SDL_JOYSTICK_TYPE_WHEEL: case SDL_JOYSTICK_TYPE_FLIGHT_STICK: case SDL_JOYSTICK_TYPE_THROTTLE: case SDL_JOYSTICK_TYPE_DANCE_PAD:
    case SDL_JOYSTICK_TYPE_GUITAR: case SDL_JOYSTICK_TYPE_DRUM_KIT: return false;
    default: return SDL_JoystickNumButtons(j) >= 8 && (SDL_JoystickNumAxes(j) >= 2 || SDL_JoystickNumHats(j) >= 1);
    }
}

// A trigger rests at one end of its axis, a stick in the middle.
inline bool rests_at_end(SDL_Joystick *j, int axis) {
    Sint16 first = 0;
    const Sint16 now = SDL_JoystickGetAxis(j, axis);
    return (SDL_JoystickGetAxisInitialState(j, axis, &first) ? std::min(first, now) : now) < -24000;
}

inline std::string layout(SDL_Joystick *j) {
    const int buttons = SDL_JoystickNumButtons(j), axes = SDL_JoystickNumAxes(j), hats = SDL_JoystickNumHats(j);
    const bool pad_buttons = !hats && buttons >= 16;  // the d-pad as buttons 12 to 15
    std::string out;
    auto bind = [&](const char *what, const std::string &where) { out += std::string(what) + ":" + where + ","; };
    auto row = [&](std::initializer_list<const char *> names) {
        int n = 0;
        for (const char *name : names) {
            if (*name && n < buttons) bind(name, "b" + std::to_string(n));
            ++n;
        }
    };
    // Which axes are what. If nothing tells the two usual places of the right stick apart, both count: the unused one stays in the middle.
    std::string left, right;
    auto analog = [&](int l, int r) { left = "a" + std::to_string(l), right = "a" + std::to_string(r); };
    auto stick = [&](int x, int y) { bind("rightx", "a" + std::to_string(x)), bind("righty", "a" + std::to_string(y)); };
    if (axes >= 2) bind("leftx", "a0"), bind("lefty", "a1");
    if (axes >= 6) {
        const bool end[4] = {rests_at_end(j, 2), rests_at_end(j, 3), rests_at_end(j, 4), rests_at_end(j, 5)};
        if (end[0] && end[3] && !end[1] && !end[2]) analog(2, 5), stick(3, 4);
        else if (end[1] && end[2] && !end[0] && !end[3]) analog(3, 4), stick(2, 5);
        else if (end[2] && end[3] && !end[0] && !end[1]) analog(5, 4), stick(2, 3);  // brake and accelerator
        else stick(2, 5), stick(3, 4);
    } else if (axes == 5) {
        stick(3, 4), left = "+a2", right = "-a2";  // both triggers on one axis
    } else if (axes == 4) {
        stick(2, 3);
    }
    const char *l2 = left.empty() ? "lefttrigger" : "", *r2 = right.empty() ? "righttrigger" : "";
    if (buttons >= 15 && !pad_buttons)  // the order of the HID standard, with the never built C and Z buttons at 2 and 5
        row({"a", "b", "", "x", "y", "", "leftshoulder", "rightshoulder", l2, r2, "back", "start", "guide", "leftstick", "rightstick"});
    else if (buttons >= 12)  // most pads for DirectInput, after the PlayStation's
        row({"x", "a", "b", "y", "leftshoulder", "rightshoulder", l2, r2, "back", "start", "leftstick", "rightstick", pad_buttons ? "" : "guide"});
    else  // as on the Xbox
        row({"a", "b", "x", "y", "leftshoulder", "rightshoulder", "back", "start", "leftstick", "rightstick"});
    if (!left.empty()) bind("lefttrigger", left), bind("righttrigger", right);
    if (hats) bind("dpup", "h0.1"), bind("dpright", "h0.2"), bind("dpdown", "h0.4"), bind("dpleft", "h0.8");
    else if (pad_buttons) bind("dpup", "b12"), bind("dpdown", "b13"), bind("dpleft", "b14"), bind("dpright", "b15");
    else if (axes >= 2 && axes < 4) bind("dpleft", "-a0"), bind("dpright", "+a0"), bind("dpup", "-a1"), bind("dpdown", "+a1");  // no stick, only a d-pad
    return out;
}

// The community's list of layouts, https://github.com/mdqinc/SDL_GameControllerDB, whose path PS2_PAD_LIST gives. It is asked only about devices
// that SDL does not know: a pad that works keeps the layout it has. PS2_PAD_LIST_PLATFORM asks for the entries of another system, for tests.
struct Entry {
    int rank;  // 0 the same device and version, 1 another version, 2 another connection (USB, Bluetooth)
    std::string name, map;
};

// The layout without the buttons, axes and hats that this device does not have; nothing if too little is left to play.
inline std::string fitted(SDL_Joystick *j, const std::string &map) {
    std::string out;
    bool cross = false, steer = false;
    for (std::size_t at = 0; at < map.size();) {
        const std::size_t end = std::min(map.find(',', at), map.size()), colon = map.find(':', at);
        if (colon < end) {
            std::size_t v = colon + 1;
            if (v < end && (map[v] == '+' || map[v] == '-')) ++v;
            const char kind = v < end ? map[v] : ' ';
            const bool number = v + 1 < end && map[v + 1] >= '0' && map[v + 1] <= '9';
            const int n = number ? std::atoi(map.c_str() + v + 1) : 0;
            const bool lacks = number && ((kind == 'b' && n >= SDL_JoystickNumButtons(j)) || (kind == 'a' && n >= SDL_JoystickNumAxes(j)) || (kind == 'h' && n >= SDL_JoystickNumHats(j)));
            if (!lacks) {
                const std::string what = map.substr(at, colon - at);
                cross |= what == "a";
                steer |= what == "leftx" || what == "dpleft";
                out += map.substr(at, end - at) + ",";
            }
        }
        at = end + 1;
    }
    return cross && steer ? out : std::string();
}

inline std::vector<Entry> entries(SDL_Joystick *j) {
    std::vector<Entry> found;
    const std::string path = ps2::os::env("PS2_PAD_LIST");
    const int vendor = SDL_JoystickGetVendor(j), product = SDL_JoystickGetProduct(j);
    if (path.empty() || !vendor || !product) return found;
    std::FILE *f = ps2::os::open(path, "rb");
    if (!f) {
        std::fprintf(stderr, "[pad] cannot read the list of layouts %s\n", path.c_str());
        return found;
    }
    std::string platform = ps2::os::env("PS2_PAD_LIST_PLATFORM");
    platform = "platform:" + (platform.empty() ? std::string(SDL_GetPlatform()) : platform) + ",";
    // A device number in the list: connection, checksum, vendor, 0, product, 0, version, driver; two bytes each, the low one first
    auto swapped = [](int v) {
        char s[5];
        std::snprintf(s, sizeof s, "%02x%02x", v & 255, v >> 8 & 255);
        return std::string(s);
    };
    char guid[33] = {};
    SDL_JoystickGetGUIDString(SDL_JoystickGetGUID(j), guid, sizeof(guid));
    const std::string own = guid, device = swapped(vendor) + "0000" + swapped(product) + "0000";
    char line[2048];
    while (std::fgets(line, sizeof line, f)) {
        std::string s = line;
        if (s.size() < 40 || s[0] == '#' || s.compare(8, 16, device) || s.find(platform) == std::string::npos) continue;
        const std::size_t a = s.find(','), b = s.find(',', a + 1);
        if (a != 32 || b == std::string::npos) continue;
        while (!s.empty() && (s.back() == '\n' || s.back() == '\r')) s.pop_back();
        Entry e{s.compare(0, 4, own, 0, 4) ? 2 : s.compare(24, 4, own, 24, 4) ? 1 : 0, s.substr(a + 1, b - a - 1), s.substr(b + 1)};
        e.map.erase(e.map.find(platform));
        e.map = fitted(j, e.map);
        if (!e.map.empty()) found.push_back(std::move(e));
    }
    std::fclose(f);
    std::stable_sort(found.begin(), found.end(), [](const Entry &a, const Entry &b) { return a.rank < b.rank; });
    return found;
}

// A new device without a layout: true if the list has one for it, which SDL knows then.
inline bool from_list(int device, std::string &name) {
    SDL_Joystick *j = SDL_JoystickOpen(device);
    if (!j) return false;
    char guid[33] = {};
    SDL_JoystickGetGUIDString(SDL_JoystickGetGUID(j), guid, sizeof(guid));
    bool known = false;
    for (const Entry &e : entries(j)) {
        if (SDL_GameControllerAddMapping((std::string(guid) + "," + e.name + "," + e.map).c_str()) < 0 || !SDL_IsGameController(device)) continue;
        name = e.name;
        known = true;
        break;
    }
    SDL_JoystickClose(j);
    return known;
}

// A new device without a layout. True if it is a pad that now waits for its first button.
inline bool offer(int device) {
    const SDL_JoystickID id = SDL_JoystickGetDeviceInstanceID(device);
    for (const Waiting &w : waiting)
        if (w.id == id) return false;
    SDL_Joystick *j = SDL_JoystickOpen(device);
    if (!j) return false;
    if (!is_pad(j)) {
        SDL_JoystickClose(j);
        return false;
    }
    waiting.push_back({id, j});
    return true;
}

inline void forget(SDL_JoystickID id) {
    for (std::size_t i = 0; i < waiting.size(); ++i)
        if (waiting[i].id == id) {
            SDL_JoystickClose(waiting[i].handle);
            waiting.erase(waiting.begin() + static_cast<std::ptrdiff_t>(i));
            return;
        }
}

// The first button of a waiting pad: gives SDL the layout. Returns the device's number for SDL_GameControllerOpen, or -1.
inline int accept(SDL_JoystickID id, std::string &name, std::string &map) {
    for (const Waiting &w : waiting) {
        if (w.id != id) continue;
        char guid[33] = {};
        SDL_JoystickGetGUIDString(SDL_JoystickGetGUID(w.handle), guid, sizeof(guid));
        name = label(w.handle);
        map = layout(w.handle);
        std::string plain = name;
        std::replace(plain.begin(), plain.end(), ',', ' ');
        if (SDL_GameControllerAddMapping((std::string(guid) + "," + plain + "," + map).c_str()) < 0) return -1;
        for (int i = 0; i < SDL_NumJoysticks(); ++i)
            if (SDL_JoystickGetDeviceInstanceID(i) == id) return SDL_IsGameController(i) ? i : -1;
    }
    return -1;
}
}  // namespace pad_guess
