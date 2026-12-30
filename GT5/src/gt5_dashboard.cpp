// gt5_dashboard.cpp - the car's data on a phone: a page the game itself hands out in the home network (gt5_dashboard_page.h).
//
// GT5_DASHBOARD       1 = on. Unset: no thread, no socket, nothing of the car is read for it.
// GT5_DASHBOARD_PORT  the port, 5505 unless set
//
// What it answers, and nothing else:
//   GET /    the page. It loads nothing from anywhere.
//   GET /s   the car as gt5_telemetry.cpp reads it, 30 times a second (server-sent events), for as long as the page is open
// Nothing can be set or sent to the game through it, and no file of this PC can be asked for: there are only these two answers.
//
// Who is answered: addresses of the home network (10.x, 172.16-31.x, 192.168.x), of a cable without one (169.254.x) and this PC.
// The address asked for must be a number too: a page on the internet that lets its own name point here (DNS rebinding) gets
// nothing, and without a permission from here a browser shows no other page what comes back.
//
// One thread, up to 8 phones, no waiting for any of them: a phone that takes its data slowly misses some, the others don't.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <atomic>
#include <chrono>
#include <string>
#include <thread>
#include <vector>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
typedef SOCKET dsock;
#define DS_BAD INVALID_SOCKET
#define ds_close closesocket
#define ds_poll WSAPoll
#define ds_error() ((int)WSAGetLastError())
#define DS_LATER(e) ((e) == WSAEWOULDBLOCK)
#else
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>
typedef int dsock;
#define DS_BAD (-1)
#define ds_close close
#define ds_poll poll
#define ds_error() errno
#define DS_LATER(e) ((e) == EAGAIN || (e) == EWOULDBLOCK)
#endif
#ifndef MSG_NOSIGNAL
#define MSG_NOSIGNAL 0
#endif

#include "gt5_black_video.h"
#include "gt5_dashboard_page.h"
#include "gt5_telemetry.h"

extern "C" size_t gt5_setting_str(const char* key, char* buf, size_t cap);
extern "C" int gt5_setting_int(const char* key, int if_unset);
extern "C" int gt5_setting_bool(const char* key, int if_unset);
extern "C" void gt5_settings_on_change(const char* key, void (*fn)(const char* key, const char* old_value, const char* value, void* user), void* user);
extern "C" void gt5_telemetry_refresh_wants(void);
extern "C" void gt5_menu_notice(int id, const char* en, const char* zh, unsigned ms);   // runtime/settings/gt5_menu.h

namespace {

const int kNotice = 2;                  // GT5_NOTICE_HUD
const int kPhones = 8;
const size_t kMostAsked = 8192;         // a request's length
const double kFrame = 1.0 / 30.0, kIdle = 1.0;

std::atomic<bool> s_on{false}, s_running{false}, s_tell{false};
std::atomic<int> s_port{5505};
std::atomic<unsigned> s_gen{0};         // +1 when the port changed
uint32_t s_bind = INADDR_ANY;           // the test listens on this PC only

double now_s()
{
    using namespace std::chrono;
    return duration<double>(steady_clock::now().time_since_epoch()).count();
}

// Of the home network, or this PC (host byte order).
bool home(uint32_t a)
{
    return (a >> 24) == 10u || (a & 0xFFF00000u) == 0xAC100000u || (a & 0xFFFF0000u) == 0xC0A80000u ||
           (a & 0xFFFF0000u) == 0xA9FE0000u || (a >> 24) == 127u;
}

// "192.168.1.5" or "192.168.1.5:5505" or localhost: what a request's Host may be.
bool host_ok(std::string h)
{
    const size_t colon = h.find(':');
    if (colon != std::string::npos) {
        const std::string port = h.substr(colon + 1);
        if (port.empty() || port.size() > 5 || port.find_first_not_of("0123456789") != std::string::npos) return false;
        h.resize(colon);
    }
    if (h == "localhost") return true;
    in_addr a;
    if (h.empty() || h.find_first_not_of("0123456789.") != std::string::npos || inet_pton(AF_INET, h.c_str(), &a) != 1) return false;
    return home(ntohl(a.s_addr));
}

// The value of a header of the request, without the blanks around it. two: it is there more than once.
std::string header(const std::string& req, const char* name, bool* two)
{
    std::string found;
    int n = 0;
    const size_t len = strlen(name);
    for (size_t at = req.find("\r\n"); at != std::string::npos; at = req.find("\r\n", at + 2)) {
        const size_t from = at + 2, end = req.find("\r\n", from);
        if (end == std::string::npos || end - from <= len || req[from + len] != ':') continue;
        size_t i = 0;
        while (i < len && (req[from + i] | 32) == name[i]) i++;
        if (i < len) continue;
        size_t a = from + len + 1, b = end;
        while (a < b && (req[a] == ' ' || req[a] == '\t')) a++;
        while (b > a && (req[b - 1] == ' ' || req[b - 1] == '\t')) b--;
        found = req.substr(a, b - a);
        n++;
    }
    *two = n > 1;
    return found;
}

std::string answer(const char* status, const char* type, const std::string& body)
{
    char h[640];
    snprintf(h, sizeof h,
             "HTTP/1.1 %s\r\nContent-Type: %s\r\nContent-Length: %u\r\nCache-Control: no-store\r\nConnection: close\r\n"
             "X-Content-Type-Options: nosniff\r\nX-Frame-Options: DENY\r\nReferrer-Policy: no-referrer\r\n"
             "Content-Security-Policy: default-src 'none'; style-src 'unsafe-inline'; script-src 'unsafe-inline'; connect-src 'self'; "
             "media-src data:; img-src data:; base-uri 'none'; form-action 'none'\r\n\r\n",
             status, type, (unsigned)body.size());
    return h + body;
}

// The car in as few letters as it takes (the page's got()). What the game doesn't have in this race isn't there.
std::string car_json(const Gt5CarState& st)
{
    char b[640];
    int n = snprintf(b, sizeof b, "{\"on\":1,\"v\":%.1f,\"r\":%.0f,\"g\":%d,\"t\":%.2f,\"b\":%.2f,\"s\":%d", st.speed_ms * 3.6f, st.rpm,
                     (int)st.gear, st.throttle, st.brake, st.shift_light ? 1 : 0);
    auto add = [&](const char* f, auto... v) { if (n < (int)sizeof b) n += snprintf(b + n, sizeof b - (size_t)n, f, v...); };
    if ((st.valid & GT5T_REDLINE) && st.rpm_redline > 0.0f) add(",\"R\":%.0f", st.rpm_redline);
    if (st.valid & GT5T_LAP) {
        add(",\"l\":%d,\"c\":%u", (int)st.lap, st.lap_time_ms);
        if (st.last_lap_ms) add(",\"a\":%u", st.last_lap_ms);
        if (st.best_lap_ms) add(",\"e\":%u", st.best_lap_ms);
        if ((st.valid & GT5T_LAPS_TOTAL) && st.laps_total > 0) add(",\"L\":%d", (int)st.laps_total);
    }
    if (st.valid & GT5T_DELTA) add(",\"d\":%.2f", st.delta_s);
    if ((st.valid & GT5T_POSITION) && st.cars > 1) add(",\"p\":%d,\"n\":%d", (int)st.position, (int)st.cars);
    if ((st.valid & GT5T_FUEL) && st.fuel_capacity > 0.0f) add(",\"f\":%.2f,\"F\":%.1f", st.fuel, st.fuel_capacity);
    if (st.valid & GT5T_TYRES)
        add(",\"w\":[%.3f,%.3f,%.3f,%.3f],\"h\":[%.0f,%.0f,%.0f,%.0f]", st.tyre_left[0], st.tyre_left[1], st.tyre_left[2], st.tyre_left[3],
            st.tyre_heat[0], st.tyre_heat[1], st.tyre_heat[2], st.tyre_heat[3]);
    char u[16];
    gt5_setting_str("GT5_UNIT_SPEED", u, sizeof u);          // the speed's unit when the player chose one
    if (!strcmp(u, "mph") || !strcmp(u, "kmh")) add(",\"u\":\"%s\"", u);
    add("%s", "}");
    return n < (int)sizeof b ? std::string(b, (size_t)n) : std::string("{\"on\":0}");
}

struct Phone {
    dsock s = DS_BAD;
    std::string in, out;
    size_t at = 0;                      // of out, already sent
    bool live = false, last = false;    // live: it takes the car's data; last: closed once out is sent
    double since = 0.0;                 // when it came, or last took something
};

void drop(Phone& p) { ds_close(p.s); p = Phone(); }

// Sends what fits now. false: the phone is gone.
bool push(Phone& p, double now)
{
    while (p.at < p.out.size()) {
        const int n = (int)send(p.s, p.out.data() + p.at, (int)(p.out.size() - p.at), MSG_NOSIGNAL);
        if (n < 0 && DS_LATER(ds_error())) return true;
        if (n <= 0) return false;
        p.at += (size_t)n;
        p.since = now;
    }
    p.out.clear();
    p.at = 0;
    return !p.last;
}

const std::string& page()
{
    static const std::string whole = [] {
        std::string s = kDashboardPage;
        const size_t at = s.find("base64,%VIDEO%");
        return at == std::string::npos ? s : s.replace(at + 7, 7, blackvideo::base64(blackvideo::mp4()));
    }();
    return whole;
}

void asked(Phone& p, int live_now)
{
    const std::string& r = p.in;
    const size_t a = r.find(' '), b = a == std::string::npos ? a : r.find(' ', a + 1), line = r.find("\r\n");
    p.last = true;
    if (b == std::string::npos || b > line || r.compare(b + 1, 7, "HTTP/1.") != 0) { p.out = answer("400 Bad Request", "text/plain", ""); return; }
    bool two = false;
    const std::string host = header(r, "host", &two);
    if (two || !host_ok(host)) { p.out = answer("403 Forbidden", "text/plain", ""); return; }
    if (r.compare(0, a, "GET") != 0) { p.out = answer("405 Method Not Allowed", "text/plain", ""); return; }
    const std::string path = r.substr(a + 1, b - a - 1);
    if (path == "/") p.out = answer("200 OK", "text/html; charset=utf-8", page());
    else if (path == "/s" && live_now >= kPhones) p.out = answer("503 Service Unavailable", "text/plain", "");
    else if (path == "/s") {
        p.last = false;
        p.live = true;
        p.out = "HTTP/1.1 200 OK\r\nContent-Type: text/event-stream\r\nCache-Control: no-store\r\nX-Content-Type-Options: nosniff\r\n"
                "Connection: close\r\n\r\nretry: 1000\n\n";
        p.in.clear();
        int small_ = 16384, yes = 1;    // no more on its way than half a second: a phone that fell behind catches up at once
        setsockopt(p.s, SOL_SOCKET, SO_SNDBUF, (const char*)&small_, sizeof small_);
        setsockopt(p.s, IPPROTO_TCP, TCP_NODELAY, (const char*)&yes, sizeof yes);
    } else p.out = answer("404 Not Found", "text/plain", "");
}

bool no_waiting(dsock s)
{
#ifdef _WIN32
    u_long yes = 1;
    return ioctlsocket(s, FIONBIO, &yes) == 0;
#else
    return fcntl(s, F_SETFL, fcntl(s, F_GETFL, 0) | O_NONBLOCK) == 0 && fcntl(s, F_SETFD, FD_CLOEXEC) == 0;
#endif
}

dsock open_port(int port, int* why)
{
    *why = 0;
    dsock s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (s == DS_BAD) { *why = ds_error(); return DS_BAD; }
    int yes = 1;
#ifdef _WIN32
    setsockopt(s, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, (const char*)&yes, sizeof yes);   // no other program listens beside it
    SetHandleInformation((HANDLE)s, HANDLE_FLAG_INHERIT, 0);                         // nor does one the game starts keep it
#else
    setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof yes);                       // the port again right after the game's last end
#endif
    sockaddr_in a;
    memset(&a, 0, sizeof a);
    a.sin_family = AF_INET;
    a.sin_addr.s_addr = htonl(s_bind);
    a.sin_port = htons((unsigned short)port);
    if (bind(s, (const sockaddr*)&a, sizeof a) != 0 || listen(s, 16) != 0 || !no_waiting(s)) {
        *why = ds_error();
        ds_close(s);
        return DS_BAD;
    }
    return s;
}

// This PC's addresses in the home network, 192.168.x first (the others are often a virtual machine's or a VPN's).
std::vector<std::string> addresses()
{
    std::vector<uint32_t> found;
#ifdef _WIN32
    char name[256];
    addrinfo want, *all = nullptr;
    memset(&want, 0, sizeof want);
    want.ai_family = AF_INET;
    if (gethostname(name, sizeof name) == 0 && getaddrinfo(name, nullptr, &want, &all) == 0) {
        for (addrinfo* i = all; i; i = i->ai_next) found.push_back(ntohl(((sockaddr_in*)i->ai_addr)->sin_addr.s_addr));
        freeaddrinfo(all);
    }
#else
    ifaddrs* all = nullptr;
    if (getifaddrs(&all) == 0) {
        for (ifaddrs* i = all; i; i = i->ifa_next)
            if (i->ifa_addr && i->ifa_addr->sa_family == AF_INET && (i->ifa_flags & IFF_UP))
                found.push_back(ntohl(((sockaddr_in*)i->ifa_addr)->sin_addr.s_addr));
        freeifaddrs(all);
    }
#endif
    std::vector<std::string> out;
    for (int turn = 0; turn < 2; turn++)
        for (uint32_t a : found) {
            const bool first = (a & 0xFFFF0000u) == 0xC0A80000u;
            if (!home(a) || (a >> 24) == 127u || (a & 0xFFFF0000u) == 0xA9FE0000u || first != (turn == 0)) continue;
            char t[32];
            snprintf(t, sizeof t, "%u.%u.%u.%u", a >> 24, (a >> 16) & 255, (a >> 8) & 255, a & 255);
            out.push_back(t);
        }
    return out;
}

bool serve()                                                        // false: Windows has no network to give
{
#ifdef _WIN32
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
    WSADATA w;
    if (WSAStartup(MAKEWORD(2, 2), &w) != 0) return false;
#endif
    dsock door = DS_BAD;
    unsigned gen = ~0u;
    int port = 0;
    double again = 0.0, next = 0.0, idle_at = 0.0;
    bool was = false, said_busy = false, said_first = false, said_far = false;
    static Phone phone[kPhones * 2];    // twice as many: a page being fetched, one that came back before its old line was closed
    while (s_on.load()) {
        double now = now_s();
        if (gen != s_gen.load()) {
            gen = s_gen.load();
            if (door != DS_BAD) { ds_close(door); door = DS_BAD; }
            port = s_port.load();
            again = 0.0;
            said_busy = false;
        }
        if (door == DS_BAD) {
            if (now >= again) {
                again = now + 5.0;
                int why = 0;
                door = open_port(port, &why);
                if (door == DS_BAD && !said_busy) {
                    said_busy = true;
                    fprintf(stderr, "[dashboard] port %d can't be used (error %d): another program has it? Trying on\n", port, why);
                } else if (door != DS_BAD) {
                    const std::vector<std::string> a = addresses();
                    for (const std::string& i : a) fprintf(stderr, "[dashboard] for a phone in the same network: http://%s:%d\n", i.c_str(), port);
                    if (a.empty()) fprintf(stderr, "[dashboard] on, port %d, but this PC is in no home network\n", port);
                    else if (s_tell.exchange(false)) {
                        char t[64];
                        snprintf(t, sizeof t, "http://%s:%d", a[0].c_str(), port);
                        gt5_menu_notice(kNotice, t, nullptr, 15000);
                    }
                }
            }
            if (door == DS_BAD) { std::this_thread::sleep_for(std::chrono::milliseconds(250)); continue; }
        }
        pollfd f[1 + kPhones * 2];
        int who[1 + kPhones * 2], n = 0, live = 0;
        f[n].fd = door; f[n].events = POLLIN; f[n].revents = 0; who[n++] = -1;
        for (int i = 0; i < kPhones * 2; i++) {
            if (phone[i].s == DS_BAD) continue;
            f[n].fd = phone[i].s;
            f[n].events = (short)(POLLIN | (phone[i].out.empty() ? 0 : POLLOUT));
            f[n].revents = 0;
            who[n++] = i;
            live += phone[i].live;
        }
        int wait = 250;
        if (live) wait = next > now ? (int)((next - now) * 1000.0) + 1 : 0;
        if (ds_poll(f, (unsigned)n, wait < 250 ? wait : 250) < 0) std::this_thread::sleep_for(std::chrono::milliseconds(20));
        now = now_s();
        for (int k = 1; k < n; k++) {
            Phone& p = phone[who[k]];
            if (f[k].revents & (POLLIN | POLLERR | POLLHUP)) {
                char b[2048];
                const int got = (int)recv(p.s, b, sizeof b, 0);
                if (got == 0 || (got < 0 && !DS_LATER(ds_error()))) { drop(p); continue; }
                if (got > 0 && !p.live && !p.last) {
                    p.in.append(b, (size_t)got);
                    if (p.in.find("\r\n\r\n") != std::string::npos) asked(p, live);
                    else if (p.in.size() > kMostAsked) { drop(p); continue; }
                }
            }
            if (!p.out.empty() && !push(p, now)) { drop(p); continue; }
            if (now - p.since > (p.live ? 10.0 : 5.0)) drop(p);        // asks for nothing, or takes nothing any more
        }
        if (f[0].revents) {
            sockaddr_in from;
            socklen_t len = sizeof from;
            const dsock s = accept(door, (sockaddr*)&from, &len);
            if (s != DS_BAD) {
                int free_ = -1;
                for (int i = 0; i < kPhones * 2; i++) if (phone[i].s == DS_BAD) { free_ = i; break; }
                const bool near_ = home(ntohl(from.sin_addr.s_addr));
                if (!near_ && !said_far) {
                    said_far = true;
                    fprintf(stderr, "[dashboard] an address outside the home network asked and got no answer\n");
                }
                if (!near_ || free_ < 0 || !no_waiting(s)) ds_close(s);
                else {
                    phone[free_].s = s;
                    phone[free_].since = now;
                    if (!said_first) { said_first = true; fprintf(stderr, "[dashboard] the first phone is here\n"); }
                }
            }
        }
        if (live && now >= next) {
            next = next + kFrame > now ? next + kFrame : now + kFrame;
            Gt5CarState st;
            const bool on = gt5_car_state_read(&st) != 0;
            if (on || was || now - idle_at >= kIdle) {
                const std::string line = "data: " + (on ? car_json(st) : std::string("{\"on\":0}")) + "\n\n";
                idle_at = now;
                for (Phone& p : phone)
                    if (p.live && p.out.empty()) {              // one that hasn't taken the last one yet gets the newest later
                        p.out = line;
                        if (!push(p, now)) drop(p);
                    }
            }
            was = on;
        }
    }
    for (Phone& p : phone) if (p.s != DS_BAD) drop(p);
    if (door != DS_BAD) ds_close(door);
#ifdef _WIN32
    WSACleanup();
#endif
    return true;
}

void run()
{
    for (;;) {
        const bool worked = serve();
        s_running.store(false);
        if (!worked || !s_on.load() || s_running.exchange(true)) return;       // switched on again just as it ended: goes on, unless a new one did
    }
}

void refresh(bool from_player)
{
    int port = gt5_setting_int("GT5_DASHBOARD_PORT", 5505);
    if (port < 1024 || port > 65535) port = 5505;
    if (s_port.exchange(port) != port) s_gen.fetch_add(1);
    const bool on = gt5_setting_bool("GT5_DASHBOARD", 0) != 0;
#ifdef _WIN32
    if (on && !s_on.load() && from_player) s_tell.store(true);      // switched on while the game runs: its address is shown once
#else
    if (on && !s_on.load()) s_tell.store(true);                     // no launcher shows it there: at each start too
    (void)from_player;
#endif
    s_on.store(on);
    if (on && !s_running.exchange(true)) std::thread(run).detach();
}

void changed(const char*, const char*, const char*, void*)
{
    refresh(true);
    gt5_telemetry_refresh_wants();
}

}  // namespace

// 1 while it is on (gt5_telemetry.cpp asks, to read the car and its tyres).
extern "C" int gt5_dashboard_wanted(void) { return gt5_setting_bool("GT5_DASHBOARD", 0) != 0 ? 1 : 0; }

// Once, when the game is loaded (gt5_telemetry_start).
extern "C" void gt5_dashboard_start(void)
{
    refresh(false);
    gt5_settings_on_change("GT5_DASHBOARD", changed, nullptr);
    gt5_settings_on_change("GT5_DASHBOARD_PORT", changed, nullptr);
}
