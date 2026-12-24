// gt5_rigstate.cpp - the test rig's state feed (GT5_RIG=1, Windows; tests only, nothing for players).
//
// What the game is doing, from its own memory, for GT5\scripts\rig\rig.py, which drives a test run through the
// menus into a race without looking at pictures. Off unless GT5_RIG=1: then nothing here runs, nothing is wrapped,
// and the three places that call in (gt5_ticks.cpp's Organizer update, gt5_modfiles.cpp's path hook,
// gt5_telemetry.cpp's list of who wants the car data) each pay one load of a flag.
//
// GT5_RIG=1        the feed: a 4 KB shared memory block "Local\gt5_rig_<process id>" rewritten 20 times a second
//                  (layout: struct RigShared below; rig.py reads it with the same offsets), and "[rig]" log lines
//                  when the screen, the page, the project or the race phase changes.
// GT5_RIG_PROBE=1  also: the page calls of the game's scripts with what is around the page argument (its words, the
//                  objects they lead to, the name symbols as bytes), and the focused widgets the same way, so a
//                  release whose layout differs can be settled from one run's log (bounded). Implies GT5_RIG=1.
// GT5_RIG_FOCUS_OFF=0x...   the focused-widget field of the page's window object, when the search below finds none.
// GT5_RIG_NAME_OFF=0x18, GT5_RIG_NAME_CHARS=8, GT5_RIG_CLASS_OFF=0x0C
//                  where an object's name symbol is, where its characters start, and where its script class is
//                  (see "names" below), for a release where a run's log shows other offsets; set, they are not
//                  looked for.
//
// Where each field comes from (Europe 1.00 first; "all" = found by name or pattern in every release, see
// wip_v0102\overhaul\rig\tools\rig_static_check.py, which runs the same search on the ELFs):
//   frames           cellGcm_flip_present_count(): frames put on the display, either renderer (reused: gt5_governor)
//   ticks, held      gt5_ticks.cpp's wrap of GTFramework::Organizer::Impl's per-vblank update (reused): passes, and
//                    whether a tick entry holds the Organizer (menu / transition mode) -- all releases with the class
//   race view        gt5_freecam.cpp's gt5_race_view_age_ms() (reused, on by default): a race camera was drawn
//   car, lap, place  gt5_telemetry.cpp (reused; this file asks for it like the music and Discord parts do)
//   paused           cellPad_race_pause_state() (reused, from gt5_padmap.cpp's read of the race's pause getter), held
//                    through slow frames; since version 4 read whether or not the car's data is fresh
//   F1 menu open     gt5_menu_is_open() (reused)
//   HUD, free camera g_gt5_hud_hidden (F7) and gt5_freecam_state() (F6), reused (version 4)
//   project          the file layer's path lookup (gt5_modfiles.cpp's hook, reused): "projects/gt5/<name>/..." is
//                    loaded when the game starts a project (gttop = the top menu, arcade, ...). Where that hook is
//                    pinned: Europe 1.00 and Europe 2.11 (US 2.11 and 2.17: no project, the pages still come).
//   page             NEW. The game's script natives that change pages -- MRenderContext startPage, pushPage,
//                    insertPage, closePage / popPage (one function, told apart by the argument count), clearPage --
//                    found at load through the code that registers them by name (lwz/lis+addi r4 = the name's
//                    string, r5 = the function's descriptor, then a call). Each descriptor is pointed at a wrapper
//                    here (as gt5_cockpit.cpp / gt5_freecam.cpp do with vtable descriptors) that notes the page
//                    object (argv[0]) and then runs the game's function. Statically: Europe 1.00, Asia 1.00,
//                    Europe 2.11, Europe 2.17, Asia 2.01 all found, same shape.
//                    The page's window: pushPage / closePage get the mRootWindow itself (seen on Europe 1.00);
//                    startPage gets an array (hArray) that leads to it, looked through after the call too, as the
//                    page is made by the call. The page's NAME: the window's name symbol (Europe 1.00: +0x18 ->
//                    characters at +8, settled once a window's script class reads "MRootWindow" the same way; seen
//                    in runs: BootRoot, ConfirmDialog, GTTopRoot, ArcadeRoot, CourseRoot, CarRoot,
//                    EasyModeOptionRoot). Where that doesn't read (Europe 2.11) the place is looked for: a window
//                    whose word leads to a symbol named as a page layout loaded lately (see "names"). A page with
//                    no window or no name yet reads "?" with the argument's address.
//   gpb              the last page layout file loaded (projects/gt5/<project>/gpb/<name>.gpb, through the same
//                    path hook as the project): "gttop/gttoproot" = the top menu, "gtmode/gtmoderoot" = GT Mode
//                    (Europe 1.00 run). The rig tells its screens from the project and this where names are unknown.
//   focus (cursor)   NEW. mRootWindow's focused widget: the field its getFocusWidget reads (found the same way from
//                    the "getFocusWidget" registration: 1.00 +0x218, 2.11 / 2.17 +0x18C, Asia 2.01 +0x184), read
//                    from the top page's window 20 times a second (seen working on Europe 1.00); its name is its own
//                    name symbol, as the page's.
//   phase            worked out here from the above: boot, menu, race_pre (a race view, the car not moved yet and
//                    its lap clock not started: the pre-race screen, the grid, the count-down), racing, race_stopped
//                    (moved in this race, not driving now: the pause, a replay, the end of a quit), finished (the
//                    car's finished flag in this race). A load is not told apart: it reads as the phase before it.
//                    The race view and the car's data are held until kHoldFrames frames have passed without them: a
//                    frame that takes seconds (a loaded PC) is not the end of the race (version 3; before, the phase
//                    flapped racing / race_stopped / menu at 0-30 fps, run 204707).
//   world            NEW (version 3). The player's car and every other car in the world (position, front, right,
//                    race entry), as gt5_telemetry.cpp's radar reads them (gt5_radar_world), for rig.py's driver: it
//                    keeps the other cars' tracks as the road to follow.
#ifndef _WIN32
#error gt5_rigstate.cpp is Windows only (ship.ps1 $notOnLinux)
#endif

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include "../memory/vm_pages.h"

#include <atomic>
#include <mutex>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

#include "ppu_context.h"
#include "gt5_telemetry.h"

extern "C" unsigned char* vm_base;
extern "C" void ppu_register_function(uint64_t addr, void (*fn)(ppu_context*));
extern "C" PPU_THREAD_LOCAL void (*g_trampoline_fn)(void*);
extern "C" uint32_t cellGcm_flip_present_count(void);   // cellGcmSys.c: frames put on the display (any renderer)
extern "C" int cellPad_race_pause_state(void);          // cellPad.c: 1 paused, 0 running, -1 not known
extern "C" long long gt5_race_view_age_ms(void);        // gt5_freecam.cpp: -1 not known
extern "C" int gt5_menu_is_open(void);                  // menu/gt5_menu.cpp
extern "C" volatile long g_gt5_hud_hidden;              // menu/gt5_menu.cpp: [hudoff] the HUD switched off
extern "C" int gt5_freecam_state(void);                 // gt5_freecam.cpp: 0 off, 1 asked for, 2 on
extern "C" void gt5_ticks_wrap_for_rig(void);           // gt5_ticks.cpp
extern "C" int gt5_setting_set(const char* key, const char* value);   // runtime/settings/gt5_settings.c

// GT5_RIG_SET=<file>: settings changed while the game runs, "KEY=VALUE" a line, each new line once. Not stored anywhere: for two
// pictures of the same paused frame with one setting different (rig.py's step set:KEY=VALUE).
static void rig_set_poll()
{
    static const char* const path = getenv("GT5_RIG_SET");
    static long done = 0;
    if (!path || !*path) return;
    FILE* f = fopen(path, "rb");
    if (!f) return;
    char line[256];
    fseek(f, done, SEEK_SET);
    while (fgets(line, sizeof line, f)) {
        const size_t n = strlen(line);
        if (!n || line[n - 1] != '\n') break;             // still being written
        done += (long)n;
        line[strcspn(line, "\r\n")] = 0;
        char* const v = strchr(line, '=');
        if (!v || v == line) continue;
        *v = 0;
        const int changed = gt5_setting_set(line, v + 1);
        fprintf(stderr, "[rig] %s=%s (%s)\n", line, v + 1, changed ? "changed" : "it was that already");
    }
    fclose(f);
}

struct gt5_func_entry {
    uint64_t addr;
    void (*func)(ppu_context*);
    const char* name;
};
extern "C" const gt5_func_entry function_table[];
extern "C" const uint64_t function_table_count;

// ---- the shared block (rig.py reads these offsets: keep both in step; bump kVersion on any change) -------------
#pragma pack(push, 4)
struct RigShared {
    uint32_t magic;              //   0  'GT5R' (0x52355447)
    uint32_t version;            //   4
    uint32_t size;               //   8  sizeof(RigShared)
    uint32_t pid;                //  12
    volatile uint32_t seq;       //  16  odd while being written: read until two reads agree and it is even
    uint32_t updates;            //  20
    uint64_t host_ms;            //  24  GetTickCount64() at this update
    uint64_t start_ms;           //  32  when the feed started
    uint32_t frames;             //  40  frames put on the display
    uint32_t ticks;              //  44  the Organizer's per-vblank passes
    uint32_t race_ticks;         //  48  passes with no tick entry holding it
    int32_t held;                //  52  1 a tick entry holds it (menus, transitions), 0 the race ticks, -1 not known
    float fps;                   //  56  frames a second over the last second
    float tick_hz;               //  60  passes a second over the last second
    int32_t phase;               //  64  kPhase*
    uint32_t phase_seq;          //  68  +1 per phase change
    uint64_t phase_ms;           //  72  host_ms when this phase began
    int64_t race_view_age_ms;    //  80  -1 not known
    int32_t driving;             //  88  the player's car data is fresh
    int32_t paused;              //  92  1 / 0 / -1
    int32_t menu_open;           //  96  the F1 menu is open
    uint32_t found;              // 100  kFound* bits
    uint32_t car_valid;          // 104  GT5T_* bits of the last car read
    float speed_ms;              // 108
    float rpm;                   // 112
    float throttle;              // 116
    float brake;                 // 120
    float steer;                 // 124
    int32_t gear;                // 128
    int32_t lap;                 // 132
    int32_t laps_total;          // 136
    int32_t position;            // 140
    int32_t cars;                // 144
    int32_t finished;            // 148
    uint32_t lap_time_ms;        // 152
    uint32_t last_lap_ms;        // 156
    uint32_t best_lap_ms;        // 160
    uint32_t total_time_ms;      // 164
    float lap_distance_m;        // 168
    float total_distance_m;      // 172
    uint32_t car_seq;            // 176  +1 per fresh car read
    uint32_t race_seq;           // 180  +1 each time a race view starts after the menus
    uint32_t project_seq;        // 184
    uint32_t page_seq;           // 188  +1 per page call
    uint32_t focus_seq;          // 192  +1 per focus change
    int32_t page_depth;          // 196  pages on the active context's stack
    uint32_t page_calls;         // 200
    int32_t last_call;           // 204  kCall*
    uint32_t focus_ptr;          // 208  guest address of the focused widget (0 none)
    uint32_t root_ptr;           // 212  guest address of the top page's object
    char project[32];            // 216
    char page[48];               // 248  the active context's top page
    char focus[48];              // 296  the focused widget's name ("" unknown)
    char pages[160];             // 344  the active context's stack, bottom first, '>' between
    char last_path[96];          // 504  the last file the game looked up
    int32_t radar_count;         // 600  cars within 300 m (nearest first below), -1 no radar
    float radar_ahead[8];        // 604  metres ahead of the player's car (+ ahead)
    float radar_right[8];        // 636  metres to its right (+ right)
    float radar_dir_ahead[8];    // 668  which way that car points, in the player's frame: 1 = the same way as it
    float radar_dir_right[8];    // 700  + pointing to the player's right
    int32_t steer_sure;          // 732  1: steer's left and right were told apart from the controller (telemetry)
    char gpb[48];                // 736  the last page layout loaded: "<project>/<name>" of projects/gt5/<project>/gpb/<name>.gpb
    uint32_t gpb_seq;            // 784  +1 each time that changes
    uint32_t window_ptr;         // 788  guest address of the top page's window (mRootWindow), 0 not found
    // version 3: the car held through slow frames, and where the cars are in the world (for rig.py's driver)
    uint32_t car_update;         // 792  the player's car updates so far (Gt5CarState.seq): about 60 a second of game time
    uint32_t car_frame;          // 796  frames at the last fresh read of the car
    int32_t car_held;            // 800  1: the car fields are the last fresh read, held (fewer than kHoldFrames frames since)
    int32_t world_count;         // 804  cars in world_pos / world_entry, -1 none
    uint32_t world_update;       // 808  car_update when the world positions were read
    float me_pos[3];             // 812  the player's car in the world, metres, z up
    float me_fwd[2];             // 824  its front, a level unit vector
    float me_right[2];           // 832  its right (the radar's, checked against the steering while driving)
    int32_t entry;               // 840  the player's race entry, -1 not known
    float world_pos[16][3];      // 844  the other cars in the world
    int32_t world_entry[16];     // 1036 their race entries (the same car all race)
    // version 4: the port's own switches, for rig.py's steps (its keys: F7, F6)
    int32_t hud_hidden;          // 1100  1: the HUD is switched off (g_gt5_hud_hidden: F7 or the Game page's row)
    int32_t freecam;             // 1104  the free camera (F6): 0 off, 1 asked for, 2 on (gt5_freecam_state)
    uint32_t reserved[30];       // 1108
};
#pragma pack(pop)
static_assert(offsetof(RigShared, host_ms) == 24 && offsetof(RigShared, phase_ms) == 72, "layout");
static_assert(offsetof(RigShared, race_view_age_ms) == 80 && offsetof(RigShared, speed_ms) == 108, "layout");
static_assert(offsetof(RigShared, car_seq) == 176 && offsetof(RigShared, root_ptr) == 212, "layout");
static_assert(offsetof(RigShared, project) == 216 && offsetof(RigShared, pages) == 344, "layout");
static_assert(offsetof(RigShared, radar_count) == 600 && offsetof(RigShared, radar_dir_right) == 700, "layout");
static_assert(offsetof(RigShared, steer_sure) == 732 && sizeof(RigShared) == 1228, "layout");
static_assert(offsetof(RigShared, gpb) == 736 && offsetof(RigShared, gpb_seq) == 784, "layout");
static_assert(offsetof(RigShared, window_ptr) == 788 && offsetof(RigShared, car_update) == 792, "layout");
static_assert(offsetof(RigShared, me_pos) == 812 && offsetof(RigShared, entry) == 840, "layout");
static_assert(offsetof(RigShared, world_pos) == 844 && offsetof(RigShared, world_entry) == 1036, "layout");
static_assert(offsetof(RigShared, hud_hidden) == 1100 && offsetof(RigShared, reserved) == 1108, "layout");
static_assert(sizeof(RigShared) <= 4096, "layout");

namespace {

// 2: gpb, gpb_seq, window_ptr; 3: car_update .. world_entry; 4: hud_hidden, freecam, and paused read whatever the car
const uint32_t kMagic = 0x52355447u, kVersion = 4;
// A slow frame (seconds, on a loaded PC) is not the end of the race: the car's data, the cars around it and the race
// view are held until this many frames have been put on the display without them (the game's own clock, not the
// host's: in run 204707 the phase went racing -> race_stopped -> menu and back every few seconds at 0-30 fps).
const uint32_t kHoldFrames = 20;
const uint32_t kImageLo = 0x00010000, kImageHi = 0x02000000;
enum { kPhaseNone = 0, kPhaseBoot, kPhaseMenu, kPhaseRacePre, kPhaseRacing, kPhaseRaceStopped, kPhaseFinished };
const char* const kPhaseName[] = { "none", "boot", "menu", "race_pre", "racing", "race_stopped", "finished" };
enum { kCallNone = 0, kCallStart, kCallPush, kCallInsert, kCallClose, kCallPop, kCallClear };
const char* const kCallName[] = { "none", "start", "push", "insert", "close", "pop", "clear" };
enum {
    kFoundTelemetry = 1, kFoundTicks = 2, kFoundRaceView = 4, kFoundPages = 8, kFoundPaths = 16, kFoundFocus = 32,
    kFoundRootVt = 64, kFoundRadar = 128, kFoundNames = 256,
};

int s_on = -1;                      // GT5_RIG (read once)
bool s_probe;
std::atomic<bool> s_paths_on{false};
std::atomic<uint32_t> s_ticks{0}, s_race_ticks{0};
std::atomic<int> s_held{-1};
std::atomic<uint32_t> s_found{0};

// ---- guest memory ----------------------------------------------------------------------------------------------
uint32_t rd32(uint32_t ea)
{
    uint32_t v;
    memcpy(&v, vm_base + ea, 4);
    return __builtin_bswap32(v);
}
void wr32(uint32_t ea, uint32_t v)
{
    v = __builtin_bswap32(v);
    memcpy(vm_base + ea, &v, 4);
}
bool in_image(uint32_t ea) { return ea >= kImageLo && ea < kImageHi && (ea & 3) == 0; }

// Guest memory is reserved whole but committed only where the game has memory, and the runtime's fault handler
// (boot_main.cpp vm_commit_veh) commits any page that is touched. The name search below follows words it can't
// vouch for (a float like 1.0f looks like an address), so it reads only pages that are already committed: asked of
// Windows once per 4 KB page (VirtualQuery), "committed" kept, "not" kept for about 2 s (s_gen moves on). Not asked
// at all where the runtime knows which pages are there (vm_pages.h): one answer held the whole game up to 1 ms.
std::atomic<uint8_t>* s_mem;        // per guest 4 KB page: 0 not asked, 1 committed, else the s_gen it wasn't in
std::atomic<uint8_t> s_gen{2};
bool committed(uint32_t ea)
{
    if (g_vm_pages_exact) return vm_page_there(ea >> 16) != 0;
    if (!s_mem) return false;
    std::atomic<uint8_t>& e = s_mem[ea >> 12];
    const uint8_t k = e.load(std::memory_order_relaxed), g = s_gen.load(std::memory_order_relaxed);
    if (k == 1) return true;
    if (k == g) return false;
    MEMORY_BASIC_INFORMATION mbi;
    const DWORD kRead = PAGE_READONLY | PAGE_READWRITE | PAGE_WRITECOPY | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE |
                        PAGE_EXECUTE_WRITECOPY;
    const bool ok = VirtualQuery(vm_base + ea, &mbi, sizeof mbi) == sizeof mbi && mbi.State == MEM_COMMIT &&
                    (mbi.Protect & kRead) && !(mbi.Protect & (PAGE_GUARD | PAGE_NOACCESS));
    e.store(ok ? 1 : g, std::memory_order_relaxed);
    return ok;
}
// n bytes at ea can be read without committing anything (n <= 4096).
bool readable(uint32_t ea, uint32_t n)
{
    if (ea < 0x10000 || ea + n < ea || ea + n > 0xF0000000u) return false;
    if (ea >= 0xC0000000u && ea < 0xD0000000u) return false;   // the RSX's local memory window: not objects
    return committed(ea) && committed(ea + n - 1);
}
// A pointer worth following: aligned, and 0x140 bytes there readable (the most the search reads of one object).
bool plausible(uint32_t ea) { return (ea & 3) == 0 && readable(ea, 0x140); }
bool has_vptr(uint32_t obj) { return (obj & 3) == 0 && readable(obj, 4) && in_image(rd32(obj)); }

int16_t s16(uint32_t x) { return (int16_t)(x & 0xFFFF); }

void (*lifted(uint32_t code))(ppu_context*)
{
    for (uint64_t i = 0; i < function_table_count; i++)
        if (function_table[i].addr == code) return function_table[i].func;
    return nullptr;
}

void drain(ppu_context* ctx)
{
    while (g_trampoline_fn) {
        void (*tf)(void*) = g_trampoline_fn;
        g_trampoline_fn = nullptr;
        tf(ctx);
    }
}

// The class name of an object's vptr (Itanium: vptr-4 = typeinfo, typeinfo+4 = the mangled name), "" if none.
std::string class_of(uint32_t vptr)
{
    if (!in_image(vptr)) return "";
    const uint32_t ti = rd32(vptr - 4);
    if (!in_image(ti)) return "";
    const uint32_t nm = rd32(ti + 4);
    if (nm < kImageLo || nm >= kImageHi) return "";
    std::string s;
    for (uint32_t i = 0; i < 80; i++) {
        const unsigned char c = vm_base[nm + i];
        if (!c) break;
        if (c < 0x20 || c > 0x7E) return "";
        s += (char)c;
    }
    return s;
}

// ---- finding the page natives (wip_v0102\overhaul\rig\tools\rig_static_check.py does the same on the ELFs) -------
std::vector<uint32_t> s_tocs;

// Every "\0name\0" in the image: the start of the name.
std::vector<uint32_t> strings_of(const char* name)
{
    std::vector<uint32_t> out;
    const size_t n = strlen(name);
    const unsigned char* lo = vm_base + kImageLo + 1;
    const unsigned char* hi = vm_base + kImageHi - n - 1;
    for (const unsigned char* p = lo; p < hi; p++) {
        p = (const unsigned char*)memchr(p, name[0], (size_t)(hi - p));
        if (!p) break;
        if (p[-1] == 0 && p[n] == 0 && memcmp(p, name, n) == 0) out.push_back((uint32_t)(p - vm_base));
    }
    return out;
}

// Table-of-contents bases: the second word of function descriptors {code, toc}, kept when 20 or more share it.
void find_tocs()
{
    std::unordered_map<uint32_t, int> cnt;
    for (uint32_t ea = kImageLo; ea + 8 <= kImageHi; ea += 4) {
        const uint32_t c = rd32(ea), t = rd32(ea + 4);
        if (c >= kImageLo && c < t && t < kImageHi && !(c & 3) && !(t & 3)) cnt[t]++;
    }
    for (const auto& kv : cnt)
        if (kv.second >= 20) s_tocs.push_back(kv.first);
}

// The GPR an instruction writes (common integer forms), -1 if none.
int writes(uint32_t x)
{
    const uint32_t op = x >> 26, rt = (x >> 21) & 31, ra = (x >> 16) & 31;
    switch (op) {
    case 7: case 8: case 12: case 13: case 14: case 15: case 32: case 33: case 34: case 35:
    case 40: case 41: case 42: case 43: case 46: case 58:
        return (int)rt;
    case 20: case 21: case 23: case 24: case 25: case 26: case 27: case 28: case 29: case 30:
        return (int)ra;
    case 31: {
        const uint32_t xo = (x >> 1) & 0x3FF;
        static const uint16_t kRa[] = { 444, 28, 60, 124, 284, 316, 412, 476, 986, 954, 922, 24, 536, 792, 824, 26, 58,
                                        27, 539, 794 };
        static const uint16_t kRt[] = { 266, 40, 8, 136, 138, 200, 202, 234, 235, 459, 491, 104, 23, 21, 87, 279, 311,
                                        343, 375, 339, 19, 75, 11, 9, 73, 457, 489, 233 };
        for (uint16_t v : kRa) if (xo == v) return (int)ra;
        for (uint16_t v : kRt) if (xo == v) return (int)rt;
        return -1;
    }
    default:
        return -1;
    }
}

bool volatile_reg(int r) { return r == 0 || (r >= 3 && r <= 12); }

// The constant `reg` holds just before the instruction at `at`, followed back through lis / addi / ori / mr and a
// load from the TOC `toc`; 0 when it can't be told.
uint32_t value_of(int reg, uint32_t at, uint32_t toc, int depth = 0)
{
    if (depth > 4) return 0;
    for (int k = 1; k <= 200; k++) {
        const uint32_t ea = at - 4u * (uint32_t)k;
        if (ea < kImageLo) return 0;
        const uint32_t x = rd32(ea);
        if ((x >> 26) == 18 && (x & 1)) {               // a call: the volatile registers are gone
            if (volatile_reg(reg)) return 0;
            continue;
        }
        if (writes(x) != reg) continue;
        const uint32_t op = x >> 26, rt = (x >> 21) & 31, ra = (x >> 16) & 31, imm = x & 0xFFFF;
        if (op == 15) {                                 // lis / addis
            if (!ra) return imm << 16;
            const uint32_t b = value_of((int)ra, ea, toc, depth + 1);
            return b ? b + ((uint32_t)(int32_t)s16(imm) << 16) : 0;
        }
        if (op == 14) {                                 // li / addi
            if (!ra) return (uint32_t)(int32_t)s16(imm);
            const uint32_t b = value_of((int)ra, ea, toc, depth + 1);
            return b ? b + (uint32_t)(int32_t)s16(imm) : 0;
        }
        if (op == 24) {                                 // ori
            const uint32_t b = value_of((int)rt, ea, toc, depth + 1);
            return b ? (b | imm) : 0;
        }
        if (op == 32 && ra == 2 && toc) {               // lwz reg,d(r2)
            const uint32_t e = toc + (uint32_t)(int32_t)s16(imm);
            return in_image(e) ? rd32(e) : 0;
        }
        if (op == 31 && ((x >> 1) & 0x3FF) == 444 && rt == ((x >> 11) & 31))   // mr
            return value_of((int)rt, ea, toc, depth + 1);
        return 0;
    }
    return 0;
}

uint32_t bl_target(uint32_t ea, uint32_t x)
{
    if ((x >> 26) != 18 || (x & 3) != 1) return 0;
    int32_t li = (int32_t)(x & 0x03FFFFFC);
    if (li & 0x02000000) li -= 0x04000000;
    return ea + (uint32_t)li;
}

struct Reg {
    uint32_t opd = 0, code = 0, define = 0;
};

// The descriptor registered under `name` with r4 = the name, r5 = the descriptor, then a call (the define
// function). Only registrations whose call goes to `define` when that is given.
std::vector<Reg> find_registration(const char* name)
{
    std::vector<Reg> out;
    const std::vector<uint32_t> strs = strings_of(name);
    if (strs.empty()) return out;
    auto is_name = [&](uint32_t v) {
        for (uint32_t s : strs) if (s == v) return true;
        return false;
    };
    std::vector<uint32_t> cand;
    for (uint32_t ea = kImageLo; ea < kImageHi; ea += 4) {
        const uint32_t x = rd32(ea), op = x >> 26;
        const bool via_toc = op == 32 && ((x >> 21) & 31) == 4 && ((x >> 16) & 31) == 2;
        bool via_addi = false;
        if (op == 14 && ((x >> 21) & 31) == 4)
            for (uint32_t s : strs) if ((s & 0xFFFF) == (x & 0xFFFF)) via_addi = true;
        if (!via_toc && !via_addi) continue;
        // lwz r4,d(r2): only the TOCs whose word at d is the name (cheap; the full check below is not)
        cand.clear();
        if (via_toc) {
            for (uint32_t toc : s_tocs) {
                const uint32_t e = toc + (uint32_t)(int32_t)s16(x);
                if (in_image(e) && is_name(rd32(e))) cand.push_back(toc);
            }
            if (cand.empty()) continue;
        } else {
            cand.push_back(0);
        }
        uint32_t b_ea = 0, define = 0;
        for (uint32_t k = 1; k <= 6 && !b_ea; k++)
            if (uint32_t t = bl_target(ea + 4 * k, rd32(ea + 4 * k))) { b_ea = ea + 4 * k; define = t; }
        if (!b_ea) continue;
        for (size_t i = 0; i < cand.size(); i++) {
            const uint32_t toc = cand[i];
            if (!is_name(value_of(4, b_ea, toc))) continue;
            const uint32_t opd = value_of(5, b_ea, toc);
            if (!in_image(opd)) continue;
            const uint32_t code = rd32(opd), otoc = rd32(opd + 4);
            if (!in_image(code) || !in_image(otoc)) continue;
            Reg r;
            r.opd = opd; r.code = code; r.define = define;
            out.push_back(r);
            break;
        }
    }
    return out;
}

// The field getFocusWidget reads: a function the getter's glue calls that does "mr r31,r3" and then
// "lwz r3,D(r31)" (1.00: 0x00606910 reads +0x218).
uint32_t focus_field(uint32_t getter)
{
    for (uint32_t k = 0; k < 32; k++) {
        const uint32_t a = getter + 4 * k;
        const uint32_t t = bl_target(a, rd32(a));
        if (!in_image(t)) continue;
        bool mr = false;
        for (uint32_t j = 0; j < 12; j++) {
            const uint32_t y = rd32(t + 4 * j);
            if (y == 0x7C7F1B78u) mr = true;                                   // mr r31,r3
            else if (mr && (y & 0xFFFF0000u) == 0x807F0000u) return y & 0xFFFF;   // lwz r3,D(r31)
        }
    }
    return 0;
}

// A class's primary vtable as objects point at it (the first function slot), by its RTTI name; 0 if none or two.
uint32_t find_vptr(const char* name)
{
    uint32_t found = 0;
    for (uint32_t s : strings_of(name)) {
        for (uint32_t h = kImageLo; h + 4 <= kImageHi; h += 4) {
            if (rd32(h) != s) continue;
            const uint32_t ti = h - 4;
            for (uint32_t v = kImageLo + 4; v + 4 <= kImageHi; v += 4) {
                if (rd32(v) != ti || rd32(v - 4) != 0) continue;
                if (found && found != v + 4) return 0;
                found = v + 4;
            }
        }
    }
    return found;
}

// ---- names ---------------------------------------------------------------------------------------------------------
// GT5's script objects keep their name as a symbol. Europe 1.00 (read off probe runs): a window's word at +0x18
// points at it, its characters at +8 (inline under 16 characters, else one pointer away); the window's script class
// (the word at +0x0C, an hClass) names itself the same way: "MRootWindow". Where that doesn't read (Europe 2.11,
// whose mRootWindow is 0x8C shorter), the place is looked for: a page's window is named after the page layout
// loaded for it ("boot/bootroot" <-> "BootRoot", case aside), so its first words are tried as symbols (characters
// at +0..+0x1C, inline or one pointer away) until one reads as the name of a page layout loaded lately, at each page
// call and each page layout that comes. Once settled (s_names = 1) every page and focused widget is named that way.
// GT5_RIG_NAME_OFF / GT5_RIG_NAME_CHARS / GT5_RIG_CLASS_OFF set the offsets (and turn the search off).
uint32_t s_root_vt;                  // mRootWindow's vptr value
uint32_t s_name_off = 0x18, s_name_chars = 8, s_class_off = 0x0C, s_class_name_off = 0x18;
int s_names = -1;                    // -1 not settled yet, 1 names are read
int s_names_tries;
bool s_names_fixed;                  // the offsets come from the environment
uint32_t s_names_gen;                // moves on when names settle (the writer names the focus again)
std::vector<std::string> s_layouts;  // page layouts (gpb, "<project>/<name>") loaded lately, newest last
const int kNamesSay = 3, kNamesLate = 30;
void rename_pages();                 // (the page model) pages named "?<address>" so far get their names

bool name_char(unsigned char c) { return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_'; }

// A name of 1..47 characters with a NUL after it, at ea.
bool name_at(uint32_t ea, char* out, size_t cap)
{
    if (!readable(ea, 48)) return false;
    const unsigned char* p = vm_base + ea;
    if (!((p[0] >= 'A' && p[0] <= 'Z') || (p[0] >= 'a' && p[0] <= 'z') || p[0] == '_')) return false;
    size_t n = 1;
    while (n < 48 && name_char(p[n])) n++;
    if (n >= 48 || p[n] != 0 || n + 1 > cap) return false;
    memcpy(out, p, n);
    out[n] = 0;
    return true;
}
// A symbol's characters at +chars: inline, or, for a long name, where the word there points (the old probe's
// strings: names under 16 characters inline, "getFocusedWidget" / "free_cursor_mode" one pointer away).
bool sym_text_at(uint32_t sym, uint32_t chars, char* out, size_t cap)
{
    if ((sym & 3) || !readable(sym, chars + 4)) return false;
    if (name_at(sym + chars, out, cap)) return true;
    const uint32_t p = rd32(sym + chars);
    return p >= 0x10000 && name_at(p, out, cap);
}
bool sym_text(uint32_t sym, char* out, size_t cap) { return sym_text_at(sym, s_name_chars, out, cap); }
bool own_name(uint32_t obj, char* out, size_t cap)
{
    return (obj & 3) == 0 && readable(obj, s_name_off + 4) && sym_text(rd32(obj + s_name_off), out, cap);
}
bool class_name(uint32_t obj, char* out, size_t cap)
{
    if ((obj & 3) || !readable(obj, s_class_off + 4)) return false;
    const uint32_t h = rd32(obj + s_class_off);
    return (h & 3) == 0 && readable(h, s_class_name_off + 4) && sym_text(rd32(h + s_class_name_off), out, cap);
}
bool is_window(uint32_t ea) { return s_root_vt && (ea & 3) == 0 && readable(ea, 0x40) && rd32(ea) == s_root_vt; }

// Under s_mx (all below are). The page layout loaded lately that a name is, case aside ("boot/bootroot" for
// "BootRoot"); exact = the name's letters must differ in case from the file's (a script name, not a file name).
const char* layout_of(const char* nm, bool exact_case_differs)
{
    for (size_t i = s_layouts.size(); i-- > 0;) {
        const char* leaf = strrchr(s_layouts[i].c_str(), '/');
        leaf = leaf ? leaf + 1 : s_layouts[i].c_str();
        if (_stricmp(leaf, nm) == 0 && (!exact_case_differs || strcmp(leaf, nm) != 0)) return s_layouts[i].c_str();
    }
    return nullptr;
}
std::string layouts_text()
{
    std::string s;
    for (const std::string& l : s_layouts) s += (s.empty() ? "" : ", ") + l;
    return s.empty() ? "none yet" : s;
}

// For the log: the window's first words that lead to a name, as "+0x18 -> "BootRoot" (+8)" (at most 12).
std::string name_candidates(uint32_t win)
{
    std::string s;
    int n = 0;
    char nm[48], b[96];
    for (uint32_t o = 0; o < 0x80 && n < 12; o += 4) {
        if (!readable(win + o, 4)) break;
        const uint32_t p = rd32(win + o);
        if (!p || (p & 3)) continue;
        for (uint32_t c = 0; c <= 0x1C; c += 4)
            if (sym_text_at(p, c, nm, sizeof nm) && strlen(nm) >= 3) {
                snprintf(b, sizeof b, "%s+0x%X -> \"%s\" (+%u)", n ? ", " : "", o, nm, c);
                s += b;
                n++;
                break;
            }
    }
    return n ? s : "none";
}

// The window's own name among its first words: a symbol that reads as a page layout loaded lately. A name whose
// letters differ in case from the file's ("BootRoot") is taken before one that is the file's name itself.
bool find_name_place(uint32_t win, uint32_t* off, uint32_t* chars, char* nm, size_t cap, const char** layout)
{
    for (int pass = 0; pass < 2; pass++)
        for (uint32_t o = 0; o < 0x80; o += 4) {
            if (!readable(win + o, 4)) break;
            const uint32_t p = rd32(win + o);
            if (!p || (p & 3)) continue;
            for (uint32_t c = 0; c <= 0x1C; c += 4)
                if (sym_text_at(p, c, nm, cap) && (*layout = layout_of(nm, pass == 0)) != nullptr) {
                    *off = o;
                    *chars = c;
                    return true;
                }
        }
    return false;
}

// The window's class, named "MRootWindow", one word and then one more away (for the log line; names don't need it).
bool find_class_place(uint32_t win, char* cls, size_t cap)
{
    for (uint32_t o = 4; o < 0x80; o += 4) {
        if (!readable(win + o, 4)) break;
        const uint32_t h = rd32(win + o);
        if (!h || (h & 3) || in_image(h) || !readable(h, 0x80)) continue;
        for (uint32_t c = 0; c < 0x80; c += 4)
            if (sym_text(rd32(h + c), cls, cap) && _stricmp(cls, "MRootWindow") == 0) {
                s_class_off = o;
                s_class_name_off = c;
                return true;
            }
    }
    cls[0] = 0;
    return false;
}

void names_settled()
{
    s_names = 1;
    s_names_gen++;
    s_found.fetch_or(kFoundNames);
    rename_pages();
}

// One window tried: true if names are settled now. As on Europe 1.00, the window's own name and its class's name
// reading the usual way settle it at once (that can come before the page's layout is loaded); else the own name
// must be a page layout's, read the usual way or found among the window's words.
bool names_try(uint32_t win)
{
    char own[48] = "", cls[48] = "";
    const bool go = own_name(win, own, sizeof own), gc = class_name(win, cls, sizeof cls);
    const char* layout = go ? layout_of(own, false) : nullptr;
    if (go && gc) {
        fprintf(stderr, "[rig] page names: a window's name is the symbol at +0x%X (characters at +%u): \"%s\"%s%s; its "
                        "class (+0x%X) reads \"%s\" the same way%s\n", s_name_off, s_name_chars, own,
                layout ? " = page layout " : "", layout ? layout : "", s_class_off, cls,
                _stricmp(cls, "MRootWindow") == 0 ? "" : " (not MRootWindow: a script class)");
        names_settled();
        return true;
    }
    if (go && layout) {
        fprintf(stderr, "[rig] page names: a window's name is the symbol at +0x%X (characters at +%u): \"%s\" = page "
                        "layout %s; its class doesn't read that way (+0x%X)\n", s_name_off, s_name_chars, own, layout,
                s_class_off);
        names_settled();
        return true;
    }
    if (s_names_fixed) return false;
    uint32_t o = 0, c = 0;
    char nm[48] = "";
    if (!find_name_place(win, &o, &c, nm, sizeof nm, &layout)) return false;
    char was[96];
    if (go) snprintf(was, sizeof was, "+0x%X / +%u read \"%s\"", s_name_off, s_name_chars, own);
    else snprintf(was, sizeof was, "+0x%X / +%u didn't read", s_name_off, s_name_chars);
    s_name_off = o;
    s_name_chars = c;
    const bool cl = class_name(win, cls, sizeof cls) || find_class_place(win, cls, sizeof cls);
    char ct[96];
    if (cl) snprintf(ct, sizeof ct, "(+0x%X, then +0x%X) reads \"%s\"", s_class_off, s_class_name_off, cls);
    else snprintf(ct, sizeof ct, "wasn't found (no \"MRootWindow\" two words away)");
    fprintf(stderr, "[rig] page names: found by the page layout: a window's name is the symbol at +0x%X (characters at "
                    "+%u): \"%s\" = page layout %s (%s); its class %s\n", o, c, nm, layout, was, ct);
    names_settled();
    return true;
}

// A try that didn't settle names: the first ones are said with what the window has (its words that lead to names
// show where the name is if the search missed it); tried again at the next page call or page layout.
void names_failed(uint32_t win, const char* when)
{
    s_names_tries++;
    if (s_names_tries > kNamesSay && s_names_tries != kNamesLate) return;
    char own[48] = "", cls[48] = "";
    own_name(win, own, sizeof own);
    class_name(win, cls, sizeof cls);
    if (s_names_tries == kNamesLate) {
        fprintf(stderr, "[rig] page names: still none after %d tries (last window 0x%08X; page layouts: %s): pages read "
                        "\"?<address>\", the rig tells screens by project and page layout\n", kNamesLate, win,
                layouts_text().c_str());
        return;
    }
    fprintf(stderr, "[rig] page names: not read yet (%s; window 0x%08X through +0x%X / +%u: own \"%s\", class \"%s\"; "
                    "page layouts so far: %s); its words that lead to names: %s\n", when, win, s_name_off, s_name_chars,
            own, cls, layouts_text().c_str(), name_candidates(win).c_str());
}

bool check_names(uint32_t win, const char* when)
{
    if (s_names == 1) return true;
    if (names_try(win)) return true;
    names_failed(win, when);
    return false;
}
bool window_name(uint32_t win, char* out, size_t cap, const char* when)
{
    return check_names(win, when) && own_name(win, out, cap);
}

// ---- the window of a page argument ---------------------------------------------------------------------------------
// pushPage and closePage are given the page's window (an mRootWindow); startPage, and pushPage at boot, an array
// (hArray) that leads to it, possibly only once the call has made the page. The array's own words (up to the next
// object of its class), the words those point at, and one level further are looked through, nearest first; the
// path that led to a window is kept and tried first from then on ("[rig] page arrays: ...").
struct Hops {
    int n = -1;
    uint16_t off[3] = {};
};
Hops s_arr;

std::string hops_text(const Hops& h)
{
    std::string s = "argv[0]";
    char b[32];
    for (int i = 0; i < h.n; i++) {
        snprintf(b, sizeof b, " -> word at +0x%X", h.off[i]);
        s += b;
    }
    return s + " = the window";
}

uint32_t follow(uint32_t a0, const Hops& h)
{
    uint32_t cur = a0;
    for (int i = 0; i < h.n; i++) {
        if ((cur & 3) || !readable(cur, (uint32_t)h.off[i] + 4)) return 0;
        cur = rd32(cur + h.off[i]);
    }
    return is_window(cur) ? cur : 0;
}

uint32_t window_of(uint32_t a0)
{
    if (!s_root_vt || !a0) return 0;
    if (is_window(a0)) return a0;
    if (!has_vptr(a0) || !readable(a0, 0x40)) return 0;
    if (s_arr.n > 0)
        if (uint32_t w = follow(a0, s_arr)) return w;
    const uint32_t vt = rd32(a0);
    struct Node {
        uint32_t ea;
        Hops h;
    };
    std::vector<Node> cur, next;
    for (uint32_t o = 4; o < 0x40; o += 4) {
        const uint32_t w = rd32(a0 + o);
        if (w == vt) break;                       // the next object of the same class starts here
        Node nd;
        nd.ea = w;
        nd.h.n = 1;
        nd.h.off[0] = (uint16_t)o;
        cur.push_back(nd);
    }
    for (int level = 1; level <= 3 && !cur.empty(); level++) {
        next.clear();
        for (const Node& nd : cur) {
            if (is_window(nd.ea)) {
                const bool again = s_arr.n >= 0;
                s_arr = nd.h;
                static unsigned said;
                if (said < 20) {
                    said++;
                    fprintf(stderr, "[rig] page arrays: a page given as an array leads to its window through %s%s\n",
                            hops_text(s_arr).c_str(), again ? " (changed)" : "");
                }
                return nd.ea;
            }
            if (level == 3 || nd.ea == a0 || (nd.ea & 3) || in_image(nd.ea) || !readable(nd.ea, 0x40)) continue;
            for (uint32_t o = 0; o < 0x40; o += 4) {
                Node c = nd;
                c.ea = rd32(nd.ea + o);
                c.h.off[c.h.n++] = (uint16_t)o;
                next.push_back(c);
            }
        }
        cur.swap(next);
    }
    return 0;
}

// ---- probe output (GT5_RIG_PROBE=1; bounded) ----------------------------------------------------------------------
std::string words_text(uint32_t ea, uint32_t n)
{
    if ((ea & 3) || !readable(ea, 4 * n)) return "(not readable)";
    std::string s;
    char b[24];
    for (uint32_t i = 0; i < n; i++) {
        snprintf(b, sizeof b, "%s+%02X %08X", i ? " " : "", 4 * i, rd32(ea + 4 * i));
        s += b;
    }
    return s;
}

std::string bytes_text(uint32_t ea, uint32_t n)
{
    if (!readable(ea, n)) return "(not readable)";
    std::string hex, asc;
    char b[8];
    for (uint32_t i = 0; i < n; i++) {
        const unsigned char c = vm_base[ea + i];
        snprintf(b, sizeof b, "%02X", c);
        hex += b;
        if ((i & 3) == 3) hex += ' ';
        asc += (c >= 0x20 && c < 0x7F) ? (char)c : '.';
    }
    return hex + "|" + asc + "|";
}

// An object as the probe shows it: its C++ class, its own name and its script class's name (the +0x18 / +0x0C rule).
std::string ident_text(uint32_t obj)
{
    char nm[48] = "", cls[48] = "";
    own_name(obj, nm, sizeof nm);
    class_name(obj, cls, sizeof cls);
    char b[200];
    snprintf(b, sizeof b, "%s, own name \"%s\", class name \"%s\"",
             has_vptr(obj) ? class_of(rd32(obj)).c_str() : "no vptr", nm, cls);
    return b;
}

void probe_object(const char* what, uint32_t obj)
{
    const uint32_t s = readable(obj, s_name_off + 4) ? rd32(obj + s_name_off) : 0;
    const uint32_t c = readable(obj, s_class_off + 4) ? rd32(obj + s_class_off) : 0;
    const uint32_t cs = c && (c & 3) == 0 && readable(c, s_class_name_off + 4) ? rd32(c + s_class_name_off) : 0;
    fprintf(stderr, "[rig-probe]   %s 0x%08X (%s)\n", what, obj, ident_text(obj).c_str());
    fprintf(stderr, "[rig-probe]     +0x%02X -> 0x%08X: %s\n", s_name_off, s, bytes_text(s, 0x30).c_str());
    fprintf(stderr, "[rig-probe]     +0x%02X -> 0x%08X -> +0x%02X -> 0x%08X: %s\n", s_class_off, c, s_class_name_off,
            cs, bytes_text(cs, 0x30).c_str());
    fprintf(stderr, "[rig-probe]     words %s\n", words_text(obj, 32).c_str());
    fprintf(stderr, "[rig-probe]     words that lead to names: %s\n", name_candidates(obj).c_str());
}

// Where an array argument leads: its words, then for each word that points at readable memory, that memory's words
// and the objects found there.
void probe_holder(uint32_t a0)
{
    fprintf(stderr, "[rig-probe]   argv[0] words %s\n", words_text(a0, 16).c_str());
    if (!has_vptr(a0) || !readable(a0, 0x40)) return;
    const uint32_t vt = rd32(a0);
    for (uint32_t o = 4; o < 0x40; o += 4) {
        const uint32_t w = rd32(a0 + o);
        if (w == vt) break;
        if (!w || (w & 3) || in_image(w) || !readable(w, 0x40)) continue;
        fprintf(stderr, "[rig-probe]   argv[0] +0x%02X -> 0x%08X: %s\n", o, w, words_text(w, 16).c_str());
        for (uint32_t o2 = 0; o2 < 0x40; o2 += 4) {
            const uint32_t v = rd32(w + o2);
            if (has_vptr(v)) fprintf(stderr, "[rig-probe]     +0x%02X -> 0x%08X (%s)\n", o2, v, ident_text(v).c_str());
        }
    }
}

// ---- the page model -----------------------------------------------------------------------------------------------
struct Page {
    uint32_t obj = 0;        // argv[0] of the call
    uint32_t window = 0;     // its mRootWindow: obj itself, or found from the array obj is; 0 not (yet) found
    int kind = 0;
    uint64_t t_ms = 0;       // when the call came
    bool told = false;       // the probe has said no window was found
    char name[48] = "";      // the window's name, else "?<argv[0]>"
};
struct Ctx {
    uint32_t key = 0;
    std::vector<Page> stack;
};

std::mutex s_mx;                     // everything below, and the shared block's text fields
std::vector<Ctx> s_ctx;              // render contexts seen, in order
int s_active = -1;                   // the context of the last start / push / insert
uint32_t s_page_calls, s_page_seq;
int s_last_call;
uint32_t s_focus_off;                // mRootWindow's focused-widget field
char s_project[32], s_last_path[96], s_gpb[48];
uint32_t s_project_seq, s_gpb_seq;
uint32_t s_opd[5];
void (*s_fn[5])(ppu_context*);

uint32_t context_key(uint32_t self)
{
    if (!plausible(self)) return self;
    const uint32_t w = rd32(self);
    if (in_image(w)) return self;                    // self is the object
    if (plausible(w) && in_image(rd32(w))) return w; // self holds the object
    return self;
}

Ctx& context_for(uint32_t key)
{
    for (Ctx& c : s_ctx)
        if (c.key == key) return c;
    if (s_ctx.size() >= 8) {
        s_ctx.erase(s_ctx.begin());
        s_active = s_active > 0 ? s_active - 1 : -1;
    }
    s_ctx.push_back(Ctx());
    s_ctx.back().key = key;
    return s_ctx.back();
}

void name_page(Page& pg)
{
    pg.window = window_of(pg.obj);
    if (!pg.window || !window_name(pg.window, pg.name, sizeof pg.name, "a page call"))
        snprintf(pg.name, sizeof pg.name, "?%08X", pg.obj);
}

std::string stack_text(const Ctx& c)
{
    std::string s;
    for (const Page& p : c.stack) {
        if (!s.empty()) s += ">";
        s += p.name;
    }
    return s;
}

// Names have just settled: the pages named "?<address>" so far are named now.
void rename_pages()
{
    char nm[48];
    for (size_t ci = 0; ci < s_ctx.size(); ci++) {
        bool any = false;
        for (Page& p : s_ctx[ci].stack)
            if (p.window && own_name(p.window, nm, sizeof nm) && strcmp(nm, p.name) != 0) {
                snprintf(p.name, sizeof p.name, "%s", nm);
                any = true;
            }
        if (any) {
            s_page_seq++;
            fprintf(stderr, "[rig] pages named now: context %zu: %s\n", ci, stack_text(s_ctx[ci]).c_str());
        }
    }
}

// A page whose window wasn't found at its call, looked for again: after the call returns, then by the writer for
// 5 s (a page may be made after its call). True if it was found now.
bool resolve(Page& pg, int ci, const char* when)
{
    if (pg.window || !pg.obj) return false;
    const uint32_t w = window_of(pg.obj);
    if (!w) return false;
    pg.window = w;
    char nm[48];
    if (window_name(w, nm, sizeof nm, when)) snprintf(pg.name, sizeof pg.name, "%s", nm);
    s_page_seq++;
    static unsigned said;
    if (said < 4000) {
        said++;
        fprintf(stderr, "[rig] page %s 0x%08X is %s (window 0x%08X, found %s; context %d: %s)\n", kCallName[pg.kind],
                pg.obj, pg.name, w, when, ci, stack_text(s_ctx[(size_t)ci]).c_str());
    }
    static unsigned shown;
    if (s_probe && shown < 6) {
        shown++;
        probe_object("window", w);
    }
    return true;
}

void probe_missing(Page& pg, const char* when)
{
    static unsigned shown;
    if (!s_probe || pg.told || shown >= 10) return;
    pg.told = true;
    shown++;
    fprintf(stderr, "[rig-probe]   %s: no window found from argv[0] 0x%08X (page %s %s)\n", when, pg.obj,
            kCallName[pg.kind], pg.name);
    probe_holder(pg.obj);
}

// Before the game's function runs; returns argv[0] (0 none).
uint32_t page_call(int kind, ppu_context* ctx)
{
    const uint32_t self = (uint32_t)ctx->gpr[4], argc = (uint32_t)ctx->gpr[5], argv = (uint32_t)ctx->gpr[6];
    const uint32_t a0 = argc >= 1 && plausible(argv) ? rd32(argv) : 0;
    if (kind == kCallClose && argc == 0) kind = kCallPop;   // closePage and popPage share one function
    std::lock_guard<std::mutex> lk(s_mx);
    s_page_calls++;
    s_page_seq++;
    s_last_call = kind;
    Ctx& c = context_for(context_key(self));
    const int ci = (int)(&c - &s_ctx[0]);
    Page pg;
    pg.obj = a0;
    pg.kind = kind;
    pg.t_ms = GetTickCount64();
    if (a0 && kind != kCallClear) name_page(pg);
    if (s_probe) {
        static unsigned lines, full[7];
        if (lines < 400) {
            lines++;
            fprintf(stderr, "[rig-probe] page %s: self 0x%08X (%s) argc %u argv 0x%08X argv[0] 0x%08X (%s) window "
                            "0x%08X name %s\n", kCallName[kind], self, class_of(plausible(self) ? rd32(self) : 0).c_str(),
                    argc, argv, a0, class_of(has_vptr(a0) ? rd32(a0) : 0).c_str(), pg.window, a0 ? pg.name : "-");
            if (a0 && full[kind] < 4) {
                full[kind]++;
                if (is_window(a0)) {
                    probe_object("window", a0);
                    for (uint32_t o = 0x30; o <= 0x3C; o += 4) {
                        const uint32_t w = rd32(a0 + o);
                        if (has_vptr(w))
                            fprintf(stderr, "[rig-probe]     window +0x%02X -> 0x%08X (%s)\n", o, w, ident_text(w).c_str());
                    }
                } else {
                    probe_holder(a0);
                }
            }
        }
    }
    switch (kind) {
    case kCallStart:
        c.stack.clear();
        if (a0) c.stack.push_back(pg);
        s_active = ci;
        break;
    case kCallPush:
        if (a0) c.stack.push_back(pg);
        s_active = ci;
        break;
    case kCallInsert:   // under the top page (a page made ready behind the one shown)
        if (a0) c.stack.insert(c.stack.empty() ? c.stack.end() : c.stack.end() - 1, pg);
        s_active = ci;
        break;
    case kCallClose:    // given the window: a page started from an array is matched by the window found for it
        for (size_t i = c.stack.size(); i-- > 0;) {
            const Page& q = c.stack[i];
            if (q.obj == a0 || (q.window && (q.window == a0 || q.window == pg.window))) {
                c.stack.erase(c.stack.begin() + (ptrdiff_t)i);
                break;
            }
        }
        break;
    case kCallPop:
        if (!c.stack.empty()) c.stack.pop_back();
        break;
    case kCallClear:
        c.stack.clear();
        break;
    }
    static unsigned said;
    if (said < 4000) {
        said++;
        fprintf(stderr, "[rig] page %s %s (context %d: %s)\n", kCallName[kind], a0 ? pg.name : "-", ci,
                stack_text(c).c_str());
    }
    return kind == kCallClear ? 0 : a0;
}

// After the game's function: a start / push / insert whose window wasn't found yet is looked for again.
void page_after(uint32_t a0)
{
    std::lock_guard<std::mutex> lk(s_mx);
    for (size_t ci = 0; ci < s_ctx.size(); ci++)
        for (Page& pg : s_ctx[ci].stack)
            if (pg.obj == a0 && !pg.window && !resolve(pg, (int)ci, "after the call")) probe_missing(pg, "after the call");
}

template <int K>
void page_wrap(ppu_context* ctx)
{
    static const int kKind[5] = { kCallStart, kCallPush, kCallInsert, kCallClose, kCallClear };
    const uint32_t a0 = page_call(kKind[K], ctx);   // the registers are the game's again after the call: read first
    s_fn[K](ctx);
    drain(ctx);
    if (a0 && K <= 2) page_after(a0);
}
void (*const kWrap[5])(ppu_context*) = { page_wrap<0>, page_wrap<1>, page_wrap<2>, page_wrap<3>, page_wrap<4> };

void find_pages()
{
    static const char* const kNames[5] = { "startPage", "pushPage", "insertPage", "closePage", "clearPage" };
    find_tocs();
    std::vector<Reg> regs[5];
    for (int k = 0; k < 5; k++) regs[k] = find_registration(kNames[k]);
    // The define function most of the five names are registered through (MRenderContext's); a name registered
    // once more on another class (Asia 2.01 does that, with the same descriptors) is taken from MRenderContext's.
    uint32_t define = 0;
    int best = 0;
    for (int k = 0; k < 5; k++)
        for (const Reg& r : regs[k]) {
            int n = 0;
            for (int j = 0; j < 5; j++) {
                bool has = false;
                for (const Reg& q : regs[j]) has = has || q.define == r.define;
                n += has;
            }
            if (n > best) { best = n; define = r.define; }
        }
    bool ok = best == 5;
    for (int k = 0; k < 5 && ok; k++) {
        uint32_t opd = 0;
        for (const Reg& r : regs[k])
            if (r.define == define) {
                if (opd && opd != r.opd) ok = false;
                opd = r.opd;
                s_opd[k] = r.opd;
                s_fn[k] = lifted(r.code);
            }
        if (!opd || !s_fn[k]) ok = false;
    }
    if (!ok) {
        fprintf(stderr, "[rig] the game's page functions weren't found in this executable (startPage %zu, pushPage %zu, "
                        "insertPage %zu, closePage %zu, clearPage %zu registrations): no page names\n",
                regs[0].size(), regs[1].size(), regs[2].size(), regs[3].size(), regs[4].size());
        return;
    }
    for (int k = 0; k < 5; k++) {
        ppu_register_function(s_opd[k], kWrap[k]);   // nothing lands here until the descriptor points at itself
        wr32(s_opd[k], s_opd[k]);
    }
    s_found.fetch_or(kFoundPages);
    fprintf(stderr, "[rig] page functions wrapped: startPage 0x%08X, pushPage 0x%08X, insertPage 0x%08X, "
                    "closePage/popPage 0x%08X, clearPage 0x%08X (descriptors; registered through 0x%08X)\n",
            s_opd[0], s_opd[1], s_opd[2], s_opd[3], s_opd[4], define);

    // Where names are (see "names"): a probe run's bytes can move these for a release where they differ.
    const char* no = getenv("GT5_RIG_NAME_OFF");
    const char* nc = getenv("GT5_RIG_NAME_CHARS");
    const char* co = getenv("GT5_RIG_CLASS_OFF");
    if (no && *no) s_name_off = s_class_name_off = (uint32_t)strtoul(no, nullptr, 0) & 0xFFC;
    if (nc && *nc) s_name_chars = (uint32_t)strtoul(nc, nullptr, 0) & 0xFFF;
    if (co && *co) s_class_off = (uint32_t)strtoul(co, nullptr, 0) & 0xFFC;
    s_names_fixed = (no && *no) || (nc && *nc) || (co && *co);
    if (s_names_fixed)
        fprintf(stderr, "[rig] names: symbol at +0x%X, characters at +%u, class at +0x%X (set; not looked for)\n",
                s_name_off, s_name_chars, s_class_off);
    std::vector<Reg> g = find_registration("getFocusWidget");
    for (const Reg& r : g)
        if (r.define == define && !s_focus_off) s_focus_off = focus_field(r.code);
    if (const char* e = getenv("GT5_RIG_FOCUS_OFF")) s_focus_off = (uint32_t)strtoul(e, nullptr, 0);
    s_root_vt = find_vptr("11mRootWindow");
    if (s_root_vt) s_found.fetch_or(kFoundRootVt);
    if (s_focus_off && s_root_vt) s_found.fetch_or(kFoundFocus);
    fprintf(stderr, "[rig] focus: mRootWindow vtable 0x%08X, focused-widget field +0x%X%s\n", s_root_vt, s_focus_off,
            s_focus_off && s_root_vt ? "" : " (no cursor)");
}

// ---- the writer --------------------------------------------------------------------------------------------------
RigShared* s_sh;

void copy_text(char* dst, size_t cap, const char* src)
{
    size_t n = strlen(src);
    if (n >= cap) n = cap - 1;
    memcpy(dst, src, n);
    memset(dst + n, 0, cap - n);
}

void writer()
{
    RigShared w;
    memset(&w, 0, sizeof w);
    w.magic = kMagic;
    w.version = kVersion;
    w.size = sizeof(RigShared);
    w.pid = GetCurrentProcessId();
    w.start_ms = GetTickCount64();
    w.phase = kPhaseBoot;
    w.phase_ms = w.start_ms;
    uint32_t f_last = 0, t_last = 0;
    uint64_t rate_ms = w.start_ms;
    bool drove = false, fin = false, view_on = false;
    uint64_t fresh_ms = 0;
    bool have_car = false, have_radar = false, have_view = false;
    uint32_t car_frame = 0, radar_frame = 0, view_frame = 0, pause_frame = 0;
    w.paused = -1;
    w.world_count = -1;
    w.entry = -1;
    uint32_t focus_last = 0;
    uint32_t names_gpb = 0, names_gen = 0;
    uint32_t seq = 0;
    for (;;) {
        Sleep(50);
        rig_set_poll();
        const uint64_t now = GetTickCount64();
        if (w.updates % 40 == 39) {   // about every 2 s: pages found uncommitted are asked again
            const uint8_t g = s_gen.load(std::memory_order_relaxed);
            s_gen.store(g >= 255 ? 2 : (uint8_t)(g + 1), std::memory_order_relaxed);
        }
        w.updates++;
        w.host_ms = now;
        w.frames = cellGcm_flip_present_count();
        w.ticks = s_ticks.load(std::memory_order_relaxed);
        w.race_ticks = s_race_ticks.load(std::memory_order_relaxed);
        w.held = s_held.load(std::memory_order_relaxed);
        if (now - rate_ms >= 1000) {
            const double s = (double)(now - rate_ms) / 1000.0;
            w.fps = (float)((double)(w.frames - f_last) / s);
            w.tick_hz = (float)((double)(w.ticks - t_last) / s);
            f_last = w.frames;
            t_last = w.ticks;
            rate_ms = now;
        }
        w.race_view_age_ms = gt5_race_view_age_ms();
        w.menu_open = gt5_menu_is_open();
        Gt5CarState st;
        const int fresh = gt5_telemetry_found() && gt5_car_state_read(&st);
        // Held: the last fresh read stands while the game has put fewer than kHoldFrames frames on the display since
        // (gt5_car_state_read calls the car gone after half a second of the host's time, which a slow frame passes).
        const bool car_held = !fresh && have_car && w.frames - car_frame < kHoldFrames;
        w.driving = fresh || car_held;
        w.car_held = car_held ? 1 : 0;
        // The race's pause (version 4): read whatever the car's data does. GT5's pause screen stops the race engine,
        // and with it, it may be, the car's updates; its race input runs on there (D54), so cellPad still knows. Not
        // known (-1: no race input lately, as in a slow frame) is held for kHoldFrames frames, as the car is.
        {
            const int ps = cellPad_race_pause_state();
            if (ps >= 0) {
                w.paused = ps;
                pause_frame = w.frames;
            } else if (w.frames - pause_frame >= kHoldFrames) {
                w.paused = -1;
            }
        }
        w.hud_hidden = g_gt5_hud_hidden ? 1 : 0;
        w.freecam = gt5_freecam_state();
        if (fresh) {
            have_car = true;
            car_frame = w.frames;
            w.car_frame = car_frame;
            w.car_update = st.seq;
            w.entry = (st.valid & GT5T_LAP) ? st.entry_index : -1;
            w.car_valid = st.valid;
            w.speed_ms = st.speed_ms; w.rpm = st.rpm; w.throttle = st.throttle; w.brake = st.brake; w.steer = st.steer;
            w.steer_sure = st.steer_sure;
            w.gear = st.gear; w.lap = st.lap; w.laps_total = st.laps_total; w.position = st.position; w.cars = st.cars;
            w.finished = st.finished;
            w.lap_time_ms = st.lap_time_ms; w.last_lap_ms = st.last_lap_ms; w.best_lap_ms = st.best_lap_ms;
            w.total_time_ms = st.total_time_ms;
            w.lap_distance_m = st.lap_distance_m; w.total_distance_m = st.total_distance_m;
            w.car_seq++;
        }
        Gt5Radar rd;
        if (gt5_radar_found() && gt5_radar_read(&rd, 300.0f)) {
            have_radar = true;
            radar_frame = w.frames;
            w.radar_count = rd.count;
            for (int i = 0; i < 8; i++) {
                const bool in = i < rd.count;
                w.radar_ahead[i] = in ? rd.car[i].ahead : 0.0f;
                w.radar_right[i] = in ? rd.car[i].right : 0.0f;
                w.radar_dir_ahead[i] = in ? rd.car[i].dir_ahead : 0.0f;
                w.radar_dir_right[i] = in ? rd.car[i].dir_right : 0.0f;
            }
        } else if (!(have_radar && w.driving && w.frames - radar_frame < kHoldFrames)) {
            w.radar_count = -1;
        }
        // The cars in the world, read at the car's last update with a radar (held with the car's data).
        Gt5RadarWorld wd;
        if (fresh && gt5_radar_found() && gt5_radar_world(&wd)) {
            const int n = wd.count < 16 ? wd.count : 16;
            w.world_count = n;
            w.world_update = wd.seq;
            for (int k = 0; k < 3; k++) w.me_pos[k] = wd.me[k];
            for (int k = 0; k < 2; k++) { w.me_fwd[k] = wd.fwd[k]; w.me_right[k] = wd.right[k]; }
            for (int i = 0; i < 16; i++) {
                for (int k = 0; k < 3; k++) w.world_pos[i][k] = i < n ? wd.car[i].pos[k] : 0.0f;
                w.world_entry[i] = i < n ? wd.car[i].entry : -1;
            }
        } else if (!w.driving) {
            w.world_count = -1;
        }
        uint32_t found = s_found.load(std::memory_order_relaxed);
        if (gt5_telemetry_found()) found |= kFoundTelemetry;
        if (w.held >= 0) found |= kFoundTicks;
        if (w.race_view_age_ms >= 0) found |= kFoundRaceView;
        if (gt5_radar_found()) found |= kFoundRadar;
        w.found = found;

        // the pages, the project and the focus
        {
            std::lock_guard<std::mutex> lk(s_mx);
            w.page_calls = s_page_calls;
            w.last_call = s_last_call;
            const int ci = s_active >= 0 && s_active < (int)s_ctx.size() ? s_active : -1;
            Ctx* c = ci >= 0 ? &s_ctx[(size_t)ci] : nullptr;
            Page* top = c && !c->stack.empty() ? &c->stack.back() : nullptr;
            // A page made after its call (startPage's array): its window is looked for again for 5 s.
            if (top && !top->window && top->obj) {
                if (now < top->t_ms + 5000) resolve(*top, ci, "by the feed");
                else probe_missing(*top, "5 s after the call");
            }
            // Names not settled yet: a page layout that comes (after its page's call, as at boot) is tried as the
            // name of the windows on the pages, the newest first.
            if (s_names != 1 && s_gpb_seq != names_gpb) {
                names_gpb = s_gpb_seq;
                uint32_t first = 0;
                bool ok = false;
                for (size_t k = 0; k < s_ctx.size() && !ok; k++)
                    for (size_t i = s_ctx[k].stack.size(); i-- > 0 && !ok;)
                        if (const uint32_t win = s_ctx[k].stack[i].window) {
                            if (!first) first = win;
                            ok = names_try(win);
                        }
                if (!ok && first) {
                    char why[96];
                    snprintf(why, sizeof why, "page layout %s loaded", s_gpb);
                    names_failed(first, why);
                }
            }
            if (s_names_gen != names_gen) {   // names just settled: the focused widget is named again
                names_gen = s_names_gen;
                focus_last = 0xFFFFFFFFu;
            }
            w.page_seq = s_page_seq;
            w.page_depth = c ? (int32_t)c->stack.size() : 0;
            copy_text(w.page, sizeof w.page, top ? top->name : "");
            copy_text(w.pages, sizeof w.pages, c ? stack_text(*c).c_str() : "");
            w.root_ptr = top ? top->obj : 0;
            w.window_ptr = top ? top->window : 0;
            copy_text(w.project, sizeof w.project, s_project);
            copy_text(w.last_path, sizeof w.last_path, s_last_path);
            copy_text(w.gpb, sizeof w.gpb, s_gpb);
            w.project_seq = s_project_seq;
            w.gpb_seq = s_gpb_seq;
            uint32_t f = 0;
            if (top && top->window && s_focus_off && readable(top->window, s_focus_off + 4) &&
                rd32(top->window) == s_root_vt) {
                f = rd32(top->window + s_focus_off);
                if (!has_vptr(f)) f = 0;
            }
            if (f != focus_last) {
                focus_last = f;
                w.focus_seq++;
                w.focus_ptr = f;
                char nm[48] = "";
                if (!f || s_names != 1 || !own_name(f, nm, sizeof nm)) nm[0] = 0;
                copy_text(w.focus, sizeof w.focus, nm);
                static unsigned said;
                if (said < 4000) {
                    said++;
                    fprintf(stderr, "[rig] focus %s (0x%08X, %s) on %s\n", nm[0] ? nm : "?", f,
                            f ? class_of(rd32(f)).c_str() : "none", top ? top->name : "-");
                }
                static unsigned shown;
                if (s_probe && f && shown < 40) {
                    shown++;
                    probe_object("focus", f);
                }
            }
        }

        // the phase
        // A race begins when a race view appears after the menus (or, where the race view isn't known, when the car's
        // data comes back after 3 s without it). The car's data can be readable on the pre-race screen already, so
        // "racing" waits for the car to have moved or its lap clock to have run in this race ("drove").
        // The race view and the car's data are held through slow frames as above (kHoldFrames), so a frame that takes
        // seconds doesn't read as the end of the race.
        const bool view_known = w.race_view_age_ms >= 0;
        const bool view_now = view_known && w.race_view_age_ms < 1500;
        if (view_now) {
            have_view = true;
            view_frame = w.frames;
        }
        const bool view = view_now || (view_known && have_view && w.frames - view_frame < kHoldFrames);
        const bool car = w.driving != 0;   // fresh, or held
        if ((view && !view_on) || (!view_known && fresh && now - fresh_ms > 3000)) {
            w.race_seq++;
            drove = false;
            fin = false;
        }
        view_on = view;
        if (fresh) fresh_ms = now;
        if (fresh && (w.speed_ms > 0.5f || w.lap_time_ms > 0)) drove = true;
        if (fresh && w.finished && (view || !view_known)) fin = true;
        const bool in_race = view || (!view_known && car);
        int ph;
        if (!w.page_calls && !w.project_seq && !view && !car) ph = kPhaseBoot;
        else if (in_race && fin) ph = kPhaseFinished;
        else if (car && drove && w.paused != 1) ph = kPhaseRacing;
        else if (in_race && drove) ph = kPhaseRaceStopped;   // paused, or the car's data gone (a replay, the end)
        else if (in_race) ph = kPhaseRacePre;
        else ph = kPhaseMenu;
        if (ph != w.phase) {
            fprintf(stderr, "[rig] phase %s -> %s (frame %u, tick %u, page %s, project %s)\n", kPhaseName[w.phase],
                    kPhaseName[ph], w.frames, w.ticks, w.page[0] ? w.page : "-", w.project[0] ? w.project : "-");
            w.phase = ph;
            w.phase_seq++;
            w.phase_ms = now;
        }

        // publish: odd sequence while the block changes
        seq += 2;
        w.seq = seq;
        s_sh->seq = seq - 1;
        MemoryBarrier();
        memcpy((char*)s_sh + 20, (const char*)&w + 20, sizeof w - 20);
        memcpy((char*)s_sh, &w, 16);
        MemoryBarrier();
        s_sh->seq = seq;
    }
}

bool on()
{
    if (s_on < 0) {
        const char* e = getenv("GT5_RIG");
        const char* p = getenv("GT5_RIG_PROBE");
        s_probe = p && *p && *p != '0';
        s_on = (e && *e && *e != '0') || s_probe ? 1 : 0;
    }
    return s_on == 1;
}

}  // namespace

extern "C" int gt5_rig_wanted(void) { return on() ? 1 : 0; }

// gt5_ticks.cpp's gt5_ticks_apply (image loaded, no guest code run yet) calls this first: the page functions are
// wrapped now, before the game registers them, and the feed starts. Off: returns at once.
extern "C" void gt5_rig_loaded(void)
{
    if (!on()) return;
    wchar_t name[64];
    swprintf(name, 64, L"Local\\gt5_rig_%lu", (unsigned long)GetCurrentProcessId());
    HANDLE h = CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, 4096, name);
    void* view = h ? MapViewOfFile(h, FILE_MAP_ALL_ACCESS, 0, 0, 4096) : nullptr;
    if (!view) {
        fprintf(stderr, "[rig] the shared memory block couldn't be made (%lu): no state feed\n", (unsigned long)GetLastError());
        s_on = 0;
        return;
    }
    s_sh = (RigShared*)view;
    memset(s_sh, 0, 4096);
    s_mem = new std::atomic<uint8_t>[1u << 20]();   // 1 MB: one byte per guest 4 KB page (see committed)
    find_pages();
    s_paths_on.store(true);
    gt5_ticks_wrap_for_rig();
    std::thread(writer).detach();
    fprintf(stderr, "[rig] state feed on: shared memory Local\\gt5_rig_%lu, %u bytes, version %u%s\n",
            (unsigned long)GetCurrentProcessId(), (unsigned)sizeof(RigShared), kVersion, s_probe ? "; probe on" : "");
}

// gt5_ticks.cpp: each pass of the Organizer's per-vblank update (held = a tick entry holds it).
extern "C" void gt5_rig_pass(int held)
{
    s_ticks.fetch_add(1, std::memory_order_relaxed);
    if (!held) s_race_ticks.fetch_add(1, std::memory_order_relaxed);
    s_held.store(held ? 1 : 0, std::memory_order_relaxed);
}

// gt5_modfiles.cpp's path hook asks this first (one load when the rig is off).
extern "C" int gt5_rig_path_watch(void) { return s_paths_on.load(std::memory_order_relaxed) ? 1 : 0; }

// Every path the game looks up: "projects/<set>/<project>/..." names the project being loaded, and
// ".../<project>/gpb/<name>.gpb" a page layout (loaded as a page is made: gttop/gttoproot is the top menu's).
extern "C" void gt5_rig_path_seen(const char* path)
{
    if (!path || !s_paths_on.load(std::memory_order_relaxed)) return;
    static const char* const kResident[] = { "include", "ui_kit", "cursor", "dialog", "config" };
    const char* p = strstr(path, "projects/");
    char proj[32] = "", gpb[48] = "";
    if (p) {
        p += 9;
        const char* s = strchr(p, '/');                       // past "gt5/"
        if (s) {
            s++;
            size_t n = 0;
            while (s[n] && s[n] != '/' && n + 1 < sizeof proj) { proj[n] = s[n]; n++; }
            proj[n] = 0;
            if (s[n] != '/') proj[0] = 0;
            for (const char* r : kResident)
                if (!strcmp(proj, r)) proj[0] = 0;
            const char* g = s + n;
            if (proj[0] && !_strnicmp(g, "/gpb/", 5)) {
                g += 5;
                const char* dot = strrchr(g, '.');
                if (dot && dot > g && !_stricmp(dot, ".gpb") && !strchr(g, '/') &&
                    strlen(proj) + 1 + (size_t)(dot - g) + 1 <= sizeof gpb)
                    snprintf(gpb, sizeof gpb, "%s/%.*s", proj, (int)(dot - g), g);
            }
        }
    }
    std::lock_guard<std::mutex> lk(s_mx);
    snprintf(s_last_path, sizeof s_last_path, "%s", path);
    s_found.fetch_or(kFoundPaths, std::memory_order_relaxed);
    if (proj[0] && strcmp(proj, s_project) != 0) {
        snprintf(s_project, sizeof s_project, "%s", proj);
        s_project_seq++;
        fprintf(stderr, "[rig] project %s (%s)\n", s_project, path);
    }
    if (gpb[0] && strcmp(gpb, s_gpb) != 0) {
        snprintf(s_gpb, sizeof s_gpb, "%s", gpb);
        s_gpb_seq++;
        for (size_t i = 0; i < s_layouts.size(); i++)   // the names search's list: newest last, 16 at most
            if (s_layouts[i] == gpb) {
                s_layouts.erase(s_layouts.begin() + (ptrdiff_t)i);
                break;
            }
        s_layouts.push_back(gpb);
        if (s_layouts.size() > 16) s_layouts.erase(s_layouts.begin());
        static unsigned said;
        if (said < 4000) {
            said++;
            fprintf(stderr, "[rig] gpb %s (%s)\n", s_gpb, path);
        }
    }
}
