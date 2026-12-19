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
    "Show drift angle and points", "显示漂移角度和得分",
    "In a race, top centre: the angle between where your car points and where it goes, the points of the drift going on and your best this session. The points are this display's own, not the game's drift trial score.",
    "比赛中显示在顶部中间：车头朝向与行驶方向之间的角度、当前漂移的得分以及本次游戏的最佳得分。得分由此显示自行计算，不是游戏漂移挑战的分数。",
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
    { "",   "All of it", "全部", 0 },
    { "75", "75 %", "75 %", 0 },
    { "50", "Half", "一半", 0 },
    { "25", "25 %", "25 %", 0 },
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
    g_ch_file[0] = { "", "None: the rows above", "无：使用上面的设置", 0 };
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
      "A fine noise over the picture, new each frame, as on film.",
      "画面上覆盖一层细小的噪点，每帧都不同，如同胶片。",
      NULL, NULL, 0, 0, 0, 0, NULL, k_ch_grain, (int)(sizeof k_ch_grain / sizeof k_ch_grain[0]) },
    { "GT5_LOOK_VIGNETTE", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_DISPLAY, 0, "",
      "Darker corners", "暗角",
      "The picture gets a little darker toward its corners (a vignette).",
      "画面越靠近四角越暗（暗角效果）。",
      NULL, NULL, 0, 0, 0, 0, NULL, k_ch_vignette, (int)(sizeof k_ch_vignette / sizeof k_ch_vignette[0]) },
    { "GT5_LOOK_SHARPEN", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_DISPLAY, 0, "",
      "Sharpen", "锐化",
      "Edges and fine detail stand out more. It never goes past the colours around a pixel, so edges get no bright or dark rims.",
      "边缘和细节更加清晰。不会超出像素周围的颜色，因此边缘不会出现亮边或暗边。",
      NULL, NULL, 0, 0, 0, 0, NULL, k_ch_sharpen, (int)(sizeof k_ch_sharpen / sizeof k_ch_sharpen[0]) },
    { "GT5_LOOK_LUT", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_DISPLAY, 0, "",
      "Colour table (.cube)", "颜色表（.cube）",
      "A colour table as photo and video editors make them, from the looks folder (GT5\\looks). Put .cube files there and they show in this list.",
      "照片和视频编辑软件制作的颜色表，来自 looks 文件夹（GT5\\looks）。把 .cube 文件放进去，它们就会出现在此列表中。",
      NULL, NULL, 0, 0, 0, 0, NULL, g_ch_lut, 1 },
    { "GT5_LOOK_LUT_MIX", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_DISPLAY, 0, "",
      "Colour table strength", "颜色表强度",
      "How much of the colour table is used: all of it, or part of it mixed with the picture as it was.",
      "颜色表的使用程度：全部使用，或与原画面部分混合。",
      NULL, NULL, 0, 0, 0, 0, NULL, k_ch_lut_mix, (int)(sizeof k_ch_lut_mix / sizeof k_ch_lut_mix[0]) },
    { "GT5_LOOK_FILE", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_DISPLAY, 0, "",
      "Saved look", "已保存的风格",
      "A look saved in the launcher (Display, Colours, Save look) or one someone shared: a small file in GT5\\looks. While one is chosen it sets all the colour rows.",
      "在启动器中保存的风格（画面 > 色彩 > 保存风格），或别人分享的风格：GT5\\looks 中的一个小文件。选中后，它决定所有色彩设置。",
      NULL, NULL, 0, 0, 0, 0, NULL, g_ch_file, 1 },
};

// [glare] Display page, at its end.
const gt5_choice k_ch_sun_glare[] = {       /* (launcher) sunglare */
    { "",   "As in the game", "游戏原样", 0 },
    { "75", "Softer", "柔和", 0 },
    { "50", "Much softer", "更柔和", 0 },
    { "25", "Faint", "微弱", 0 },
    { "0",  "Off", "关", 0 },
};
const gt5_setting_def k_sun_glare_row = {
    "PS3_SUN_GLARE", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_DISPLAY, 0, "",
    "Sun glare", "阳光眩光",
    "How strongly the sun and other bright lights glow and flare over the picture. Softer if the sun washes out the scenery. The game's brightness is not changed.",
    "阳光和其他强光在画面上的光晕和光斑强度。如果阳光让景物发白，可以调柔和些。游戏的亮度不变。",
    NULL, NULL, 0, 0, 0, 0, NULL, k_ch_sun_glare, (int)(sizeof k_ch_sun_glare / sizeof k_ch_sun_glare[0]) };

// [reach] Display page, at its end.
const gt5_choice k_ch_shadow_reach[] = {    /* (launcher) shadowreach */
    { "",        "As in the game", "游戏原样", 0 },
    { "sharp",   "Sharper close up", "近处更清晰", 0 },
    { "long",    "Longer", "更远", 0 },
    { "longer2", "Much longer", "远得多", 0 },
};
const gt5_setting_def k_shadow_reach_row = {
    "PS3_SHADOW_REACH", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_DISPLAY, 0, "",
    "Sun shadow reach", "阳光阴影范围",
    "Longer: the sun's shadows reach further from the camera, the far ones softer. Sharper close up: the shadows near you finer, the far ones softer. Best with Shadows: Ultra. A shorter Shadow distance wins over Longer.",
    "更远：阳光阴影延伸到离镜头更远的地方，远处的更柔和。近处更清晰：你附近的阴影更精细，远处的更柔和。配合“阴影：极高”效果最好。较短的“阴影距离”优先于“更远”。",
    NULL, NULL, 0, 0, 0, 0, NULL, k_ch_shadow_reach, (int)(sizeof k_ch_shadow_reach / sizeof k_ch_shadow_reach[0]) };

// [track] Display page, under the shadow reach (gt5_envshadow.cpp reads it at once).
const gt5_setting_def k_track_shadow_row = {
    "PS3_TRACK_SHADOWS", GT5_SET_BOOL, GT5_APPLY_LIVE, GT5_PAGE_DISPLAY, 0, "",
    "Scenery shadows on the track", "景物阴影投在赛道上",
    "Trees, fences and other scenery cast their sharp sun shadows on the track too, as they already do on the cars. The game leaves them off the track, which only has soft shadows of its own, so shaded places get darker. Always so while Sun shadows redrawn or Far shadows redrawn is not at every frame.",
    "树木、围栏等景物的清晰阳光阴影也会投在赛道上，就像它们已经投在车上那样。游戏原本不把它们投在赛道上（赛道只有自己的柔和阴影），所以阴影处会更暗。当“太阳阴影重绘”或“远处阴影重绘”不是每帧时，始终如此。",
    "1", "", 0, 0, 0, 0, NULL, NULL, 0 };

// [fade] Performance page, under the car shadow rows (gt5_carshadow.cpp reads it at once). Only with Car shadows or
// Car shadow distance set does a shadow come and go at all; "lighter" is DirectX 12's (elsewhere it shrinks).
const gt5_choice k_ch_shadow_fade[] = {     /* (launcher) shadowfade */
    { "",  "At once", "立即", 0 },
    { "1", "Shrink away", "缩小消失", 0 },
    { "2", "Fade lighter (DirectX 12)", "逐渐变淡（DirectX 12）", 0 },
};
const gt5_setting_def k_shadow_fade_row = {
    "PS3_CAR_SHADOW_FADE", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_PERFORMANCE, 0, "",
    "Car shadows come and go", "车辆阴影出现和消失",
    "With Car shadows or Car shadow distance set: how a car's shadow goes when the car moves out of the list, and comes back. Over half a second instead of at once.",
    "设置了“车辆阴影”或“车辆阴影距离”时：车辆移出名单时阴影如何消失、回来时如何出现。在半秒内完成，而不是立即。",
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
