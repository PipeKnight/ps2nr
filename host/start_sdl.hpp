#pragma once
#include <SDL.h>
#include <cstdio>

// Video and controllers are required. Initialize audio separately so a missing
// sound driver cannot tear down the other subsystems during SDL_Init.
inline bool start_sdl() {
    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        std::fprintf(stderr, "SDL: %s\n", SDL_GetError());
        return false;
    }
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) std::fprintf(stderr, "[audio] no sound driver, going on without sound: %s\n", SDL_GetError());
    if (SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER) != 0) {
        std::fprintf(stderr, "SDL: %s\n", SDL_GetError());
        SDL_Quit();
        return false;
    }
    return true;
}
