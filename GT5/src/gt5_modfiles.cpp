// Mod files: GT5/mods/<name>/files/<path> is handed to the game in place of the file of that path in the game's own
// volume, as the game reads it. Nothing in the game's files changes: with the mod off the game reads its own file.
//
//   GT5\mods\my-events\mod.json                    {"name": "my-events", "description": "...", "default": false}
//   GT5\mods\my-events\files\specdb\GT5_JP3009\GENERIC_CAR.dbt
//
// What it covers: every file of the game's volume that the game opens by its path: the files it loads WHOLE through
// its file layer's load function (the car database's tables, XML, scripts, event data, course metadata
// (crs/<name>.cinf and the like), fonts, the music library list) are handed over by that function (Part 1); the files
// it streams or opens piece by piece (models, textures, sounds, UI packs) through its path lookup (Part 2, below).
// The whole design, what must match and what cannot work: wip_v0102\overhaul\mods\DESIGN.md.
//
// How (worked out from the game's code; the same functions on Europe / Asia 1.00, Asia 2.01, Europe 2.11 and 2.17,
// North America 2.11 expected to equal Europe 2.11): at build time
// scripts/ppu_native_patch.py wraps two functions of the game (src/native/ppu_natives.txt, pinned to each release's
// lifted text or to the game's own code (elf: lines); a release that is not pinned gets no wrap and reads its own
// files):
//   load(result r3, path r4, options r5, {buffer, size} r6, callbacks r7, flag r8)   "wrap:modfile_load"
//   stat(result r3, path r4)                                                         "hook:modfile_stat"
// The result is 0x3C bytes, big-endian: +0 status (0 = ok), +8 flags (bit 0 = packed on the volume), +0x10 the size
// (u64), +0x18 the stored size (u64), +0x20 the buffer, the rest 0. Before load runs, gt5_pre_modfile_load looks the
// path up: for a mod's file it fills the caller's buffer, or one from the game's own allocator when the caller gave
// none (the caller frees it as it frees the game's), writes the result and the game's load does not run. After stat
// has run, gt5_hook_modfile_stat puts the mod file's size in the result, so callers that size a buffer first agree.
// Left to the game (its own file is read): a load with options (a key) or callbacks of its own, and a mod file
// larger than the buffer the caller brought.
// Not taken as a mod file (one log line each): a packed file (it starts C5 EE F7 FF: put the unpacked file there),
// an empty one, one over 256 MB, and paths that are not the volume's (APP_DATA and the other devices, "..").
// Two mods with the same file: the one that comes first in the mods' order (gt5_modjson.h: GT5\mods\order.txt, the
// launcher's Mods page, top first; without it name order) wins, the other's file is left out (logged).
// The allocator the whole-file path calls, and free, are taken per release from kReleases below, each pinned by its
// code (an FNV-1a of the function's words in the game's memory, checked once): a release whose code is not the one
// listed serves only loads that bring their own buffer here (the others are read by the game through Part 2).
//
// Part 2, the files the game streams: every path the game opens passes its file layer's path lookup (the alias
// resolver, "hook:modfile_alias"); for a mod's file the answer is /APP_DATA_RAW/gt5mods/<path>, the game's own device
// for plain files in its data folder, where mirror() set the mods' files out at start. On whenever a mod with a files
// folder is on and the lookup is hooked in this build (until the mods overhaul it needed the test switch
// GT5_MODS_STREAM=1); GT5_MODS_STREAM=0 keeps a files mod to whole-file loads. With no files mod on nothing is sent
// anywhere and the game reads its own files, as before.
//
// A mod is on as gt5_modjson.h says (GT5_MOD_<NAME>, else its "default"). With a mod's files in use a player's name
// ends in "-mod" in LAN play and online parties, as with car stats (gt5_carstats.cpp asks gt5_modfiles_count).
//
// GT5_MODS_LOG=1: every file served, once ("[modfiles] served <path> ...", "[modfiles] sent <path> ...").
// GT5_MODS_LOG=2: also every path the game's file layer looks up, once each ("[modfiles] path: ...").
// GT5_MODS_DUMP=1: every file the game itself loads this way is written, as the game got it (unpacked), to
// GT5\mods_dump\<path>, once per start: play the part you want to change, then copy a file from there into a mod's
// files folder and edit it. Those are the game's own files: they stay on your PC.
// GT5_SOUND_ORIGINAL=<engine sound numbers>: with the GT5 Sound mod on, those cars' engine sounds are the game's own
// again (see [sndorig] below; the launcher's Mods page, Original sounds...).
// GT5_MODS_DUMP=1 or GT5_MODS_DUMP=paths: GT5\mods_dump\paths.txt names every file of the volume the game opened this
// start, in the order it first did, with how ("whole": loaded whole, the dump has it; "size": its size was asked;
// "open": opened by its path (every file is); one with "open" and not "whole" is streamed or read in pieces, and
// GT5_MODS_FETCH gets its original; "mod": a mod's file was handed over). Written by a thread of its own every 2 s
// while it grows ("paths" writes no game files at all). The way for a mod author to find the path of a model, a
// texture or a sound.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <filesystem>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "gt5_career.h"
#include "gt5_modjson.h"
#include "gt5_showcar.h"
#include "ppu_context.h"
#include "../memory/vm_pages.h"

extern "C" unsigned char* vm_base;
extern "C" PPU_THREAD_LOCAL void (*g_trampoline_fn)(void*);
extern "C" PPU_THREAD_LOCAL ppu_context* g_active_ctx;
struct gt5_func_entry {
    uint64_t addr;
    void (*func)(ppu_context*);
    const char* name;
};
extern "C" int gt5_modevents_apply(const char* key, unsigned char* buf, uint64_t size);   // gt5_modevents.cpp
extern "C" int gt5_modevents_count(void);
extern "C" int gt5_modevents_wanted(void);
extern "C" int race_cars_events_apply(const char* key, unsigned char* buf, uint64_t size);   // gt5_racecars.cpp
extern "C" int race_cars_wanted(void);
extern "C" int gt5_career_there(void);                    // gt5_career.cpp: 1 = career\events.txt is there
extern "C" int gt5_hardcore_wanted(void);                  // gt5_hardcore.cpp [hardcore]
extern "C" void gt5_hardcore_apply(const char* key, unsigned char* buf, uint64_t size);
std::string gt5_hard_prizes(std::string races);           // gt5_modevents.cpp: the prizes with harder opponents [hard]
std::string gt5_career_races();                          // gt5_career.cpp: the races to put behind an event's own [career]
extern "C" uint64_t gt5_endurance_events(const char* key, const unsigned char* buf, uint64_t size);   // gt5_endurance.cpp
extern "C" int gt5_endurance_apply(const char* key, unsigned char* buf, uint64_t size, uint64_t events);
extern "C" int gt5_endurance_wanted(void);
extern "C" int gt5_music_path_watch(void);                  // gt5_music.cpp [shops2]
extern "C" void gt5_music_path_seen(const char* path);
extern "C" int gt5_music_library_wanted(void);              // [shops3]
extern "C" void gt5_music_library_seen(const unsigned char* p, uint64_t size);
#if defined(_WIN32) || defined(GT5_HAVE_GOVERNOR)   // GT5_HAVE_GOVERNOR: a Linux build with the Detail settings
extern "C" int gt5_heavy_path_watch(void);                  // gt5_governor.cpp [heavy]: GT5_HEAVY_TRACKS, the track loaded
extern "C" void gt5_heavy_path_seen(const char* p, size_t max);
#endif
#ifdef _WIN32
extern "C" int gt5_rig_path_watch(void);                    // gt5_rigstate.cpp [rig]: GT5_RIG=1, the test rig's feed
extern "C" void gt5_rig_path_seen(const char* path);
extern "C" int gt5_texcars_path_watch(void);                // gt5_texcars.cpp [wtex]: PS3_TEX_DUMP=1, whose texture
extern "C" void gt5_texcars_path_seen(const char* path);
#endif
extern "C" int gt5_splitbots_wanted(void);                  // gt5_splitbots.cpp [split]: GT5_SPLIT_BOTS
bool gt5_splitbots_script(const unsigned char* d, uint64_t size, std::vector<uint8_t>* out);
void gt5_splitbots_ready();
extern "C" int gt5_stdcockpit_on(void);                     // gt5_stdcockpit.cpp: GT5_STD_COCKPIT=1
extern "C" int gt5_stdcockpit_alias(const char* key, char* out, size_t cap);
extern "C" const gt5_func_entry function_table[];
extern "C" const uint64_t function_table_count;
// [freeze] runtime boot_main.cpp (freeze_report.inc): the release line and the last files, for the freeze report
extern "C" void ps3_freeze_note(int slot, const char* text);
extern "C" void ps3_freeze_file(const char* path);
extern "C" int gt5_ppu_hook_in_build(const char* name, unsigned* addr, int* how);   // gt5_carstats.cpp
extern "C" void ps3_on_loaded(void (*fn)(void));

namespace {

using gt5mod::JVal;

const uint64_t kMaxFile = 256ull << 20;
const char kSongList[] = "sound_gt/library/bgm.lib";   // [shops3] the songs and the groups they play in
const uint32_t kLo = 0x00010000, kHi = 0xE0000000;   // guest addresses a pointer of the game's can have

// A function of the game, pinned by its code: its address, its length in instruction words and an FNV-1a 64 of those
// words as they lie in the game's memory (big-endian, as in the EBOOT).
struct Pin { uint32_t addr, words; uint64_t fnv; };
struct Release { const char* name; uint32_t toc; Pin load, stat, alloc, free_; };
// The file layer per release: its TOC (r2 on entry to load says which row to check), load, stat, the allocator
// (size, 1) and free. Found in each EBOOT by the same patterns (wip_v0102\overhaul\mods\tools\find_filelayer.py; the
// rows printed by fnv_pins.py), not by address: a release is used only when all four functions are the code listed
// here (checked once, at the first load). Asia 1.00 is Europe 1.00's code at the same addresses (another TOC); Europe
// 2.17's functions are 2.11's but for one call; Asia 2.01's are 1.00's but for a larger stack frame and the call
// targets. North America 2.11 is expected to be Europe 2.11's code (not checked: no copy of its EBOOT here); a
// release not in this list, or whose code differs, has no allocator here (see gt5_pre_modfile_load) and no fetch.
const Release kReleases[] = {
    {"1.00", 0x018765B0, {0x00BB6A90, 106, 0x12EBBFBA53D223D6ULL}, {0x00BB6708, 68, 0xC083EE20FABC3D85ULL},
                         {0x00BC2348, 22, 0xD5B66C1AA3B8B71EULL}, {0x00C09760, 5, 0x55BEDF88A7AD0775ULL}},
    {"2.11", 0x017727C8, {0x00A6D85C, 97, 0xB4B04CA6423BE318ULL}, {0x00A6D52C, 62, 0x7F70ADD7E8FA3D79ULL},
                         {0x00A78C08, 22, 0x549F7DF4CB5C999AULL}, {0x00ABFCF0, 7, 0xBFDFFB3D19B8D46CULL}},
    {"2.17", 0x017727E0, {0x00A6F9A0, 97, 0xD71CB1CBEE07FD14ULL}, {0x00A6F670, 62, 0xA87B1A74B9772665ULL},
                         {0x00A7AD4C, 22, 0x4A812F30789F1D9AULL}, {0x00AC1E34, 7, 0xBFDFFB3D19B8D46CULL}},
    {"Asia 1.00", 0x018765A8, {0x00BB6A90, 106, 0x12EBBFBA53D223D6ULL}, {0x00BB6708, 68, 0xC083EE20FABC3D85ULL},
                              {0x00BC2348, 22, 0xD5B66C1AA3B8B71EULL}, {0x00C09760, 5, 0x55BEDF88A7AD0775ULL}},
    {"Asia 2.01", 0x01A0E070, {0x00C9EA68, 106, 0x5A78441260FDF4EAULL}, {0x00C9E6E0, 68, 0x018FE498FBE26EE6ULL},
                              {0x00CAAB18, 22, 0x8E9B059DFD1222E6ULL}, {0x00CF5858, 5, 0x19BE422F0F96C1D9ULL}},
};

bool pin_ok(const Pin& p)
{
    if (!vm_base || p.addr < kLo || p.addr + 4ull * p.words >= kHi) return false;
    uint64_t h = 0xcbf29ce484222325ULL;
    const unsigned char* b = vm_base + p.addr;
    for (uint32_t i = 0; i < 4 * p.words; i++) h = (h ^ b[i]) * 0x100000001b3ULL;
    return h == p.fnv;
}

struct File { std::filesystem::path host; uint64_t size; std::string mod; };

std::unordered_map<std::string, File> g_files;   // normalised path -> the mod's file (fixed once read)
std::once_flag g_once;
bool g_log, g_dump;
bool g_paths;      // GT5_MODS_LOG=2: every path the game's file layer looks up, once each
bool g_stream;     // the files the game streams too, through its path lookup (see mirror()); GT5_MODS_STREAM=0: not
bool g_whole = true;   // GT5_MODS_WHOLE=0 (a test switch): whole-file loads are not served here
bool g_mirrored;
bool g_list;       // GT5_MODS_DUMP=1 or =paths: mods_dump\paths.txt
const Release* g_rel;            // the release, known from the first load on (nullptr: one whose code is not listed)
std::atomic<bool> g_fetched;     // GT5_MODS_FETCH has run (once, after the game's first own load)
// A mod's file the whole-file path left to the game's own file (a keyed read, a buffer too small for it, a read that
// failed): the path lookup that load makes next, on this thread, is then not sent to the mod's file either, so the
// game reads its own as the log says (and never the mod's file cut to its buffer). Set and cleared around one load.
thread_local const File* t_own;
// [sndorig] the original engine sounds (sound_originals() below)
std::vector<uint32_t> g_snd_keep;              // Sound mod off: the sound numbers whose files are kept this start
std::atomic<bool> g_snd_kept;                  // keep_originals() has run
std::unordered_set<std::string> g_snd_keys;    // Sound mod on: the kept files served (streamed without GT5_MODS_STREAM)
// [swapsound] the engine sounds other cars got (sounds_there() below)
std::mutex g_swap_mu;
std::vector<uint32_t> g_swap_ask;                       // sound numbers whose files are still to be looked for
std::unordered_map<uint32_t, unsigned> g_swap_there;    // sound number -> which of normal0..3, turbo0..3 the game has, a bit each
std::atomic<int> g_swap_due, g_swap_known;
std::mutex g_said_mu;
std::unordered_set<std::string> g_said, g_dumped;


uint32_t rd32(uint32_t a) { const unsigned char* p = vm_base + a; return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
void wr32(uint32_t a, uint32_t v) { unsigned char* p = vm_base + a; p[0] = (unsigned char)(v >> 24); p[1] = (unsigned char)(v >> 16); p[2] = (unsigned char)(v >> 8); p[3] = (unsigned char)v; }
void wr64(uint32_t a, uint64_t v) { wr32(a, (uint32_t)(v >> 32)); wr32(a + 4, (uint32_t)v); }

// A path as the table knows it: no leading '/', runs of '/' as one, '\' as '/', ASCII lower case. "" = not a path
// of the volume (another device's, or one that climbs out).
std::string normalise(const char* s, size_t max, bool lower = true)
{
    std::string out;
    size_t i = 0;
    while (i < max && (s[i] == '/' || s[i] == '\\')) i++;
    bool slash = false;
    for (; i < max && s[i]; i++) {
        char c = s[i];
        if (c == '\\') c = '/';
        if (c == '/') { slash = true; continue; }
        if (slash && !out.empty()) out += '/';
        slash = false;
        if (lower && c >= 'A' && c <= 'Z') c = (char)(c + 32);
        if ((unsigned char)c < 0x20 || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|') return "";
        out += c;
        if (out.size() > 400) return "";
    }
    if (i >= max || out.empty()) return "";
    // every part: not "." or "..", not starting with '.'
    size_t b = 0;
    while (b <= out.size()) {
        size_t e = out.find('/', b);
        if (e == std::string::npos) e = out.size();
        if (e == b || out[b] == '.') return "";
        b = e + 1;
    }
    std::string first = out.substr(0, out.find('/'));
    for (char& c : first) if (c >= 'A' && c <= 'Z') c = (char)(c + 32);
    static const char* other[] = {"app_data", "app_data_raw", "app_content", "app_cache", "app_cache_raw", "gttv_bd",
                                  "module", "app_home", "host_root"};
    for (const char* o : other) if (first == o) return "";
    if (first.compare(0, 4, "dev_") == 0) return "";
    return out;
}

FILE* open_rb(const std::filesystem::path& p)
{
#ifdef _WIN32
    return _wfopen(p.c_str(), L"rb");
#else
    return fopen(p.c_str(), "rb");
#endif
}

// A path below a files folder as plain text; false when a name has a character the game's paths never have.
bool plain(const std::filesystem::path& p, std::string* out)
{
    out->clear();
    for (wchar_t c : p.generic_wstring()) {
        if (c < 0x20 || c > 0x7E) return false;
        *out += (char)c;
    }
    return true;
}

// A guest path (a C string in the game's memory) as the table knows it.
std::string guest_path(uint64_t ea, bool lower = true)
{
    if (!vm_base || ea < kLo || ea >= kHi) return "";
    return normalise((const char*)vm_base + (uint32_t)ea, 512, lower);
}

// [freeze] The path the game asks for, as it wrote it, into the freeze report's list of the last 8 files. A copy
// into a stack buffer, no allocation: this runs on every path lookup, with the game's device list locked.
void freeze_note_path(uint64_t ea)
{
    if (!vm_base || ea < kLo || ea >= kHi) return;
    char p[200];
    size_t i = 0;
    for (; i + 1 < sizeof p && ea + i < kHi; i++) {
        const char c = (char)vm_base[(uint32_t)ea + i];
        if (!c) break;
        p[i] = c;
    }
    p[i] = 0;
    if (i) ps3_freeze_file(p);
}

// ---- mods_dump\paths.txt: every path of the volume the game opened, and how --------------------------------------
enum : uint8_t { kWhole = 1, kSize = 2, kOpen = 4, kMod = 8 };
struct Seen { std::string shown; uint8_t how; };
std::mutex g_list_mu;
std::unordered_map<std::string, size_t> g_list_at;   // normalised path -> its place in g_list_rows
std::vector<Seen> g_list_rows;                       // in the order the game first opened them
uint64_t g_list_gen;                                 // changes with every new path or way

// Noted from the game's hooks: a lock, a look-up, a string copy for a new path. No file work here (the alias hook
// runs with the game's device list locked); list_writer() writes the file.
void list_note(const std::string& key, uint64_t path_ea, uint8_t how)
{
    if (key.empty()) return;
    std::lock_guard<std::mutex> lk(g_list_mu);
    auto it = g_list_at.find(key);
    if (it == g_list_at.end()) {
        if (g_list_rows.size() >= 200000) return;   // a bound: far more files than the game has
        g_list_at.emplace(key, g_list_rows.size());
        g_list_rows.push_back(Seen{guest_path(path_ea, false), how});   // as the game spells it
        g_list_gen++;
        return;
    }
    Seen& s = g_list_rows[it->second];
    if ((s.how | how) != s.how) { s.how |= how; g_list_gen++; }
}

// paths.txt written whole (into paths.txt.tmp, then put in its place); false when it could not be.
bool list_write()
{
    std::vector<Seen> rows;
    {
        std::lock_guard<std::mutex> lk(g_list_mu);
        rows = g_list_rows;
    }
    std::error_code ec;
    std::filesystem::create_directories("mods_dump", ec);
    const std::filesystem::path out = std::filesystem::path("mods_dump") / "paths.txt";
    const std::filesystem::path tmp = std::filesystem::path("mods_dump") / "paths.txt.tmp";
    FILE* fp = fopen(tmp.string().c_str(), "wb");
    if (!fp) return false;
    fprintf(fp, "# Every file of the game's volume it opened this start, in the order it first did (GT5_MODS_DUMP).\r\n"
                "# whole: loaded whole (GT5_MODS_DUMP=1 wrote it to mods_dump)  size: its size was asked\r\n"
                "# open: opened by its path; a file with open and not whole is streamed or read in pieces\r\n"
                "#       (GT5_MODS_FETCH=<path> with GT5_MODS_DUMP=1 writes its original to mods_dump)\r\n"
                "# mod: a mod's file was handed over. A mod replaces a file with files\\<path> in its folder.\r\n");
    for (const Seen& s : rows) {
        std::string how;
        if (s.how & kWhole) how += " whole";
        if (s.how & kSize) how += " size";
        if (s.how & kOpen) how += " open";
        if (s.how & kMod) how += " mod";
        fprintf(fp, "%s\t%s\r\n", s.shown.c_str(), how.empty() ? "" : how.c_str() + 1);
    }
    const bool ok = fflush(fp) == 0;
    fclose(fp);
    if (!ok) return false;
    std::filesystem::rename(tmp, out, ec);   // replaces paths.txt (on Windows too)
    if (ec) {                                // a reader holding paths.txt open: again next time
        ec.clear();
        std::filesystem::remove(tmp, ec);
        return false;
    }
    return true;
}

// A host thread of its own, made once: paths.txt again every 2 s while the list grows.
void list_writer()
{
    uint64_t done = 0;
    for (;;) {
        std::this_thread::sleep_for(std::chrono::seconds(2));
        uint64_t gen;
        {
            std::lock_guard<std::mutex> lk(g_list_mu);
            gen = g_list_gen;
        }
        if (gen != done && list_write()) done = gen;
    }
}

// Part 2. The files the game streams or opens piece by piece (models, textures, sounds) never reach its
// load function, but every path it opens first passes its path lookup (the alias resolver), which may answer with
// another path. For a mod's file the answer becomes /APP_DATA_RAW/gt5mods/<path>: the game's own device for plain
// files in its data folder on the hard disk, hdd0/game/<title>/USRDIR, where gt5mods is filled at start with the
// mods' files (hard links, or copies where links can't be made; the folder is emptied first). The game then opens,
// sizes, reads and streams the mod's file itself. With no files mod on, a gt5mods folder left from an earlier start
// is only removed (the game never looks there unless sent).
void mirror()
{
    std::error_code ec;
    const char* hr = getenv("PS3_HDD0_ROOT");   // where the port keeps the PS3's hard disk (the GT5 folder's hdd0)
    const std::filesystem::path games = std::filesystem::path(hr && *hr ? hr : "hdd0") / "game";
    size_t made = 0, failed = 0, roots = 0;
    for (std::filesystem::directory_iterator it(games, ec), end; !ec && it != end; it.increment(ec)) {
        if (!it->is_directory(ec) || !std::filesystem::is_directory(it->path() / "USRDIR" / "PDIPFS", ec)) continue;
        const auto root = it->path() / "USRDIR" / "gt5mods";
        if (g_files.empty()) {
            if (std::filesystem::exists(root, ec)) std::filesystem::remove_all(root, ec);
            ec.clear();
            continue;
        }
        std::filesystem::remove_all(root, ec);
        ec.clear();
        roots++;
        for (const auto& kv : g_files) {
            if (!g_stream && !g_snd_keys.count(kv.first)) continue;   // [sndorig] streamed files off: only those
            const auto to = root / std::filesystem::path(kv.first);
            std::filesystem::create_directories(to.parent_path(), ec);
            std::filesystem::create_hard_link(kv.second.host, to, ec);
            if (ec) {
                ec.clear();
                std::filesystem::copy_file(kv.second.host, to, std::filesystem::copy_options::overwrite_existing, ec);
            }
            if (ec) { failed++; ec.clear(); } else made++;
        }
    }
    if (g_files.empty()) return;
    g_mirrored = roots > 0 && made > 0 && failed == 0;
    if (roots == 0)
        fprintf(stderr, "[modfiles] streamed files: the game's data folder (hdd0\\game\\<title>\\USRDIR\\PDIPFS) is not "
                        "there yet: a mod's files are used where the game loads them whole\n");
    else
        fprintf(stderr, "[modfiles] streamed files: %zu file(s) set out for the game's own reader in %zu data folder(s)"
                        "%s\n", made, roots, g_mirrored ? "" : " (not all: streamed files stay the game's own)");
}

// [sndorig] The GT5 Sound mod (Lunard's; the launcher installs it over the Master Mod, install_mod.ps1 -Addon) adds
// 4,942 files to the game's data folder (hdd0\game\<title>\USRDIR\PDIPFS) and replaces one: K/4D, the head of the
// volume's index, which leads to its own index. So with the Sound mod on, every path it changed leads to its file,
// and the game's own files are still there but no path leads to them; with it off (the launcher puts K/4D back) every
// path leads to the game's own file again. Both indexes are read only by the game (and only one per start), so the
// game's own sound of a car can't be found while the Sound mod is on: it is kept once, at a start with the Sound mod
// off, and served by path at the starts with it on.
// A car's engine sound is a number, the first word of its ENGINE row (gt5_carstats.cpp's engine_sound; the
// launcher has it from mods\car_specs.txt). The game builds the paths "carsound/engine/%05d%s" and
// "carsound/%s/%05d%s" from it (Europe 1.00 0x004EC6C4 / 0x004EC890; the folder is one of normal0..3, turbo0..3, the
// table at 0x0179420C), %s the engine sound interface's extension, ".esgx" (the string beside
// PDIEXT::SOUND::EngineInterfaceSgx's type name). Both are tried, in all nine folders.
//   GT5_SOUND_ORIGINAL=<number>,<number>...   (the launcher's Original sounds window writes it)
// Sound mod off (no "addon: GT5_Sound_mod" in USRDIR\addon_installed.txt): at the game's first own load, each of
// those files the game has is loaded through its own load function (as GT5_MODS_FETCH does) and written to
// GT5\sounds_original\carsound\<folder>\<number>.esgx, unless it is there already. Sound mod on: the files kept there
// are handed to the game in place of the Sound mod's, as a mod's files are (both parts; streamed here even without
// GT5_MODS_STREAM=1, only these files). A mod's own file of the same path wins. Cars sharing an engine sound number
// change together. Not tried in a game: whether the Sound mod changed these paths at all (and not, say, the sound
// numbers in the car database, or a shared bank), and that the game's sound streaming opens them by this lookup.
const char kSndDir[] = "sounds_original";
const char* const kSndFolders[] = {"engine", "normal0", "normal1", "normal2", "normal3", "turbo0", "turbo1", "turbo2", "turbo3"};

std::string snd_key(const char* folder, uint32_t id)
{
    char b[64];
    snprintf(b, sizeof b, "carsound/%s/%05u.esgx", folder, (unsigned)id);
    return b;
}

// The GT5 Sound mod: 1 on in a data folder of the game's, 0 not, -1 no data folder.
int sound_mod_on()
{
    std::error_code ec;
    const char* hr = getenv("PS3_HDD0_ROOT");
    const std::filesystem::path games = std::filesystem::path(hr && *hr ? hr : "hdd0") / "game";
    int found = -1;
    for (std::filesystem::directory_iterator it(games, ec), end; !ec && it != end; it.increment(ec)) {
        const auto usr = it->path() / "USRDIR";
        if (!std::filesystem::is_directory(usr / "PDIPFS", ec)) continue;
        if (found < 0) found = 0;
        FILE* fp = open_rb(usr / "addon_installed.txt");
        if (!fp) continue;
        char line[256];
        while (fgets(line, sizeof line, fp)) {
            size_t n = strlen(line);
            while (n && (line[n - 1] == '\n' || line[n - 1] == '\r' || line[n - 1] == ' ')) line[--n] = 0;
            if (strcmp(line, "addon: GT5_Sound_mod") == 0) found = 1;
        }
        fclose(fp);
    }
    return found;
}

void sound_originals(bool alias)
{
    const char* v = getenv("GT5_SOUND_ORIGINAL");
    if (!v || !*v) return;
    std::vector<uint32_t> ids;
    for (const char* q = v; *q;) {
        if (*q < '0' || *q > '9') { q++; continue; }
        char* e = nullptr;
        const unsigned long n = strtoul(q, &e, 10);
        if (n >= 1 && n <= 99999 && std::find(ids.begin(), ids.end(), (uint32_t)n) == ids.end()) ids.push_back((uint32_t)n);
        q = e;
    }
    if (ids.empty()) return;
    const int on = sound_mod_on();
    std::error_code ec;
    if (on < 0) {
        fprintf(stderr, "[sound-original] the game's data folder is not there yet: nothing to do for %zu engine sound(s)\n",
                ids.size());
        return;
    }
    if (on == 0) {   // the game's own index: keep what isn't kept yet
        for (uint32_t id : ids) {
            bool have = false;
            for (const char* f : kSndFolders)
                have = have || std::filesystem::is_regular_file(std::filesystem::path(kSndDir) / snd_key(f, id), ec);
            if (!have) g_snd_keep.push_back(id);
        }
        if (g_snd_keep.empty())
            fprintf(stderr, "[sound-original] the GT5 Sound mod is off: the game's own sounds of all %zu engine sound(s) "
                            "are kept already (GT5\\sounds_original)\n", ids.size());
        else
            fprintf(stderr, "[sound-original] the GT5 Sound mod is off: the game's own sounds of %zu engine sound(s) are "
                            "kept this start (GT5\\sounds_original), for the starts with the Sound mod on\n",
                    g_snd_keep.size());
        return;
    }
    if (!alias) {
        fprintf(stderr, "[sound-original] the GT5 Sound mod is on, but this build can't hand the game other sound files "
                        "(its path lookup is not hooked): the Sound mod's sounds are used\n");
        return;
    }
    size_t served = 0, missing = 0;
    std::string none;
    for (uint32_t id : ids) {
        size_t n = 0;
        for (const char* f : kSndFolders) {
            const std::string key = snd_key(f, id);
            const std::filesystem::path host = std::filesystem::path(kSndDir) / key;
            if (!std::filesystem::is_regular_file(host, ec)) continue;
            const uint64_t size = (uint64_t)std::filesystem::file_size(host, ec);
            if (ec || size == 0 || size > kMaxFile) { ec.clear(); continue; }
            auto have = g_files.find(key);
            if (have != g_files.end()) {
                fprintf(stderr, "[sound-original] %s: the mod %s has this file: its file is used\n", key.c_str(),
                        have->second.mod.c_str());
                n++;
                continue;
            }
            g_files[key] = File{host, size, "original-sound"};
            g_snd_keys.insert(key);
            n++;
            served++;
        }
        if (!n) {
            missing++;
            if (none.size() < 200) none += (none.empty() ? "" : ", ") + std::to_string(id);
        }
    }
    fprintf(stderr, "[sound-original] the GT5 Sound mod is on: %zu file(s) of %zu engine sound(s) are the game's own%s\n",
            served, ids.size() - missing, served && !g_stream ? " (streamed: only these files)" : "");
    if (missing)
        fprintf(stderr, "[sound-original] not kept yet: %s. Turn the Sound mod off, start the game once and turn it on "
                        "again (the launcher's Mods page)\n", none.c_str());
}

void collect()
{
    const char* l = getenv("GT5_MODS_LOG");
    g_log = l && atoi(l) != 0;
    g_paths = l && atoi(l) >= 2;
    const char* st = getenv("GT5_MODS_STREAM");
    const bool stream_off = !(st && *st && atoi(st) != 0);   // opt-in (GT5_MODS_STREAM=1) until it has run with models, textures and sounds
    unsigned alias_at = 0;
    int alias_how = 0;
    const bool alias = gt5_ppu_hook_in_build("modfile_alias", &alias_at, &alias_how) != 0;
    g_stream = !stream_off && alias;
    const char* wh = getenv("GT5_MODS_WHOLE");
    g_whole = !(wh && *wh && atoi(wh) == 0);
    const char* d = getenv("GT5_MODS_DUMP");
    g_dump = d && atoi(d) != 0;
    g_list = g_dump || (d && strcmp(d, "paths") == 0);
    const char* c = getenv("GT5_COLLECT");
    if (c && atoi(c) != 0) {   // the collect pass reads the game's own files, and many of them: nothing is kept
        g_dump = g_paths = g_stream = g_list = false;
        return;
    }
    std::error_code ec;
    size_t mods = 0, refused = 0;
    for (const auto& f : gt5mod::mod_folders()) {   // in the mods' order: the first mod with a path keeps it
        const auto root = f / "files";
        if (!std::filesystem::is_directory(root, ec)) continue;
        const auto mj = f / "mod.json";
        JVal doc;
        if (!std::filesystem::is_regular_file(mj, ec) || !gt5mod::read_json(mj, &doc)) {
            fprintf(stderr, "[modfiles] %s: a files folder without a mod.json that can be read (left out)\n",
                    gt5mod::name_of(f).c_str());
            continue;
        }
        const JVal* nm = doc.get("name");
        const std::string folder = gt5mod::name_of(f);
        const std::string name = nm && nm->kind == JVal::Str && !nm->s.empty() ? nm->s : folder;
        std::string env;
        if (!gt5mod::mod_on(name, doc, &env)) {
            fprintf(stderr, "[modfiles] %s off (%s)\n", name.c_str(), env.c_str());
            continue;
        }
        size_t n = 0;
        for (std::filesystem::recursive_directory_iterator it(root, ec), end; !ec && it != end; it.increment(ec)) {
            if (!it->is_regular_file(ec)) continue;
            std::string rel;
            const bool ascii = plain(std::filesystem::relative(it->path(), root, ec), &rel);
            const std::string key = ascii ? normalise(rel.c_str(), rel.size() + 1) : std::string();
            const uint64_t size = (uint64_t)it->file_size(ec);
            const char* why = nullptr;
            if (key.empty()) why = "not a path of the game's volume";
            else if (ec || size == 0) why = "empty, or it can't be read";
            else if (size > kMaxFile) why = "over 256 MB";
            else {
                unsigned char head[4] = {0, 0, 0, 0};
                FILE* fp = open_rb(it->path());
                if (!fp || fread(head, 1, 4, fp) < 1) why = "it can't be read";
                else if (head[0] == 0xC5 && head[1] == 0xEE && head[2] == 0xF7 && head[3] == 0xFF)
                    why = "packed: put the unpacked file there (GT5_MODS_DUMP=1 writes files unpacked)";
                if (fp) fclose(fp);
            }
            if (why) {
                fprintf(stderr, "[modfiles] %s: %s left out (%s)\n", name.c_str(), rel.c_str(), why);
                refused++;
                continue;
            }
            auto have = g_files.find(key);
            if (have != g_files.end()) {
                fprintf(stderr, "[modfiles] %s: %s left out (the mod %s has it too, and comes first)\n", name.c_str(),
                        rel.c_str(), have->second.mod.c_str());
                refused++;
                continue;
            }
            g_files[key] = File{it->path(), size, name};
            n++;
        }
        fprintf(stderr, "[modfiles] %s on: %zu file(s) (%s)\n", name.c_str(), n, env.c_str());
        if (n) mods++;
    }
    sound_originals(alias);   // [sndorig] after the mods: a mod's file of the same path wins
    if (!g_files.empty() || refused)
        fprintf(stderr, "[modfiles] %zu file(s) from %zu mod(s) ready to replace the game's own (%zu left out)\n", g_files.size(),
                mods, refused);
    if (g_dump) fprintf(stderr, "[modfiles] GT5_MODS_DUMP=1: the files the game loads are written to mods_dump\n");
    if (g_list) {
        fprintf(stderr, "[modfiles] GT5_MODS_DUMP: mods_dump\\paths.txt names every file of the volume the game opens\n");
        std::thread(list_writer).detach();
    }
    if (!g_files.empty()) {
        if (stream_off)
            fprintf(stderr, "[modfiles] streamed files: off (GT5_MODS_STREAM=1 turns them on): a mod's files are used where the game "
                            "loads them whole%s\n", g_snd_keys.empty() ? "" : " (the original sounds' are streamed)");
        else if (!alias)
            fprintf(stderr, "[modfiles] streamed files: the game's path lookup is not hooked in this build: a mod's files "
                            "are used where the game loads them whole\n");
        else if (g_log)
            fprintf(stderr, "[modfiles] streamed files: the path lookup at 0x%08X is hooked (pinned by %s)\n", alias_at,
                    alias_how ? "the game's code" : "the lifted text");
    }
    if (g_stream || !g_snd_keys.empty()) mirror();   // with no files mod on: only a gt5mods folder left from an earlier start goes
}

const File* find(uint64_t path_ea, std::string* key)
{
    std::call_once(g_once, collect);
    if (g_files.empty() || !g_whole) return nullptr;
    *key = guest_path(path_ea);
    if (key->empty()) return nullptr;
    auto it = g_files.find(*key);
    return it == g_files.end() ? nullptr : &it->second;
}

void (*lifted(uint32_t code))(ppu_context*)
{
    for (uint64_t j = 0; j < function_table_count; j++)
        if (function_table[j].addr == code) return function_table[j].func;
    return nullptr;
}

// A function of the game called from here, on the calling thread: a copy of its registers with a frame of its own
// below the caller's, the game's function, its pending tail calls. The caller's registers are not touched.
uint64_t call(const ppu_context* from, void (*fn)(ppu_context*), uint32_t code, uint32_t toc, uint64_t a0, uint64_t a1,
              uint64_t a2 = 0, uint64_t a3 = 0, uint64_t a4 = 0, uint64_t a5 = 0)
{
    ppu_context c = *from;
    c.gpr[1] = (from->gpr[1] - 0x400) & ~0xFull;
    wr64((uint32_t)c.gpr[1], from->gpr[1]);   // the back chain
    c.gpr[2] = toc;
    c.gpr[3] = a0; c.gpr[4] = a1; c.gpr[5] = a2; c.gpr[6] = a3; c.gpr[7] = a4; c.gpr[8] = a5;
    c.lr = 0;
    c.cia = code;
    ppu_context* saved = g_active_ctx;
    g_active_ctx = &c;
    fn(&c);
    while (g_trampoline_fn) {
        void (*tf)(void*) = g_trampoline_fn;
        g_trampoline_fn = nullptr;
        tf(&c);
    }
    g_active_ctx = saved;
    return c.gpr[3];
}

bool read_into(const File& f, uint32_t ea)
{
    FILE* fp = open_rb(f.host);
    if (!fp) return false;
    vm_pages_ready(vm_base, ea, f.size);
    const size_t got = fread(vm_base + ea, 1, (size_t)f.size, fp);
    const bool more = got == f.size && fgetc(fp) != EOF;   // it grew since the start: the sizes the game was told are off
    fclose(fp);
    return got == f.size && !more;
}

// [career] The first A-Spec event with the career races behind its own (gt5_career.cpp). The text gets longer, so this is only for
// a load whose memory the game's allocator gave: the result gets a new piece of it, the old one is freed as the caller would.
void career_races(const ppu_context* ctx, const Release* rel, const std::string& key, uint32_t result)
{
    if (!rel || key != "textdata/gt5/aspec_race/r101.xml") return;
    const uint32_t old = rd32(result + 0x20);
    const uint64_t size = (uint64_t)rd32(result + 0x10) << 32 | rd32(result + 0x14);
    if (rd32(result) != 0 || old < kLo || old >= kHi || !size || size > kMaxFile || old + size > kHi) return;
    const std::string more = gt5_hard_prizes(gt5_career_races());
    if (more.empty()) return;
    const std::string all = career::with((const char*)vm_base + old, (size_t)size, more);
    static void (*const alloc_fn)(ppu_context*) = lifted(rel->alloc.addr);
    static void (*const free_fn)(ppu_context*) = lifted(rel->free_.addr);
    if (all.empty() || !alloc_fn || !free_fn) return;
    const uint32_t buf = (uint32_t)call(ctx, alloc_fn, rel->alloc.addr, rel->toc, all.size(), 1);
    if (buf < kLo || buf >= kHi) return;
    vm_pages_ready(vm_base, buf, all.size());
    memcpy(vm_base + buf, all.data(), all.size());
    wr32(result + 8, rd32(result + 8) & ~1u);                    // not packed
    wr64(result + 0x10, all.size());
    wr64(result + 0x18, all.size());
    wr32(result + 0x20, buf);
    call(ctx, free_fn, rel->free_.addr, rel->toc, old, 0);
}

// [hardcore] The file whose load ended with this result: its bytes as they are now.
void hardcore_rules(const std::string& key, uint32_t result)
{
    const uint32_t buf = rd32(result + 0x20);
    const uint64_t size = (uint64_t)rd32(result + 0x10) << 32 | rd32(result + 0x14);
    if (rd32(result) != 0 || buf < kLo || buf >= kHi || !size || size > kMaxFile || buf + size > kHi) return;
    gt5_hardcore_apply(key.c_str(), vm_base + buf, size);
}

void say_once(const std::string& key, const char* fmt, const char* a, unsigned long long n, const char* b)
{
    {
        std::lock_guard<std::mutex> lk(g_said_mu);
        if (!g_said.insert(key + "|" + fmt).second) return;
    }
    fprintf(stderr, fmt, a, n, b);
}

// GT5_MODS_DUMP=1: what the game got for this path, once per start.
void dump(const std::string& key, uint64_t path_ea, uint32_t buf, uint64_t size)
{
    {
        std::lock_guard<std::mutex> lk(g_said_mu);
        if (!g_dumped.insert(key).second) return;
    }
    const unsigned char* p = vm_base + buf;
    if (size >= 4 && p[0] == 0xC5 && p[1] == 0xEE && p[2] == 0xF7 && p[3] == 0xFF) {
        fprintf(stderr, "[modfiles] dump: %s is read packed by the game (not written)\n", key.c_str());
        return;
    }
    std::error_code ec;
    const std::string shown = guest_path(path_ea, false);   // as the game spells it (a mod's files match in any case)
    const std::filesystem::path out = std::filesystem::path("mods_dump") / std::filesystem::path(shown);
    std::filesystem::create_directories(out.parent_path(), ec);
    FILE* fp = fopen(out.string().c_str(), "wb");
    if (!fp) return;
    fwrite(p, 1, (size_t)size, fp);
    fclose(fp);
    fprintf(stderr, "[modfiles] dump: %s (%llu bytes)\n", shown.c_str(), (unsigned long long)size);
}

// GT5_MODS_FETCH=<path>;<path>... with GT5_MODS_DUMP=1: the game's own load is asked for each of these files, so the
// dump has them, whole and unpacked, without playing up to the place the game needs them: the way to the files the
// game only streams (a car's model, a sound bank). Once, right after the game's first own load, on that thread.
void fetch_all(ppu_context* ctx)
{
    const char* list = getenv("GT5_MODS_FETCH");
    if (!list || !*list || !g_dump) return;
    const Release* rel = g_rel;
    void (*alloc_fn)(ppu_context*) = rel ? lifted(rel->alloc.addr) : nullptr;
    void (*free_fn)(ppu_context*) = rel ? lifted(rel->free_.addr) : nullptr;
    void (*load_fn)(ppu_context*) = rel ? lifted(rel->load.addr) : nullptr;
    void (*stat_fn)(ppu_context*) = rel ? lifted(rel->stat.addr) : nullptr;
    if (!alloc_fn || !free_fn || !load_fn || !stat_fn) {
        fprintf(stderr, "[modfiles] fetch: not on this release of the game\n");
        return;
    }
    // One block of the game's memory: +0 the result, +0x40 {buffer, size}, +0x50 the callbacks (none), +0x80 the path.
    const uint32_t mem = (uint32_t)call(ctx, alloc_fn, rel->alloc.addr, rel->toc, 0x400, 1);
    if (mem < kLo || mem >= kHi) return;
    std::string all = list;
    size_t b = 0;
    while (b <= all.size()) {
        size_t e = all.find(';', b);
        if (e == std::string::npos) e = all.size();
        std::string path = all.substr(b, e - b);
        b = e + 1;
        while (!path.empty() && (path.back() == ' ' || path.back() == '\r')) path.pop_back();
        while (!path.empty() && path[0] == ' ') path.erase(0, 1);
        for (char& ch : path) if (ch == '\\') ch = '/';
        if (path.empty()) continue;
        if (path[0] != '/') path.insert(0, "/");
        if (path.size() > 0x2F0 || normalise(path.c_str(), path.size() + 1).empty()) {
            fprintf(stderr, "[modfiles] fetch: %s is not a path of the game's volume\n", path.c_str());
            continue;
        }
        memset(vm_base + mem, 0, 0x400);
        memcpy(vm_base + mem + 0x80, path.c_str(), path.size() + 1);
        call(ctx, stat_fn, rel->stat.addr, rel->toc, mem, mem + 0x80);
        const uint64_t size = (uint64_t)rd32(mem + 0x10) << 32 | rd32(mem + 0x14);
        if (rd32(mem) != 0 || size == 0) {
            fprintf(stderr, "[modfiles] fetch: %s: the game has no such file\n", path.c_str());
            continue;
        }
        if (size > kMaxFile) {
            fprintf(stderr, "[modfiles] fetch: %s: %llu bytes is more than is fetched (256 MB)\n", path.c_str(),
                    (unsigned long long)size);
            continue;
        }
        memset(vm_base + mem, 0, 0x80);
        call(ctx, load_fn, rel->load.addr, rel->toc, mem, mem + 0x80, 0, mem + 0x40, mem + 0x50, 1);   // the dump keeps it
        const uint32_t buf = rd32(mem + 0x20);
        const bool ok = rd32(mem) == 0 && buf >= kLo && buf < kHi;
        if (ok) call(ctx, free_fn, rel->free_.addr, rel->toc, buf, 0);
        else fprintf(stderr, "[modfiles] fetch: %s: the game could not load it\n", path.c_str());
    }
    call(ctx, free_fn, rel->free_.addr, rel->toc, mem, 0);
}

// [sndorig] With the Sound mod off: the game's own engine sound files of the numbers asked for, loaded through the
// game's load function (as fetch_all) and written to GT5\sounds_original. Once, right after the game's first own load.
void keep_originals(ppu_context* ctx)
{
    const Release* rel = g_rel;
    void (*alloc_fn)(ppu_context*) = rel ? lifted(rel->alloc.addr) : nullptr;
    void (*free_fn)(ppu_context*) = rel ? lifted(rel->free_.addr) : nullptr;
    void (*load_fn)(ppu_context*) = rel ? lifted(rel->load.addr) : nullptr;
    void (*stat_fn)(ppu_context*) = rel ? lifted(rel->stat.addr) : nullptr;
    if (!alloc_fn || !free_fn || !load_fn || !stat_fn) {
        fprintf(stderr, "[sound-original] keeping the game's own sounds: not on this release of the game\n");
        return;
    }
    const uint32_t mem = (uint32_t)call(ctx, alloc_fn, rel->alloc.addr, rel->toc, 0x400, 1);
    if (mem < kLo || mem >= kHi) return;
    std::error_code ec;
    size_t kept = 0;
    for (uint32_t id : g_snd_keep) {
        size_t n = 0;
        for (const char* folder : kSndFolders) {
            const std::string key = snd_key(folder, id), path = "/" + key;
            if (g_files.count(key)) continue;   // a mod's file: not the game's own
            memset(vm_base + mem, 0, 0x400);
            memcpy(vm_base + mem + 0x80, path.c_str(), path.size() + 1);
            call(ctx, stat_fn, rel->stat.addr, rel->toc, mem, mem + 0x80);
            const uint64_t size = (uint64_t)rd32(mem + 0x10) << 32 | rd32(mem + 0x14);
            if (rd32(mem) != 0 || size == 0 || size > kMaxFile) continue;   // not one of this car's
            memset(vm_base + mem, 0, 0x80);
            call(ctx, load_fn, rel->load.addr, rel->toc, mem, mem + 0x80, 0, mem + 0x40, mem + 0x50, 1);
            const uint32_t buf = rd32(mem + 0x20);
            const uint64_t got = (uint64_t)rd32(mem + 0x10) << 32 | rd32(mem + 0x14);
            if (rd32(mem) != 0 || buf < kLo || buf >= kHi || got == 0 || got > kMaxFile || buf + got > kHi) {
                fprintf(stderr, "[sound-original] %s: the game could not load it\n", key.c_str());
                continue;
            }
            const unsigned char* b = vm_base + buf;
            bool ok = !(got >= 4 && b[0] == 0xC5 && b[1] == 0xEE && b[2] == 0xF7 && b[3] == 0xFF);   // packed: not kept
            const std::filesystem::path out = std::filesystem::path(kSndDir) / key;
            std::filesystem::path tmp = out;
            tmp += ".part";
            if (ok) {
                std::filesystem::create_directories(out.parent_path(), ec);
                ec.clear();
                FILE* fp = fopen(tmp.string().c_str(), "wb");
                ok = fp && fwrite(b, 1, (size_t)got, fp) == (size_t)got;
                if (fp && fclose(fp) != 0) ok = false;
                if (ok) std::filesystem::rename(tmp, out, ec);
                if (!ok || ec) { std::filesystem::remove(tmp, ec); ok = false; }
            }
            call(ctx, free_fn, rel->free_.addr, rel->toc, buf, 0);
            fprintf(stderr, ok ? "[sound-original] kept the game's own %s (%llu bytes)\n"
                               : "[sound-original] %s (%llu bytes) could not be kept\n",
                    key.c_str(), (unsigned long long)got);
            if (ok) { n++; kept++; }
        }
        if (!n) fprintf(stderr, "[sound-original] the game has no carsound/<folder>/%05u.esgx: nothing kept for it\n", (unsigned)id);
    }
    call(ctx, free_fn, rel->free_.addr, rel->toc, mem, 0);
    fprintf(stderr, "[sound-original] %zu file(s) kept for %zu engine sound(s)\n", kept, g_snd_keep.size());
}

// [swapsound] A car's sound is two files of its engine's number: carsound/engine/<number>, heard in the car, and carsound/<folder>/
// <number>, the exhaust. The folder is the car's own state: normal or turbo, and the stage of its exhaust, 0 to 3 (Europe 1.00
// 0x53C2F8). GT5 has only the files its own cars can need: a tuned race car's engine just the one for its own exhaust. A car that got
// that engine (gt5_carstats.cpp) asks for another, there is none, and it is silent from behind (issue 250). So the files of
// each such number are looked for once, and a folder without one is answered with the nearest that has it.
void sounds_there(ppu_context* ctx)
{
    std::vector<uint32_t> ids;
    {
        std::lock_guard<std::mutex> lk(g_swap_mu);
        ids.swap(g_swap_ask);
        g_swap_due = 0;
    }
    const Release* const rel = g_rel;
    void (*const alloc_fn)(ppu_context*) = rel ? lifted(rel->alloc.addr) : nullptr;
    void (*const free_fn)(ppu_context*) = rel ? lifted(rel->free_.addr) : nullptr;
    void (*const stat_fn)(ppu_context*) = rel ? lifted(rel->stat.addr) : nullptr;
    if (!alloc_fn || !free_fn || !stat_fn) return;
    const uint32_t mem = (uint32_t)call(ctx, alloc_fn, rel->alloc.addr, rel->toc, 0x400, 1);   // laid out as in fetch_all
    if (mem < kLo || mem >= kHi) return;
    for (const uint32_t id : ids) {
        unsigned there = 0;
        for (int i = 0; i < 8; i++) {
            const std::string path = "/" + snd_key(kSndFolders[1 + i], id);
            memset(vm_base + mem, 0, 0x400);
            memcpy(vm_base + mem + 0x80, path.c_str(), path.size() + 1);
            call(ctx, stat_fn, rel->stat.addr, rel->toc, mem, mem + 0x80);
            if (rd32(mem) == 0 && (rd32(mem + 0x10) | rd32(mem + 0x14))) there |= 1u << i;
        }
        fprintf(stderr, "[swapsound] engine sound %05u: exhausts normal %s%s%s%s turbo %s%s%s%s\n", (unsigned)id, there & 1 ? "0" : "-",
                there & 2 ? "1" : "-", there & 4 ? "2" : "-", there & 8 ? "3" : "-", there & 16 ? "0" : "-", there & 32 ? "1" : "-",
                there & 64 ? "2" : "-", there & 128 ? "3" : "-");
        std::lock_guard<std::mutex> lk(g_swap_mu);
        g_swap_there[id] = there;
        g_swap_known = 1;
    }
    call(ctx, free_fn, rel->free_.addr, rel->toc, mem, 0);
}

// The file to take for this one, "" when it is there itself, or nothing is known of it.
std::string sound_instead(const std::string& key)
{
    if (key.compare(0, 9, "carsound/") != 0) return "";
    for (int i = 0; i < 8; i++) {
        const std::string head = std::string("carsound/") + kSndFolders[1 + i] + "/";
        if (key.compare(0, head.size(), head) != 0) continue;
        const uint32_t id = (uint32_t)strtoul(key.c_str() + head.size(), nullptr, 10);
        std::lock_guard<std::mutex> lk(g_swap_mu);
        const auto it = g_swap_there.find(id);
        if (it == g_swap_there.end() || !it->second || (it->second >> i & 1)) return "";
        int best = -1, far = 99;
        for (int n = 0; n < 8; n++) {                  // the same kind of engine first, then the nearest stage, of two the louder
            if (!(it->second >> n & 1)) continue;
            const int stage = (n & 3) - (i & 3), d = ((n ^ i) & 4 ? 20 : 0) + (stage < 0 ? -2 * stage + 1 : 2 * stage);
            if (d < far) { far = d; best = n; }
        }
        return snd_key(kSndFolders[1 + best], id);
    }
    return "";
}

// [split] Opponents in split screen (gt5_splitbots.cpp): a changed copy of one of the game's scripts, made at every start from the
// player's own (or a mod's), in gt5own beside gt5mods; the path lookup answers with it. Not in gt5mods: a file there can be the
// mod's own, linked.
const char kSplitScript[] = "/scripts/gt5/util/GameParameterUtilImpl.adc", kSplitKey[] = "scripts/gt5/util/gameparameterutilimpl.adc";
std::atomic<bool> g_split_done, g_split_ready;

template <class F> void own_folders(F f)   // gt5own in every data folder of the game's
{
    std::error_code ec;
    const char* const hr = getenv("PS3_HDD0_ROOT");
    const std::filesystem::path games = std::filesystem::path(hr && *hr ? hr : "hdd0") / "game";
    for (std::filesystem::directory_iterator it(games, ec), end; !ec && it != end; it.increment(ec)) {
        std::error_code e;
        if (it->is_directory(e) && std::filesystem::is_directory(it->path() / "USRDIR" / "PDIPFS", e)) f(it->path() / "USRDIR" / "gt5own");
    }
}

// Once, right after the game's first own load, on that thread (as fetch_all).
void split_script(ppu_context* ctx)
{
    const Release* const rel = g_rel;
    void (*const alloc_fn)(ppu_context*) = rel ? lifted(rel->alloc.addr) : nullptr;
    void (*const free_fn)(ppu_context*) = rel ? lifted(rel->free_.addr) : nullptr;
    void (*const load_fn)(ppu_context*) = rel ? lifted(rel->load.addr) : nullptr;
    if (!alloc_fn || !free_fn || !load_fn || !gt5_ppu_hook_in_build("modfile_alias", nullptr, nullptr)) {
        fprintf(stderr, "[split-bots] no opponents in split screen: not on this release of the game\n");
        return;
    }
    const uint32_t mem = (uint32_t)call(ctx, alloc_fn, rel->alloc.addr, rel->toc, 0x400, 1);   // laid out as in fetch_all
    if (mem < kLo || mem >= kHi) return;
    memset(vm_base + mem, 0, 0x400);
    memcpy(vm_base + mem + 0x80, kSplitScript, sizeof kSplitScript);
    call(ctx, load_fn, rel->load.addr, rel->toc, mem, mem + 0x80, 0, mem + 0x40, mem + 0x50, 1);
    const uint32_t buf = rd32(mem + 0x20);
    const uint64_t size = (uint64_t)rd32(mem + 0x10) << 32 | rd32(mem + 0x14);
    std::vector<uint8_t> out;
    bool ok = false;
    if (rd32(mem) == 0 && buf >= kLo && buf < kHi) {
        if (size && size <= 16u << 20 && buf + size <= kHi) ok = gt5_splitbots_script(vm_base + buf, size, &out);
        call(ctx, free_fn, rel->free_.addr, rel->toc, buf, 0);
    } else {
        fprintf(stderr, "[split-bots] no opponents in split screen: the game's script could not be loaded\n");
    }
    call(ctx, free_fn, rel->free_.addr, rel->toc, mem, 0);
    if (!ok) return;
    size_t made = 0, all = 0;
    own_folders([&](const std::filesystem::path& root) {
        std::error_code ec;
        const auto to = root / kSplitKey;
        std::filesystem::create_directories(to.parent_path(), ec);
        all++;
        FILE* const fp = fopen(to.string().c_str(), "wb");
        const bool whole = fp && fwrite(out.data(), 1, out.size(), fp) == out.size();
        if (fp && fclose(fp) == 0 && whole) made++;
    });
    if (!made || made != all) {
        fprintf(stderr, "[split-bots] no opponents in split screen: the changed script could not be written\n");
        return;
    }
    g_split_ready = true;
    gt5_splitbots_ready();
}

// Once the game is loaded and before it runs: the mods' files are read and set out (mirror()) here, not at the game's
// first path lookup, where it holds its device list's lock.
void modfiles_loaded()
{
    std::call_once(g_once, collect);
    own_folders([](const std::filesystem::path& root) { std::error_code ec; if (std::filesystem::exists(root, ec)) std::filesystem::remove_all(root, ec); });   // [split] from an earlier start
}
const int s_registered = (ps3_on_loaded(modfiles_loaded), 0);

}  // namespace

// [swapsound] gt5_carstats.cpp: a car gets the engine with this sound. Looked for at the game's next load, on its thread.
extern "C" void gt5_modfiles_sound(unsigned id)
{
    if (!id || id > 99999) return;
    std::lock_guard<std::mutex> lk(g_swap_mu);
    if (g_swap_there.count(id) || std::find(g_swap_ask.begin(), g_swap_ask.end(), id) != g_swap_ask.end()) return;
    g_swap_ask.push_back(id);
    g_swap_due = 1;
}

// How many mod files replace the game's own (gt5_carstats.cpp: the "-mod" name in LAN play).
extern "C" int gt5_modfiles_count(void)
{
    std::call_once(g_once, collect);
    return (int)g_files.size();
}

// Before the game's load: 1 = the mod's file is in place and the result written (the game's load must not run).
extern "C" int gt5_pre_modfile_load(ppu_context* ctx)
{
    static std::once_flag seen;
    std::call_once(seen, [&] {
        std::call_once(g_once, collect);
        const char* which = "another release";
        bool code = false;
        for (const Release& r : kReleases)
            if ((uint32_t)ctx->gpr[2] == r.toc) {
                which = r.name;
                code = pin_ok(r.load) && pin_ok(r.stat) && pin_ok(r.alloc) && pin_ok(r.free_);
                if (code) g_rel = &r;   // only a release whose file code is the one listed
            }
        { char note[96];   // [freeze] the report's "game:" line
          snprintf(note, sizeof note, "the game's code is release %s%s", which,
                   strcmp(which, "another release") && !code ? " (its file code differs)" : "");
          ps3_freeze_note(1, note); }
        if (!g_files.empty() || g_dump || gt5_modevents_count() > 0)
            fprintf(stderr, "[modfiles] the game's file loads pass here (%s%s)\n", which,
                    g_rel ? "" : ": a mod's file goes only into a buffer the game brings");
    });
    t_own = nullptr;
    std::string key;
    const File* f = find(ctx->gpr[4], &key);
    if (!f) return 0;
    const uint32_t result = (uint32_t)ctx->gpr[3], opts = (uint32_t)ctx->gpr[5], desc = (uint32_t)ctx->gpr[6],
                   cb = (uint32_t)ctx->gpr[7];
    if (result < kLo || result >= kHi || desc < kLo || desc >= kHi) return 0;
    if (opts != 0 || cb < kLo || cb >= kHi || rd32(cb) != 0 || rd32(cb + 8) != 0) {
        say_once(key, "[modfiles] %s: the game reads this one in a way of its own (%llu): its own file is used%s\n",
                 key.c_str(), (unsigned long long)opts, "");
        t_own = f;
        return 0;
    }
    uint32_t buf = rd32(desc);
    const uint32_t cap = rd32(desc + 4);
    const Release* rel = g_rel && (uint32_t)ctx->gpr[2] == g_rel->toc ? g_rel : nullptr;   // pinned by its code
    bool ours = false;
    if (buf != 0) {
        if (buf < kLo || buf >= kHi) return 0;
        if (f->size > cap) {
            say_once(key, "[modfiles] %s: %llu bytes is more than the room the game has for this file: its own file is used%s\n",
                     key.c_str(), (unsigned long long)f->size, "");
            t_own = f;
            return 0;
        }
    } else {
        if (cap != 0 || !rel) return 0;
        static void (*alloc_fn)(ppu_context*) = nullptr;
        static std::once_flag once;
        std::call_once(once, [&] { alloc_fn = lifted(rel->alloc.addr); });
        if (!alloc_fn) return 0;
        buf = (uint32_t)call(ctx, alloc_fn, rel->alloc.addr, rel->toc, f->size, 1);
        if (buf < kLo || buf >= kHi) return 0;
        ours = true;
    }
    if (!read_into(*f, buf)) {
        if (ours) {
            static void (*free_fn)(ppu_context*) = nullptr;
            static std::once_flag once;
            std::call_once(once, [&] { free_fn = lifted(rel->free_.addr); });
            if (free_fn) call(ctx, free_fn, rel->free_.addr, rel->toc, buf, 0);
            say_once(key, "[modfiles] %s: the mod's file could not be read (%llu bytes expected): the game's own is used%s\n",
                     key.c_str(), (unsigned long long)f->size, "");
            t_own = f;
            return 0;
        }
        // The caller's buffer may hold a part of it now, and the game's own load fills it again from the start.
        say_once(key, "[modfiles] %s: the mod's file could not be read (%llu bytes expected): the game's own is used%s\n",
                 key.c_str(), (unsigned long long)f->size, "");
        t_own = f;
        return 0;
    }
    memset(vm_base + result, 0, 0x3C);
    wr64(result + 0x10, f->size);
    wr64(result + 0x18, f->size);
    wr32(result + 0x20, buf);
    if (ours) career_races(ctx, rel, key, result);   // [career]
    if (gt5_hardcore_wanted()) hardcore_rules(key, result);
    if (g_list) list_note(key, ctx->gpr[4], kWhole | kMod);
    if (key == kSongList) gt5_music_library_seen(vm_base + buf, f->size);   // [shops3]
    if (g_log)
        say_once(key, ours ? "[modfiles] served %s (%llu bytes, from the mod %s, into memory asked of the game)\n"
                           : "[modfiles] served %s (%llu bytes, from the mod %s, into the game's own buffer)\n",
                 key.c_str(), (unsigned long long)f->size, f->mod.c_str());
    return 1;   // r3 is still the result, as the game's load returns it
}

// After the game's load ran (a path no mod has): GT5_MODS_DUMP=1 keeps a copy of what the game got, and a mod's
// "events" part changes the numbers of an event file where it lies (gt5_modevents.cpp).
extern "C" void gt5_hook_modfile_load(ppu_context* ctx, uint64_t r3, uint64_t r4, uint64_t r5, uint64_t r6)
{
    t_own = nullptr;   // the game's own load of a path the whole-file path left to it is done
    std::call_once(g_once, collect);
    const bool events = gt5_modevents_wanted() != 0;                    // a mod's, or GT5_RACE_LAPS (the menu can change it)
    const bool cars = race_cars_wanted() != 0;                          // PS3_RACE_CARS (the menu can change it)
    const bool shorter = gt5_endurance_wanted() != 0;                   // GT5_ENDURANCE (the menu can change it)
    if (g_dump && g_rel && !g_fetched.exchange(true)) fetch_all(ctx);   // its own loads come back here: the flag is set
    if (gt5_splitbots_wanted() && !g_split_done.exchange(true)) split_script(ctx);   // [split] the same
    if (g_swap_due.load(std::memory_order_relaxed) && g_rel) sounds_there(ctx);   // [swapsound]
    if (!g_snd_keep.empty() && !g_snd_kept.exchange(true)) {   // [sndorig]
        if (g_rel) keep_originals(ctx);
        else fprintf(stderr, "[sound-original] keeping the game's own sounds: not on this release of the game\n");
    }
    const bool songs = gt5_music_library_wanted() != 0;                 // [shops3] until the list of songs was read
    const bool career = gt5_career_there() != 0;                        // [career]
    const bool hardcore = gt5_hardcore_wanted() != 0;                   // [hardcore]
    if ((!g_dump && !g_list && !events && !cars && !shorter && !songs && !career && !hardcore) || r5 != 0) return;
    const uint32_t result = (uint32_t)r3;
    if (result < kLo || result >= kHi) return;
    const uint32_t buf = rd32(result + 0x20);
    const uint64_t size = (uint64_t)rd32(result + 0x10) << 32 | rd32(result + 0x14);
    if (rd32(result) != 0 || buf < kLo || buf >= kHi || size == 0 || size > kMaxFile || buf + size > kHi) return;
    const std::string key = guest_path(r4);
    if (key.empty()) return;
    if (g_list) list_note(key, r4, kWhole);
    if (songs && key == kSongList) gt5_music_library_seen(vm_base + buf, size);
    if (g_dump) dump(key, r4, buf, size);              // the game's own bytes, before a mod's numbers go in
    const uint64_t endurance = shorter ? gt5_endurance_events(key.c_str(), vm_base + buf, size) : 0;   // by the game's own lengths
    if (events) gt5_modevents_apply(key.c_str(), vm_base + buf, size);
    if (cars) race_cars_events_apply(key.c_str(), vm_base + buf, size);   // after a mod's own numbers
    if (endurance) gt5_endurance_apply(key.c_str(), vm_base + buf, size, endurance);
    if (career && r6 >= kLo && r6 < kHi && !rd32((uint32_t)r6) && !rd32((uint32_t)r6 + 4)) career_races(ctx, g_rel, key, result);
    if (hardcore) hardcore_rules(key, result);                        // last: the races of the mods get the rules too
}

// After the game's path lookup (r3 the path, r4 a buffer of r5 bytes; it answers the buffer when one of the game's
// own aliases applied, else 0): a mod's file is answered with its place in the game's data folder (mirror()). The
// game holds its device list's lock here: no call into the game, no file work.
extern "C" void gt5_hook_modfile_alias(ppu_context* ctx, uint64_t r3, uint64_t r4, uint64_t r5, uint64_t)
{
    freeze_note_path(r3);   // [freeze] what the game opens last is in the freeze report
    std::call_once(g_once, collect);
    if (gt5_music_path_watch()) {   // [shops2] a held fade of the player's menu music watches for a screen's load
        const std::string p = guest_path(ctx->gpr[3] ? r4 : r3);
        if (!p.empty()) gt5_music_path_seen(p.c_str());
    }
#if defined(_WIN32) || defined(GT5_HAVE_GOVERNOR)
    if (gt5_heavy_path_watch() && vm_base && r3 >= kLo && r3 < kHi)   // [heavy] crs/<code>.*: the track a race loads
        gt5_heavy_path_seen((const char*)vm_base + (uint32_t)r3, (size_t)(kHi - (uint32_t)r3));
#endif
#ifdef _WIN32
    if (gt5_rig_path_watch()) {     // [rig] the project the game loads (projects/gt5/<name>/...) for the test rig
        const std::string p = guest_path(ctx->gpr[3] ? r4 : r3);
        if (!p.empty()) gt5_rig_path_seen(p.c_str());
    }
    if (gt5_showcar_wanted()) {     // GT5_REVS: the car on show in the menus
        const std::string p = guest_path(ctx->gpr[3] ? r4 : r3);
        if (!p.empty()) gt5_showcar_path_seen(p.c_str());
    }
    if (gt5_texcars_path_watch()) { // [wtex] the car whose files load, for the saved textures' owners.txt
        const std::string p = guest_path(ctx->gpr[3] ? r4 : r3);
        if (!p.empty()) gt5_texcars_path_seen(p.c_str());
    }
#endif
    if (gt5_stdcockpit_on()) {      // [stdcockpit] a standard car's interior or dials: a premium car's (a mod's file wins)
        const uint64_t asked = ctx->gpr[3] ? r4 : r3;
        const std::string key = guest_path(asked);
        char to[96];
        const uint32_t buf = (uint32_t)r4, cap = (uint32_t)r5;
        if (!key.empty() && !(g_mirrored && g_files.count(key)) && gt5_stdcockpit_alias(key.c_str(), to, sizeof to) &&
            buf >= kLo && buf < kHi && cap <= 0x1000 && strlen(to) + 1 <= cap) {
            memcpy(vm_base + buf, to, strlen(to) + 1);
            ctx->gpr[3] = r4;
            return;
        }
    }
    if (g_swap_known.load(std::memory_order_relaxed)) {             // [swapsound]
        const std::string key = guest_path(ctx->gpr[3] ? r4 : r3), other = sound_instead(key);
        const uint32_t buf = (uint32_t)r4, cap = (uint32_t)r5;
        if (!other.empty() && buf >= kLo && buf < kHi && cap <= 0x1000 && other.size() + 30 <= cap) {
            const std::string to = (g_mirrored && g_files.count(other) ? "/APP_DATA_RAW/gt5mods/" : "/") + other;
            memcpy(vm_base + buf, to.c_str(), to.size() + 1);
            ctx->gpr[3] = r4;
            bool first;
            {
                std::lock_guard<std::mutex> lk(g_said_mu);
                first = g_said.insert(key + "|swap").second;
            }
            if (first) fprintf(stderr, "[swapsound] %s is not there: %s\n", key.c_str(), other.c_str());
            return;
        }
    }
    if (g_split_ready.load(std::memory_order_acquire) && guest_path(ctx->gpr[3] ? r4 : r3) == kSplitKey) {   // [split]
        const std::string to = std::string("/APP_DATA_RAW/gt5own/") + kSplitKey;
        const uint32_t buf = (uint32_t)r4, cap = (uint32_t)r5;
        if (buf >= kLo && buf < kHi && cap <= 0x1000 && to.size() + 1 <= cap) {
            memcpy(vm_base + buf, to.c_str(), to.size() + 1);
            ctx->gpr[3] = r4;
            say_once(kSplitKey, "[split-bots] the game opens the changed script%s\n", "", 0, "");
            return;
        }
    }
    if (!g_paths && !g_mirrored && !g_list) return;
    const uint64_t asked = ctx->gpr[3] ? r4 : r3;   // what the game goes on with
    const std::string key = guest_path(asked);
    if (key.empty()) return;
    if (g_list) list_note(key, asked, (uint8_t)(kOpen | (g_mirrored && g_files.count(key) ? kMod : 0)));
    if (g_paths) {
        bool first;
        {
            std::lock_guard<std::mutex> lk(g_said_mu);
            first = g_said.insert(key + "|path").second;
        }
        if (first) fprintf(stderr, "[modfiles] path: %s\n", guest_path(asked, false).c_str());
    }
    if (!g_mirrored) return;
    auto it = g_files.find(key);
    if (it == g_files.end() || &it->second == t_own) return;   // t_own: that load reads the game's own file
    if (!g_stream && !g_snd_keys.count(key)) return;            // [sndorig] streamed files off: only the original sounds
    const uint32_t buf = (uint32_t)r4, cap = (uint32_t)r5;
    const std::string to = "/APP_DATA_RAW/gt5mods/" + key;
    if (buf < kLo || buf >= kHi || cap > 0x1000 || to.size() + 1 > cap) return;
    memcpy(vm_base + buf, to.c_str(), to.size() + 1);
    ctx->gpr[3] = r4;
    if (g_log)
        say_once(key, "[modfiles] sent %s to the mod's file (%llu bytes, from the mod %s)\n", key.c_str(),
                 (unsigned long long)it->second.size, it->second.mod.c_str());
}

// After the game's stat: a mod's file is there, with its own size and not packed.
extern "C" void gt5_hook_modfile_stat(ppu_context* ctx, uint64_t r3, uint64_t r4, uint64_t, uint64_t)
{
    (void)ctx;
    std::string key;
    const File* f = find(r4, &key);
    const uint32_t result = (uint32_t)r3;
    if (g_list && result >= kLo && result < kHi && (f || (rd32(result) == 0 && (rd32(result + 0x10) | rd32(result + 0x14)))))
        list_note(f ? key : guest_path(r4), r4, (uint8_t)(kSize | (f ? kMod : 0)));   // a size the game got
    if (!f || result < kLo || result >= kHi) return;
    wr32(result, 0);
    wr32(result + 4, 0);
    wr32(result + 8, 0);
    wr64(result + 0x10, f->size);
    wr64(result + 0x18, f->size);
}

// A file of the volume for a part of ours (gt5_showcar.cpp), through the game's own load function on the thread of the game's that
// ctx is: a mod's file where one replaces it, else the game's, unpacked. The memory it was loaded into is the game's again after got().
extern "C" int gt5_modfiles_fetch(ppu_context* ctx, const char* path, void (*got)(void*, const unsigned char*, size_t), void* to)
{
    const Release* const rel = g_rel;
    const std::string key = normalise(path, strlen(path) + 1, false), full = "/" + key;
    if (!rel || key.empty() || full.size() > 0x2F0) return 0;
    static void (*const alloc_fn)(ppu_context*) = lifted(rel->alloc.addr);
    static void (*const free_fn)(ppu_context*) = lifted(rel->free_.addr);
    static void (*const load_fn)(ppu_context*) = lifted(rel->load.addr);
    static void (*const stat_fn)(ppu_context*) = lifted(rel->stat.addr);
    if (!alloc_fn || !free_fn || !load_fn || !stat_fn) return 0;
    // as fetch_all: +0 the result, +0x40 {buffer, size}, +0x50 the callbacks (none), +0x80 the path
    const uint32_t mem = (uint32_t)call(ctx, alloc_fn, rel->alloc.addr, rel->toc, 0x400, 1);
    if (mem < kLo || mem >= kHi) return 0;
    int ok = 0;
    vm_pages_ready(vm_base, mem, 0x400);
    memset(vm_base + mem, 0, 0x400);
    memcpy(vm_base + mem + 0x80, full.c_str(), full.size() + 1);
    call(ctx, stat_fn, rel->stat.addr, rel->toc, mem, mem + 0x80);
    const uint64_t size = (uint64_t)rd32(mem + 0x10) << 32 | rd32(mem + 0x14);
    if (rd32(mem) == 0 && size && size <= kMaxFile) {
        memset(vm_base + mem, 0, 0x80);
        call(ctx, load_fn, rel->load.addr, rel->toc, mem, mem + 0x80, 0, mem + 0x40, mem + 0x50, 1);
        const uint32_t buf = rd32(mem + 0x20);
        const uint64_t n = (uint64_t)rd32(mem + 0x10) << 32 | rd32(mem + 0x14);
        if (rd32(mem) == 0 && buf >= kLo && buf < kHi) {
            if (n && n <= kMaxFile && buf + n <= kHi) { got(to, vm_base + buf, (size_t)n); ok = 1; }
            call(ctx, free_fn, rel->free_.addr, rel->toc, buf, 0);
        }
    }
    call(ctx, free_fn, rel->free_.addr, rel->toc, mem, 0);
    return ok;
}
