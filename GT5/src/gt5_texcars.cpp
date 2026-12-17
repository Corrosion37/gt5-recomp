// gt5_texcars.cpp: which car a saved texture belongs to, for the launcher's HD pack maker ("Standard cars only",
// "Cars only") and its liveries (GT5TexPack.cs). Only while PS3_TEX_DUMP=1 (Save the game's textures); off, nothing
// here runs but one test per path the game looks up.
//
// How. Every path the game looks up passes through gt5_texcars_path_seen (gt5_modfiles.cpp's alias hook, pinned on
// Europe 1.00 and 2.11, US 2.11 being the same code). A car's own files are "car/<part>/<car id>" (hq: its showroom
// model, race, lod, interior, meter, menu); a track's are "crs/...". When the texture pack dump queues a texture
// (the runtime's rsx_texpack.c, on the render thread, 20 frames after the texture was first drawn) it asks
// gt5_texcars_owner: when exactly one car's files were looked up in the last 6 seconds and no track's, the texture is
// that car's, and dump\owners.txt gets "T <hash> <car id> <part>". A car whose interior the game looks up has one:
// a premium car ("P <car id>"); the game asks for an interior only for a car whose model says it has one (the
// cockpit research: the load at 0x0030A5A8 is gated by the model's flag), so a standard car never gets a P line.
//
// What it can't do. It is a guess by time: a texture first drawn while one car is shown (a dealer, the garage, the car
// screen) is credited to that car, so the showroom's own floor can be credited to the first car looked at there.
// Several cars at once (a race grid, a list of cars) credit nobody. A car that was never shown alone isn't known. Its
// lines are only read by GT5TexPack (the pack maker), never by the game.
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>
#include <unordered_set>

extern "C" void rsx_texpack_set_owner_fn(int (*fn)(char* out, int cap));   // the runtime's rsx_texpack.c
extern "C" void rsx_texpack_owner_note(const char* line);

namespace {

constexpr uint64_t kWindowMs = 6000;   // a texture is drawn, then saved 20 frames on: well inside this after its car loads

struct Car { char id[24]; char part[12]; uint64_t at; };

std::atomic<bool> s_on{false};
std::mutex s_mu;
Car s_cars[8];                          // the cars looked up last, newest first
int s_ncars;
uint64_t s_track_at;                    // the last track lookup
std::unordered_set<std::string> s_premium;   // P lines already queued
uint32_t s_credited;                    // for the one log line

uint64_t now_ms()
{
    using namespace std::chrono;
    return (uint64_t)duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

// "car/<part>/<id>..." -> part and id (letters and digits only, as the game's car ids are). false: not a car's file.
bool car_path(const char* p, char* part, size_t part_cap, char* id, size_t id_cap)
{
    if (strncmp(p, "car/", 4) != 0) return false;
    p += 4;
    const char* s = strchr(p, '/');
    if (!s || s == p || (size_t)(s - p) >= part_cap) return false;
    memcpy(part, p, (size_t)(s - p));
    part[s - p] = 0;
    // not a car's own: car/info, car/decken (number plates), car/cc.bin
    if (!strcmp(part, "info") || !strcmp(part, "decken")) return false;
    p = s + 1;
    size_t n = 0;
    while (p[n] && ((p[n] >= '0' && p[n] <= '9') || (p[n] >= 'a' && p[n] <= 'z') || p[n] == '_') && n + 1 < id_cap) n++;
    if (n < 4) return false;
    memcpy(id, p, n);
    id[n] = 0;
    return true;
}

// The dump's question (rsx_texpack.c, the render thread): whose is the texture being saved now?
int owner(char* out, int cap)
{
    if (!s_on.load(std::memory_order_relaxed) || cap < 8) return 0;
    const uint64_t t = now_ms();
    std::lock_guard<std::mutex> lk(s_mu);
    if (s_track_at && t - s_track_at < kWindowMs) return 0;
    const Car* one = nullptr;
    for (int i = 0; i < s_ncars; i++) {
        if (t - s_cars[i].at >= kWindowMs) break;   // newest first: the rest are older still
        if (one && strcmp(one->id, s_cars[i].id) != 0) return 0;   // two cars: nobody's
        if (!one) one = &s_cars[i];
    }
    if (!one) return 0;
    snprintf(out, (size_t)cap, "%s %s", one->id, one->part);
    if (++s_credited == 1) fprintf(stderr, "[texcars] saved textures are credited to the car shown alone (dump\\owners.txt)\n");
    return 1;
}

void start()
{
    const char* d = getenv("PS3_TEX_DUMP");
    if (!d || atoi(d) == 0) return;
    s_on.store(true);
    rsx_texpack_set_owner_fn(owner);
}

const int s_started = (start(), 0);

}   // namespace

extern "C" int gt5_texcars_path_watch(void) { return s_on.load(std::memory_order_relaxed) ? 1 : 0; }

// Every path the game looks up (gt5_modfiles.cpp's alias hook: the game holds its device list's lock, so only a lock
// of our own and a copy here; owners.txt is written by the texture pack's file thread).
extern "C" void gt5_texcars_path_seen(const char* path)
{
    if (!path || !s_on.load(std::memory_order_relaxed)) return;
    if (!strncmp(path, "crs/", 4)) {
        std::lock_guard<std::mutex> lk(s_mu);
        s_track_at = now_ms();
        return;
    }
    char part[12], id[24];
    if (!car_path(path, part, sizeof part, id, sizeof id)) return;
    const uint64_t t = now_ms();
    bool premium_new = false;
    {
        std::lock_guard<std::mutex> lk(s_mu);
        int at = s_ncars < 8 ? s_ncars : 7;
        for (int i = 0; i < s_ncars; i++)
            if (!strcmp(s_cars[i].id, id)) { at = i; break; }
        if (at == s_ncars) s_ncars++;
        memmove(&s_cars[1], &s_cars[0], sizeof(Car) * (size_t)at);   // to the front, newest first
        snprintf(s_cars[0].id, sizeof s_cars[0].id, "%s", id);
        snprintf(s_cars[0].part, sizeof s_cars[0].part, "%s", part);
        s_cars[0].at = t;
        if (!strcmp(part, "interior")) premium_new = s_premium.insert(id).second;
    }
    if (premium_new) {
        char line[40];
        snprintf(line, sizeof line, "P %s", id);
        rsx_texpack_owner_note(line);
    }
}
