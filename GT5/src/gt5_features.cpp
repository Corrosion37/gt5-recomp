// gt5_features.cpp - which of GT5 Recomp's features work with the game version that is loaded (overhaul 13,
// "releases"). Nothing here changes what a feature does: it asks each feature's own code what it found.
//
// Every feature finds what it needs in the game's executable at start (gt5_*.cpp, their ps3_on_loaded functions)
// or needs a build-time hook (src/native/ppu_natives.txt, pinned per release). Several are made for some releases
// only, and until now the player saw that only as a line deep in play.err or a row missing from F1. Once every
// ps3_on_loaded function has run, this file asks each one (its gt5_*_found() function, the menu's own checks, or
// gt5_ppu_hook_in_build) and
//   - prints one block to the log, a line per feature: "[features] <name>: works" / "not on this version of the game"
//     (+ why), and for a feature the player turned on that is not on this version, says so in plain words;
//   - writes logs\features.txt (beside settings.bat, as the launcher's P.Logs), tab-separated, for the launcher's
//     "What this game version has" box (Help > Game version and DLC):
//         game     <title id>  <release>
//         written  <local date and time>
//         feature  <id>  works|missing  on|off  player|fix|always  <switches, comma-separated>  <English name>  <why>
// A feature's own code can also say its state later (gt5_feature): after the block a change prints one line and
// writes the file again.
//
// When: this file's ps3_on_loaded function registers a second one while the runtime runs the list
// (boot_main.cpp walks it with `i < s_on_loaded_n`, read again after each call), so the second runs after every
// other file's, whatever the order of the static initializers. If a runtime ever ran only the functions it had at
// the start, the block would simply not appear (the [features] line is the proof it ran).
//
// The inventory behind the rows: wip_v0102\overhaul\releases\INVENTORY.md (tools\inventory.py).
#include "gt5_features.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include <chrono>
#include <initializer_list>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "gt5_find.h"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <sys/stat.h>
#include <unistd.h>
#endif

extern "C" void ps3_on_loaded(void (*fn)(void));
extern "C" const char* gt5_settings_path(void);
extern "C" size_t gt5_setting_str(const char* key, char* buf, size_t cap);
extern "C" const char* cellGame_get_title_id(void);
extern "C" int ps3_display_wide(void);
extern "C" int gt5_ppu_hook_in_build(const char* name, unsigned* addr, int* how);   // gt5_carstats.cpp
extern "C" void gt5_ppu_hook_list(char* out, size_t cap);                                      // gt5_carstats.cpp

// The features' own checks (the F1 menu asks the same ones before it shows a row).
extern "C" int gt5_widescreen_found(void);
extern "C" int gt5_cockpit_steady_found(void);
extern "C" int gt5_outside_fov_found(void);
extern "C" int gt5_chasecam_found(void);
extern "C" int gt5_stdcockpit_found(void);
extern "C" int gt5_headlamps_found(void);
extern "C" int gt5_chaseswing_found(void);
extern "C" int gt5_hardmode_found(void);
extern "C" int gt5_hardcore_found(void);
extern "C" int gt5_orbit_found(void);
extern "C" int gt5_freecam_found(void);
extern "C" int gt5_autopilot_found(void);
extern "C" int gt5_telemetry_found(void);
extern "C" int gt5_telemetry_race_found(void);
extern "C" int gt5_hud_found(void);
extern "C" int gt5_units_found(void);
extern "C" int gt5_radar_found(void);
extern "C" int gt5_engineer_found(void);
extern "C" int gt5_bumps_found(void);
extern "C" int gt5_rain_found(void);
extern "C" int gt5_room_found(void);
extern "C" int gt5_splitbots_found(void);
extern "C" int gt5_passcard_found(void);
extern "C" int gt5_mirror_found(void);
extern "C" int gt5_interior_found(void);
#if defined(_WIN32) || defined(GT5_HAVE_GOVERNOR)   // on Linux with the Detail settings only (GT5_LINUX_DETAIL)
extern "C" int gt5_car_detail_found(void);
extern "C" int gt5_car_passes_found(void);
extern "C" int gt5_car_shadow_rough_found(void);
extern "C" int gt5_world_detail_found(void);
extern "C" int gt5_world_shadow_found(void);
extern "C" int gt5_skip_found(void);
extern "C" int gt5_carshadow_found(void);
extern "C" int gt5_envshadow_found(void);
extern "C" int gt5_governor_found(void);
extern "C" int gt5_heavy_found(void);   // gt5_governor.cpp [heavy]
extern "C" int gt5_bspeclight_found(void);   // [bspec-light]
#endif
extern "C" int gt5_idlerate_menu_found(void);   // [idle] gt5_idlerate.cpp

namespace {

// Whether the build-time hooks named are all in this build.
bool hooks(std::initializer_list<const char*> names)
{
    for (const char* n : names)
        if (!gt5_ppu_hook_in_build(n, nullptr, nullptr)) return false;
    return true;
}

const char kNotFound[] = "not found in this version's code";
const char kNoHook[] = "the game's function it works on has no build-time hook for this version";
const char kNothingToFind[] = "nothing in the game's code to look for";

int pull_found(int found, const char** why) { *why = found ? "" : kNotFound; return found ? 1 : 0; }
int pull_hook(bool built, const char** why) { *why = built ? "" : kNoHook; return built ? 1 : 0; }

struct Feat {
    const char* id;
    const char* name;      // English; the launcher has its own translated names by id
    const char* kind;      // player: a switch of the player's; fix: on unless its switch is 0; always: nothing to set
    const char* keys;      // the switches, comma-separated ("" = none)
    int (*pull)(const char** why);   // nullptr: only its own code says (gt5_feature)
};

const Feat kFeat[] = {
    {"ultrawide", "Ultrawide (wider than 16:9)", "player", "PS3_ASPECT",
     [](const char** w) { return pull_found(gt5_widescreen_found(), w); }},
    {"cockpit_view", "Cockpit view: field of view, seat, height, level, head", "player",
     "PS3_COCKPIT_FOV,PS3_COCKPIT_SEAT,PS3_COCKPIT_HEIGHT,PS3_COCKPIT_LEVEL,PS3_COCKPIT_STEADY,PS3_COCKPIT_HEAD",
     [](const char** w) { return pull_found(gt5_cockpit_steady_found(), w); }},
    {"outside_fov", "Outside views' field of view", "player", "PS3_OUTSIDE_FOV",
     [](const char** w) { return pull_found(gt5_outside_fov_found(), w); }},
    {"chase_view", "Chase view distance and height", "player", "PS3_CHASE_DIST,PS3_CHASE_HEIGHT",
     [](const char** w) { return pull_hook(gt5_chasecam_found() != 0, w); }},
    {"chase_move", "Chase view movement", "player", "PS3_CHASE_MOVE,PS3_CHASE_LAG,PS3_CHASE_ANGLE",
     [](const char** w) { return pull_hook(gt5_chaseswing_found() != 0, w); }},
    {"hard_mode", "Hard mode", "player", "GT5_HARD_MODE",
     [](const char** w) { return pull_hook(gt5_hardmode_found() != 0, w); }},
    {"hardcore", "Hardcore career", "player", "GT5_HARDCORE",
     [](const char** w) { return pull_hook(gt5_hardcore_found() != 0, w); }},
    {"std_cockpit", "Standard cars with a cockpit", "player", "GT5_STD_COCKPIT",
     [](const char** w) { return pull_hook(gt5_stdcockpit_found() != 0, w); }},
    {"headlights", "Headlights on any track", "player", "PS3_HEADLIGHTS",
     [](const char** w) { return pull_hook(gt5_headlamps_found() != 0, w); }},
    {"orbit_camera", "Orbit camera", "player", "GT5_ORBIT_CAM",
     [](const char** w) { return pull_found(gt5_orbit_found(), w); }},
    {"free_camera", "Free camera", "always", "",
     [](const char** w) { return pull_found(gt5_freecam_found(), w); }},
    {"autopilot", "Autopilot", "always", "",
     [](const char** w) { return pull_found(gt5_autopilot_found(), w); }},
    {"speedometer", "Speedometer in a race", "player", "GT5_HUD_METER",
     [](const char** w) { return pull_found(gt5_hud_found() & 1, w); }},
    {"hud_wide", "Race display on a wide screen", "player", "GT5_HUD_WIDE",
     [](const char** w) { return pull_found((gt5_hud_found() & 2) ? 1 : 0, w); }},
    {"units", "Units for speed, power and torque", "player", "GT5_UNIT_SPEED,GT5_UNIT_POWER,GT5_UNIT_TORQUE",
     [](const char** w) { return pull_found(gt5_units_found(), w); }},
    {"car_hud", "Car display: pedals and time difference", "player", "GT5_HUD_INPUTS,GT5_HUD_DELTA",
     [](const char** w) { return pull_found(gt5_telemetry_found(), w); }},
    {"radar", "Radar", "player", "GT5_HUD_RADAR",
     [](const char** w) { return pull_found(gt5_radar_found(), w); }},
    {"hud_layout", "Race display: GT5's own pieces moved, sized, faded or hidden", "player", "GT5_HUD_THEME,GT5_HUD_LAYOUT",
     [](const char** w) { return pull_found((gt5_hud_found() & 4) ? 1 : 0, w); }},
    {"lap_hud", "Sector times and fuel per lap", "player", "GT5_HUD_SECTORS,GT5_HUD_FUEL",
     [](const char** w) { return pull_found(gt5_telemetry_found(), w); }},
    {"spotter", "Spotter: car left, car right", "player", "GT5_SPOTTER",
     [](const char** w) { return pull_found(gt5_radar_found(), w); }},
    {"engineer", "Race engineer", "player", "GT5_ENGINEER",
     [](const char** w) { return pull_found(gt5_engineer_found(), w); }},
    {"bumps", "Stronger bumps", "player", "GT5_BUMPS",
     [](const char** w) { return pull_found(gt5_bumps_found(), w); }},
    {"rain", "Rain on any track", "player", "GT5_RAIN",
     [](const char** w) { return pull_found(gt5_rain_found(), w); }},
    {"player_card", "Players' cards in rooms", "player", "GT5_ROOM_CARD",
     [](const char** w) { return pull_found(gt5_room_found(), w); }},
    {"party", "Party games in rooms", "player", "GT5_PARTY",
     [](const char** w) { return pull_found(gt5_radar_found(), w); }},
    {"split_bots", "Opponents in split screen", "player", "GT5_SPLIT_BOTS",
     [](const char** w) { return pull_hook(gt5_splitbots_found() != 0, w); }},
    {"chat", "Twitch chat votes on the race", "player", "GT5_CHAT",
     [](const char** w) { return pull_found(gt5_telemetry_race_found(), w); }},
    {"overtake_card", "Overtaken cars named", "player", "GT5_HUD_OVERTAKE",
     [](const char** w) { return pull_found(gt5_passcard_found(), w); }},
#ifdef _WIN32
    {"highlights", "Highlights: clips of a race's best moments", "player", "GT5_HIGHLIGHTS",
     [](const char** w) { return pull_found(gt5_telemetry_race_found(), w); }},
#endif
    {"telemetry", "Car data for other programs", "player", "GT5_TELEMETRY",
     [](const char** w) { return pull_found(gt5_telemetry_found(), w); }},
    {"lap_lines", "Lap comparison", "player", "GT5_LAP_LINES",
     [](const char** w) { return pull_found(gt5_telemetry_race_found(), w); }},
    {"dashboard", "Phone dashboard", "player", "GT5_DASHBOARD",
     [](const char** w) { return pull_found(gt5_telemetry_found(), w); }},
#if defined(_WIN32) || defined(GT5_HAVE_GOVERNOR)
    {"car_detail", "Car detail", "player", "PS3_CAR_DETAIL",
     [](const char** w) { return pull_found(gt5_car_detail_found(), w); }},
    {"world_detail", "World detail", "player", "PS3_WORLD_DETAIL",
     [](const char** w) { return pull_found(gt5_world_detail_found(), w); }},
    {"shadows", "Shadow distance and layers", "player", "PS3_SHADOW_DIST,PS3_SHADOW_CASCADES,PS3_LIGHT_SHADOWS",
     [](const char** w) { return pull_found(gt5_world_shadow_found() & 1, w); }},
    {"draw_distance", "Shorter draw distance", "player", "PS3_DRAW_DIST",
     [](const char** w) { return pull_found((gt5_world_shadow_found() & 4) ? 1 : 0, w); }},
    {"shadow_rate", "Sun shadows redrawn less often", "player", "PS3_SHADOW_RATE",
     [](const char** w) { return pull_found(gt5_envshadow_found() & 1, w); }},
    {"shadow_far_rate", "Far shadows redrawn less often", "player", "PS3_SHADOW_FAR_RATE",
     [](const char** w) { return pull_found((gt5_envshadow_found() & 8) ? 1 : 0, w); }},
    {"track_shadows", "Scenery shadows on the track", "player", "PS3_TRACK_SHADOWS",
     [](const char** w) { return pull_found((gt5_envshadow_found() & 16) ? 1 : 0, w); }},
    {"reflection_rate", "Reflections redrawn less often", "player", "PS3_ENVMAP_RATE",
     [](const char** w) { return pull_hook((gt5_envshadow_found() & 4) != 0, w); }},
    {"no_crowd", "No spectators", "player", "PS3_NO_CROWD",
     [](const char** w) { return pull_found(gt5_skip_found() & 1, w); }},
    {"no_window_fx", "No car window effect", "player", "PS3_NO_WINDOW_FX",
     [](const char** w) { return pull_found((gt5_skip_found() & 2) ? 1 : 0, w); }},
    {"car_no_shadow", "Cars cast no shadows", "player", "PS3_CAR_NO_SHADOW",
     [](const char** w) { return pull_found(gt5_car_passes_found() & 1, w); }},
    {"car_no_reflect", "Cars without reflections", "player", "PS3_CAR_NO_REFLECT",
     [](const char** w) { return pull_found((gt5_car_passes_found() & 2) ? 1 : 0, w); }},
    {"car_shadow_near", "Shadows of the nearest cars only", "player", "PS3_CAR_SHADOW_NEAR,PS3_CAR_SHADOW_DIST",
     [](const char** w) { return pull_found(gt5_carshadow_found(), w); }},
    {"car_shadow_rough", "Simplest car models in shadows", "player", "PS3_CAR_SHADOW_ROUGH",
     [](const char** w) { return pull_found(gt5_car_shadow_rough_found(), w); }},
    {"auto_detail", "Automatic detail", "player", "GT5_AUTO_DETAIL",
     [](const char** w) { return pull_found(gt5_governor_found(), w); }},
    {"heavy_tracks", "Lighter detail on heavy tracks", "player", "GT5_HEAVY_TRACKS,GT5_HEAVY_TRACK_LIST",
     [](const char** w) { return pull_found(gt5_heavy_found(), w); }},
    {"bspec_light", "Watching B-Spec", "player", "GT5_BSPEC_LIGHT",
     [](const char** w) { return pull_found(gt5_bspeclight_found(), w); }},
#endif
    // [idle] gt5_idlerate.cpp: menus need the 30 fps switch; the background only watch mode (any build)
    {"menu_fps", "Menus and the pause screen at 30 fps", "player", "GT5_MENU_FPS",
     [](const char** w) { *w = gt5_idlerate_menu_found() ? "" : "this build has no 30 fps switch"; return gt5_idlerate_menu_found(); }},
    {"background", "Lighter in the background", "player", "GT5_BACKGROUND",
     [](const char** w) { *w = kNothingToFind; return 1; }},
    // [cool] Run cooler: the runtime's own waits, nothing in the game's code to look for
    {"run_cooler", "Run cooler", "player", "GT5_COOL",
     [](const char** w) { *w = kNothingToFind; return 1; }},
    {"no_mirror", "No rear-view mirror", "player", "PS3_NO_MIRROR",
     [](const char** w) { return pull_found(gt5_mirror_found(), w); }},
    {"no_interior", "No car interiors", "player", "PS3_NO_INTERIOR",
     [](const char** w) { return pull_hook(gt5_interior_found() && hooks({"race_enter"}), w); }},
    {"race_size", "Fewer cars in a race", "player", "PS3_RACE_CARS",
     [](const char** w) { return pull_hook(hooks({"race_course_max", "modfile_load"}), w); }},
    {"race_laps", "Laps in A-Spec and B-Spec", "player", "GT5_RACE_LAPS",
     [](const char** w) { return pull_hook(hooks({"modfile_load"}), w); }},
    {"endurance", "Shorter endurance races", "player", "GT5_ENDURANCE",
     [](const char** w) { return pull_hook(hooks({"modfile_load"}), w); }},
    {"mod_files", "Mods: game files and event changes", "always", "",
     [](const char** w) { return pull_hook(hooks({"modfile_load", "modfile_stat"}), w); }},
    {"mod_car_stats", "Mods: car stats", "always", "",
     [](const char** w) { return pull_hook(hooks({"specdb_row_id", "specdb_row_index"}), w); }},
    {"music", "Your music per situation", "player",
     "GT5_MUSIC_MENU_DIR,GT5_MUSIC_RACE_DIR,GT5_MUSIC_SLIDESHOW_DIR,GT5_MUSIC_PRERACE_DIR,GT5_MUSIC_POSTRACE_DIR",
     [](const char** w) { return pull_hook(hooks({"music_play"}), w); }},
    {"finish_music", "Your music at the race finish", "player", "GT5_MUSIC_FINISH_DIR",
     [](const char** w) { return pull_hook(hooks({"music_play", "music_fadeout", "music_fadein"}), w); }},
    {"fix_script_arrays", "Fix: the game's script arrays", "fix", "GT5_ARRAY_GUARD",
     [](const char** w) { return pull_hook(hooks({"array_resize"}), w); }},
    {"fix_script_errors", "Fix: script errors (Time Trial)", "fix", "GT5_EH_CATCH",
     [](const char** w) { return pull_hook(hooks({"ehcatch_arm", "ehcatch_throw"}), w); }},
    {"fix_one_make", "Fix: one-make races", "fix", "GT5_ONEMAKE_FIX",
     [](const char** w) { return pull_hook(hooks({"onemake_type"}), w); }},
    // Nothing in the game's code to look for: listed so the player's list is whole. Button symbols are matched by
    // their pictures while the game draws them ([glyphs] lines); LAN play is the runtime's network. Ghost codes are
    // the launcher's own (save files) and are not in this list.
    {"button_symbols", "Button symbols", "player", "GT5_BUTTON_SYMBOLS",
     [](const char** w) { *w = kNothingToFind; return 1; }},
    {"lan", "LAN play", "player", "GT5_LAN",
     [](const char** w) { *w = kNothingToFind; return 1; }},
};

struct Row {
    std::string id, name, kind, keys, why;
    int state = -1;
    int (*pull)(const char**) = nullptr;
};

std::mutex g_mu;
std::vector<Row> g_rows;
bool g_written;

void ensure_rows()   // under g_mu
{
    if (!g_rows.empty()) return;
    for (const Feat& f : kFeat) {
        Row r;
        r.id = f.id;
        r.name = f.name;
        r.kind = f.kind;
        r.keys = f.keys;
        r.pull = f.pull;
        g_rows.push_back(r);
    }
}

Row* row_of(const char* id)   // under g_mu
{
    for (Row& r : g_rows)
        if (r.id == id) return &r;
    return nullptr;
}

// The first of the row's switches that is set to something other than "" / "0" / "off"; "" when none. A fix is
// on unless its switch is "0".
std::string set_key(const Row& r, bool* on)
{
    *on = false;
    if (r.id == "ultrawide") {                 // PS3_ASPECT or PS3_WINDOW_SIZE: the runtime has decided the shape
        *on = ps3_display_wide() != 0;
        return *on ? "PS3_ASPECT" : "";
    }
    if (r.kind == "always") return "";
    size_t at = 0;
    while (at < r.keys.size()) {
        size_t end = r.keys.find(',', at);
        if (end == std::string::npos) end = r.keys.size();
        const std::string key = r.keys.substr(at, end - at);
        at = end + 1;
        char v[64] = "";
        gt5_setting_str(key.c_str(), v, sizeof v);
        const bool zero = strcmp(v, "0") == 0;
        if (r.kind == "fix") {
            *on = !zero;
            return key;
        }
        if (v[0] && !zero && strcmp(v, "off") != 0) {
            *on = true;
            return key;
        }
    }
    return "";
}

// GT5\logs, beside settings.bat (the launcher's P.Logs); else ..\logs from the executable.
std::string logs_dir()
{
    std::string p = gt5_settings_path() ? gt5_settings_path() : "";
    const size_t cut = p.find_last_of("\\/");
    if (!p.empty() && cut != std::string::npos) return p.substr(0, cut + 1) + "logs";
#ifdef _WIN32
    wchar_t w[MAX_PATH + 16];
    const DWORD n = GetModuleFileNameW(nullptr, w, MAX_PATH);
    if (!n || n >= MAX_PATH) return "";
    char u[4 * MAX_PATH + 16];
    if (!WideCharToMultiByte(CP_UTF8, 0, w, -1, u, (int)sizeof u, nullptr, nullptr)) return "";
    std::string e = u;
    const size_t c = e.find_last_of('\\');
    return c == std::string::npos ? "" : e.substr(0, c) + "\\..\\logs";
#else
    char e[1024];
    const ssize_t m = readlink("/proc/self/exe", e, sizeof e - 1);
    if (m <= 0) return "";
    e[m] = 0;
    char* c = strrchr(e, '/');
    if (!c) return "";
    *c = 0;
    return std::string(e) + "/../logs";
#endif
}

#ifdef _WIN32
std::wstring wide(const std::string& u)
{
    const int n = MultiByteToWideChar(CP_UTF8, 0, u.c_str(), -1, nullptr, 0);
    std::wstring w(n > 0 ? (size_t)n : 1, L'\0');
    if (n > 0) MultiByteToWideChar(CP_UTF8, 0, u.c_str(), -1, &w[0], n);
    w.resize(wcslen(w.c_str()));
    return w;
}
#endif

// Whether the runtime has read the game's ID yet: cellGame answers BLES00000 until it has read PARAM.SFO.
bool title_known()
{
    const char* t = cellGame_get_title_id();
    return t && *t && strcmp(t, "BLES00000") != 0;
}

// Written to a new file, then put in place of the old one, so the launcher never reads half a file.
void write_file()   // under g_mu
{
    const std::string dir = logs_dir();
    if (dir.empty()) return;
    std::string text = "# GT5 Recomp: what this game version has. Written by the game at each start (GT5\\src\\gt5_features.cpp);"
                       " the launcher shows it under Help > Game version and DLC. Tab-separated.\n";
    const char* tid = cellGame_get_title_id();
    text += std::string("game\t") + (title_known() ? tid : "?") + "\t" + gt5_find_release_name() + "\n";
    char when[32] = "?";
    const time_t now = time(nullptr);
    struct tm lt;
#ifdef _WIN32
    if (localtime_s(&lt, &now) == 0) strftime(when, sizeof when, "%Y-%m-%d %H:%M", &lt);
#else
    if (localtime_r(&now, &lt)) strftime(when, sizeof when, "%Y-%m-%d %H:%M", &lt);
#endif
    text += std::string("written\t") + when + "\n";
    for (const Row& r : g_rows) {
        if (r.state < 0) continue;
        bool on;
        set_key(r, &on);
        text += "feature\t" + r.id + "\t" + (r.state ? "works" : "missing") + "\t" + (on ? "on" : "off") + "\t" + r.kind +
                "\t" + r.keys + "\t" + r.name + "\t" + r.why + "\n";
    }
    const std::string path = dir + (dir.find('\\') != std::string::npos ? "\\" : "/") + "features.txt";
    const std::string tmp = path + ".new";
#ifdef _WIN32
    CreateDirectoryW(wide(dir).c_str(), nullptr);
    FILE* f = _wfopen(wide(tmp).c_str(), L"wb");
#else
    mkdir(dir.c_str(), 0755);
    FILE* f = fopen(tmp.c_str(), "wb");
#endif
    if (!f) return;
    const bool ok = fwrite(text.data(), 1, text.size(), f) == text.size();
    if (fclose(f) != 0 || !ok) return;
#ifdef _WIN32
    MoveFileExW(wide(tmp).c_str(), wide(path).c_str(), MOVEFILE_REPLACE_EXISTING);
#else
    rename(tmp.c_str(), path.c_str());
#endif
}

void say(const Row& r)   // under g_mu
{
    bool on;
    const std::string key = set_key(r, &on);
    if (r.state) {
        fprintf(stderr, "[features] %s: works\n", r.name.c_str());
    } else if (on && r.kind == "player") {
        fprintf(stderr, "[features] %s: not on this version of the game (%s). It is turned on (%s) but does nothing"
                        " here.\n", r.name.c_str(), r.why.c_str(), key.c_str());
    } else {
        fprintf(stderr, "[features] %s: not on this version of the game (%s)\n", r.name.c_str(), r.why.c_str());
    }
}

void features_late()
{
    std::lock_guard<std::mutex> lk(g_mu);
    ensure_rows();
    for (Row& r : g_rows) {
        if (!r.pull || r.state >= 0) continue;   // a feature that already said its state keeps it
        const char* why = "";
        r.state = r.pull(&why) ? 1 : 0;
        r.why = why ? why : "";
    }
    fprintf(stderr, "[features] the game's code is %s's; this list is also in logs\\features.txt\n", gt5_find_release_name());
    for (const Row& r : g_rows)
        if (r.state >= 0) say(r);
    // The build-time hooks of this copy (src/native/ppu_natives.txt), so a report says which ones a game version lacks.
    char list[2048];
    gt5_ppu_hook_list(list, sizeof list);
    fprintf(stderr, "[features] build-time hooks in this copy: %s\n", list[0] ? list : "none");
    g_written = true;
    write_file();
    // The runtime reads the game's ID from PARAM.SFO only after these start-up functions (until then it answers a
    // placeholder, which the file and every report then showed): wait for it and write the file again with it.
    if (!title_known())
        std::thread([] {
            for (int i = 0; i < 600 && !title_known(); i++) std::this_thread::sleep_for(std::chrono::milliseconds(100));
            if (!title_known()) return;
            std::lock_guard<std::mutex> lk2(g_mu);
            fprintf(stderr, "[features] game %s\n", cellGame_get_title_id());
            write_file();
        }).detach();
}

void features_loaded()
{
    // Run again at the end of the list (see the head comment): every other file's start-up has run by then.
    ps3_on_loaded(features_late);
}

const int s_registered = (ps3_on_loaded(features_loaded), 0);

}  // namespace

extern "C" void gt5_feature(const char* id, int state, const char* reason)
{
    if (!id) return;
    std::lock_guard<std::mutex> lk(g_mu);
    ensure_rows();
    Row* r = row_of(id);
    if (!r) {
        Row n;
        n.id = id;
        n.name = id;
        n.kind = "always";
        g_rows.push_back(n);
        r = &g_rows.back();
    }
    const int s = state ? 1 : 0;
    const std::string why = reason ? reason : "";
    if (r->state == s && r->why == why) return;
    r->state = s;
    r->why = why;
    if (g_written) {
        say(*r);
        write_file();
    }
}

extern "C" int gt5_feature_state(const char* id)
{
    if (!id) return -1;
    std::lock_guard<std::mutex> lk(g_mu);
    if (!g_written) return -1;
    const Row* r = row_of(id);
    return r ? r->state : -1;
}
