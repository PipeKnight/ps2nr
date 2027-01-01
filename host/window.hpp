#pragma once

#include <functional>

#ifdef TT_PAD_TEST
#include <SDL_scancode.h>
inline unsigned char tt_test_keys[SDL_NUM_SCANCODES]{};
#endif

// Result for SDL_VirtualJoystickDesc::Rumble callbacks only.
int virtual_rumble_success();

bool open_window(bool fullscreen);
void tell_player(const char *title, const char *text);  // a message box, before there is a window
int run_window(const std::function<int()> &emulate);
// Runs `work` on a helper thread while this thread (the window's) takes the window's messages, for work between open_window and
// run_window that can take long (loading what earlier runs compiled). See window.cpp.
void while_window_answers(const std::function<void()> &work);
// reads SDL's events, the keyboard and the game controllers into the console's two controller ports (once a frame in a window
// run); host/pad_test.cpp calls it without a window
void poll_input();
