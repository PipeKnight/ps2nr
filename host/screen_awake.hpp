// The screen stays awake while the game is in sight, and may sleep while its window is minimized.
//
// SDL keeps the screen awake from its start to its end, also for a minimized window. Without a sound or a picture the player would not know why the
// computer never rests. A player who sets SDL's own SDL_VIDEO_ALLOW_SCREENSAVER=1 is left alone. Test: tests/pointer_and_sleep.py.
#pragma once

#include <SDL.h>
#include <SDL_syswm.h>

namespace screen_awake {

// SDL (2.30 and 2.32) cannot let go on an X server without a desktop's screen saver service: asked to, it finds nothing that it told that service and is done
// (SDL_DBus_ScreensaverInhibit), and what it told the X server before stays. X counts for each program, so one more "let go" too many does nothing.
inline void let_go_of_x11(SDL_Window *window) {
#if defined(__linux__) && defined(SDL_VIDEO_DRIVER_X11)
    SDL_SysWMinfo info;
    SDL_VERSION(&info.version);
    if (!SDL_GetWindowWMInfo(window, &info) || info.subsystem != SDL_SYSWM_X11) return;
    static void *const lib = SDL_LoadObject("libXss.so.1");
    static const auto suspend = lib ? reinterpret_cast<void (*)(void *, int)>(SDL_LoadFunction(lib, "XScreenSaverSuspend")) : nullptr;
    if (suspend) suspend(info.info.x11.display, 0);
#else
    (void)window;
#endif
}

// after every event of the window
inline void follow(SDL_Window *window) {
    static const bool ours = !SDL_GetHintBoolean(SDL_HINT_VIDEO_ALLOW_SCREENSAVER, SDL_FALSE);
    if (!window || !ours) return;
    const bool rest = (SDL_GetWindowFlags(window) & SDL_WINDOW_MINIMIZED) != 0;
    if (rest == (SDL_IsScreenSaverEnabled() == SDL_TRUE)) return;
    if (rest) {
        SDL_EnableScreenSaver();
        let_go_of_x11(window);
    } else {
        SDL_DisableScreenSaver();
    }
}

}  // namespace screen_awake
