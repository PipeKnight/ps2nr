#pragma once
#include "achievements_memory.hpp"
#include "ra_http.hpp"
#include "ra_game.hpp"
#include <rc_client.h>
#include <rc_hash.h>
#include <rc_consoles.h>
#include <rc_api_runtime.h>
#include <rc_error.h>
#include <atomic>
#include <deque>
#include <future>
#include <list>
#include <mutex>
#include <utility>

namespace ra {
inline void wipe(std::string& value) {
    volatile char* bytes = value.data();
    for (size_t i = 0; i < value.size(); ++i) bytes[i] = 0;
    value.clear();
}
inline std::string identify(const std::string& disc) {
    if (disc.empty()) return {};
    rc_hash_iterator_t h{};
    char hash[33]{};
    rc_hash_initialize_iterator(&h, disc.c_str(), nullptr, 0);
    const int ok = rc_hash_generate(hash, RC_CONSOLE_PLAYSTATION_2, &h);
    rc_hash_destroy_iterator(&h);
    return ok ? hash : "";
}

#ifdef _WIN32
constexpr auto agent = PS2_RA_AGENT "/1.0 (Windows x64) rcheevos/12.5.0";
#elif defined(__APPLE__)
constexpr auto agent = PS2_RA_AGENT "/1.0 (macOS arm64) rcheevos/12.5.0";
#else
constexpr auto agent = PS2_RA_AGENT "/1.0 (Linux x64) rcheevos/12.5.0";
#endif

// Check the server's game before rc_client can start a session. Different PS2
// games can boot the same loader. Never substitute a different disc's hash.
inline bool matches(const rc_api_fetch_game_sets_response_t& game) {
    if (game.console_id != RC_CONSOLE_PLAYSTATION_2 || !game.title) return false;
    std::string name;
    for (unsigned char c : std::string_view(game.title)) {
        if (c >= 'A' && c <= 'Z') c += 32;
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) name += char(c);
    }
    return PS2_RA_MATCH(game.id, name);
}

struct Job {
    rc_client_server_callback_t callback;
    void* data;
    bool sets;
    std::future<Response> result;
};

// Only the frame thread owns the client, callbacks and guest memory. Worker
// threads see a copy of the HTTP request or the path to the local disc.
struct Session {
    rc_client_t* client = nullptr;
    bool playing = false, stopping = false, mismatch = false, offline = false;
    std::string hash;
    std::future<std::string> scan;
    std::list<Job> jobs;
    std::atomic<bool> active{false};
    std::mutex lock;
    bool stop = false, progress = false;
    std::string username, password;
    std::deque<std::string> notices;

    void note(std::string text) {
        std::lock_guard guard(lock);
        if (notices.size() < 12) notices.push_back(std::move(text));
    }
    void end(std::string text) {
        stopping = true;
        playing = false;
        wipe(password);
        note(std::move(text));
    }
    void summary() {
        rc_client_user_game_summary_t stats{};
        rc_client_get_user_game_summary(client, &stats);
        note("RA Casual  " + std::to_string(stats.num_unlocked_achievements) + "/" +
            std::to_string(stats.num_promoted_achievements) + "   Shift+F10 sign out");
    }
    void begin(const std::string& user, const std::string& secret) {
        std::lock_guard guard(lock);
        if (active) return;
        username = user;
        password = secret;
        notices.clear();
        active = true;
    }
    void command(bool sign_out) {
        std::lock_guard guard(lock);
        if (sign_out) stop = true;
        else progress = true;
    }
    void frame(const std::string& disc, bool restored);
};
inline Session session;

inline void server(const rc_api_request_t* req, rc_client_server_callback_t callback,
                   void* data, rc_client_t*) {
    const std::string_view form = req->post_data ? req->post_data : "";
    auto& job = session.jobs.emplace_back(Job{callback, data, form.starts_with("r=achievementsets&"), {}});
    if (session.stopping) return;
    try {
        job.result = std::async(std::launch::async,
            [url=std::string(req->url), body=std::string(form)]() mutable {
                auto reply = request(url, body, agent);
                wipe(body);
                return reply;
            });
    } catch (...) {} // An invalid future is completed as a transport failure.
}
inline void event_handler(const rc_client_event_t* e, rc_client_t*) {
    if (session.stopping) return;
    switch (e->type) {
        case RC_CLIENT_EVENT_ACHIEVEMENT_TRIGGERED:
            session.note("RA +" + std::to_string(e->achievement->points) + "  " + e->achievement->title);
            break;
        case RC_CLIENT_EVENT_GAME_COMPLETED: session.note("RA  All achievements earned"); break;
        case RC_CLIENT_EVENT_DISCONNECTED: session.note("RA  Offline, retrying. Keep playing."); break;
        case RC_CLIENT_EVENT_RECONNECTED: session.note("RA  Back online"); break;
        case RC_CLIENT_EVENT_SERVER_ERROR: session.note("RA  Server error. Check progress online."); break;
    }
}
inline void loaded(int code, const char*, rc_client_t* client, void*) {
    if (session.stopping) return;
    if (session.mismatch) return session.end("RA  Disc matched another game. Disabled.");
    if (session.offline) return session.end("RA  Network error. F10 to retry.");
    if (code == RC_NO_GAME_LOADED) return session.end("RA  Unsupported disc version");
    if (code != RC_OK || rc_client_get_hardcore_enabled(client))
        return session.end("RA  Could not load achievements. F10 to retry.");
    rc_client_user_game_summary_t stats{};
    rc_client_get_user_game_summary(client, &stats);
    if (!stats.num_promoted_achievements) return session.end("RA  No published achievements");
    session.playing = true;
    session.summary();
}
inline void logged_in(int code, const char*, rc_client_t* client, void*) {
    if (session.stopping) return;
    if (code != RC_OK) return session.end(session.offline ?
        "RA  Network error. F10 to retry." : "RA  Sign-in failed. F10 to retry.");
    rc_client_begin_load_game(client, session.hash.c_str(), loaded, nullptr);
}
inline void Session::frame(const std::string& disc, bool restored) {
    if (!active) return;
    bool cancel, report;
    {
        std::lock_guard guard(lock);
        cancel = std::exchange(stop, false);
        report = std::exchange(progress, false);
    }
    if (!stopping && (restored || cancel))
        end(restored ? "RA  Restart without a save state" : "RA  Signed out");
    if (!stopping && !client && !scan.valid()) {
        try {
            scan = std::async(std::launch::async, identify, disc);
        } catch (...) { end("RA  Disc check unavailable"); }
    }
    if (scan.valid()) {
        if (scan.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return;
        try { hash = scan.get(); } catch (...) { hash.clear(); }
        if (!stopping) {
            if (hash.empty()) end("RA  Could not identify the disc");
            else {
                client = rc_client_create([](uint32_t addr, uint8_t* out, uint32_t size, rc_client_t*) {
                    return achievements::read(addr, out, size);
                }, server);
                if (!client) end("RA  Client unavailable");
                else {
                    rc_client_set_hardcore_enabled(client, 0);
                    rc_client_set_event_handler(client, event_handler);
                    rc_client_begin_login_with_password(client, username.c_str(), password.c_str(), logged_in, nullptr);
                    wipe(password);
                }
            }
        }
    }
    for (auto it = jobs.begin(); it != jobs.end();) {
        if (it->result.valid() && it->result.wait_for(std::chrono::seconds(0)) != std::future_status::ready) {
            ++it;
            continue;
        }
        auto job = std::move(*it);
        it = jobs.erase(it);
        Response reply;
        if (job.result.valid()) {
            try { reply = job.result.get(); } catch (...) {}
        }
        offline = !reply.code;
        rc_api_server_response_t res{reply.body.c_str(), reply.body.size(),
            offline ? RC_API_SERVER_RESPONSE_RETRYABLE_CLIENT_ERROR : reply.code};
        if (job.sets && reply.code == 200 && !stopping) {
            rc_api_fetch_game_sets_response_t game{};
            if (rc_api_process_fetch_game_sets_server_response(&game, &res) == RC_OK &&
                game.response.succeeded && game.id && !matches(game)) mismatch = true;
            rc_api_destroy_fetch_game_sets_response(&game);
        }
        if (mismatch || stopping) res = {"", 0, RC_API_SERVER_RESPONSE_CLIENT_ERROR};
        job.callback(&res, job.data);
        wipe(reply.body);
    }
    if (stopping) {
        if (jobs.empty()) {
            if (client) rc_client_destroy(client);
            client = nullptr;
            username.clear();
            stopping = mismatch = offline = false;
            std::lock_guard guard(lock);
            stop = progress = false;
            active = false;
        }
        return;
    }
    if (report) {
        if (playing) summary();
        else note("RA  Signing in");
    }
    if (playing) rc_client_do_frame(client);
    else rc_client_idle(client);
}
} // namespace ra
