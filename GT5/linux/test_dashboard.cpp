// test_dashboard.cpp - gt5_dashboard.cpp without the game: a made-up race on this PC's own address (127.0.0.1), asked for as a phone does
// and as nobody should.
// Build: clang++ -std=c++20 -I../src test_dashboard.cpp -lpthread (Windows: ws2_32.lib)
// Run: test_dashboard; test_dashboard serve <seconds> [menu|shift]: the made-up race for a browser on this PC. Exit 0 = all right.
#include "../src/gt5_dashboard.cpp"

#include <math.h>
#include <mutex>

static std::mutex s_mx;
static std::string s_set_on = "1", s_set_port = "5599", s_set_unit;
typedef void (*Changed)(const char*, const char*, const char*, void*);
static Changed s_changed;
static std::atomic<int> s_driving{1}, s_wants{0}, s_notices{0};
static std::atomic<bool> s_tyres{true};
static const double s_t0 = now_s();
static bool s_shift;

extern "C" size_t gt5_setting_str(const char* key, char* buf, size_t cap)
{
    std::lock_guard<std::mutex> lk(s_mx);
    const std::string v = !strcmp(key, "GT5_DASHBOARD") ? s_set_on : !strcmp(key, "GT5_DASHBOARD_PORT") ? s_set_port : s_set_unit;
    snprintf(buf, cap, "%s", v.c_str());
    return v.size();
}
extern "C" int gt5_setting_int(const char* key, int d) { char b[32]; return gt5_setting_str(key, b, sizeof b) ? atoi(b) : d; }
extern "C" int gt5_setting_bool(const char* key, int d) { return gt5_setting_int(key, d) != 0; }
extern "C" void gt5_settings_on_change(const char*, Changed fn, void*) { s_changed = fn; }
extern "C" void gt5_telemetry_refresh_wants(void) { s_wants++; }
extern "C" void gt5_menu_notice(int, const char* t, const char*, unsigned) { s_notices++; printf("  the notice: %s\n", t); }
// Two minutes of a lap: up through the gears, off the pedal, down again; the tyres and the fuel go down.
extern "C" int gt5_car_state_read(Gt5CarState* st)
{
    if (!s_driving) return 0;
    memset(st, 0, sizeof *st);
    const double t = now_s() - s_t0, p = fmod(t, 12.0);
    const bool brake = p > 9.0;
    const double v = brake ? 78.0 - (p - 9.0) * 16.0 : 30.0 + 48.0 * sqrt(p / 9.0), g = 1.0 + v / 14.0;
    st->valid = GT5T_CAR | GT5T_REDLINE | GT5T_LAP | GT5T_LAPS_TOTAL | GT5T_POSITION | GT5T_FUEL | GT5T_DELTA | (s_tyres ? GT5T_TYRES : 0);
    st->speed_ms = (float)v;
    st->gear = (int)g;
    st->rpm_redline = 8200.0f;
    st->rpm = (float)(5200.0 + 3200.0 * (g - (int)g));
    if (s_shift) st->rpm = 8300.0f;
    st->shift_light = st->rpm > 8150.0f;
    st->throttle = brake ? 0.0f : 0.95f;
    st->brake = brake ? 0.8f : 0.0f;
    st->lap = 3 + (int)(t / 20.0); st->laps_total = 12;
    st->lap_time_ms = 71234 + (uint32_t)(fmod(t, 20.0) * 1000.0);
    st->last_lap_ms = 98321; st->best_lap_ms = 97456;
    st->delta_s = (float)(-0.31 + 0.02 * t);
    st->position = 4; st->cars = 16;
    st->fuel = (float)(41.0 - t * 0.12); st->fuel_capacity = 60.0f;
    const float left[4] = {0.62f, 0.71f, 0.28f, 0.83f}, heat[4] = {118.0f, 104.0f, 146.0f, 82.0f};
    memcpy(st->tyre_left, left, sizeof left);
    memcpy(st->tyre_heat, heat, sizeof heat);
    return 1;
}

static int s_bad;
static void ok(bool good, const char* what)
{
    printf("  %s %s\n", good ? "ok   " : "WRONG", what);
    if (!good) s_bad++;
}

static dsock join(int port)
{
    dsock s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    sockaddr_in a;
    memset(&a, 0, sizeof a);
    a.sin_family = AF_INET;
    a.sin_port = htons((unsigned short)port);
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (connect(s, (const sockaddr*)&a, sizeof a) != 0) { ds_close(s); return DS_BAD; }
    return s;
}
// What comes back in `seconds`, or until the line is closed (closed says which).
static std::string hear(dsock s, double seconds, bool* closed = nullptr)
{
    std::string all;
    const double end = now_s() + seconds;
    if (closed) *closed = false;
    for (double now; (now = now_s()) < end; ) {
        pollfd f;
        f.fd = s; f.events = POLLIN; f.revents = 0;
        if (ds_poll(&f, 1, (int)((end - now) * 1000.0) + 1) <= 0) continue;
        char b[4096];
        const int n = (int)recv(s, b, sizeof b, 0);
        if (n <= 0) { if (closed) *closed = true; break; }
        all.append(b, (size_t)n);
    }
    return all;
}
static std::string ask(int port, const std::string& req, double seconds = 2.0, bool* closed = nullptr)
{
    const dsock s = join(port);
    if (s == DS_BAD) return "no line";
    send(s, req.data(), (int)req.size(), MSG_NOSIGNAL);
    const std::string r = hear(s, seconds, closed);
    ds_close(s);
    return r;
}
static bool is(const std::string& r, const char* status) { return r.compare(0, 9 + strlen(status), std::string("HTTP/1.1 ") + status) == 0; }
static int count(const std::string& r, const char* what)
{
    int n = 0;
    for (size_t at = 0; (at = r.find(what, at)) != std::string::npos; at++) n++;
    return n;
}
static void set(std::string* which, const char* v)
{
    { std::lock_guard<std::mutex> lk(s_mx); *which = v; }
    s_changed("", "", "", nullptr);
}
static void nap(double s) { std::this_thread::sleep_for(std::chrono::milliseconds((int)(s * 1000.0))); }

int main(int argc, char** argv)
{
#ifdef _WIN32
    WSADATA w;
    WSAStartup(MAKEWORD(2, 2), &w);
#endif
    setvbuf(stdout, nullptr, _IONBF, 0);
    s_bind = INADDR_LOOPBACK;
    gt5_dashboard_start();
    nap(0.5);
    if (argc > 1 && !strcmp(argv[1], "serve")) {
        const double end = now_s() + (argc > 2 ? atof(argv[2]) : 30.0);
        s_driving = !(argc > 3 && !strcmp(argv[3], "menu"));
        s_shift = argc > 3 && !strcmp(argv[3], "shift");
        while (now_s() < end) nap(0.1);
        return 0;
    }
    const std::string H = "Host: 192.168.1.5:5599\r\n\r\n";
    const int P = 5599;

    printf("who is answered:\n");
    ok(home(0xC0A80105u) && home(0x0A000001u) && home(0xAC10FFFFu) && home(0xAC1F0001u) && home(0xA9FE0101u) && home(0x7F000001u), "the home network's addresses");
    ok(!home(0x08080808u) && !home(0xAC200001u) && !home(0xAC0F0001u) && !home(0xC0A70101u) && !home(0x64400001u) && !home(0) && !home(~0u), "no others");
    ok(host_ok("192.168.1.5:5505") && host_ok("10.0.0.7") && host_ok("localhost:5505"), "asked for by number");
    ok(!host_ok("evil.example") && !host_ok("192.168.1.5.evil.example") && !host_ok("8.8.8.8:5505") && !host_ok("") && !host_ok("192.168.1.5:x") &&
       !host_ok("192.168.1.5:5505:1") && !host_ok("localhost.evil.example"), "not by a name or a number elsewhere");

    printf("the page:\n");
    bool closed = false;
    std::string r = ask(P, "GET / HTTP/1.1\r\nHost: 127.0.0.1:5599\r\n\r\n", 2.0, &closed);
    const size_t body = r.find("\r\n\r\n");
    ok(is(r, "200") && closed && body != std::string::npos && r.substr(body + 4) == page(), "comes whole");
    ok(page().size() > strlen(kDashboardPage) && page().find("%VIDEO%") == std::string::npos, "with the video that keeps the phone awake");
    ok(r.find("Access-Control") == std::string::npos && r.find("default-src 'none'") != std::string::npos, "no other page may read it");
    ok(count(kDashboardPage, "http://") + count(kDashboardPage, "https://") + count(kDashboardPage, "src=\"") == count(kDashboardPage, "src=\"data:"), "it loads nothing from anywhere");
    ok(is(ask(P, "GET / HTTP/1.1\r\nHost: evil.example\r\n\r\n"), "403"), "a name that points here: no");
    ok(is(ask(P, "GET /s HTTP/1.1\r\n\r\n"), "403"), "no Host: no");
    ok(is(ask(P, "GET / HTTP/1.1\r\nHost: evil.example\r\n" + H), "403"), "two of them: no");
    ok(is(ask(P, "GET /../settings.bat HTTP/1.1\r\n" + H), "404") && is(ask(P, "GET /s?x HTTP/1.1\r\n" + H), "404"), "nothing else is there");
    ok(is(ask(P, "POST / HTTP/1.1\r\n" + H), "405") && is(ask(P, "HEAD / HTTP/1.1\r\n" + H), "405"), "only reading");
    ok(is(ask(P, "\r\n\r\n"), "400") && is(ask(P, "GET\r\nHost: 127.0.0.1\r\n\r\n"), "400") && is(ask(P, "GET / x\r\nHost: 127.0.0.1\r\n\r\n"), "400"), "nonsense");
    ok(ask(P, "GET / HTTP/1.1\r\nX: " + std::string(20000, 'a'), 2.0, &closed).empty() && closed, "a request without an end is cut");
    const double t0 = now_s();
    ok(ask(P, "GET / HT", 8.0, &closed).empty() && closed && now_s() - t0 < 6.5, "one that stops half-way too, after five seconds");

    printf("the car:\n");
    r = ask(P, "GET /s HTTP/1.1\r\n" + H, 2.0, &closed);
    int n = count(r, "data: {\"on\":1,");
    printf("  %d a second\n", n / 2);
    ok(is(r, "200") && !closed && n >= 50 && n <= 63, "30 times a second");
    ok(count(r, "\"R\":8200") == n && count(r, "\"w\":[0.620,0.710,0.280,0.830],\"h\":[118,104,146,82]") == n && count(r, "\"L\":12") == n &&
       count(r, "\"p\":4,\"n\":16") == n && count(r, "\"F\":60.0") == n && r.find("\"u\"") == std::string::npos, "with all of it");
    s_tyres = false;
    { std::lock_guard<std::mutex> lk(s_mx); s_set_unit = "mph"; }
    r = ask(P, "GET /s HTTP/1.1\r\n" + H, 0.5);
    ok(r.find("\"w\"") == std::string::npos && r.find("\"u\":\"mph\"") != std::string::npos, "without what the game doesn't have, with the player's unit");
    s_driving = 0;
    r = ask(P, "GET /s HTTP/1.1\r\n" + H, 3.2, &closed);
    n = count(r, "data: {\"on\":0}");
    ok(!closed && n >= 3 && n <= 5 && count(r, "\"on\":1") == 0, "in the menus one word a second");
    s_driving = 1;
    {
        Gt5CarState st;
        memset(&st, 0xFF, sizeof st);                       // the worst a wrong reading could be
        const std::string j = car_json(st);
        ok(!j.empty() && j.back() == '}' && j.find('\n') == std::string::npos, "nonsense from the game stays one line");
        st = Gt5CarState();
        st.valid = ~0u; st.speed_ms = st.rpm = st.rpm_redline = st.fuel = st.fuel_capacity = 3e38f; st.lap_time_ms = st.last_lap_ms = st.best_lap_ms = ~0u; st.cars = 9;
        for (int i = 0; i < 4; i++) st.tyre_left[i] = st.tyre_heat[i] = -3e38f;
        ok(car_json(st).size() < 640 && car_json(st).back() == '}', "nor does a very long one overflow");
    }

    printf("many phones:\n");
    const dsock slow = join(P);
    std::string q = "GET /s HTTP/1.1\r\n" + H;
    send(slow, q.data(), (int)q.size(), MSG_NOSIGNAL);      // takes nothing from now on
    std::vector<dsock> more;
    for (int i = 0; i < 6; i++) { more.push_back(join(P)); send(more.back(), q.data(), (int)q.size(), MSG_NOSIGNAL); }
    nap(0.3);
    r = ask(P, q, 1.0);
    n = count(r, "data: {\"on\":1,");
    ok(n >= 24, "one that takes nothing holds up no other");
    more.push_back(join(P));
    send(more.back(), q.data(), (int)q.size(), MSG_NOSIGNAL);
    nap(0.2);
    ok(is(ask(P, q, 1.0), "503"), "the ninth is told there's no room");
    ok(is(ask(P, "GET / HTTP/1.1\r\n" + H), "200"), "and the page still comes");
    std::vector<dsock> idle;
    for (int i = 0; i < 40; i++) { const dsock s = join(P); if (s != DS_BAD) idle.push_back(s); }
    nap(0.3);
    r = hear(more[0], 0.5);
    ok(count(r, "data: {\"on\":1,") >= 10, "forty lines that say nothing: the phones go on");
    nap(5.5);
    ok(is(ask(P, "GET / HTTP/1.1\r\n" + H), "200"), "and after five seconds there's room again");
    for (dsock s : idle) ds_close(s);
    for (dsock s : more) ds_close(s);
    ds_close(slow);

    printf("on and off:\n");
    set(&s_set_on, "");
    nap(0.6);
    ok(join(P) == DS_BAD && !s_running && !gt5_dashboard_wanted(), "off: nothing listens, no thread");
    set(&s_set_on, "1");
    nap(0.6);
    ok(is(ask(P, "GET / HTTP/1.1\r\n" + H), "200") && s_wants >= 2, "on again while the game runs");
    for (int i = 0; i < 25; i++) { set(&s_set_on, ""); set(&s_set_on, "1"); }
    nap(0.6);
    ok(is(ask(P, "GET / HTTP/1.1\r\n" + H), "200"), "switched many times in a row");
    set(&s_set_port, "5601");
    nap(0.6);
    ok(is(ask(5601, "GET / HTTP/1.1\r\n" + H), "200") && join(P) == DS_BAD, "another port at once");
    s_bind = INADDR_LOOPBACK;
    int why = 0;
    const dsock other = open_port(5602, &why);
    set(&s_set_port, "5602");
    nap(0.6);
    ok(other != DS_BAD && join(5601) == DS_BAD, "a port another program has");
    ds_close(other);
    nap(5.5);
    ok(is(ask(5602, "GET / HTTP/1.1\r\n" + H), "200"), "taken as soon as it is free");
    set(&s_set_port, "80");
    ok(s_port == 5505, "a port that isn't for programs: 5505");
    set(&s_set_on, "");
    nap(0.5);
    printf(s_bad ? "%d WRONG\n" : "all right\n", s_bad);
    return s_bad != 0;
}
