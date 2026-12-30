// Race size (detail\race\NOTES.md item 1): PS3_RACE_CARS=N (2..16) gives races at most N cars, for slow PCs.
// Written from the game's code and event files alone: never seen working in a race when it was released
// (v0.1.186); every "[I]" below is unverified.
//
// What the game does (Europe 1.00 addresses; all five releases in tools\rc_static_check.txt) [V]:
//   A race parameter is a handle r3 -> data [r3]. Data +0x36 racers_max (u16), +0x18 entry_max (u16), +0x1A the
//   course's max entry (u16), +0x48 online (u8), +0x4B ghost type (s8: 1 -> +1 entry, 2 -> +2).
//   getEntryMax 0x003EEC50: offline it answers the racers cap 0x003EDC98 = min(racers_max + ghost, course max
//   entry); online with entry_max + ghost >= that cap, entry_max + ghost. Its callers store the answer as the race
//   status entry count (R+0x988 on 1.00, R+0x984 on 2.x; R = [Organizer::Impl+0xA6C]). The racers cap has 17 call
//   sites: everything that sizes a race reads racers_max through it.
//   racers_max is written in three places only:
//     - the clamped setter 0x003EEC14 (`if (v > 32) v = 32; sth v,0x36`), called by the script attribute accessors
//       racers_max 0x00104534 / entry_max 0x000FF5E0 and by setParamsWithRaceSpec 0x001015E0;
//     - the defaults 0x003EF630 (16, with entry_max 16);
//     - the bit-stream unpack 0x003F239C (16 bits at 0x003F2B04): replays, saved and passed race parameters [I].
//   entry_max: the setter 0x003EEC38 (callers: the over_entry_max / entry_max accessors, setParamsWithRaceSpec) and
//   the same defaults / unpack.
//   The course max entry comes from the course database getter 0x00538AF0 (a byte of the course record), whose only
//   callers are setCourseCode 0x003EE0C0 (stores it at +0x1A) and the script native MSpecDB.getCourseMaxEntry
//   0x000A4C40 (what the Arcade script reads [I: from the script's symbol table, not decompiled]).
//
// The hooks (kind hook: in GT5\src\native\ppu_natives.txt: the lifted function runs, then gt5_hook_<name> sees the
// entry arguments and can change the result in ctx->gpr[3]):
//   race_course_max: for the script native's call only (MSpecDB.getCourseMaxEntry, told by the return address in
//   ctx->lr: the lifted code keeps the link register), the getter's answer becomes min(answer, N). setCourseCode's
//   call keeps the course's own number, so the engine's cap is the game's.
//   race_racers_set / race_entry_set / race_defaults / race_entry_max_probe / race_enter: log only, GT5_RACE_PROBE=1.
// Until v0.1.189 the three setters and both course calls capped at N. A player's report (5 Dec, Europe 2.11): a
// licence test or mission with more cars than N never finished loading. Those events name their cars one by one
// (a fixed <entry> list); with the race capped below the list the script waits for cars that are never entered.
// Which event a race parameter belongs to cannot be seen at the setters, so the engine no longer caps anything:
// the number of cars changes only where the cars are made (the event files below, and what a script is told
// about the course).
// Everything is off while GT5_LAN is set (LAN play and online parties: every PC has to agree).
//
// Career events (aspec_race / bspec_race and the generated special events) also name the number of cars in their
// XML (<entry_num>, <player_pos> inside <entry_generate>; <entry_max>, <racers_max> in <race>). Clamping only the
// race parameter would leave entry_generate making 12 cars for an 8-car race (the "invalid slot_id or entry_max"
// script error 0x0152BE00 is the likely result [I]). So the event files are rewritten too: race_cars_events_apply
// below, called by gt5_modfiles.cpp next to gt5_modevents_apply. Events with a fixed <entry> list (special_event
// only) are left as they are.
//
// ppu_natives.txt lines. Europe 1.00, pinned on GT5\generated with tools\rc_pin.py:
//   003EEC14 hook:race_racers_set 73550b6878388e7376e61eedd2c191364b6ccfba
//   003EEC38 hook:race_entry_set 99de6246246e11ed8b71fdb3f49b825e6c7dc3ab
//   003EF630 hook:race_defaults 41140f9ed756a38aa5a6d022ef8143ec11687e42
//   00538AF0 hook:race_course_max 6096700b09dadde10bc0f9e3aad52e42be81114b
//   003EEC50 hook:race_entry_max_probe e1e3b71d6cc0ae206a0b6a6960ff94568e936a70
//   00168FA8 hook:race_enter_probe 4958c723079983d7bf77d2edc04fc24d3959c52c
// Europe 2.11 (addresses from tools\rc_static_check.txt; pinned on the installer-test lift with tools\rc_pin.py):
//   0037AAA0 race_racers_set, 0037AAC4 race_entry_set, 00379A5C race_defaults, 00496410 race_course_max,
//   0016FAF4 race_enter (the car entry, a wrap since v0.1.190); 0037AADC race_entry_max_probe is not listed.
// The probe hooks are defined always (a listed hook with no definition would not link); they return at once when
// the probe is off.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <mutex>
#include <string>

#include "gt5_find.h"
#include "ppu_context.h"

extern "C" unsigned char* vm_base;
extern "C" void ps3_on_loaded(void (*fn)(void));
extern "C" int gt5_ppu_hook_in_build(const char* name, unsigned* addr, int* how);   // gt5_carstats.cpp
extern "C" void gt5_passcard_race_enter(ppu_context* ctx, uint32_t organizer);   // [passcard] gt5_passcard.cpp: the names of a race's cars
extern "C" void gt5_grip_race_enter(ppu_context* ctx);   // [grip] gt5_grip.cpp: the race's type, at each car's entry
extern "C" double gt5_setting_float(const char* key, double if_unset);
extern "C" void gt5_settings_on_change(const char* key,
                                       void (*fn)(const char* key, const char* old_value, const char* new_value, void* user),
                                       void* user);

namespace {

// Race parameter data (same offsets on all five releases, tools\rc_static_check.txt).
const uint32_t kRacersMax = 0x36;
const uint32_t kEntryMax = 0x18;
const uint32_t kCourseMax = 0x1A;
const uint32_t kOnline = 0x48;
const uint32_t kGhost = 0x4B;
const uint32_t kRaceType = 0x04;
const uint32_t kCourseCode = 0x28;
const uint32_t kOrgRace = 0xA6C;   // Organizer::Impl -> race status R (all five)

int g_n;                 // 0 = off
bool g_lan;
bool g_probe;
uint32_t g_count_off;    // R + this = entry count: 0x988 on 1.00, 0x984 on 2.x (probe only)

// A guest pointer worth reading through. The game's own heap is at 0x60000000..0x7FFFFFFF in this port (the
// runtime's vm.h: GT5 reserves 512 MB there), so its objects (the Organizer's race status, race parameters) are
// above 0x40000000. Until v0.1.191 this stopped at 0x40000000 and gt5_pre_race_enter gave up silently: a player's
// log (6 Dec, Europe 2.11) had no "[race-cars] car interiors: left out as the cars enter" line after a race. Same
// bound as gt5_telemetry.cpp's plausible().
bool guest_ok(uint32_t ea)
{
    return ea >= 0x00010000u && ea < 0xF0000000u;
}

uint8_t rd8(uint32_t ea) { return vm_base[ea]; }

uint16_t rd16(uint32_t ea)
{
    return (uint16_t)((vm_base[ea] << 8) | vm_base[ea + 1]);
}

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

// [interior] PS3_NO_INTERIOR: the game's own scene-quality switch "no interior" (its script's
// setSceneQualityInRaceNoInterior sets bit 31 of the word at race status + 0xA24). The only reader found is the
// function that enters a car into the race (0x00168FA8 on Europe 1.00: 0x001692AC lwz r9,0xA6C(r27); addi r9,r9,0xA24;
// lwz r0,0(r9); bit 31 clear and "this car has an interior" -> the car's record +0x2D = 1 and its handle's +0x34 = 2).
// The wrap sets the bit for the length of that call and puts the word back, so nothing else sees it. Research:
// wip_v0102\detail\race\NOTES_cockpit_fx.md 4.3, wip_v0102\wants1207\mirror211\. What the cockpit view
// shows for such a car is NOT verified.
// Europe 2.11: the same reader at 0x0016FDDC (lwz r9,0xA6C(r25); addi r9,r9,0xA2C; lwz r0,0(r9)) in the function
// 0x0016FAF4 (r3 = Organizer::Impl, as on 1.00): the word is at +0xA2C there. A scan of both executables for
// `lwz rX,0xA6C(..)` followed within 5 instructions by an access at +0xA24 / +0xA2C finds that one reader (an
// access through a register loaded further away would not show in that scan). Its callers:
// the multi-car entry (2.11 0x001703AC, 0x001705A0) and the single entry of the script's entryRace (0x001726AC).
// The car's flag afterwards: record +0x2D, and handle data +0x34 = 2 through 0x00322EA0 [2.11 0x002B27BC]; read back
// by 0x00322E90 (data +0x34 bit 1), called by GTVehicle::CarObject slot 63 (0x00E2EAA0) and 0x003317B4 [V]. That
// this flag is what stops the /car/interior load (0x00317A68 kind 3 at 0x0030A5A8, gated by CarGeometry slot 109)
// is NOT tied end to end [I]; the switch is the game's own, named by its script native.
uint32_t g_scene_quality;   // 0xA24 (Europe 1.00) / 0xA2C (Europe 2.11); 0 = the reader isn't found
bool g_no_interior;
bool g_interior_ok;      // the reader has one of the shapes above
thread_local uint32_t t_int_addr, t_int_word;

// GT5_RACE_PROBE: the field a setter just stored. (Until v0.1.189 it was capped here: see the head comment.)
void probe_field(uint64_t handle, uint32_t off)
{
    if (!g_probe) return;
    const uint32_t h = (uint32_t)handle;
    if (!guest_ok(h) || !guest_ok(rd32(h))) return;
    const uint32_t d = rd32(h);
    fprintf(stderr, "[race-probe] rp %08X +0x%X = %u\n", d, off, rd16(d + off));
}

// The target of "bl" at ea (0 if it isn't one); a TOC-switching stub (std r2,0x28(r1); addis r2; addi r2; b X)
// is followed to X.
uint32_t call_target(uint32_t ea)
{
    const uint32_t w = rd32(ea);
    if ((w & 0xFC000003u) != 0x48000001u) return 0;
    int32_t off = (int32_t)(w & 0x03FFFFFCu);
    if (off & 0x02000000) off -= 0x04000000;
    uint32_t t = ea + off;
    if (t >= 0x00010000u && t < 0x02000000u && rd32(t) == 0xF8410028u && (rd32(t + 4) >> 16) == 0x3C42u) {
        const uint32_t b = rd32(t + 12);
        if ((b & 0xFC000003u) == 0x48000000u) {
            int32_t o2 = (int32_t)(b & 0x03FFFFFCu);
            if (o2 & 0x02000000) o2 -= 0x04000000;
            t = t + 12 + o2;
        }
    }
    return t;
}

// Where the script native MSpecDB.getCourseMaxEntry returns to after its call of the course getter (0 = this
// release isn't a known one): Europe 1.00 0x000A4C64 -> 0x00538AF0, Europe 2.11 0x000A3670 -> 0x00496410.
uint32_t g_script_ret;

void read_settings()
{
    const double n = gt5_setting_float("PS3_RACE_CARS", 0.0);
    g_n = n < 1.5 ? 0 : n > 16.0 ? 16 : (int)(n + 0.5);   // 0 / unset = off; 2..16
    const char* l = getenv("GT5_LAN");
    g_lan = l && atoi(l) != 0;
    const char* p = getenv("GT5_RACE_PROBE");
    g_probe = p && atoi(p) != 0;
    const bool ni = gt5_setting_float("PS3_NO_INTERIOR", 0.0) > 0.5;
    if (ni != g_no_interior) {
        if (ni && !g_interior_ok)
            fprintf(stderr, "[race-cars] the cars' interior switch isn't found in this release of the game: PS3_NO_INTERIOR ignored\n");
        else
            fprintf(stderr, "[race-cars] car interiors: %s\n", ni ? "left out for the cars of the next race" : "as in the game from the next race");
    }
    g_no_interior = ni;
}

void setting_changed(const char*, const char*, const char*, void*)
{
    read_settings();   // takes effect for the next race parameter the game builds
}

// [releases] The interior reader by its instructions: lwz r9,0xA6C(rN); addi r9,r9,0xA24|0xA2C; (one); lwz r0,0(r9).
// One in each of Europe 1.00 (0x001692AC, +0xA24), Asia 1.00 (0x001692B0, +0xA24), 2.11 (0x0016FDDC, +0xA2C) and 2.17
// (0x0016FF2C, +0xA2C); none in Asia 2.01 (wip_v0102\overhaul\releases\INVENTORY.md). Until the overhaul only the
// Europe 1.00 and 2.11 places were looked at; they are still the answer there (gt5_find_expect). The switch acts only
// where the build has the wrap race_enter and the reader is inside the wrapped function, so a release without that
// wrap gets no menu row it cannot act on.
uint32_t find_interior_reader()
{
    static const uint32_t kWords[] = {0x81200A6Cu, 0x39290A00u, 0, 0x80090000u};
    static const uint32_t kMasks[] = {0xFFE0FFFFu, 0xFFFFFF00u, 0, 0xFFFFFFFFu};
    auto shape = [](uint32_t ea) {
        if (!gt5_find_in_code(ea)) return false;
        for (int k = 0; k < 4; k++)
            if ((rd32(ea + 4 * k) & kMasks[k]) != kWords[k]) return false;
        const uint32_t d = rd32(ea + 4) & 0xFFFF;
        return d == 0xA24 || d == 0xA2C;
    };
    uint32_t at[8], found = 0;
    const int n = gt5_find_pattern_all(kWords, kMasks, 4, at, 8);
    int good = 0;
    for (int i = 0; i < n && i < 8; i++)
        if (shape(at[i])) { found = at[i]; good++; }
    if (good != 1) found = 0;
    const uint32_t r = gt5_find_expect("the car interior reader", found, 0x001692AC, 0x0016FDDC);
    return shape(r) ? r : 0;
}

void race_cars_loaded()
{
    const uint32_t reader = find_interior_reader();
    unsigned wrapped_at = 0;
    const bool wrapped = gt5_ppu_hook_in_build("race_enter", &wrapped_at, nullptr) != 0;
    // Otherwise the switch has nothing to act through: read_settings says "ignored" when it is set, and the
    // [features] block says why (gt5_features.cpp, no_interior).
    if (reader && wrapped && reader > wrapped_at && reader - wrapped_at < 0x800)
        g_scene_quality = rd32(reader + 4) & 0xFFFF;
    g_interior_ok = g_scene_quality != 0;
    if (call_target(0x000A4C64) == 0x00538AF0u) g_script_ret = 0x000A4C68;
    else if (call_target(0x000A3670) == 0x00496410u) g_script_ret = 0x000A3674;   // 2.11
    else if (call_target(0x000A3668) == 0x00497128u) g_script_ret = 0x000A366C;   // 2.17
    else if (gt5_find_release() == GT5_REL_JP211) {                               // 2.11's, the getter further back, the call perhaps
        for (uint32_t at : {0x000A3670u, 0x000A3670u - GT5_JP211_BACK})
            if (call_target(at) == 0x00496410u - GT5_JP211_BACK) g_script_ret = at + 4;
    }
    read_settings();
    // 1.00 (Europe, Asia) keeps the count at R+0x988, 2.x at R+0x984: the 1.00 racers setter starts with
    // `cmplwi r4,32` at 0x003EEC14 (Europe) / 0x003EEC18 (Asia); on 2.x other code is there.
    g_count_off = (rd32(0x003EEC14) == 0x2B840020u || rd32(0x003EEC18) == 0x2B840020u) ? 0x988 : 0x984;
    gt5_settings_on_change("PS3_RACE_CARS", setting_changed, nullptr);
    gt5_settings_on_change("PS3_NO_INTERIOR", setting_changed, nullptr);
    if (g_n)
        fprintf(stderr, "[race-cars] at most %d cars a race where the game makes up the opponents; events with their own"
                        " list of cars keep it%s\n", g_n, g_lan ? " (off: LAN play)" : "");
}

const int s_registered = (ps3_on_loaded(race_cars_loaded), 0);

// ---- event files ------------------------------------------------------------------------------------------------
// One <event>...</event> of a GameParameter file: the race-size numbers as the game would read them.
struct Num { size_t at, len; long long v; };   // the digits of one value="..." in the text

bool find_num(const std::string& s, size_t from, size_t to, const char* tag, Num* out)
{
    const std::string key = std::string("<") + tag + " value=\"";
    const size_t p = s.find(key, from);
    if (p == std::string::npos || p >= to) return false;
    size_t a = p + key.size(), b = a;
    while (b < to && s[b] >= '0' && s[b] <= '9') b++;
    if (b == a || b >= to || s[b] != '"') return false;
    *out = Num{a, b - a, atoll(s.substr(a, b - a).c_str())};
    return true;
}

}  // namespace

// The event file `key` as the game just loaded it (same contract as gt5_modevents_apply: rewritten in place at the
// same size; returns the number of numbers changed). For each event with generated opponents (an <entry_generate>
// with entry_num > N and no fixed <entry> list): entry_num, racers_max and entry_max become N, and player_pos
// (0-based [I]: 0..entry_num-1 in every event file read) is scaled to min(pos * N / entry_num, N - 1).
// Numbers only get shorter here, so the text never grows; the bytes saved go back as spaces after the first line,
// as gt5_modevents.cpp does.
extern "C" int race_cars_events_apply(const char* key, unsigned char* buf, uint64_t size)
{
    if (g_n <= 0 || !key || !buf || size < 32 || size > (8u << 20)) return 0;
    const size_t kl = strlen(key);
    if (kl < 18 || strncmp(key, "textdata/gt5/", 13) != 0 || strcmp(key + kl - 4, ".xml") != 0) return 0;
    std::string s((const char*)buf, (size_t)size);
    if (s.find("<GameParameter") > 400) return 0;
    struct Edit { size_t at, len; long long v; };
    std::string out;
    out.reserve(s.size());
    size_t copied = 0;
    int changed = 0;
    size_t ev = 0;
    while ((ev = s.find("<event>", ev)) != std::string::npos) {
        const size_t end = s.find("</event>", ev);
        if (end == std::string::npos) break;
        Num en, pp, rm, em;
        const bool fixed = s.find("<entry>", ev) < end;
        if (!fixed && find_num(s, ev, end, "entry_num", &en) && en.v > g_n) {
            Edit e[4];
            int k = 0;
            e[k++] = Edit{en.at, en.len, g_n};
            if (find_num(s, en.at, end, "player_pos", &pp)) {
                long long p = pp.v * g_n / en.v;
                if (p > g_n - 1) p = g_n - 1;
                e[k++] = Edit{pp.at, pp.len, p};
            }
            if (find_num(s, ev, end, "entry_max", &em) && em.v > g_n) e[k++] = Edit{em.at, em.len, g_n};
            if (find_num(s, ev, end, "racers_max", &rm) && rm.v > g_n) e[k++] = Edit{rm.at, rm.len, g_n};
            // in text order
            for (int i = 0; i < k; i++)
                for (int j = i + 1; j < k; j++)
                    if (e[j].at < e[i].at) { Edit t = e[i]; e[i] = e[j]; e[j] = t; }
            for (int i = 0; i < k; i++) {
                out.append(s, copied, e[i].at - copied);
                const std::string v = std::to_string(e[i].v);
                out += v;
                copied = e[i].at + e[i].len;
                if (v != s.substr(e[i].at, e[i].len)) changed++;
            }
        }
        ev = end + 8;
    }
    if (!changed) return 0;
    out.append(s, copied, std::string::npos);
    if (out.size() > s.size()) return 0;   // cannot happen (numbers only shrink); keep the game's text
    const size_t pad = s.size() - out.size();
    const size_t nl = out.find('\n');
    if (nl == std::string::npos) out.append(pad, ' ');
    else out.insert(nl + 1, pad, ' ');
    if (out.size() != s.size()) return 0;
    memcpy(buf, out.data(), out.size());
    static std::mutex mu;
    if (g_probe) {
        std::lock_guard<std::mutex> lk(mu);
        fprintf(stderr, "[race-cars] %s: %d number(s) changed\n", key + 13, changed);
    }
    return changed;
}

// ---- the hooks ----------------------------------------------------------------------------------------------------

// RaceParameter racers_max setter (r3 handle, r4 the value; the game has already capped it at 32 and stored it).
// Log only since v0.1.190, as the next two.
extern "C" void gt5_hook_race_racers_set(ppu_context*, uint64_t r3, uint64_t, uint64_t, uint64_t)
{
    probe_field(r3, kRacersMax);
}

// RaceParameter entry_max setter.
extern "C" void gt5_hook_race_entry_set(ppu_context*, uint64_t r3, uint64_t, uint64_t, uint64_t)
{
    probe_field(r3, kEntryMax);
}

// RaceParameter defaults (16 / 16). Also the unpack's reset path (version mismatch at 0x003F4494) [I].
extern "C" void gt5_hook_race_defaults(ppu_context*, uint64_t r3, uint64_t, uint64_t, uint64_t)
{
    probe_field(r3, kRacersMax);
    probe_field(r3, kEntryMax);
}

// Course database: a course's max entry (r3 the course; result a byte in r3). Two callers: setCourseCode (stores
// it in the race parameter, +0x1A: left as the game's) and the script native MSpecDB.getCourseMaxEntry, whose
// answer is capped. The caller is told by the link register, which the lifted getter puts back before it returns.
extern "C" void gt5_hook_race_course_max(ppu_context* ctx, uint64_t r3, uint64_t, uint64_t, uint64_t)
{
    if (g_n <= 0 || g_lan) return;
    const uint64_t v = ctx->gpr[3] & 0xFF;
    const uint32_t ret = (uint32_t)ctx->lr;
    const bool script = g_script_ret && ret == g_script_ret;
    if (g_probe)
        fprintf(stderr, "[race-probe] course %08X max entry %u, caller returns to %08X%s\n", (uint32_t)r3, (unsigned)v,
                ret, script && v > (uint64_t)g_n ? ": the script is told the cap" : "");
    if (script && v > (uint64_t)g_n) ctx->gpr[3] = (uint64_t)g_n;
}

// Probe: getEntryMax's inputs and answer, once per change.
extern "C" void gt5_hook_race_entry_max_probe(ppu_context* ctx, uint64_t r3, uint64_t, uint64_t, uint64_t)
{
    if (!g_probe) return;
    const uint32_t h = (uint32_t)r3;
    if (!guest_ok(h) || !guest_ok(rd32(h))) return;
    const uint32_t d = rd32(h);
    static std::mutex mu;
    static std::string last;
    char line[256];
    snprintf(line, sizeof line,
             "[race-probe] getEntryMax rp %08X: type %u course %08X racers %u entry %u course max %u ghost %d online %u"
             " -> %u", d, rd32(d + kRaceType), rd32(d + kCourseCode), rd16(d + kRacersMax), rd16(d + kEntryMax),
             rd16(d + kCourseMax), (int)(int8_t)rd8(d + kGhost), rd8(d + kOnline), (unsigned)(ctx->gpr[3] & 0xFFFF));
    std::lock_guard<std::mutex> lk(mu);
    if (last != line) { last = line; fprintf(stderr, "%s\n", line); }
}

// [interior] Before a car is entered into the race (Organizer::Impl r3): the "no interior" bit for this call.
// Every way out says so once in the log, so a player's log after one race tells which it was.
extern "C" int gt5_pre_race_enter(ppu_context* ctx)
{
    t_int_addr = 0;
    gt5_grip_race_enter(ctx);   // [grip] before any way out below
    if (!g_no_interior || !g_interior_ok) return 0;
    const uint32_t impl = (uint32_t)ctx->gpr[3];
    const uint32_t R = guest_ok(impl) ? rd32(impl + kOrgRace) : 0;
    if (!guest_ok(impl) || !guest_ok(R)) {
        static bool said_bad;
        if (!said_bad) {
            said_bad = true;
            fprintf(stderr, "[race-cars] car interiors: the race's state can't be read at the car entry (organizer"
                            " 0x%08X, race 0x%08X): PS3_NO_INTERIOR can't act\n", impl, R);
        }
        return 0;
    }
    const uint32_t w = rd32(R + g_scene_quality);
    if (w & 0x80000000u) {           // the game asked for it itself
        static bool said_game;
        if (!said_game) {
            said_game = true;
            fprintf(stderr, "[race-cars] car interiors: this race already leaves them out (the game's own setting)\n");
        }
        return 0;
    }
    wr32(R + g_scene_quality, w | 0x80000000u);
    t_int_addr = R + g_scene_quality;
    t_int_word = w;
    static bool said;                // proof in a player's log that the build-time wrap is in their build
    if (!said) {
        said = true;
        fprintf(stderr, "[race-cars] car interiors: left out as the cars enter the race (word +0x%X)\n", g_scene_quality);
    }
    return 0;                        // the game's function runs
}

// After it: the word back as it was (only when it still holds what was written). And the probe: each car entered
// into the race (Organizer::Impl r3, slot r4; result r3) and the race's entry count, to see whether the Arcade
// enters more slots than the count allows (the count's offset is told apart for 1.00 / 2.x at load).
extern "C" void gt5_hook_race_enter(ppu_context* ctx, uint64_t r3, uint64_t r4, uint64_t r5, uint64_t r6)
{
    if (t_int_addr) {
        if (rd32(t_int_addr) == (t_int_word | 0x80000000u)) wr32(t_int_addr, t_int_word);
        if (g_probe) fprintf(stderr, "[race-probe] slot %d entered with the no-interior bit\n", (int)(int32_t)r4);
        t_int_addr = 0;
    }
    gt5_passcard_race_enter(ctx, (uint32_t)r3);   // [passcard]
    if (!g_probe) return;
    const uint32_t impl = (uint32_t)r3;
    if (!guest_ok(impl)) return;
    const uint32_t R = rd32(impl + kOrgRace);
    const uint32_t n = guest_ok(R) ? rd32(R + g_count_off) : 0xFFFFFFFFu;
    fprintf(stderr, "[race-probe] enter slot %d (r5 %08X r6 %08X) count %u -> %08X\n", (int)(int32_t)r4,
            (uint32_t)r5, (uint32_t)r6, n, (uint32_t)ctx->gpr[3]);
}

// For gt5_modfiles.cpp: whether the event files are to be looked at (PS3_RACE_CARS set, not LAN play).
extern "C" int race_cars_wanted(void) { return g_n > 0 && !g_lan ? 1 : 0; }

// For the in-game menu: whether PS3_NO_INTERIOR can act in this executable.
extern "C" int gt5_interior_found(void) { return g_interior_ok ? 1 : 0; }
