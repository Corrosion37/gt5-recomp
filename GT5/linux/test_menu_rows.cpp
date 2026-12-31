// test_menu_rows.cpp - the rows of the F1 menu (src/menu/gt5_menu_rows.cpp) without the game and without a picture: which are there,
// what they say, what a press writes. Build: clang++ -std=c++20 -I<runtime>/runtime/settings -I../src/menu test_menu_rows.cpp
// ../src/menu/gt5_menu_rows.cpp, and gt5_settings.c as C. Run it in a folder of its own. Exit 0 = all right.
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <set>

#include "gt5_menu_rows.h"
#include "gt5_settings.h"

using namespace gt5m;

static int s_bad, s_n, s_found = -1;
static void check(const char* what, bool ok, const std::string& got = "")
{
    s_n++;
    if (!ok) s_bad++;
    printf("  %s %s%s%s\n", ok ? "ok   " : "WRONG", what, got.empty() ? "" : ": ", got.c_str());
}

#define FOUND(name) extern "C" int name(void) { return s_found; }
FOUND(gt5_cardirt_found) FOUND(gt5_fineglass_found) FOUND(gt5_headlamps_power_found) FOUND(gt5_autopilot_found) FOUND(gt5_car_detail_found) FOUND(gt5_car_passes_found) FOUND(gt5_chasecam_found) FOUND(gt5_chaseswing_found) FOUND(gt5_hardmode_found) FOUND(gt5_hardcore_found) FOUND(gt5_headlamps_found) FOUND(gt5_stdcockpit_found) FOUND(gt5_cockpit_steady_found)
FOUND(gt5_endurance_found) FOUND(gt5_engineer_found) FOUND(gt5_bumps_found) FOUND(gt5_rain_found) FOUND(gt5_envshadow_found) FOUND(gt5_freecam_found) FOUND(gt5_hud_found) FOUND(gt5_menufill_found) FOUND(gt5_mirror_found) FOUND(gt5_orbit_found)
FOUND(gt5_outside_fov_found) FOUND(gt5_passcard_found) FOUND(gt5_passcard_rows_found) FOUND(gt5_radar_found) FOUND(gt5_showcar_found) FOUND(gt5_skip_found) FOUND(gt5_sunglare_found)
FOUND(gt5_pspcars_found) FOUND(gt5_telemetry_found) FOUND(gt5_telemetry_race_found) FOUND(gt5_units_found) FOUND(gt5_vibration_found) FOUND(gt5_world_detail_found) FOUND(gt5_world_shadow_found) FOUND(ps3_display_wide)

static RowFacts s_f;
namespace gt5m {
void row_session(const char* key, bool on) { (strcmp(key, "GT5_FREECAM") ? s_f.autopilot : s_f.freecam) = on; }
}

static RowView row(const char* id)
{
    RowView v;
    const ListRow* r = row_by_id(id);
    if (!r || !row_view(*r, s_f, &v)) v.row = nullptr;
    return v;
}
static std::string says(const char* id) { const RowView v = row(id); return v.row ? v.value : "(not there)"; }
static std::string stored(const char* key) { char b[256]; gt5_setting_stored(key, b, sizeof b); return b; }
static void press(const char* id, int dir)
{
    const RowView v = row(id);
    if (!v.row) return;
    if (v.row->kind == K_NUMBER) row_step_number(v, dir, 1); else row_pick(v, row_next(v, dir));
}
static void put(const char* key, const char* value) { gt5_setting_set(key, value); }
static bool offers(const char* id, const char* name)
{
    const RowView v = row(id);
    for (const RowPick& p : v.picks) if (p.name == name) return true;
    return false;
}
static std::string list(const char* id) { std::string s; for (const RowPick& p : row(id).picks) s += (s.empty() ? "" : " / ") + p.name; return s; }

int main(int argc, char** argv)
{
    for (const char* kv : {"GT5_LAUNCH_WINDOW=borderless", "PS3_SKIP_INTRO=once", "PAD_BACKGROUND=1"}) {
#ifdef _WIN32                                      // as an install's settings file sets them
        _putenv(kv);
#else
        putenv((char*)kv);
#endif
    }
    remove("rows.bat");
    gt5_settings_init("rows.bat");
    s_f.here = {1, 3840, 2160, 240, true};
    s_f.screens = {s_f.here};
    s_f.card = 3;
    for (const char* key : {"LD_RES_TARGET", "LD_SHADOWS", "LD_REFLECTIONS", "LD_AA"}) gt5_setting_enable(key, 1);

    // every page, as an install comes
    {
        std::vector<RowView> all = rows_now(s_f);
        int n[PLACES] = {};
        std::set<std::string> names;
        for (const RowView& v : all) {
            n[v.row->place]++;
            if (v.changed) check("as it comes nothing is changed", false, v.name + " " + v.value);
            if (v.restart) check("and nothing waits for the next start", false, v.name);
            if (v.row->kind != K_ACTION && v.value.empty()) check("a row has a value", false, v.name);
            if (!names.insert(v.name).second) check("no name twice", false, v.name);
        }
        check("pages of at most nine rows", n[0] > 4 && n[0] <= 9 && n[1] > 2 && n[1] <= 9 && n[2] > 4 && n[2] <= 9, std::to_string(n[0]) + " " + std::to_string(n[1]) + " " + std::to_string(n[2]) + " " + std::to_string(n[3]));
        if (argc > 1) for (const RowView& v : all) printf("%d %-28s %s%s\n", v.row->place, v.name.c_str(), v.value.c_str(), v.row->live ? "" : "   (next start)");
    }
    // Quality
    check("Quality is the card's own step", says("quality") == "Ultra", says("quality"));
    check("the shadows say what it is", says("ld_shadows") == "4096", says("ld_shadows"));
    s_f.card = 1;
    check("another card, another step", says("quality") == "High", says("quality"));
    press("quality", -1);
    check("one down writes the step", says("quality") == "Medium" && stored("LD_SHADOWS") == "standard" && stored("PS3_DETAIL_DIST") == "100", stored("LD_SHADOWS"));
    check("and counts as changed", row("quality").changed && row("ld_shadows").changed);
    press("quality", 1);
    check("back to the card's own: nothing is set", says("quality") == "High" && stored("LD_SHADOWS").empty() && stored("PS3_DETAIL_DIST").empty() && !row("quality").changed);
    put("LD_SHADOWS", "ultra");
    check("one part changed: Custom", says("quality") == "Custom", says("quality"));
    press("quality", 1);
    check("and from there to a step", says("quality") == "Low" && stored("LD_SHADOWS") == "standard", says("quality"));
    press("quality", 1); press("quality", 1);
    s_f.card = 3;

    // Scenery shadows: with Ultra, not with the steps below, and the player's word goes before both
    check("Ultra by itself has them", says("quality") == "Ultra" && says("ps3_track_shadows") == "On" && !row("ps3_track_shadows").changed, says("ps3_track_shadows"));
    s_f.in_use = {{"LD_SHADOWS", "high"}};
    check("not when the races took the shadows down", says("ps3_track_shadows") == "Off");
    s_f.in_use.clear();
    for (int i = 0; i < 3; i++) { press("quality", -1); if (says("ps3_track_shadows") != "Off") check("not below Ultra", false, says("quality")); }
    s_f.card = 1;
    press("quality", 1); press("quality", 1); press("quality", 1);
    check("Ultra chosen on a small card", says("quality") == "Ultra" && says("ps3_track_shadows") == "On", says("quality"));
    press("ps3_track_shadows", 1);
    check("switched off: Custom", stored("PS3_TRACK_SHADOWS") == "0" && says("ps3_track_shadows") == "Off" && row("ps3_track_shadows").changed && says("quality") == "Custom", says("quality"));
    press("ps3_track_shadows", 1);
    check("on again: Ultra again", stored("PS3_TRACK_SHADOWS").empty() && says("ps3_track_shadows") == "On" && says("quality") == "Ultra", says("quality"));
    press("ps3_track_shadows", 1);
    press("quality", 1); press("quality", 1);
    check("a step puts them back", stored("PS3_TRACK_SHADOWS").empty(), stored("PS3_TRACK_SHADOWS"));
    row_reset(row("quality"));
    s_f.card = 3;

    // Resolution
    check("Resolution: the screen's own", says("resolution") == "3840 x 2160" && stored("LD_RES_TARGET").empty() && !row("resolution").changed, says("resolution"));
    press("resolution", -1);
    check("left: fewer lines, by their number", says("resolution") == "2560 x 1440" && stored("LD_RES_TARGET") == "1440", stored("LD_RES_TARGET"));
    put("LD_RES_TARGET", "1080");
    check("1080", says("resolution") == "1920 x 1080" && row("resolution").changed, says("resolution"));
    press("resolution", 1);
    check("right: more", stored("LD_RES_TARGET") == "1440", stored("LD_RES_TARGET"));
    put("LD_RES_TARGET", "2880"); press("resolution", 1);
    check("the most there is: right stays there", stored("LD_RES_TARGET") == "2880", stored("LD_RES_TARGET"));
    put("LD_RES_TARGET", "540"); press("resolution", -1);
    check("the least: left stays there", stored("LD_RES_TARGET") == "540", stored("LD_RES_TARGET"));
    put("LD_RES_TARGET", "1234");
    check("one of the player's own is in the list", says("resolution").find(" x 1234") != std::string::npos, list("resolution"));
    put("LD_RES_TARGET", "2160");
    check("the screen's number is the screen's own", says("resolution") == "3840 x 2160");
    s_f.here = {1, 3440, 1440, 165, true};
    put("LD_RES_TARGET", "auto");
    check("21:9: the widths are the screen's shape", says("resolution") == "3440 x 1440", list("resolution"));
    s_f.here = {1, 1366, 768, 60, true};
    check("768 lines stand between 720 and 900", list("resolution").find("720 / 1366 x 768 / 1600 x 900") != std::string::npos, list("resolution"));
    s_f.here = {1, 3840, 2160, 240, true};

    put("LD_RES_TARGET", "");

    // what nobody chose, after the races took it down
    s_f.own_lines = 1440;
    s_f.in_use = {{"LD_RES_TARGET", "1440"}, {"LD_SHADOWS", "high"}, {"LD_REFLECTIONS", "1"}, {"LD_ANISO", "8"}};
    check("what is in use now is shown", says("resolution") == "2560 x 1440" && says("ld_shadows") == "2048" && says("ld_reflections") == "Low" && says("ld_aniso") == "8x",
          says("resolution") + ", " + says("ld_shadows") + ", " + says("ld_reflections") + ", " + says("ld_aniso"));
    check("nobody chose it all the same", !row("resolution").changed && !row("ld_shadows").changed && !row("quality").changed);
    check("Quality follows the shadows", says("quality") == "High", says("quality"));
    put("LD_RES_TARGET", "2160");
    check("the player's word goes before it", says("resolution") == "3840 x 2160", says("resolution"));
    s_f.in_use.clear();
    put("LD_RES_TARGET", "");

    // the PC draws 540 lines by itself, on a screen of 1080: what the player chooses stays, the screen's own too
    s_f.here = {1, 1920, 1080, 60, true};
    s_f.own_lines = 540;
    s_f.in_use = {{"LD_RES_TARGET", "540"}};
    check("540 by itself", says("resolution") == "960 x 540" && !row("resolution").changed, says("resolution"));
    for (int i = 0; i < 3; i++) { press("resolution", 1); s_f.in_use.clear(); }
    check("three to the right: the screen's own, and it is written", says("resolution") == "1920 x 1080" && stored("LD_RES_TARGET") == "1080" && row("resolution").changed, stored("LD_RES_TARGET"));
    row_reset(row("resolution"));
    s_f.in_use = {{"LD_RES_TARGET", "540"}};
    check("reset: by itself again", says("resolution") == "960 x 540" && stored("LD_RES_TARGET").empty(), stored("LD_RES_TARGET"));
    s_f.in_use.clear();
    s_f.own_lines = 768;
    check("a window of 768 lines: that is what nothing written gives", says("resolution") == "1366 x 768" && offers("resolution", "1920 x 1080"), list("resolution"));
    s_f.own_lines = 1072;
    check("a window a little lower than the screen: the screen's own", says("resolution") == "1920 x 1080" && list("resolution").find("1072") == std::string::npos, list("resolution"));
    s_f.own_lines = 0;
    s_f.here = {1, 3840, 2160, 240, true};
    press("quality", -1);
    check("a row can be taken back", row("quality").changed && (row_reset(row("quality")), !row("quality").changed) && stored("LD_SHADOWS").empty() && stored("PS3_DETAIL_DIST").empty(), says("quality"));
    put("GT5_LAUNCH_WINDOW", "windowed");
    row_reset(row("window"));
    check("... to what an install writes, where it writes something", stored("GT5_LAUNCH_WINDOW") == "borderless" && !row("window").changed, stored("GT5_LAUNCH_WINDOW"));
    put("LD_RES_TARGET", "");

    // [song] the player's own music: its rows come with what they need
    put("GT5_MUSIC", "");
    check("no music of the player's own: no rows of it", !row("gt5_music_nonstop").row && !row("gt5_song_card").row && !row("gt5_music_nonstop_volume").row);
    put("GT5_MUSIC", "1");
    check("nonstop music and the song card are off", says("gt5_music_nonstop") == "Off" && says("gt5_song_card") == "Off" && !row("gt5_music_nonstop_volume").row);
    press("gt5_music_nonstop", 1);
    press("gt5_song_card", 1);
    check("both on: the volume, and the card goes again", says("gt5_music_nonstop_volume") == "70 %" && says("gt5_song_card") == "Fades away", says("gt5_song_card"));
    press("gt5_song_card", 1);
    check("the card stays", says("gt5_song_card") == "Stays on screen", says("gt5_song_card"));
    press("gt5_song_card", -1);
    press("gt5_music_nonstop", -1);
    press("gt5_song_card", -1);
    put("GT5_MUSIC", "");

    // [revs] the car on show in the menus: off, and its two other rows come with it
    check("engines in menus are off", says("gt5_revs") == "Off" && !row("gt5_revs_volume").row && !row("gt5_revs_lights").row);
    press("gt5_revs", 1);
    check("on: the volume and the headlights", stored("GT5_REVS") == "1" && says("gt5_revs_volume") == "70 %" && says("gt5_revs_lights") == "On", says("gt5_revs_volume"));
    press("gt5_revs_lights", 1);
    check("the headlights stay off", stored("GT5_REVS_LIGHTS") == "0" && says("gt5_revs_lights") == "Off", stored("GT5_REVS_LIGHTS"));
    press("gt5_revs_lights", 1);
    press("gt5_revs", -1);
    check("off again", says("gt5_revs") == "Off" && !row("gt5_revs_lights").row);

    // Units
    check("Units: English is miles", says("units") == "mph, hp" && row("units").picks.size() == 4, list("units"));
    s_f.language = "de";
    check("German: kW", says("units") == "km/h, kW" && !row("units").changed, list("units"));
    put("PS3_LANG", "ru");                                    // the game has kW there too: PS has to be written
    check("Russian: kW", says("units") == "km/h, kW" && !row("units").changed, list("units"));
    press("units", 1);
    check("... and PS is written", says("units") == "km/h, PS" && stored("GT5_UNIT_POWER") == "ps" && stored("GT5_UNIT_SPEED") == "kmh", stored("GT5_UNIT_POWER"));
    row_reset(row("units"));
    put("PS3_LANG", "sv");                                    // not one of the game's languages: it runs in English
    check("Swedish: miles", says("units") == "mph, hp" && !row("units").changed, list("units"));
    put("PS3_LANG", "it");
    check("the language chosen goes before the system's", says("units") == "km/h, PS", list("units"));
    press("units", 1);
    check("another one is written", says("units") == "km/h, kW" && stored("GT5_UNIT_POWER") == "kw" && row("units").changed, stored("GT5_UNIT_POWER"));
    row_reset(row("units"));
    s_f.units = "mph, PS";
    check("the game's Options say miles", says("units") == "mph, PS" && row("units").picks.size() == 5, list("units"));
    s_f.units = "mph, hp";
    check("no name twice", says("units") == "mph, hp" && row("units").picks.size() == 4 && !row("units").changed, list("units"));
    put("PS3_LANG", "ru"); s_f.lang = 7; s_f.units = "км/ч, PS";           // as gt5_menu.cpp writes it
    check("nor in Russian", says("units") == "км/ч, PS" && row("units").picks.size() == 4 && !row("units").changed, list("units"));
    put("GT5_UNIT_SPEED", "kmh"); put("GT5_UNIT_POWER", "hp"); put("GT5_UNIT_TORQUE", "ftlb");
    check("kilometres with hp", says("units") == "км/ч, hp" && row("units").changed, list("units"));
    row_reset(row("units"));
    s_f.lang = 0;
    s_f.units.clear(); s_f.language = "en";
    put("PS3_LANG", "");

    // Frame rate
    check("Frame rate: the screen's own", says("rate") == "240 (screen)" && stored("GT5_SPEED").empty(), list("rate"));
    press("rate", -1);
    check("left: the next one below", stored("GT5_SPEED") == "165", stored("GT5_SPEED"));
    put("GT5_SPEED", "display");
    check("older words for the screen's own", says("rate") == "240 (screen)");
    put("GT5_SPEED", "100");
    check("one of the player's own", says("rate") == "100", list("rate"));
    s_f.here.hz = 60;
    check("on a screen of 60 it is the screen's own", says("rate") == "60 (screen)", list("rate"));
    check("nothing above the screen's but No limit", list("rate") == "30 / 60 (screen) / No limit", list("rate"));
    put("GT5_SPEED", "");
    s_f.here.hz = 240;

    // every row of sizes: right is more
    s_f.here.w = 5120;
    for (const RowView& v : rows_now(s_f)) {
        double was = -1e9;
        const bool sizes = v.row->source == S_RESOLUTIONS || v.row->source == S_RATES || (v.row->unit && v.row->unit[0]);
        for (const RowPick& p : v.picks) {
            char* end;
            const char* const x = strstr(p.name.c_str(), " x ");
            const double n = strtod(x ? x + 3 : p.name.c_str(), &end) * (strstr(p.name.c_str(), " h") ? 60.0 : 1.0);
            if (!sizes || end == p.name.c_str()) continue;
            if (n < was) check("right is more", false, v.name + ": " + p.name);
            was = n;
        }
    }
    s_f.here.w = 3840;

    // what this PC can't do isn't there
    check("one screen: no Monitor", !row("monitor").row);
    s_f.screens = {{1, 3840, 2160, 240, true}, {2, 1920, 1080, 60, false}};
    check("two: there it is", list("monitor") == "1: 3840 x 2160, 240 Hz / 2: 1920 x 1080, 60 Hz", list("monitor"));
    press("monitor", 1);
    check("the second", stored("PS3_MONITOR") == "2" && says("monitor") == "2: 1920 x 1080, 60 Hz");
    s_f.lang = 7; check("in Russian", says("monitor") == "2: 1920 x 1080, 60 Гц", says("monitor")); s_f.lang = 0;
    put("PS3_MONITOR", "3");
    check("one that isn't there now: the main one", says("monitor") == "1: 3840 x 2160, 240 Hz", says("monitor"));
    put("PS3_MONITOR", "");
    check("no DLSS, no FSR, no XeSS: no Upscaling", !row("upscaling").row, list("upscaling"));
    check("anti-aliasing is there", row("antialiasing").row != nullptr, list("antialiasing"));
    for (const char* v : {"xess_aa", "xess_q", "xess_b", "xess_p"}) gt5_setting_choice_enable("LD_AA", v, 1);
    check("Intel XeSS alone", list("upscaling") == "Off / XeSS Quality / XeSS Balanced / XeSS Performance", list("upscaling"));
    put("LD_AA", "xess_aa");
    check("a value of settings.bat's is shown while it is the one", says("upscaling") == "XeSS Native" && !row("antialiasing").row, says("upscaling"));
    put("LD_AA", "");
    for (const char* v : {"dlaa", "dlss_q", "dlss_b", "dlss_p", "dlss_u"}) gt5_setting_choice_enable("LD_AA", v, 1);
    check("DLSS on this card", offers("upscaling", "DLSS Quality") && says("upscaling") == "Off", list("upscaling"));
    check("and with it no XeSS", !offers("upscaling", "XeSS Quality"), list("upscaling"));
    press("upscaling", 1); press("upscaling", 1);
    check("chosen: the anti-aliasing row goes", stored("LD_AA") == "dlss_q" && !row("antialiasing").row, stored("LD_AA"));
    check("it counts from the next start", row("upscaling").restart && !row("quality").restart);
    put("LD_AA", "");
    check("and back: it doesn't wait any more", !row("upscaling").restart);
    // Upscaling and back to Off: the anti-aliasing of before
    for (const char* aa : {"off", "", "fxaa"}) {
        put("LD_AA", aa);
        press("upscaling", 1); press("upscaling", 1); press("upscaling", 1);
        check("an upscaler", stored("LD_AA") == "dlss_b" && says("upscaling") == "DLSS Balanced", stored("LD_AA"));
        press("upscaling", -1); press("upscaling", -1); press("upscaling", -1);
        check("Off again: the anti-aliasing the player had", stored("LD_AA") == aa && stored("LD_AA_PLAIN").empty() && says("upscaling") == "Off", stored("LD_AA"));
        press("upscaling", 1); row_reset(row("upscaling"));
        check("and with Reset", stored("LD_AA") == aa && stored("LD_AA_PLAIN").empty(), stored("LD_AA"));
    }
    put("LD_AA", "dlss_q");
    press("upscaling", -1); press("upscaling", -1);
    check("nothing known of before: SMAA, as it comes", stored("LD_AA").empty(), stored("LD_AA"));
    check("no wheel: no wheel rows", !row("wheel").row && !row("wheelforce").row && !row("ps3_wheel_range").row);
    check("the pad's name, nothing to choose", says("controller") == "Keyboard" && row("controller").picks.size() == 1, says("controller"));
    s_f.pad = "DualSense"; s_f.wheel = "G29";
    check("a wheel: it is what drives", says("controller") == "G29" && row("wheel").row && row("wheelforce").row, list("controller"));
    press("controller", 1);
    check("the pad in its place", says("controller") == "DualSense" && stored("PS3_WHEEL") == "off" && !row("wheel").row, says("controller"));
    const std::string wheel_name = s_f.wheel;
    put("PS3_WHEEL", "046d:c24f");
    check("a wheel named by its number", says("controller") == wheel_name && row("wheel").row, says("controller"));
    put("PS3_WHEEL", ""); s_f.wheel = "";
    check("no HDR without a word from the renderer", !row("ld_hdr").row);
    gt5_setting_enable("LD_HDR", 1); gt5_setting_enable("LD_HDR_PAPER", 1); gt5_setting_choice_enable("LD_HDR", "1", 1);
    check("a screen that has it", row("ld_hdr").row && says("ld_hdr") == "Off", says("ld_hdr"));
    press("ld_hdr", 1);
    check("on: its brightness comes too", says("ld_hdr") == "On" && row("ld_hdr_paper").row != nullptr);
    gt5_setting_choice_enable("LD_HDR", "1", 0);
    check("not on this screen: gone, though it was chosen", !row("ld_hdr").row);
    put("LD_HDR", "");
    check("frame generation: up to 4x", list("framegen") == "Off / 2x / 3x / 4x", list("framegen"));
    put("LD_FRAMEGEN", "1");
    put("LD_FRAMEGEN_MULT", "4");
    check("4x", says("framegen") == "4x", says("framegen"));
    s_f.made = 2;
    check("a card that makes two between: 3x is the most, and what 4x is", list("framegen") == "Off / 2x / 3x" && says("framegen") == "3x", list("framegen") + ": " + says("framegen"));
    s_f.made = 1;
    check("one between: 2x", list("framegen") == "Off / 2x" && says("framegen") == "2x", list("framegen") + ": " + says("framegen"));
    press("framegen", 1);
    check("from there to Off", says("framegen") == "Off", says("framegen"));
    s_f.made = 3;
    put("LD_FRAMEGEN", "");
    put("LD_FRAMEGEN_MULT", "");
    s_f.vulkan = true;
    gt5_setting_hide("LD_FRAMEGEN", 1);
    check("the renderer has no frame generation: no row", !row("framegen").row);
    gt5_setting_hide("LD_FRAMEGEN", 0);
    s_f.vulkan = false;
    check("the game version hasn't it: no row", (s_found = 0, !row("fov").row && !row("ps3_car_detail").row));
    s_found = -1;

    // switches, numbers
    press("vsync", 1);
    check("a switch goes round", row("vsync").changed && (press("vsync", 1), !row("vsync").changed), says("vsync"));
    const double vol = row("gt5_volume").number;
    press("gt5_volume", 1);
    check("a number at its end stays", row("gt5_volume").number == vol, says("gt5_volume"));
    press("gt5_volume", -1);
    check("and goes down by its step", row("gt5_volume").number < vol && row("gt5_volume").changed, says("gt5_volume"));
    put("GT5_VOLUME", "33.3");
    press("gt5_volume", 1);
    check("from a number of the player's own to the next step", fmod(row("gt5_volume").number, row("gt5_volume").row->step) == 0.0, says("gt5_volume"));
    put("GT5_VOLUME", "");
    press("gt5_freecam", 1);
    check("the free camera is switched, not stored", s_f.freecam && stored("GT5_FREECAM").empty() && says("gt5_freecam") == "On" && !row("gt5_freecam").changed && row("gt5_photo_crop").row);
    press("gt5_freecam", 1);

    // rows with several settings, the player's files, the radar
    put("GT5_HUD_RADAR", "1"); put("GT5_HUD_RADAR_X", "500");
    check("a radar moved by hand", row("gt5_hud_radar_pos").row != nullptr, says("gt5_hud_radar_pos") + " of " + list("gt5_hud_radar_pos"));
    press("gt5_hud_radar_pos", 1);
    check("a place chosen: the hand's is gone", stored("GT5_HUD_RADAR_X").empty(), stored("GT5_HUD_RADAR_X"));
    put("GT5_HUD_RADAR", "");
    check("no radar: no rows of it", !row("gt5_hud_radar_pos").row && !row("gt5_hud_radar_size").row);
    s_f.looks = {"my look.txt"}; s_f.tables = {"film.cube"}; s_f.huds = {"mine"};
    put("GT5_LOOK_LUT", "film.cube");
    check("a colour table of the player's", says("look") == "film", list("look"));
    press("look", 1);
    check("the next one takes its place", stored("GT5_LOOK_LUT").empty(), says("look"));
    put("GT5_LOOK", ""); put("GT5_LOOK_FILE", "");
    check("a HUD of the player's", offers("hud", "mine"), list("hud"));
    put("GT5_HUD_THEME", "photo");
    check("HUD off: no rows of it", says("hud") == "Off" && !row("hudedit").row && !row("gt5_hud_delta").row);
    put("GT5_HUD_THEME", "");
    s_f.language = "de";
    check("the system's language", says("language") == "Deutsch" && stored("PS3_LANG").empty(), says("language"));
    put("GT5_MENU_LANG", "fr");
    press("language", 1);
    check("another one, and the menu's own of older versions is gone", !stored("PS3_LANG").empty() && stored("GT5_MENU_LANG").empty(), stored("PS3_LANG"));
    put("PS3_LANG", "");

    // every row takes every press and says something; back at the first value nothing is set that wasn't
    for (int i = 0; i < 3; i++) {
        const std::vector<RowView> all = rows_now(s_f);
        for (const RowView& v : all) {
            if (v.row->kind == K_ACTION) continue;
            RowView now = v;
            for (int k = 0; k < (int)v.picks.size(); k++) {
                row_pick(v, k);
                if (!row_view(*v.row, s_f, &now)) { check("a row stays while it is changed", false, v.name + " " + v.picks[(size_t)k].name); break; }
                if (now.at < 0 || now.picks[(size_t)now.at].name != v.picks[(size_t)k].name) check("what is chosen is what it says", false, v.name + ": " + v.picks[(size_t)k].name + ", says " + now.value);
            }
            if (v.at >= 0) row_pick(v, v.at);
            row_view(*v.row, s_f, &now);
            if (now.changed != v.changed) check("back as it was", false, v.name);
        }
        s_f.lang = 6 + i;
        check(i == 2 ? "in Russian too" : i ? "in German too" : "every value of every row", true);
    }
    printf("%s (%d checks)\n", s_bad ? "FAILED" : "all ok", s_n);
    return s_bad ? 1 : 0;
}
