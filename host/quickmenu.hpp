#pragma once

// The quick menu (F1, or Select then Start / Guide on a controller): a panel drawn over the game picture in the window, while the game
// waits. This file only knows the entries, the highlight and how the panel looks; host/window.cpp opens it, holds the game, feeds it the
// keys and does what an entry asks for. The panel is a picture made here on the CPU (a built-in 5 x 8 pixel font, our own), which the
// window lays over the game's picture: the WebGPU present pass (runtime/src/gs/gpu/overlay.hpp) or the SDL renderer. The game itself,
// its saved pictures and its save states never see it.

#include "analog_feel.hpp"
#include "display_settings.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace quickmenu {

enum class Command {
    none, resume, save, load, look, renderer, scale, tex_pack, sharp_2d, deinterlace, bilinear, overscan, picture_format, fullscreen, keys, quit,
    change_keys,        // the main menu's entry that opens the controls/keys page
    input_mode,         // controls page: cycle InputMode (Keyboard + Mouse | Controller)
    edit_keys,          // the page Show keys: keys.ini in the system's editor (Windows)
    ports_swap,
    controller_device,  // controls page: cycle active Port 1 controller
    key_edit,           // controls page: the highlighted cell waits for input (capturing() is true)
    key_defaults,       // controls page: confirmed restore defaults from modal popup
    sound,              // the main menu's entry that opens the Sound page (the menu switches page by itself)
    display_page,  // the main menu's entry that opens the page Display settings (display_settings.hpp)
    window_size, vsync, less_lag, show_speed,
    sixty,         // Display settings: 50 or 60 pictures a second at the next start
    skip_intro,    // Display settings: skip the intro films from the next start on (ps2/intro.hpp)
    feel_page,     // the main menu's entry that opens the page Sticks and triggers (analog_feel.hpp), and its rows
    stick_preset, stick_dead, stick_response, trigger_start, trigger_end, feel_defaults,
    wheel, wheel_line, wheel_all,  // the main menu's entry that opens the page "Steering wheel", one of its lines, all of them (wheel.hpp)
    volume, mute, mute_background, sound_device, sound_slow, headroom  // the Sound page's rows
};

inline constexpr bool kHeadroomOnSoundPage = true;  // false in a game whose menu has it on another page

enum class CaptureColumn : std::uint8_t { None = 0, KeyboardMouse = 1, Controller = 2 };

struct CaptureState {
    CaptureColumn column = CaptureColumn::None;
    int row = -1;                  // Action index (0..kChangeableCount-1)
    std::uint32_t deadline_ms = 0; // now_ms + 3000
    int last_shown_sec = 0;        // 3, 2, 1 (triggers redraw only on tick change)
};

// What the entries show; the window fills it in before each drawing.
struct Values {
    std::string look;       // "Sharp + smooth edges"
    std::string renderer;   // "classic", "new (PCSX2)": who draws
    int scale_now = 1;      // the inner resolution the game runs at
    int scale_next = 1;     // the one written in keys.ini for the next start
    bool scale_locked = false;  // PS2_SCALE is set: keys.ini does not count
    int sharp_now = 1, sharp_next = 1;  // the 2D art filter (0 soft, 1 sharp, 2 sharpest): this run's, and keys.ini's for the next start
    bool sharp_locked = false;  // PS2_SHARP_2D is set
    bool tex_pack_loaded = false;  // the renderer that draws found replacements in the chosen texture pack (else the row says so and cannot switch)
    bool tex_pack_on = true;       // its replacements are drawn
    int overscan = 0;           // overscan crop preset (0 off, 1 3%, 2 5%, 3 7%, 4 10%)
    int deinterlace = 0;        // 0 auto, 1 off, 2 blend (classic renderer only; hidden with PCSX2's)
    int bilinear = -1;          // -1 auto (as the look says), 0 off (nearest), 1 smooth, 2 sharp (classic renderer only; hidden with PCSX2's)
    int fsr_sharpening = -1;    // the look is FSR 1: 0 strong, 1 medium, 2 light, 3 off, and its row stands where the filter's does; -1 another look
    int format = 0;             // the picture format (display_settings::Format)
    bool format_built = false, format_locked = false, format_real = false;  // 16:9 is built into the game (its patch); set from outside; the game itself draws 16:9 then
    bool fullscreen = false;
    // the controls/keys page: input mode, controller selector, 2-column binding rows, and status note
    int input_mode = 0;            // 0 KeyboardMouse, 1 Controller
    std::string input_mode_name;   // "Keyboard + Mouse", "Controller"
    std::string controller_label;  // "Xbox 360 Controller (1/2)" or "None detected"
    struct KeyRow {
        std::string label, keys, pad;
    };
    std::vector<KeyRow> key_rows;
    std::string key_note;
    // the page "Steering wheel": its lines, a message, and what is asked for now
    struct WheelRow {
        std::string label, text;
    };
    std::vector<WheelRow> wheel_rows;
    std::string wheel_note, wheel_prompt;
    analog_feel::Settings feel;  // the page "Sticks and triggers"
    // the Sound page
    int volume = 100;              // percent
    int headroom_db = 0;           // 0, 3, 6, 9 or 12
    bool mute = false, mute_background = false;
    std::string sound_device;      // what plays now: "System default", "Speakers (USB Audio)"
    bool device_locked = false;    // SDL_AUDIO_DEVICE_NAME is set
    bool sound_as_it_comes = false;
    bool slow_locked = false;      // PS2_AUDIO_STRETCH is set
    std::string sound_note;        // a message about the device ("... is not there: ..."), shown instead of the row's help
    display_settings::Shown display;  // VSync, speed display, window size
};

// The panel: straight (not premultiplied) RGBA, one std::uint32_t per pixel with red in the low byte, placed at x, y in window pixels.
struct Picture {
    std::vector<std::uint32_t> rgba;
    int width = 0, height = 0, x = 0, y = 0;
};

struct MainSize {
    int letters, row, height;  // window pixels: one pixel of the font, a row, the panel
};

class Menu {
public:
    bool is_open() const { return open_; }
    void open();
    void close() { open_ = false; }
    void move(int delta);                      // up (-1) and down (+1), round at the ends
    Command choose();                          // Enter, Cross, a click: what the highlighted entry does (Quit asks once: the first time it only arms itself)
    Command side(int delta = 1);               // left (-1) and right (+1): entries that cycle values or switch binding columns, else none
    bool quit_armed() const { return quit_armed_; }
    bool select_at(int x, int y);
    bool on_display_page() const { return display_page_ && !feel_page_; }
    static std::vector<Command> game_rows();  // the game's own rows of that page, for the tests
    bool on_feel_page() const { return display_page_ && feel_page_; }
    void set_rate_line(bool on) { rate_line_ = on; }  // the game can run at 50 and at 60 pictures a second (--rates)
    void set_intro_line(bool on) { intro_line_ = on; }  // the game knows how to skip its intro films (ps2/intro_game.hpp)
    void set_stick_line(bool on) { stick_line_ = on; }  // the game's own dead zone and curve are known (analog_feel.hpp)
    // --- the controls/keys page (Change keys): input mode, controller selector, 2-column table, 3s capture, defaults popup ---
    bool on_keys_page() const { return page_ == Page::keys; }
    // the renderer that draws does not know the picture look, the 2D filter and the overscan crop (PCSX2's): they are dim and passed over.
    // Deinterlace and Bilinear are Classic-renderer-only and are hidden completely when PCSX2's renderer is active.
    void set_picture_entries(bool usable);
    void set_bilinear_entry(bool usable);  // the look uses the filter (soft and crisp; the sharp looks enlarge in another way) or is FSR 1, whose sharpening stands there; else the entry is dim
    void set_renderer_entry(bool usable) { renderer_entry_ = usable; }  // the program has two renderers; else the entry is dim
    void set_tex_pack_row(bool shown);  // a texture pack was chosen for this game (PS2_TEX_PACK); else the menu has no such row
    void set_tex_pack_usable(bool usable) { tex_pack_usable_ = usable; }  // left/right on the texture pack row switch it only when a pack is in use
    std::string row_text(Command c, const Values &v) const;              // the main page's line for `c` as it is drawn; "" when hidden
    void set_key_rows(int count) { key_rows_ = count; }
    void set_input_mode(int mode);             // 0 KeyboardMouse, 1 Controller
    bool capturing() const { return capture_.column != CaptureColumn::None; }
    const CaptureState &capture_state() const { return capture_; }
    CaptureColumn active_column() const { return active_col_; }
    int key_row() const;                       // action index (0..key_rows_-1) when on a binding row, else -1
    void start_capture(CaptureColumn col, int action_row, std::uint32_t now_ms);
    void stop_capture();
    bool tick_capture(std::uint32_t now_ms, bool &timed_out);
    bool is_in_capture_cell(int x, int y) const;
    bool defaults_popup_open() const { return defaults_popup_; }
    void defaults_popup_cancel();
    int defaults_popup_hit(int x, int y) const;  // 0 = Yes, 1 = Cancel, -1 = outside
    bool back();                               // from the keys or the Sound page to the main page (or closes defaults popup); false when already on main
    // --- the page "Steering wheel": a line for each action, "Ask for all", "Back". The window knows how many lines there are and moves the highlight while it asks ---
    void set_wheel_row(bool shown) { wheel_row_ = shown; }  // the main page has its entry only in a program that is played with a wheel
    bool on_wheel_page() const { return page_ == Page::wheel; }
    void show_wheel(int rows, int line);
    void highlight_wheel(int line);
    int wheel_line() const { return selected_; }
    // --- the page "Show keys": what every button is. Nothing is changed on it, so Enter and Cross go back from every line, like Esc and Circle ---
    bool on_card_page() const { return page_ == Page::card; }
    void show_card(int rows, bool can_edit);  // can_edit: with the entry "Edit keys.ini"
    // --- the Sound page: the same panel, one line per setting ---
    bool on_sound_page() const { return page_ == Page::sound; }
    // The mouse on the volume's bar, as the last drawing put it: the percent under the pointer, -1 when it is not on the bar. While the
    // button is held (`dragging`) only the x counts and the ends stop it.
    int volume_at(int x, int y, bool dragging) const;
    void draw(int window_width, int window_height, const Values &values, Picture &out);
    // the main page's size with so many rows (the test asks for more than there are today)
    static MainSize main_size(int window_width, int window_height, int rows);
    // A small panel with one line of text at the top of the window (for a few seconds after the menu is closed: "Saved", "Loaded"), or a few
    // lines ('\n' between them), each in the middle
    static void draw_note(int window_width, int window_height, const std::string &text, Picture &out);
    // The same panel, small, in the top right corner: the pictures a second
    static void draw_speed(int window_width, int window_height, const std::string &text, Picture &out);

private:
    bool open_ = false;
    int selected_ = 0;
    bool picture_entries_ = true, renderer_entry_ = false, bilinear_entry_ = true;
    bool tex_pack_row_ = false, tex_pack_usable_ = false;
    bool usable(int entry) const;
    bool visible(int entry) const;
    bool quit_armed_ = false;  // Quit was chosen once; the next Enter ends the game, anything else takes it back
    enum class Page { card, main, keys, sound, wheel } page_ = Page::main;
    int main_selected_ = 0;    // the main page's highlight while another page is shown
    bool stick_line_ = false;
    bool display_page_ = false;  // the page "Display settings" is shown instead of the main page, or "Sticks and triggers"
    bool rate_line_ = false, intro_line_ = false;
    int shared_row(int i) const;  // the place in kDisplayRows of the page's i-th line
    bool feel_page_ = false;     // ... then this is set as well
    int display_row_ = 0;
    int shared_rows() const;     // of the page Display settings: how many of its rows every game has
    int list_rows() const;       // the rows of the page Display settings or Sticks and triggers, without Back
    Command list_row(int i) const;
    void draw_display(int window_width, int window_height, const Values &values, Picture &out);
    int input_mode_ = 0;       // 0 KeyboardMouse, 1 Controller
    int key_rows_ = 0, top_ = 0;  // controls page: number of binding actions, first action row shown
    int table_shown_ = 10;     // binding rows that fit in the window
    int keys_shown_ = 0;       // binding rows the last drawing showed
    CaptureColumn active_col_ = CaptureColumn::KeyboardMouse;
    CaptureState capture_;
    bool defaults_popup_ = false;
    int defaults_popup_choice_ = 1;  // 0 = Yes, 1 = Cancel
    int header_rows() const { return input_mode_ == 1 ? 2 : 1; }
    int table_rows() const { return key_rows_; }
    int footer_rows() const { return 3; }  // Controllers, Restore Defaults, Back
    void fit();                // scrolls the binding table so that the highlighted action row is shown
    int count() const;         // lines that can be highlighted on the current page
    void draw_keys(int window_width, int window_height, const Values &values, Picture &out);
    void draw_sound(int window_width, int window_height, const Values &values, Picture &out);
    void draw_wheel(int window_width, int window_height, const Values &values, Picture &out);
    void draw_card(int window_width, int window_height, const Values &values, Picture &out);
    bool card_edit_ = false;
    int card_rows_ = 0, card_top_ = 0, card_shown_ = 0;  // lines, the first one shown, how many are shown
    bool wheel_row_ = false;
    int wheel_rows_ = 0, wheel_top_ = 0, wheel_shown_ = 0;  // lines, the first one shown, how many are shown
    int header_y_ = 0, rows_y_ = 0, footer_y_ = 0;
    int km_col_x_ = 0, km_col_w_ = 0, pad_col_x_ = 0, pad_col_w_ = 0;
    int cap_x_ = 0, cap_y_ = 0, cap_w_ = 0, cap_h_ = 0;
    int popup_yes_x_ = 0, popup_yes_y_ = 0, popup_yes_w_ = 0, popup_yes_h_ = 0;
    int popup_cancel_x_ = 0, popup_cancel_y_ = 0, popup_cancel_w_ = 0, popup_cancel_h_ = 0;
    int bar_x_ = 0, bar_y_ = 0, bar_w_ = 0, bar_h_ = 0;  // the volume's bar, in window pixels
    // where the last drawing put the entries, for the mouse
    int entry_x_ = 0, entry_y_ = 0, entry_w_ = 0, entry_h_ = 0;
};

}  // namespace quickmenu
