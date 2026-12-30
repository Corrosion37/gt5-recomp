// gt5_courselive.cpp - The player's Course Maker track, changed while the game runs (29 Dec 2026). The track editor
// (coursemaker\) and the game talk through small files in GT5\coursemaker\live\ (wip notes: LIVE_PROTOCOL.md):
//
//   editor.txt   the editor, once a second: alive=<unix seconds>. Older than 5 s, or not there: nothing here does anything,
//                and one look a second at whether the folder is there is all it costs.
//   track.pwy    the editor's road, as the game's own files have it inside (gt5_courselive.h)
//   want.txt     what the editor wants with it: seq, do=show|drive|make|state, at, view
//   game.txt     our answer, up to five times a second: the last seq done, what the game is doing, where the car is
//
// How a road gets into the running game: by the game's own steps. Its Course Maker keeps a scenery loaded and builds one road
// after another into it (projects/gt5/race_course_edit): the course is left, MCourseBuilder.build(ORG, road) makes the new road
// with everything along it (surface, verges, walls, trees, the map, the cars' line), the course is entered again, the drive begins.
// The same steps are taken here, on a thread of the game's own kind, as its scripts have one: several of its functions wait for
// pictures to be drawn, so the thread that draws can't take them (seen: it stood for good). Pictures go on meanwhile.
//
//   end      the drive (MOrganizer.endSession, which waits until it has ended)
//   leave    the course (exitCourse), and wait until it has been left
//   build    the road: read by the game's own reader (0x37E2B4), checked by us before that, built by its builder
//   enter    (enterCourse), and wait
//   start    a drive with what the last one had (startSession), and wait
//   place    the car where it was, or where the editor points, with the speed it had: a request the race's own code serves
//            (MOrganizer.replaceVehicle)
//
// Never on anything but a Course Maker track (the builder leaves its mark in the course), never with other people (LAN, online),
// never in a replay. The road's scenery must be the one that is loaded: another one needs the game's own loading.
//
// Europe 1.00 and Asia 1.00; the other releases say why=release. Log: [live] lines.
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <filesystem>
#include <math.h>
#include <mutex>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <string.h>
#include <thread>
#include <time.h>
#include <vector>

#include "gt5_courselive.h"
#include "gt5_find.h"
#include "gt5_telemetry.h"
#include "ppu_context.h"

extern "C" uint8_t* vm_base;
extern "C" void ps3_on_loaded(void (*fn)(void));
extern "C" uint64_t ppu_guest_call_ct(uint32_t code, uint32_t toc, uint64_t a0, uint64_t a1, uint64_t a2, uint64_t a3, uint64_t a4,
                                      uint64_t a5, uint64_t a6, uint64_t a7);
extern "C" void ppu_register_function(uint64_t addr, void (*fn)(ppu_context*));
extern "C" int64_t sys_ppu_thread_create(ppu_context* ctx);
extern "C" int cellPad_race_pause_state(void);                 // cellPad.c: 1 the race is paused, 0 it runs, -1 not known
extern "C" volatile int g_pad_no_start;                         // cellPad.c: Start is kept from the game
extern "C" int rsx_replay_on(void);                            // rsx_frame_rate.c: 1 a replay is on the screen
extern "C" void (*volatile g_wheel_car_asked)(void);           // gt5_telemetry.cpp: "who wants the car's data has changed"
extern "C" void (*g_gt5_draw_also)(uint32_t org);              // gt5_framerate.cpp: after the race's draw step, once a picture
extern "C" int gt5_drivers_here(void);                         // gt5_autopilot.cpp: how many players drive on this PC
extern "C" void rsx_scene_forget(uint32_t ea, uint32_t size);  // rsx_scene.c: what is kept of models is recorded again

namespace {

namespace fs = std::filesystem;
using Clock = std::chrono::steady_clock;

uint32_t rd32(uint32_t ea) { uint32_t v; memcpy(&v, vm_base + ea, 4); return __builtin_bswap32(v); }
void wr32(uint32_t ea, uint32_t v) { v = __builtin_bswap32(v); memcpy(vm_base + ea, &v, 4); }
void wrf(uint32_t ea, float f) { uint32_t v; memcpy(&v, &f, 4); wr32(ea, v); }
uint8_t rd8(uint32_t ea) { return vm_base[ea]; }
bool heap(uint32_t ea) { return ea >= 0x10000u && ea < 0xD0000000u && !(ea & 3u); }
double seconds() { return std::chrono::duration<double>(Clock::now().time_since_epoch()).count(); }

// ---- the game's functions ----
struct At {
    uint32_t toc_org, toc_stage, toc_get;                      // the parts of the program they belong to (the last: get)
    uint32_t end_session, start_session;                       // (MOrganizer's thing), and the last also what to start with
    uint32_t leave, enter, can_enter;                          // (the race's stage)
    uint32_t sync1, sync2, begin, build;                       // MCourseBuilder.build's own steps
    uint32_t read_road;                                        // the game's reader: bytes -> a road
    uint32_t get, give;                                        // memory: (size), (piece)
    uint32_t drop_road_opd;                                    // what a counted road is ended with
    uint32_t get_map;                                          // (MOrganizer's thing, 0): the track's line for the map in the race
    uint32_t map_view;                                         // where the map's display has the size and the middle of it
    uint32_t kinds, kinds_part, kinds_end;                     // what stands beside the road in this scenery, by kind: (table, course)
    uint32_t rails, rails_end;                                 // the same kinds' rails: (table, course)
    uint32_t get_even;                                         // memory for a tree's knot: (16, size)
    uint32_t count_down;                                       // one holder less: (where the counter's address is)
    uint32_t param, generator, generate;                       // the game's own road maker: (its wishes), (it), (it, wishes, scenery, course, MOrganizer's thing, 1)
    uint32_t road_size, write_road;                            // (road), (road, memory)
};
const At kEu100 = {0x01846AF0, 0x0185682C, 0x018765B0, 0x00167758, 0x0017243C, 0x003F5518, 0x003F6C10, 0x003F8A1C,
                   0x0016B024, 0x0016BDCC, 0x00339014, 0x00339048, 0x0037E2B4, 0x00D0C6E0, 0x0044A53C, 0x017F9C90, 0x0016C5A8, 0x018EEF14,
                   0x003724C8, 0x00E4BAF4, 0x00E4BC58, 0x0034B63C, 0x00343E50, 0x00BE85A0, 0x00D8430C,
                   0x0036D2DC, 0x00359504, 0x00359540, 0x0037A7B0, 0x0037BA80};
// Asia 1.00: the same code, word for word, most of it one word further on.
const At kAsia100 = {0x01846AF0, 0x01856824, 0x018765A8, 0x0016775C, 0x00172440, 0x003F551C, 0x003F6C14, 0x003F8A20,
                     0x0016B028, 0x0016BDD0, 0x00339018, 0x0033904C, 0x0037E2B8, 0x00D0C6E0, 0x0044A540, 0x017F9C90, 0x0016C5AC, 0x018EEF14,
                     0x003724CC, 0x00E4BAF4, 0x00E4BC58, 0x0034B640, 0x00343E54, 0x00BE85A0, 0x00D8430C,
                     0x0036D2E0, 0x00359508, 0x00359544, 0x0037A7B4, 0x0037BA84};
At s_at;
bool s_found;

// ---- the race, as its objects say ----
enum : uint32_t {
    kStage = 0xA6C,                                            // in the Organizer
    kLastReplay = 0x122FC, kLastCamera = 0x12300, kLastFlag = 0x12304,   // what the last drive was started with
    kCourse = 0x14, kInCourse = 0x28, kPhase = 0x64, kEntries = 0x23C, kCars = 0x988, kNet = 0x9B0, kFirstLoad = 0x9BA, kCode = 0xAD0,
    kEntrySize = 0x530, kBuilt = 0x188,
};
struct Now {
    uint32_t org = 0, stage = 0, course = 0;
    bool in_course = false, in_session = false, mine = false, net = false;
    uint64_t code = 0;
};
bool look(uint32_t org, Now* o)
{
    *o = Now();
    if (!heap(org)) return false;
    o->org = org;
    o->stage = rd32(org + kStage);
    if (!heap(o->stage)) return false;
    o->course = rd32(o->stage + kCourse);
    o->in_course = rd8(o->stage + kInCourse) != 0;
    o->in_session = rd32(o->stage + kPhase) != 3u;
    o->net = rd32(o->stage + kNet) != 0;
    o->code = (uint64_t)rd32(o->stage + kCode) << 32 | rd32(o->stage + kCode + 4);
    const uint32_t inner = heap(o->course) ? rd32(o->course) : 0;
    o->mine = heap(inner) && rd8(inner + kBuilt) == 1;
    if (o->code >> 32 != 0x29u) o->code = 0;                   // no track
    return true;
}

// ---- between the thread that reads the files and the game's ----
enum Do { NOTHING, SHOW, DRIVE, MAKE };
struct Job {
    long long seq = 0;
    Do what = NOTHING;
    float at = -1.0f;
    std::vector<uint8_t> bytes;
    gt5live::Road road;
    gt5live::Wish wish;
};
std::mutex s_mx;
Job s_job;                                                     // the next one (under s_mx)
std::atomic<bool> s_wanted{false}, s_have_job{false};
std::atomic<long long> s_done{0};                              // the last seq done
std::atomic<const char*> s_why{nullptr};                       // why it failed, nullptr = it didn't
std::atomic<bool> s_paused{false};                            // it waits because the race is paused
std::atomic<bool> s_held{false};                              // the race was paused and has not gone on since (a page of the pause screen may stop the drive's updates)
std::atomic<bool> s_busy{false}, s_waiting{false};            // a job is being done; it is only waiting for the track
std::atomic<uint32_t> s_org{0};
std::atomic<double> s_org_t{0};
std::atomic<double> s_step_t{0};                               // when the step that is being done began
// The game ends and starts a session too: Start on the grid, a restart, leaving the race. Both at once left the race black. So they take
// turns: the game's end waits for a change of the road that is under way, and none begins between the game's end and its next start.
std::mutex s_turn;
bool s_change;                                                 // the road is being changed (under s_turn)
std::atomic<bool> s_between{false};                            // the game has ended a session and not started one since
thread_local bool t_ours;                                      // this is the worker: its own calls don't wait for it
gt5live::Road s_road;                                          // the road that is loaded, as far as it came from here (under s_mx)
bool s_road_known;

// ---- the road that comes, over the black picture ----
std::mutex s_sheet_mx;
Gt5RoadSheet s_sheet;                                          // (under s_sheet_mx)
double s_sheet_t, s_sheet_takes;
std::atomic<bool> s_sheet_on{false};
void sheet_on(const gt5live::Road& r)
{
    Gt5RoadSheet o;
    const size_t rows = r.rows.size();
    if (rows < 2) return;
    o.n = (int)std::min<size_t>(rows, sizeof o.x / sizeof *o.x);
    float x0 = 1e9f, x1 = -1e9f, z0 = 1e9f, z1 = -1e9f;
    for (const auto& w : r.rows) { x0 = std::min(x0, w.p[2].x); x1 = std::max(x1, w.p[2].x); z0 = std::min(z0, w.p[2].z); z1 = std::max(z1, w.p[2].z); }
    const float half = std::max(1.0f, std::max(x1 - x0, z1 - z0) * 0.5f);
    for (int i = 0; i < o.n; i++) {
        const gt5live::Point& p = r.rows[(size_t)i * (rows - 1) / (size_t)(o.n - 1)].p[2];
        o.x[i] = (p.x - (x0 + x1) * 0.5f) / half;
        o.y[i] = (p.z - (z0 + z1) * 0.5f) / half;
    }
    o.loop = r.loop();
    o.km = r.length * 0.001f;
    std::lock_guard<std::mutex> g(s_sheet_mx);
    o.seq = s_sheet.seq + 1u;
    s_sheet = o;
    s_sheet_t = seconds();
    s_sheet_takes = 2.3 + r.length * 0.00105;                  // measured: 5.4 s for 3.6 km, 7 for 4.6
    s_sheet_on.store(true);
}

// ---- the files ----
const char kFolder[] = "coursemaker/live";

bool slurp(const char* name, size_t most, std::string* o)
{
    o->clear();
    FILE* const f = fopen((std::string(kFolder) + "/" + name).c_str(), "rb");
    if (!f) return false;
    char b[16384];
    size_t n;
    while ((n = fread(b, 1, sizeof b, f)) > 0 && o->size() <= most) o->append(b, n);
    fclose(f);
    return o->size() <= most;
}
void put(const char* name, const std::string& s)
{
    const std::string to = std::string(kFolder) + "/" + name, tmp = to + ".tmp";
    FILE* const f = fopen(tmp.c_str(), "wb");
    if (!f) return;
    const bool ok = fwrite(s.data(), 1, s.size(), f) == s.size();
    if (fclose(f) || !ok) return;
    std::error_code e;
    fs::rename(tmp, to, e);
}
using gt5live::value;

// ---- the game's side: a thread of its own, one job after another ----
struct Work {
    Job job;
    double t0 = 0, t_step = 0;
    float speed = 0, along = -1.0f;                            // the car, before
    bool had_car = false;
    uint32_t box = 0;                                          // 0x100 bytes of the game's memory for small things
    uint32_t road = 0;                                         // the last road built: kept until the next one is there, in case the course still looks at it
};
Work w;
std::condition_variable s_cv;
std::atomic<uint32_t> s_pictures{0};

uint64_t org_call(uint32_t fn, uint64_t a1 = 0, uint64_t a2 = 0, uint64_t a3 = 0, uint64_t a4 = 0, uint64_t a5 = 0)
{
    return ppu_guest_call_ct(fn, s_at.toc_org, w.box, a1, a2, a3, a4, a5, 0, 0);
}
uint64_t stage_call(uint32_t fn, uint32_t stage) { return ppu_guest_call_ct(fn, s_at.toc_stage, stage, 0, 0, 0, 0, 0, 0, 0); }

void said(const char* step)
{
    const double t = seconds();
    fprintf(stderr, "[live] seq %lld: %-6s %5.0f ms\n", w.job.seq, step, (t - w.t_step) * 1000.0);
    w.t_step = t;
    s_step_t.store(t);
}
// Until it is so, looking every 2 ms. false: it took longer than that many seconds.
template <class F> bool until(double most, F so)
{
    const double t = seconds();
    while (!so()) {
        if (seconds() - t > most) return false;
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    return true;
}

// A scenery has so many kinds of zones (the start with its stands, the pits, a village, ...), and so many of them have rails.
// The game's builder takes a zone's kind from both tables without a look at how many there are: one too many and it never
// comes back. So the tables are made here the way the builder makes them, read, and ended again; once per scenery.
struct Scenery { uint64_t code = 0; std::vector<gt5live::Kind> kinds; uint32_t rails = 0; };
Scenery s_scenery;
const uint32_t kKindSize = 0x190, kMostKinds = 256;

bool scenery(const Now& n)
{
    if (s_scenery.code == n.code) return true;
    const uint32_t a = (uint32_t)ppu_guest_call_ct(s_at.get, s_at.toc_get, 0x400, 0, 0, 0, 0, 0, 0, 0), b = a + 0x200;
    const uint32_t knot = (uint32_t)ppu_guest_call_ct(s_at.get_even, s_at.toc_get, 0x10, 0x1C, 0, 0, 0, 0, 0, 0);
    if (!heap(a) || !heap(knot)) return false;
    memset(vm_base + a, 0, 0x400);
    memset(vm_base + knot, 0, 0x1C);
    vm_base[knot + 0x18] = vm_base[knot + 0x19] = 1;           // an empty tree: its only knot points at itself
    wr32(knot, knot); wr32(knot + 4, knot); wr32(knot + 8, knot);
    wr32(a + 0xF8, knot);
    ppu_guest_call_ct(s_at.kinds_part, s_at.toc_org, a + 0x30, 0, 0, 0, 0, 0, 0, 0);
    ppu_guest_call_ct(s_at.kinds_part, s_at.toc_org, a + 0x70, 0, 0, 0, 0, 0, 0, 0);
    Scenery o;
    if (ppu_guest_call_ct(s_at.kinds, s_at.toc_stage, a, n.course, 0, 0, 0, 0, 0, 0) & 0xFFu) {
        const uint32_t from = rd32(a + 0xD8), to = rd32(a + 0xDC);
        const auto rdf = [](uint32_t ea) { const uint32_t v = rd32(ea); float f; memcpy(&f, &v, 4); return f; };
        if (heap(from) && to > from && (to - from) % kKindSize == 0 && (to - from) / kKindSize <= kMostKinds)
            for (uint32_t k = from; k < to; k += kKindSize) o.kinds.push_back({rd32(k + 0x74), rdf(k + 0x60), rdf(k + 0x7C)});
    }
    ppu_guest_call_ct(s_at.kinds_end, s_at.toc_org, a, 0, 0, 0, 0, 0, 0, 0);
    ppu_guest_call_ct(s_at.rails, s_at.toc_stage, b, n.course, 0, 0, 0, 0, 0, 0);
    const uint32_t from = rd32(b + 0xC), to = rd32(b + 0x10);
    if (heap(from) && to > from && (to - from) % kKindSize == 0) o.rails = (to - from) / kKindSize;
    ppu_guest_call_ct(s_at.rails_end, s_at.toc_stage, b, 0, 0, 0, 0, 0, 0, 0);
    ppu_guest_call_ct(s_at.give, s_at.toc_stage, a, 0, 0, 0, 0, 0, 0, 0);
    if (o.kinds.empty() || !o.rails) return false;
    o.code = n.code;
    fprintf(stderr, "[live] scenery %llX: %zu kinds of zones, %u with rails:", (unsigned long long)o.code, o.kinds.size(), o.rails);
    for (size_t i = 0; i < o.kinds.size(); i++) fprintf(stderr, " %zu:%u/%.0f/%.1f", i, o.kinds[i].role, o.kinds[i].length, o.kinds[i].line);
    fprintf(stderr, "\n");
    s_scenery = std::move(o);
    return true;
}

// ---- the second course ----
// The game leaves a course, builds the road into it and enters it again: three seconds without a picture. Here the road is
// built into a second course beside the one that is driven on: the same scenery, its own place for everything the builder
// makes. The drive goes on meanwhile; then the two change what they hold, and that is all that is left to wait for. A build
// that fails, or never ends, leaves the course on the screen alone.
// The course's inner part points at more that the builder writes to, and those belong to the scenery, one for all: what is
// drawn (lists and how long they are), the scenery's header, and the flags of the trees and houses that stand where the
// road goes. The second course gets its own of these too; the builder's words go over into the real ones with the rest.
struct Twin { uint32_t course = 0, inner = 0, drawn = 0, holder = 0, head = 0, model = 0, meshes = 0, mesh_bytes = 0, road = 0; };
Twin s_twin;
const uint32_t kOuter = 0x40, kInner = 0x198, kLock = 0x10;
enum : uint32_t { kDrawn = 0x0C, kHolder = 0x130, kHead = 0x48, kModel = 4, kMeshes = 0x30, kMeshSize = 0x30, kMeshFlags = 0x2C, kHidden = 0x2000, kMostMeshes = 0x10000 };
const uint16_t kDrawnMade[] = {0x40, 0x4C, 0x50, 0x54, 0x58, 0x5C, 0x60, 0x64, 0x68, 0x6C, 0x70, 0x94, 0x98, 0x9C, 0xA0, 0xA4, 0xA8, 0xAC, 0xB0, 0xC0, 0xC4};
const uint16_t kHeadMade[] = {0x5C, 0xB0, 0xB4};

// Two things that have not been seen working in the game yet, so they are only there when asked for: GT5_LIVE_TRY=1 the new
// course is built beside the drive (shorter pause), 2 the game's own road maker (do=make), 3 both.
int tried() { static const int v = [] { const char* const e = getenv("GT5_LIVE_TRY"); return e ? atoi(e) : 0; }(); return v; }
bool beside() { return (tried() & 1) != 0; }

// A thing the course holds together with others: its address and, behind it, the address of its counter.
bool shared(uint32_t at)
{
    const uint32_t thing = rd32(at), counter = rd32(at + 4);
    if (!heap(thing) || !heap(counter)) return false;
    const uint32_t kind = rd32(counter), holders = rd32(counter + 4), watchers = rd32(counter + 8);
    return kind >= 0x01500000u && kind < 0x02000000u && holders - 1u < 0xFFFFu && watchers - 1u < 0xFFFFu;
}
void count_up(uint32_t counter)
{
    std::atomic_ref<uint32_t> c(*(uint32_t*)(vm_base + counter + 4));
    uint32_t v = c.load();
    while (!c.compare_exchange_weak(v, __builtin_bswap32(__builtin_bswap32(v) + 1u))) {}
}
// The second course holds everything the first one does. The builder then puts new things in the place of those it makes, as
// it does in the first; what the first one holds stays alive.
bool twin(const Now& n)
{
    if (!s_twin.course) {
        const uint32_t size = 0x1000u + kMostMeshes, m = (uint32_t)ppu_guest_call_ct(s_at.get, s_at.toc_get, size, 0, 0, 0, 0, 0, 0, 0);
        if (!heap(m)) return false;
        memset(vm_base + m, 0, size);
        s_twin.course = m;
        s_twin.inner = m + 0x100;
        s_twin.holder = m + 0x300;
        s_twin.model = m + 0x400;
        s_twin.drawn = m + 0x500;
        s_twin.head = m + 0x900;
        s_twin.meshes = m + 0x1000;
    }
    const uint32_t inner = rd32(n.course);
    if (!heap(inner)) return false;
    const uint32_t drawn = rd32(inner + kDrawn), holder = rd32(inner + kHolder), head = heap(holder) ? rd32(holder + kHead) : 0;
    if (!heap(drawn) || !heap(head)) return false;
    memcpy(vm_base + s_twin.course, vm_base + n.course, kOuter);
    wr32(s_twin.course, s_twin.inner);
    memset(vm_base + s_twin.course + kLock, 0, 8);             // its own lock, nobody holds it
    memset(vm_base + s_twin.course + kLock + 0x10, 0, 4);
    memcpy(vm_base + s_twin.inner, vm_base + inner, kInner);
    for (uint32_t i = 0; i + 4 < kInner; i += 4) if (shared(s_twin.inner + i)) { count_up(rd32(s_twin.inner + i + 4)); i += 4; }
    memcpy(vm_base + s_twin.drawn, vm_base + drawn, 0x400);
    memcpy(vm_base + s_twin.holder, vm_base + holder, 0x100);
    memcpy(vm_base + s_twin.head, vm_base + head, 0x400);
    wr32(s_twin.holder + kHead, s_twin.head);
    for (uint32_t i = 0; i < kInner; i += 4) {
        const uint32_t v = rd32(inner + i);
        if (v == drawn) wr32(s_twin.inner + i, s_twin.drawn);
        else if (v == holder) wr32(s_twin.inner + i, s_twin.holder);
        else if (v - inner < kInner) wr32(s_twin.inner + i, s_twin.inner + (v - inner));   // where it points into itself
    }
    // The model of the scenery's things: its list of meshes is as long as up to what comes next.
    const uint32_t model = rd32(head + kModel);
    s_twin.mesh_bytes = 0;
    if (heap(model) && rd32(model) == 0x4D444C33u && heap(rd32(model + kMeshes))) {
        const uint32_t list = rd32(model + kMeshes);
        uint32_t end = ~0u;
        for (uint32_t i = 0x2C; i < 0xC0; i += 4) if (const uint32_t v = rd32(model + i); v > list && v < end) end = v;
        if (end - list <= kMostMeshes) {
            s_twin.mesh_bytes = (end - list) / kMeshSize * kMeshSize;
            memcpy(vm_base + s_twin.model, vm_base + model, 0x100);
            memcpy(vm_base + s_twin.meshes, vm_base + list, s_twin.mesh_bytes);
            wr32(s_twin.model + kMeshes, s_twin.meshes);
            wr32(s_twin.head + kModel, s_twin.model);
        }
    }
    return true;
}
// The two change what the builder made.
void change_places(const Now& n)
{
    const uint32_t inner = rd32(n.course), drawn = rd32(inner + kDrawn), head = rd32(rd32(inner + kHolder) + kHead);
    const auto swap = [](uint32_t a, uint32_t b) { const uint32_t v = rd32(a); wr32(a, rd32(b)); wr32(b, v); };
    for (uint32_t i = 0; i < kInner; i += 4) {
        const uint32_t a = rd32(inner + i), b = rd32(s_twin.inner + i);
        if (a == b || b == s_twin.drawn || b == s_twin.holder || a - inner < kInner) continue;
        swap(inner + i, s_twin.inner + i);
    }
    for (const uint16_t o : kDrawnMade) swap(drawn + o, s_twin.drawn + o);
    for (const uint16_t o : kHeadMade) swap(head + o, s_twin.head + o);
    if (s_twin.mesh_bytes) {
        const uint32_t list = rd32(rd32(head + kModel) + kMeshes);
        for (uint32_t i = kMeshFlags; i < s_twin.mesh_bytes; i += kMeshSize) wr32(list + i, (rd32(list + i) & ~kHidden) | (rd32(s_twin.meshes + i) & kHidden));
    }
    std::swap(w.road, s_twin.road);
}
// The second course lets go of all it has: after a change that is the old road's things, and they end here.
void let_go()
{
    if (!s_twin.course) return;
    for (uint32_t i = 0; i + 4 < kInner; i += 4) if (shared(s_twin.inner + i)) {
        ppu_guest_call_ct(s_at.count_down, s_at.toc_org, s_twin.inner + i + 4, 0, 0, 0, 0, 0, 0, 0);
        i += 4;
    }
    memset(vm_base + s_twin.inner, 0, kInner);
}

// The game ends a road through its counter object; one that says only which road it is does for that.
void drop_road(uint32_t road)
{
    if (!road) return;
    const uint32_t counter = w.box + 0x80;
    memset(vm_base + counter, 0, 0x20);
    wr32(counter + 0xC, road);
    ppu_guest_call_ct(gt5_find_opd_code(s_at.drop_road_opd), gt5_find_opd_toc(s_at.drop_road_opd), counter, 0, 0, 0, 0, 0, 0, 0);
}

// The road, by the game's reader and builder, into this course; kept: the road that course was made of before.
const char* build(const Now& n, uint32_t course, uint32_t* kept)
{
    const uint32_t size = (uint32_t)w.job.bytes.size();
    const uint32_t mem = (uint32_t)ppu_guest_call_ct(s_at.get, s_at.toc_get, size + 0x100u, 0, 0, 0, 0, 0, 0, 0);
    if (!heap(mem)) return "memory";
    memset(vm_base + mem, 0, size + 0x100u);
    memcpy(vm_base + mem, w.job.bytes.data(), size);
    const uint32_t road = (uint32_t)ppu_guest_call_ct(s_at.read_road, s_at.toc_stage, mem, 0, 0, 0, 0, 0, 0, 0);
    ppu_guest_call_ct(s_at.give, s_at.toc_stage, mem, 0, 0, 0, 0, 0, 0, 0);
    if (!heap(road)) return "not_a_road";
    const uint32_t builder = w.box + 0x20;
    ppu_guest_call_ct(s_at.begin, s_at.toc_org, builder, n.code, course, 0, 0, 0, 0, 0);
    const bool ok = (ppu_guest_call_ct(s_at.build, s_at.toc_org, builder, road, w.box, 0, 0, 0, 0, 0) & 0xFFu) != 0;
    drop_road(ok ? *kept : road);
    if (ok) *kept = road;
    return ok ? nullptr : "build";
}

// The map in the race draws the track as a band. When its page opens (menu::MCourseMapFace.begin, 0x3EFA4) it makes that band
// of the course's line, once: pairs of points, the second one step along from the first, become the band's two edges. The page
// is open already when a road comes: the same for the new line here, before anything draws it. false: the game has no line yet.
bool ready_map()
{
    const uint32_t map = (uint32_t)org_call(s_at.get_map, 0);
    if (!heap(map)) return false;
    const auto rd16 = [](uint32_t ea) { return (uint32_t)vm_base[ea] << 8 | vm_base[ea + 1]; };
    const auto rdf = [](uint32_t ea) { const uint32_t v = rd32(ea); float f; memcpy(&f, &v, 4); return f; };
    const uint32_t points = rd16(map + 8), line = rd32(map + 0xC), marks = rd16(map + 2), list = rd32(map + 4);
    if (!points || !heap(line)) return false;
    fprintf(stderr, "[live] the map: %u points, %u bars, %.0f %.0f to %.0f %.0f\n", points, marks, rdf(map + 0x10), rdf(map + 0x14), rdf(map + 0x18), rdf(map + 0x1C));
    if (rdf(line + 4) == -1.0f && rdf(line + 16) == 1.0f) return true;
    float half = 12.0f;
    if (marks && heap(list)) {                                 // the start line, the sections: bars across, 0.5 of their length to each side at least 10 m
        half = 10.0f;
        for (uint32_t i = 0; i < marks; i++) {
            const uint32_t q = rd32(list + 4 * i);
            if (!heap(q)) continue;
            const float ax = rdf(q), az = rdf(q + 8), bx = rdf(q + 12), bz = rdf(q + 20), cx = rdf(q + 24), cz = rdf(q + 32), dx = rdf(q + 36), dz = rdf(q + 44);
            const float x = bx - ax, z = bz - az, l = sqrtf(x * x + z * z);
            if (!(l > 0)) continue;
            if (l * 0.5f > half) half = l * 0.5f;
            const float ux = half * x / l, uz = half * z / l, mx = (ax + bx) * 0.5f, mz = (az + bz) * 0.5f, nx = (cx + dx) * 0.5f, nz = (cz + dz) * 0.5f;
            wrf(q, mx + ux); wrf(q + 4, -1.0f); wrf(q + 8, mz + uz);
            wrf(q + 12, mx - ux); wrf(q + 16, -1.0f); wrf(q + 20, mz - uz);
            wrf(q + 24, nx - ux); wrf(q + 28, 1.0f); wrf(q + 32, nz - uz);
            wrf(q + 36, nx + ux); wrf(q + 40, 1.0f); wrf(q + 44, nz + uz);
        }
        half += 2.0f;
    }
    for (uint32_t i = 0; i + 1 < points; i += 2) {
        const uint32_t a = line + 12 * i, b = a + 12;
        const float x = rdf(a), z = rdf(a + 8), dx = rdf(b) - x, dz = rdf(b + 8) - z, l = sqrtf(dx * dx + dz * dz), k = l > 0 ? half / l : 0;
        wrf(a + 4, -1.0f);
        wrf(b + 4, 1.0f);
        wrf(b, x + dz * k); wrf(b + 8, z - dx * k);
        wrf(a, x - dz * k); wrf(a + 8, z + dx * k);
    }
    if (rd16(map) && points >= 4) memcpy(vm_base + line + 12 * ((points & ~1u) - 2), vm_base + line, 24);   // a loop: the last pair is the first
    const float x0 = rdf(map + 0x10), z0 = rdf(map + 0x14), x1 = rdf(map + 0x18), z1 = rdf(map + 0x1C);
    wrf(s_at.map_view + 0xC8, x1 - x0 > z1 - z0 ? x1 - x0 : z1 - z0);
    wrf(s_at.map_view + 0xCC, (x0 + x1) * 0.5f);
    wrf(s_at.map_view + 0xD0, (z0 + z1) * 0.5f);
    return true;
}

// The car to where it was, or to where the editor points: the race's own code does it at its next step.
void place(const Now& n)
{
    const float at = w.job.at >= 0 ? w.job.at : w.had_car ? w.along : -1.0f;
    Gt5CarState c;                                             // the player's place in the list of cars: with others it is any
    const int32_t slot = gt5_car_state_read(&c) ? c.entry_index : -1;
    const uint32_t list = rd32(n.stage + kEntries);
    if (at < 0 || !heap(list) || slot < 0 || (uint32_t)slot >= rd32(n.stage + kCars)) { fprintf(stderr, "[live] the car stays at the start (slot %d)\n", slot); return; }
    const uint32_t me = list + (uint32_t)slot * kEntrySize;
    // The game counts from the start line, the editor from the road's first row.
    const gt5live::Road& o = w.job.road;
    float m = at - o.start;
    if (o.loop() && m < 0) m += o.at.back();
    if (m < 0) m = 0;                                          // (one way: nothing before the line)
    wrf(me + 0x4B0, m);
    wrf(me + 0x4B4, w.job.at >= 0 ? 0.0f : w.speed);
    vm_base[me + 0x4B8] = 0;
    wr32(me + 0x410, 0);
    std::atomic_thread_fence(std::memory_order_seq_cst);
    wr32(me + 0x4A0, 1);
    // The race's code takes the flag away as it does it; done is when the car has been seen there.
    if (!until(2.0, [&] { return rd32(me + 0x4A0) == 0; })) { fprintf(stderr, "[live] the car was not moved\n"); return; }
    const double t = seconds();
    Gt5RadarWorld r;
    until(1.0, [&] { return gt5_radar_world(&r) && r.host_time > t + 0.02; });
}

const char* may(const Now& n)
{
    if (!n.in_course) return "no_track";
    if (n.net) return "online";
    if (gt5_drivers_here() > 1) return "split";
    if (rsx_replay_on() == 1 || rd8(n.org + kLastReplay)) return "replay";
    if (!n.mine) return "not_yours";
    if (w.job.what != MAKE && w.job.road.theme != n.code) return "scenery";
    return nullptr;
}

// A road by the game's own road maker, with the wishes of its Course Maker's page (projects/gt5/race_course_edit,
// generate_course). It only looks at the course for what the scenery has, so the drive goes on meanwhile.
const char* make(const Now& n)
{
    const gt5live::Wish& o = w.job.wish;
    if (!heap(n.course) || !n.code || (o.theme && o.theme != (uint32_t)n.code)) return n.code ? "scenery" : "no_track";
    const uint32_t count = (uint32_t)o.sections.size();
    const uint32_t mem = (uint32_t)ppu_guest_call_ct(s_at.get, s_at.toc_get, 0x100 + 16 * count, 0, 0, 0, 0, 0, 0, 0);
    if (!heap(mem)) return "memory";
    memset(vm_base + mem, 0, 0x100 + 16 * count);
    const uint32_t wish = mem, it = mem + 0x80, list = mem + 0x100;
    ppu_guest_call_ct(s_at.param, s_at.toc_stage, wish, 0, 0, 0, 0, 0, 0, 0);
    wr32(wish + 8, o.kind);
    wr32(wish + 0xC, o.seed);
    wr32(wish + 0x10, o.length_type);
    wrf(wish + 0x14, o.length);
    vm_base[wish + 0x18] = 0;
    for (uint32_t i = 0; i < count; i++) {
        const gt5live::Section& c = o.sections[i];
        wrf(list + 16 * i, c.width); wrf(list + 16 * i + 4, c.curvy); wrf(list + 16 * i + 8, c.sharpness); wrf(list + 16 * i + 12, c.bank);
    }
    wr32(wish + 0x20, list); wr32(wish + 0x24, list + 16 * count); wr32(wish + 0x28, list + 16 * count);
    ppu_guest_call_ct(s_at.generator, s_at.toc_stage, it, 0, 0, 0, 0, 0, 0, 0);
    const uint32_t road = (uint32_t)ppu_guest_call_ct(s_at.generate, s_at.toc_stage, it, wish, n.code, n.course, n.org, 1, 0, 0);
    ppu_guest_call_ct(s_at.give, s_at.toc_stage, mem, 0, 0, 0, 0, 0, 0, 0);
    if (!heap(road)) return "no_road";                         // it gave up: these wishes don't go together
    const uint32_t size = (uint32_t)ppu_guest_call_ct(s_at.road_size, s_at.toc_stage, road, 0, 0, 0, 0, 0, 0, 0);
    const char* why = "memory";
    if (size && size <= gt5live::kMostBytes) if (const uint32_t out = (uint32_t)ppu_guest_call_ct(s_at.get, s_at.toc_get, size + 0x10, 0, 0, 0, 0, 0, 0, 0); heap(out)) {
        memset(vm_base + out, 0, size);
        ppu_guest_call_ct(s_at.write_road, s_at.toc_stage, road, out, 0, 0, 0, 0, 0, 0);
        put("made.pwy", std::string((const char*)vm_base + out, size));
        ppu_guest_call_ct(s_at.give, s_at.toc_stage, out, 0, 0, 0, 0, 0, 0, 0);
        why = nullptr;
        fprintf(stderr, "[live] made a road: %u bytes\n", size);
    }
    drop_road(road);
    return why;
}

const char* run()
{
    Now n;
    const auto now = [&] { return look(s_org.load(), &n); };
    // The track is still being loaded: it waits for it, or for the next request. So it does while the race is paused: the game
    // draws nothing new then, and a course is never entered.
    s_waiting.store(true);
    double t = seconds(), still = -1.0;
    const auto paused = [&] {
        if (w.job.what == MAKE) return false;
        const int is = cellPad_race_pause_state();
        if (is == 1 || (is < 0 && s_held.load())) t = still = seconds();
        const bool on = still >= 0 && seconds() - still < 0.5;
        s_paused.store(on);
        return on;
    };
    while (!s_have_job.load() && s_wanted.load() && seconds() - t < 120.0 && seconds() - s_org_t.load() < 5.0 && now() && n.code && (!(n.in_course && n.in_session && !s_between.load()) || paused())) std::this_thread::sleep_for(std::chrono::milliseconds(20));
    s_waiting.store(false);
    s_paused.store(false);
    if (s_have_job.load()) return "replaced";
    if (!s_wanted.load()) return "no_track";                   // the editor was closed meanwhile
    if (seconds() - s_org_t.load() > 1.0 || !now()) return "no_track";
    if (const char* const why = may(n)) return why;
    if (w.job.what == MAKE) return make(n);
    wr32(w.box, n.org);
    if (!scenery(n)) return "scenery_kinds";
    if (const char* const why = gt5live::fits(w.job.road, s_scenery.kinds, s_scenery.rails)) return why;
    said("kinds");
    // Beside the drive (not the usual way yet, see beside()): the new course is made while the old one is driven.
    const bool ahead = beside();
    const char* why = nullptr;
    if (ahead) {
        why = twin(n) ? build(n, s_twin.course, &s_twin.road) : "memory";
        said("build");
        if (why) { let_go(); return why; }                     // the drive has not noticed anything
    }
    const uint32_t course = n.course;
    if (seconds() - s_org_t.load() > 1.0 || !now() || n.course != course || may(n)) { let_go(); return "no_track"; }   // left meanwhile
    Gt5CarState c;
    Gt5RadarWorld r;
    if (gt5_car_state_read(&c) && gt5_radar_world(&r)) {
        w.speed = c.speed_ms;
        std::lock_guard<std::mutex> g(s_mx);
        w.along = gt5live::along(s_road_known ? s_road : w.job.road, r.me[0], -r.me[1]).metres;
        w.had_car = w.along >= 0;
    }
    const uint8_t replay = rd8(n.org + kLastReplay), flag = rd8(n.org + kLastFlag);
    const uint32_t camera = rd32(n.org + kLastCamera);
    fprintf(stderr, "[live] seq %lld: a road of %.0f m, %zu rows; the car is %.0f m along at %.0f km/h; last drive started with %u %u %u, %u cars\n", w.job.seq,
            w.job.road.length, w.job.road.rows.size(), w.along, w.speed * 3.6f, replay, camera, flag, rd32(n.stage + kCars));
    // Something took too long after the course was left: once more what brings the drive back, on the road that is there.
    const auto back = [&](const char* what) {
        if (now() && !n.in_course && (stage_call(s_at.can_enter, n.stage) & 0xFFu)) {
            stage_call(s_at.enter, n.stage);
            until(30.0, [&] { return now() && n.in_course; });
        }
        if (now() && n.in_course && !n.in_session) org_call(s_at.start_session, 0, replay, camera, flag, 0);
        return what;
    };
    struct Turn { bool have = false; ~Turn() { s_sheet_on.store(false); if (have) { g_pad_no_start = 0; std::lock_guard<std::mutex> g(s_turn); s_change = false; } } } turn;
    {
        std::lock_guard<std::mutex> g(s_turn);
        if (!s_between.load()) turn.have = s_change = true;
    }
    if (!turn.have) { let_go(); return "again"; }              // the game's next session first
    g_pad_no_start = 1;                                        // no pause in the middle of it; one that was just asked for comes first
    if (until(0.15, [] { return cellPad_race_pause_state() == 1; })) { let_go(); return "again"; }
    sheet_on(w.job.road);
    if (n.in_session) org_call(s_at.end_session);
    said("end");
    stage_call(s_at.leave, n.stage);
    if (!until(15.0, [&] { return now() && !n.in_course && (stage_call(s_at.can_enter, n.stage) & 0xFFu); })) { let_go(); return back("leave"); }
    said("leave");
    org_call(s_at.sync1, 1);
    org_call(s_at.sync2);
    rsx_scene_forget(0, 0);
    if (ahead) {
        change_places(n);
        let_go();
    } else {
        why = build(n, n.course, &w.road);
        said("build");
    }
    stage_call(s_at.enter, n.stage);
    if (!until(30.0, [&] { return now() && n.in_course; })) return back("enter");
    said("enter");
    bool map = why || until(0.3, ready_map);                   // (the course has no map before that, and sometimes gets it a little later)
    org_call(s_at.start_session, 0, replay, camera, flag, 0);
    if (!until(20.0, [&] { return now() && n.in_session; })) return back("start");
    said("start");
    const uint32_t p = s_pictures.load();
    until(2.0, [&] { return s_pictures.load() - p >= 10u; });
    now();
    if (!map) map = until(2.0, ready_map);
    if (!map) fprintf(stderr, "[live] the game has no line for the map\n");
    if (!why) place(n);                                        // (a road that wasn't built: the car stands at the start)
    said("place");
    return why;
}

void worker(ppu_context*)
{
    t_ours = true;
    fprintf(stderr, "[live] the thread is there\n");
    // w.job stays: a road that found no track to go into goes in once there is one, and one that was shown goes into the next race too.
    bool kept = false, shown = false;
    for (;;) {
        {
            std::unique_lock<std::mutex> g(s_mx);
            while (!s_have_job.load()) {
                if (!kept) { s_cv.wait(g); continue; }
                s_cv.wait_for(g, std::chrono::milliseconds(200));
                Now n;
                if (shown && s_road_known) continue;
                if (!s_have_job.load() && s_wanted.load() && seconds() - s_org_t.load() < 0.5 && look(s_org.load(), &n) && n.in_session && !may(n)) break;
            }
            if (s_have_job.load()) {
                w.job = std::move(s_job);
                s_job = Job();
            }
            s_busy.store(true);
            s_have_job.store(false);
        }
        kept = false;
        w.t0 = w.t_step = seconds();
        s_step_t.store(w.t0);
        w.had_car = false;
        const char* why;
        do { w.had_car = false; why = run(); } while (why && !strcmp(why, "again"));
        if (why && !strcmp(why, "replaced")) { s_busy.store(false); continue; }   // the next one is there already
        kept = false;
        for (const char* later : {"no_track", "scenery", "not_yours", "replay", "online", "split"}) kept |= why && !strcmp(why, later);   // (what the player can change)
        shown = !why;
        kept = (kept || shown) && w.job.what != MAKE;
        w.job.at = kept ? -1.0f : w.job.at;
        fprintf(stderr, "[live] seq %lld %s%s after %.2f s\n", w.job.seq, why ? "FAILED: " : "done", why ? why : "", seconds() - w.t0);
        if (!why && w.job.what != MAKE) {
            std::lock_guard<std::mutex> g(s_mx);
            s_road = w.job.road;
            s_road_known = true;
        }
        s_why.store(why);
        s_done.store(w.job.seq);
        s_busy.store(false);
        if (!kept) w.job = Job();
    }
}

// Once a picture of a race, on the game's main thread. The first time the editor is there the thread is made.
void picture(uint32_t org)
{
    s_org.store(org, std::memory_order_relaxed);
    s_org_t.store(seconds(), std::memory_order_relaxed);
    if (!s_wanted.load(std::memory_order_relaxed) && !s_busy.load(std::memory_order_relaxed)) return;
    s_pictures.fetch_add(1, std::memory_order_relaxed);
    static bool made;
    if (made) return;
    made = true;
    w.box = (uint32_t)ppu_guest_call_ct(s_at.get, s_at.toc_get, 0x100, 0, 0, 0, 0, 0, 0, 0);
    if (!heap(w.box)) return;
    memset(vm_base + w.box, 0, 0x100);
    const uint32_t opd = w.box + 0xC0, name = w.box + 0xD0, tid = w.box + 0xE0;
    wr32(opd, opd);                                            // the descriptor's own address stands in for the function
    wr32(opd + 4, s_at.toc_org);
    memcpy(vm_base + name, "courselive", 11);
    ppu_register_function(opd, worker);
    ppu_context c;
    memset(&c, 0, sizeof c);
    c.gpr[2] = s_at.toc_org;
    c.gpr[3] = tid; c.gpr[4] = opd; c.gpr[5] = 0; c.gpr[6] = 1500; c.gpr[7] = 0x40000; c.gpr[8] = 0; c.gpr[9] = name;
    if (sys_ppu_thread_create(&c) != 0) fprintf(stderr, "[live] the thread was not made\n");
}

// ---- what the editor asks ----
void take(const std::string& t, long long seq)
{
    const std::string what = value(t, "do");
    if (!s_found && what != "state") { s_why.store("release"); s_done.store(seq); return; }   // this release of the game can't do it yet
    if (what == "state") { s_why.store(nullptr); s_done.store(seq); return; }
    if (what == "make" && !(tried() & 2)) { s_why.store("not_yet"); s_done.store(seq); return; }
    if (what == "make") {
        Job j;
        j.seq = seq;
        j.what = MAKE;
        j.wish = gt5live::wish(t);
        std::lock_guard<std::mutex> g(s_mx);
        s_job = std::move(j);
        s_have_job.store(true, std::memory_order_release);
        s_cv.notify_one();
        return;
    }
    if (what != "show" && what != "drive") { s_why.store("not_known"); s_done.store(seq); return; }
    Job j;
    j.seq = seq;
    j.what = what == "show" ? SHOW : DRIVE;
    const std::string at = value(t, "at");
    j.at = at.empty() ? -1.0f : (float)atof(at.c_str());
    if (!gt5live::finite(j.at)) j.at = -1.0f;
    std::string b;
    if (!slurp("track.pwy", gt5live::kMostBytes, &b)) { s_why.store("no_file"); s_done.store(seq); return; }
    j.bytes.assign(b.begin(), b.end());
    const char* why = gt5live::read(j.bytes.data(), j.bytes.size(), &j.road);
    if (!why) why = gt5live::check(j.road);
    if (why) {
        fprintf(stderr, "[live] seq %lld: the road is refused: %s\n", seq, why);
        s_why.store(why);
        s_done.store(seq);
        return;
    }
    std::lock_guard<std::mutex> g(s_mx);
    s_job = std::move(j);
    s_have_job.store(true, std::memory_order_release);
    s_cv.notify_one();
}

std::string state()
{
    char b[640];
    const double t = seconds();
    Now n;
    const bool live = t - s_org_t.load() < 1.0 && look(s_org.load(), &n);
    Gt5CarState c;
    Gt5RadarWorld r;
    const bool car = live && n.in_course && n.in_session && gt5_car_state_read(&c) && gt5_radar_world(&r) && t - r.host_time < 1.0;
    const char* why = s_why.load();
    const char* what = "menu";
    const bool stuck = s_busy.load() && !s_waiting.load() && t - s_step_t.load() > 60.0;   // (the longest step takes some seconds)
    if (stuck) why = "stuck";
    if (stuck) what = "failed";
    else if (s_waiting.load()) what = s_paused.load() ? "paused" : "loading";
    else if (s_busy.load()) what = "busy";
    else if (s_have_job.load()) what = live ? "busy" : "menu";   // it waits for a race
    else if (why) what = "failed";
    else if (live && rsx_replay_on() == 1) what = "replay";
    else if (live && n.in_course && n.in_session) what = rd32(n.stage + kCars) > 1 ? "race" : "track";
    else if (live && n.course && n.code) what = "loading";
    int m = snprintf(b, sizeof b, "alive=%lld\nseq=%lld\nstate=%s\n", (long long)time(nullptr), s_done.load(), what);
    if (why) m += snprintf(b + m, sizeof b - m, "why=%s\n", why);
    if (live && n.mine) m += snprintf(b + m, sizeof b - m, "mine=1\n");
    {
        std::lock_guard<std::mutex> g(s_mx);
        if (live && s_road_known) m += snprintf(b + m, sizeof b - m, "shown=1\n");   // the road there is one the editor sent
    }
    if (live && n.code) m += snprintf(b + m, sizeof b - m, "theme=%llX\n", (unsigned long long)n.code);
    if (car) {
        const float x = r.me[0], y = r.me[2], z = -r.me[1];
        m += snprintf(b + m, sizeof b - m, "x=%.2f\ny=%.2f\nz=%.2f\nheading=%.1f\nspeed=%.1f\n", x, y, z, atan2f(r.fwd[0], -r.fwd[1]) * 57.29578f, c.speed_ms);
        std::lock_guard<std::mutex> g(s_mx);
        static float last = -1.0f;
        if (s_road_known) {
            gt5live::Along a = gt5live::along(s_road, x, z, last);
            if (a.away > 40.0f) a = gt5live::along(s_road, x, z);   // another road, or the car was put somewhere else
            last = a.metres;
            m += snprintf(b + m, sizeof b - m, "along=%.1f\nbeside=%.1f\n", a.metres, a.beside);
        }
    }
    snprintf(b + m, sizeof b - m, "game=%s\n", gt5_find_release_name());
    return b;
}

void files()
{
    long long seen = -1;
    double state_t = 0;
    for (;;) {
        std::error_code e;
        std::string t;
        const bool on = fs::is_directory(kFolder, e) && slurp("editor.txt", 4096, &t) && llabs((long long)time(nullptr) - atoll(value(t, "alive").c_str())) <= 5;
        if (on != s_wanted.load()) {
            s_wanted.store(on);
            fprintf(stderr, "[live] the track editor is %s\n", on ? "there" : "gone");
            if (void (*const asked)(void) = g_wheel_car_asked) asked();
        }
        if (!on) { std::this_thread::sleep_for(std::chrono::milliseconds(1000)); continue; }
        if (slurp("want.txt", 4096, &t) && !value(t, "seq").empty()) {
            const long long seq = atoll(value(t, "seq").c_str());
            // (The editor takes away what is left of an earlier time before it says it is there: so this one is meant, however old.)
            if (seq != seen && (!s_busy.load() || s_waiting.load())) { seen = seq; take(t, seq); }   // (while a road is being built the next one waits here: only the newest is taken then)
        }
        // The race has been left (no picture of one for a while): the next track is another one, or this one as it is saved.
        if (!s_busy.load() && seconds() - s_org_t.load() > 3.0) { std::lock_guard<std::mutex> g(s_mx); s_road_known = false; }
        if (const int is = cellPad_race_pause_state(); is >= 0) s_held.store(is == 1);
        if (seconds() - state_t > 0.2) { state_t = seconds(); put("game.txt", state()); }
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
}

void loaded()
{
    const int release = gt5_find_release();
    if (release == GT5_REL_EU100 || release == GT5_REL_AS100) { s_at = release == GT5_REL_EU100 ? kEu100 : kAsia100; s_found = true; }
    if (s_found) g_gt5_draw_also = picture;
    std::thread(files).detach();
}
const int s_loaded = (ps3_on_loaded(loaded), 0);

}  // namespace

// gt5_sessionwait.cpp: the game is about to end a session (0), or has started one (1).
extern "C" void gt5_courselive_session(int started)
{
    if (t_ours || !s_found) return;
    if (started) { s_between.store(false); s_held.store(false); return; }
    const double t = seconds();
    for (;;) {
        {
            std::lock_guard<std::mutex> g(s_turn);
            if (!s_change || seconds() - t > 40.0) { s_between.store(true); break; }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    if (seconds() - t > 0.05) fprintf(stderr, "[live] the game waited %.2f s for the change of the road\n", seconds() - t);
}

// gt5_telemetry.cpp: the track editor is open and wants to know where the car is.
bool gt5_courselive_sheet(Gt5RoadSheet* o)
{
    o->on = s_sheet_on.load(std::memory_order_acquire);
    if (!o->on) return false;
    std::lock_guard<std::mutex> g(s_sheet_mx);
    if (o->seq != s_sheet.seq) { *o = s_sheet; o->on = true; }
    const double t = (seconds() - s_sheet_t) / s_sheet_takes;
    o->part = (float)(t < 0.9 ? t : 1.0 - 0.1 * exp(-(t - 0.9) * 6.0));   // slower than it should be: it nears the end and waits there
    return true;
}
extern "C" int gt5_courselive_wanted(void) { return s_wanted.load(std::memory_order_relaxed) ? 1 : 0; }
