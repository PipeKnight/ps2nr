#pragma once
#include <array>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>

// How the released games read wheel.ini, word for word from Tourist Trophy 1.0.1 (host/wheel.hpp, MIT, PipeKnight). ps2padtest reads with it what this
// version wrote, because a player can go back. Not to be changed.
namespace released_wheel {
struct Binding {
    std::string id = "-";
    int index = -1, idle = 0, end = 0;
    bool same(const Binding &b) const { return id == b.id && index == b.index; }
};
struct Profile {
    // Left, right, throttle, brake, L1, R1, Circle, Cross, Start.
    std::array<Binding, 9> map;
    int dead = 3, range = 100;
    bool valid() const {
        if (dead < 0 || dead > 20 || range < 25 || range > 100) return false;
        for (int i = 0; i < 9; ++i) {
            const auto &b = map[i];
            if (i >= 4 && b.id == "-" && b.index == -1) continue;
            if (b.id.size() < 33 || b.index < 0 || b.index > 255 ||
                b.id.size() > 40 || b.id == "-") return false;
            if (i >= 4) continue;
            if (b.idle < -32768 || b.idle > 32767 || b.end < -32768 || b.end > 32767 ||
                std::abs(b.end - b.idle) < 4096) return false;
        }
        auto opposite = [&](int n) {
            auto &a = map[n], &b = map[n+1];
            return a.idle == b.idle && (a.end < a.idle) != (b.end < b.idle);
        };
        return map[0].same(map[1]) && opposite(0) && !map[0].same(map[2]) &&
               !map[0].same(map[3]) && (!map[2].same(map[3]) || opposite(2));
    }
};

inline Profile active;
inline std::filesystem::path file;
inline bool ready = false, armed = false;
inline void load(const std::filesystem::path &path) {
    file = path;
    armed = ready = false;
    std::ifstream in(file);
    Profile p;
    std::string version;
    if (!(in >> version >> p.dead >> p.range) || version != "wheel-v1") return;
    for (auto &b : p.map) if (!(in >> b.id >> b.index >> b.idle >> b.end)) return;
    if (p.valid()) { active = p; ready = true; }
}
}  // namespace released_wheel
