// Unit tests for Phase 1 input_mode, controller_port1_*, and pad_* bindings in host/keymap.{hpp,cpp}.
#include "keymap.hpp"

#define SDL_MAIN_HANDLED
#include <SDL.h>

#include <cstdio>
#include <string>
#include <utility>
#include <vector>

namespace {

int failed = 0;

void check(bool ok, const char *what) {
    if (!ok) {
        ++failed;
        std::printf("FAIL: %s\n", what);
    }
}

std::size_t count_lines(const std::string &text, const std::string &start) {
    std::size_t n = 0, at = 0;
    while (at < text.size()) {
        std::size_t end = text.find('\n', at);
        if (end == std::string::npos) end = text.size();
        if (text.compare(at, start.size(), start) == 0) ++n;
        at = end + 1;
    }
    return n;
}

}  // namespace

int main() {
    // 1. Defaults check
    const keymap::Config def = keymap::defaults();
    check(def.input_mode == keymap::InputMode::KeyboardMouse, "default input_mode is KeyboardMouse");
    check(def.controller_port1_guid.empty(), "default controller_port1_guid is empty");
    check(def.controller_port1_name.empty(), "default controller_port1_name is empty");
    check(keymap::pad_bind_word(def.pad_inputs[keymap::Cross]) == "a", "default Cross is a");
    check(keymap::pad_bind_word(def.pad_inputs[keymap::Circle]) == "b", "default Circle is b");
    check(keymap::pad_bind_word(def.pad_inputs[keymap::Square]) == "x", "default Square is x");
    check(keymap::pad_bind_word(def.pad_inputs[keymap::Triangle]) == "y", "default Triangle is y");
    check(keymap::pad_bind_word(def.pad_inputs[keymap::L1]) == "leftshoulder", "default L1 is leftshoulder");
    check(keymap::pad_bind_word(def.pad_inputs[keymap::R1]) == "rightshoulder", "default R1 is rightshoulder");
    check(keymap::pad_bind_word(def.pad_inputs[keymap::L2]) == "axis:lefttrigger+", "default L2 is axis:lefttrigger+");
    check(keymap::pad_bind_word(def.pad_inputs[keymap::R2]) == "axis:righttrigger+", "default R2 is axis:righttrigger+");
    check(keymap::pad_bind_word(def.pad_inputs[keymap::L3]) == "leftstick", "default L3 is leftstick");
    check(keymap::pad_bind_word(def.pad_inputs[keymap::R3]) == "rightstick", "default R3 is rightstick");
    check(keymap::pad_bind_word(def.pad_inputs[keymap::Start]) == "start", "default Start is start");
    check(keymap::pad_bind_word(def.pad_inputs[keymap::Select]) == "back", "default Select is back");
    check(keymap::pad_bind_word(def.pad_inputs[keymap::DpadUp]) == "dpup", "default DpadUp is dpup");
    check(keymap::pad_bind_word(def.pad_inputs[keymap::DpadDown]) == "dpdown", "default DpadDown is dpdown");
    check(keymap::pad_bind_word(def.pad_inputs[keymap::DpadLeft]) == "dpleft", "default DpadLeft is dpleft");
    check(keymap::pad_bind_word(def.pad_inputs[keymap::DpadRight]) == "dpright", "default DpadRight is dpright");
    check(def.pad_inputs[keymap::Roll].kind == keymap::PadBindKind::None, "default Roll is None");

    // 2. Legacy keys.ini backward compatibility
    {
        keymap::Config cfg = keymap::defaults();
        std::vector<std::string> problems;
        keymap::parse(keymap::default_file_text(), cfg, problems);
        check(problems.empty(), "legacy default_file_text parses with zero problems");
        check(cfg.input_mode == keymap::InputMode::KeyboardMouse, "legacy file keeps KeyboardMouse");
        check(cfg.pad_inputs[keymap::Cross] == def.pad_inputs[keymap::Cross], "legacy file keeps default pad_inputs");
    }

    // 3. InputMode parse & helpers
    {
        keymap::InputMode m = keymap::InputMode::KeyboardMouse;
        check(keymap::parse_input_mode("keyboard_mouse", m) && m == keymap::InputMode::KeyboardMouse, "parse keyboard_mouse");
        check(keymap::parse_input_mode("controller", m) && m == keymap::InputMode::Controller, "parse controller");
        check(!keymap::parse_input_mode("km_passthrough", m) && m == keymap::InputMode::Controller, "there is no km_passthrough");
        check(!keymap::parse_input_mode("invalid_mode", m), "reject invalid input_mode");
        check(std::string(keymap::input_mode_name(keymap::InputMode::KeyboardMouse)) == "Keyboard + Mouse", "input_mode_name KeyboardMouse");
        check(std::string(keymap::input_mode_name(keymap::InputMode::Controller)) == "Controller", "input_mode_name Controller");
    }

    // 4. PadBind parse & formatting
    {
        keymap::PadBind b;
        check(keymap::parse_pad_bind("y", b) && b.kind == keymap::PadBindKind::Button && b.code == SDL_CONTROLLER_BUTTON_Y, "parse button y");
        check(keymap::pad_bind_name(b) == "Y", "pad_bind_name Y");
        check(keymap::parse_pad_bind("axis:lefttrigger+", b) && b.kind == keymap::PadBindKind::AxisPos && b.code == SDL_CONTROLLER_AXIS_TRIGGERLEFT, "parse axis:lefttrigger+");
        check(keymap::pad_bind_name(b) == "LT", "pad_bind_name LT");
        check(keymap::parse_pad_bind("axis:leftx-", b) && b.kind == keymap::PadBindKind::AxisNeg && b.code == SDL_CONTROLLER_AXIS_LEFTX, "parse axis:leftx-");
        check(keymap::pad_bind_word(b) == "axis:leftx-", "pad_bind_word axis:leftx-");
        check(keymap::parse_pad_bind("none", b) && b.kind == keymap::PadBindKind::None, "parse none");
        check(!keymap::parse_pad_bind("axis:notanaxis+", b), "reject invalid axis");
        check(!keymap::parse_pad_bind("notabutton", b), "reject invalid button");
    }

    // 5. Round-trip keys.ini serialization & unknown value handling
    {
        std::string text = keymap::default_file_text();
        text = keymap::with_input_mode(text, keymap::InputMode::KeyboardMouse);
        text = keymap::with_input_mode(text, keymap::InputMode::Controller);
        check(count_lines(text, "input_mode =") == 1 && count_lines(text, "# input_mode =") == 1, "with_input_mode does not duplicate line");

        text = keymap::with_controller_port1(text, "030000005e0400008e02000000007200", "Xbox 360 Controller");
        text = keymap::with_pad_input(text, keymap::Cross, keymap::PadBind{keymap::PadBindKind::Button, SDL_CONTROLLER_BUTTON_B});
        text = keymap::with_pad_input(text, keymap::L2, keymap::PadBind{keymap::PadBindKind::AxisPos, SDL_CONTROLLER_AXIS_TRIGGERRIGHT});
        text = keymap::with_pad_input(text, keymap::L2, keymap::PadBind{keymap::PadBindKind::Button, SDL_CONTROLLER_BUTTON_LEFTSHOULDER});
        check(count_lines(text, "pad_l2 =") == 1, "with_pad_input does not duplicate line");

        keymap::Config cfg = keymap::defaults();
        std::vector<std::string> problems;
        keymap::parse(text, cfg, problems);
        check(problems.empty(), "round-trip keys.ini parses with zero problems");
        check(cfg.input_mode == keymap::InputMode::Controller, "round-trip input_mode");
        check(cfg.controller_port1_guid == "030000005e0400008e02000000007200", "round-trip guid");
        check(cfg.controller_port1_name == "Xbox 360 Controller", "round-trip name");
        check(cfg.pad_inputs[keymap::Cross] == (keymap::PadBind{keymap::PadBindKind::Button, SDL_CONTROLLER_BUTTON_B}), "round-trip pad_cross");
        check(cfg.pad_inputs[keymap::L2] == (keymap::PadBind{keymap::PadBindKind::Button, SDL_CONTROLLER_BUTTON_LEFTSHOULDER}), "round-trip pad_l2");

        // Unknown values produce problems and preserve previous values
        std::vector<std::string> bad_problems;
        keymap::parse("input_mode = bogus\npad_cross = bogus_btn\n", cfg, bad_problems);
        check(bad_problems.size() == 2, "unknown input_mode and pad_cross report 2 problems");
        check(cfg.input_mode == keymap::InputMode::Controller, "unknown input_mode leaves previous value");
        check(cfg.pad_inputs[keymap::Cross] == (keymap::PadBind{keymap::PadBindKind::Button, SDL_CONTROLLER_BUTTON_B}), "unknown pad_cross leaves previous value");
    }

    // 6. assign_pad_input swap-on-conflict & restore_default_pad_inputs
    {
        keymap::Config cfg = keymap::defaults();
        std::vector<int> changed;
        std::string msg;
        const keymap::PadBind btn_b{keymap::PadBindKind::Button, SDL_CONTROLLER_BUTTON_B};
        const keymap::PadBind btn_a{keymap::PadBindKind::Button, SDL_CONTROLLER_BUTTON_A};
        check(keymap::assign_pad_input(cfg, keymap::Cross, btn_b, changed, msg), "assign_pad_input succeeds");
        check(cfg.pad_inputs[keymap::Cross] == btn_b, "Cross now has B");
        check(cfg.pad_inputs[keymap::Circle] == btn_a, "Circle swapped to A");
        check(changed.size() == 2 && changed[0] == keymap::Cross && changed[1] == keymap::Circle, "changed lists Cross then Circle");

        keymap::restore_default_pad_inputs(cfg, changed);
        check(cfg.pad_inputs[keymap::Cross] == btn_a, "restore_default_pad_inputs restores Cross");
        check(cfg.pad_inputs[keymap::Circle] == btn_b, "restore_default_pad_inputs restores Circle");
        check(changed.size() == 2, "restore_default_pad_inputs reports 2 changed actions");
    }

    // 7. what takes no controller button: the stick directions and Roll (rows), Guide (it opens the menu)
    {
        keymap::Config cfg = keymap::defaults();
        std::vector<int> changed;
        std::string msg;
        const keymap::PadBind btn_a{keymap::PadBindKind::Button, SDL_CONTROLLER_BUTTON_A};
        const keymap::PadBind guide{keymap::PadBindKind::Button, SDL_CONTROLLER_BUTTON_GUIDE};
        for (int a = 0; a < keymap::kChangeableCount; ++a) {
            const bool stick = (a >= keymap::LeftUp && a <= keymap::RightRight) || a == keymap::Roll;
            check(keymap::pad_row_refusal(a).empty() != stick, "the stick rows and Roll refuse, the others do not");
            check(!keymap::assign_pad_input(cfg, a, guide, changed, msg) && changed.empty() && !msg.empty(), "Guide is refused");
            if (stick) check(!keymap::assign_pad_input(cfg, a, btn_a, changed, msg) && changed.empty(), "a stick row takes no button");
            check(cfg.pad_inputs[a] == def.pad_inputs[a], "a refusal changes nothing");
        }
        std::vector<std::string> problems;
        keymap::parse("pad_cross = guide\npad_l_up = a\npad_roll = b\n", cfg, problems);
        check(problems.size() == 3 && cfg.pad_inputs[keymap::Cross] == btn_a, "the file cannot do it either");
    }

    // 8. a controller's name cannot start a line of its own
    {
        const std::string text = keymap::with_controller_port1("cross = Space\n", "0300", "Pad\r\ncross = F\n");
        keymap::Config cfg = keymap::defaults();
        std::vector<std::string> problems;
        keymap::parse(text, cfg, problems);
        check(count_lines(text, "cross") == 1 && problems.empty() && cfg.inputs[keymap::Cross] == std::vector<int>{SDL_SCANCODE_SPACE}, "line breaks in the name are gone");
        check(cfg.controller_port1_name == "Pad  cross = F", "the rest of the name stays");
    }

    // 9. pad_buttons, one line for eight buttons, from earlier versions
    {
        const auto button = [](int b) { return keymap::PadBind{keymap::PadBindKind::Button, b}; };
        const auto read = [&](const std::string &text, std::size_t expected) {
            keymap::Config c = keymap::defaults();
            std::vector<std::string> problems;
            keymap::parse(text, c, problems);
            check(problems.size() == expected, text.c_str());
            return c;
        };
        keymap::Config c = read("pad_buttons = Circle, Cross, Square, Triangle, L1, R1, L3, R3\n", 0);
        check(c.pad_inputs[keymap::Cross] == button(SDL_CONTROLLER_BUTTON_B) && c.pad_inputs[keymap::Circle] == button(SDL_CONTROLLER_BUTTON_A) &&
                  c.pad_inputs[keymap::Square] == def.pad_inputs[keymap::Square] && c.pad_inputs[keymap::L2] == def.pad_inputs[keymap::L2] && c.pad_inputs[keymap::Start] == def.pad_inputs[keymap::Start],
              "A and B swapped, the rest as it was");
        c = read("pad_buttons = r3,l3 ,R1, l1,TRIANGLE,square,circle,cross\n", 0);
        check(c.pad_inputs[keymap::R3] == button(SDL_CONTROLLER_BUTTON_A) && c.pad_inputs[keymap::L1] == button(SDL_CONTROLLER_BUTTON_Y) &&
                  c.pad_inputs[keymap::Triangle] == button(SDL_CONTROLLER_BUTTON_LEFTSHOULDER) && c.pad_inputs[keymap::Cross] == button(SDL_CONTROLLER_BUTTON_RIGHTSTICK),
              "all eight the other way round, any spelling");
        for (const char *broken : {"", "Cross", "Cross, Cross, Square, Triangle, L1, R1, L3, R3", "Cross, Circle, Square, Triangle, L1, R1, L3", "Cross, Circle, Square, Triangle, L1, R1, L3, R3,",
                                   "Cross, Circle, Square, Triangle, L1, R1, L3, R3, L2", "Cross, Circle, Square, Triangle, L1, R1, L3, Select"}) {
            c = read(std::string("pad_buttons = ") + broken + "\n", 1);
            for (int a = 0; a < keymap::ActionCount; ++a) check(c.pad_inputs[a] == def.pad_inputs[a], "a broken line changes nothing");
        }
        // the menu writes pad_ lines: they count, before the old line and after it
        const std::string old = "pad_buttons = Circle, Cross, Square, Triangle, L1, R1, L3, R3\n";
        for (const std::string &text : {"pad_cross = y\n" + old, old + "pad_cross = y\n"}) {
            c = read(text, 0);
            check(c.pad_inputs[keymap::Cross] == button(SDL_CONTROLLER_BUTTON_Y) && c.pad_inputs[keymap::Circle] == button(SDL_CONTROLLER_BUTTON_A), "a line of its own wins wherever it stands");
        }
    }

    // 10. the way back to a released version: the old line follows the buttons
    {
        const auto button = [](int b) { return keymap::PadBind{keymap::PadBindKind::Button, b}; };
        keymap::Config c = keymap::defaults();
        const std::string plain = "# pad_buttons = Cross\ncross = Space\n";
        check(keymap::with_old_pad_buttons(plain, c) == plain, "the usual buttons need no line");
        std::swap(c.pad_inputs[keymap::Cross], c.pad_inputs[keymap::Circle]);
        std::string text = keymap::with_old_pad_buttons(plain, c);
        check(text == plain + "pad_buttons = Circle, Cross, Square, Triangle, L1, R1, L3, R3\n", "swapped buttons are written");
        std::swap(c.pad_inputs[keymap::L1], c.pad_inputs[keymap::R3]);
        text = keymap::with_old_pad_buttons(text, c);
        check(text == plain + "pad_buttons = Circle, Cross, Square, Triangle, R3, R1, L3, L1\n", "in the same line");
        keymap::Config again = keymap::defaults();
        std::vector<std::string> problems;
        keymap::parse(text, again, problems);
        bool same = problems.empty();
        for (int a = 0; a < keymap::ActionCount; ++a) same = same && again.pad_inputs[a] == c.pad_inputs[a];
        check(same, "and read again");
        c.pad_inputs[keymap::Cross] = keymap::PadBind{keymap::PadBindKind::AxisPos, SDL_CONTROLLER_AXIS_TRIGGERLEFT};
        check(keymap::with_old_pad_buttons(text, c) == text, "a choice the line cannot say leaves it");
        c = keymap::defaults();
        check(count_lines(keymap::with_old_pad_buttons(text, c), "pad_buttons = Cross, Circle, Square, Triangle, L1, R1, L3, R3") == 1, "back to the usual ones");
        c.pad_inputs[keymap::Square] = button(SDL_CONTROLLER_BUTTON_A);
        check(keymap::with_old_pad_buttons(plain, c) == plain, "one button for two is no order of eight");
    }

    // 11. the picture format, and its older form
    {
        using display_settings::kOriginal, display_settings::kStretched, display_settings::kWideCamera;
        const auto format = [](const std::string &text, std::size_t want) {
            keymap::Config c = keymap::defaults();
            std::vector<std::string> problems;
            keymap::parse(text, c, problems);
            check(problems.size() == want, "picture_format: the number of complaints");
            return c.picture_format;
        };
        check(format("picture_format = 16:9\n", 0) == kStretched && format("picture_format = 4:3\n", 0) == kOriginal && format("picture_format = wide\n", 0) == kWideCamera && format("picture_format = 21:9\n", 1) == -1, "picture_format is read");
        check(format("widescreen = off\npicture_format = wide\n", 0) == kWideCamera && format("picture_format = wide\nwidescreen = off\n", 0) == kWideCamera && format("picture_format = 16:9\nwidescreen = on\n", 0) == kStretched, "both lines, in step");
        check(format("widescreen = off\npicture_format = 16:9\n", 0) == kOriginal && format("picture_format = 16:9\nwidescreen = off\n", 0) == kOriginal && format("picture_format = wide\nwidescreen = on\n", 0) == kStretched, "when they disagree, the older form was changed later, wherever it stands");
        for (const int chosen : {kOriginal, kStretched, kWideCamera}) {
            const std::string both = keymap::with_picture_format("widescreen = on\n", chosen), one = keymap::with_picture_format("# widescreen = on\n", chosen);
            check(format(both, 0) == chosen && count_lines(both, chosen == kStretched ? "widescreen = on" : "widescreen = off") == 1, "both follow the menu");
            check(format(one, 0) == chosen && count_lines(one, "widescreen =") == 0, "without the older line none is added");
        }
    }
    // A file from before the first start: its choices, and all the rest
    {
        const std::string first = std::string(keymap::kAppMark) + "\r\nrenderer = classic\r\nscale = 3\n\npicture_format = 16:9\n", full = keymap::full_file(first);
        keymap::Config c = keymap::defaults();
        std::vector<std::string> problems;
        keymap::parse(full, c, problems);
        check(problems.empty() && c.picture_format == display_settings::kStretched && full.find(keymap::kAppMark) == std::string::npos, "the choices of a start window are kept");
        check(count_lines(full, "scale = 3") == 1 && count_lines(full, "renderer = classic") == 1 && full.starts_with(keymap::default_file_text()), "and the file is the full one");
        check(keymap::full_file(keymap::kAppMark) == keymap::default_file_text(), "without a choice it is the usual one");
    }
    // 12. sticks and triggers
    {
        keymap::Config c = keymap::defaults();
        std::vector<std::string> problems;
        keymap::parse(keymap::default_file_text(), c, problems);
        check(problems.empty() && c.analog.settings() == analog_feel::Settings{}, "a fresh file leaves stick and triggers alone");
        const analog_feel::Settings want{12, 40, 10, 85};
        std::string text = keymap::with_analog("left_stick = direct\n", {}, want);
        keymap::parse(text, c, problems);
        check(problems.empty() && c.analog.settings() == want && count_lines(text, "left_stick = direct") == 1, "written and read");
        text = keymap::with_analog(text, want, analog_feel::with_preset(want, analog_feel::small_zone));
        check(count_lines(text, "left_stick = small") == 1 && count_lines(text, "trigger_end = 85") == 1, "the line of Enthusia 1.0.1 follows a choice that it knows");
        check(keymap::with_analog("", {}, analog_feel::Settings{analog_feel::kOwn, 0, 5, 100}) == "trigger_start = 5\ntrigger_end = 100\n", "triggers alone touch nothing else");
    }

    // 13. a new key in the F1 menu: the other button gets the old one, and no key ends up on two buttons by itself
    {
        using namespace keymap;
        constexpr int f = SDL_SCANCODE_F, g = SDL_SCANCODE_G, h = SDL_SCANCODE_H, j = SDL_SCANCODE_J;
        const auto assigned = [](std::vector<int> cross, std::vector<int> circle, std::vector<int> square, std::vector<int> l1, int key) {
            Config c = defaults();
            for (auto &keys : c.inputs) keys.clear();
            c.inputs[Cross] = cross, c.inputs[Circle] = circle, c.inputs[Square] = square, c.inputs[L1] = l1;
            std::vector<int> changed;
            std::string message;
            assign_input(c, Square, key, changed, message);
            std::string all;
            for (const int a : {Cross, Circle, Square, L1}) {
                for (const int k : c.inputs[a]) all += static_cast<char>('f' + (k - f));
                all += ' ';
            }
            return all;
        };
        check(assigned({f}, {}, {h}, {}, f) == "h  f  ", "two buttons swap their keys");
        check(assigned({f}, {f, g}, {h}, {}, f) == " g f  ", "a key taken from two buttons: the old one goes to neither");
        check(assigned({f}, {}, {h, j}, {j}, f) == "h  f j ", "a key that still works another button stays there alone");
    }

    // 14. The page "Show keys" has a line for every button, as it is now
    {
        keymap::Config c = keymap::defaults();
        c.pad_inputs[keymap::Cross] = c.pad_inputs[keymap::Triangle];
        const auto rows = keymap::card_rows(c);
        int found = 0;
        bool chosen = false;
        for (const keymap::CardRow &row : rows) {
            for (int a = 0; a < keymap::kChangeableCount; ++a) found += row.label == keymap::action_label(a) && row.keys == keymap::keys_text(c, a) && !row.pad.empty();
            chosen = chosen || (row.label == "Cross" && row.pad == keymap::pad_bind_name(c.pad_inputs[keymap::Triangle]));
        }
        check(found == keymap::kChangeableCount, "every button has a line with its keys");
        check(chosen, "and with the controller's button that was chosen");
        check(!rows.empty() && rows[0].label == "Quick menu" && rows[0].keys.starts_with("F1"), "the quick menu comes first");
    }

    std::printf("keymap input_mode: %d failed\n", failed);
    return failed ? 1 : 0;
}
