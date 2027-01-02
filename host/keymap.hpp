#pragma once

// The keyboard and mouse layout of a window run (docs/keys.md): which key or mouse button works which button of the console's
// controller, the key file the player can edit (keys.ini), and the key card (the quick menu's Keys entry) made from what is in force.

#include <cstdint>
#include <string>
#include <vector>

#include "analog_feel.hpp"
#include "display_settings.hpp"

namespace keymap {

// What a key can do. The first 16 are the pad's buttons in the order of the controller layout in window.cpp.
enum Action {
    DpadUp, DpadDown, DpadLeft, DpadRight,
    LeftUp, LeftDown, LeftLeft, LeftRight,      // left stick, pushed all the way
    RightUp, RightDown, RightLeft, RightRight,  // right stick, pushed all the way
    Cross, Circle, Square, Triangle,
    L1, R1, L2, R2, L3, R3,
    Start, Select,
    Roll,  // while held, the direction keys of the left stick push the right stick as well (God of War's evade roll)
    Rage,  // L3 and R3 pressed together, which one key can do and two keys can hardly
    Help,  // a key for the key card (none by default; the quick menu's Keys entry shows it)
    Menu,  // another key for the quick menu (none by default; F1 always opens it), host/quickmenu.cpp
    ActionCount
};

// An input is a number: a keyboard scancode (SDL's, below 512: the key by its place on the keyboard), or one of these.
constexpr int kMouseLeft = 1000, kMouseMiddle = 1001, kMouseRight = 1002, kMouseX1 = 1003, kMouseX2 = 1004;
constexpr int kWheelUp = 1010, kWheelDown = 1011;

enum class InputMode : int {
    KeyboardMouse = 0,  // the keyboard, the mouse and a controller together drive port 1
    Controller    = 1,  // only the controller does; the keyboard and the mouse stay out of the game
};

enum class PadBindKind : std::uint8_t {
    None    = 0,
    Button  = 1,
    AxisPos = 2,
    AxisNeg = 3,
};

struct PadBind {
    PadBindKind kind = PadBindKind::None;
    int code = -1;  // SDL_GameControllerButton or SDL_GameControllerAxis
    bool operator==(const PadBind &) const = default;
};

struct Config {
    std::vector<int> inputs[ActionCount];
    InputMode input_mode = InputMode::KeyboardMouse;
    std::string controller_port1_guid;
    std::string controller_port1_name;
    PadBind pad_inputs[ActionCount];
    int mouse_stick = 0;       // 0 the mouse moves no stick, 1 it pushes the left stick, 2 the right stick
    double mouse_speed = 1.0;  // 0.1 to 10
    int mouse_invert = 0;      // 0 none, 1 left-right, 2 up-down, 3 both
    double mouse_deadzone = 0; // 0 to 0.9: how far the stick jumps out as soon as the mouse moves
    int look = -1;             // the picture look (F2) written in keys.ini, -1 when the file has no 'look' line
    int scale = 0;             // the inner resolution (1 to 8 times the console's; the painter stops at 4) used at the next start, 0 when the file has no 'scale' line
    int renderer = -1;         // who draws at the next start: 0 classic (the painter), 1 pcsx2 (PCSX2's renderer), -1 when the file has no 'renderer' line
    int sharp_2d = -1;         // how upscaled 2D art is filtered (0 soft, 1 sharp, 2 sharpest) at the next start, -1 when the file has no line
    std::string pace;          // the picture pace ('30', '60', 'off', ...; ps2/pace.hpp) used at the next start, "" when the file has no 'pace' line
    int picture_format = -1;   // the quick menu's picture format (display_settings::Format), -1 when the file has no line for it
    int deinterlace = 0;       // 0 auto (an interlaced picture's two fields blended), 1 off (the field alone), 2 blend (three lines of each picture)
    int fsr_sharpening = 0;    // the look FSR 1: 0 strong (AMD's usual), 1 medium, 2 light, 3 off
    int bilinear = -1;         // the soft and crisp looks' filter: -1 auto (as the look says), 0 off (nearest), 1 smooth, 2 sharp
    display_settings::Values display;  // VSync, speed display, window size
    analog_feel::Lines analog;         // how the left stick and the triggers of a controller feel
    // the quick menu's Sound page (host/sound_out.hpp)
    int volume = 100;               // percent; 100 is the game's own loudness
    int headroom_db = 0;            // 0, 3, 6, 9 or 12: how far the mix is turned down before it is cut to 16 bits (ps2/mix_headroom.hpp)
    bool mute = false;
    bool mute_background = false;   // silent while the window is not in front
    std::string sound_device;       // the output device's name, "" for the system's default
    bool sound_as_it_comes = false; // a game that runs slow: false its sound is stretched, true it plays as it comes, with gaps
};

// The picture looks the F2 key goes through. The number is also the video option bits (ps2/video.hpp): bit 0 smooth edges, bit 1 soft, bit 2 sharp (look 4: cubic enlargement + light sharpening; look 5 = sharp + smooth edges).
constexpr int kLookCount = 7;
constexpr int kFsrLook = 6;  // AMD's FSR 1 (fsr1.wgsl)
constexpr int kDefaultLook = 5;
const char *look_name(int look);           // "Soft + smooth edges", for the title and the key card
const char *look_word(int look);           // the word written in keys.ini
// keys.ini text with its 'look' line set to `look` (other lines untouched; the line is added at the end when missing)
std::string with_look(const std::string &file_text, int look);
// the same for the 'scale' line (the quick menu's resolution, used when the game starts the next time)
std::string with_scale(const std::string &file_text, int scale);
// the same for the 'renderer' line (the quick menu's renderer)
// How a keys.ini starts that the Windows app or the start window wrote before the game's first start: it holds nothing but the player's first
// choices (app/app.ps1 and scripts/StartWindow.cs have the same words). full_file makes the whole file with these choices out of it.
inline constexpr const char *kAppMark = "# written by the app before the first start";
std::string full_file(const std::string &first);
std::string with_renderer(const std::string &file_text, int renderer);
const char *renderer_word(int renderer);  // "classic", "pcsx2"
// the same for the 'sharp_2d' line (the quick menu's 2D art filter, used when the game starts the next time)
std::string with_sharp_2d(const std::string &file_text, int sharp);
const char *sharp_2d_word(int sharp);  // "soft", "sharp", "sharpest"
// the same for the 'picture_format' line (4:3 / 16:9 / wide; the quick menu writes it the moment it switches). An older 'widescreen' line follows.
std::string with_picture_format(const std::string &file_text, int format);
// the same for the 'deinterlace' line (auto / off / blend)
const char *deinterlace_word(int mode);
std::string with_deinterlace(const std::string &file_text, int mode);
// the same for the 'bilinear' line (auto / off / smooth / sharp; -1 to 2)
const char *bilinear_word(int mode);
std::string with_bilinear(const std::string &file_text, int mode);
// the same for the 'fsr_sharpening' line (strong / medium / light / off; 0 to 3)
const char *fsr_sharpening_word(int strength);
std::string with_fsr_sharpening(const std::string &file_text, int strength);

// the same for the lines of the quick menu's Sound page
std::string with_volume(const std::string &file_text, int percent);
std::string with_headroom(const std::string &file_text, int db);
std::string with_mute(const std::string &file_text, bool on);
std::string with_mute_background(const std::string &file_text, bool on);
std::string with_sound_device(const std::string &file_text, const std::string &name);  // "" is written as "default"
std::string with_sound_when_slow(const std::string &file_text, bool as_it_comes);

// the same for any line: `name` as it stands in the file, `key` without blanks and underlines
std::string with_setting(const std::string &file_text, const std::string &key, const std::string &name, const std::string &value);
std::string with_analog(const std::string &file_text, const analog_feel::Settings &was, const analog_feel::Settings &now);  // the lines of what changed
const char *input_mode_word(InputMode mode);  // "keyboard_mouse", "controller"
const char *input_mode_name(InputMode mode);  // "Keyboard + Mouse", "Controller"
bool parse_input_mode(const std::string &text, InputMode &out);
std::string with_input_mode(const std::string &file_text, InputMode mode);
std::string with_controller_port1(const std::string &file_text, const std::string &guid, const std::string &name);

std::string pad_bind_word(PadBind bind);      // "a", "axis:lefttrigger+", "none" (for keys.ini)
std::string pad_bind_name(PadBind bind);      // "A", "LT", "None" (for UI)
bool parse_pad_bind(const std::string &text, PadBind &out);
std::string with_pad_input(const std::string &file_text, int action, PadBind bind);
std::string pad_row_refusal(int action);  // why this row takes no controller button (the stick directions, Roll); "" when it takes one
bool assign_pad_input(Config &config, int action, PadBind bind, std::vector<int> &changed, std::string &message);
void restore_default_pad_inputs(Config &config, std::vector<int> &changed);
// The line pad_buttons of earlier versions: what the eight buttons A, B, X, Y, left shoulder, right shoulder, left stick and right stick do, in this order,
// for example "Circle, Cross, Square, Triangle, L1, R1, L3, R3". Each of the eight names once, else false. It becomes the pad_ lines of today; `keep`:
// actions that a line of their own has set already.
bool read_old_pad_buttons(const std::string &value, Config &config, const bool (&keep)[ActionCount]);
// ... and the way back, for a player who returns to a released version: that line for the buttons as they are now, where the file has one or they are not the
// usual ones. A choice that the line cannot say (Cross on a trigger) leaves the text as it is.
std::string with_old_pad_buttons(const std::string &file_text, const Config &config);

const char *action_name(int action);  // the word used in keys.ini

// The quick menu's "Change keys" page (docs/keys.md): one line for every button of the controller and for roll and rage, in the order of
// keys.ini (the actions 0 to kChangeableCount - 1; help and menu are left to the file).
constexpr int kChangeableCount = Rage + 1;
const char *action_label(int action);                      // "Square", "Left stick Up", "Rage (L3 + R3)"
std::string keys_text(const Config &config, int action);   // "Left Mouse", "Space, Enter, Keypad Enter", "none"
// keys.ini text with the line of `action` set to the keys in `config` (other lines, comments included, untouched; the line is added at the end when missing)
std::string with_inputs(const std::string &file_text, int action, const std::vector<int> &inputs);
// Gives `input` (a key or mouse button) to `action`, which loses the keys it had. A button that already had `input` swaps: it gets the keys
// `action` had. Returns false and a reason in `message` when the input belongs to the program. Otherwise `message` says what happened and
// `changed` holds every action whose keys are different now (the one asked for first).
bool assign_input(Config &config, int action, int input, std::vector<int> &changed, std::string &message);
// The keys of the controller's buttons, roll and rage back to the defaults (the mouse and picture lines are not touched). `changed` as above.
void restore_default_inputs(Config &config, std::vector<int> &changed);
Config defaults();

// Reads the text of a key file on top of `config` (which starts as defaults()). Every problem becomes a line in `problems`; the
// line it is about is ignored, the rest still counts.
void parse(const std::string &text, Config &config, std::vector<std::string> &problems);

std::string input_name(int input);              // "Left Shift", "Left Mouse"
std::string default_file_text();                // keys.ini as written on the first start
struct CardRow {
    std::string label, keys, pad;
};
std::vector<CardRow> card_rows(const Config &config);  // the page "Show keys" of the quick menu
// the program's own keys cannot be given to the game: F1, F2, F5, F8, F9, F11
bool is_reserved(int input);

}  // namespace keymap
