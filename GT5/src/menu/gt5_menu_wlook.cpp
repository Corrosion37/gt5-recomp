// gt5_menu_wlook.cpp - the F1 menu's rows for job wlook's settings (17 Dec): the drift display, the look's new parts,
// sun glare, sun shadow reach, the scenery's shadows on the track and the car shadows' fade. gt5_menu_ui.cpp's
// settings_page calls wlook_rows() at two places with its own row drawer; each row is shown only where what it
// switches was found. Not in the settings registry: in settings.bat, read at once by the files named at each row. UTF-8.
#include "gt5_menu_internal.h"
#include "gt5_look_files.h"

#include <stdio.h>
#include <string.h>

extern "C" int gt5_radar_found(void);          // gt5_telemetry.cpp: the drift display reads the car's heading there
extern "C" int gt5_sunglare_found(void);       // gt5_sunglare.cpp
extern "C" int gt5_world_shadow_found(void);   // gt5_carlod.cpp: the track's per-view call (shadow reach goes there)
extern "C" int gt5_envshadow_found(void);      // gt5_envshadow.cpp: bit 4 the scenery's shadows on the track ([track])
extern "C" int gt5_carshadow_found(void);      // gt5_carshadow.cpp [near] (the fade lives there)
extern "C" int gt5_car_passes_found(void);     // gt5_carlod.cpp

namespace gt5m {

bool core_look_ok();   // gt5_menu.cpp: the renderer in use draws the look

namespace {

// [drift] Game page, under the radar's rows.
const gt5_setting_def k_drift_row = {
    "GT5_HUD_DRIFT", GT5_SET_BOOL, GT5_APPLY_LIVE, GT5_PAGE_GAME, 0, "",
    "Drift angle and points", "漂移角度和得分",
    NULL,
    NULL,
    "1", "", 0, 0, 0, 0, NULL, NULL, 0 };

// [looks2] Display page, under the colour look's rows (gt5_look_files.cpp reads them).
const gt5_choice k_ch_grain[] = {           /* (launcher) lgrain */
    { "",    "Off", "关", 0 },
    { "30",  "Light", "轻", 0 },
    { "60",  "Medium", "中", 0 },
    { "100", "Strong", "强", 0 },
};
const gt5_choice k_ch_vignette[] = {        /* (launcher) lvignette */
    { "",    "Off", "关", 0 },
    { "35",  "Light", "轻", 0 },
    { "60",  "Medium", "中", 0 },
    { "100", "Strong", "强", 0 },
};
const gt5_choice k_ch_sharpen[] = {         /* (launcher) lsharpen */
    { "",    "Off", "关", 0 },
    { "30",  "Light", "轻", 0 },
    { "60",  "Medium", "中", 0 },
    { "100", "Strong", "强", 0 },
};
const gt5_choice k_ch_lut_mix[] = {         /* (launcher) llutmix */
    { "",   "100 %", NULL, 0 },
    { "75", "75 %", NULL, 0 },
    { "50", "50 %", NULL, 0 },
    { "25", "25 %", NULL, 0 },
};
// The files in GT5\looks, read again every two seconds while the Display page is open.
enum { MAX_FILES = 32 };
char g_lut_names[MAX_FILES][64], g_file_names[MAX_FILES][64];
gt5_choice g_ch_lut[MAX_FILES + 1], g_ch_file[MAX_FILES + 1];
int g_n_lut = 1, g_n_file = 1;
double g_listed_at = -10.0;

void list_looks()
{
    const double t = now_s();
    if (t - g_listed_at < 2.0) return;
    g_listed_at = t;
    g_ch_lut[0] = { "", "None", "无", 0 };
    g_ch_file[0] = { "", "None", "无", 0 };
    const int nl = gt5look::list_files(".cube", g_lut_names, MAX_FILES);
    const int nf = gt5look::list_files(".txt", g_file_names, MAX_FILES);
    for (int i = 0; i < nl; i++) g_ch_lut[1 + i] = { g_lut_names[i], g_lut_names[i], g_lut_names[i], 0 };
    for (int i = 0; i < nf; i++) g_ch_file[1 + i] = { g_file_names[i], g_file_names[i], g_file_names[i], 0 };
    g_n_lut = 1 + nl;
    g_n_file = 1 + nf;
}

gt5_setting_def k_look2_rows[] = {
    { "GT5_LOOK_GRAIN", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_DISPLAY, 0, "",
      "Film grain", "胶片颗粒",
      NULL,
      NULL,
      NULL, NULL, 0, 0, 0, 0, NULL, k_ch_grain, (int)(sizeof k_ch_grain / sizeof k_ch_grain[0]) },
    { "GT5_LOOK_VIGNETTE", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_DISPLAY, 0, "",
      "Vignette", "暗角",
      NULL,
      NULL,
      NULL, NULL, 0, 0, 0, 0, NULL, k_ch_vignette, (int)(sizeof k_ch_vignette / sizeof k_ch_vignette[0]) },
    { "GT5_LOOK_SHARPEN", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_DISPLAY, 0, "",
      "Sharpen", "锐化",
      NULL,
      NULL,
      NULL, NULL, 0, 0, 0, 0, NULL, k_ch_sharpen, (int)(sizeof k_ch_sharpen / sizeof k_ch_sharpen[0]) },
    { "GT5_LOOK_LUT", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_DISPLAY, 0, "",
      "Colour table (.cube)", "颜色表（.cube）",
      "From GT5\\looks.",
      "来自 GT5\\looks。",
      NULL, NULL, 0, 0, 0, 0, NULL, g_ch_lut, 1 },
    { "GT5_LOOK_LUT_MIX", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_DISPLAY, 0, "",
      "Colour table strength", "颜色表强度",
      NULL,
      NULL,
      NULL, NULL, 0, 0, 0, 0, NULL, k_ch_lut_mix, (int)(sizeof k_ch_lut_mix / sizeof k_ch_lut_mix[0]) },
    { "GT5_LOOK_FILE", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_DISPLAY, 0, "",
      "Saved look", "已保存的风格",
      "Replaces the colour rows.",
      "取代上面的颜色设置。",
      NULL, NULL, 0, 0, 0, 0, NULL, g_ch_file, 1 },
};

// [glare] Display page, at its end.
const gt5_choice k_ch_sun_glare[] = {       /* (launcher) sunglare */
    { "",   "Original", "原版", 0 },
    { "75", "Low", "低", 0 },
    { "50", "Very low", "很低", 0 },
    { "25", "Faint", "微弱", 0 },
    { "0",  "Off", "关", 0 },
};
const gt5_setting_def k_sun_glare_row = {
    "PS3_SUN_GLARE", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_DISPLAY, 0, "",
    "Sun glare", "阳光眩光",
    NULL,
    NULL,
    NULL, NULL, 0, 0, 0, 0, NULL, k_ch_sun_glare, (int)(sizeof k_ch_sun_glare / sizeof k_ch_sun_glare[0]) };

// [reach] Display page, at its end.
const gt5_choice k_ch_shadow_reach[] = {    /* (launcher) shadowreach */
    { "",        "Original", "原版", 0 },
    { "sharp",   "Short (sharper)", "短（更清晰）", 0 },
    { "long",    "Long", "长", 0 },
    { "longer2", "Very long", "很长", 0 },
};
const gt5_setting_def k_shadow_reach_row = {
    "PS3_SHADOW_REACH", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_DISPLAY, 0, "",
    "Sun shadow range", "阳光阴影范围",
    NULL,
    NULL,
    NULL, NULL, 0, 0, 0, 0, NULL, k_ch_shadow_reach, (int)(sizeof k_ch_shadow_reach / sizeof k_ch_shadow_reach[0]) };

// [track] Display page, under the shadow reach (gt5_envshadow.cpp reads it at once).
const gt5_setting_def k_track_shadow_row = {
    "PS3_TRACK_SHADOWS", GT5_SET_BOOL, GT5_APPLY_LIVE, GT5_PAGE_DISPLAY, 0, "",
    "Scenery shadows on the track", "场景阴影投到赛道",
    NULL,
    NULL,
    "1", "", 0, 0, 0, 0, NULL, NULL, 0 };

// [fade] Performance page, under the car shadow rows (gt5_carshadow.cpp reads it at once). Only with Car shadows or
// Car shadow distance set does a shadow come and go at all; "lighter" is DirectX 12's (elsewhere it shrinks).
const gt5_choice k_ch_shadow_fade[] = {     /* (launcher) shadowfade */
    { "",  "Off", "关", 0 },
    { "1", "Shrink", "缩小", 0 },
    { "2", "Fade (DirectX 12)", "淡出（DirectX 12）", 0 },
};
const gt5_setting_def k_shadow_fade_row = {
    "PS3_CAR_SHADOW_FADE", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_PERFORMANCE, 0, "",
    "Car shadow fade", "车辆阴影淡出",
    "Only with Car shadows or Car shadow distance set.",
    "仅在设置了车辆阴影或其距离时有效。",
    NULL, NULL, 0, 0, 0, 0, NULL, k_ch_shadow_fade, (int)(sizeof k_ch_shadow_fade / sizeof k_ch_shadow_fade[0]) };

}  // namespace

// where: 0 = under the colour look's rows (Display), 1 = the end of the page.
void wlook_rows(int page, int where, void (*row)(const gt5_setting_def*, const PadEdges&), const PadEdges& pad)
{
    if (page == GT5_PAGE_DISPLAY && where == 0 && core_look_ok()) {   // [looks2]
        list_looks();
        k_look2_rows[3].n_choices = g_n_lut;
        k_look2_rows[5].n_choices = g_n_file;
        char lut[80];
        gt5_setting_str("GT5_LOOK_LUT", lut, sizeof lut);
        for (int i = 0; i < 6; i++) {
            if (i == 4 && !lut[0]) continue;                  // the table's strength only with a table
            row(&k_look2_rows[i], pad);
        }
    }
    if (page == GT5_PAGE_DISPLAY && where == 1) {
        if (gt5_sunglare_found()) row(&k_sun_glare_row, pad);                    // [glare]
        if (gt5_world_shadow_found() & 1) row(&k_shadow_reach_row, pad);         // [reach]
        if (gt5_envshadow_found() & 16) row(&k_track_shadow_row, pad);           // [track]
    }
    if (page == GT5_PAGE_GAME && where == 1 && gt5_radar_found()) row(&k_drift_row, pad);   // [drift]
    // [fade] last on the Performance page, right under the car shadow rows
    if (page == GT5_PAGE_PERFORMANCE && where == 1 && (gt5_car_passes_found() & 1) && gt5_carshadow_found())
        row(&k_shadow_fade_row, pad);
}

}  // namespace gt5m
