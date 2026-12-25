#pragma once
#include <string>
#include <utility>
#ifdef RECOMP_WITH_RA
#include "ra_client.hpp"
#endif

namespace ra {
inline std::string message;
#ifdef RECOMP_WITH_RA
// Editing and drawing run on the window thread. Never send text input to the
// guest pad, quick keys, game config or controller recording.
inline int field = 0;
inline std::string user, secret;
inline bool restore_input = false;
inline Uint32 last_edit = 0, last_note = 0;
inline bool editing() { return field != 0; }
inline void close_editor() {
    wipe(secret);
    user.clear();
    field = 0;
    if (!restore_input) SDL_StopTextInput();
}
inline void prompt() {
    last_edit = SDL_GetTicks();
    message = field == 1 ? "RetroAchievements  Username  " + user :
        "RA Casual  Password  " + std::string(std::min<size_t>(secret.size(), 20), '*');
}
inline bool event(const SDL_Event& e, bool busy) {
    if (!editing()) {
        if (busy || e.type != SDL_KEYDOWN || e.key.keysym.scancode != SDL_SCANCODE_F10) return false;
        if (e.key.repeat) return true;
        const bool logout = (e.key.keysym.mod & KMOD_SHIFT) != 0;
        if (session.active) session.command(logout);
        else if (!logout) {
            restore_input = SDL_IsTextInputActive() == SDL_TRUE;
            SDL_StartTextInput();
            secret.reserve(256);
            field = 1;
            prompt();
        }
        return true;
    }
    const bool lost = e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_FOCUS_LOST;
    if (busy || lost || e.type == SDL_QUIT) {
        close_editor();
        message = "RA  Sign-in cancelled";
        return false;
    }
    auto& value = field == 1 ? user : secret;
    if (e.type == SDL_TEXTINPUT) {
        std::string_view text(e.text.text);
        if (value.size() + text.size() <= (field == 1 ? 32u : 255u)) value += text;
        prompt();
        return true;
    }
    if (e.type != SDL_KEYDOWN) return e.type == SDL_KEYUP || e.type == SDL_TEXTEDITING;
    auto key = e.key.keysym.scancode;
    if (key == SDL_SCANCODE_ESCAPE) {
        close_editor();
        message = "RA  Sign-in cancelled";
    } else if (key == SDL_SCANCODE_BACKSPACE && !value.empty()) {
        auto i = value.size() - 1;
        while (i && (value[i] & 0xC0) == 0x80) --i;
        for (auto j = i; j < value.size(); ++j) value[j] = 0;
        value.resize(i);
        prompt();
    } else if (!e.key.repeat && (key == SDL_SCANCODE_RETURN || key == SDL_SCANCODE_KP_ENTER) && !value.empty()) {
        if (field == 1) {
            field = 2;
            prompt();
        } else {
            session.begin(user, secret);
            close_editor();
            message = "RA  Signing in for this session";
            last_note = SDL_GetTicks() - 2500;
        }
    }
    return true;
}
inline void tick() {
    if (session.active)
        session.frame(ps2::g_options.disc_path, ps2::achievements_restored || !ps2::g_options.load_state_path.empty());
}
inline std::string notice() {
    const auto now = SDL_GetTicks();
    if (editing() && now - last_edit > 60000) {
        close_editor();
        message = "RA  Sign-in timed out";
    }
    if (!editing() && message.empty() && now - last_note >= 3000) {
        std::lock_guard guard(session.lock);
        if (!session.notices.empty()) {
            message = std::move(session.notices.front());
            session.notices.pop_front();
            last_note = now;
        }
    }
    return std::exchange(message, "").substr(0, 68);
}
#else
inline bool editing() { return false; }
inline void tick() {}
inline bool event(const SDL_Event& e, bool busy) {
    if (busy || e.type != SDL_KEYDOWN || e.key.keysym.scancode != SDL_SCANCODE_F10) return false;
    message = "RA  Optional client missing. Rebuild with rcheevos.";
    return true;
}
inline std::string notice() { return std::exchange(message, ""); }
#endif
} // namespace ra
