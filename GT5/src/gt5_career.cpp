// gt5_career.cpp -- the career races: rivals to beat one after the other, a run of ten races with one car, the Nurburgring in traffic.
//
// They stand behind the game's own races of the first A-Spec event (Sunday Cup, textdata\gt5\aspec_race\r101.xml, open from level 0).
// scripts\career_race.py writes them, one <event> a file (career\<kind>\<step>.xml), and says in career\events.txt which kinds are on.
// As the game loads that event, the next race of each kind goes in behind its own (gt5_modfiles.cpp hands the longer text over, in
// memory asked of the game). The page shows as many races as the text has; a result of a race its table has no row for is not kept
// (its SQL is an UPDATE), so the game's own races, medals and prizes stay as they are.
//
// Who won: the race's status as gt5_telemetry.cpp reads it. A race of ours is known by its mark (gt5_career.h), and its start and its
// end go to career\results.txt: the next race follows from that log alone, here and in the launcher.
// A replay is not a race, and a race the autopilot drove in is not won.
//
// Nothing of this happens without career\events.txt.
#include <stdint.h>
#include <stdio.h>
#include <sys/stat.h>
#include <time.h>

#include <atomic>
#include <mutex>
#include <string>
#include <thread>

#ifdef _WIN32
#include <direct.h>
#endif

#include "gt5_career.h"
#include "gt5_telemetry.h"

extern "C" int rsx_replay_on(void);                                  // rsx_frame_rate.c: 1 a replay, 0 not, -1 can't tell
extern "C" int gt5_autopilot_state(void);                            // gt5_autopilot.cpp: 2 = the AI drives the player's car
extern "C" int gt5_telemetry_race_found(void);
extern "C" void gt5_telemetry_refresh_soon(void);
extern "C" int gt5_race_hands(void);                                 // ... : 1 the player has the car, 0 not, -1 not known
extern "C" void gt5_menu_notice(int id, const char* en, const char* zh, unsigned ms);   // runtime/settings/gt5_menu.h
extern "C" int gt5_race_look(Gt5CarState* out, uint32_t times[2]);   // gt5_telemetry.cpp

namespace {

std::atomic<int> s_on{-1};                       // -1 not looked yet
std::mutex s_file_mx;

long long session()
{
    static const long long t = (long long)time(nullptr);
    return t;
}

std::string slurp(const std::string& path, size_t most)
{
    std::string out;
    FILE* f = fopen(path.c_str(), "rb");
    if (!f) return out;
    char b[4096];
    size_t n;
    while ((n = fread(b, 1, sizeof b, f)) > 0 && out.size() < most) out.append(b, n);
    fclose(f);
    return out.size() < most ? out : "";
}

void write_line(const std::string& line)
{
    std::lock_guard<std::mutex> lk(s_file_mx);
#ifdef _WIN32
    _mkdir("career");
#else
    mkdir("career", 0755);
#endif
    FILE* f = fopen("career/results.txt", "ab");
    if (f) { fputs(line.c_str(), f); fclose(f); }
    else fprintf(stderr, "[career] career\\results.txt can't be written: this race doesn't count\n");
}

std::string stamp()
{
    const time_t now = time(nullptr);
    struct tm g;
#ifdef _WIN32
    gmtime_s(&g, &now);
#else
    gmtime_r(&now, &g);
#endif
    char b[40];
    snprintf(b, sizeof b, "%04d-%02d-%02dT%02d:%02d:%02dZ", g.tm_year + 1900, g.tm_mon + 1, g.tm_mday, g.tm_hour, g.tm_min, g.tm_sec);
    return b;
}

// What the rival says, or how the run stands (career\<kind>\say.txt): a card of its own (\1 before it, \2 after the race: ui_build_notices).
void say(const career::Mark& m, const char* when, unsigned ms)
{
    const std::string t = career::say(slurp((std::string("career/") + career::name_of(m.kind) + "/say.txt").c_str(), 1 << 16), m.step, when);
    if (t.empty()) return;
    const std::string card = (when[0] == 's' ? "\1" : "\2") + t;
    gt5_menu_notice(3 /* GT5_NOTICE_SPOKEN: "Highlights saved" comes at the same time */, card.c_str(), card.c_str(), ms);
}

}  // namespace

// Whether the race's status has to be read (gt5_telemetry.cpp asks as it starts, and again once a race of ours was handed over).
extern "C" int gt5_career_wanted(void)
{
    if (s_on.load() < 0) { session(); s_on.store(career::series(slurp("career/events.txt", 1 << 16)).empty() ? 0 : 1); }
    return s_on.load() > 0 ? 1 : 0;
}

// Whether there is anything at all (gt5_modfiles.cpp asks at each file the game loads whole).
extern "C" int gt5_career_there(void)
{
    struct stat st;
    return stat("career/events.txt", &st) == 0 && st.st_size > 0 ? 1 : 0;
}

// The races to put behind the game's own, now.
std::string gt5_career_races()
{
    if (!gt5_telemetry_race_found()) return "";                      // Asia 2.01: nobody could say who won
    std::string text;
    {
        std::lock_guard<std::mutex> lk(s_file_mx);
        const std::string results = slurp("career/results.txt", 8 << 20);
        for (const career::Series& s : career::series(slurp("career/events.txt", 1 << 16))) {
            const int step = career::next(s, results, session());
            if (!step) continue;
            char path[64];
            snprintf(path, sizeof path, "career/%s/%02d.xml", career::name_of(s.kind), step);
            const std::string e = slurp(path, 1 << 18);
            if (e.find("<event>") == std::string::npos || e.find("</event>") == std::string::npos) {
                fprintf(stderr, "[career] %s isn't there: no race\n", path);
                continue;
            }
            text += e;
            fprintf(stderr, "[career] %s %d: race %d of %d is in the first A-Spec event\n", career::name_of(s.kind), s.gen, step, s.steps);
        }
    }
    if (!text.empty() && s_on.exchange(1) != 1) gt5_telemetry_refresh_soon();
    return text;
}

// Whether the race under way is one of ours (gt5_chat.cpp: a viewer's vote doesn't win it). Any thread.
static std::atomic<bool> s_ours{false};
extern "C" int gt5_career_race(void) { return s_ours.load(std::memory_order_relaxed) ? 1 : 0; }

// Once an update of the race, on its thread.
extern "C" void gt5_career_poll(void)
{
    static career::Drive drive;
    if (s_on.load(std::memory_order_relaxed) <= 0) return;
    Gt5CarState st;
    uint32_t times[2] = {0, 0};
    career::Mark m;
    const bool ours = gt5_race_look(&st, times) && career::unpack(times[0], times[1], &m);
    s_ours.store(ours, std::memory_order_relaxed);
    if (!ours) return;
    if (rsx_replay_on() == 1) { drive = career::Drive(); return; }
    career::Look l;
    l.lap = st.lap; l.lap_ms = st.lap_time_ms; l.finished = st.finished != 0; l.ai = gt5_autopilot_state() == 2;
    l.hands = gt5_race_hands() != 0;
    l.pos = (st.valid & GT5T_POSITION) ? st.position : 0;
    const career::Drive::Said said = drive.look(career::key(m), l);
    if (said == career::Drive::NOTHING) return;
    char b[200];
    int n = snprintf(b, sizeof b, "%s\t%s\t%d\t%d\t%s\ts=%lld", stamp().c_str(), career::name_of(m.kind), m.gen, m.step,
                     said == career::Drive::BEGAN ? "start" : "end", session());
    if (said == career::Drive::ENDED)
        n += snprintf(b + n, sizeof b - n, "\tpos=%d\tcars=%d\tms=%u%s", drive.pos, st.cars, st.total_time_ms, drive.ai ? "\tai=1" : "");
    snprintf(b + n, sizeof b - n, "\r\n");
    if (said == career::Drive::ENDED)
        fprintf(stderr, "[career] %s, race %d: finished %d of %d%s\n", career::name_of(m.kind), m.step, drive.pos, st.cars, drive.ai ? " (the autopilot drove)" : "");
    const char* when = said == career::Drive::BEGAN ? "start" : drive.pos == 1 && !drive.ai ? "won" : "lost";
    std::thread([line = std::string(b), m, when] { write_line(line); say(m, when, when[0] == 's' ? 6000 : 8000); }).detach();
}
