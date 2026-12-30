// gt5_party.cpp - Tag, Hide and seek, and Cat and mouse in LAN rooms and online parties (GT5_PARTY=tag, hide or cat). The rules:
// gt5_party.h. The channel between the copies: gt5_room.cpp. What the player sees: menu/gt5_party_ui.cpp.
//
// Where the cars are: each copy sends its own (gt5_telemetry.cpp's read of the player's car, the radar's) under its player's ID, ten
// times a second to one copy only, the judge, which runs the rules for all and says four times a second how it stands. So nobody has to
// find out which car on his track is whose, and everybody sees the same result. The judge is the room's owner; when he doesn't play
// along, the one with the lowest address. The judge's game counts, whatever the others have chosen. Who has chosen nothing plays what
// the room's owner has chosen, as long as he is in his room (GT5_PARTY=off: not).
//
// Log: "[party] ..." when a game starts and which copy judges.
#include "gt5_party.h"

#include <stdio.h>
#include <stdlib.h>

#include <atomic>
#include <map>
#include <mutex>
#include <string>

#include "gt5_telemetry.h"

extern "C" {
void ps3_on_loaded(void (*fn)(void));
size_t gt5_setting_str(const char* key, char* buf, size_t cap);
void gt5_settings_on_change(const char* key, void (*fn)(const char* key, const char* old_value, const char* new_value, void* user), void* user);
int gt5_race_shown(void);                    // gt5_autopilot.cpp
unsigned gt5_race_course(void);              // gt5_telemetry.cpp: 0 not known
int rsx_replay_on(void);                     // rsx_frame_rate.c: 1 a replay
void gt5_telemetry_refresh_wants(void);
void gt5_telemetry_refresh_soon(void);           // the same, asked for from another thread
void gt5_hudlay_hide(const char* key, int on);   // gt5_hud_layout.cpp
}

namespace {

using namespace party;

std::atomic<int> s_game{G_OFF};              // chosen here
std::atomic<int> s_host_game{G_OFF};         // nothing chosen here: the room owner's
std::atomic<bool> s_never{false};            // GT5_PARTY=off

struct Far { Clock clock; };
std::map<uint32_t, Far> s_far;
Judge s_judge;
bool s_judging;
uint32_t s_judge_ip;
double s_told, s_placed, s_heard;
uint16_t s_told_news;
uint8_t s_told_phase;
uint32_t s_echo;                             // the judge's clock in its last word, and when it came
std::vector<uint32_t> s_ours;                // who plays along in this room, ourselves too

std::mutex s_lock;
View s_view;                                 // for the display
std::atomic<bool> s_blind{false};            // no radar, no map

uint32_t ms_of(double t) { return (uint32_t)(uint64_t)(t * 1000.0); }

bool own_place(double t, Place* p)
{
    Gt5CarState st;
    Gt5RadarWorld w;
    p->ms = ms_of(t);
    p->drives = false;
    if (!gt5_car_state_fresh() || !gt5_race_shown() || rsx_replay_on() == 1) return false;
    if (!gt5_car_state_read(&st) || !gt5_radar_world(&w) || t - w.host_time > 0.5) return false;
    for (int i = 0; i < 3; i++) p->car.p[i] = w.me[i];
    if (st.valid & GT5T_VELOCITY) { p->car.v[0] = st.vel[0]; p->car.v[1] = -st.vel[2]; p->car.v[2] = st.vel[1]; }   // gt5_telemetry.cpp: vel = {x, z, -y} of the game's
    p->car.f[0] = w.fwd[0]; p->car.f[1] = w.fwd[1];
    p->car = at_time(p->car, t - w.host_time);
    p->course = (uint16_t)gt5_race_course();
    p->drives = true;
    return true;
}

void show(const State* s, const char* me, double t)
{
    std::lock_guard<std::mutex> g(s_lock);
    if (!s) { s_view = View(); return; }
    if (s->news_no != s_view.s.news_no) s_view.news_at = t;
    s_view.s = *s;
    s_view.at = t;
    s_view.me = -1;
    for (int i = 0; i < s->n; i++) if (!strcmp(s->row[i].name, me)) s_view.me = i;
}

void blind(bool on)
{
    if (s_blind.exchange(on) != on) gt5_hudlay_hide("map", on);
}

void changed(const char*, const char*, const char*, void*)
{
    char b[16];
    gt5_setting_str("GT5_PARTY", b, sizeof b);
    const int g = !strcmp(b, "tag") ? G_TAG : !strcmp(b, "hide") ? G_HIDE : !strcmp(b, "cat") ? G_CAT : G_OFF;
    const bool never = !strcmp(b, "off"), same = s_never.exchange(never) == never;
    if (g || never) s_host_game = G_OFF;
    if (s_game.exchange(g) == g && same) return;
    gt5_telemetry_refresh_wants();
    gt5_room_wake();
}

void loaded()
{
    const char *c = getenv("GT5_COLLECT"), *lan = getenv("GT5_LAN");
    if ((c && atoi(c) != 0) || !lan || !atoi(lan)) { s_never = true; return; }
    gt5_settings_on_change("GT5_PARTY", changed, nullptr);
    changed(nullptr, nullptr, nullptr, nullptr);
    gt5_room_wake();                             // also with nothing chosen: a room's owner may have
}

const int s_registered = (ps3_on_loaded(loaded), 0);

}  // namespace

extern "C" int gt5_party_wanted(void)
{
    const int own = s_game.load(std::memory_order_relaxed);
    return own ? own : s_host_game.load(std::memory_order_relaxed);
}
extern "C" int gt5_party_listens(void) { return s_never.load(std::memory_order_relaxed) ? 0 : 1; }
extern "C" int gt5_party_blind(void) { return s_blind.load(std::memory_order_relaxed) ? 1 : 0; }

int gt5_party_view(party::View* out)
{
    std::lock_guard<std::mutex> g(s_lock);
    if (s_view.at <= 0.0) return 0;
    *out = s_view;
    return 1;
}

// From the room's thread, again and again.
void gt5_party_run(double t, const room::Here& h)
{
    uint32_t room_of = h.in_room, only = 0;                 // a guest whose game keeps no line to the owner: the one room there is
    int rooms = h.host ? 1 : 0;
    for (const room::Other& o : h.others) if (o.host) { rooms++; only = o.ip; }
    if (h.host) only = h.me;
    if (rooms != 1) only = 0;
    if (!room_of) room_of = only;
    int hosts = G_OFF;
    if (!h.host && !s_game.load() && !s_never.load())
        for (const room::Other& o : h.others) if (room_of && o.ip == room_of && o.host && o.party < G_COUNT) hosts = o.party;
    if (s_host_game.exchange(hosts) != hosts) {
        if (hosts) fprintf(stderr, "[party] the room's owner plays a party game: this copy plays along\n");
        gt5_telemetry_refresh_soon();
    }
    const int game = gt5_party_wanted();
    if (!game || !room_of) {
        if (s_judge_ip) { s_judge_ip = 0; s_judging = false; s_far.clear(); s_ours.clear(); show(nullptr, "", t); blind(false); }
        return;
    }
    s_ours.assign(1, h.me);
    uint32_t judge = h.me;
    for (const room::Other& o : h.others) {
        if (!o.party || (o.in_room ? o.in_room : only) != room_of) continue;
        s_ours.push_back(o.ip);
        if (judge != room_of && (o.ip == room_of || __builtin_bswap32(o.ip) < __builtin_bswap32(judge))) judge = o.ip;
    }
    if (judge != s_judge_ip) {
        s_judge_ip = judge;
        s_judging = judge == h.me;
        s_far.clear();
        s_heard = 0.0;
        s_echo = 0;
        s_judge.start((uint8_t)game, ms_of(t));
        show(nullptr, "", t);
        fprintf(stderr, "[party] %s\n", s_judging ? "this copy judges" : "another copy judges");
    }
    Place mine;
    if (s_judging) {
        if (s_judge.s.game != game) s_judge.start((uint8_t)game, ms_of(t));
        s_judge.join(h.me, h.name.c_str());
        for (const room::Other& o : h.others) if (std::find(s_ours.begin(), s_ours.end(), o.ip) != s_ours.end()) s_judge.join(o.ip, o.name.c_str());
        s_judge.only(s_ours);
        own_place(t, &mine);
        s_judge.place(h.me, mine, t);
        s_judge.step(t);
        const State& s = s_judge.s;
        if (t - s_told > 0.25 || s.news_no != s_told_news || s.phase != s_told_phase) {
            s_told = t; s_told_news = s.news_no; s_told_phase = s.phase;
            room::Out o;
            put_state(o, s, ms_of(t));
            if (o.ok) for (uint32_t ip : s_ours) if (ip != h.me) gt5_room_send(o.b, o.n, ip);
        }
        show(&s, h.name.c_str(), t);
    } else {
        const bool drives = own_place(t, &mine);
        if (t - s_placed > (drives ? 0.1 : 1.0)) {
            s_placed = t;
            mine.echo = s_echo;
            mine.held = (uint16_t)std::min(60000.0, std::max(0.0, (t - s_heard) * 1000.0));
            room::Out o;
            put_place(o, mine);
            if (o.ok) gt5_room_send(o.b, o.n, judge);
        }
        if (s_heard > 0.0 && t - s_heard > 6.0) { s_heard = 0.0; s_echo = 0; show(nullptr, "", t); }
    }
    View v;
    blind(gt5_party_view(&v) && v.s.game == G_HIDE && (v.s.phase == HIDING || v.s.phase == RUN) && v.me >= 0);
}

void gt5_party_packet(int type, room::In& in, uint32_t ip, const char* me, double t)
{
    if (type == room::PLACE && s_judging && std::find(s_ours.begin(), s_ours.end(), ip) != s_ours.end()) {
        Place p;
        if (!get_place(in, p)) return;
        const double trip = p.echo ? (double)(int32_t)(ms_of(t) - p.echo) / 1000.0 - p.held / 1000.0 : -1.0;
        s_judge.place(ip, p, s_far[ip].clock.mine(t, p.ms, trip >= 0.0 && trip < 5.0 ? trip : -1.0));
    } else if (type == room::STATE && !s_judging && ip == s_judge_ip && ip) {
        State s;
        uint32_t ms = 0;
        if (!get_state(in, s, &ms)) return;
        s_heard = t;
        s_echo = ms ? ms : 1;
        show(&s, me, t);
    }
}
