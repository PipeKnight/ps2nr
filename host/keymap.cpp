#include "keymap.hpp"

#include "ps2/pace.hpp"

#include <SDL.h>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <map>

namespace keymap {
namespace {

struct Info {
    const char *name;     // the word in keys.ini
    const char *comment;  // the line in keys.ini
};

// One row for every Action, in the order of the enum.
constexpr Info kInfo[ActionCount] = {
    {"dpad_up", "D-pad directions"},
    {"dpad_down", ""},
    {"dpad_left", ""},
    {"dpad_right", ""},
    {"left_up", "left stick directions (left and right steer in the standard racing layout)"},
    {"left_down", ""},
    {"left_left", ""},
    {"left_right", ""},
    {"right_up", "right stick directions"},
    {"right_down", ""},
    {"right_left", ""},
    {"right_right", ""},
    {"cross", "the four buttons on the right"},
    {"circle", ""},
    {"square", ""},
    {"triangle", ""},
    {"l1", "the four shoulder buttons"},
    {"r1", ""},
    {"l2", ""},
    {"r2", ""},
    {"l3", "the sticks pressed in"},
    {"r3", ""},
    {"start", "Start and Select"},
    {"select", ""},
    {"roll", "hold to also send the left stick direction to the right stick"},
    {"rage", "press both stick buttons together"},
    {"help", "a key that shows the key card at once (none by default: F1 opens the quick menu, whose Keys entry shows the card)"},
    {"menu", "another key for the quick menu (none by default: F1 opens it; on a controller: hold Select, then press Start, or press the Guide button)"},
};

constexpr int kScancodes = SDL_NUM_SCANCODES;

std::string squash(const std::string &text) {
    std::string out;
    for (unsigned char c : text)
        if (std::isalnum(c)) out += static_cast<char>(std::tolower(c));
    return out;
}

std::string trim(const std::string &s) {
    std::size_t a = 0, b = s.size();
    while (a < b && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
    while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
    return s.substr(a, b - a);
}

// every name a key or mouse button may be written with, squashed (lower case, letters and digits only) -> input
const std::map<std::string, int> &names() {
    static const std::map<std::string, int> table = [] {
        std::map<std::string, int> t;
        for (int sc = 1; sc < kScancodes; ++sc) {
            const char *name = SDL_GetScancodeName(static_cast<SDL_Scancode>(sc));
            if (name && *name && !squash(name).empty()) t.emplace(squash(name), sc);
        }
        const auto add = [&](const char *name, int input) { t[squash(name)] = input; };
        add("Ctrl", SDL_SCANCODE_LCTRL), add("Control", SDL_SCANCODE_LCTRL), add("Strg", SDL_SCANCODE_LCTRL);
        add("LCtrl", SDL_SCANCODE_LCTRL), add("RCtrl", SDL_SCANCODE_RCTRL);
        add("Shift", SDL_SCANCODE_LSHIFT), add("LShift", SDL_SCANCODE_LSHIFT), add("RShift", SDL_SCANCODE_RSHIFT);
        add("Alt", SDL_SCANCODE_LALT), add("LAlt", SDL_SCANCODE_LALT), add("RAlt", SDL_SCANCODE_RALT);
        add("Enter", SDL_SCANCODE_RETURN), add("Esc", SDL_SCANCODE_ESCAPE), add("Leertaste", SDL_SCANCODE_SPACE);
        add("KPEnter", SDL_SCANCODE_KP_ENTER), add("NumEnter", SDL_SCANCODE_KP_ENTER), add("NumpadEnter", SDL_SCANCODE_KP_ENTER);
        add("Del", SDL_SCANCODE_DELETE), add("Ins", SDL_SCANCODE_INSERT), add("PgUp", SDL_SCANCODE_PAGEUP), add("PgDn", SDL_SCANCODE_PAGEDOWN);
        add("Caps", SDL_SCANCODE_CAPSLOCK), add("Comma", SDL_SCANCODE_COMMA), add("Period", SDL_SCANCODE_PERIOD);
        add("Semicolon", SDL_SCANCODE_SEMICOLON), add("Minus", SDL_SCANCODE_MINUS), add("Plus", SDL_SCANCODE_EQUALS);
        add("Left Mouse", kMouseLeft), add("LMB", kMouseLeft), add("Mouse1", kMouseLeft), add("MouseLeft", kMouseLeft);
        add("Right Mouse", kMouseRight), add("RMB", kMouseRight), add("Mouse2", kMouseRight), add("MouseRight", kMouseRight);
        add("Middle Mouse", kMouseMiddle), add("MMB", kMouseMiddle), add("Mouse3", kMouseMiddle), add("MouseMiddle", kMouseMiddle);
        add("Wheel Click", kMouseMiddle);
        add("Mouse X1", kMouseX1), add("Mouse4", kMouseX1), add("MouseBack", kMouseX1), add("Mouse Side 1", kMouseX1);
        add("Mouse X2", kMouseX2), add("Mouse5", kMouseX2), add("MouseForward", kMouseX2), add("Mouse Side 2", kMouseX2);
        add("Wheel Up", kWheelUp), add("Mouse Wheel Up", kWheelUp), add("Wheel Down", kWheelDown), add("Mouse Wheel Down", kWheelDown);
        return t;
    }();
    return table;
}

bool lookup(const std::string &text, int &input) {
    const std::string key = squash(text);
    if (key.empty()) return false;
    const auto it = names().find(key);
    if (it == names().end()) {
        // "key 123": a key by its SDL scancode number, which is how keys.ini holds a key that has no name (written by the quick menu's Change keys)
        if (key.size() > 3 && key.size() <= 6 && key.compare(0, 3, "key") == 0 && std::all_of(key.begin() + 3, key.end(), [](unsigned char c) { return std::isdigit(c) != 0; })) {
            const int number = std::atoi(key.c_str() + 3);
            if (number > 0 && number < kScancodes) {
                input = number;
                return true;
            }
        }
        return false;
    }
    input = it->second;
    return true;
}

}  // namespace

const char *action_name(int action) { return kInfo[action].name; }

const char *look_name(int look) {
    static const char *const names[kLookCount] = {"Crisp", "Crisp + smooth edges", "Soft", "Soft + smooth edges", "Sharp", "Sharp + smooth edges", "FSR 1 (more work)"};
    return names[look < 0 || look >= kLookCount ? 0 : look];
}

const char *look_word(int look) {
    static const char *const words[kLookCount] = {"crisp", "crisp_edges", "soft", "soft_edges", "sharp", "sharp_edges", "fsr1"};
    return words[look < 0 || look >= kLookCount ? 0 : look];
}

namespace {
// keys.ini text with its `name` line set to `line` (other lines untouched; the line is added at the end when missing). When the name
// stands on several lines the last one is replaced, because the reader lets a later line win.
std::string with_line(const std::string &file_text, const std::string &name, const std::string &line) {
    std::vector<std::string> rows;
    std::size_t pos = 0;
    while (pos < file_text.size()) {
        const std::size_t end = file_text.find('\n', pos);
        rows.push_back(file_text.substr(pos, end == std::string::npos ? std::string::npos : end - pos));
        pos = end == std::string::npos ? file_text.size() : end + 1;
    }
    const bool final_newline = file_text.empty() || file_text.back() == '\n';
    int found = -1;
    for (int i = 0; i < static_cast<int>(rows.size()); ++i) {
        const std::string t = trim(rows[i]);
        const std::size_t eq = t.find('=');
        if (eq != std::string::npos && t[0] != '#' && t[0] != ';' && squash(t.substr(0, eq)) == name) found = i;
    }
    if (found >= 0) rows[found] = line + (!rows[found].empty() && rows[found].back() == '\r' ? "\r" : "");
    else rows.push_back(line);
    std::string out;
    for (std::size_t i = 0; i < rows.size(); ++i) out += rows[i] + (i + 1 < rows.size() || final_newline || found < 0 ? "\n" : "");
    return out;
}

// whether the file says something in this line (a comment does not count)
bool has_line(const std::string &file_text, const std::string &name) {
    for (std::size_t from = 0; from < file_text.size();) {
        const std::size_t end = std::min(file_text.find('\n', from), file_text.size());
        const std::string row = trim(file_text.substr(from, end - from));
        if (!row.empty() && row[0] != '#' && row[0] != ';' && row.find('=') != std::string::npos && squash(row.substr(0, row.find('='))) == name) return true;
        from = end + 1;
    }
    return false;
}

}  // namespace

std::string with_look(const std::string &file_text, int look) { return with_line(file_text, "look", std::string("look = ") + look_word(look)); }

std::string with_scale(const std::string &file_text, int scale) { return with_line(file_text, "scale", "scale = " + std::to_string(scale)); }

const char *renderer_word(int renderer) { return renderer == 1 ? "pcsx2" : "classic"; }

std::string with_renderer(const std::string &file_text, int renderer) { return with_line(file_text, "renderer", std::string("renderer = ") + renderer_word(renderer)); }

const char *sharp_2d_word(int sharp) {
    static const char *const kWords[] = {"soft", "sharp", "sharpest"};
    return kWords[sharp >= 0 && sharp <= 2 ? sharp : 1];
}

std::string with_sharp_2d(const std::string &file_text, int sharp) { return with_line(file_text, "sharp2d", std::string("sharp_2d = ") + sharp_2d_word(sharp)); }

std::string with_picture_format(const std::string &file_text, int format) {
    const std::string out = with_line(file_text, "pictureformat", std::string("picture_format = ") + display_settings::kFormatWords[format]);
    // the older line: kept in step for a player who goes back to an older version
    return has_line(out, "widescreen") ? with_line(out, "widescreen", format == display_settings::kStretched ? "widescreen = on" : "widescreen = off") : out;
}

const char *deinterlace_word(int mode) {
    static const char *const kNames[] = {"auto", "off", "blend"};
    return kNames[mode < 0 ? 0 : (mode > 2 ? 2 : mode)];
}
std::string with_deinterlace(const std::string &file_text, int mode) { return with_line(file_text, "deinterlace", std::string("deinterlace = ") + deinterlace_word(mode)); }

const char *bilinear_word(int mode) {
    static const char *const kNames[] = {"auto", "off", "smooth", "sharp"};
    return kNames[mode < -1 ? 0 : (mode > 2 ? 3 : mode + 1)];
}
std::string with_bilinear(const std::string &file_text, int mode) { return with_line(file_text, "bilinear", std::string("bilinear = ") + bilinear_word(mode)); }

const char *const kFsrSharpening[] = {"strong", "medium", "light", "off"};
const char *fsr_sharpening_word(int strength) { return kFsrSharpening[strength >= 0 && strength <= 3 ? strength : 0]; }
std::string with_fsr_sharpening(const std::string &file_text, int strength) { return with_line(file_text, "fsrsharpening", std::string("fsr_sharpening = ") + fsr_sharpening_word(strength)); }

std::string with_volume(const std::string &file_text, int percent) { return with_line(file_text, "volume", "volume = " + std::to_string(percent)); }
std::string with_headroom(const std::string &file_text, int db) { return with_line(file_text, "mixheadroomdb", "mix_headroom_db = " + std::to_string(db)); }
std::string with_mute(const std::string &file_text, bool on) { return with_line(file_text, "mute", std::string("mute = ") + (on ? "on" : "off")); }
std::string with_mute_background(const std::string &file_text, bool on) {
    return with_line(file_text, "muteinbackground", std::string("mute_in_background = ") + (on ? "on" : "off"));
}
std::string with_sound_device(const std::string &file_text, const std::string &name) {
    return with_line(file_text, "sounddevice", "sound_device = " + (name.empty() ? "default" : name));
}
std::string with_sound_when_slow(const std::string &file_text, bool as_it_comes) {
    return with_line(file_text, "soundwhenslow", std::string("sound_when_slow = ") + (as_it_comes ? "as_it_comes" : "stretched"));
}

std::string full_file(const std::string &first) {
    std::string out = default_file_text();
    for (std::size_t from = 0; from < first.size();) {
        const std::size_t end = std::min(first.find('\n', from), first.size());
        const std::string row = trim(first.substr(from, end - from));
        if (!row.empty() && row[0] != '#' && row[0] != ';' && row[0] != '[' && row.find('=') != std::string::npos) out = with_line(out, squash(row.substr(0, row.find('='))), row);
        from = end + 1;
    }
    return out;
}

std::string with_setting(const std::string &file_text, const std::string &key, const std::string &name, const std::string &value) {
    return with_line(file_text, key, name + " = " + value);
}

std::string with_analog(const std::string &file_text, const analog_feel::Settings &was, const analog_feel::Settings &now) {
    std::string out = file_text;
    if (was.dead != now.dead || was.response != now.response) {
        out = with_line(out, "stickdeadzone", analog_feel::dead_line(now));
        out = with_line(out, "stickresponse", analog_feel::response_line(now));
        // Enthusia Professional Racing 1.0.1 knows this line only; here it counts where the two above are missing
        if (const int preset = analog_feel::preset_of(now); preset < analog_feel::kPresets) out = with_line(out, "leftstick", std::string("left_stick = ") + analog_feel::preset_word(preset));
    }
    if (was.start != now.start || was.end != now.end) {
        out = with_line(out, "triggerstart", analog_feel::start_line(now));
        out = with_line(out, "triggerend", analog_feel::end_line(now));
    }
    return out;
}

const char *input_mode_word(InputMode mode) {
    switch (mode) {
    case InputMode::Controller: return "controller";
    case InputMode::KeyboardMouse:
    default: return "keyboard_mouse";
    }
}

const char *input_mode_name(InputMode mode) {
    switch (mode) {
    case InputMode::Controller: return "Controller";
    case InputMode::KeyboardMouse:
    default: return "Keyboard + Mouse";
    }
}

bool parse_input_mode(const std::string &text, InputMode &out) {
    const std::string v = squash(text);
    if (v == "keyboardmouse" || v == "kbm" || v == "kb" || v == "0") {
        out = InputMode::KeyboardMouse;
        return true;
    }
    if (v == "controller" || v == "pad" || v == "gamepad" || v == "1") {
        out = InputMode::Controller;
        return true;
    }
    return false;
}

std::string with_input_mode(const std::string &file_text, InputMode mode) {
    return with_line(file_text, "inputmode", std::string("input_mode = ") + input_mode_word(mode));
}

std::string with_controller_port1(const std::string &file_text, const std::string &guid, const std::string &name) {
    std::string out = with_line(file_text, "controllerport1guid", "controller_port1_guid = " + guid);
    std::string label = name;  // the device's own text: a line break in it would start a new line of the file
    for (char &c : label)
        if (static_cast<unsigned char>(c) < 32 || c == 127) c = ' ';
    out = with_line(out, "controllerport1name", "controller_port1_name = " + trim(label));
    return out;
}

std::string pad_bind_word(PadBind bind) {
    if (bind.kind == PadBindKind::Button) {
        const char *s = SDL_GameControllerGetStringForButton(static_cast<SDL_GameControllerButton>(bind.code));
        if (s && *s) return s;
    } else if (bind.kind == PadBindKind::AxisPos || bind.kind == PadBindKind::AxisNeg) {
        const char *s = SDL_GameControllerGetStringForAxis(static_cast<SDL_GameControllerAxis>(bind.code));
        if (s && *s) return std::string("axis:") + s + (bind.kind == PadBindKind::AxisPos ? "+" : "-");
    }
    return "none";
}

std::string pad_bind_name(PadBind bind) {
    if (bind.kind == PadBindKind::Button) {
        switch (bind.code) {
        case SDL_CONTROLLER_BUTTON_A: return "A";
        case SDL_CONTROLLER_BUTTON_B: return "B";
        case SDL_CONTROLLER_BUTTON_X: return "X";
        case SDL_CONTROLLER_BUTTON_Y: return "Y";
        case SDL_CONTROLLER_BUTTON_BACK: return "Back";
        case SDL_CONTROLLER_BUTTON_GUIDE: return "Guide";
        case SDL_CONTROLLER_BUTTON_START: return "Start";
        case SDL_CONTROLLER_BUTTON_LEFTSTICK: return "L3";
        case SDL_CONTROLLER_BUTTON_RIGHTSTICK: return "R3";
        case SDL_CONTROLLER_BUTTON_LEFTSHOULDER: return "LB";
        case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: return "RB";
        case SDL_CONTROLLER_BUTTON_DPAD_UP: return "D-Pad Up";
        case SDL_CONTROLLER_BUTTON_DPAD_DOWN: return "D-Pad Down";
        case SDL_CONTROLLER_BUTTON_DPAD_LEFT: return "D-Pad Left";
        case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: return "D-Pad Right";
        default: {
            const char *s = SDL_GameControllerGetStringForButton(static_cast<SDL_GameControllerButton>(bind.code));
            if (s && *s) return s;
            break;
        }
        }
    } else if (bind.kind == PadBindKind::AxisPos || bind.kind == PadBindKind::AxisNeg) {
        if (bind.kind == PadBindKind::AxisPos && bind.code == SDL_CONTROLLER_AXIS_TRIGGERLEFT) return "LT";
        if (bind.kind == PadBindKind::AxisPos && bind.code == SDL_CONTROLLER_AXIS_TRIGGERRIGHT) return "RT";
        const char *s = SDL_GameControllerGetStringForAxis(static_cast<SDL_GameControllerAxis>(bind.code));
        if (s && *s) return std::string(s) + (bind.kind == PadBindKind::AxisPos ? "+" : "-");
    }
    return "None";
}

bool parse_pad_bind(const std::string &text, PadBind &out) {
    const std::string t = trim(text);
    std::string lower;
    lower.reserve(t.size());
    for (unsigned char c : t) lower += static_cast<char>(std::tolower(c));
    if (lower.empty() || lower == "none") {
        out = PadBind{};
        return true;
    }
    if (lower.size() > 6 && lower.compare(0, 5, "axis:") == 0) {
        const char sign = lower.back();
        if (sign != '+' && sign != '-') return false;
        const std::string axis_str = lower.substr(5, lower.size() - 6);
        const SDL_GameControllerAxis axis = SDL_GameControllerGetAxisFromString(axis_str.c_str());
        if (axis == SDL_CONTROLLER_AXIS_INVALID) return false;
        out.kind = (sign == '+') ? PadBindKind::AxisPos : PadBindKind::AxisNeg;
        out.code = static_cast<int>(axis);
        return true;
    }
    const SDL_GameControllerButton btn = SDL_GameControllerGetButtonFromString(lower.c_str());
    if (btn != SDL_CONTROLLER_BUTTON_INVALID) {
        out.kind = PadBindKind::Button;
        out.code = static_cast<int>(btn);
        return true;
    }
    return false;
}

std::string with_pad_input(const std::string &file_text, int action, PadBind bind) {
    if (action < 0 || action >= ActionCount) return file_text;
    const std::string key = std::string("pad_") + kInfo[action].name;
    return with_line(file_text, squash(key), key + " = " + pad_bind_word(bind));
}

namespace {
bool is_guide(PadBind bind) { return bind.kind == PadBindKind::Button && bind.code == SDL_CONTROLLER_BUTTON_GUIDE; }
}  // namespace

std::string pad_row_refusal(int action) {
    if (action >= LeftUp && action <= RightRight) return std::string(action_label(action)) + ": the controller's own stick does this.";
    if (action == Roll) return "Roll is for the keyboard only.";
    return action < 0 || action >= kChangeableCount ? "Not a button of the controller." : "";
}

bool assign_pad_input(Config &config, int action, PadBind bind, std::vector<int> &changed, std::string &message) {
    changed.clear();
    message = pad_row_refusal(action);
    if (!message.empty()) return false;
    if (is_guide(bind)) {
        message = "Guide opens this menu. Press another button.";
        return false;
    }
    if (config.pad_inputs[action] == bind) {
        message = std::string(action_label(action)) + " already has " + pad_bind_name(bind) + ".";
        return true;
    }
    const PadBind old = config.pad_inputs[action];
    config.pad_inputs[action] = bind;
    changed.push_back(action);
    std::string swapped;
    if (bind.kind != PadBindKind::None) {
        for (int other = 0; other < ActionCount; ++other) {
            if (other == action) continue;
            if (config.pad_inputs[other] != bind) continue;
            config.pad_inputs[other] = (other < kChangeableCount) ? old : PadBind{};
            changed.push_back(other);
            swapped += std::string(" ") + action_label(other) +
                (config.pad_inputs[other].kind == PadBindKind::None ? " lost it." : " got " + pad_bind_name(config.pad_inputs[other]) + ".");
        }
    }
    message = std::string(action_label(action)) + " now has " + pad_bind_name(bind) + "." + swapped;
    return true;
}

bool read_old_pad_buttons(const std::string &value, Config &config, const bool (&keep)[ActionCount]) {
    static constexpr int kButtons[8] = {SDL_CONTROLLER_BUTTON_A, SDL_CONTROLLER_BUTTON_B, SDL_CONTROLLER_BUTTON_X, SDL_CONTROLLER_BUTTON_Y,
                                        SDL_CONTROLLER_BUTTON_LEFTSHOULDER, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, SDL_CONTROLLER_BUTTON_LEFTSTICK, SDL_CONTROLLER_BUTTON_RIGHTSTICK};
    static constexpr int kActions[8] = {Cross, Circle, Square, Triangle, L1, R1, L3, R3};
    static constexpr const char *kWords[8] = {"cross", "circle", "square", "triangle", "l1", "r1", "l3", "r3"};
    int button_of[8] = {-1, -1, -1, -1, -1, -1, -1, -1};
    std::size_t from = 0;
    for (int slot = 0; slot < 8; ++slot) {
        if (from > value.size()) return false;
        const std::size_t comma = std::min(value.find(',', from), value.size());
        const std::string word = squash(value.substr(from, comma - from));
        int at = 0;
        while (at < 8 && word != kWords[at]) ++at;
        if (at == 8 || button_of[at] >= 0) return false;
        button_of[at] = kButtons[slot];
        from = comma + 1;
    }
    if (from <= value.size()) return false;  // more than eight
    for (int i = 0; i < 8; ++i)
        if (!keep[kActions[i]]) config.pad_inputs[kActions[i]] = PadBind{PadBindKind::Button, button_of[i]};
    return true;
}

std::string with_old_pad_buttons(const std::string &file_text, const Config &config) {
    static constexpr int kButtons[8] = {SDL_CONTROLLER_BUTTON_A, SDL_CONTROLLER_BUTTON_B, SDL_CONTROLLER_BUTTON_X, SDL_CONTROLLER_BUTTON_Y,
                                        SDL_CONTROLLER_BUTTON_LEFTSHOULDER, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, SDL_CONTROLLER_BUTTON_LEFTSTICK, SDL_CONTROLLER_BUTTON_RIGHTSTICK};
    static constexpr int kActions[8] = {Cross, Circle, Square, Triangle, L1, R1, L3, R3};
    static constexpr const char *kNames[8] = {"Cross", "Circle", "Square", "Triangle", "L1", "R1", "L3", "R3"};
    std::string line;
    bool usual = true;
    for (int slot = 0; slot < 8; ++slot) {
        int at = 0;
        while (at < 8 && config.pad_inputs[kActions[at]] != PadBind{PadBindKind::Button, kButtons[slot]}) ++at;
        if (at == 8) return file_text;
        usual = usual && at == slot;
        line += std::string(slot ? ", " : "pad_buttons = ") + kNames[at];
    }
    return usual && !has_line(file_text, "padbuttons") ? file_text : with_line(file_text, "padbuttons", line);
}

void restore_default_pad_inputs(Config &config, std::vector<int> &changed) {
    changed.clear();
    const Config d = defaults();
    for (int a = 0; a < kChangeableCount; ++a) {
        if (config.pad_inputs[a] == d.pad_inputs[a]) continue;
        config.pad_inputs[a] = d.pad_inputs[a];
        changed.push_back(a);
    }
}

bool is_reserved(int input) {
    return input == SDL_SCANCODE_F1 || input == SDL_SCANCODE_F2 || input == SDL_SCANCODE_F5 || input == SDL_SCANCODE_F8 || input == SDL_SCANCODE_F9 || input == SDL_SCANCODE_F11;
}

Config defaults() {
    Config c;
    const auto set = [&](Action a, std::vector<int> inputs) { c.inputs[a] = std::move(inputs); };
    set(DpadUp, {SDL_SCANCODE_UP}), set(DpadDown, {SDL_SCANCODE_DOWN}), set(DpadLeft, {SDL_SCANCODE_LEFT}), set(DpadRight, {SDL_SCANCODE_RIGHT});
    set(LeftUp, {SDL_SCANCODE_W}), set(LeftDown, {SDL_SCANCODE_S}), set(LeftLeft, {SDL_SCANCODE_A}), set(LeftRight, {SDL_SCANCODE_D});
    set(RightUp, {SDL_SCANCODE_I}), set(RightDown, {SDL_SCANCODE_K}), set(RightLeft, {SDL_SCANCODE_J}), set(RightRight, {SDL_SCANCODE_L});
    set(Cross, {SDL_SCANCODE_SPACE, SDL_SCANCODE_RETURN, SDL_SCANCODE_KP_ENTER});
    set(Circle, {SDL_SCANCODE_E, kMouseMiddle});
    set(Square, {kMouseLeft});
    set(Triangle, {kMouseRight});
    set(L1, {SDL_SCANCODE_LSHIFT, kMouseX2});
    set(R1, {SDL_SCANCODE_F});
    set(L2, {SDL_SCANCODE_Q});
    set(R2, {SDL_SCANCODE_R});
    set(L3, {SDL_SCANCODE_X});
    set(R3, {SDL_SCANCODE_C});
    set(Start, {SDL_SCANCODE_ESCAPE});
    set(Select, {SDL_SCANCODE_TAB, SDL_SCANCODE_BACKSPACE});
    set(Roll, {SDL_SCANCODE_LCTRL, kMouseX1});
    set(Rage, {SDL_SCANCODE_V});
    set(Help, {});  // H used to be the key card; it was easy to hit by mistake, F1 opens the quick menu now
    set(Menu, {});
    const auto set_pad_btn = [&](Action a, SDL_GameControllerButton b) {
        c.pad_inputs[a] = PadBind{PadBindKind::Button, static_cast<int>(b)};
    };
    const auto set_pad_axis = [&](Action a, SDL_GameControllerAxis ax, PadBindKind kind) {
        c.pad_inputs[a] = PadBind{kind, static_cast<int>(ax)};
    };
    set_pad_btn(Cross, SDL_CONTROLLER_BUTTON_A);
    set_pad_btn(Circle, SDL_CONTROLLER_BUTTON_B);
    set_pad_btn(Square, SDL_CONTROLLER_BUTTON_X);
    set_pad_btn(Triangle, SDL_CONTROLLER_BUTTON_Y);
    set_pad_btn(L1, SDL_CONTROLLER_BUTTON_LEFTSHOULDER);
    set_pad_btn(R1, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER);
    set_pad_axis(L2, SDL_CONTROLLER_AXIS_TRIGGERLEFT, PadBindKind::AxisPos);
    set_pad_axis(R2, SDL_CONTROLLER_AXIS_TRIGGERRIGHT, PadBindKind::AxisPos);
    set_pad_btn(L3, SDL_CONTROLLER_BUTTON_LEFTSTICK);
    set_pad_btn(R3, SDL_CONTROLLER_BUTTON_RIGHTSTICK);
    set_pad_btn(Start, SDL_CONTROLLER_BUTTON_START);
    set_pad_btn(Select, SDL_CONTROLLER_BUTTON_BACK);
    set_pad_btn(DpadUp, SDL_CONTROLLER_BUTTON_DPAD_UP);
    set_pad_btn(DpadDown, SDL_CONTROLLER_BUTTON_DPAD_DOWN);
    set_pad_btn(DpadLeft, SDL_CONTROLLER_BUTTON_DPAD_LEFT);
    set_pad_btn(DpadRight, SDL_CONTROLLER_BUTTON_DPAD_RIGHT);
    return c;
}

std::string input_name(int input) {
    switch (input) {
    case kMouseLeft: return "Left Mouse";
    case kMouseRight: return "Right Mouse";
    case kMouseMiddle: return "Middle Mouse";
    case kMouseX1: return "Mouse X1";
    case kMouseX2: return "Mouse X2";
    case kWheelUp: return "Wheel Up";
    case kWheelDown: return "Wheel Down";
    case SDL_SCANCODE_RETURN: return "Enter";
    case SDL_SCANCODE_ESCAPE: return "Esc";
    case SDL_SCANCODE_KP_ENTER: return "Keypad Enter";
    default: break;
    }
    if (input > 0 && input < kScancodes) {
        const char *name = SDL_GetScancodeName(static_cast<SDL_Scancode>(input));
        if (name && *name) return name;
    }
    return "key " + std::to_string(input);
}

void parse(const std::string &text, Config &config, std::vector<std::string> &problems) {
    bool own_pad_line[ActionCount] = {};  // set by a pad_ line: an old pad_buttons line leaves it alone, wherever it stands
    std::map<std::string, int> actions;
    for (int a = 0; a < ActionCount; ++a) actions[kInfo[a].name] = a;
    // a few spellings people will try
    actions["jump"] = Cross, actions["x"] = Cross, actions["pause"] = Start, actions["keycard"] = Help;
    int number = 0;
    // 'picture_format' and its older form 'widescreen'. The menu keeps both in step, so when they disagree, somebody changed the older one later.
    int old_format = -1, new_format = -1;
    const auto choose_format = [&] {
        const bool agree = old_format < 0 || (new_format >= 0 && old_format == (new_format == display_settings::kStretched));
        config.picture_format = agree ? new_format : old_format;
    };
    std::size_t pos = 0;
    while (pos <= text.size()) {
        std::size_t end = text.find('\n', pos);
        if (end == std::string::npos) end = text.size();
        std::string line = trim(text.substr(pos, end - pos));
        pos = end + 1;
        ++number;
        const auto bad = [&](const std::string &why) { problems.push_back("line " + std::to_string(number) + " (" + line + "): " + why); };
        if (line.empty() || line[0] == '#' || line[0] == ';' || line[0] == '[') continue;
        const std::string whole = line;
        // a comment after the value: " # ..."
        if (const std::size_t hash = line.find(" #"); hash != std::string::npos) line = trim(line.substr(0, hash));
        const std::size_t eq = line.find('=');
        if (eq == std::string::npos) {
            bad("not 'name = keys', ignored");
            continue;
        }
        const std::string name = squash(line.substr(0, eq));
        std::string name_with_underscore;
        for (char c : trim(line.substr(0, eq))) name_with_underscore += c == ' ' || c == '-' ? '_' : static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        const std::string value = trim(line.substr(eq + 1));
        if (name == "mousestick") {
            const std::string v = squash(value);
            if (v == "off" || v == "no" || v == "none" || v == "0") config.mouse_stick = 0;
            else if (v == "left") config.mouse_stick = 1;
            else if (v == "right") config.mouse_stick = 2;
            else bad("mouse_stick is off, left or right, ignored");
            continue;
        }
        if (name == "mouseinvert") {
            const std::string v = squash(value);
            if (v == "off" || v == "no" || v == "none" || v == "0") config.mouse_invert = 0;
            else if (v == "x") config.mouse_invert = 1;
            else if (v == "y") config.mouse_invert = 2;
            else if (v == "both" || v == "xy") config.mouse_invert = 3;
            else bad("mouse_invert is off, x, y or both, ignored");
            continue;
        }
        if (name == "mousedeadzone") {
            char *tail = nullptr;
            const double v = std::strtod(value.c_str(), &tail);
            if (value.empty() || *tail || !(v >= 0 && v <= 90)) bad("mouse_deadzone is a number from 0 to 90 (percent), ignored");
            else config.mouse_deadzone = v / 100.0;
            continue;
        }
        if (name == "look") {
            const std::string v = squash(value);
            int found = -1;
            for (int i = 0; i < kLookCount; ++i)
                if (v == squash(look_word(i)) || v == std::to_string(i)) found = i;
            if (found < 0) bad("look is sharp edges, sharp, crisp, crisp edges, soft, soft edges or fsr1, ignored");
            else config.look = found;
            continue;
        }
        if (name == "scale") {
            const std::string v = squash(value);
            if (v.size() == 1 && v[0] >= '1' && v[0] <= '8') config.scale = v[0] - '0';
            else bad("scale is a number from 1 to 8, ignored");
            continue;
        }
        if (name == "renderer") {
            const std::string v = squash(value);
            if (v == "classic" || v == "pcsx2") config.renderer = v == "pcsx2";
            else bad("renderer is classic or pcsx2, ignored");
            continue;
        }
        if (name == "sharp2d") {
            const std::string v = squash(value);
            int found = -1;
            for (int i = 0; i < 3; ++i)
                if (v == squash(sharp_2d_word(i)) || v == std::to_string(i)) found = i;
            if (found < 0) bad("sharp_2d is soft, sharp or sharpest, ignored");
            else config.sharp_2d = found;
            continue;
        }
        if (name == "widescreen") {
            const std::string v = squash(value);
            if (v == "on" || v == "1" || v == "169") old_format = 1;
            else if (v == "off" || v == "0" || v == "43") old_format = 0;
            else bad("widescreen is on or off, ignored");
            choose_format();
            continue;
        }
        if (name == "pictureformat") {
            if (!display_settings::parse_format(trim(value), new_format)) bad("picture_format is 4:3, 16:9 or wide, ignored");
            choose_format();
            continue;
        }
        if (name == "deinterlace") {
            const std::string v = squash(value);
            if (v == "auto" || v == "weave" || v == "0") config.deinterlace = 0;
            else if (v == "off" || v == "none" || v == "1") config.deinterlace = 1;
            else if (v == "blend" || v == "smooth" || v == "2") config.deinterlace = 2;
            else bad("deinterlace is auto, off or blend, ignored");
            continue;
        }
        if (name == "bilinear") {
            const std::string v = squash(value);
            if (v == "auto" || v == "look") config.bilinear = -1;
            else if (v == "off" || v == "nearest" || v == "0") config.bilinear = 0;
            else if (v == "smooth" || v == "on" || v == "1") config.bilinear = 1;
            else if (v == "sharp" || v == "2") config.bilinear = 2;
            else bad("bilinear is auto, off, smooth or sharp, ignored");
            continue;
        }
        if (name == "fsrsharpening") {
            const std::string v = squash(value);
            const auto *found = std::find(std::begin(kFsrSharpening), std::end(kFsrSharpening), v);
            if (found == std::end(kFsrSharpening)) bad("fsr_sharpening is strong, medium, light or off, ignored");
            else config.fsr_sharpening = static_cast<int>(found - std::begin(kFsrSharpening));
            continue;
        }
        if (name == "volume") {
            char *tail = nullptr;
            const long v = std::strtol(value.c_str(), &tail, 10);
            const std::string rest = trim(tail);
            if (tail == value.c_str() || !(rest.empty() || rest == "%") || v < 0 || v > 100) bad("volume is a number from 0 to 100 (percent), ignored");
            else config.volume = static_cast<int>(v);
            continue;
        }
        if (name == "mixheadroomdb") {
            if (value == "0" || value == "3" || value == "6" || value == "9" || value == "12") config.headroom_db = std::atoi(value.c_str());
            else bad("mix_headroom_db is 0, 3, 6, 9 or 12, ignored");
            continue;
        }
        if (name == "mute" || name == "muteinbackground") {
            const std::string v = squash(value);
            bool &on = name == "mute" ? config.mute : config.mute_background;
            if (v == "on" || v == "yes" || v == "1") on = true;
            else if (v == "off" || v == "no" || v == "0") on = false;
            else bad((name == "mute" ? "mute" : "mute_in_background") + std::string(" is on or off, ignored"));
            continue;
        }
        if (name == "sounddevice") {
            config.sound_device = trim(whole.substr(whole.find('=') + 1));  // the whole line: a device's name may hold " #"
            if (squash(config.sound_device) == "default" || squash(config.sound_device) == "systemdefault") config.sound_device.clear();
            continue;
        }
        if (name == "soundwhenslow") {
            const std::string v = squash(value);
            if (v == "stretched" || v == "stretch") config.sound_as_it_comes = false;
            else if (v == "asitcomes") config.sound_as_it_comes = true;
            else bad("sound_when_slow is stretched or as_it_comes, ignored");
            continue;
        }
        if (name == "inputmode") {
            InputMode mode = InputMode::KeyboardMouse;
            if (parse_input_mode(value, mode)) config.input_mode = mode;
            else bad("input_mode is keyboard_mouse or controller, ignored");
            continue;
        }
        if (name == "controllerport1guid") {
            config.controller_port1_guid = value;
            continue;
        }
        if (name == "controllerport1name") {
            config.controller_port1_name = value;
            continue;
        }
        if (name == "padbuttons") {
            if (!read_old_pad_buttons(value, config, own_pad_line)) bad("pad_buttons needs Cross, Circle, Square, Triangle, L1, R1, L3 and R3, each exactly once, ignored");
            continue;
        }
        if (name.size() > 3 && name.compare(0, 3, "pad") == 0) {
            std::string sub_under = name_with_underscore.compare(0, 4, "pad_") == 0 ? name_with_underscore.substr(4) : name.substr(3);
            std::string sub_squash = name.substr(3);
            auto pit = actions.find(sub_under);
            if (pit == actions.end()) pit = actions.find(sub_squash);
            if (pit != actions.end()) {
                PadBind bind;
                if (const std::string why = pad_row_refusal(pit->second); !why.empty()) bad(why + " Ignored.");
                else if (parse_pad_bind(value, bind) && is_guide(bind)) bad("Guide opens the quick menu, ignored");
                else if (parse_pad_bind(value, bind)) config.pad_inputs[pit->second] = bind, own_pad_line[pit->second] = true;
                else bad("'" + value + "' is not a controller button or axis, ignored");
                continue;
            }
        }
        if (name == "pace") {
            if (ps2::pace::parse(value)) config.pace = value;
            else bad("pace is 30, 20, 15, 60 or off (30 copy, 60 copy for a game with one shown buffer), ignored");
            continue;
        }
        if (std::string problem; analog_feel::read(name, squash(value), config.analog, problem)) {
            if (!problem.empty()) bad(problem);
            continue;
        }
        if (std::string problem; display_settings::read(name, squash(value), config.display, problem)) {
            if (!problem.empty()) bad(problem);
            continue;
        }
        if (name == "mousespeed") {
            char *tail = nullptr;
            const double v = std::strtod(value.c_str(), &tail);
            if (value.empty() || *tail || !(v >= 0.1 && v <= 10.0)) bad("mouse_speed is a number from 0.1 to 10, ignored");
            else config.mouse_speed = v;
            continue;
        }
        auto it = actions.find(name_with_underscore);
        if (it == actions.end()) it = actions.find(name);
        if (it == actions.end()) {
            bad("unknown name '" + trim(line.substr(0, eq)) + "', ignored");
            continue;
        }
        std::vector<int> inputs;
        // 'help = H' and 'menu = M' were the keys of earlier versions (H showed the key card and was easy to hit by mistake): files
        // that still have them from the old default are not honoured; any other key written there is
        if (squash(value) == "h" && it->second == Help) continue;
        if (squash(value) == "m" && it->second == Menu) continue;
        const bool none = squash(value) == "none" || value.empty();
        std::size_t from = 0;
        while (!none && from <= value.size()) {
            std::size_t comma = value.find(',', from);
            if (comma == std::string::npos) comma = value.size();
            std::string token = trim(value.substr(from, comma - from));
            from = comma + 1;
            if (token.empty()) continue;  // the comma key itself is written "Comma"
            int input = 0;
            if (!lookup(token, input)) {
                bad("'" + token + "' is not a key or mouse button, that one is ignored");
            } else if (is_reserved(input)) {
                bad("'" + token + "' is one of the program's own keys (F1, F2, F5, F8, F9, F11), that one is ignored");
            } else if (std::find(inputs.begin(), inputs.end(), input) == inputs.end()) {
                inputs.push_back(input);
            }
        }
        if (inputs.empty() && !none) {
            problems.push_back("line " + std::to_string(number) + ": nothing usable for " + kInfo[it->second].name + ", the default stays");
            continue;
        }
        config.inputs[it->second] = inputs;
    }
}

namespace {

std::string list(const Config &c, int action) {
    std::string out;
    for (int input : c.inputs[action]) out += (out.empty() ? "" : ", ") + input_name(input);
    return out.empty() ? "none" : out;
}

}  // namespace

std::string default_file_text() {
    const Config c = defaults();
    std::string t =
        "# keys.ini: which key or mouse button works which button of the game's controller.\n"
        "#\n"
        "# Change a line, save the file, click back into the game window: the new keys are used at once.\n"
        "# Delete the file to get the original keys back (it is written again the next time the game starts).\n"
        "#\n"
        "# A line is   name = key, key, key   (several keys for one button are fine; 'none' means no key).\n"
        "# Keys are written the English way: Space, Enter, Esc, Tab, Left Shift, Left Ctrl, Backspace, Up, Down, A, B, 1, 2, ...\n"
        "# and mean the place on the keyboard, whatever is printed there: on a German keyboard 'Z' is the key labelled Y.\n"
        "# Mouse: Left Mouse, Right Mouse, Middle Mouse, Mouse X1 and Mouse X2 (the two side buttons), Wheel Up, Wheel Down.\n"
        "# F1, F2, F5, F8, F9 and F11 belong to the program (quick menu, picture look, quick save, quick load, problem report,\n"
        "# full screen). On some laptops they need the Fn key: Fn + F1 opens the quick menu.\n"
        "# A line that cannot be read is ignored and written to the log (logs folder); the rest still works.\n"
        "\n";
    for (int a = 0; a < ActionCount; ++a) {
        if (kInfo[a].comment[0]) t += std::string(a ? "\n" : "") + "# " + kInfo[a].comment + "\n";
        t += std::string(kInfo[a].name) + std::string(12 - std::min<std::size_t>(11, std::strlen(kInfo[a].name)), ' ') + "= " + list(c, a) + "\n";
    }
    t +=
        "\n# The mouse can also push a stick (off, left or right). Off: the mouse only clicks. On: the pointer is locked in the window\n"
        "# and moving the mouse pushes that stick; mouse_speed is how far (1 is a good start). mouse_invert turns a direction\n"
        "# round: off, x (left and right), y (up and down) or both. mouse_deadzone (0 to 90 percent) pushes the stick that far\n"
        "# as soon as the mouse moves, for games that ignore a stick pushed only a little.\n"
        "mouse_stick = off\n"
        "mouse_speed = 1\n"
        "mouse_invert = off\n"
        "mouse_deadzone = 0\n"
        "\n# How the picture is enlarged to the window (F2 in the game goes through these and writes the choice here):\n"
        "#   sharp_edges   sharp, and the jagged stairs along edges are smoothed (the default)\n"
        "#   sharp         a cubic enlargement plus light sharpening: text and the health bar keep their edges\n"
        "#   crisp         hard pixels, only their borders blend\n"
        "#   crisp_edges   crisp, and the jagged stairs along edges are smoothed\n"
        "#   soft          a smooth blend, like an old TV\n"
        "#   soft_edges    soft, and the jagged stairs along edges are smoothed\n"
        "#   fsr1          AMD's FSR 1: clearer edges in a large window, more work for the graphics chip. How much it sharpens:\n"
        "#                 fsr_sharpening = strong, medium, light or off\n"
        "look = " + std::string(look_word(kDefaultLook)) + "\n"
        "\n# Two more switches for the classic renderer's picture; the quick menu (F1) writes them here. deinterlace: auto (the two\n"
        "# halves of an interlaced picture are blended), off, or blend (also blends neighbouring lines, against combs in films).\n"
        "# bilinear, for the crisp and soft looks only: auto (as the look says), off (hard pixels), smooth or sharp.\n"
        "# deinterlace = auto\n"
        "# bilinear = auto\n"
        "\n# The inner resolution: 1, 2, 3 or 4 times the console's (sharper, and more work for the graphics chip), up to 8 with the pcsx2\n"
        "# renderer. Used when the game starts; the quick menu (F1) writes it here. PS2_SCALE, when it is set, wins over this line.\n"
        "# scale = 1\n"
        "\n# Who draws the picture: classic (our own, the default) or pcsx2 (PCSX2's, in programs built with it). Used when the game starts;\n"
        "# the quick menu (F1) changes it while the game runs and writes it here. PS2_GS, when it is set, wins over this line.\n"
        "# renderer = classic\n"
        "\n# Less input lag: on lets no picture wait to be drawn, so a press shows sooner; it can cost speed on slow computers. The quick\n"
        "# menu (F1) writes it here. PS2_PICTURE_QUEUE (0, 1 or 2 waiting pictures), when it is set, wins.\n"
        "# less_lag = on\n"
        "\n# VSync: on lets every picture wait for the screen's refresh, off shows it at once: less delay after a press, but the picture\n"
        "# may tear. strict is for a system that tears with on too: every picture waits its turn, with a bit more delay.\n"
        "# Without this line the program chooses. The quick menu (F1) writes it here. PS2_PRESENT_MODE, when it is set, wins.\n"
        "# vsync = off\n"
        "\n# The size of the window when the game does not fill the screen. The quick menu (F1) writes it here. PS2_WINDOW_SIZE, when it is\n"
        "# set, wins over this line.\n"
        "# window_size = 1280x960\n"
        "\n# One hint about a smaller resolution may come over the picture: when the graphics card is too slow, or the picture has more lines than\n"
        "# the window. It comes once and then writes off here. Without the line, or with on, it may come again.\n"
        "# resolution_hint = off\n"
        "\n# Full screen: on or off. F11 and the quick menu (F1) write it here. Without this line the game starts in a window, unless it is started\n"
        "# with --fullscreen.\n"
        "# fullscreen = on\n"
        "\n# The pictures a second in the corner of the picture: on or off. The quick menu (F1) writes it here.\n"
        "# show_speed = on\n"
        "\n# Pictures a second: 50 as on the disc, or 60, in a European game that can do both. The quick menu (F1) writes it here; it\n"
        "# counts from the next start on. PS2_HZ, when it is set, wins over this line.\n"
        "# hz = 50\n"
        "\n# Skip the films before the title, in a game that can: on or off. The quick menu (F1) writes it here; it counts from the next\n"
        "# start on. PS2_SKIP_INTRO (1 or 0), when it is set, wins over this line.\n"
        "# skip_intro = on\n"
        "\n# How a controller feels. The quick menu (F1, Sticks and triggers) writes these lines here. In all games a trigger begins to\n"
        "# press at trigger_start (0 to 50 percent of its way) and is fully pressed at trigger_end (60 to 100). In games whose own dead\n"
        "# zone is known: stick_dead_zone is the part of the left stick's way that does nothing when you steer, 0 to 30 percent, or\n"
        "# original (the default); stick_response goes from 0 (the game's own curve) to 100 (in proportion to the stick).\n"
        "# trigger_start = 0\n"
        "# trigger_end = 100\n"
        "# stick_dead_zone = original\n"
        "# stick_response = 0\n"
        "\n# Text, icons and menus drawn at the console's own size, when the inner resolution is above 1: soft (plain bilinear, as\n"
        "# before), sharp (the default: each texel keeps its colour, its edges stay smooth) or sharpest. Used when the game starts;\n"
        "# the quick menu (F1) writes it here. PS2_SHARP_2D (0, 1, 2), when it is set, wins over this line.\n"
        "# sharp_2d = sharp\n"
        "\n# The picture pace, for a game that runs too fast because it moves on once per picture: 30 holds it to one new picture every\n"
        "# second TV refresh, as a real PS2 shows it (20: every third). 60 or off turns it off, also for a game the program paces by\n"
        "# itself. Used when the game starts. PS2_PACE, when it is set, wins over this line. When the log's last [pace] line says the game\n"
        "# copies its pictures into one buffer, write 'copy' after the number (pace = 30 copy).\n"
        "# 60 copy (or 60 flip, for a game that swaps two buffers) is for a menu that is slow because the game draws several pictures per\n"
        "# refresh and the TV shows only one: the game then waits for the next refresh. Speed and pictures a second stay the same.\n"
        "# pace = 30\n"
        "\n# The picture format. The quick menu (F1) switches it while the game runs and writes it here. PS2_PICTURE_FORMAT, when it is\n"
        "# set, wins over this line. Without both the game's own setting is used.\n"
        "#   4:3    the console's picture\n"
        "#   16:9   the whole picture at 16:9: stretched, or with more to see when the game has a widescreen patch\n"
        "#   wide   the game's camera shows more and nothing is stretched, in games that have this choice in the menu\n"
        "# picture_format = 16:9\n"
        "\n# The sound; the quick menu (F1, Sound) changes these while the game runs and writes them here. volume: 0 to 100 percent, 100 is\n"
        "# the game's own loudness. mute_in_background: silent while another window is in front. sound_device: default, or a device's\n"
        "# name as the menu wrote it. sound_when_slow: stretched (no gaps when the game runs slow) or as_it_comes (with gaps);\n"
        "# PS2_AUDIO_STRETCH, when it is set, wins over that line.\n"
        "# volume = 100\n"
        "# mix_headroom_db (0, 3, 6, 9 or 12) turns the mix down before loud moments are cut off; 0 is the game's own sound.\n"
        "# mix_headroom_db = 0\n"
        "# mute = off\n"
        "# mute_in_background = off\n"
        "# sound_device = default\n"
        "# sound_when_slow = stretched\n"
        "\n# The controller; the quick menu (F1, Change keys) writes these lines. input_mode: keyboard_mouse (the keyboard, the mouse and a\n"
        "# controller work together) or controller (only the controller plays, the keyboard still opens the menu). controller_port1_guid\n"
        "# and controller_port1_name: the controller chosen for player 1. pad_ and a button's name from above: which button of your\n"
        "# controller works it, for example a, b, x, y, back, start, leftshoulder, rightshoulder, leftstick, rightstick, dpup, dpdown,\n"
        "# dpleft, dpright, axis:lefttrigger+, axis:righttrigger+, or none.\n"
        "# input_mode = keyboard_mouse\n"
        "# pad_cross = a\n";
    return t;
}

std::vector<CardRow> card_rows(const Config &c) {
    const auto button = [&](int action) { return pad_bind_name(c.pad_inputs[action]); };
    std::vector<CardRow> rows = {
        {"Quick menu", c.inputs[Menu].empty() ? "F1" : "F1, " + list(c, Menu), button(Select) + " + " + button(Start) + ", Guide"},
        {"Quick save", "F5", "in the quick menu"},
        {"Quick load", "F8", "in the quick menu"},
        {"Something is wrong", "F9", "-"},
        {"Full screen", "F11", "in the quick menu"},
        {"Picture look", "F2", "in the quick menu"},
    };
    if (!c.inputs[Help].empty()) rows.push_back({"This page", list(c, Help), "in the quick menu"});
    for (int a = 0; a < kChangeableCount; ++a) {
        const bool stick = a >= LeftUp && a <= RightRight;
        rows.push_back({action_label(a), list(c, a), stick ? "the stick" : pad_row_refusal(a).empty() ? button(a) : "-"});
    }
    return rows;
}

const char *action_label(int action) {
    static const char *const labels[kChangeableCount] = {
        "D-pad Up", "D-pad Down", "D-pad Left", "D-pad Right", "Left stick Up", "Left stick Down", "Left stick Left", "Left stick Right",
        "Right stick Up", "Right stick Down", "Right stick Left", "Right stick Right", "Cross", "Circle", "Square", "Triangle",
        "L1", "R1", "L2", "R2", "L3", "R3", "Start", "Select", "Mirror to right stick", "L3 + R3"};
    return action >= 0 && action < kChangeableCount ? labels[action] : action_name(action);
}

std::string keys_text(const Config &config, int action) { return list(config, action); }

namespace {

// the way a key is written in keys.ini: its name when reading that name gives the key back, else "key <scancode number>"
std::string file_name(int input) {
    const std::string name = input_name(input);
    int back = 0;
    if (lookup(name, back) && back == input) return name;
    return "key " + std::to_string(input);
}

}  // namespace

std::string with_inputs(const std::string &file_text, int action, const std::vector<int> &inputs) {
    std::string keys;
    for (int input : inputs) keys += (keys.empty() ? "" : ", ") + file_name(input);
    if (keys.empty()) keys = "none";
    const std::string name = kInfo[action].name;
    return with_line(file_text, squash(name), name + std::string(12 - std::min<std::size_t>(11, name.size()), ' ') + "= " + keys);
}

bool assign_input(Config &config, int action, int input, std::vector<int> &changed, std::string &message) {
    changed.clear();
    if (action < 0 || action >= kChangeableCount) return false;
    if (is_reserved(input)) {
        message = input_name(input) + " belongs to the program. Press another key.";
        return false;
    }
    const std::vector<int> old = config.inputs[action];
    if (old.size() == 1 && old[0] == input) {
        message = std::string(action_label(action)) + " already has " + input_name(input) + ".";
        return true;
    }
    // what moves to the other button: the keys this line had (without the one it takes)
    std::vector<int> moved;
    int holders = 0;  // the other buttons with this key; the keys can only move to one of them
    for (int other = 0; other < ActionCount; ++other)
        if (other != action && std::find(config.inputs[other].begin(), config.inputs[other].end(), input) != config.inputs[other].end()) ++holders;
    for (int k : old) {
        bool elsewhere = k == input || holders > 1;  // a key that still works another button stays there alone
        for (int other = 0; other < ActionCount; ++other)
            if (other != action && std::find(config.inputs[other].begin(), config.inputs[other].end(), k) != config.inputs[other].end()) elsewhere = true;
        if (!elsewhere) moved.push_back(k);
    }
    config.inputs[action] = {input};
    changed.push_back(action);
    std::string swapped;
    for (int other = 0; other < ActionCount; ++other) {
        if (other == action) continue;
        std::vector<int> &keys = config.inputs[other];
        if (std::find(keys.begin(), keys.end(), input) == keys.end()) continue;
        keys.erase(std::remove(keys.begin(), keys.end(), input), keys.end());
        if (other < kChangeableCount)  // (help and menu only lose the key)
            for (int k : moved)
                if (std::find(keys.begin(), keys.end(), k) == keys.end()) keys.push_back(k);
        changed.push_back(other);
        std::string what;
        for (int k : moved)
            if (std::find(keys.begin(), keys.end(), k) != keys.end()) what += (what.empty() ? "" : ", ") + input_name(k);
        swapped += std::string(" ") + action_label(other) + (what.empty() ? " lost it." : " got " + what + ".");
    }
    message = std::string(action_label(action)) + " now has " + input_name(input) + "." + swapped;
    return true;
}

void restore_default_inputs(Config &config, std::vector<int> &changed) {
    changed.clear();
    const Config d = defaults();
    for (int a = 0; a < kChangeableCount; ++a) {
        if (config.inputs[a] == d.inputs[a]) continue;
        config.inputs[a] = d.inputs[a];
        changed.push_back(a);
    }
}

}  // namespace keymap
