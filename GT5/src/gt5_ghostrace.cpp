// gt5_ghostrace.cpp - "Race the ghosts" (GT5_GHOST_RACE=1): up to seven ghost laps drive along with the player.
//
// The game itself can show two ghosts, the player's own best lap and one that was loaded, and only in Time Trial: it has three
// places for a ghost's lap (GTRaceReplay::GhostReplayControl) and a race has room for two such entries. This one asks nothing of the
// game. The laps are files in GT5\ghostrace (scripts/ghosts.py puts them there from the save, a .gt5ghost file or a share code),
// read here with a reader of our own (gt5_replay_read.h), and the cars are drawn over the finished picture by the port's own
// displays. Nothing in the game's memory is written, and nothing can be touched or slowed down by a ghost. So it works in every
// mode with a lap clock: Time Trial, practice, a race.
//
// What it needs from the game, all of it read elsewhere already:
//   * the lap clock, the track's code and the player's place: gt5_telemetry.cpp, with each step of the race. The car's physics has
//     z up; the race's world, which replays and cameras use, is (x, z, -y) of it, as for the velocity there;
//   * the camera of each picture: gt5_freecam.cpp's wrappers of the race view's view and projection, after everything that changes
//     them (free camera, cockpit settings).
// The game's thread is a picture or more ahead of the one on the screen. Each camera is kept with its picture's number (cellGcmSys.c:
// pictures prepared, pictures flipped to), and what is drawn over a picture uses the camera that picture was made with.
//
// Not hidden behind hills and walls: the finished picture has no depth any more. They fade with the distance instead.
#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include <stdio.h>
#include <string.h>

#include "gt5_ghostrace.h"

extern "C" int gt5_setting_bool(const char* key, int if_unset);
extern "C" void gt5_settings_on_change(const char* key,
                                       void (*fn)(const char* key, const char* old_value, const char* new_value, void* user), void* user);
extern "C" void gt5_telemetry_refresh_wants(void);        // gt5_telemetry.cpp: it reads the car while somebody asks
extern "C" int gt5_radar_found(void);                     // ... 1: it can read where a car is
extern "C" unsigned cellGcm_pictures_prepared(void);      // cellGcmSys.c
extern "C" unsigned cellGcm_pictures_flipped(void);

namespace {

using namespace gt5ghost;
const char kFolder[] = "ghostrace";
const double kStale = 0.5;                                // seconds without a step of the race: not driving
const size_t kFiles = 200;

std::atomic<bool> s_on{false};
std::atomic<bool> s_beyond{false};

double now_s()
{
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

// ---- the laps, read on a thread of their own ---------------------------------------------------------------------------------

typedef std::vector<std::shared_ptr<const Lap>> Laps;
std::mutex s_mx;                                          // everything down to the camera
std::condition_variable& s_cv = *new std::condition_variable;     // never taken down: glibc waits there for the thread below, and the game would not close
bool s_ask, s_thread;
uint64_t s_ask_course;
Laps s_laps;
uint64_t s_laps_course;
bool s_laps_there;

bool read_file(const std::filesystem::path& p, size_t most, std::vector<uint8_t>* o)
{
#ifdef _WIN32
    FILE* f = _wfopen(p.c_str(), L"rb");
#else
    FILE* f = fopen(p.c_str(), "rb");
#endif
    if (!f) return false;
    o->resize(most);
    o->resize(fread(o->data(), 1, most, f));
    fclose(f);
    return true;
}

struct Known { std::string file; long long stamp; uintmax_t size; std::shared_ptr<const Lap> lap; };

// All files are looked into, but only laps of this track are read whole; the seven fastest stay.
void read_laps(uint64_t course, std::vector<Known>* known, Laps* out)
{
    namespace fs = std::filesystem;
    struct Found { fs::path p; std::string file; long long stamp; uintmax_t size; uint32_t time; };
    std::vector<Found> found;
    std::error_code ec;
    size_t files = 0;
    for (fs::directory_iterator it(kFolder, ec), end; !ec && it != end && files < kFiles; it.increment(ec)) {
        if (it->path().extension() != ".lap") continue;
        files++;
        std::vector<uint8_t> head;
        if (!read_file(it->path(), 4096, &head)) continue;
        // only the header's numbers here
        const std::string h((const char*)head.data(), head.size());
        const size_t e = h.find("\n\n");
        if (h.compare(0, 9, "GT5LAP 1\n") || e == std::string::npos) continue;
        auto num = [&](const char* k) -> uint64_t { const size_t a = h.find(k); return a < e ? strtoull(h.c_str() + a + strlen(k), nullptr, 10) : 0; };
        const uint64_t c = num("\ncourse=");
        if (course && c && (uint32_t)c != (uint32_t)course) continue;
        Found f;
        f.p = it->path();
        f.file = f.p.filename().string();
        f.time = (uint32_t)num("\ntime=");
        std::error_code e1, e2;
        f.size = fs::file_size(f.p, e1);
        f.stamp = (long long)fs::last_write_time(f.p, e2).time_since_epoch().count();
        if (!e1 && !e2) found.push_back(f);
    }
    std::sort(found.begin(), found.end(), [](const Found& a, const Found& b) { return a.time != b.time ? a.time < b.time : a.file < b.file; });
    std::vector<Known> keep;
    for (const Found& f : found) {
        if (out->size() >= kMost) break;
        std::shared_ptr<const Lap> lap;
        for (const Known& k : *known) if (k.file == f.file && k.stamp == f.stamp && k.size == f.size) lap = k.lap;
        if (!lap) {
            auto l = std::make_shared<Lap>();
            std::vector<uint8_t> d;
            if (f.size > (32u << 20) || !read_file(f.p, (size_t)f.size, &d)) continue;
            if (!lap_from_file(d.data(), d.size(), l.get())) fprintf(stderr, "[ghosts] a lap can't be used (%s): %s\n", f.file.c_str(), l->why.c_str());
            l->at.shrink_to_fit();
            lap = l;
        }
        keep.push_back(Known{f.file, f.stamp, f.size, lap});
        if (lap->why.empty()) out->push_back(lap);
    }
    known->swap(keep);
    if (files) fprintf(stderr, "[ghosts] %d lap%s for this track (%d in the folder)\n", (int)out->size(), out->size() == 1 ? "" : "s", (int)files);
}

void loader()
{
    std::vector<Known> known;
    for (;;) {
        uint64_t course;
        {
            std::unique_lock<std::mutex> lk(s_mx);
            s_cv.wait(lk, [] { return s_ask; });
            s_ask = false;
            course = s_ask_course;
        }
        Laps l;
        try { read_laps(course, &known, &l); } catch (const std::exception& e) { l.clear(); fprintf(stderr, "[ghosts] the laps can't be read: %s\n", e.what()); }
        bool beyond = false;
        for (const auto& x : l) for (unsigned char c : x->name + x->car) beyond = beyond || c >= 0xC8;   // above U+01FF
        std::lock_guard<std::mutex> lk(s_mx);
        s_laps = l;
        s_laps_course = course;
        s_laps_there = true;
        s_beyond.store(beyond, std::memory_order_relaxed);
    }
}

void ask(uint64_t course)                                 // under s_mx
{
    s_ask = true;
    s_ask_course = course;
    if (!s_thread) { s_thread = true; std::thread(loader).detach(); }
    s_cv.notify_one();
}

// ---- the player ----------------------------------------------------------------------------------------------------------------

struct Player { double at = -1e9, lap_ms = 0.0; int lap = 0; uint64_t course = 0; float p[3] = {0, 0, 0}; } s_me;
struct Beside { size_t place = 0, passed = (size_t)-1; bool known = false; double gap = 0.0; } s_by[kMost];
double s_gap_at = -1e9;
bool s_told;                                              // this drive's line for the log
bool s_lost;                                              // off a lap's way: looked for everywhere, less often

// ---- the cameras: written by the game's drawing thread, under s_mx ---------------------------------------------------------------

struct Look { uint32_t self = 0; unsigned views = 0; bool view = false, proj = false; float v[16], p[16]; };
struct Picture { unsigned number = 0; double lap_ms = 0.0; bool clock = false; Camera cam; };
enum { kLooks = 8, kPictures = 16 };
Look s_look[kLooks];
Picture s_pic[kPictures];
unsigned s_making;                                        // the picture being made: the next to be prepared
bool s_making_any;
uint32_t s_main;                                          // the adapter whose camera the last picture had
double s_making_ms;
bool s_making_clock;
Clock s_clock;

// The picture is made: which of the cameras asked for was the race's? The one asked most often, as gt5_freecam.cpp picks it; the
// last picture's if it still does its share.
void picture_done()
{
    const Look* best = nullptr;
    for (const Look& l : s_look) if (l.self && l.view && l.proj && (!best || l.views > best->views)) best = &l;
    if (best) for (const Look& l : s_look) if (l.self == s_main && l.view && l.proj && 2 * l.views >= best->views) best = &l;
    Picture& p = s_pic[s_making % kPictures];
    p = Picture();
    p.number = s_making;
    p.lap_ms = s_making_ms;
    p.clock = s_making_clock;
    if (best) { s_main = best->self; p.cam.set(best->v, best->p); }
    for (Look& l : s_look) l = Look();
}

void setting(const char*, const char*, const char*, void*)
{
    const bool on = gt5_setting_bool("GT5_GHOST_RACE", 0) != 0;
    if (on == s_on.load()) return;
    {
        std::lock_guard<std::mutex> lk(s_mx);
        s_laps.clear();
        s_laps_there = false;                             // read anew: the player may have changed them
        s_making_any = false;
        s_on.store(on);
    }
    if (on && !gt5_radar_found()) fprintf(stderr, "[ghosts] on, but the cars' places can't be read in this executable: no ghosts\n");
    else fprintf(stderr, "[ghosts] %s\n", on ? "on" : "off");
    gt5_telemetry_refresh_wants();
}

}  // namespace

extern "C" void gt5_ghostrace_start(void)
{
    gt5_settings_on_change("GT5_GHOST_RACE", setting, nullptr);
    setting(nullptr, nullptr, nullptr, nullptr);
}

extern "C" int gt5_ghostrace_wanted(void) { return s_on.load(std::memory_order_relaxed) ? 1 : 0; }
extern "C" int gt5_ghostrace_beyond_latin(void) { return s_on.load(std::memory_order_relaxed) && s_beyond.load(std::memory_order_relaxed) ? 1 : 0; }

extern "C" void gt5_ghostrace_car(double now, double lap_ms, int lap, uint64_t course, const float p[3])
{
    if (!s_on.load(std::memory_order_relaxed)) return;
    std::lock_guard<std::mutex> lk(s_mx);
    const bool fresh = now - s_me.at > 3.0;                                    // a drive begins (or goes on after a pause)
    if (fresh || course != s_me.course || lap_ms < s_me.lap_ms) {
        for (Beside& b : s_by) { b.place = 0; b.passed = lap_ms < 3000.0 ? 0 : (size_t)-1; b.known = false; }
        s_gap_at = -1e9;
    }
    if (!s_laps_there || fresh || course != s_me.course) {
        if (course != s_laps_course) s_laps.clear();
        s_laps_there = true;
        s_told = false;
        ask(course);
    }
    s_me.at = now;
    s_me.lap_ms = lap_ms;
    s_me.lap = lap;
    s_me.course = course;
    memcpy(s_me.p, p, sizeof s_me.p);
}

extern "C" void gt5_ghostrace_camera(uint32_t self, int is_view, const float m[16])
{
    if (!s_on.load(std::memory_order_relaxed) || !self) return;
    const unsigned making = cellGcm_pictures_prepared() + 1u;
    std::lock_guard<std::mutex> lk(s_mx);
    if (!s_making_any || making != s_making) {
        if (s_making_any) picture_done();
        s_making_any = true;
        s_making = making;
        const double now = now_s();
        s_making_clock = now - s_me.at < kStale;
        // What the game draws lies between its last two states: one step behind.
        if (s_making_clock) s_making_ms = s_clock.read(now, s_me.lap_ms, s_me.at) - 1000.0 / 59.94;
        else s_clock.runs = false;
    }
    Look* l = nullptr;
    for (Look& x : s_look) if (x.self == self || !x.self) { l = &x; break; }
    if (!l) return;
    l->self = self;
    memcpy(is_view ? l->v : l->p, m, 64);
    if (is_view) { l->view = true; l->views++; } else l->proj = true;
}

extern "C" int gt5_ghostrace_read(Gt5GhostPicture* out)
{
    if (!s_on.load(std::memory_order_relaxed)) return 0;
    const unsigned shown = cellGcm_pictures_flipped();
    const double now = now_s();
    std::lock_guard<std::mutex> lk(s_mx);
    if (now - s_me.at > kStale || s_laps.empty() || !(s_me.lap_ms > 0.0)) return 0;
    if (s_making_any && (int)(cellGcm_pictures_prepared() - s_making) >= 0) { picture_done(); s_making_any = false; }   // the game's thread hasn't begun the next one yet
    const Picture& p = s_pic[shown % kPictures];
    const bool pic = p.number == shown && p.clock;
    out->camera = pic ? p.cam : Camera();
    out->lap_ms = pic ? p.lap_ms : s_me.lap_ms;
    memcpy(out->me, s_me.p, sizeof out->me);
    const bool gaps = now - s_gap_at > (s_lost ? 0.5 : 0.1);
    if (gaps) { s_gap_at = now; s_lost = false; }
    out->cars = 0;
    for (size_t i = 0; i < s_laps.size() && i < kMost; i++) {
        const Lap& l = *s_laps[i];
        Beside& b = s_by[i];
        if (gaps) {
            double passed;
            b.known = lap_passed(l, s_me.p, s_me.lap_ms, &b.passed, 40.0f, &passed);
            if (b.known) b.gap = (s_me.lap_ms - passed) / 1000.0;
            else s_lost = true;
        }
        Gt5GhostCar& c = out->car[out->cars++];
        snprintf(c.name, sizeof c.name, "%s", l.name.c_str());
        snprintf(c.car, sizeof c.car, "%s", l.car.c_str());
        c.number = (int)i;
        c.time_ms = l.time ? l.time : l.at.back().ms;
        c.gap_known = b.known;
        c.gap_s = b.gap;
        Sample s;
        c.there = lap_at(l, out->lap_ms, &b.place, &s);
        if (c.there) { memcpy(c.p, s.p, sizeof c.p); memcpy(c.q, s.q, sizeof c.q); }
    }
    if (!s_told && out->camera.ok && out->lap_ms > 5000.0) {                  // once a drive: do the places fit together?
        s_told = true;
        const double* e = out->camera.eye;
        const float *m = out->me, *g = out->car[0].p;
        int beside = 0;
        for (int i = 0; i < out->cars; i++) beside += out->car[i].gap_known;
        fprintf(stderr, "[ghosts] at %.1f s of the lap: the player at %.1f %.1f %.1f, the camera %.1f m away, the first ghost %.1f m (%.2f higher), on the way of %d of %d\n", out->lap_ms / 1000.0, m[0], m[1], m[2],
                sqrt((e[0] - m[0]) * (e[0] - m[0]) + (e[1] - m[1]) * (e[1] - m[1]) + (e[2] - m[2]) * (e[2] - m[2])), out->car[0].there ? sqrt((double)(g[0] - m[0]) * (g[0] - m[0]) + (double)(g[1] - m[1]) * (g[1] - m[1]) + (double)(g[2] - m[2]) * (g[2] - m[2])) : -1.0,
                out->car[0].there ? g[1] - m[1] : 0.0f, beside, out->cars);
    }
    return 1;
}
