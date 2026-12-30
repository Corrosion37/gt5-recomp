// test_party_room.cpp - a game of Tag between three copies of the port's own code (src/gt5_room.cpp, src/gt5_party.cpp), each its own
// program with its own address on this PC (127.0.0.2 to .4), over real sockets: the first one owns the room. The cars are made up: who is
// it drives to the next one's place, 100 metres on, and touches it. All three have to tell the same story.
// Build: clang++ -std=c++20 -I../src -I<ps3recomp>/runtime/ppu test_party_room.cpp ../src/gt5_room.cpp ../src/gt5_party.cpp -lpthread
// Takes 30 seconds. Exit 0 = all right.
#ifdef _WIN32
#define NOMINMAX
#include <winsock2.h>
#include <ws2tcpip.h>
#include <process.h>
#else
#include <arpa/inet.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>
#define closesocket close
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <chrono>
#include <filesystem>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "gt5_party.h"
#include "gt5_telemetry.h"
#include "ppu_context.h"

static std::vector<void (*)(void)> s_loaded;
static int s_me;                                                               // 0, 1, 2
static const char* const kGame[3] = {"tag", "", "cat"};                        // the owner's counts; the second has chosen nothing and plays along
static intptr_t s_sock = -1;
static std::mutex s_m;
static float s_x;
static double now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
static std::string ip_of(int i) { return "127.0.0." + std::to_string(2 + i); }
static uint32_t ip4(const std::string& s) { in_addr a; inet_pton(AF_INET, s.c_str(), &a); return a.s_addr; }

extern "C" {
unsigned char* vm_base;
void ps3_on_loaded(void (*fn)(void)) { s_loaded.push_back(fn); }
const char* cellGame_get_title_id(void) { return "BCES00569"; }
int gt5_ppu_hook_in_build(const char*, unsigned*, int*) { return 1; }
void ps3_indirect_call_to(ppu_context*, uint32_t) {}
int gt5_setting_bool(const char*, int d) { return d; }
size_t gt5_setting_str(const char* k, char* b, size_t n) { return (size_t)snprintf(b, n, "%s", !strcmp(k, "GT5_PARTY") ? kGame[s_me] : ""); }
const char* gt5_settings_path(void) { return "nowhere/settings.bat"; }
void gt5_settings_on_change(const char*, void (*)(const char*, const char*, const char*, void*), void*) {}
int ps3net_side_open(unsigned short port)
{
    sockaddr_in a = {};
    a.sin_family = AF_INET; a.sin_port = htons((unsigned short)(port + 1)); a.sin_addr.s_addr = ip4(ip_of(s_me));
    s_sock = (intptr_t)socket(AF_INET, SOCK_DGRAM, 0);
    return bind(s_sock, (sockaddr*)&a, sizeof a) == 0;
}
int ps3net_side_send(const void* p, int len, uint32_t ip)
{
    for (int i = 0; i < 3; i++) {
        sockaddr_in a = {};
        a.sin_family = AF_INET; a.sin_port = htons(room::kPort + 1); a.sin_addr.s_addr = ip4(ip_of(i));
        if (i != s_me && (!ip || ip == a.sin_addr.s_addr)) sendto(s_sock, (const char*)p, len, 0, (sockaddr*)&a, sizeof a);
    }
    return 1;
}
int ps3net_side_recv(void* out, int max, uint32_t* ip, int wait_ms)
{
    fd_set f;
    FD_ZERO(&f); FD_SET(s_sock, &f);
    timeval tv = {0, wait_ms * 1000};
    if (select((int)s_sock + 1, &f, nullptr, nullptr, &tv) <= 0) return 0;
    sockaddr_in a = {};
    socklen_t al = sizeof a;
    const int n = (int)recvfrom(s_sock, (char*)out, max, 0, (sockaddr*)&a, &al);
    *ip = a.sin_addr.s_addr;
    return n > 0 ? n : 0;
}
int ps3net_title_bound(unsigned short) { return s_me == 0; }
uint32_t ps3net_title_connected_to(unsigned short) { return s_me == 1 ? ip4(ip_of(0)) : 0; }   // the third can't tell: there is one room only
int gt5_race_shown(void) { return 1; }
int rsx_replay_on(void) { return 0; }
unsigned gt5_race_course(void) { return 12; }
void gt5_telemetry_refresh_wants(void) {}
void gt5_telemetry_refresh_soon(void) {}
void gt5_hudlay_hide(const char*, int) {}
int gt5_car_state_fresh(void) { return 1; }
int gt5_car_state_read(Gt5CarState* s) { memset(s, 0, sizeof *s); return 1; }
int gt5_radar_world(Gt5RadarWorld* w)
{
    memset(w, 0, sizeof *w);
    std::lock_guard<std::mutex> g(s_m);
    w->me[0] = s_x; w->fwd[0] = 1.0f; w->right[1] = -1.0f; w->host_time = now();
    return 1;
}
}

static int copy(int me)                                                        // one line per piece of news, on stdout
{
#ifdef _WIN32
    WSADATA wd;
    WSAStartup(MAKEWORD(2, 2), &wd);
    _putenv_s("GT5_LAN", "1"); _putenv_s("PS3_NET_BIND_IP", ip_of(me).c_str()); _putenv_s("PS3_NP_ONLINE_ID", ("Racer_" + std::to_string(me)).c_str());
#else
    setenv("GT5_LAN", "1", 1); setenv("PS3_NET_BIND_IP", ip_of(me).c_str(), 1); setenv("PS3_NP_ONLINE_ID", ("Racer_" + std::to_string(me)).c_str(), 1);
#endif
    s_me = me;
    s_x = 100.0f * (float)me;
    FILE* f = fopen(("party_room_" + std::to_string(me) + ".txt").c_str(), "wb");
    if (!f) return 9;
    for (auto fn : s_loaded) fn();
    int seen = -1, tags = 0;
    party::View v;
    for (double t0 = now(), t = t0, was = t0; t - t0 < 27.0; was = t, t = now()) {
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
        if (!gt5_party_view(&v) || v.me < 0) continue;
        if (v.s.news_no != seen) {
            seen = v.s.news_no;
            if (v.s.news) { fprintf(f, "%d %s %s\n", v.s.news, v.s.who < v.s.n ? v.s.row[v.s.who].name : "-", v.s.whom < v.s.n ? v.s.row[v.s.whom].name : "-"); tags++; }
        }
        // who is it goes to the next one's place; the others go home
        const bool it = v.s.phase == party::RUN && v.s.row[v.me].role == party::IT;
        std::lock_guard<std::mutex> g(s_m);
        const float want = 100.0f * (float)(it ? (me + 1) % 3 : me), step = (float)(now() - was) * 60.0f;
        s_x = fabsf(want - s_x) < step ? want : s_x + (want > s_x ? step : -step);
    }
    fprintf(f, "game %d players %d here %d\n", v.s.game, v.s.n, v.s.n == 3 ? v.s.row[0].here + v.s.row[1].here + v.s.row[2].here : -1);
    fclose(f);
    return tags ? 0 : 3;
}

int main(int argc, char** argv)
{
    if (argc > 1) return copy(atoi(argv[1]));
    std::vector<std::thread> t;
    int rc[3];
    for (int i = 0; i < 3; i++) t.emplace_back([&, i] { rc[i] = system(("\"" + std::string(argv[0]) + "\" " + std::to_string(i)).c_str()); });
    for (auto& x : t) x.join();
    std::string said[3];
    for (int i = 0; i < 3; i++) {
        const std::string n = "party_room_" + std::to_string(i) + ".txt";
        FILE* f = fopen(n.c_str(), "rb");
        char b[4096];
        const size_t k = f ? fread(b, 1, sizeof b, f) : 0;
        if (f) fclose(f);
        said[i].assign(b, k);
        remove(n.c_str());
    }
    printf("%s", said[0].c_str());
    int tags = 0;
    for (char c : said[0]) tags += c == '\n';
    const bool same = said[0] == said[1] && said[0] == said[2], all = said[0].find("game 1 players 3 here 3") != std::string::npos;
    if (!same) printf("--- the second:\n%s--- the third:\n%s", said[1].c_str(), said[2].c_str());
    printf("  %s the three tell the same\n  %s the owner's game, all three in it\n  %s it went round (%d times)\n", same ? "ok   " : "WRONG", all ? "ok   " : "WRONG", tags > 4 ? "ok   " : "WRONG", tags - 1);
    return !(same && all && tags > 4 && !rc[0] && !rc[1] && !rc[2]);
}
