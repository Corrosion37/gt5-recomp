// The chat's votes from the server to the car (src/gt5_chat.cpp, all of it) without the game and without Twitch: a made-up race here, a
// server on this PC beside it. scripts/tests/test_chat_link.py starts both; the lines this writes tell the server what to do.
//   g++ -std=c++20 test_chat_link.cpp -o test_chat_link -ldl -lpthread     (on Windows also with -DGT5_CHAT_OPENSSL)
//   test_chat_link <port> [libssl of Windows]
#define GT5_CHAT_TEST 1
#include <atomic>
#include <map>
#include <string>
int chat_test_port;
bool chat_test_any;
const char* chat_test_libssl = "";
std::atomic<double> chat_test_ahead{0.0};
#include "../src/gt5_chat.cpp"

static int s_bad;
static void check(bool ok, const char* what)
{
    printf("%s %s\n", ok ? "PASS" : "FAIL", what);
    fflush(stdout);
    if (!ok) s_bad++;
}

// ---- the port around it --------------------------------------------------------------------------------------------
static std::map<std::string, std::string> s_set;
static void (*s_changed)(const char*, const char*, const char*, void*);
static std::string s_notice;
static std::mutex s_notice_m;
static int s_replay = -1;
extern "C" {
unsigned char* vm_base;
volatile long g_gt5_hud_hidden, g_gt5_mirror_view;
volatile unsigned g_gt5_settings_gen;
int gt5_setting_bool(const char* key, int) { return s_set[key] == "1"; }
size_t gt5_setting_str(const char* key, char* b, size_t n) { return (size_t)snprintf(b, n, "%s", s_set[key].c_str()); }
void gt5_settings_on_change(const char*, void (*fn)(const char*, const char*, const char*, void*), void*) { s_changed = fn; }
void gt5_menu_notice(int, const char* en, const char*, unsigned) { std::lock_guard<std::mutex> lk(s_notice_m); s_notice = en; }
void gt5_telemetry_refresh_wants(void) {}
int gt5_ppu_hook_in_build(const char* name, unsigned* addr, int*) { if (addr) *addr = !strcmp(name, "car_mass") ? 0x20000 : 0x21000; return 1; }
int gt5_view_turn_found(void) { return 1; }
int s_career;
int gt5_career_race(void) { return s_career; }
void gt5_view_turn_wanted(void) {}
int rsx_replay_on(void) { return s_replay; }
}
static void set(const char* k, const char* v) { s_set[k] = v; g_gt5_settings_gen = g_gt5_settings_gen + 1; if (!strncmp(k, "GT5_CHAT", 8)) s_changed(k, "", v, nullptr); }
static std::string notice() { std::lock_guard<std::mutex> lk(s_notice_m); std::string s; s.swap(s_notice); return s; }

// ---- the made-up race ----------------------------------------------------------------------------------------------
static const uint32_t kCar = 0x100000, kP = 0x110000, kS = 0x120000, kOther = 0x130000, kP2 = 0x140000;
static Gt5CarState s_st;
static Gt5ChatRace s_race = {kP, 0, 0, 0};
static void put32(uint32_t ea, uint32_t v) { v = __builtin_bswap32(v); memcpy(vm_base + ea, &v, 4); }
static void step(double s = 0.2)
{
    chat_test_ahead = chat_test_ahead + s;
    s_st.lap_time_ms += (uint32_t)(s * 1000.0);
    gt5_chat_update(&s_st, &s_race);
}
static void drive(double s) { for (double t = 0.0; t < s; t += 0.2) step(); }
// Real time for what goes through the network; the race stands still in it, as in a very long picture.
template <class F> static bool until(F f, double s = 30.0)
{
    for (int i = 0; i < (int)(s * 100.0); i++) {
        if (f()) return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
        step(0.0);
    }
    return false;
}
static void tell(const char* what) { printf("DO %s\n", what); fflush(stdout); }
static Gt5ChatShow show() { Gt5ChatShow s; memset(&s, 0, sizeof s); if (!gt5_chat_read(&s)) s.phase = 0; return s; }
static float torque(uint32_t engine, double f)
{
    ppu_context c;
    memset(&c, 0, sizeof c);
    c.fpr[1] = f;
    gt5_hook_engine_torque(&c, 0, 0, engine, 0);
    return (float)c.fpr[1];
}
static float mass(uint32_t car, uint32_t p, float* body)
{
    wrf(p + 0x6B8, 1200.0f); wrf(p + 0x6BC, 1100.0f);
    gt5_hook_car_mass(nullptr, car, 0, 0, 0);
    if (body) *body = rdf(p + 0x6BC);
    return rdf(p + 0x6B8);
}
static bool own()          // the car, the view and the picture as the player has them
{
    return torque(kP + 0x5A0, 200.0) == 200.0f && mass(kCar, kP, nullptr) == 1200.0f && gt5_chat_view_turn() == 0.0f && !g_gt5_hud_hidden && !g_gt5_mirror_view;
}
static bool has(int e)
{
    float body = 0.0f;
    const float t = torque(kP + 0x5A0, 200.0), m = mass(kCar, kP, &body);
    if (torque(kP + 0x5A0, -50.0) != -50.0f || torque(kP2 + 0x5A0, 200.0) != 200.0f || torque(0, 200.0) != 200.0f || mass(kOther, kP2, nullptr) != 1200.0f) return false;
    return t == (e == chat::POWER ? 260.0f : e == chat::SLOW ? 140.0f : 200.0f) && m == (e == chat::HEAVY ? 1500.0f : 1200.0f) &&
           body == (e == chat::HEAVY ? 1400.0f : 1100.0f) && (gt5_chat_view_turn() != 0.0f) == (e == chat::CAMERA) &&
           (g_gt5_hud_hidden != 0) == (e == chat::HUD) && (g_gt5_mirror_view != 0) == (e == chat::MIRROR);
}

int main(int argc, char** argv)
{
    setvbuf(stderr, nullptr, _IONBF, 0);
    chat_test_port = argc > 1 ? atoi(argv[1]) : 0;
    if (argc > 2) chat_test_libssl = argv[2];
    vm_base = (unsigned char*)calloc(1, 1 << 21);
    put32(kCar + 8, kP); put32(kCar + 12, kS); put32(kOther + 8, kP2); put32(kOther + 12, kS);
    put32(0x20000 + 28, 0xD00906B8u); put32(0x20000 + 40, 0xD1A906BCu); put32(0x20000 + 44, 0x4E800020u);     // stfs f0,0x6b8(r9) ...
    s_st.valid = GT5T_CAR | GT5T_LAP | GT5T_POSITION;
    s_st.cars = 8; s_st.lap = 1;

    gt5_chat_start();
    drive(200.0);
    check(!gt5_chat_wanted() && own() && !show().phase, "off: nothing");
    s_set["GT5_CHAT_CHANNEL"] = "not a name!";
    set("GT5_CHAT", "1");
    check(until([] { return notice() == "Chat votes: channel name missing"; }), "no channel's name: said");
    set("GT5_CHAT_CHANNEL", "https://www.twitch.tv/Test_Channel");
    check(until([] { return notice() == "No connection to the chat"; }, 20.0), "a certificate nobody has signed: no connection");
    drive(100.0);
    check(own() && !show().phase, "... and no votes");
    chat_test_any = true;
    chat_test_ahead = chat_test_ahead + 60.0;
    check(until([] { return notice() == "Chat connected"; }, 20.0), "with it taken: connected, in the channel");

    s_st.lap_time_ms = 0;
    drive(6.0);
    Gt5ChatShow s = show();
    check(s.phase == 1 && s.left > 85.0f && s.choice[0] >= 0 && s.choice[2] >= 0 && own(), "a race: three things to choose from");
    tell("vote ann 1"); tell("vote bob 1"); tell("vote cid 3"); tell("say dan what is this about, 2 or 3?");
    check(until([] { const Gt5ChatShow w = show(); return w.votes[0] == 2 && w.votes[2] == 1 && w.votes[1] == 0; }), "three votes from the chat, talk isn't counted");
    tell("pieces eve 3"); tell("me fay 3"); tell("tags gus 3");
    check(until([] { return show().votes[2] == 4; }), "a line in pieces, with /me, with tags");
    tell("junk");
    tell("many 3000 2");
    check(until([] { return show().votes[1] == 3000; }, 30.0), "3000 votes at once, after a line of 40,000 signs");
    tell("ping");
    check(until([] { return true; }), "a ping is answered (the server looks)");
    drive(s.left + 0.4f);
    Gt5ChatShow w = show();
    check(w.phase == 2 && w.effect == s.choice[1] && w.left > 28.0f && has(w.effect), "after 90 seconds: what has the most votes");

    // every one of the six, by voting for one that hasn't been
    unsigned seen = 1u << w.effect, bad = 0;
    int rounds = 0;
    char line[64];
    for (; seen != 63u && rounds < 60; rounds++) {
        while (show().phase != 1 && rounds < 60) step();
        s = show();
        int pick = 0;
        for (int i = 0; i < 3; i++) if (!(seen >> s.choice[i] & 1u)) pick = i;
        snprintf(line, sizeof line, "word ann %s", chat::word(s.choice[pick]));
        tell(line);
        if (!until([pick] { return show().votes[pick] == 1; })) { bad = 99; break; }
        if (!own()) bad++;
        while (show().phase == 1) step();
        w = show();
        if (w.phase != 2 || w.effect != s.choice[pick] || !has(w.effect)) bad++;
        seen |= 1u << w.effect;
        const bool car = chat::kOnCar >> w.effect & 1u;
        if (gt5_chat_car_changed(10000) != (car ? 1 : 0)) bad++;
        // a pause: everything the player's own, and back afterwards
        chat_test_ahead = chat_test_ahead + 1.0;
        gt5_chat_frame();
        if (!own() || show().phase) bad++;
        step(0.05);
        if (!has(w.effect)) bad++;
        drive(31.0);
        if (!own()) bad++;
        drive(12.0);
        if (gt5_chat_car_changed(10000)) bad++;
    }
    snprintf(line, sizeof line, "all six, each with its pause and its end (%d rounds, %u wrong)", rounds, bad);
    check(seen == 63u && !bad, line);

    // where the car or everything stays as it is
    const auto votes_only = [](unsigned may, const char* what) {
        s_st.lap_time_ms = 0;
        step();
        bool ok = true;
        for (int k = 0; k < 8; k++) { while (show().phase != 1) step(); const Gt5ChatShow v = show(); for (int e : v.choice) ok = ok && (e < 0 || (may >> e & 1u)); drive(100.0); }
        check(ok, what);
    };
    s_race.type = 1; votes_only(chat::kOnView, "a time trial: the view only");
    s_race.type = 0; s_race.alone = 1; votes_only(chat::kOnView, "alone on the track: the view only");
    s_race.alone = 0;
    s_career = 1; votes_only(chat::kOnView, "a rival's race or the one-car run: the view only"); s_career = 0;
    set("LD_FRAMEGEN", "1"); votes_only(chat::kOnCar | 1u << chat::HUD | 1u << chat::CAMERA, "with frame generation: no mirror"); set("LD_FRAMEGEN", "");
    const auto win = [&line](int e) {      // e is on
        for (int k = 0; k < 60; k++) {
            while (show().phase != 1) step();
            const Gt5ChatShow v = show();
            for (int i = 0; i < 3; i++)
                if (v.choice[i] == e) {
                    snprintf(line, sizeof line, "vote ann %d", i + 1);
                    tell(line);
                    if (!until([i] { return show().votes[i] == 1; })) break;      // it came too late for this vote: the next one
                    while (show().phase == 1) step();
                    return has(e);
                }
            drive(100.0);
        }
        return false;
    };
    check(win(chat::HUD), "the HUD off");
    g_gt5_hud_hidden = 0; step(); drive(31.0);
    check(own(), "... and on again by the player's own key: it stays");
    check(win(chat::HEAVY), "heavy");
    s_race.online = 1; step();
    check(own() && !show().phase, "a race with other people: nothing, at once");
    drive(300.0);
    check(own() && !show().phase, "... and no votes");
    s_race.online = 0;
    check(win(chat::MIRROR), "mirror");
    s_st.finished = 1; step();
    check(own() && !show().phase, "after the finish: nothing");
    s_st.finished = 0;
    check(win(chat::POWER), "power");
    s_st.lap_time_ms = 0; step();
    check(own() && !show().phase, "a race from the start again: nothing, the votes begin anew");
    check(win(chat::CAMERA), "camera");
    s_replay = 1; step();
    check(own() && !show().phase, "a replay: nothing");
    s_replay = -1;

    // the connection
    check(win(chat::SLOW), "slow");
    tell("bye");
    check(until([] { return !s_there.load(); }) && has(chat::SLOW), "the server hangs up: what is on stays");
    drive(31.0);
    check(own() && !show().phase, "... to its end, and there are no votes");
    chat_test_ahead = chat_test_ahead + 60.0;
    check(until([] { return s_there.load(); }, 20.0), "connected again by itself");
    tell("again");
    check(until([] { return !s_there.load(); }), "the server asks for a new connection");
    chat_test_ahead = chat_test_ahead + 60.0;
    check(until([] { return s_there.load(); }, 20.0), "... and gets it");
    check(win(chat::HUD), "the HUD off once more");
    set("GT5_CHAT", "");
    check(own() && !show().phase && until([] { return !s_there.load(); }), "switched off: nothing, at once, and gone from the channel");
    tell("end");
    printf("%d failed\n", s_bad);
    fflush(stdout);
#ifdef _WIN32
    ExitProcess(s_bad != 0);
#else
    _exit(s_bad != 0);
#endif
}
