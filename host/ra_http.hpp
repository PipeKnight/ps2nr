#pragma once
#include <string>
#include <string_view>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <winhttp.h>
#else
#include <dlfcn.h>
#endif

namespace ra {
struct Response {
    int code = 0;
    std::string body;
};
constexpr size_t max_body = 16u * 1024 * 1024;
inline bool official(std::string_view url) {
    return url.starts_with("https://retroachievements.org/") &&
           url.find_first_of("\r\n\\") == std::string_view::npos;
}
#ifdef _WIN32
struct Internet {
    HINTERNET handle;
    ~Internet() { if (handle) WinHttpCloseHandle(handle); }
};
inline Response request(const std::string& url, const std::string& form, const std::string& agent) {
    if (!official(url)) return {};
    std::wstring name(agent.begin(), agent.end());
    Internet session{WinHttpOpen(name.c_str(), WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, nullptr, nullptr, 0)};
    if (!session.handle || !WinHttpSetTimeouts(session.handle, 6000, 6000, 8000, 12000)) return {};
    Internet server{WinHttpConnect(session.handle, L"retroachievements.org", INTERNET_DEFAULT_HTTPS_PORT, 0)};
    if (!server.handle) return {};
    std::wstring path(url.begin()+url.find('/', 8), url.end());
    Internet call{WinHttpOpenRequest(server.handle, form.empty() ? L"GET" : L"POST",
                                     path.c_str(), nullptr, nullptr, nullptr, WINHTTP_FLAG_SECURE)};
    DWORD redirect = WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
    if (!call.handle || !WinHttpSetOption(call.handle, WINHTTP_OPTION_REDIRECT_POLICY, &redirect, sizeof(redirect))) return {};
    const auto size = static_cast<DWORD>(form.size());
    if (!WinHttpSendRequest(call.handle, L"Content-Type: application/x-www-form-urlencoded\r\n", -1L,
                            size ? const_cast<char*>(form.data()) : nullptr, size, size, 0) ||
        !WinHttpReceiveResponse(call.handle, nullptr)) return {};
    DWORD status = 0, bytes = sizeof(status);
    if (!WinHttpQueryHeaders(call.handle, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                             nullptr, &status, &bytes, nullptr)) return {};
    Response result{static_cast<int>(status), {}};
    for (;;) {
        char part[8192];
        DWORD n = 0;
        if (!WinHttpReadData(call.handle, part, sizeof(part), &n) || result.body.size()+n > max_body) return {};
        if (!n) return result;
        result.body.append(part, n);
    }
}
#else
// Load the system library at runtime. The portable Linux toolchain has no curl headers.
// Stable option IDs from curl/curl.h. Keep certificate and host checks at their defaults.
struct Curl {
#ifdef __APPLE__
    void* lib = dlopen("/usr/lib/libcurl.4.dylib", RTLD_NOW | RTLD_LOCAL);
#else
    void* lib = dlopen("libcurl.so.4", RTLD_NOW | RTLD_LOCAL);
#endif
    template<class T> T symbol(const char* key) { return lib ? reinterpret_cast<T>(dlsym(lib, key)) : nullptr; }
    int (*init)(long) = symbol<decltype(init)>("curl_global_init");
    void* (*open)() = symbol<decltype(open)>("curl_easy_init");
    void (*close)(void*) = symbol<decltype(close)>("curl_easy_cleanup");
    int (*set)(void*,int,...) = symbol<decltype(set)>("curl_easy_setopt");
    int (*info)(void*,int,...) = symbol<decltype(info)>("curl_easy_getinfo");
    int (*perform)(void*) = symbol<decltype(perform)>("curl_easy_perform");
    bool ready = init && open && close && set && info && perform && !init(3L);
};
inline size_t append(char* bytes, size_t unit, size_t count, void* context) {
    auto& out = *static_cast<std::string*>(context);
    if (!unit || count > (max_body-out.size())/unit) return 0;
    out.append(bytes, unit*count);
    return unit*count;
}
inline Response request(const std::string& url, const std::string& form, const std::string& agent) {
    if (!official(url)) return {};
    static Curl curl;
    void* h = curl.ready ? curl.open() : nullptr;
    if (!h) return {};
    constexpr int url_id=10002, user_agent=10018, post=10015, write_fn=20011, write_data=10001;
    constexpr int no_signal=99, timeout_sec=13, response_code=0x200002;
    Response result;
    long status=0;
    if (!curl.set(h,url_id,url.c_str()) && !curl.set(h,user_agent,agent.c_str()) &&
        !curl.set(h,timeout_sec,16L) && !curl.set(h,no_signal,1L) &&
        !curl.set(h,write_fn,&append) && !curl.set(h,write_data,&result.body) &&
        (form.empty() || !curl.set(h,post,form.c_str())) &&
        !curl.perform(h) && !curl.info(h,response_code,&status))
        result.code=static_cast<int>(status);
    curl.close(h);
    if (!result.code) return {};
    return result;
}
#endif
} // namespace ra
