// [highlights] GT5_HIGHLIGHTS=1 (off by default): after a race its best moments are short videos in screenshots\clips, five at
// most: overtakes, close fights, contacts, the fastest corner, the finish.
//
// What is a moment, and which are the best: gt5_moments.h, from what gt5_telemetry.cpp reads of the race. This file is between it
// and the video recorder (menu/gt5_rec_dx12.cpp):
//   - while the player races against others the recorder runs as a ring: the picture as the window gets it (the port's own displays
//     left out), at most 1080 lines and 60 a second, compressed by the graphics card's own encoder, the last 28 seconds in memory.
//     A smaller card, a shared one or a processor with few threads: 720 lines, 30 a second. Nothing goes to the disk;
//   - a moment that is over is cut out of it, into screenshots\clips\.work. Only the best five stay;
//   - after the finish they become MP4 files, by a thread of its own. Nothing is encoded a second time.
// A video the player records himself goes first: the moments are then cut out of that, once it is finished.
// A race that is begun again leaves none. A race left before its end leaves what it had.
//
// screenshots\clips\clips.txt has a line for each, for the launcher's list: <file>\tcourse=<code>\tplace=<the player's then>
// (course and place only when known; the code is the save's t_course_data's, as in laps\laps.txt).
//
// Log: "[highlights] ...": a race's clips, and what went wrong.
#include "gt5_highlights.h"

#include <windows.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <deque>
#include <filesystem>
#include <mutex>
#include <string>
#include <system_error>
#include <thread>
#include <vector>

#include "gt5_moments.h"
#include "menu/gt5_rec_dx12.h"

extern "C" int gt5_setting_bool(const char* key, int if_unset);
extern "C" void gt5_settings_on_change(const char* key,
                                       void (*fn)(const char* key, const char* old_value, const char* new_value, void* user),
                                       void* user);
extern "C" void gt5_telemetry_refresh_wants(void);
extern "C" int gt5_telemetry_race_found(void);
extern "C" int gt5_race_cars(void);                       // gt5_telemetry.cpp: the cars of the race there is, 0 = none known
extern "C" int rsx_replay_on(void);
extern "C" int gt5_race_hands(void);                      // gt5_autopilot.cpp: 1 the player has the car, 0 not, -1 not known
extern "C" int rsx_card_known(char* name, size_t n, unsigned* own_mb, int* shared);
extern "C" void gt5_menu_notice(int slot, const char* en, const char* zh, unsigned ms);
namespace gt5m { void core_shot_folder(wchar_t* out, size_t n); }

namespace {

namespace fs = std::filesystem;

struct Kept {
    moments::Clip c;
    unsigned id = 0;
    bool answered = false, ok = false;
    std::wstring file;                                    // the piece, or the player's own video
    double from = 0.0, to = 0.0;
    unsigned session = 0;                                 // the recording it comes from
};
struct Race { std::vector<Kept> k; std::wstring stamp; unsigned course = 0; };
struct Ask { double a, b; unsigned id; };

std::atomic<bool> s_on{false};
std::mutex s_m;
moments::Watch s_watch;
std::vector<Kept> s_kept;
unsigned s_id;
double s_seen = -1.0;                                     // the last update, by the PC's clock
unsigned s_course;                                        // the race's track
std::atomic<bool> s_racing{false};                           // a race is being watched, or its last clips are being cut
double s_own = 0.0, s_base = 0.0;                         // the watch's time goes on over several recordings: s_base + the recorder's clock
unsigned s_session;
fs::path s_folder, s_work;

bool s_started;                                           // the finisher runs
std::condition_variable s_cv;
std::deque<Race> s_jobs;
bool s_quit, s_busy;

double now_s()
{
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

void remove_file(const std::wstring& f)
{
    std::error_code ec;
    if (!f.empty()) fs::remove(f, ec);
}

void folders()
{
    if (!s_folder.empty()) return;
    wchar_t b[520];
    gt5m::core_shot_folder(b, 520);
    std::error_code ec;
    s_folder = fs::absolute(fs::path(b) / L"clips", ec);
    if (ec || s_folder.empty()) s_folder = fs::path(b) / L"clips";
    s_work = s_folder / L".work";
    fs::remove_all(s_work, ec);                           // what a game that was ended left there
    fs::create_directories(s_work, ec);
    SetFileAttributesW(s_work.c_str(), FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_DIRECTORY);
}

// ---- after the race ----------------------------------------------------------------------------------------------------

// A line for the launcher's list. The file starts over when it is long: a clip without its line only has no track there.
void note(const wchar_t* name, const Race& race, const moments::Clip& c)
{
    const fs::path f = s_folder / L"clips.txt";
    std::error_code ec;
    const auto size = fs::file_size(f, ec);
    FILE* o = _wfopen(f.c_str(), !ec && size > 256 * 1024 ? L"wb" : L"ab");
    if (!o) return;
    fprintf(o, "%ls", name);
    if (race.course) fprintf(o, "\tcourse=%llu", (41ull << 32) | race.course);
    if (c.place > 0) fprintf(o, "\tplace=%d", c.place);
    fputs("\r\n", o);
    fclose(o);
}

void finish_race(Race& race)
{
    std::sort(race.k.begin(), race.k.end(), [](const Kept& x, const Kept& y) { return x.c.a < y.c.a; });
    int done = 0, n = 0;
    std::string kinds;
    for (const Kept& k : race.k) {
        if (!k.ok) continue;
        const bool film = k.to > 0.0;
        while (film && gt5rec::session() == k.session && (gt5rec::running() || gt5rec::saving())) {
            std::unique_lock<std::mutex> lk(s_m);
            if (s_quit) break;                            // (the recorder has ended before that: gt5_highlights_shutdown)
            s_cv.wait_for(lk, std::chrono::seconds(1));
        }
        n++;
        wchar_t name[120];
        const char* const kind = moments::kind_name(k.c.kind);
        swprintf(name, 120, L"%ls_%d_%hs.mp4", race.stamp.c_str(), n, kind);
        const fs::path part = s_work / name, out = s_folder / name;
        std::error_code ec;
        bool ok = gt5rec::copy_piece(k.file.c_str(), k.from, k.to, part.c_str());
        if (ok) {
            fs::rename(part, out, ec);
            ok = !ec;
        }
        if (!film) remove_file(k.file);
        if (!ok) { fprintf(stderr, "[highlights] a clip (%s) could not be written\n", kind); continue; }
        done++;
        note(name, race, k.c);
        kinds += (kinds.empty() ? "" : ", ") + std::string(kind);
    }
    if (done) {
        fprintf(stderr, "[highlights] %d clip(s) of this race: %s\n", done, kinds.c_str());
        gt5_menu_notice(2 /* GT5_NOTICE_HUD */, "Highlights saved", "精彩片段已保存", 5000);
    }
}

void finisher()
{
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_LOWEST);
    for (;;) {
        Race race;
        {
            std::unique_lock<std::mutex> lk(s_m);
            s_busy = false;
            s_cv.notify_all();                            // (gt5_highlights_shutdown)
            s_cv.wait(lk, [] { return s_quit || !s_jobs.empty(); });
            if (s_jobs.empty()) return;
            race = std::move(s_jobs.front());
            s_jobs.pop_front();
            s_busy = true;
        }
        try { finish_race(race); } catch (...) { fprintf(stderr, "[highlights] this race's clips could not be written\n"); }
    }
}

// ---- during the race ---------------------------------------------------------------------------------------------------

// Under s_m from here on; what is to be cut goes into ask, and to the recorder once s_m is free (its answer may come at once).
void drop(size_t i)
{
    if (s_kept[i].answered && s_kept[i].to <= 0.0) remove_file(s_kept[i].file);
    s_kept.erase(s_kept.begin() + (long long)i);           // not answered yet: the answer finds nobody and removes the file
}

void keep(const std::vector<moments::Clip>& clips, std::vector<Ask>& ask)
{
    for (const moments::Clip& c : clips) {
        moments::Clip have[moments::kKeep];
        const int n = (int)s_kept.size();
        for (int i = 0; i < n; i++) have[i] = s_kept[(size_t)i].c;
        const int at = moments::place_for(have, n, c);
        if (at < 0) continue;
        double a = c.a - s_base;
        const double b = c.b - s_base;
        if (b < 1.0) continue;                            // of a recording that has ended
        if (a < 0.0) a = 0.0;
        if (at < n) drop((size_t)at);
        Kept k;
        k.c = c;
        k.id = ++s_id;
        s_kept.push_back(k);
        ask.push_back(Ask{a, b, k.id});
    }
}

void throw_away()
{
    while (!s_kept.empty()) drop(s_kept.size() - 1);
}

void send(const std::vector<Ask>& ask)
{
    for (const Ask& a : ask) gt5rec::cut(a.a, a.b, a.id);
}

// The recorder's clock as the watch's; below 0: nothing is recorded now.
double own_time()
{
    const double c = gt5rec::clock();
    if (c < 0.0) return -1.0;
    const unsigned n = gt5rec::session();
    if (n != s_session) { s_session = n; s_base = s_own + 10.0; }
    const double t = s_base + c;
    if (t > s_own) s_own = t;
    return t;
}

// The race is over and every clip has been cut: the finisher's from here.
void close_race()
{
    for (const Kept& k : s_kept) if (!k.answered) return;
    s_racing = false;
    for (size_t i = 0; i < s_kept.size(); i++) {          // the fastest corner in the middle of an overtake: once is enough
        if (s_kept[i].c.kind != moments::CORNER) continue;
        bool same = false;
        for (size_t j = 0; j < s_kept.size(); j++) same = same || (j != i && s_kept[j].ok && moments::twice(s_kept[i].c, s_kept[j].c));
        if (same) { drop(i); break; }
    }
    if (s_kept.empty()) return;
    Race race;
    SYSTEMTIME t;
    GetLocalTime(&t);
    wchar_t b[48];
    swprintf(b, 48, L"%04u-%02u-%02u_%02u-%02u-%02u", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
    race.stamp = b;
    race.course = s_course;
    race.k.swap(s_kept);
    s_jobs.push_back(std::move(race));
    if (!s_started) { s_started = true; std::thread(finisher).detach(); }
    s_cv.notify_all();
}

// The recorder's answer, from a thread of its own.
void piece(const gt5rec::Piece& p)
{
    std::lock_guard<std::mutex> lk(s_m);
    for (Kept& k : s_kept) {
        if (k.id != p.id) continue;
        k.answered = true;
        k.ok = p.ok;
        k.file = p.file;
        k.from = p.from;
        k.to = p.to;
        k.session = s_session;
        return;
    }
    if (p.ok && p.to <= 0.0) remove_file(p.file);
}

void read_setting(const char*, const char*, const char*, void*)
{
    const bool on = gt5_telemetry_race_found() && gt5_setting_bool("GT5_HIGHLIGHTS", 0) != 0;
    if (s_on.exchange(on) == on) return;
    gt5_telemetry_refresh_wants();
}

}  // namespace

extern "C" void gt5_highlights_start(void)
{
    gt5rec::on_piece(piece);
    gt5_settings_on_change("GT5_HIGHLIGHTS", read_setting, nullptr);
    if (gt5_setting_bool("GT5_HIGHLIGHTS", 0) && !gt5_telemetry_race_found())
        fprintf(stderr, "[highlights] GT5_HIGHLIGHTS is set, but the race's order can't be read in this executable: no clips\n");
    read_setting(nullptr, nullptr, nullptr, nullptr);
}

extern "C" int gt5_highlights_wanted(void) { return s_on.load(std::memory_order_relaxed) ? 1 : 0; }

extern "C" void gt5_highlights_update(const Gt5CarState* st, const int* order, int n, const float* away_m, unsigned course)
{
    if (!s_on.load(std::memory_order_relaxed) || n < 2 || rsx_replay_on() == 1) return;
    std::vector<Ask> ask;
    {
        std::lock_guard<std::mutex> lk(s_m);
        s_seen = now_s();
        const double t = own_time();
        moments::Now w;
        w.t = t;
        w.n = n; w.me = st->entry_index; w.order = order; w.away = away_m;
        w.place = (st->valid & GT5T_POSITION) ? st->position : 0;
        w.speed = st->speed_ms;
        w.vel_ok = (st->valid & GT5T_VELOCITY) != 0;
        for (int i = 0; i < 3; i++) w.vel[i] = st->vel[i];
        w.lat_g = st->lat_g;
        w.lap = st->lap;
        w.laps = (st->valid & GT5T_LAPS_TOTAL) ? st->laps_total : 0;
        w.lap_ms = st->lap_time_ms; w.last_ms = st->last_lap_ms; w.best_ms = st->best_lap_ms; w.total_ms = st->total_time_ms;
        w.finished = st->finished != 0;
        if (s_watch.another(w)) s_watch = moments::Watch();
        // A race begins with the car in the player's hands: behind the pages before and after one the game's AI drives round.
        if (s_watch.state() == moments::Watch::NONE && gt5_race_hands() == 0) return;
        if (t < 0.0) return;                              // nothing is recorded yet
        std::vector<moments::Clip> clips;
        s_watch.feed(w, clips);
        if (s_watch.restarted()) { throw_away(); clips.clear(); }
        if (s_watch.state() == moments::Watch::RACE) {
            if (!s_racing) s_course = 0;
            s_racing = true;
            if (course) s_course = course;
        }
        keep(clips, ask);
    }
    send(ask);
}

extern "C" int gt5_highlights_ring(void)
{
    if (!s_on.load(std::memory_order_relaxed) && !s_racing) return 0;
    if (gt5rec::ring_failed() && !gt5rec::running()) {
        static bool said;
        if (!said) {
            said = true;
            gt5_menu_notice(2, "No highlights: this graphics card can't record", "无精彩片段：此显卡无法录像", 6000);
        }
        if (!s_racing) return 0;
    }
    std::vector<Ask> ask;
    int want = 0;
    {
        std::lock_guard<std::mutex> lk(s_m);
        const double now = now_s(), quiet = s_seen < 0.0 ? 1e9 : now - s_seen;
        if (!s_racing) want = quiet < 2.0 && s_watch.state() != moments::Watch::OVER;      // a race has begun
        else {
            std::vector<moments::Clip> clips;
            const double t = own_time();
            if (s_watch.state() == moments::Watch::RACE &&
                (!s_on.load() || quiet > 45.0 || (quiet > 4.0 && gt5_race_cars() == 0) || (quiet > 1.0 && rsx_replay_on() == 1))) {
                const bool brief = s_watch.length() < 90.0;
                s_watch.gone(clips);
                if (brief && s_watch.state() != moments::Watch::OVER) { throw_away(); clips.clear(); }     // hardly begun: begun again, most likely
            } else if (t >= 0.0) s_watch.tick(t, clips);
            keep(clips, ask);
            const bool over = s_watch.state() != moments::Watch::RACE;
            if (over && ask.empty() && !s_watch.pending()) close_race();
            want = s_racing ? 1 : 0;
        }
    }
    send(ask);
    return want;
}

extern "C" int gt5_highlights_ring_start(void)
{
    static double next;
    const double now = now_s();
    if (now < next) return 0;                             // (the last one is still being ended, or it can't start)
    next = now + 0.25;
    folders();
    char card[160];
    unsigned mb = 0;
    int shared = 1;
    const bool strong = rsx_card_known(card, sizeof card, &mb, &shared) && !shared && mb >= 5500 && std::thread::hardware_concurrency() >= 12;
    return gt5rec::start_ring(s_work.c_str(), strong ? 60 : 30, strong ? 1080 : 720) ? 1 : 0;
}

extern "C" void gt5_highlights_flush(void)
{
    std::vector<Ask> ask;
    {
        std::lock_guard<std::mutex> lk(s_m);
        if (!s_racing) return;
        std::vector<moments::Clip> clips;
        s_watch.stop_here(clips);
        keep(clips, ask);
    }
    send(ask);
}

extern "C" void gt5_highlights_shutdown(void)
{
    {
        std::unique_lock<std::mutex> lk(s_m);
        s_on.store(false);
        if (s_racing) {                                   // the game is closed in the middle of a race
            for (size_t i = s_kept.size(); i-- > 0;) if (!s_kept[i].answered) drop(i);
            close_race();
        }
        s_quit = true;
        s_cv.notify_all();
        if (s_started) s_cv.wait_for(lk, std::chrono::seconds(12), [] { return s_jobs.empty() && !s_busy; });
    }
}
