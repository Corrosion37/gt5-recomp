// [chat] GT5_CHAT=1 (off by default): the chat of the player's stream on Twitch votes on what happens to them in a race. Three words are
// up for 90 seconds, the one with the most votes is what the next 30 seconds are like:
//
//   power    30 % more torque                   camera   the view turned to the side
//   slow     30 % less                          hud      nothing drawn over the race
//   heavy    300 kg more                        mirror   the world and the steering the other way round
//
// GT5_CHAT_CHANNEL: the name of the channel. Its chat is read as anybody can read it who isn't signed in: no account, no password, and
// nothing is ever written to it. What a line says is looked at for a vote and forgotten; who voted is kept as a number for that round
// only (gt5_chat_votes.h). No line, no viewer's name and no channel's name goes to the log.
//
// Never with other people in the race: not while GT5_LAN is set, not in a race the game itself calls an online one. Power and weight only
// in races against others; in a time trial or a drift trial, with ghosts shared (GT5_GHOSTS) or alone on the track the view only. A lap
// with more or less power or weight is marked in the lap file (changed=1) and doesn't go into a time trial.
//
// The clock runs while the player drives. In a pause, a replay or a menu everything is as the player has it, and goes on afterwards.
//
// The car: two hooks of the build (src/native/ppu_natives.txt). engine_torque is the game's function that works out what an engine
// gives at a speed: its result is changed for the player's car, when the race asks. car_mass writes the car's mass from its weight and
// the fuel left: the kilos are added as if they were fuel.
#include "gt5_chat_net.h"
#include "gt5_chat.h"
#include "gt5_chat_votes.h"

#include <stdlib.h>

#include <atomic>
#include <mutex>
#include <thread>

#include "ppu_context.h"
#ifndef _WIN32
#include <pthread.h>
#endif

extern "C" {
extern unsigned char* vm_base;
extern volatile long g_gt5_hud_hidden;                    // menu/gt5_menu.cpp: the player's own switch (F7)
extern volatile long g_gt5_mirror_view;                   // menu/gt5_menu.cpp: the renderers, the pad and the wheel go by it
extern volatile unsigned g_gt5_settings_gen;
int gt5_setting_bool(const char* key, int if_unset);
size_t gt5_setting_str(const char* key, char* buf, size_t cap);
void gt5_settings_on_change(const char* key, void (*fn)(const char* key, const char* old_value, const char* new_value, void* user), void* user);
void gt5_menu_notice(int slot, const char* en, const char* zh, unsigned ms);
void gt5_telemetry_refresh_wants(void);
int gt5_ppu_hook_in_build(const char* name, unsigned* addr, int* how);     // gt5_carstats.cpp
int gt5_view_turn_found(void);                                              // gt5_cockpit.cpp
void gt5_view_turn_wanted(void);
int gt5_career_race(void);                                                  // gt5_career.cpp
int rsx_replay_on(void);
}

namespace {

#ifdef GT5_CHAT_TEST                                      // linux/test_chat_link.cpp: a server of its own on this PC
const char* server() { return "localhost"; }
int port() { return chat_test_port; }
#else
const char* server() { return "irc.chat.twitch.tv"; }
int port() { return 6697; }
#endif

const float kMore = 1.3f, kLess = 0.7f, kKilos = 300.0f;
const float kTurn = 0.6f;                                 // radians: 34 degrees
const double kStopped = 0.3;                              // seconds without an update of the car: a pause, a menu
const uint32_t kEngineState = 0x5A0;                      // in the physics state (all five releases)

std::atomic<bool> s_on{false}, s_there{false};            // switched on; in the channel
std::atomic<unsigned> s_channel_gen{1};                   // the channel's name changed
bool s_lan, s_ghosts;

std::mutex s_m;                                           // the rounds
chat::Rounds s_rounds{std::random_device{}() * 0x9E3779B97F4A7C15ull ^ (uint64_t)std::chrono::steady_clock::now().time_since_epoch().count()};
double s_last = -1.0;                                     // the last update of the car
int32_t s_lap;
uint32_t s_lap_ms;
int s_applied = -1;                                       // the effect the game has now
bool s_hud_ours;
std::atomic<bool> s_busy{false};                          // s_applied >= 0, for gt5_chat_frame

// What the hooks read, on the game's physics threads.
std::atomic<uint32_t> s_phys{0};
std::atomic<float> s_torque{1.0f}, s_kilos{0.0f}, s_turn{0.0f};
std::atomic<int64_t> s_car_ms{-1};                        // when the car was last not its own

double now_s()
{
    const double t = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
#ifdef GT5_CHAT_TEST
    return t + chat_test_ahead.load();
#else
    return t;
#endif
}

void flag(volatile long* f, long v)
{
#ifdef _WIN32
    InterlockedExchange(f, v);
#else
    __atomic_store_n(f, v, __ATOMIC_SEQ_CST);
#endif
}

// Under s_m. e: the effect the game should have from now on, -1 none.
void apply(int e)
{
    if (e == s_applied) return;
    s_torque.store(e == chat::POWER ? kMore : e == chat::SLOW ? kLess : 1.0f, std::memory_order_relaxed);
    s_kilos.store(e == chat::HEAVY ? kKilos : 0.0f, std::memory_order_relaxed);
    s_turn.store(e == chat::CAMERA ? kTurn : 0.0f, std::memory_order_relaxed);
    if (e == chat::HUD && !g_gt5_hud_hidden) { flag(&g_gt5_hud_hidden, 2); s_hud_ours = true; }   // 2: not the pause screen (gt5_menu.h)
    if (e != chat::HUD && s_hud_ours) { if (g_gt5_hud_hidden) flag(&g_gt5_hud_hidden, 0); s_hud_ours = false; }
    flag(&g_gt5_mirror_view, e == chat::MIRROR ? 1 : 0);
    s_applied = e;
    s_busy.store(e >= 0, std::memory_order_relaxed);
}

unsigned can_now(const Gt5ChatRace& r)
{
    static const bool car = gt5_ppu_hook_in_build("engine_torque", nullptr, nullptr) && gt5_ppu_hook_in_build("car_mass", nullptr, nullptr);
    unsigned can = 0;
    if (gt5_view_turn_found()) can |= 1u << chat::CAMERA;
    // Pictures made between two drawn ones are put together from how things move in the world, which isn't how they move in a mirror.
    static unsigned gen = ~0u;
    static bool made, none;
    if (gen != g_gt5_settings_gen) {
        gen = g_gt5_settings_gen;
        char b[16] = "";
        gt5_setting_str("LD_FRAMEGEN", b, sizeof b);
        made = b[0] && strcmp(b, "0") != 0 && strcmp(b, "replay") != 0;
        gt5_setting_str("GT5_HUD_THEME", b, sizeof b);
        none = strcmp(b, "photo") == 0;                                   // no HUD to take away
    }
    if (!none && (!g_gt5_hud_hidden || s_hud_ours)) can |= 1u << chat::HUD;
    if (!made) can |= 1u << chat::MIRROR;
    if (car && r.phys && r.type == 0 && !r.alone && !s_ghosts && !gt5_career_race()) can |= chat::kOnCar;
    return can;
}

// ---- the chat: a thread of its own ------------------------------------------------------------------------------------

void hear(const std::string& line, const std::string& channel, chat::Link& link, bool* again)
{
    const chat::Line l = chat::parse(line, channel);
    switch (l.kind) {
    case chat::Line::PING:
        link.write("PONG " + std::string(l.text) + "\r\n");
        break;
    case chat::Line::JOINED:
        if (!s_there.exchange(true)) {
            fprintf(stderr, "[chat] connected\n");
            gt5_menu_notice(0, "Chat connected", "聊天已连接", 4000);
        }
        break;
    case chat::Line::AGAIN:
        *again = true;
        break;
    case chat::Line::SAID: {
        std::lock_guard<std::mutex> lk(s_m);
        const chat::Rounds::Show& w = s_rounds.show();
        if (w.phase == chat::Rounds::VOTING) s_rounds.vote(l.who, chat::vote_of(l.text, w.choice));
        break;
    }
    case chat::Line::NONE:
        break;
    }
}

// Until the connection is over, or another channel or none is wanted.
void listen(const std::string& channel, unsigned gen, chat::Link& link)
{
    std::mt19937 rnd(std::random_device{}());
    char hello[120];
    snprintf(hello, sizeof hello, "NICK justinfan%u\r\nJOIN #%s\r\n", (unsigned)(10000u + rnd() % 80000u), channel.c_str());
    if (!link.write(hello)) return;
    std::string in;
    double heard = now_s();
    bool asked = false, again = false, skip = false;
    while (s_on.load() && s_channel_gen.load() == gen && !again) {
        const int k = link.read(in, 500);
        const double now = now_s();
        if (k < 0) return;
        if (k > 0) { heard = now; asked = false; }
        // Quiet for four minutes: is anybody there? The server asks by itself about every five.
        else if (!asked && now - heard > 240.0) { asked = true; if (!link.write("PING :gt5\r\n")) return; }
        else if (now - heard > 270.0) return;
        size_t at = 0;
        for (size_t e; (e = in.find('\n', at)) != std::string::npos; at = e + 1) {
            std::string line = in.substr(at, e - at);
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (!skip) hear(line, channel, link, &again);
            skip = false;
        }
        in.erase(0, at);
        if (in.size() > 16384) { in.clear(); skip = true; }               // no line is that long: the rest of it is left out
    }
}

void chat_thread()
{
#ifndef _WIN32
    sigset_t pipe;                                                        // a server that hangs up: an error, not the end of the game
    sigemptyset(&pipe);
    sigaddset(&pipe, SIGPIPE);
    pthread_sigmask(SIG_BLOCK, &pipe, nullptr);
#endif
    unsigned said = 0;                                                    // the channel's gen a problem was shown for
    int pause = 5;
    for (;;) {
        while (!s_on.load()) std::this_thread::sleep_for(std::chrono::milliseconds(250));
        const unsigned gen = s_channel_gen.load();
        char b[200] = "";
        gt5_setting_str("GT5_CHAT_CHANNEL", b, sizeof b);
        const std::string channel = chat::channel_name(b);
        if (channel.empty()) {
            if (said != gen) {
                said = gen;
                fprintf(stderr, "[chat] %s\n", b[0] ? "that is no channel's name" : "no channel's name yet");
                gt5_menu_notice(0, "Chat votes: channel name missing", "聊天投票：缺少频道名称", 8000);
            }
            while (s_on.load() && s_channel_gen.load() == gen) std::this_thread::sleep_for(std::chrono::milliseconds(250));
            continue;
        }
        const double began = now_s();
        {
            chat::Link link;
#ifdef GT5_CHAT_TEST
            link.any_certificate = chat_test_any;
#endif
            if (link.open(server(), port())) listen(channel, gen, link);
            const bool was = s_there.exchange(false);
            if (s_on.load() && s_channel_gen.load() == gen) {
                fprintf(stderr, "[chat] %s: %s\n", was ? "the connection is over" : "no connection", link.why()[0] ? link.why() : "the server wants a new one");
                if (!was && said != gen) {
                    said = gen;
                    gt5_menu_notice(0, "No connection to the chat", "无法连接聊天", 6000);
                }
                if (was) { said = 0; pause = 5; }
            } else {
                if (was) fprintf(stderr, "[chat] left\n");
                pause = 5;
                continue;
            }
        }
        // Again in 5, 10, 20, 40, 60, 60 ... seconds.
        while (s_on.load() && s_channel_gen.load() == gen && now_s() - began < pause) std::this_thread::sleep_for(std::chrono::milliseconds(250));
        pause = pause * 2 < 60 ? pause * 2 : 60;
    }
}

void refresh()
{
    const bool on = gt5_setting_bool("GT5_CHAT", 0) != 0;
    if (on && s_lan) {
        static bool said;
        if (!said) fprintf(stderr, "[chat] not in LAN play\n");
        said = true;
        return;
    }
    if (on == s_on.load()) return;
    s_on.store(on);
    if (on) {
        gt5_view_turn_wanted();
        static bool started;
        if (!started) { started = true; std::thread(chat_thread).detach(); }
    } else {
        std::lock_guard<std::mutex> lk(s_m);
        s_rounds.reset();
        apply(-1);
    }
}

void setting_changed(const char* key, const char*, const char*, void*)
{
    if (strcmp(key, "GT5_CHAT") != 0) { s_channel_gen.fetch_add(1); return; }
    refresh();
    gt5_telemetry_refresh_wants();
}

uint32_t rd32(uint32_t ea) { uint32_t v; memcpy(&v, vm_base + ea, 4); return __builtin_bswap32(v); }
float rdf(uint32_t ea) { const uint32_t v = rd32(ea); float f; memcpy(&f, &v, 4); return f; }
void wrf(uint32_t ea, float f) { uint32_t v; memcpy(&v, &f, 4); v = __builtin_bswap32(v); memcpy(vm_base + ea, &v, 4); }

}  // namespace

extern "C" void gt5_chat_start(void)
{
    const char* e = getenv("GT5_LAN");
    s_lan = e && atoi(e) != 0;
    e = getenv("GT5_GHOSTS");
    s_ghosts = e && atoi(e) != 0;
    gt5_settings_on_change("GT5_CHAT", setting_changed, nullptr);
    gt5_settings_on_change("GT5_CHAT_CHANNEL", setting_changed, nullptr);
    refresh();
}

extern "C" int gt5_chat_wanted(void) { return s_on.load(std::memory_order_relaxed) ? 1 : 0; }

extern "C" void gt5_chat_update(const Gt5CarState* st, const Gt5ChatRace* r)
{
    if (!s_on.load(std::memory_order_relaxed)) return;
    const double now = now_s();
    std::lock_guard<std::mutex> lk(s_m);
    if (r->online || rsx_replay_on() == 1 || st->finished) {
        s_rounds.reset();
        s_last = -1.0;
        apply(-1);
        return;
    }
    // Another race, or this one from the start: the lap or its time is behind where it was. (A lap's time starts again with the next.)
    if (st->valid & GT5T_LAP) {
        if (st->lap < s_lap || (st->lap == s_lap && st->lap_time_ms + 1000 < s_lap_ms)) s_rounds.reset();
        s_lap = st->lap;
        s_lap_ms = st->lap_time_ms;
    }
    const double dt = s_last >= 0.0 && now - s_last < kStopped ? now - s_last : 0.0;
    s_last = now;
    s_phys.store(r->phys, std::memory_order_relaxed);
    const unsigned can = can_now(*r);
    const chat::Rounds::Show& w = s_rounds.show();
    // Without a connection what runs ends, and no voting begins.
    if ((s_there.load() || w.phase == chat::Rounds::RUNNING) && s_rounds.drive(dt, can)) {
        if (w.phase == chat::Rounds::RUNNING && w.effect >= 0) fprintf(stderr, "[chat] %s\n", chat::word(w.effect));
    }
    apply(w.phase == chat::Rounds::RUNNING ? w.effect : -1);
    if (s_applied >= 0 && (chat::kOnCar >> s_applied & 1u)) s_car_ms.store((int64_t)(now * 1000.0), std::memory_order_relaxed);
}

extern "C" void gt5_chat_frame(void)
{
    if (!s_busy.load(std::memory_order_relaxed)) return;
    std::lock_guard<std::mutex> lk(s_m);
    if (now_s() - s_last > kStopped) apply(-1);                           // the next update has it back
}

extern "C" int gt5_chat_read(Gt5ChatShow* out)
{
    if (!s_on.load(std::memory_order_relaxed)) return 0;
    std::lock_guard<std::mutex> lk(s_m);
    if (now_s() - s_last > kStopped) return 0;
    const chat::Rounds::Show& w = s_rounds.show();
    if (w.phase == chat::Rounds::RUNNING ? w.effect < 0 : w.phase != chat::Rounds::VOTING || !s_there.load()) return 0;
    out->phase = w.phase;
    for (int i = 0; i < 3; i++) { out->choice[i] = w.choice[i]; out->votes[i] = w.votes[i]; }
    out->effect = w.effect;
    out->left = (float)w.left;
    return 1;
}

extern "C" int gt5_chat_car_changed(uint32_t ms)
{
    const int64_t at = s_car_ms.load(std::memory_order_relaxed);
    return at >= 0 && (int64_t)(now_s() * 1000.0) - at <= (int64_t)ms + 1000 ? 1 : 0;
}

extern "C" float gt5_chat_view_turn(void) { return s_turn.load(std::memory_order_relaxed); }

// What an engine gives (r5: whose, 0 or a place of the caller's when it is only asked): the torque in f1.
extern "C" void gt5_hook_engine_torque(ppu_context* ctx, uint64_t, uint64_t, uint64_t r5, uint64_t)
{
    const float k = s_torque.load(std::memory_order_relaxed);
    if (k == 1.0f) return;
    const uint32_t p = s_phys.load(std::memory_order_relaxed);
    if (!p || (uint32_t)r5 != p + kEngineState) return;
    if (ctx->fpr[1] > 0.0) ctx->fpr[1] = (double)(float)(ctx->fpr[1] * k);      // the engine's braking stays
}

// The car's mass and the body's (r3: the car), as they have just been written.
extern "C" void gt5_hook_car_mass(ppu_context*, uint64_t r3, uint64_t, uint64_t, uint64_t)
{
    const float kg = s_kilos.load(std::memory_order_relaxed);
    if (kg == 0.0f) return;
    const uint32_t car = (uint32_t)r3, p = s_phys.load(std::memory_order_relaxed);
    if (!p || !car || rd32(car + 8) != p) return;
    // Where they lie: +0x6B8 and +0x6BC in 1.00 and 2.01, four further on in 2.11 and 2.17. The function's own first store says it.
    static const uint32_t first = [] {
        unsigned at = 0;
        if (!gt5_ppu_hook_in_build("car_mass", &at, nullptr) || !at) return 0u;
        for (uint32_t i = 0; i < 12; i++) {
            const uint32_t w = rd32(at + 4 * i);
            if (w >> 26 == 52) return (w & 0xFFFF) == 0x6B8 || (w & 0xFFFF) == 0x6BC ? w & 0xFFFF : 0u;       // stfs
        }
        return 0u;
    }();
    if (!first) return;
    for (uint32_t ea = p + first; ea <= p + first + 4; ea += 4) {
        const float m = rdf(ea);
        if (m > 50.0f && m < 20000.0f) wrf(ea, m + kg);
    }
}
