// Tyre grip (wants #37, "you are driving on ice"): GT5_GRIP_COMFORT, GT5_GRIP_SPORTS and GT5_GRIP_RACING, each a
// percent (50..200; unset or 100 = the game's own) of the grip level of that family of tyres. Read at start.
//
// The game's tyre compounds are rows of its car database's TIRECOMPOUND table (125-byte rows, 77 of them in Europe
// 1.00), each shared by every car on that compound, AI cars included. Byte +1 rises with the compound's grip
// (Comfort Hard / Medium / Soft 100 / 110 / 120, Sports Hard / Medium / Soft 130 / 140 / 150, Sports Super Soft 155,
// Racing Hard / Medium / Soft 160 / 170 / 180, Racing Super Soft 185; F1 slicks 202..219; rain, dirt and snow lower):
// that it is the level the tyre physics reads is likely, not proven (wip_v0102\mods5\carstats\REPORT.txt). The rows
// are changed as the game hands them out, by gt5_carstats.cpp's two row hooks, as a car-stats mod would change them;
// the game's files are not touched.
//
// Local races only:
//   - never in a run with LAN play or online parties (GT5_LAN) or with ghost sharing on (GT5_GHOSTS): nothing is
//     changed, said once in the log;
//   - not in a time trial or drift trial (the race's type TIMEATTACK / DRIFTATTACK), nor a race the game marks
//     online. A car's entry into a race (the race_enter wrap of src/native/ppu_natives.txt, shared with
//     gt5_racecars.cpp, which calls gt5_grip_race_enter) tells the race's type: from then on the compound rows the
//     game reads are changed (a race of another kind) or left (a trial), until a car enters the next race. Rows read
//     before the first race are the game's own.
// A copy of the game without that wrap can't tell a trial from a race: the settings are off there, said once
// (Europe 2.17, Asia 2.01, and North America 2.11 unless its build has the wrap; the build log's "[ppu-native]"
// lines say). Windows only, as car stats are (the database is read by gt5_volread.cpp).
//
// Race parameter (Europe 1.00 addresses): R = [Organizer::Impl + 0xA6C] (the race status, all five releases); the
// race parameter handle is R + 4 (getEntryMax(R + 4) at 0x0040F6D4), its data d = [R + 4]; d + 4 the race type (s16:
// the getter 0x003EDAF0 is lhz r3,4(r9)): COMPETITION 0, TIMEATTACK 1, DRIFTATTACK 2, DEMO 3, OVERTAKE 4 (the enum's
// names at 0x01793208); d + 0x48 online (u8, the online_on setter 0x003EE9A8 is stb r4,0x48(r9)). Europe 2.11 has the
// same: race_enter reads [r3 + 0xA6C], the type getter 0x00379328 and the online setter 0x0037A834 the same offsets.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <atomic>

#include "ppu_context.h"

extern "C" unsigned char* vm_base;
extern "C" int gt5_ppu_hook_in_build(const char* name, unsigned* addr, int* how);   // gt5_carstats.cpp

namespace {

const uint32_t kOrgRace = 0xA6C;   // Organizer::Impl -> race status R
const uint32_t kRaceParam = 0x04;  // R + 4: the race parameter's handle
const uint32_t kRaceType = 0x04;   // its data + 4: s16
const uint32_t kOnline = 0x48;     // its data + 0x48: u8

struct Family { const char* key; const char* name; const char* const* labels; };
const char* const kComfort[] = { "gthd_trial_n1", "gthd_trial_n2", "gthd_trial_n3", nullptr };
const char* const kSports[] = { "gthd_trial_s1", "gthd_trial_s2", "gthd_trial_s3", "gthd_trial_s4", nullptr };
const char* const kRacing[] = { "gthd_trial_r1", "gthd_trial_r2", "gthd_trial_r3", "gthd_trial_r4", nullptr };
const Family kFamilies[] = {
    { "GT5_GRIP_COMFORT", "comfort", kComfort },
    { "GT5_GRIP_SPORTS", "sports", kSports },
    { "GT5_GRIP_RACING", "racing", kRacing },
};

int g_pct[3];                       // per family; 0 = the game's own
std::atomic<int> g_race{0};         // 1: the race last entered takes the settings
std::atomic<uint32_t> g_last_said{0xFFFFFFFFu};

bool guest_ok(uint32_t ea) { return ea >= 0x00010000u && ea < 0xF0000000u; }
uint32_t rd32(uint32_t ea)
{
    uint32_t v;
    memcpy(&v, vm_base + ea, 4);
    return __builtin_bswap32(v);
}
int env_on(const char* k)
{
    const char* v = getenv(k);
    return v && *v && atoi(v) != 0;
}

// A family's percent: unset, 100 or not a number = 0 (the game's); else 50..200.
int read_pct(const char* key)
{
    const char* v = getenv(key);
    if (!v || !*v) return 0;
    char* e = nullptr;
    const long n = strtol(v, &e, 10);
    if (!e || e == v || (*e && *e != '%')) {
        fprintf(stderr, "[grip] %s=%s is not a percent: the game's own grip\n", key, v);
        return 0;
    }
    if (n == 100) return 0;
    return n < 50 ? 50 : n > 200 ? 200 : (int)n;
}

}  // namespace

// For gt5_carstats.cpp, once at load: the compound rows to change (their labels), each with its percent and setting.
// 0: none (no setting on, or this run can't have them: LAN play, ghost sharing, no race-entry wrap).
extern "C" int gt5_grip_rows(const char** labels, int* pct, const char** keys, int max)
{
    int any = 0;
    for (int f = 0; f < 3; f++) any |= (g_pct[f] = read_pct(kFamilies[f].key)) != 0;
    if (!any) return 0;
    const char* why = nullptr;
    if (env_on("GT5_LAN")) why = "LAN play and online parties keep every player's tyres as the game has them";
    else if (env_on("GT5_GHOSTS")) why = "ghost sharing is on (shared laps are driven on the game's own tyres)";
    else if (!gt5_ppu_hook_in_build("race_enter", nullptr, nullptr))
        why = "this copy of the game has no race-entry hook in this build, so a time trial can't be told from a race";
    if (why) {
        fprintf(stderr, "[grip] tyre grip settings are off in this run: %s\n", why);
        for (int f = 0; f < 3; f++) g_pct[f] = 0;
        return 0;
    }
    int n = 0;
    for (int f = 0; f < 3; f++) {
        if (!g_pct[f]) continue;
        for (const char* const* l = kFamilies[f].labels; *l && n < max; l++) {
            labels[n] = *l;
            pct[n] = g_pct[f];
            keys[n] = kFamilies[f].key;
            n++;
        }
    }
    fprintf(stderr, "[grip] tyre grip: comfort %d%%, sports %d%%, racing %d%% of the game's (GT5_GRIP_*), in races that "
                    "are not time or drift trials, from the first race entered\n",
            g_pct[0] ? g_pct[0] : 100, g_pct[1] ? g_pct[1] : 100, g_pct[2] ? g_pct[2] : 100);
    return n;
}

// For gt5_carstats.cpp: whether a compound row read now takes the settings (the race last entered is not a trial).
extern "C" int gt5_grip_now(void) { return g_race.load(std::memory_order_relaxed); }

// From gt5_racecars.cpp's gt5_pre_race_enter (a car about to enter a race; r3 = Organizer::Impl).
extern "C" void gt5_grip_race_enter(ppu_context* ctx)
{
    if (!g_pct[0] && !g_pct[1] && !g_pct[2]) return;
    const uint32_t impl = (uint32_t)ctx->gpr[3];
    const uint32_t R = guest_ok(impl) ? rd32(impl + kOrgRace) : 0;
    const uint32_t d = guest_ok(R) ? rd32(R + kRaceParam) : 0;
    int type = -1, online = 0;
    if (guest_ok(d)) {
        type = (int)(int16_t)(uint16_t)((vm_base[d + kRaceType] << 8) | vm_base[d + kRaceType + 1]);
        online = vm_base[d + kOnline] != 0;
    }
    const bool on = (type == 0 || type == 3 || type == 4) && !online;
    g_race.store(on ? 1 : 0, std::memory_order_relaxed);
    // Once per race parameter: what this race gets.
    if (g_last_said.exchange(d) != d) {
        static const char* const kType[] = { "a race", "a time trial", "a drift trial", "a demo", "an overtake race" };
        if (type < 0 || type > 4)
            fprintf(stderr, "[grip] a race whose type can't be read (race parameter 0x%08X): the game's own tyre grip in it\n", d);
        else
            fprintf(stderr, "[grip] %s%s: %s\n", kType[type], online ? " (online)" : "",
                    on ? "tyre grip as GT5_GRIP_* say" : "the game's own tyre grip in it");
    }
}
