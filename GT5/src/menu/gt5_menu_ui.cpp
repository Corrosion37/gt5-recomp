// gt5_menu_ui.cpp - what the settings menu shows: the pages, their rows, the key and wheel maps, the
// readout, the help at the bottom. Everything on screen comes from the registry (gt5_settings.h); the
// texts here are only the menu's own furniture. UTF-8.
//
// Moving about, the same with keys and with a controller:
//   page list    Up/Down pick a page, Right or Enter/Cross goes into it, Esc/Circle closes the menu
//   a page       Up/Down move, Left/Right change the value, Enter/Cross opens the list or presses,
//                Esc/Circle goes back to the page list, Page Up/Down or L1/R1 change page
// The mouse works on everything as usual.
//
// Sizes are the window's pixels (gt5_menu.cpp lays the menu out in the client area and draws it into
// the frame scaled): S(v) is v at 100 % scaling and the Normal size, base_px() the body text's size.
// The layout follows the room it has: a narrower page list and the value under its label in a narrow
// window, a panel of at most about 1500 x 1000 (at 100 %) in a large one, pages that scroll.
#include "gt5_menu_internal.h"
#include "gt5_photo.h"   // [photo] [campath] their rows on the Camera page
#include "../gt5_telemetry.h"
#include "../gt5_hud_layout.h"   // [hudlay]
#include "../gt5_cpuline.h"      // [cpu] the whole PC's processor use, clock, thermal zone

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "gt5_lang_data.h"
#include <string>
#include <unordered_map>
#include "imgui_internal.h"   // NavMoveRequestCancel, NavMoveRequestTryWrapping, ScrollToRect, ImTextCharFromUtf8

// [freecam] GT5/src/gt5_freecam.cpp
extern "C" int gt5_freecam_on(void);
extern "C" int gt5_freecam_set(int on);
extern "C" int gt5_freecam_found(void);
// [autopilot] GT5/src/gt5_autopilot.cpp
extern "C" int gt5_autopilot_on(void);
extern "C" int gt5_autopilot_found(void);
extern "C" int gt5_autopilot_lan(void);
// [outfov] GT5/src/gt5_cockpit.cpp
extern "C" int gt5_outside_fov_found(void);
// [csteady] GT5/src/gt5_cockpit.cpp
extern "C" int gt5_cockpit_steady_found(void);
// [chasecam] GT5/src/gt5_cockpit.cpp
extern "C" int gt5_chasecam_found(void);
// [orbit] GT5/src/gt5_cockpit.cpp
extern "C" int gt5_orbit_found(void);
// [gamehud] GT5/src/gt5_hud.cpp, ps3recomp libs/video/display_aspect.c
extern "C" int gt5_hud_found(void);
extern "C" int ps3_display_wide(void);
// [spotter] GT5/src/gt5_spotter.cpp: one call now (the rows' change), 0 clear, 1 car left, 2 car right, 3 three wide
extern "C" void gt5_spotter_try(int which);
// [units] GT5/src/gt5_units.cpp
extern "C" int gt5_units_found(void);
// [carlod] GT5/src/gt5_carlod.cpp
extern "C" int gt5_car_detail_found(void);
extern "C" int gt5_car_passes_found(void);
extern "C" int gt5_car_shadow_rough_found(void);   // gt5_carlod.cpp [rough]
extern "C" int gt5_carshadow_found(void);   // gt5_carshadow.cpp [near]
extern "C" int gt5_world_detail_found(void);
extern "C" int gt5_world_shadow_found(void);
extern "C" int gt5_skip_found(void);
extern "C" int gt5_mirror_found(void);
extern "C" int gt5_envshadow_found(void);
extern "C" int gt5_interior_found(void);
extern "C" int gt5_governor_found(void);   // gt5_governor.cpp [gov]
extern "C" int gt5_bspeclight_found(void);   // gt5_bspeclight.cpp [bspec-light]
extern "C" int gt5_idlerate_menu_found(void);   // gt5_idlerate.cpp [idle]: the 30 fps switch is in this build
extern "C" const char* inl_profile_in_use(int kind);   // runtime libs\input\input_layer.c [inl]: 1 = the wheel's profile file, "" = none

namespace gt5m {

namespace {

// [freecam] The free camera's two rows on the Camera page. Not in the settings registry: the first is the
// camera itself, on or off now (never saved); the second its key (GT5_FREECAM_KEY in settings.bat, F6 when
// not set). Shown only when the executable has one.
const gt5_setting_def k_freecam_rows[] = {
    { "GT5_FREECAM", GT5_SET_BOOL, GT5_APPLY_LIVE, GT5_PAGE_CAMERA, 0, "",
      "Free camera", "自由视角",
      "WASD and mouse, or the sticks.",
      "WASD 加鼠标，或摇杆。",
      "1", "", 0, 0, 0, 0, NULL, NULL, 0 },
    { "GT5_FREECAM_KEY", GT5_SET_STRING, GT5_APPLY_LIVE, GT5_PAGE_CAMERA, 0, "",
      "Free camera key", "自由视角按键",
      NULL, NULL,
      NULL, NULL, 0, 0, 0, 0, NULL, NULL, 0 },
};

// [autopilot] The autopilot's two rows on the Game page, as the free camera's: on or off now (never saved), and its
// key (GT5_AUTOPILOT_KEY in settings.bat, none when not set). Shown only when the executable has what it needs.
const gt5_setting_def k_autopilot_rows[] = {
    { "GT5_AUTOPILOT", GT5_SET_BOOL, GT5_APPLY_LIVE, GT5_PAGE_GAME, 0, "",
      "Autopilot", "自动驾驶",
      NULL,
      NULL,
      "1", "", 0, 0, 0, 0, NULL, NULL, 0 },
    { "GT5_AUTOPILOT_KEY", GT5_SET_STRING, GT5_APPLY_LIVE, GT5_PAGE_GAME, 0, "",
      "Autopilot key", "自动驾驶按键",
      NULL, NULL,
      NULL, NULL, 0, 0, 0, 0, NULL, NULL, 0 },
};

// [hudoff] The HUD off, on the Game page. Not in the settings registry and never saved: on or off now
// (g_gt5_hud_hidden, which the renderer reads). Its key: F7, or GT5_HUD_KEY in settings.bat.
const gt5_setting_def k_hud_row =
    { "GT5_HUD_HIDDEN", GT5_SET_BOOL, GT5_APPLY_LIVE, GT5_PAGE_GAME, 0, "",
      "Hide HUD", "隐藏 HUD",
      NULL,
      NULL,
      "1", "", 0, 0, 0, 0, NULL, NULL, 0 };

// [gamehud] The game's own race display (gt5_hud.cpp), under the HUD row on the Game page: which speedometer, and its
// pieces at the edges of a wide picture. Not in the settings registry: in settings.bat, read at once. Each is shown
// only when the executable has what it needs; the second waits for a picture wider than 16:9 (row_idle_reason).
const gt5_choice k_ch_hud_meter[] = {       /* (launcher) hmeter */
    { "",        "Original", "原版", 0 },
    { "dials",   "Round dials", "圆形仪表", 0 },
    { "digital", "Digital", "数字显示", 0 },
};
const gt5_choice k_ch_hud_wide[] = {        /* (launcher) hwide */
    { "",     "Original", "原版", 0 },
    { "1",    "Screen edges", "屏幕边缘", 0 },
    { "half", "Halfway", "一半", 0 },
};
const gt5_setting_def k_gamehud_rows[] = {
    { "GT5_HUD_METER", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_GAME, 0, "",
      "Speedometer", "车速表",
      NULL,
      NULL,
      NULL, NULL, 0, 0, 0, 0, NULL, k_ch_hud_meter, (int)(sizeof k_ch_hud_meter / sizeof k_ch_hud_meter[0]) },
    { "GT5_HUD_WIDE", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_GAME, 0, "",
      "HUD width", "HUD 宽度",
      NULL,
      NULL,
      NULL, NULL, 0, 0, 0, 0, NULL, k_ch_hud_wide, (int)(sizeof k_ch_hud_wide / sizeof k_ch_hud_wide[0]) },
};

// [units] Power and torque in the player's unit (gt5_units.cpp), under the game's language on the Game page. Not in the
// settings registry: in settings.bat, read at once. Shown only when the executable has what they need.
const gt5_choice k_ch_unit_power[] = {      /* (launcher) upower */
    { "",   "Original", "原版", 0 },
    { "hp", "HP", "HP", 0 },
    { "ps", "PS", "PS", 0 },
    { "cv", "CV", "CV", 0 },
    { "ch", "CH", "CH", 0 },
    { "kw", "kW", "kW", 0 },
};
const gt5_choice k_ch_unit_torque[] = {     /* (launcher) utorque */
    { "",     "Original", "原版", 0 },
    { "ftlb", "ft-lb", "ft-lb", 0 },
    { "kgfm", "kgf-m", "kgf-m", 0 },
    { "nm",   "Nm", "Nm", 0 },
};
const gt5_setting_def k_unit_rows[] = {
    { "GT5_UNIT_POWER", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_GAME, 0, "",
      "Power unit", "功率单位",
      NULL,
      NULL,
      NULL, NULL, 0, 0, 0, 0, NULL, k_ch_unit_power, (int)(sizeof k_ch_unit_power / sizeof k_ch_unit_power[0]) },
    { "GT5_UNIT_TORQUE", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_GAME, 0, "",
      "Torque unit", "扭矩单位",
      NULL,
      NULL,
      NULL, NULL, 0, 0, 0, 0, NULL, k_ch_unit_torque, (int)(sizeof k_ch_unit_torque / sizeof k_ch_unit_torque[0]) },
};

// [carhud] The car's data (gt5_telemetry.cpp), under the HUD row on the Game page: the two displays the menu
// draws in a race, and the data for other programs. Not in the settings registry: in settings.bat, read at once.
// Shown only when the executable has what the reader needs.
const gt5_choice k_ch_telemetry[] = {       /* (launcher) tele */
    { "",         "Off", "关", 0 },
    { "dirt",     "DiRT Rally (port 20777)", "DiRT Rally（端口 20777）", 0 },
    { "outgauge", "OutGauge (port 4444)", "OutGauge（端口 4444）", 0 },
    { "gt7",      "Gran Turismo 7", NULL, 0 },   // [gt7]
};
const gt5_setting_def k_carhud_rows[] = {
    { "GT5_HUD_INPUTS", GT5_SET_BOOL, GT5_APPLY_LIVE, GT5_PAGE_GAME, 0, "",
      "Pedals and steering", "踏板和转向",
      NULL,
      NULL,
      "1", "", 0, 0, 0, 0, NULL, NULL, 0 },
    { "GT5_HUD_DELTA", GT5_SET_BOOL, GT5_APPLY_LIVE, GT5_PAGE_GAME, 0, "",
      "Lap time difference", "单圈时间差",
      NULL,
      NULL,
      "1", "", 0, 0, 0, 0, NULL, NULL, 0 },
    { "GT5_TELEMETRY", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_GAME, 0, "",
      "Telemetry (UDP)", "遥测（UDP）",
      NULL,
      NULL,
      NULL, NULL, 0, 0, 0, 0, NULL, k_ch_telemetry, (int)(sizeof k_ch_telemetry / sizeof k_ch_telemetry[0]) },
};

// [radar] The radar (gt5_telemetry.cpp reads where the race's cars are), under the car's rows on the Game page. Not
// in the settings registry: in settings.bat, read at once. Shown only when the executable has what the reader needs.
const gt5_choice k_ch_radar[] = {           /* (launcher) hradar */
    { "",     "Off", "关", 0 },
    { "1",    "On", "开", 0 },
    { "near", "Only near other cars", "仅在有车靠近时", 0 },
};
const gt5_choice k_ch_radar_range[] = {     /* (launcher) hradarr */
    { "20", "20 m", "20 米", 0 },
    { "",   "30 m", "30 米", 0 },
    { "50", "50 m", "50 米", 0 },
    { "80", "80 m", "80 米", 0 },
};
const gt5_choice k_ch_radar_pos[] = {       /* (launcher) hradarp */
    { "",       "Left", "左侧", 0 },
    { "right",  "Right", "右侧", 0 },
    { "bottom", "Bottom", "下方", 0 },
    { "top",    "Top", "上方", 0 },
    { "custom", "Custom", "自定义", 0 },
};
const gt5_choice k_ch_radar_size[] = {      /* (launcher) hradars */
    { "75",  "Small", "小", 0 },
    { "",    "Normal", "正常", 0 },
    { "140", "Large", "大", 0 },
};
const gt5_choice k_ch_radar_style[] = {     /* (launcher) hradarl */
    { "",        "Standard", "标准", 0 },
    { "cross",   "Crosshair", "十字线", 0 },
    { "minimal", "Minimal", "极简", 0 },
};
// The rows under the first are left out while the radar is off, the own place's two (percent of the picture, the
// middle when not set, as gt5_menu.cpp reads them) unless it is chosen: row_idle_reason.
const gt5_setting_def k_radar_rows[] = {
    { "GT5_HUD_RADAR", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_GAME, 0, "",
      "Radar", "雷达",
      NULL,
      NULL,
      NULL, NULL, 0, 0, 0, 0, NULL, k_ch_radar, (int)(sizeof k_ch_radar / sizeof k_ch_radar[0]) },
    { "GT5_HUD_RADAR_STYLE", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_GAME, 0, "",
      "Radar style", "雷达样式",
      NULL,
      NULL,
      NULL, NULL, 0, 0, 0, 0, NULL, k_ch_radar_style, (int)(sizeof k_ch_radar_style / sizeof k_ch_radar_style[0]) },
    { "GT5_HUD_RADAR_RANGE", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_GAME, 0, "",
      "Radar range", "雷达范围",
      NULL,
      NULL,
      NULL, NULL, 0, 0, 0, 0, NULL, k_ch_radar_range, (int)(sizeof k_ch_radar_range / sizeof k_ch_radar_range[0]) },
    { "GT5_HUD_RADAR_POS", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_GAME, 0, "",
      "Radar position", "雷达位置",
      NULL,
      NULL,
      NULL, NULL, 0, 0, 0, 0, NULL, k_ch_radar_pos, (int)(sizeof k_ch_radar_pos / sizeof k_ch_radar_pos[0]) },
    { "GT5_HUD_RADAR_X", GT5_SET_INT, GT5_APPLY_LIVE, GT5_PAGE_GAME, 0, "",
      "Radar X", "雷达 X",
      "0: left edge. 100: right edge.",
      "0：左边缘。100：右边缘。",
      NULL, NULL, 0, 100, 1, 50, "%", NULL, 0 },
    { "GT5_HUD_RADAR_Y", GT5_SET_INT, GT5_APPLY_LIVE, GT5_PAGE_GAME, 0, "",
      "Radar Y", "雷达 Y",
      "0: top edge. 100: bottom edge.",
      "0：上边缘。100：下边缘。",
      NULL, NULL, 0, 100, 1, 50, "%", NULL, 0 },
    { "GT5_HUD_RADAR_SIZE", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_GAME, 0, "",
      "Radar size", "雷达大小",
      NULL, NULL,
      NULL, NULL, 0, 0, 0, 0, NULL, k_ch_radar_size, (int)(sizeof k_ch_radar_size / sizeof k_ch_radar_size[0]) },
};
// [/radar]

// [hudlay] The race display as the player places it (gt5_hud_layout.cpp, gt5_hud.cpp; gt5_hud_edit_ui.h draws the
// screen): a theme, and the player's own places on top, changed on the "Race display" screen. Not in the settings
// registry: in settings.bat, read at once. Always shown: the port's own pieces can be placed in every game version.
const gt5_setting_def k_hudlay_rows[] = {
    { "GT5_HUD_THEME", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_GAME, 0, "",
      "HUD theme", "HUD 主题",
      NULL,
      NULL,
      NULL, NULL, 0, 0, 0, 0, NULL, NULL, 0 },
    { "GT5_HUD_LAYOUT", GT5_SET_STRING, GT5_APPLY_LIVE, GT5_PAGE_GAME, 0, "",
      "Edit HUD", "编辑 HUD",
      NULL,
      NULL,
      NULL, NULL, 0, 0, 0, 0, NULL, NULL, 0 },
};
// Sector times and fuel per lap, drawn by the menu like the pedals (gt5_hud_edit_ui.h: ui_build_laps).
const gt5_setting_def k_laps_rows[] = {
    { "GT5_HUD_SECTORS", GT5_SET_BOOL, GT5_APPLY_LIVE, GT5_PAGE_GAME, 0, "",
      "Sector times", "分段时间",
      NULL,
      NULL,
      "1", "", 0, 0, 0, 0, NULL, NULL, 0 },
    { "GT5_HUD_FUEL", GT5_SET_BOOL, GT5_APPLY_LIVE, GT5_PAGE_GAME, 0, "",
      "Fuel per lap", "每圈油耗",
      NULL,
      NULL,
      "1", "", 0, 0, 0, 0, NULL, NULL, 0 },
};
// [spotter] Car left / right, spoken or beeped (gt5_spotter.cpp), from the radar's data: under the radar's rows.
const gt5_choice k_ch_spotter[] = {         /* (launcher) spotter */
    { "",      "Off", "关", 0 },
    { "voice", "Voice", "语音", 0 },
    { "beep",  "Beeps", "提示音", 0 },
};
const gt5_setting_def k_spotter_rows[] = {
    { "GT5_SPOTTER", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_GAME, 0, "",
      "Spotter", "语音提示",
      NULL,
      NULL,
      NULL, NULL, 0, 0, 0, 0, NULL, k_ch_spotter, (int)(sizeof k_ch_spotter / sizeof k_ch_spotter[0]) },
    { "GT5_SPOTTER_VOLUME", GT5_SET_INT, GT5_APPLY_LIVE, GT5_PAGE_GAME, 0, "",
      "Spotter volume", "语音提示音量",
      NULL,
      NULL,
      NULL, NULL, 0, 100, 5, 50, "%", NULL, 0 },
};

// [look] The colour look (gt5_look_dx12.cpp), on the Camera page. Not in the settings registry:
// in settings.bat, read at once. Shown only when the renderer in use can draw it (Direct3D 12).
const gt5_choice k_ch_look[] = {            /* (launcher) look */
    { "",      "Original", "原版", 0 },
    { "vivid", "Vivid", "鲜艳", 0 },
    { "warm",  "Warm", "暖色", 0 },
    { "cool",  "Cool", "冷色", 0 },
    { "soft",  "Soft", "柔和", 0 },
    { "mono",  "Black and white", "黑白", 0 },
    { "film",     "Film", "胶片", 0 },             // [looks2] gt5_look_dx12.cpp from_settings
    { "dramatic", "Dramatic", "浓烈", 0 },
    { "faded",    "Faded", "褪色", 0 },
    { "vintage",  "Vintage", "复古", 0 },
    { "bleach",   "Bleach bypass", "漂白效果", 0 },
};
const gt5_choice k_ch_look_pixels[] = {
    { "",    "Off", "关", 0 },
    { "480", "480 lines", "480 行", 0 },
    { "360", "360 lines", "360 行", 0 },
    { "240", "240 lines", "240 行", 0 },
    { "144", "144 lines", "144 行", 0 },
};
const gt5_setting_def k_look_rows[] = {
    { "GT5_LOOK", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_CAMERA, 0, "",
      "Colour look", "色彩风格",
      NULL,
      NULL,
      NULL, NULL, 0, 0, 0, 0, NULL, k_ch_look, (int)(sizeof k_ch_look / sizeof k_ch_look[0]) },
    { "GT5_LOOK_COLOUR", GT5_SET_INT, GT5_APPLY_LIVE, GT5_PAGE_CAMERA, 0, "",
      "Saturation", "饱和度",
      NULL,
      NULL,
      NULL, NULL, 0, 200, 5, 100, "%", NULL, 0 },
    { "GT5_LOOK_CONTRAST", GT5_SET_INT, GT5_APPLY_LIVE, GT5_PAGE_CAMERA, 0, "",
      "Contrast", "对比度",
      NULL,
      NULL,
      NULL, NULL, 50, 150, 2, 100, "%", NULL, 0 },
    { "GT5_LOOK_BRIGHT", GT5_SET_INT, GT5_APPLY_LIVE, GT5_PAGE_CAMERA, 0, "",
      "Brightness", "亮度",
      NULL,
      NULL,
      NULL, NULL, -20, 20, 1, 0, NULL, NULL, 0 },
    { "GT5_LOOK_WARM", GT5_SET_INT, GT5_APPLY_LIVE, GT5_PAGE_CAMERA, 0, "",
      "Warmth", "色温",
      NULL,
      NULL,
      NULL, NULL, -20, 20, 1, 0, NULL, NULL, 0 },
    { "GT5_LOOK_PIXELS", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_CAMERA, 0, "",
      "Retro pixels", "复古像素",
      NULL,
      NULL,
      NULL, NULL, 0, 0, 0, 0, NULL, k_ch_look_pixels, (int)(sizeof k_ch_look_pixels / sizeof k_ch_look_pixels[0]) },
};

// [outfov] The outside views' field of view, under the cockpit view's on the Camera page. Not in the
// settings registry: PS3_OUTSIDE_FOV in settings.bat, read by gt5_cockpit.cpp at once. Shown only when the
// executable has the race camera it needs.
const gt5_choice k_ch_outside_fov[] = {     /* (launcher) ofov, the same steps as the cockpit's */
    { "",    "Original", "原版", 0 },
    { "-10", "10° narrower", "缩小 10°", 0 }, { "-5", "5° narrower", "缩小 5°", 0 },
    { "5",   "5° wider", "加宽 5°", 0 },   { "10", "10° wider", "加宽 10°", 0 }, { "15", "15° wider", "加宽 15°", 0 },
    { "20",  "20° wider", "加宽 20°", 0 }, { "25", "25° wider", "加宽 25°", 0 }, { "30", "30° wider", "加宽 30°", 0 },
    { "40",  "40° wider", "加宽 40°", 0 },
};
const gt5_setting_def k_outside_fov_row = {
    "PS3_OUTSIDE_FOV", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_CAMERA, 0, "",
    "Outside FOV", "车外视野",
    NULL,
    NULL,
    NULL, NULL, 0, 0, 0, 0, NULL, k_ch_outside_fov, (int)(sizeof k_ch_outside_fov / sizeof k_ch_outside_fov[0]) };

// [chasecam] The chase view's distance and height (GitHub #65), under the outside views' field of view on the Camera
// page. Not in the settings registry: PS3_CHASE_DIST and PS3_CHASE_HEIGHT in settings.bat, percent of each car's own,
// read by gt5_cockpit.cpp's hook the next time the game sets the chase view up (every tick in a race, as read
// statically). Shown only in executables the hook is made for (Europe 1.00, Europe and US 2.11).
const gt5_choice k_ch_chase_pct[] = {       /* (launcher) chdist / chhigh */
    { "",    "Original", "原版", 0 },
    { "50",  "50 %", NULL, 0 }, { "60", "60 %", NULL, 0 }, { "70", "70 %", NULL, 0 }, { "80", "80 %", NULL, 0 },
    { "90",  "90 %", NULL, 0 }, { "110", "110 %", NULL, 0 }, { "125", "125 %", NULL, 0 }, { "150", "150 %", NULL, 0 },
    { "200", "200 %", NULL, 0 },
};
const gt5_setting_def k_chase_rows[] = {
    { "PS3_CHASE_DIST", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_CAMERA, 0, "",
      "Chase view distance", "追尾视角距离",
      NULL,
      NULL,
      NULL, NULL, 0, 0, 0, 0, NULL, k_ch_chase_pct, (int)(sizeof k_ch_chase_pct / sizeof k_ch_chase_pct[0]) },
    { "PS3_CHASE_HEIGHT", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_CAMERA, 0, "",
      "Chase view height", "追尾视角高度",
      NULL,
      NULL,
      NULL, NULL, 0, 0, 0, 0, NULL, k_ch_chase_pct, (int)(sizeof k_ch_chase_pct / sizeof k_ch_chase_pct[0]) },
};

// [orbit] The chase view turned with the controller's right stick, under the chase view's rows on the Camera page. Not in
// the settings registry: GT5_ORBIT_CAM in settings.bat, read by gt5_cockpit.cpp at once. Shown only where the race
// camera's update is found (the same as the outside views' field of view).
const gt5_setting_def k_orbit_row =
    { "GT5_ORBIT_CAM", GT5_SET_BOOL, GT5_APPLY_LIVE, GT5_PAGE_CAMERA, 0, "",
      "Free look", "自由环顾",
      "Right stick, any view.",
      "右摇杆，任何视角。",
      "1", "", 0, 0, 0, 0, NULL, NULL, 0 };

// <settings-gen menu-rows> made by GT5/scripts/settings_gen.py from GT5/config/settings.toml: change that file, not these lines
// [texlow] Smaller and unfiltered textures, on the Display page. LD_TEX_DETAIL and LD_TEX_FILTER in
// settings.bat, read by both renderers when they make their first sampler (decode_sampler in rsx_live_draw.c,
// vk_aniso_init in rsx_vulkan_backend.c): from the next start.
const gt5_choice k_ch_tex_detail[] = {
    { "",        "Full", "完整", 0 },
    { "half",    "Half", "一半", 0 },
    { "quarter", "Quarter", "四分之一", 0 },
    { "eighth",  "Eighth", "八分之一", 0 },
};
const gt5_choice k_ch_tex_filter[] = {
    { "",      "Smooth", "平滑", 0 },
    { "sharp", "Sharp pixels", "锐利像素", 0 },
};
const gt5_setting_def k_tex_rows[] = {
    { "LD_TEX_DETAIL", GT5_SET_CHOICE, GT5_APPLY_RESTART, GT5_PAGE_DISPLAY, 0, "",
      "Texture detail", "贴图细节",
      NULL,
      NULL,
      NULL, NULL, 0, 0, 0, 0, NULL, k_ch_tex_detail, (int)(sizeof k_ch_tex_detail / sizeof k_ch_tex_detail[0]) },
    { "LD_TEX_FILTER", GT5_SET_CHOICE, GT5_APPLY_RESTART, GT5_PAGE_DISPLAY, 0, "",
      "Texture filtering", "贴图过滤",
      NULL,
      NULL,
      NULL, NULL, 0, 0, 0, 0, NULL, k_ch_tex_filter, (int)(sizeof k_ch_tex_filter / sizeof k_ch_tex_filter[0]) },
};

// [carlod] Car detail: how far away the cars switch to their simpler models, on the Performance page. Not
// in the runtime's settings registry: PS3_CAR_DETAIL in settings.bat, read by gt5_carlod.cpp at once. Shown only when
// the executable has the cars' render calls and level-of-detail numbers it needs.
const gt5_choice k_ch_car_detail[] = {
    { "",    "Original", "原版", 0 },
    { "200", "200 %", NULL, 0 },
    { "140", "140 %", NULL, 0 },
    { "70",  "70 %", NULL, 0 },
    { "50",  "50 %", NULL, 0 },
    { "35",  "35 %", NULL, 0 },
    { "20",  "20 %", NULL, 0 },
    { "10",  "10 %", NULL, 0 },
};
const gt5_setting_def k_car_detail_row = {
    "PS3_CAR_DETAIL", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_PERFORMANCE, 0, "",
    "Car detail", "车辆细节",
    NULL,
    NULL,
    NULL, NULL, 0, 0, 0, 0, NULL, k_ch_car_detail, (int)(sizeof k_ch_car_detail / sizeof k_ch_car_detail[0]) };

// [detail] One setting for how light the game should be: GT5_DETAIL. Nothing in the game reads it: picking a step
// writes the settings in k_detail_keys (the launcher's Performance page does the same with DetailTable, made from the same
// table). "^" = the player's own value stays, unless it is one a step puts there (then it goes back to the game's). A
// step whose settings no longer hold turns into Custom.
const int kDetailSteps = 5;
const char* const k_detail_step[kDetailSteps] = { "", "lighter", "light", "vlight", "1999" };
const struct { const char* key; const char* v[kDetailSteps]; } k_detail_keys[] = {
    { "PS3_CAR_DETAIL",       { "",  "50",       "50",       "35",       "10" } },
    { "PS3_WORLD_DETAIL",     { "",  "",         "50",       "35",       "10" } },
    { "PS3_SHADOW_DIST",      { "",  "",         "75",       "50",       "25" } },
    { "PS3_SHADOW_CASCADES",  { "",  "",         "",         "2",        "1" } },
    { "PS3_LIGHT_SHADOWS",    { "",  "",         "",         "1",        "0" } },
    { "PS3_WORLD_ROUGHEST",   { "",  "",         "",         "",         "1" } },
    { "PS3_NO_CROWD",         { "",  "",         "1",        "1",        "1" } },
    { "PS3_NO_WINDOW_FX",     { "",  "",         "",         "1",        "1" } },
    { "PS3_NO_MIRROR",        { "",  "",         "",         "",         "1" } },
    { "PS3_SHADOW_RATE",      { "",  "",         "",         "",         "" } },
    { "PS3_ENVMAP_RATE",      { "",  "",         "",         "4",        "8" } },
    { "LD_SHADOWS",           { "^", "standard", "standard", "standard", "standard" } },
    { "LD_REFLECTIONS",       { "^", "",         "",         "",         "" } },
    { "PS3_CAR_NO_REFLECT",   { "",  "",         "1",        "1",        "1" } },
    { "PS3_CAR_NO_SHADOW",    { "",  "",         "",         "1",        "1" } },
    { "GT5_SPEED",            { "^", "^",        "^",        "30",       "30" } },
    { "LD_RES_TARGET",        { "^", "^",        "^",        "720",      "240" } },
    { "LD_TEX_DETAIL",        { "",  "",         "",         "half",     "quarter" } },
    { "LD_TEX_FILTER",        { "^", "^",        "^",        "^",        "sharp" } },
    { "GT5_LOOK_PIXELS",      { "^", "^",        "^",        "^",        "240" } },
    { "PS3_DETAIL_DIST",      { "",  "^",        "^",        "^",        "^" } },
    { "PS3_SHADOW_FAR_RATE",  { "",  "^",        "^",        "^",        "^" } },
    { "PS3_NO_INTERIOR",      { "",  "^",        "^",        "^",        "^" } },
    { "PS3_CAR_SHADOW_NEAR",  { "",  "^",        "^",        "^",        "^" } },
    { "PS3_CAR_SHADOW_DIST",  { "",  "^",        "^",        "^",        "^" } },
    { "PS3_CAR_SHADOW_ROUGH", { "",  "^",        "^",        "^",        "^" } },
    { "PS3_DRAW_DIST",        { "",  "^",        "^",        "^",        "^" } },
    { "GT5_HEAVY_TRACKS",     { "",  "^",        "^",        "^",        "^" } },
    { "LD_ANISO",             { "",  "^",        "^",        "^",        "^" } },
};
const gt5_choice k_ch_detail[] = {
    { "",        "Original", "原始", 0 },
    { "lighter", "Lighter", "较轻", 0 },
    { "light",   "Light", "轻", 0 },
    { "vlight",  "Very light", "很轻", 0 },
    { "1999",    "1999", NULL, 0 },
    { "custom",  "Custom", "自定义", 0 },
};
const gt5_setting_def k_detail_row = {
    "GT5_DETAIL", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_PERFORMANCE, 0, "",
    "Detail preset", "细节预设",
    "Sets the rows below and some on Display.",
    "设置下面的各项和“画面”页的部分项。",
    NULL, NULL, 0, 0, 0, 0, NULL, k_ch_detail, (int)(sizeof k_ch_detail / sizeof k_ch_detail[0]) };

// [gov] Automatic detail, under Detail preset. GT5_AUTO_DETAIL in settings.bat, read by gt5_governor.cpp at its next pass.
// Shown only when the executable has a lever it uses and the car's data that tells when the player drives.
const gt5_setting_def k_auto_detail_row = {
    "GT5_AUTO_DETAIL", GT5_SET_BOOL, GT5_APPLY_LIVE, GT5_PAGE_PERFORMANCE, 0, "",
    "Automatic detail", "自动细节",
    "Lowers detail while the PC can't keep up.",
    "电脑跟不上时降低细节。",
    "1", "", 0, 0, 0, 0, NULL, NULL, 0 };

// [bspec-light] 30 fps in B-Spec. GT5_BSPEC_LIGHT in settings.bat, read by gt5_bspeclight.cpp
// at once. Shown only when the executable has the car's data and the race camera that tell a race nobody drives.
const gt5_setting_def k_bspec_light_row = {
    "GT5_BSPEC_LIGHT", GT5_SET_BOOL, GT5_APPLY_LIVE, GT5_PAGE_PERFORMANCE, 0, "",
    "30 fps in B-Spec", "B-Spec 时 30 fps",
    NULL,
    NULL,
    "1", "", 0, 0, 0, 0, NULL, NULL, 0 };

// [cool] Power saving, Menu frame rate and Background power saving. GT5_COOL is read by the
// runtime (gt5_cool_level) and gt5_idlerate.cpp, the other two by gt5_idlerate.cpp, all at once. Menu frame rate is
// shown only when the build has the 30 fps switch (gt5_idlerate_menu_found).
const gt5_choice k_ch_cool[] = {
    { "",  "Off", "关", 0 },
    { "1", "Low", "低", 0 },
    { "2", "Medium", "中", 0 },
    { "3", "High, 30 fps", "高，30 fps", 0 },
};
const gt5_choice k_ch_menu_fps[] = {
    { "",   "Auto", "自动", 0 },
    { "30", "30 fps", "30 fps", 0 },
    { "60", "60 fps", "60 fps", 0 },
};
const gt5_choice k_ch_background[] = {
    { "",  "Auto", "自动", 0 },
    { "1", "On", "开", 0 },
    { "0", "Off", "关", 0 },
};
const gt5_setting_def k_cool_rows[] = {
    { "GT5_COOL", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_PERFORMANCE, 0, "",
      "Power saving", "省电",
      NULL,
      NULL,
      NULL, NULL, 0, 0, 0, 0, NULL, k_ch_cool, (int)(sizeof k_ch_cool / sizeof k_ch_cool[0]) },
    { "GT5_MENU_FPS", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_PERFORMANCE, 0, "",
      "Menu frame rate", "菜单帧率",
      NULL,
      NULL,
      NULL, NULL, 0, 0, 0, 0, NULL, k_ch_menu_fps, (int)(sizeof k_ch_menu_fps / sizeof k_ch_menu_fps[0]) },
    { "GT5_BACKGROUND", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_PERFORMANCE, 0, "",
      "Background power saving", "后台省电",
      NULL,
      NULL,
      NULL, NULL, 0, 0, 0, 0, NULL, k_ch_background, (int)(sizeof k_ch_background / sizeof k_ch_background[0]) },
};

// [world] Track detail: the same percentage for the track's own objects (PS3_WORLD_DETAIL,
// gt5_carlod.cpp, at once). Shown only when the executable has the call it wraps.
const gt5_choice k_ch_world_detail[] = {
    { "",    "Original", "原版", 0 },
    { "200", "200 %", NULL, 0 },
    { "140", "140 %", NULL, 0 },
    { "70",  "70 %", NULL, 0 },
    { "50",  "50 %", NULL, 0 },
    { "35",  "35 %", NULL, 0 },
    { "20",  "20 %", NULL, 0 },
    { "10",  "10 %", NULL, 0 },
};
const gt5_setting_def k_world_detail_row = {
    "PS3_WORLD_DETAIL", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_PERFORMANCE, 0, "",
    "Track detail", "赛道细节",
    NULL,
    NULL,
    NULL, NULL, 0, 0, 0, 0, NULL, k_ch_world_detail, (int)(sizeof k_ch_world_detail / sizeof k_ch_world_detail[0]) };

// [dist] Detail distance: Car detail and Track detail times this (PS3_DETAIL_DIST, gt5_carlod.cpp, at once);
// Automatic: gt5_autoquality.cpp chooses it while a track loads. Shown when the executable has the cars' level-of-detail numbers.
const gt5_choice k_ch_detail_dist[] = {
    { "",     "Original", "原版", 0 },
    { "auto", "Automatic", "自动", 0 },
    { "150",  "150 %", NULL, 0 },
    { "200",  "200 %", NULL, 0 },
    { "300",  "300 %", NULL, 0 },
};
const gt5_setting_def k_detail_dist_row = {
    "PS3_DETAIL_DIST", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_PERFORMANCE, 0, "",
    "Detail distance", "细节距离",
    "Automatic chooses before each race, if there's room.",
    "自动会在每场比赛前按电脑余力选择。",
    NULL, NULL, 0, 0, 0, 0, NULL, k_ch_detail_dist, (int)(sizeof k_ch_detail_dist / sizeof k_ch_detail_dist[0]) };

// [world] The track's shadows and the simplest-models switch (PS3_SHADOW_DIST,
// PS3_SHADOW_CASCADES, PS3_LIGHT_SHADOWS, PS3_WORLD_ROUGHEST; gt5_carlod.cpp, at once). Shown only when the
// executable has the track's per-view call. Shadow layers 0: gt5_envshadow.cpp [off].
const gt5_choice k_ch_shadow_dist[] = {
    { "",   "Original", "原版", 0 },
    { "75", "75 %", NULL, 0 },
    { "50", "50 %", NULL, 0 },
    { "25", "25 %", NULL, 0 },
    { "10", "10 %", NULL, 0 },
};
const gt5_choice k_ch_shadow_layers[] = {
    { "",  "Original", "原版", 0 },
    { "2", "2", NULL, 0 },
    { "1", "1", NULL, 0 },
    { "0", "Off", "关", 0 },
};
const gt5_choice k_ch_light_shadows[] = {
    { "",  "Original", "原版", 0 },
    { "1", "One lamp", "一盏灯", 0 },
    { "0", "None", "无", 0 },
};
const gt5_setting_def k_world_rows[] = {
    { "PS3_SHADOW_DIST", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_PERFORMANCE, 0, "",
      "Shadow distance", "阴影距离",
      NULL,
      NULL,
      NULL, NULL, 0, 0, 0, 0, NULL, k_ch_shadow_dist, (int)(sizeof k_ch_shadow_dist / sizeof k_ch_shadow_dist[0]) },
    { "PS3_SHADOW_CASCADES", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_PERFORMANCE, 0, "",
      "Shadow layers", "阴影层数",
      NULL,
      NULL,
      NULL, NULL, 0, 0, 0, 0, NULL, k_ch_shadow_layers, (int)(sizeof k_ch_shadow_layers / sizeof k_ch_shadow_layers[0]) },
    { "PS3_WORLD_ROUGHEST", GT5_SET_BOOL, GT5_APPLY_LIVE, GT5_PAGE_PERFORMANCE, 0, "",
      "Simplest models", "最简模型",
      NULL,
      NULL,
      "1", "", 0, 0, 0, 0, NULL, NULL, 0 },
    { "PS3_LIGHT_SHADOWS", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_PERFORMANCE, 0, "",
      "Lamp shadows", "灯光阴影",
      NULL,
      NULL,
      NULL, NULL, 0, 0, 0, 0, NULL, k_ch_light_shadows, (int)(sizeof k_ch_light_shadows / sizeof k_ch_light_shadows[0]) },
};

// [race] Fewer cars a race (PS3_RACE_CARS, gt5_racecars.cpp: from the next race), the mirror pass
// (PS3_NO_MIRROR, gt5_mirror.cpp), the spectators and the car windows' effect (PS3_NO_CROWD, PS3_NO_WINDOW_FX,
// gt5_carlod.cpp): at once. The last three are shown only when the executable has the call they switch.
const gt5_choice k_ch_race_cars[] = {
    { "",   "Original", "原版", 0 },
    { "12", "12", NULL, 0 },
    { "8",  "8", NULL, 0 },
    { "6",  "6", NULL, 0 },
    { "4",  "4", NULL, 0 },
};
const gt5_setting_def k_race_rows[] = {
    { "PS3_RACE_CARS", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_PERFORMANCE, 0, "",
      "Cars in a race", "比赛车辆数",
      "From the next race.",
      "下一场比赛起生效。",
      NULL, NULL, 0, 0, 0, 0, NULL, k_ch_race_cars, (int)(sizeof k_ch_race_cars / sizeof k_ch_race_cars[0]) },
    { "PS3_NO_MIRROR", GT5_SET_BOOL, GT5_APPLY_LIVE, GT5_PAGE_PERFORMANCE, 0, "",
      "No rear-view mirror", "无后视镜",
      NULL,
      NULL,
      "1", "", 0, 0, 0, 0, NULL, NULL, 0 },
    { "PS3_NO_CROWD", GT5_SET_BOOL, GT5_APPLY_LIVE, GT5_PAGE_PERFORMANCE, 0, "",
      "No spectators", "无观众",
      NULL,
      NULL,
      "1", "", 0, 0, 0, 0, NULL, NULL, 0 },
    { "PS3_NO_WINDOW_FX", GT5_SET_BOOL, GT5_APPLY_LIVE, GT5_PAGE_PERFORMANCE, 0, "",
      "No rain or dirt on glass", "车窗无雨滴和污渍",
      NULL,
      NULL,
      "1", "", 0, 0, 0, 0, NULL, NULL, 0 },
};

// [rates] The sun shadow map and the cars' reflection cube at most 60/N times a second (PS3_SHADOW_RATE,
// PS3_ENVMAP_RATE, gt5_envshadow.cpp: at once), and car interiors not loaded (PS3_NO_INTERIOR, gt5_racecars.cpp:
// from the next race). Each is shown only when the executable has what it switches.
const gt5_choice k_ch_redraw[] = {
    { "",  "Every frame", "每帧", 0 },
    { "2", "30 per second", "每秒 30 次", 0 },
    { "4", "15 per second", "每秒 15 次", 0 },
    { "8", "8 per second", "每秒 8 次", 0 },
};
const gt5_setting_def k_rate_rows[] = {
    { "PS3_SHADOW_RATE", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_PERFORMANCE, 0, "",
      "Shadow draw rate", "阴影绘制频率",
      "Lower can make shadows flicker.",
      "较低时阴影可能闪烁。",
      NULL, NULL, 0, 0, 0, 0, NULL, k_ch_redraw, (int)(sizeof k_ch_redraw / sizeof k_ch_redraw[0]) },
    { "PS3_ENVMAP_RATE", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_PERFORMANCE, 0, "",
      "Reflection draw rate", "反射绘制频率",
      NULL,
      NULL,
      NULL, NULL, 0, 0, 0, 0, NULL, k_ch_redraw, (int)(sizeof k_ch_redraw / sizeof k_ch_redraw[0]) },
    { "PS3_NO_INTERIOR", GT5_SET_BOOL, GT5_APPLY_LIVE, GT5_PAGE_PERFORMANCE, 0, "",
      "No car interiors", "不加载车内饰",
      "The cockpit view may be empty.",
      "车内视角可能为空。",
      "1", "", 0, 0, 0, 0, NULL, NULL, 0 },
};

// [carpass] The cars left out of the shadow and the reflection pass. PS3_CAR_NO_SHADOW and
// PS3_CAR_NO_REFLECT in settings.bat, read by gt5_carlod.cpp at once. Each is shown only when the executable has
// the render call it switches.
const gt5_setting_def k_car_pass_rows[] = {
    { "PS3_CAR_NO_SHADOW", GT5_SET_BOOL, GT5_APPLY_LIVE, GT5_PAGE_PERFORMANCE, 0, "",
      "No car shadows", "车辆无阴影",
      NULL,
      NULL,
      "1", "", 0, 0, 0, 0, NULL, NULL, 0 },
    { "PS3_CAR_NO_REFLECT", GT5_SET_BOOL, GT5_APPLY_LIVE, GT5_PAGE_PERFORMANCE, 0, "",
      "No cars in reflections", "反射中不显示车辆",
      NULL,
      NULL,
      "1", "", 0, 0, 0, 0, NULL, NULL, 0 },
};

// [near] Which cars cast shadows (PS3_CAR_SHADOW_NEAR, PS3_CAR_SHADOW_DIST;
// gt5_carshadow.cpp through gt5_carlod.cpp, at once). Shown only when the executable has what it reads.
const gt5_choice k_ch_car_shadow_near[] = {
    { "",  "All cars", "所有车辆", 0 },
    { "5", "You + 5 nearest", "你和最近 5 辆", 0 },
    { "3", "You + 3 nearest", "你和最近 3 辆", 0 },
    { "1", "You + nearest", "你和最近 1 辆", 0 },
    { "0", "Only you", "仅你的车", 0 },
};
const gt5_choice k_ch_car_shadow_dist[] = {
    { "",   "Unlimited", "不限", 0 },
    { "80", "80 m", NULL, 0 },
    { "50", "50 m", NULL, 0 },
    { "30", "30 m", NULL, 0 },
    { "15", "15 m", NULL, 0 },
};
const gt5_setting_def k_car_shadow_rows[] = {
    { "PS3_CAR_SHADOW_NEAR", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_PERFORMANCE, 0, "",
      "Car shadows", "车辆阴影",
      NULL,
      NULL,
      NULL, NULL, 0, 0, 0, 0, NULL, k_ch_car_shadow_near, (int)(sizeof k_ch_car_shadow_near / sizeof k_ch_car_shadow_near[0]) },
    { "PS3_CAR_SHADOW_DIST", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_PERFORMANCE, 0, "",
      "Car shadow distance", "车辆阴影距离",
      NULL,
      NULL,
      NULL, NULL, 0, 0, 0, 0, NULL, k_ch_car_shadow_dist, (int)(sizeof k_ch_car_shadow_dist / sizeof k_ch_car_shadow_dist[0]) },
};

// [rough] The cars' simplest models in the shadow pass only (PS3_CAR_SHADOW_ROUGH, gt5_carlod.cpp: at once). Shown
// only when the executable has the shadow call and the game's roughest-level bit.
const gt5_setting_def k_car_rough_row = {
    "PS3_CAR_SHADOW_ROUGH", GT5_SET_BOOL, GT5_APPLY_LIVE, GT5_PAGE_PERFORMANCE, 0, "",
    "Simple car shadows", "简化车辆阴影",
    NULL,
    NULL,
    "1", "", 0, 0, 0, 0, NULL, NULL, 0 };

// [far] The sun shadow layers away from the camera redrawn on every nth frame only, in turn (PS3_SHADOW_FAR_RATE,
// gt5_envshadow.cpp: at once). Shown only when the build has the layer loop's hook for this executable.
const gt5_choice k_ch_far_redraw[] = {
    { "",  "Every frame", "每帧", 0 },
    { "2", "Every 2nd frame", "每 2 帧", 0 },
    { "3", "Every 3rd frame", "每 3 帧", 0 },
    { "4", "Every 4th frame", "每 4 帧", 0 },
};
const gt5_setting_def k_far_rate_row = {
    "PS3_SHADOW_FAR_RATE", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_PERFORMANCE, 0, "",
    "Far shadow draw rate", "远处阴影绘制频率",
    NULL,
    NULL,
    NULL, NULL, 0, 0, 0, 0, NULL, k_ch_far_redraw, (int)(sizeof k_ch_far_redraw / sizeof k_ch_far_redraw[0]) };
// </settings-gen menu-rows>

int detail_step_of(const char* v)
{
    for (int i = 0; i < kDetailSteps; i++) if (!strcmp(v, k_detail_step[i])) return i;
    return -1;
}
// A key's stored value as the table writes it ("1080" is the Resolution's own "", "100" Detail distance's: until test
// build 65 its "" was Automatic).
void detail_stored(const char* key, char* out, size_t n)
{
    gt5_setting_stored(key, out, n);
    if (!strcmp(key, "LD_RES_TARGET") && !strcmp(out, "1080")) out[0] = 0;
    if (!strcmp(key, "PS3_DETAIL_DIST") && !strcmp(out, "100")) out[0] = 0;
    if (!strcmp(key, "LD_REFLECTIONS") && !_stricmp(out, "auto")) out[0] = 0;   // Automatic, as unset (its own value till 23 Dec)
}
// Is `cur` a value some step puts into this key?
template <typename Row>
bool detail_ladder_value(const Row& r, const char* cur)
{
    for (int i = 0; i < kDetailSteps; i++)
        if (r.v[i][0] && strcmp(r.v[i], "^") && !strcmp(r.v[i], cur)) return true;
    return false;
}
bool detail_holds(int step)
{
    for (const auto& r : k_detail_keys) {
        char cur[32];
        detail_stored(r.key, cur, sizeof cur);
        if (!strcmp(r.v[step], "^")) { if (detail_ladder_value(r, cur)) return false; }
        else if (strcmp(cur, r.v[step])) return false;
    }
    return true;
}
void detail_apply(int step)
{
    for (const auto& r : k_detail_keys) {
        char cur[32];
        detail_stored(r.key, cur, sizeof cur);
        if (!strcmp(r.v[step], "^")) { if (detail_ladder_value(r, cur)) gt5_setting_set(r.key, ""); }
        else if (strcmp(cur, r.v[step])) gt5_setting_set(r.key, r.v[step]);
    }
    // Very light and 1999 go without SMAA (the launcher's DetailApply does the same); DLSS and FSR stay.
    char aa[32];
    gt5_setting_stored("LD_AA", aa, sizeof aa);
    if (step >= 3 && !_stricmp(aa, "smaa")) gt5_setting_set("LD_AA", "");
}
// On the Performance page, before its rows: a step just picked is written out; a step that no longer holds
// (a row was changed by hand, here or in the launcher) becomes Custom.
void detail_follow()
{
    static char seen[16];
    static bool have;
    char cur[16];
    gt5_setting_stored("GT5_DETAIL", cur, sizeof cur);
    if (have && strcmp(cur, seen)) {
        const int st = detail_step_of(cur);
        if (st >= 0) detail_apply(st);
    }
    const int st = detail_step_of(cur);
    if (st >= 0 && !detail_holds(st)) { gt5_setting_set("GT5_DETAIL", "custom"); snprintf(cur, sizeof cur, "custom"); }
    snprintf(seen, sizeof seen, "%s", cur);
    have = true;
}

// [csteady] The cockpit view's head movement and level horizon, under its seat height on the Camera page.
// Not in the settings registry: PS3_COCKPIT_HEAD and PS3_COCKPIT_LEVEL in settings.bat, read by
// gt5_cockpit.cpp at once. Shown only when the executable has the in-car camera they need.
const gt5_choice k_ch_cockpit_head[] = {    /* (launcher) chead */
    { "",   "Original", "原版", 0 },
    { "75", "75 %", NULL, 0 }, { "50", "50 %", NULL, 0 }, { "25", "25 %", NULL, 0 },
    { "0",  "None", "无", 0 },
};
const gt5_choice k_ch_cockpit_look[] = {    /* (launcher) clook */
    { "",   "Off", "关", 0 },
    { "10", "10°", NULL, 0 }, { "20", "20°", NULL, 0 }, { "30", "30°", NULL, 0 }, { "45", "45°", NULL, 0 },
    { "60", "60°", NULL, 0 },
};
const gt5_choice k_ch_headtrack[] = {       /* (launcher) htrack */
    { "",  "Off", "关", 0 },
    { "1", "This PC", "本机", 0 },
    { "2", "This PC and network", "本机和网络", 0 },
};
const gt5_setting_def k_cockpit_steady_rows[] = {
    { "PS3_COCKPIT_HEAD", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_CAMERA, 0, "",
      "Head movement", "头部晃动",
      NULL,
      NULL,
      NULL, NULL, 0, 0, 0, 0, NULL, k_ch_cockpit_head, (int)(sizeof k_ch_cockpit_head / sizeof k_ch_cockpit_head[0]) },
    { "PS3_COCKPIT_LEVEL", GT5_SET_BOOL, GT5_APPLY_LIVE, GT5_PAGE_CAMERA, 0, "",
      "Level horizon", "保持地平线水平",
      NULL,
      NULL,
      "1", "", 0, 0, 0, 0, NULL, NULL, 0 },
    { "PS3_COCKPIT_LOOK", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_CAMERA, 0, "",
      "Look into turns", "转弯时看向弯道",
      NULL,
      NULL,
      NULL, NULL, 0, 0, 0, 0, NULL, k_ch_cockpit_look, (int)(sizeof k_ch_cockpit_look / sizeof k_ch_cockpit_look[0]) },
    // [headtrack] gt5_headtrack.cpp: PS3_HEADTRACK in settings.bat, read at once.
    { "PS3_HEADTRACK", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_CAMERA, 0, "",
      "Head tracking", "头部追踪",
      "Needs OpenTrack, output \"UDP over network\".",
      "需要 OpenTrack，输出为 “UDP over network”。",
      NULL, NULL, 0, 0, 0, 0, NULL, k_ch_headtrack, (int)(sizeof k_ch_headtrack / sizeof k_ch_headtrack[0]) },
};

// The launcher's colours (GT5Launcher.cs, class Look), so the two look like one program.
const ImVec4 kBg(14 / 255.f, 16 / 255.f, 22 / 255.f, 0.97f);
const ImVec4 kPanel(24 / 255.f, 27 / 255.f, 36 / 255.f, 1.0f);
const ImVec4 kNav(19 / 255.f, 21 / 255.f, 29 / 255.f, 1.0f);
const ImVec4 kNavHot(34 / 255.f, 38 / 255.f, 50 / 255.f, 1.0f);
const ImVec4 kText(232 / 255.f, 234 / 255.f, 240 / 255.f, 1.0f);
const ImVec4 kDim(150 / 255.f, 156 / 255.f, 172 / 255.f, 1.0f);
const ImVec4 kAccent(214 / 255.f, 32 / 255.f, 40 / 255.f, 1.0f);
const ImVec4 kAccentHot(236 / 255.f, 56 / 255.f, 62 / 255.f, 1.0f);
const ImVec4 kBlue(64 / 255.f, 140 / 255.f, 230 / 255.f, 1.0f);
const ImVec4 kLine(44 / 255.f, 48 / 255.f, 62 / 255.f, 1.0f);
const ImVec4 kLive(110 / 255.f, 205 / 255.f, 130 / 255.f, 1.0f);
const ImVec4 kNext(240 / 255.f, 180 / 255.f, 70 / 255.f, 1.0f);
const ImVec4 kRowHot(1.0f, 1.0f, 1.0f, 0.045f);      // the row with the focus, behind its label and value
const ImVec4 kRowLine(44 / 255.f, 48 / 255.f, 62 / 255.f, 0.55f);

// Languages other than English and Chinese: the English text looked up in gt5_lang_data.h (GT5/lang/<code>.txt,
// the launcher has the same). A text with no translation shows in English.
const char* TR(const char* en)
{
    static const gt5_lang_table* built = nullptr;
    static std::unordered_map<std::string, const char*> map;
    if (!ui.lang || !en || !*en) return en;
    if (built != ui.lang) {
        map.clear();
        for (const gt5_lang_pair* p = ui.lang->pairs; p->en; p++) map.emplace(p->en, p->tr);
        built = ui.lang;
    }
    const auto it = map.find(en);
    return it == map.end() ? en : it->second;
}
const char* T(const char* en, const char* zh) { return ui.zh && zh ? zh : TR(en); }
// The runtime's own rows whose name there (gt5_settings_table.h) is not the launcher's.
const char* own_label(const char* key)
{
    return !strcmp(key, "LD_SHADOWS") ? T("Shadow quality", "阴影质量")
         : !strcmp(key, "LD_REFLECTIONS") ? T("Reflection quality", "反射质量")
         : !strcmp(key, "GT5_LAUNCH_WINDOW") ? T("Window mode", "窗口模式")
         : !strcmp(key, "PS3_ASPECT") ? T("Aspect ratio", "宽高比")
         : !strcmp(key, "PAD_BACKGROUND") ? T("Controller in background", "后台使用手柄")
         : !strcmp(key, "PAD_RUMBLE_BOTH") ? T("Vibration on both sides", "两侧振动") : nullptr;
}
const char* label_of(const gt5_setting_def* d)
{
    const char* own = own_label(d->key);
    return own ? own : ui.zh && d->label_zh ? d->label_zh : TR(d->label_en);
}
const char* help_of(const gt5_setting_def* d) { return ui.zh && d->help_zh ? d->help_zh : TR(d->help_en); }
// Frame rate 60 with the mod "Unlock FPS" on: the game is not held at 60 (#195).
bool fps_unlocked()
{
    static const char* const e = getenv("GT5_MOD_RPCS3_UNLOCK_FPS");
    return e && e[0] == '1';
}
const char* choice_label(const gt5_choice* c)
{
    if (!c->value[0] && !strcmp(c->label_en, "60 fps") && fps_unlocked()) return T("Unlocked (mod)", "不限（模组）");
    return ui.zh && c->label_zh ? c->label_zh : TR(c->label_en);
}

const char* page_name(int p)
{
    switch (p) {
    case GT5_PAGE_DISPLAY: return T("Display", "画面");                 // (launcher) nav.*
    case GT5_PAGE_PERFORMANCE: return T("Performance", "性能");
    case GT5_PAGE_CAMERA: return T("Camera", "视角");
    case GT5_PAGE_CONTROLS: return T("Controls", "操控");
    case GT5_PAGE_GAME: return T("Game", "游戏");
    case GT5_PAGE_SOUND: return T("Sound", "声音");
    default: return T("About", "关于");
    }
}

// The page list's order, the launcher's (the ids are the runtime's, and Camera the menu's own: gt5_menu_internal.h).
const int k_page_order[GT5_MENU_PAGES] = { GT5_PAGE_DISPLAY, GT5_PAGE_PERFORMANCE, GT5_PAGE_CAMERA, GT5_PAGE_CONTROLS,
                                           GT5_PAGE_GAME, GT5_PAGE_SOUND, GT5_PAGE_ABOUT };

const char* row_idle_reason(const char* key);
// [hudlay] the Game page's race display rows (gt5_hud_edit_ui.h)
bool hudlay_theme_row(float width, bool* focused, bool* hovered);
bool hudlay_layout_row(float width, bool* focused, bool* hovered);

// Is there a row for this setting now? Not for one the launcher keeps for itself, one that is part of another row
// (GT5_SF_NO_ROW), one the renderer in use does nothing with (gt5_setting_hide), one the renderer didn't enable
// (GT5_SF_NEEDS_HOST), or one another setting leaves idle (row_idle_reason).
bool has_row(const gt5_setting_def* d)
{
    if (d->page == GT5_PAGE_NONE || (d->flags & GT5_SF_NO_ROW)) return false;
    const unsigned flags = gt5_setting_flags(d->key);
    if (flags & GT5_SF_HIDDEN) return false;
    if ((flags & GT5_SF_NEEDS_HOST) && !(flags & GT5_SF_ENABLED)) return false;
    return row_idle_reason(d->key) == nullptr;
}

float S(float v) { return v * ui.scale; }
float base_px() { return ImGui::GetStyle().FontSizeBase; }
// The three text sizes besides the body's: help under the page, and the small one (a row's status,
// the keys at the bottom, the corner readout). Nothing is smaller than 0.82 of the body text.
float help_px() { return base_px() * 0.9f; }
float small_px() { return base_px() * 0.82f; }
float clampf(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }

void rect_out(float* out, const ImVec2& a, const ImVec2& b) { out[0] = a.x; out[1] = a.y; out[2] = b.x; out[3] = b.y; }

// The text as it fits in max_w at the current size: cut after a whole character, with "…". A value
// that doesn't fit its box is shortened rather than cut through a letter; the list itself shows it whole.
const char* fit_text(const char* text, float max_w, char* buf, size_t cap)
{
    if (!text || max_w <= 0.0f || ImGui::CalcTextSize(text).x <= max_w) return text;
    static const char ell[] = "\xE2\x80\xA6";
    const float room = max_w - ImGui::CalcTextSize(ell).x;
    const char* end = text + strlen(text);
    const char* p = text;
    size_t keep = 0;
    while (p < end) {
        unsigned int c = 0;
        const int n = ImTextCharFromUtf8(&c, p, end);
        if (n <= 0 || ImGui::CalcTextSize(text, p + n).x > room) break;
        p += n;
        if (c != ' ' && c != '(' && c != 0x3000 && c != 0xFF08) keep = (size_t)(p - text);
    }
    if (keep + sizeof ell > cap) keep = cap > sizeof ell ? cap - sizeof ell : 0;
    snprintf(buf, cap, "%.*s%s", (int)keep, text, ell);
    return buf;
}

// Left / right on the focused row: -1, +1 or 0. Taken away from Dear ImGui's own navigation, which
// would leave the row for whatever is beside it.
int step_keys()
{
    int dir = 0;
    if (ImGui::IsKeyPressed(ImGuiKey_LeftArrow, true) || ImGui::IsKeyPressed(ImGuiKey_GamepadDpadLeft, true)) dir = -1;
    if (ImGui::IsKeyPressed(ImGuiKey_RightArrow, true) || ImGui::IsKeyPressed(ImGuiKey_GamepadDpadRight, true)) dir = 1;
    if (dir) ImGui::NavMoveRequestCancel();
    return dir;
}

void changed() { note_changed(); }

// The two map screens' keys (the settings' help is in the registry).
const char* help_keys() { return T("Enter: set. Insert or Square: add. Delete or Triangle: clear.", "Enter：设置。Insert 或 □：添加。Delete 或 △：清除。"); }
const char* help_wheel()
{
    return T("Enter: set. Insert or Square: none (pedal: reverse). Delete or Triangle: default.",
             "Enter：设置。Insert 或 □：无（踏板：反向）。Delete 或 △：默认。");
}

// The focused item, for the tests.
void note_focus(const char* key)
{
    rect_out(ui.tv.focus, ImGui::GetItemRectMin(), ImGui::GetItemRectMax());
    snprintf(ui.tv.focus_key, sizeof ui.tv.focus_key, "%s", key ? key : "");
}

// A row that has just taken the focus is scrolled wholly into view (Dear ImGui shows the widget; in a
// narrow window the label sits above it). Once per change of focus, so the right stick can still scroll.
void show_whole_row(const char* id, const ImVec2& a, const ImVec2& b)
{
    if (!ui.keyboard_last || !strcmp(ui.scrolled_to, id)) return;
    snprintf(ui.scrolled_to, sizeof ui.scrolled_to, "%s", id);
    ImGuiWindow* w = ImGui::GetCurrentWindow();
    if (a.y < w->InnerRect.Min.y || b.y > w->InnerRect.Max.y)
        ImGui::ScrollToRect(w, ImRect(a, b), ImGuiScrollFlags_KeepVisibleEdgeY);
}

// ---- one row ------------------------------------------------------------------------------------------

struct RowState { bool first = true; bool any_focus = false; int count = 0; };
RowState g_rows;
int  g_scroll_restore = 0;      // [scrollmem] frames left that give the page area its remembered place again

// [mousetip] A row's help for the mouse: a tooltip after the pointer has rested on the row's control for half a
// second. It floats and takes no clicks, so nothing under the pointer moves.
char  g_tip_key[64] = "";
int   g_tip_frame = -10;
float g_tip_time = 0.0f;
void mouse_help_tip(const char* key, const char* text)
{
    const int f = ImGui::GetFrameCount();
    if (g_tip_frame != f - 1 || strcmp(g_tip_key, key)) { snprintf(g_tip_key, sizeof g_tip_key, "%s", key); g_tip_time = 0.0f; }
    g_tip_frame = f;
    g_tip_time += ImGui::GetIO().DeltaTime;
    if (g_tip_time < 0.5f || !text || !*text) return;
    ImGui::PushFont(nullptr, help_px());
    if (ImGui::BeginTooltip()) {
        ImGui::PushTextWrapPos(S(460));
        ImGui::TextUnformatted(text);
        ImGui::PopTextWrapPos();
        ImGui::EndTooltip();
    }
    ImGui::PopFont();
}
bool g_show_heading = true;     // room for the page's name above its rows

// How a page's rows are laid out, from its width: the label on the left and the value beside it, or
// in a narrow window the value under its label, the full width.
struct RowLayout { bool stacked = false; float full = 0, label_w = 0, widget_w = 0; };
RowLayout g_row;

void plan_rows()
{
    const float full = ImGui::GetContentRegionAvail().x, b = base_px();
    g_row.full = full;
    g_row.stacked = full < b * 24.0f;
    if (g_row.stacked) { g_row.label_w = g_row.widget_w = full; }
    else {
        g_row.label_w = floorf(clampf(full * 0.44f, b * 11.0f, b * 21.0f));
        g_row.widget_w = full - g_row.label_w;
        if (g_row.widget_w > b * 24.0f) g_row.widget_w = b * 24.0f;
    }
    ui.tv.stacked = g_row.stacked;
}

// The focus goes to the widget that comes next when this row was asked for. True when it does (a slider
// then takes the focus without turning into a text box: see the slider in setting_row).
bool take_focus_if_asked(const char* key)
{
    const bool by_key = ui.focus_key[0] && key && !strcmp(ui.focus_key, key);
    const bool asked = by_key || (ui.focus_content && g_rows.first && !ui.focus_key[0]);
    if (asked) {
        ImGui::SetKeyboardFocusHere();
        ui.focus_content = false;
        ui.focus_key[0] = 0;
    }
    g_rows.first = false;
    return asked;
}

// A switch: Enter/Cross/click turns it over, Left is off, Right is on.
bool toggle(bool* v, bool* focused, bool* hovered)
{
    const float h = ImGui::GetFrameHeight(), w = h * 1.9f, r = h * 0.5f;
    const ImVec2 p = ImGui::GetCursorScreenPos();
    bool pressed = ImGui::InvisibleButton("##t", ImVec2(w, h), ImGuiButtonFlags_EnableNav);
    *focused = ImGui::IsItemFocused();
    *hovered = ImGui::IsItemHovered();
    if (*focused) { const int dir = step_keys(); if (dir && (dir > 0) != *v) pressed = true; }
    if (pressed) *v = !*v;
    const ImVec2 bmin = ImGui::GetItemRectMin(), bmax = ImGui::GetItemRectMax();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), ImGui::GetColorU32(*v ? kAccent : (*hovered ? kNavHot : kPanel)), r);
    dl->AddCircleFilled(ImVec2(p.x + (*v ? w - r : r), p.y + r), r - S(4), ImGui::GetColorU32(*v ? kText : kDim));
    ImGui::SameLine();
    ImGui::AlignTextToFramePadding();
    ImGui::TextColored(*v ? kText : kDim, "%s", *v ? T("On", "开") : T("Off", "关"));   // (launcher) on / off
    // the switch is the row's item (for the focus and the tests), not the word beside it
    ImGui::GetCurrentContext()->LastItemData.Rect = ImRect(bmin, bmax);
    return pressed;
}

// A list of choices. Left/Right step through the ones this build can do; Enter/Cross opens the list.
// Returns the index picked, or -1. why (optional) gives the reason a choice is greyed out; without one
// the choice is one this version can't do yet.
int choice_box(const char* preview, int count, int cur, const char* (*label)(int, void*), bool (*available)(int, void*), void* user,
               bool* focused, bool* hovered, float width, const char* (*why)(int, void*) = nullptr)
{
    int picked = -1;
    char shown[320];
    const float room = width - ImGui::GetFrameHeight() - ImGui::GetStyle().FramePadding.x * 2.0f;
    // The open list: up to 20 choices, but never more than seven tenths of the window's height (it
    // scrolls), so a long one stays inside a small window.
    const ImGuiStyle& st = ImGui::GetStyle();
    float list_h = (ImGui::GetFontSize() + st.ItemSpacing.y) * 20.0f - st.ItemSpacing.y + st.WindowPadding.y * 2.0f;
    if (list_h > ImGui::GetIO().DisplaySize.y * 0.7f) list_h = floorf(ImGui::GetIO().DisplaySize.y * 0.7f);
    ImGui::SetNextWindowSizeConstraints(ImVec2(0.0f, 0.0f), ImVec2(FLT_MAX, list_h));
    const bool open = ImGui::BeginCombo("##v", fit_text(preview, room, shown, sizeof shown), 0);
    *focused = ImGui::IsItemFocused();
    *hovered = ImGui::IsItemHovered();
    if (open) {
        for (int i = 0; i < count; i++) {
            // A choice that can't be used on this PC right now is simply not in the list: no greyed entries, no
            // reasons to read. (The current value is always listed, so an old setting still shows.)
            if (!available(i, user) && i != cur) continue;
            if (ImGui::Selectable(label(i, user), i == cur)) picked = i;
            if (i == cur) ImGui::SetItemDefaultFocus();
        }
        ImGui::EndCombo();
    } else if (*focused) {
        const int dir = step_keys();
        for (int i = cur + dir; dir && i >= 0 && i < count; i += dir)
            if (available(i, user)) { picked = i; break; }
        if (dir && cur < 0 && count > 0 && available(0, user)) picked = 0;
    }
    return picked;
}

struct DefChoices { const gt5_setting_def* d; };
const char* def_choice_label(int i, void* u) { return choice_label(&((DefChoices*)u)->d->choices[i]); }
bool def_choice_ok(int i, void* u) { return !(gt5_setting_choice_flags(((DefChoices*)u)->d->key, i) & GT5_CF_UNAVAILABLE); }
// What the renderer said about a greyed choice ("not added yet: launcher, Display, Frame generation").
const char* def_choice_why(int i, void* u)
{
    static char note[128];
    return gt5_setting_choice_note_of(((DefChoices*)u)->d->key, i, note, sizeof note) ? note : nullptr;
}

// Frame generation: one switch (LD_FRAMEGEN; on also sets the multiplier to 2x when it has none), the
// "Generator" row (LD_FG_METHOD, empty = automatic) and the "Multiplier" row (LD_FRAMEGEN_MULT).
bool fg_is_on()
{
    char v[24];
    gt5_setting_stored("LD_FRAMEGEN", v, sizeof v);
    return (v[0] && strcmp(v, "0") && _stricmp(v, "off") && _stricmp(v, "no")) || gt5_setting_int("LD_FRAMEGEN_MULT", 1) >= 2;
}
// AMD's and NVIDIA's generators make one frame between two: 2x. True when one of them is named, or is
// the one the automatic choice is running right now (the renderer's state line starts with its name).
bool fg_one_frame()
{
    char m[16];
    gt5_setting_stored("LD_FG_METHOD", m, sizeof m);
    if (!_stricmp(m, "fsr") || !_stricmp(m, "dlss")) return true;
    if (m[0]) return false;
    gt5_menu_stats st;
    return stats_get(&st) && (!strncmp(st.fg_state, "NVIDIA", 6) || !strncmp(st.fg_state, "AMD", 3));
}
const char* fg_label(int i, void*) { return i == 2 ? T("Only in replays", "仅回放") : i ? T("On", "开") : T("Off", "关"); }
// [replayfg] the row's choice: 0 off, 1 on, 2 only while a replay is on (LD_FRAMEGEN=replay)
int fg_choice() { return !fg_is_on() ? 0 : gt5_setting_is("LD_FRAMEGEN", "replay") ? 2 : 1; }
bool fg_ok(int, void*) { return true; }

// [radar] The radar's size and place on the picture, for drawing it (ui_build_radar) and for the Position row (the own
// place starts where the radar is). size: percent / 100. pos: 0 left, 1 right, 2 bottom middle, 3 top middle, 4 the
// own place, x and y its middle in percent of the picture, kept so that the whole radar stays on it. Top middle is
// under the game's lap time (20-24 % down; the lap time difference box is at 20 %) and above the cars, where Le Mans
// Ultimate has it: at the very top a Large radar covered that lap time.
float radar_radius(float size)
{
    const ImGuiIO& io = ImGui::GetIO();
    return floorf(fminf(S(84) * size, fminf(io.DisplaySize.x, io.DisplaySize.y) * 0.3f));
}
ImVec2 radar_centre(float W, float H, float R, int pos, float x, float y)
{
    const float m = S(24);
    if (pos == 4) return ImVec2(clampf(floorf(W * x / 100.0f), R, fmaxf(R, W - R)), clampf(floorf(H * y / 100.0f), R, fmaxf(R, H - R)));
    return pos == 1 ? ImVec2(floorf(W - m - R), floorf(H * 0.56f))
         : pos == 2 ? ImVec2(floorf(W * 0.5f), floorf(H - m - R))
         : pos == 3 ? ImVec2(floorf(W * 0.5f), floorf(H * 0.25f + R))
                    : ImVec2(floorf(m + R), floorf(H * 0.56f));
}
// X and Y both set (gt5_menu.cpp: they win over the Position row), or the own place picked there.
bool radar_xy_set() { return gt5_setting_float("GT5_HUD_RADAR_X", -1.0) >= 0.0 && gt5_setting_float("GT5_HUD_RADAR_Y", -1.0) >= 0.0; }
bool radar_own_place() { return radar_xy_set() || gt5_setting_is("GT5_HUD_RADAR_POS", "custom"); }
// A place picked on the Position row (from: the one shown before). One of the four: X and Y go, or they would still
// win over it. The own place: it starts where the radar was, unless X and Y are both set already.
void radar_pos_picked(const char* from, const char* to)
{
    if (_stricmp(to, "custom")) {
        gt5_setting_set("GT5_HUD_RADAR_X", "");
        gt5_setting_set("GT5_HUD_RADAR_Y", "");
        return;
    }
    if (radar_xy_set()) return;
    const ImGuiIO& io = ImGui::GetIO();
    const float W = io.DisplaySize.x, H = io.DisplaySize.y;
    if (W <= 0.0f || H <= 0.0f) return;
    const double z = gt5_setting_float("GT5_HUD_RADAR_SIZE", 100.0);
    const float R = radar_radius(z == z ? (float)(z < 50.0 ? 50.0 : z > 200.0 ? 200.0 : z) / 100.0f : 1.0f);
    const int pos = !_stricmp(from, "right") ? 1 : !_stricmp(from, "bottom") ? 2 : !_stricmp(from, "top") ? 3 : 0;
    const ImVec2 c = radar_centre(W, H, R, pos, 50.0f, 50.0f);
    gt5_setting_set_number("GT5_HUD_RADAR_X", floor(c.x / W * 100.0 + 0.5));
    gt5_setting_set_number("GT5_HUD_RADAR_Y", floor(c.y / H * 100.0 + 0.5));
}

// A row that only means something while another setting has a certain value is shown greyed out, with
// its value and the reason, and can't be changed: the DLSS model with no DLSS mode picked, the window's
// size outside window mode, mouse steering's numbers with mouse steering off. Returns the reason, or
// nullptr when the row is in use.
// [hdr] HDR is in force this run: asked for at start, the renderer has the rows (DirectX 12) and did not grey "On"
// (it greys it when the screen had no Windows HDR at start or when HDR could not be turned on).
bool hdr_in_force()
{
    char v[8];
    gt5_setting_boot("LD_HDR", v, sizeof v);
    if (strcmp(v, "1") || !(gt5_setting_flags("LD_HDR") & GT5_SF_ENABLED)) return false;
    const gt5_setting_def* d = gt5_settings_find("LD_HDR");
    for (int i = 0; d && i < d->n_choices; i++)
        if (!strcmp(d->choices[i].value, "1")) return !(gt5_setting_choice_flags("LD_HDR", i) & GT5_CF_UNAVAILABLE);
    return false;
}

const char* row_idle_reason(const char* key)
{
    char v[64];
    if (!strcmp(key, "LD_FRAMEGEN") || !strcmp(key, "LD_FG_METHOD") || !strcmp(key, "LD_FRAMEGEN_MULT")) {   // [hdr]
        if (hdr_in_force()) return T("not with HDR", "不能与 HDR 同用");
    }
    if (!strcmp(key, "LD_HDR_PAPER") || !strcmp(key, "LD_HDR_PEAK")) {   // [hdr]
        gt5_setting_stored("LD_HDR", v, sizeof v);
        if (strcmp(v, "1")) return T("HDR is off", "HDR 已关闭");
    }
    if (!strcmp(key, "LD_DLSS_PRESET")) {
        gt5_setting_stored("LD_AA", v, sizeof v);
        if (_strnicmp(v, "dlaa", 4) && _strnicmp(v, "dlss", 4))
            return T("DLAA and DLSS only", "仅限 DLAA 和 DLSS");
    } else if (!strcmp(key, "GT5_FSR_UP_VERSION")) {
        gt5_setting_stored("LD_AA", v, sizeof v);
        if (_strnicmp(v, "fsr", 3)) return T("FSR only", "仅限 FSR");
    } else if (!strcmp(key, "LD_DLSS_SCALE")) {
        gt5_setting_stored("LD_AA", v, sizeof v);
        if (_stricmp(v, "dlss_c"))
            return T("DLSS: custom scale only", "仅限 DLSS：自定义比例");
    } else if (!strcmp(key, "LD_FG_METHOD")) {
        if (!fg_is_on()) return T("frame generation is off", "帧生成已关闭");
    } else if (!strcmp(key, "LD_FRAMEGEN_MULT")) {
        if (!fg_is_on()) return T("frame generation is off", "帧生成已关闭");
        if (fg_one_frame()) return T("2x with this generator", "此生成器为 2x");
    } else if (!strcmp(key, "PS3_WINDOW_SIZE")) {
        gt5_setting_stored("GT5_LAUNCH_WINDOW", v, sizeof v);
        if (v[0] && _stricmp(v, "windowed"))
            return T("window mode only", "仅限窗口模式");
    } else if (!strcmp(key, "PS3_MOUSE_STEER_SENS") || !strcmp(key, "PS3_MOUSE_STEER_CENTER")) {
        if (!gt5_setting_bool("PS3_MOUSE_STEER", 0))
            return T("mouse steering is off", "鼠标转向已关闭");
    } else if (!strcmp(key, "PS3_PAD_STEER_LOCK")) {   // [padsteer] #86; [tilt] the tilt turns the same wheel
        if (!gt5_setting_bool("PS3_PAD_STEER", 0) && !gt5_setting_bool("PS3_TILT_STEER", 0))
            return T("direct stick steering is off", "摇杆直接转向已关闭");
        if (gt5_setting_bool("PS3_MOUSE_STEER", 0))
            return T("not with mouse steering", "不能与鼠标转向同用");
    } else if (!strcmp(key, "PS3_TILT_STEER_ANGLE")) {
        if (!gt5_setting_bool("PS3_TILT_STEER", 0))
            return T("tilt steering is off", "体感转向已关闭");
        if (gt5_setting_bool("PS3_MOUSE_STEER", 0))
            return T("not with mouse steering", "不能与鼠标转向同用");
    } else if (!strcmp(key, "PS3_WHEEL_RANGE") || !strcmp(key, "PS3_WHEEL_FFB") || !strcmp(key, "PS3_WHEEL_FFB_INVERT") ||
               !strcmp(key, "PS3_WHEEL_BUTTONS") || !strcmp(key, "PS3_WHEEL_MODEL")) {
        gt5_setting_stored("PS3_WHEEL", v, sizeof v);
        if (!_stricmp(v, "off") || !_stricmp(v, "0") || !_stricmp(v, "no"))
            return T("steering wheel is off", "方向盘已关闭");
        if (gt5_setting_bool("PS3_MOUSE_STEER", 0))
            return T("not with mouse steering", "不能与鼠标转向同用");
        if (gt5_setting_bool("PS3_PAD_STEER", 0) || gt5_setting_bool("PS3_TILT_STEER", 0))
            return T("not with stick or tilt steering", "不能与摇杆或体感转向同用");
    } else if (!strncmp(key, "GT5_LOOK", 8)) {
        // [look] The look is drawn by the menu's overlay pass, which the renderer leaves out on the frames frame
        // generation makes (rsx_live_draw.c, fg_real): with it always on the look never shows (Desturno). Frame
        // generation in replays only leaves races as they were.
        gt5_setting_stored("LD_FRAMEGEN", v, sizeof v);
        if (fg_is_on() && _stricmp(v, "replay")) return T("not with frame generation", "不能与帧生成同用");
    } else if (!strncmp(key, "GT5_AUTOPILOT", 13)) {    // [autopilot]
        if (gt5_autopilot_lan()) return T("not in LAN play", "局域网联机时不可用");
    } else if (!strcmp(key, "GT5_HUD_WIDE")) {          // [gamehud]
        if (!ps3_display_wide()) return T("wide screens only", "仅限宽屏");
    } else if (!strcmp(key, "GT5_SPOTTER_VOLUME")) {    // [spotter]
        gt5_setting_str("GT5_SPOTTER", v, sizeof v);
        if (!v[0] || !strcmp(v, "0")) return T("spotter is off", "语音提示已关闭");
    } else if (!strncmp(key, "GT5_HUD_RADAR_", 14)) {   // [radar] its other rows with it off, the own place's without it
        if (!gt5_setting_bool("GT5_HUD_RADAR", 0))
            return T("radar is off", "雷达已关闭");
        if ((!strcmp(key, "GT5_HUD_RADAR_X") || !strcmp(key, "GT5_HUD_RADAR_Y")) && !radar_own_place())
            return T("custom position only", "仅限自定义位置");
    }
    return nullptr;
}

// What is worth knowing about a row, in small text under its label: why it can't be used, what the
// renderer is doing with it, or that it counts after a restart. Nothing for a row that simply works.
void status_line(const gt5_setting_def* d, bool unavailable, const char* idle, float wrap_x)
{
    if (!gt5_settings_find(d->key)) {
        // [freecam] the menu's own rows: nothing to say for one that applies at once; [restartmark] the ones
        // that wait for the next start (texture detail and filtering) say so, as registry rows do.
        if (d->apply != GT5_APPLY_RESTART) return;
        ImGui::PushFont(nullptr, small_px());
        ImGui::PushTextWrapPos(wrap_x);
        ImGui::TextColored(kDim, "%s", T("needs a restart", "需要重启游戏"));
        ImGui::PopTextWrapPos();
        ImGui::PopFont();
        return;
    }
    gt5_menu_stats st;
    const bool have = stats_get(&st);
    // The anti-aliasing row says what the renderer says: why the upscaler picked can't be used here (no
    // plug-in, the graphics card, the driver), or what it is doing right now.
    const bool aa_row = !strcmp(d->key, "LD_AA") && have && st.aa_state[0];
    const char* text = nullptr;
    const char* text2 = nullptr;
    ImVec4 col = kDim;
    if (unavailable && aa_row) { text = st.aa_state; col = kNext; text2 = T("add it in the launcher", "请在启动器中添加"); }
    else if (unavailable) text = T("not available", "不可用");
    else if (idle) text = idle;
    else if (!strcmp(d->key, "LD_FRAMEGEN") && have && st.fg_state[0]) { text = st.fg_state; col = kLive; }   // what is made and shown now, or why not
    else if (aa_row) {
        char cur[32];
        gt5_setting_stored("LD_AA", cur, sizeof cur);
        if (cur[0]) { text = st.aa_state; col = kLive; }    // "DLAA, 2304x972" / "not in this frame (menu or 2D)"
    }
    else if (gt5_setting_pending_restart(d->key)) { text = T("restart to apply", "重启游戏后生效"); col = kNext; }
    else if (gt5_setting_apply_of(d->key) != GT5_APPLY_LIVE) text = T("needs a restart", "需要重启游戏");
    if (!text) return;
    ImGui::PushFont(nullptr, small_px());
    ImGui::PushTextWrapPos(wrap_x);
    ImGui::TextColored(col, "%s", text);
    if (text2) ImGui::TextColored(kDim, "%s", text2);
    ImGui::PopTextWrapPos();
    ImGui::PopFont();
}

void key_names(const char* stored, char* out, size_t cap)
{
    snprintf(out, cap, "%s", stored && *stored ? gt5_kb_pretty(gt5_kb_canon(stored) ? gt5_kb_canon(stored) : stored) : "F1");
}

// A button showing a value: the text shortened to fit, the same id whatever it says, and on the left
// like the lists' values beside it (centred for a plain action: centre = true).
bool value_button(const char* text, float w, const ImVec4* colour = nullptr, bool centre = false)
{
    char fitted[320], label[340];
    snprintf(label, sizeof label, "%s###v", fit_text(text, w - ImGui::GetStyle().FramePadding.x * 2.0f, fitted, sizeof fitted));
    if (colour) ImGui::PushStyleColor(ImGuiCol_Text, *colour);
    if (!centre) ImGui::PushStyleVar(ImGuiStyleVar_ButtonTextAlign, ImVec2(0.0f, 0.5f));
    const bool pressed = ImGui::Button(label, ImVec2(w, 0));
    if (!centre) ImGui::PopStyleVar();
    if (colour) ImGui::PopStyleColor();
    return pressed;
}

void draw_row(const gt5_setting_def* d, const PadEdges& pad)
{
    ImGui::PushID(d->key);
    const unsigned flags = gt5_setting_flags(d->key);
    const bool unavailable = (flags & GT5_SF_NEEDS_HOST) && !(flags & GT5_SF_ENABLED);
    const char* idle = unavailable ? nullptr : row_idle_reason(d->key);
    // A row that can't be used right now never gets here: the page asks has_row first.
    const float label_w = g_row.label_w, widget_w = g_row.widget_w;
    const float spacing_y = ImGui::GetStyle().ItemSpacing.y;
    ImDrawList* dl = ImGui::GetWindowDrawList();

    // a faint line between rows
    if (g_rows.count++ > 0) {
        const ImVec2 p = ImGui::GetCursorScreenPos();
        const float y = floorf(p.y - (spacing_y + S(6)) * 0.5f) + 0.5f;
        dl->AddLine(ImVec2(p.x, y), ImVec2(p.x + g_row.full, y), ImGui::GetColorU32(kRowLine), 1.0f);
    }
    const ImVec2 at = ImGui::GetCursorPos();
    const ImVec2 at_screen = ImGui::GetCursorScreenPos();
    dl->ChannelsSplit(2);
    dl->ChannelsSetCurrent(1);

    // the label, and under it what is worth knowing about the row
    if (!g_row.stacked) ImGui::AlignTextToFramePadding();
    ImGui::PushTextWrapPos(at.x + label_w - (g_row.stacked ? 0.0f : S(20)));
    ImGui::TextColored(unavailable || idle ? kDim : kText, "%s", label_of(d));
    ImGui::PopTextWrapPos();
    float label_bottom = ImGui::GetItemRectMax().y;
    ImGui::SetCursorScreenPos(ImVec2(at_screen.x, label_bottom + S(2)));
    const float before_status = ImGui::GetCursorPosY();
    status_line(d, unavailable, idle, at.x + label_w - (g_row.stacked ? 0.0f : S(20)));
    if (ImGui::GetCursorPosY() > before_status) label_bottom = ImGui::GetItemRectMax().y;

    if (g_row.stacked) ImGui::SetCursorScreenPos(ImVec2(at_screen.x, label_bottom + S(6)));
    else ImGui::SetCursorPos(ImVec2(at.x + label_w, at.y));
    ImGui::SetNextItemWidth(widget_w);
    const bool focus_given = take_focus_if_asked(d->key);
    bool focused = false, hovered = false;
    char cur[1200];
    gt5_setting_stored(d->key, cur, sizeof cur);
    if (!cur[0] && d->type == GT5_SET_CHOICE && d->def && d->def[0]) {   // not set, and no choice for that: the default
        bool none = false;
        for (int i = 0; i < d->n_choices; i++) none = none || !d->choices[i].value[0];
        if (!none) snprintf(cur, sizeof cur, "%s", d->def);
    }

    if (unavailable) {
        // Still a place the focus can rest on, so its help can be read with a controller.
        value_button("—", widget_w, &kDim);
        focused = ImGui::IsItemFocused(); hovered = ImGui::IsItemHovered();
    } else if (idle) {
        // Not in use right now (row_idle_reason): its value, greyed out, and nothing to change. Still a
        // place the focus can rest on, so its help can be read.
        char shown[160];
        snprintf(shown, sizeof shown, "%s", cur[0] ? cur : T("(not set)", "（未设置）"));
        if (d->type == GT5_SET_CHOICE) {
            for (int i = 0; i < d->n_choices; i++)
                if (!_stricmp(d->choices[i].value, cur)) snprintf(shown, sizeof shown, "%s", choice_label(&d->choices[i]));
        } else if (d->type == GT5_SET_BOOL) {
            snprintf(shown, sizeof shown, "%s", !_stricmp(cur, d->on_value ? d->on_value : "1") ? T("On", "开") : T("Off", "关"));
        } else if (d->type == GT5_SET_INT || d->type == GT5_SET_FLOAT) {
            snprintf(shown, sizeof shown, d->type == GT5_SET_INT ? "%.0f%s" : "%.1f%s", gt5_setting_float(d->key, d->num_def),
                     d->unit ? d->unit : "");
        } else if (!strcmp(d->key, "PS3_WHEEL_BUTTONS")) {
            snprintf(shown, sizeof shown, "%s", T("Change...", "更改..."));
        }
        value_button(shown, widget_w, &kDim);
        focused = ImGui::IsItemFocused(); hovered = ImGui::IsItemHovered();
    } else if (!strcmp(d->key, "LD_FRAMEGEN")) {
        // One switch. On gives 2x unless a multiplier is already chosen; Off clears both (a multiplier
        // alone turns frame generation on, which is how the launcher's older setting wrote it).
        const int now = fg_choice();
        const int pick = choice_box(fg_label(now, nullptr), 3, now, fg_label, fg_ok, nullptr, &focused, &hovered, widget_w);
        if (pick >= 0 && pick != now) {
            gt5_setting_set("LD_FRAMEGEN", pick == 2 ? "replay" : pick ? "1" : "");
            if (!pick) gt5_setting_set("LD_FRAMEGEN_MULT", "");
            else if (gt5_setting_int("LD_FRAMEGEN_MULT", 1) < 2) gt5_setting_set("LD_FRAMEGEN_MULT", "2");
            changed();
        }
    } else if (!strcmp(d->key, "PS3_KEYS")) {
        if (value_button(T("Change...", "更改..."), widget_w)) {
            gt5_kb_parse(cur, &ui.keys);
            ui.sub = SUB_KEYS; ui.focus_content = true;
        }
        focused = ImGui::IsItemFocused(); hovered = ImGui::IsItemHovered();
    } else if (!strcmp(d->key, "PS3_WHEEL_BUTTONS")) {
        if (value_button(T("Change...", "更改..."), widget_w)) {
            char p[200];
            gt5_setting_stored("PS3_WHEEL_PEDALS", p, sizeof p);
            gt5_wheel_parse(cur, p, &ui.wheel);
            ui.sub = SUB_WHEEL; ui.focus_content = true;
        }
        focused = ImGui::IsItemFocused(); hovered = ImGui::IsItemHovered();
    } else if (!strcmp(d->key, "GT5_MENU_KEY")) {
        char name[48];
        key_names(cur, name, sizeof name);
        const bool waiting = ui.bind == BIND_MENU_KEY;
        if (waiting) ImGui::PushStyleColor(ImGuiCol_Button, kAccent);
        if (value_button(waiting ? T("Press a key...", "请按一个键...") : name, widget_w) && !waiting)   // (launcher) kb.press
            bind_begin(BIND_MENU_KEY, 0, false);
        if (waiting) ImGui::PopStyleColor();
        focused = ImGui::IsItemFocused(); hovered = ImGui::IsItemHovered();
    } else if (!strcmp(d->key, "GT5_HUD_THEME")) {       // [hudlay] the built-in themes and the files in GT5\hud
        hudlay_theme_row(widget_w, &focused, &hovered);
    } else if (!strcmp(d->key, "GT5_HUD_LAYOUT")) {      // [hudlay] the Race display screen
        hudlay_layout_row(widget_w, &focused, &hovered);
    } else if (!strcmp(d->key, "GT5_FREECAM")) {
        // [freecam] on or off now: it starts when the menu closes, from where the game's camera is
        bool v = gt5_freecam_on() != 0;
        if (toggle(&v, &focused, &hovered)) gt5_freecam_set(v ? 1 : 0);
    } else if (!strcmp(d->key, "GT5_AUTOPILOT")) {
        // [autopilot] on or off now, never saved
        bool v = gt5_autopilot_on() != 0;
        if (toggle(&v, &focused, &hovered)) autopilot_switch(v);
    } else if (!strcmp(d->key, "GT5_AUTOPILOT_KEY")) {
        char name[48];
        if (!cur[0] || !_stricmp(cur, "none")) snprintf(name, sizeof name, "%s", T("None", "无"));
        else key_names(cur, name, sizeof name);
        const bool waiting = ui.bind == BIND_AUTOPILOT_KEY;
        if (waiting) ImGui::PushStyleColor(ImGuiCol_Button, kAccent);
        if (value_button(waiting ? T("Press a key...", "请按一个键...") : name, widget_w) && !waiting)
            bind_begin(BIND_AUTOPILOT_KEY, 0, false);
        if (waiting) ImGui::PopStyleColor();
        focused = ImGui::IsItemFocused(); hovered = ImGui::IsItemHovered();
    } else if (!strcmp(d->key, "GT5_HUD_HIDDEN")) {
        // [hudoff] on or off now, never saved
        bool v = g_gt5_hud_hidden != 0;
        if (toggle(&v, &focused, &hovered)) hud_set_hidden(v);
    } else if (!strcmp(d->key, "GT5_FREECAM_KEY")) {
        char name[48];
        if (!_stricmp(cur, "none")) snprintf(name, sizeof name, "%s", T("None", "无"));
        else key_names(cur[0] ? cur : "F6", name, sizeof name);
        const bool waiting = ui.bind == BIND_FREECAM_KEY;
        if (waiting) ImGui::PushStyleColor(ImGuiCol_Button, kAccent);
        if (value_button(waiting ? T("Press a key...", "请按一个键...") : name, widget_w) && !waiting)
            bind_begin(BIND_FREECAM_KEY, 0, false);
        if (waiting) ImGui::PopStyleColor();
        focused = ImGui::IsItemFocused(); hovered = ImGui::IsItemHovered();
    } else switch (d->type) {
    case GT5_SET_BOOL: {
        bool v = !_stricmp(cur, d->on_value ? d->on_value : "1");
        if (toggle(&v, &focused, &hovered)) { gt5_setting_set(d->key, v ? (d->on_value ? d->on_value : "1") : (d->off_value ? d->off_value : "")); changed(); }
        break;
    }
    case GT5_SET_CHOICE: {
        int now = -1;
        // Resolution with nothing chosen is the game's own 1080p picture: shown as 1080p.
        const char* cur_shown = (!strcmp(d->key, "LD_RES_TARGET") && !cur[0]) ? "1080" : cur;
        if (!strcmp(d->key, "PS3_DETAIL_DIST") && !strcmp(cur, "100")) cur_shown = "";   // the game's own, as unset
        if (!strcmp(d->key, "LD_REFLECTIONS") && !_stricmp(cur, "auto")) cur_shown = "";    // Automatic, as unset
        // [radar] X and Y both set place the radar whatever the position says: shown as the own place.
        const bool radar_pos = !strcmp(d->key, "GT5_HUD_RADAR_POS");
        if (radar_pos && radar_xy_set()) cur_shown = "custom";
        for (int i = 0; i < d->n_choices; i++) if (!_stricmp(d->choices[i].value, cur_shown)) now = i;
        DefChoices dc = { d };
        const char* preview = now >= 0 ? choice_label(&d->choices[now]) : cur[0] ? cur : T("(not set)", "（未设置）");
        const int pick = choice_box(preview, d->n_choices, now, def_choice_label, def_choice_ok, &dc, &focused, &hovered, widget_w, def_choice_why);
        if (pick >= 0 && pick != now) {
            if (radar_pos) radar_pos_picked(cur_shown, d->choices[pick].value);   // [radar] before the position changes
            gt5_setting_set(d->key, d->choices[pick].value);
            // The generator is picked by LD_FRAMEGEN's own value (1 or 2): keep it in step while frame
            // generation is on (also when only the multiplier switched it on).
            // AMD's and NVIDIA's generators make one frame: a 3x or 4x multiplier goes back to 2x.
            if (!strcmp(d->key, "LD_FG_METHOD") && fg_one_frame() && gt5_setting_int("LD_FRAMEGEN_MULT", 1) > 2)
                gt5_setting_set("LD_FRAMEGEN_MULT", "2");
            if (!strcmp(d->key, "GT5_SPOTTER")) gt5_spotter_try(1);   // [spotter] one call to hear it
            changed();
        }
        break;
    }
    case GT5_SET_INT:
    case GT5_SET_FLOAT: {
        float v = (float)gt5_setting_float(d->key, d->num_def);
        char fmt[32];
        snprintf(fmt, sizeof fmt, d->type == GT5_SET_INT ? "%%.0f%s" : "%%.1f%s", d->unit ? (!strcmp(d->unit, "%") ? "%%" : d->unit) : "");
        // A range over two decades steps evenly by ratio (mouse speed 1-1000); one from 0 (volume) can't.
        const bool wide = d->num_min > 0 && d->num_max / d->num_min >= 100;
        // A slider given the focus (the first row of a page, Volume on Sound) would take it as a text box
        // (Dear ImGui activates a focused slider for typing): not in that frame, so Left/Right move it.
        bool edited = ImGui::SliderFloat("##v", &v, (float)d->num_min, (float)d->num_max, fmt,
                                         ImGuiSliderFlags_AlwaysClamp | (wide ? ImGuiSliderFlags_Logarithmic : 0) |
                                         (focus_given ? ImGuiSliderFlags_NoInput : 0));
        focused = ImGui::IsItemFocused(); hovered = ImGui::IsItemHovered();
        if (focused && !ImGui::IsItemActive()) {
            const int dir = step_keys();
            const bool fast = pad.fast || ImGui::GetIO().KeyShift;
            if (dir) { v += (float)(dir * d->num_step * (fast ? 20.0 : 1.0)); edited = true; }
        }
        if (edited) {
            const double step = d->num_step > 0 ? d->num_step : 1;
            gt5_setting_set_number(d->key, floor((double)v / step + 0.5) * step);
            // [radar] X or Y moved: the own place is the position from now on (X and Y set by hand in settings.bat
            // placed it already, whatever the position said)
            if ((!strcmp(d->key, "GT5_HUD_RADAR_X") || !strcmp(d->key, "GT5_HUD_RADAR_Y")) && !gt5_setting_is("GT5_HUD_RADAR_POS", "custom"))
                gt5_setting_set("GT5_HUD_RADAR_POS", "custom");
            if (!strcmp(d->key, "GT5_SPOTTER_VOLUME") && !ImGui::IsItemActive()) gt5_spotter_try(2);   // [spotter] at the new volume
            changed();
        }
        break;
    }
    default: {
        value_button(cur[0] ? cur : T("(not set)", "（未设置）"), widget_w, &kDim);
        focused = ImGui::IsItemFocused(); hovered = ImGui::IsItemHovered();
        break;
    }
    }
    const ImVec2 item_max = ImGui::GetItemRectMax();
    if (focused) { g_rows.any_focus = true; note_focus(d->key); }
    float bottom = label_bottom > item_max.y ? label_bottom : item_max.y;

    // The row with the focus shows its help, a few words, under its label and value.
    // (Whether it waits for a restart, or isn't there yet, the small line under the label says.)
    // [mousetip] Only while the keyboard or a pad moves the focus. With the mouse, the help appeared under the row a
    // click had just focused and left the row focused before it, so the rows moved while the button was down and
    // the click landed on something else, or on the help (JohnnyGusta: half the clicks needed a second one). The
    // mouse gets the help as a tooltip.
    if (!ui.keyboard_last && hovered && help_of(d) && !ImGui::IsAnyItemActive()) mouse_help_tip(d->key, help_of(d));
    if (focused && ui.keyboard_last && help_of(d)) {
        ImGui::SetCursorScreenPos(ImVec2(at_screen.x, bottom + S(6)));
        ImGui::PushFont(nullptr, help_px());
        ImGui::PushTextWrapPos(at.x + g_row.full);
        ImGui::TextColored(kDim, "%s", help_of(d));
        ImGui::PopTextWrapPos();
        ImGui::PopFont();
        if (ImGui::GetItemRectMax().y > bottom) bottom = ImGui::GetItemRectMax().y;
    }

    // The whole row: lit behind its label and value while it has the focus or the mouse; then the
    // layout goes on below the taller of the two.
    const ImVec2 row_a(at_screen.x - S(8), at_screen.y - S(5)), row_b(at_screen.x + g_row.full + S(4), bottom + S(5));
    dl->ChannelsSetCurrent(0);
    if (focused || (hovered && !ui.keyboard_last)) dl->AddRectFilled(row_a, row_b, ImGui::GetColorU32(kRowHot), S(6));
    dl->ChannelsMerge();
    if (focused) show_whole_row(d->key, row_a, row_b);
    ImGui::SetCursorScreenPos(at_screen);
    ImGui::Dummy(ImVec2(g_row.full, bottom - at_screen.y + S(6)));
    ImGui::PopID();
}

// ---- the readout ---------------------------------------------------------------------------------------

// One frame rate everywhere: the pictures that reach the screen in a second, made ones among them.
float screen_fps(const gt5_menu_stats& st)
{
    if (st.made_fps > 0.5f && st.shown_fps >= 0) return st.shown_fps;
    return st.drawn_fps >= 0 ? st.drawn_fps : st.game_fps;
}

void stats_lines(const gt5_menu_stats& st, bool compact)
{
    char line[256];
    size_t n = 0;
    line[0] = 0;
    #define ADD(...) do { n += (size_t)snprintf(line + n, sizeof line - n, "%s", n ? "    " : ""); n += (size_t)snprintf(line + n, sizeof line - n, __VA_ARGS__); if (n >= sizeof line) n = sizeof line - 1; } while (0)
    if (screen_fps(st) >= 0) ADD(T("%.0f fps", "%.0f 帧"), screen_fps(st));
    if (n) ImGui::TextUnformatted(line);
    if (compact) return;                                 // over the game: the frame rate, nothing else
    n = 0; line[0] = 0;
    if (st.cpu_cores >= 0) ADD(T("CPU %.1f cores", "CPU %.1f 核"), st.cpu_cores);
    if (st.gpu_ms >= 0) ADD(T("GPU %.1f ms", "GPU %.1f 毫秒"), st.gpu_ms);
    if (n) ImGui::TextUnformatted(line);
    n = 0; line[0] = 0;
    if (st.frame_w > 0 && st.frame_h > 0) ADD(T("Frame %d x %d", "画面 %d x %d"), st.frame_w, st.frame_h);
    if (st.display_hz > 0) ADD(T("Screen %d Hz", "屏幕 %d Hz"), st.display_hz);
    if (st.draws >= 0) ADD(T("%d draws", "%d 次绘制"), st.draws);
    if (n) ImGui::TextColored(kDim, "%s", line);
    // [cpu] what Windows tells of the whole PC: use, average clock, and a thermal zone only once it has moved (a zone
    // that keeps one value is no sensor; Windows has no processor temperature for programs, gt5_cpuline.h).
    cpuline::Numbers c;
    if (gt5_cpuline_get(&c)) {
        n = 0; line[0] = 0;
        if (c.pc_pct >= 0) ADD(T("PC %.0f%%", "整机 %.0f%%"), c.pc_pct);
        if (c.ghz > 0) ADD(T("Clock %.1f GHz", "频率 %.1f GHz"), c.ghz);
        if (c.zones && c.zone_moved) ADD(T("Thermal zone %.0f C", "温度区 %.0f C"), c.zone_c);
        if (c.passive_pct >= 0 && c.passive_pct < 99.5f) ADD(T("Heat limit %.0f%%", "发热限制 %.0f%%"), c.passive_pct);
        if (n) ImGui::TextColored(kDim, "%s", line);
    }
    #undef ADD
}

void readout_block()
{
    gt5_menu_stats st;
    const bool have = stats_get(&st);
    ImGui::PushStyleColor(ImGuiCol_ChildBg, kPanel);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(S(16), S(12)));
    ImGui::BeginChild("##readout", ImVec2(0, 0), ImGuiChildFlags_AlwaysUseWindowPadding | ImGuiChildFlags_AutoResizeY,
                      ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoScrollbar);
    if (!have) {
        ImGui::TextColored(kDim, "%s", T("No data yet.", "暂无数据。"));
    } else {
        // The graph beside the numbers when there is room for both, else the numbers alone.
        const float avail = ImGui::GetContentRegionAvail().x;
        const float plot_w = floorf(clampf(avail * 0.34f, S(160), S(300)));
        const bool plot = ui.fps_n > 1 && avail - plot_w - S(16) >= base_px() * 15.0f;
        const float text_w = plot ? avail - plot_w - S(16) : avail;
        ImGui::BeginGroup();
        ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + text_w);
        stats_lines(st, false);
        ImGui::PopTextWrapPos();
        ImGui::EndGroup();
        if (plot) {
            const float h = ImGui::GetItemRectSize().y;
            ImGui::SameLine(ImGui::GetWindowWidth() - ImGui::GetStyle().WindowPadding.x - plot_w);
            float top = 60.0f;
            for (int i = 0; i < ui.fps_n; i++) if (ui.fps_hist[i] > top) top = ui.fps_hist[i];
            ImGui::PushStyleColor(ImGuiCol_PlotLines, kLive);
            ImGui::PushStyleColor(ImGuiCol_FrameBg, kNav);
            ImGui::PushFont(nullptr, small_px());
            ImGui::PlotLines("##fps", ui.fps_hist, ui.fps_n, 0, T("fps", "帧率"), 0.0f, top * 1.1f,
                             ImVec2(plot_w, h > base_px() * 2.5f ? h : base_px() * 2.5f));
            ImGui::PopFont();
            ImGui::PopStyleColor(2);
        }
    }
    ImGui::EndChild();
    ImGui::PopStyleVar();
    ImGui::PopStyleColor();
    ImGui::Dummy(ImVec2(0, S(6)));
}

void sample_fps()
{
    gt5_menu_stats st;
    if (!stats_get(&st) || screen_fps(st) < 0) return;
    const double t = now_s();
    if (t - ui.fps_t < 0.5) return;
    ui.fps_t = t;
    const int cap = (int)(sizeof ui.fps_hist / sizeof ui.fps_hist[0]);
    if (ui.fps_n == cap) { memmove(ui.fps_hist, ui.fps_hist + 1, (size_t)(cap - 1) * sizeof(float)); ui.fps_n--; }
    ui.fps_hist[ui.fps_n++] = screen_fps(st);
}

// ---- pages ---------------------------------------------------------------------------------------------

void heading(const char* text)
{
    ImGui::PushFont(nullptr, base_px() * 1.18f);
    ImGui::TextColored(kText, "%s", text);
    ImGui::PopFont();
    const ImVec2 p = ImGui::GetCursorScreenPos();
    ImGui::GetWindowDrawList()->AddLine(ImVec2(p.x, p.y - S(2)), ImVec2(p.x + ImGui::GetContentRegionAvail().x, p.y - S(2)), ImGui::GetColorU32(kLine), S(1));
    ImGui::Dummy(ImVec2(0, S(8)));
}

void pending_note()
{
    char list[600];
    size_t n = 0;
    list[0] = 0;
    for (int i = 0; i < gt5_settings_count(); i++) {
        const gt5_setting_def* d = gt5_settings_at(i);
        if (d->page == GT5_PAGE_NONE || (gt5_setting_flags(d->key) & GT5_SF_HIDDEN) || !gt5_setting_pending_restart(d->key)) continue;
        n += (size_t)snprintf(list + n, sizeof list - n, "%s%s", n ? T(", ", "、") : "", label_of(d));
        if (n >= sizeof list) { n = sizeof list - 1; break; }
    }
    if (!n) return;
    ImGui::Dummy(ImVec2(0, S(4)));
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextColored(kNext, "%s %s", T("Restart to apply:", "重启游戏后生效："), list);
    ImGui::PopTextWrapPos();
}

// ---- [more] which rows a page shows, in what order, and which of them wait under its one "More" ----------------------
// A page's rows are first collected (page_rows: what this build, renderer and game version have), then shown in the
// order below: the first ones always, those after "" only while the page's More is open (GT5_MENU_MORE in
// settings.bat remembers it: the pages' names with commas). "#" is a small heading over the rows that follow it. The
// launcher's pages are parted and headed the same way. A row that isn't listed comes last, under More.
const char* const k_order[GT5_MENU_PAGES] = {
    /* Display */
    "#picture GT5_RENDERER LD_RES_TARGET GT5_SPEED LD_PRESENT_SYNC GT5_LAUNCH_WINDOW PS3_WINDOW_SIZE PS3_ASPECT "
    "LD_HDR LD_HDR_PAPER LD_HDR_PEAK GT5_OSD "
    "#smooth LD_AA GT5_FSR_UP_VERSION LD_DLSS_SCALE LD_FRAMEGEN LD_FG_METHOD LD_FRAMEGEN_MULT - "
    "LD_DLSS_PRESET LD_FILL LD_RES_FILL #tex LD_TEX_DETAIL LD_TEX_FILTER",
    /* Performance */
    "GT5_DETAIL GT5_AUTO_DETAIL LD_SHADOWS PS3_RACE_CARS GT5_COOL - "
    "#shadows PS3_SHADOW_DIST PS3_SHADOW_REACH PS3_SHADOW_CASCADES PS3_TRACK_SHADOWS PS3_LIGHT_SHADOWS PS3_SHADOW_RATE "
    "PS3_SHADOW_FAR_RATE PS3_CAR_SHADOW_NEAR PS3_CAR_SHADOW_DIST PS3_CAR_SHADOW_FADE PS3_CAR_SHADOW_ROUGH PS3_CAR_NO_SHADOW "
    "#refl LD_REFLECTIONS PS3_ENVMAP_RATE PS3_CAR_NO_REFLECT "
    "#cars PS3_CAR_DETAIL PS3_NO_INTERIOR PS3_NO_MIRROR PS3_NO_WINDOW_FX "
    "#scenery PS3_WORLD_DETAIL PS3_DETAIL_DIST PS3_WORLD_ROUGHEST PS3_NO_CROWD "
    "#cpu GT5_MENU_FPS GT5_BACKGROUND GT5_BSPEC_LIGHT LD_SHADERS",
    /* Controls */
    "PAD_TRIGGERS PAD_RUMBLE_STRENGTH GT5_BUTTON_SYMBOLS PS3_KEYS PS3_WHEEL PS3_WHEEL_RANGE PS3_WHEEL_FFB PS3_WHEEL_BUTTONS - "
    "GT5_MENU_KEY GT5_MENU_PAD PAD_RUMBLE_BOTH PAD_DS_HAPTICS PAD_DS_TRIGGERS PAD_BACKGROUND PAD_CURSOR_CLIP GT5_CURSOR_HIDE "
    "PS3_WHEEL_FFB_INVERT PS3_WHEEL_MODEL PS3_WHEEL_PEDAL_DEADZONE PS3_MOUSE_STEER PS3_MOUSE_STEER_SENS PS3_MOUSE_STEER_CENTER "
    "PS3_PAD_STEER PS3_PAD_STEER_LOCK PS3_TILT_STEER PS3_TILT_STEER_ANGLE",
    /* Game */
    "GT5_HUD_RADAR GT5_HUD_LAYOUT GT5_HUD_HIDDEN GT5_AUTOPILOT PS3_LANG GT5_MENU_LANG GT5_MENU_SCALE - "
    "GT5_UNIT_POWER GT5_UNIT_TORQUE PS3_SKIP_INTRO GT5_AUTOPILOT_KEY GT5_TELEMETRY "
    "#hud GT5_HUD_THEME GT5_HUD_METER GT5_HUD_WIDE GT5_HUD_INPUTS GT5_HUD_DELTA GT5_HUD_SECTORS GT5_HUD_FUEL GT5_HUD_DRIFT "
    "GT5_HUD_RADAR_STYLE GT5_HUD_RADAR_RANGE GT5_HUD_RADAR_SIZE GT5_HUD_RADAR_POS GT5_HUD_RADAR_X GT5_HUD_RADAR_Y "
    "GT5_SPOTTER GT5_SPOTTER_VOLUME",
    /* Sound */
    "GT5_VOLUME GT5_MUTE_BACKGROUND PS3_AUDIO_CHANNELS -",
    /* About */
    "",
    /* Camera */
    "PS3_COCKPIT_FOV PS3_OUTSIDE_FOV PS3_CHASE_DIST PS3_CHASE_HEIGHT GT5_ORBIT_CAM GT5_FREECAM GT5_LOOK - "
    "#cockpit PS3_COCKPIT_SEAT PS3_COCKPIT_HEIGHT PS3_COCKPIT_HEAD PS3_COCKPIT_LEVEL PS3_COCKPIT_LOOK PS3_HEADTRACK "
    "#colours GT5_LOOK_COLOUR GT5_LOOK_CONTRAST GT5_LOOK_BRIGHT GT5_LOOK_WARM GT5_LOOK_PIXELS GT5_LOOK_GRAIN GT5_LOOK_VIGNETTE "
    "GT5_LOOK_SHARPEN PS3_SUN_GLARE GT5_LOOK_LUT GT5_LOOK_LUT_MIX GT5_LOOK_FILE "
    "#freecam GT5_FREECAM_KEY GT5_CAMERA_PATH_SECS "
    "#photos GT5_PHOTO_APERTURE GT5_PHOTO_SAMPLES GT5_PHOTO_CROP GT5_PHOTO_BORDER GT5_PHOTO_CAPTION",
};
const char* const k_page_id[GT5_MENU_PAGES] = { "display", "performance", "controls", "game", "sound", "about", "camera" };
const char* group_name(const char* id)
{
    static const struct { const char *id, *en, *zh; } k[] = {   // (launcher) grp.*
        { "picture", "Picture", "图像" }, { "smooth", "Smoothing", "平滑" }, { "tex", "Textures", "贴图" },
        { "shadows", "Shadows", "阴影" }, { "refl", "Reflections", "反射" }, { "cars", "Cars", "车辆" },
        { "scenery", "Scenery", "场景" }, { "cpu", "Processor", "处理器" }, { "cockpit", "Cockpit", "驾驶舱" },
        { "colours", "Colours", "色彩" }, { "freecam", "Free camera", "自由视角" }, { "photos", "Photos", "照片" },
        { "hud", "HUD", "比赛 HUD" },
    };
    for (const auto& g : k) if (!strcmp(g.id, id)) return T(g.en, g.zh);
    return "";
}
// The page of a row of the runtime's own table: where the order above has it (some of them have moved since that table
// was written), else the table's.
int page_of_row(const gt5_setting_def* d)
{
    static std::unordered_map<std::string, int> map;
    if (map.empty())
        for (int page = 0; page < GT5_MENU_PAGES; page++)
            for (const char* p = k_order[page]; *p; ) {
                const char* e = strchr(p, ' ');
                const size_t len = e ? (size_t)(e - p) : strlen(p);
                if (*p != '-' && *p != '#') map.emplace(std::string(p, len), page);
                p += len + (e ? 1 : 0);
            }
    if (d->page == GT5_PAGE_NONE) return GT5_PAGE_NONE;
    const auto it = map.find(d->key);
    return it == map.end() ? (int)d->page : it->second;
}

bool more_open(int page)
{
    char v[96];
    gt5_setting_str("GT5_MENU_MORE", v, sizeof v);
    const size_t n = strlen(k_page_id[page]);
    for (const char* p = v; (p = strstr(p, k_page_id[page])) != nullptr; p += n)
        if ((p == v || p[-1] == ',') && (!p[n] || p[n] == ',')) return true;
    return false;
}
void more_set(int page, bool open)
{
    char out[96];
    size_t n = 0;
    out[0] = 0;
    for (int p = 0; p < GT5_MENU_PAGES; p++)
        if (p == page ? open : more_open(p)) n += (size_t)snprintf(out + n, sizeof out - n, "%s%s", n ? "," : "", k_page_id[p]);
    gt5_setting_set("GT5_MENU_MORE", out);
    changed();
}

const gt5_setting_def* g_page_row[160];
int g_page_rows = 0;
void setting_row(const gt5_setting_def* d, const PadEdges&)
{
    if (g_page_rows < (int)(sizeof g_page_row / sizeof g_page_row[0])) g_page_row[g_page_rows++] = d;
}

// Every row this page has now, in no order.
void page_rows(int page, const PadEdges& pad)
{
    for (int i = 0; i < gt5_settings_count(); i++) {
        const gt5_setting_def* d = gt5_settings_at(i);
        if (page_of_row(d) == page && has_row(d)) setting_row(d, pad);
    }
    if (page == GT5_PAGE_DISPLAY)
        for (const gt5_setting_def& d : k_tex_rows) setting_row(&d, pad);                 // [texlow]
    if (page == GT5_PAGE_CAMERA && core_look_ok())            // [look]
        for (const gt5_setting_def& d : k_look_rows) setting_row(&d, pad);
    wlook_rows(page, setting_row, pad);                       // [wlook] the look's other rows, sun glare (Camera), sun shadows (Performance), drift (Game)
    if (page == GT5_PAGE_PERFORMANCE) {
        setting_row(&k_detail_row, pad);                                                  // [detail]
        if (gt5_governor_found()) setting_row(&k_auto_detail_row, pad);                   // [gov]
        if (gt5_bspeclight_found()) setting_row(&k_bspec_light_row, pad);                 // [bspec-light]
        setting_row(&k_cool_rows[0], pad);                                                // [cool]
        if (gt5_idlerate_menu_found()) setting_row(&k_cool_rows[1], pad);
        setting_row(&k_cool_rows[2], pad);
        if (gt5_car_detail_found()) setting_row(&k_car_detail_row, pad);                  // [carlod]
        if (gt5_world_detail_found()) setting_row(&k_world_detail_row, pad);              // [world]
        if (gt5_car_detail_found()) setting_row(&k_detail_dist_row, pad);                 // [dist]
        if (gt5_world_shadow_found() & 1)                                                 // [world]
            for (int i = 0; i < 4; i++)
                if (i < 3 || (gt5_world_shadow_found() & 2)) setting_row(&k_world_rows[i], pad);
        setting_row(&k_race_rows[0], pad);                                                // [race]
        if (gt5_mirror_found()) setting_row(&k_race_rows[1], pad);
        if (gt5_skip_found() & 1) setting_row(&k_race_rows[2], pad);
        if (gt5_skip_found() & 2) setting_row(&k_race_rows[3], pad);
        if (gt5_envshadow_found() & 1) setting_row(&k_rate_rows[0], pad);                 // [rates]
        if (gt5_envshadow_found() & 8) setting_row(&k_far_rate_row, pad);                 // [far]
        if (gt5_envshadow_found() & 4) setting_row(&k_rate_rows[1], pad);
        if (gt5_interior_found()) setting_row(&k_rate_rows[2], pad);
        for (int i = 0; i < 2; i++)                                                       // [carpass]
            if (gt5_car_passes_found() & (1 << i)) setting_row(&k_car_pass_rows[i], pad);
        if ((gt5_car_passes_found() & 1) && gt5_carshadow_found())                        // [near]
            for (const gt5_setting_def& r : k_car_shadow_rows) setting_row(&r, pad);
        if (gt5_car_shadow_rough_found()) setting_row(&k_car_rough_row, pad);             // [rough]
    }
    if (page == GT5_PAGE_CAMERA) {
        if (gt5_outside_fov_found()) setting_row(&k_outside_fov_row, pad);                                     // [outfov]
        if (gt5_chasecam_found()) for (const gt5_setting_def& r : k_chase_rows) setting_row(&r, pad);          // [chasecam]
        if (gt5_orbit_found()) setting_row(&k_orbit_row, pad);                                                 // [orbit]
        if (gt5_cockpit_steady_found()) for (const gt5_setting_def& r : k_cockpit_steady_rows) setting_row(&r, pad);   // [csteady]
        if (gt5_freecam_found()) {                            // [freecam] [photo] [campath] and what the free camera can do
            for (const gt5_setting_def& d : k_freecam_rows) setting_row(&d, pad);
            int n = 0;
            const gt5_setting_def* r = photo_rows(&n);
            for (int i = 0; i < n; i++) setting_row(&r[i], pad);
            r = campath_rows(&n);
            for (int i = 0; i < n; i++) setting_row(&r[i], pad);
        }
    }
    if (page == GT5_PAGE_GAME) {
        if (gt5_units_found()) for (const gt5_setting_def& r : k_unit_rows) setting_row(&r, pad);              // [units]
        if (gt5_autopilot_found()) for (const gt5_setting_def& d : k_autopilot_rows) setting_row(&d, pad);     // [autopilot]
        setting_row(&k_hud_row, pad);                                                                          // [hudoff]
        for (int i = 0; i < 2; i++)                                                                            // [gamehud]
            if (gt5_hud_found() & (1 << i)) setting_row(&k_gamehud_rows[i], pad);
        for (const gt5_setting_def& d : k_hudlay_rows) setting_row(&d, pad);                                   // [hudlay]
        if (gt5_telemetry_found()) {                                                                           // [carhud]
            for (const gt5_setting_def& d : k_carhud_rows) setting_row(&d, pad);
            for (const gt5_setting_def& d : k_laps_rows) setting_row(&d, pad);
        }
        if (gt5_radar_found()) {                                                          // [radar] [spotter] one not in use now is left out
            for (const gt5_setting_def& d : k_radar_rows) if (!row_idle_reason(d.key)) setting_row(&d, pad);
            for (const gt5_setting_def& d : k_spotter_rows) if (!row_idle_reason(d.key)) setting_row(&d, pad);
        }
    }
}

// The switch over the rest: Enter, Cross or a click turns it over, Right opens, Left closes. changed_n: how many of the
// rows under it are not at their default.
void more_row(int page, bool open, int changed_n)
{
    ImGui::PushID("more");
    ImGui::Dummy(ImVec2(0, S(2)));
    take_focus_if_asked("more");
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const float h = ImGui::GetFrameHeight(), b = base_px();
    bool pressed = ImGui::InvisibleButton("##m", ImVec2(g_row.full, h), ImGuiButtonFlags_EnableNav);
    const bool focused = ImGui::IsItemFocused(), hovered = ImGui::IsItemHovered();
    if (focused) {
        const int dir = step_keys();
        if (dir && (dir > 0) != open) pressed = true;
        g_rows.any_focus = true;
        note_focus("more");
        show_whole_row("more", ImGui::GetItemRectMin(), ImGui::GetItemRectMax());
    }
    ImDrawList* dl = ImGui::GetWindowDrawList();
    if (focused || (hovered && !ui.keyboard_last))
        dl->AddRectFilled(ImVec2(p.x - S(8), p.y), ImVec2(p.x + g_row.full + S(4), p.y + h), ImGui::GetColorU32(kRowHot), S(6));
    const float cy = floorf(p.y + h * 0.5f), r = floorf(b * 0.26f), cx = p.x + r + S(2);
    if (open) dl->AddTriangleFilled(ImVec2(cx - r, cy - r * 0.6f), ImVec2(cx + r, cy - r * 0.6f), ImVec2(cx, cy + r * 0.8f), ImGui::GetColorU32(kDim));
    else dl->AddTriangleFilled(ImVec2(cx - r * 0.6f, cy - r), ImVec2(cx + r * 0.8f, cy), ImVec2(cx - r * 0.6f, cy + r), ImGui::GetColorU32(kDim));
    const float ty = floorf(cy - ImGui::GetTextLineHeight() * 0.5f), tx = cx + r + S(12);
    const char* text = T("More", "更多");
    dl->AddText(ImVec2(tx, ty), ImGui::GetColorU32(kText), text);
    if (changed_n > 0) {
        char n[48];
        snprintf(n, sizeof n, T("%d changed", "已更改 %d 项"), changed_n);
        dl->AddText(ImVec2(tx + ImGui::CalcTextSize(text).x + S(18), ty), ImGui::GetColorU32(kDim), n);
    }
    ImGui::Dummy(ImVec2(0, S(2)));
    ImGui::PopID();
    if (pressed) more_set(page, !open);
}

bool at_default(const gt5_setting_def* d)
{
    char v[1200];
    gt5_setting_stored(d->key, v, sizeof v);
    return !v[0] || !strcmp(v, d->def ? d->def : "");
}

void settings_page(int page, const PadEdges& pad)
{
    if (g_show_heading) heading(page_name(page));     // in a low window the page list says which page it is
    if (page == GT5_PAGE_PERFORMANCE) { readout_block(); detail_follow(); }   // [detail]
    plan_rows();
    g_page_rows = 0;
    page_rows(page, pad);

    // the rows in the page's order: main[0..n_main), then under More, each with the heading it comes under
    const gt5_setting_def* row[sizeof g_page_row / sizeof g_page_row[0]];
    const char* group[sizeof g_page_row / sizeof g_page_row[0]];
    static char heads[12][16];
    int n = 0, n_main = -1, n_heads = 0;
    const char* head = nullptr;
    bool used[sizeof g_page_row / sizeof g_page_row[0]] = {};
    for (const char* p = k_order[page]; *p; ) {
        const char* e = strchr(p, ' ');
        const size_t len = e ? (size_t)(e - p) : strlen(p);
        if (*p == '-') { n_main = n; head = nullptr; }
        else if (*p == '#') {
            snprintf(heads[n_heads], sizeof heads[0], "%.*s", (int)len - 1, p + 1);
            head = heads[n_heads++];
        } else
            for (int i = 0; i < g_page_rows; i++)
                if (!used[i] && strlen(g_page_row[i]->key) == len && !strncmp(g_page_row[i]->key, p, len)) {
                    used[i] = true; row[n] = g_page_row[i]; group[n++] = head;
                }
        p += len + (e ? 1 : 0);
    }
    if (n_main < 0) n_main = n;
    for (int i = 0; i < g_page_rows; i++) if (!used[i]) { row[n] = g_page_row[i]; group[n++] = nullptr; }

    head = nullptr;
    const auto draw = [&](int i) {
        if (group[i] && group[i] != head) {
            head = group[i];
            ImGui::Dummy(ImVec2(0, S(4)));
            ImGui::TextColored(kDim, "%s", group_name(head));
            ImGui::Dummy(ImVec2(0, S(2)));
            g_rows.count = 0;
        }
        draw_row(row[i], pad);
    };
    for (int i = 0; i < n_main; i++) draw(i);
    if (n > n_main) {
        bool open = more_open(page);
        int changed_n = 0;
        for (int i = n_main; i < n; i++) {
            if (!at_default(row[i])) changed_n++;
            if (!open && ui.focus_key[0] && !strcmp(ui.focus_key, row[i]->key)) { more_set(page, true); open = true; }   // asked for by name
        }
        more_row(page, open, changed_n);
        g_rows.count = 0;                              // no line right under the switch
        head = nullptr;
        for (int i = n_main; open && i < n; i++) draw(i);
    }
    pending_note();
}

void link_button(const char* text, const char* url, float w)
{
    if (g_rows.first && ui.focus_content) { ImGui::SetKeyboardFocusHere(); ui.focus_content = false; }
    g_rows.first = false;
    ImGui::PushID(text);
    const bool pressed = value_button(text, w, nullptr, true);
    ImGui::PopID();
    if (pressed) { if (url) open_url(url); else open_logs_folder(); }
    if (ImGui::IsItemFocused()) {
        g_rows.any_focus = true;
        note_focus(text);
        show_whole_row(text, ImGui::GetItemRectMin(), ImGui::GetItemRectMax());
    }
}

void about_page()
{
    if (g_show_heading) heading(page_name(GT5_PAGE_ABOUT));
    ImGui::PushFont(nullptr, base_px() * 1.3f);
    ImGui::TextUnformatted(title_text());
    ImGui::PopFont();
    ImGui::Dummy(ImVec2(0, S(8)));
    ImGui::PushTextWrapPos(0.0f);
    ImGui::Text("%s:  %s", T("Version", "版本"), version_text()[0] ? version_text() : T("development build", "开发版本"));   // (launcher) version, devbuild
    gt5_menu_stats st;
    if (stats_get(&st) && st.gpu_name[0]) ImGui::Text("%s:  %s", T("Graphics card", "显卡"), st.gpu_name);
    ImGui::Dummy(ImVec2(0, S(10)));
    ImGui::TextUnformatted(T("Unofficial. Needs your own copy of Gran Turismo 5.", "非官方。需要你自己的 Gran Turismo 5。"));   // (launcher) help.about
    ImGui::PopTextWrapPos();
    ImGui::Dummy(ImVec2(0, S(10)));
    float w = S(380);
    if (w > ImGui::GetContentRegionAvail().x) w = ImGui::GetContentRegionAvail().x;
    link_button(T("Report a problem", "报告问题"), "https://github.com/MormonFTP-hub/gt5-recomp/issues/new/choose", w);   // (launcher) help.*
    link_button(T("FAQ", "常见问题"), "https://github.com/MormonFTP-hub/gt5-recomp#faq", w);
    link_button(T("Changelog", "更新日志"), "https://github.com/MormonFTP-hub/gt5-recomp/blob/main/CHANGELOG.md", w);
    link_button(T("Open logs folder", "打开日志文件夹"), nullptr, w);
    {   // [win] the way to quit with a controller alone
        ImGui::PushID("##quitgame");
        const char* qt = T("Quit game", "退出游戏");
        const bool pressed = value_button(qt, w, nullptr, true);
        ImGui::PopID();
        if (pressed) quit_ask();
        if (ImGui::IsItemFocused()) {
            g_rows.any_focus = true;
            note_focus(qt);
            show_whole_row(qt, ImGui::GetItemRectMin(), ImGui::GetItemRectMax());
        }
    }
    ImGui::Dummy(ImVec2(0, S(8)));
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextColored(kDim, "%s", "Discord: mormonftp");
    ImGui::TextColored(kDim, "Dear ImGui %s (MIT)", ImGui::GetVersion());
    ImGui::PopTextWrapPos();
}

// ---- the key and wheel maps ----------------------------------------------------------------------------

void save_keys()
{
    char b[1200];
    gt5_kb_format(&ui.keys, b, sizeof b);
    gt5_setting_set("PS3_KEYS", b);
    changed();
}
void save_wheel()
{
    char b[600], p[200];
    gt5_wheel_format_buttons(&ui.wheel, b, sizeof b);
    gt5_wheel_format_pedals(&ui.wheel, p, sizeof p);
    gt5_setting_set("PS3_WHEEL_BUTTONS", b);
    gt5_setting_set("PS3_WHEEL_PEDALS", p);
    changed();
}

// Where a map's columns go: the action, its pad button (keys only) and the value on one line when they
// fit, else the value on a second line under the name.
struct MapCols { bool two_lines = false; float b_x = 0, c_x = 0; };
MapCols plan_map(float max_a, float max_b, float max_c)
{
    MapCols m;
    const float full = ImGui::GetContentRegionAvail().x, pad = S(10), gap = S(24);
    const float want_c = max_c < base_px() * 8.0f ? max_c : base_px() * 8.0f;
    m.b_x = floorf(full * 0.40f);
    if (m.b_x < pad + max_a + gap) m.b_x = pad + max_a + gap;
    if (max_b <= 0.0f) m.c_x = m.b_x;
    else {
        m.c_x = floorf(full * 0.66f);
        if (m.c_x < m.b_x + max_b + gap) m.c_x = m.b_x + max_b + gap;
    }
    if (m.c_x + want_c > full - pad) {
        m.two_lines = true;
        m.b_x = pad;
        m.c_x = max_b > 0.0f ? floorf(full * 0.45f) : pad + S(20);
    }
    return m;
}

// A row of a map: its texts over one thing the focus can rest on. Returns true when it was pressed;
// *focused and *right_click say the rest.
bool map_row(int id, int row_index, const char* a, const char* b, const char* c, const ImVec4& c_col, bool waiting, const MapCols& cols,
             bool* focused, bool* right_click)
{
    ImGui::PushID(id);
    if (ui.focus_row == row_index || (ui.focus_content && g_rows.first && ui.focus_row < 0)) {
        ImGui::SetKeyboardFocusHere();
        ui.focus_content = false; ui.focus_row = -1;
    }
    g_rows.first = false;
    const float full = ImGui::GetContentRegionAvail().x;
    const ImVec2 at = ImGui::GetCursorPos();
    const float line = ImGui::GetTextLineHeight(), pad_x = S(10);
    const float fp = ImGui::GetStyle().FramePadding.y;
    const float h = cols.two_lines ? fp * 2.0f + line * 2.0f + S(4) : ImGui::GetFrameHeight();
    if (waiting) ImGui::PushStyleColor(ImGuiCol_Header, kAccent);
    const bool pressed = ImGui::Selectable("##row", waiting, ImGuiSelectableFlags_AllowOverlap, ImVec2(full, h));
    if (waiting) ImGui::PopStyleColor();
    *focused = ImGui::IsItemFocused();
    *right_click = ImGui::IsItemHovered() && ImGui::IsMouseClicked(ImGuiMouseButton_Right);
    if (*focused) { char id[16]; snprintf(id, sizeof id, "row%d", row_index); note_focus(id); show_whole_row(id, ImGui::GetItemRectMin(), ImGui::GetItemRectMax()); }
    const ImVec2 end = ImGui::GetCursorPos();
    char fa[200], fb[200], fc[200];
    if (!cols.two_lines) {
        const float y = at.y + (h - line) * 0.5f;
        ImGui::SetCursorPos(ImVec2(at.x + pad_x, y));
        ImGui::TextUnformatted(fit_text(a, (b && *b ? cols.b_x : cols.c_x) - pad_x - S(12), fa, sizeof fa));
        if (b && *b) {
            ImGui::SetCursorPos(ImVec2(at.x + cols.b_x, y));
            ImGui::TextColored(kDim, "%s", fit_text(b, cols.c_x - cols.b_x - S(12), fb, sizeof fb));
        }
        ImGui::SetCursorPos(ImVec2(at.x + cols.c_x, y));
        ImGui::TextColored(c_col, "%s", fit_text(c, full - cols.c_x - pad_x, fc, sizeof fc));
    } else {
        // the name on the first line; under it the pad button (dim) and the value
        const float y1 = at.y + fp, y2 = at.y + fp + line + S(4);
        ImGui::SetCursorPos(ImVec2(at.x + pad_x, y1));
        ImGui::TextUnformatted(fit_text(a, full - pad_x * 2.0f, fa, sizeof fa));
        if (b && *b) {
            ImGui::SetCursorPos(ImVec2(at.x + pad_x, y2));
            ImGui::TextColored(kDim, "%s", fit_text(b, cols.c_x - pad_x - S(12), fb, sizeof fb));
        }
        ImGui::SetCursorPos(ImVec2(at.x + cols.c_x, y2));
        ImGui::TextColored(c_col, "%s", fit_text(c, full - cols.c_x - pad_x, fc, sizeof fc));
    }
    ImGui::SetCursorPos(ImVec2(at.x, end.y - ImGui::GetStyle().ItemSpacing.y * 0.6f));
    ImGui::Dummy(ImVec2(0, 0));
    ImGui::PopID();
    if (*focused) g_rows.any_focus = true;
    return pressed;
}

void note_text(const char* text)
{
    ImGui::PushFont(nullptr, help_px());
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextColored(kDim, "%s", text);
    ImGui::PopTextWrapPos();
    ImGui::PopFont();
}

void keys_screen(const PadEdges& pad)
{
    heading(T("Keyboard keys", "键盘按键"));                                                       // (launcher) kb.title
    note_text(help_keys());
    float rw = S(300);
    if (rw > ImGui::GetContentRegionAvail().x) rw = ImGui::GetContentRegionAvail().x;
    if (value_button(T("Reset", "重置"), rw, nullptr, true)) { bind_cancel(); gt5_kb_defaults(&ui.keys); save_keys(); }   // (launcher) kb.reset
    if (ImGui::IsItemFocused()) { g_rows.any_focus = true; note_focus("reset"); }
    ImGui::Dummy(ImVec2(0, S(4)));

    char keys[GT5_KB_BUTTONS][160];
    float max_a = 0, max_b = 0, max_c = ImGui::CalcTextSize(T("Press a key...", "请按一个键...")).x;
    for (int b = 0; b < GT5_KB_BUTTONS; b++) {
        size_t n = 0;
        keys[b][0] = 0;
        for (int k = 0; k < gt5_kb_count(&ui.keys, b); k++)
            n += (size_t)snprintf(keys[b] + n, sizeof keys[b] - n, "%s%s", k ? "  /  " : "", gt5_kb_pretty(ui.keys.key[b][k]));
        if (!n) snprintf(keys[b], sizeof keys[b], "%s", T("(no key)", "（无按键）"));   // (launcher) kb.none
        const float wa = ImGui::CalcTextSize(TR(gt5_kb_action_label(b, ui.zh))).x, wb = ImGui::CalcTextSize(TR(gt5_kb_button_label(b, ui.zh))).x;
        const float wc = ImGui::CalcTextSize(keys[b]).x;
        if (wa > max_a) max_a = wa;
        if (wb > max_b) max_b = wb;
        if (wc > max_c) max_c = wc;
    }
    const MapCols cols = plan_map(max_a, max_b, max_c);
    for (int b = 0; b < GT5_KB_BUTTONS; b++) {
        if (b == GT5_KB_FIRST_STICK) {
            ImGui::Dummy(ImVec2(0, S(6)));
            ImGui::TextColored(kDim, "%s", T("Sticks (full tilt)", "摇杆（推到底）"));                    // (launcher) kb.stick
        }
        if (b == GT5_KB_FIRST_WHEEL) {   // [rtakeys]
            ImGui::Dummy(ImVec2(0, S(6)));
            note_text(T("Only with the Driving Force GT wheel model.",
                        "仅用于 Driving Force GT 方向盘型号。"));   // (launcher) kb.wheel
        }
        const bool waiting = ui.bind == BIND_KEY_ROW && ui.bind_row == b;
        const bool has_key = gt5_kb_count(&ui.keys, b) > 0;
        bool focused = false, rclick = false;
        const bool pressed = map_row(b, b, TR(gt5_kb_action_label(b, ui.zh)), TR(gt5_kb_button_label(b, ui.zh)),
                                     waiting ? T("Press a key...", "请按一个键...") : keys[b],   // (launcher) kb.press
                                     waiting || has_key ? kText : kDim, waiting, cols, &focused, &rclick);
        if (ui.bind == BIND_NONE) {
            if (pressed) bind_begin(BIND_KEY_ROW, b, false);
            else if (rclick || (focused && (pad.square || ImGui::IsKeyPressed(ImGuiKey_Insert, false)))) bind_begin(BIND_KEY_ROW, b, true);
            else if (focused && (pad.triangle || ImGui::IsKeyPressed(ImGuiKey_Delete, false))) { gt5_kb_clear(&ui.keys, b); save_keys(); }
        }
    }
    ImGui::Dummy(ImVec2(0, S(6)));
    note_text(T("Left View, Right View, Flash Lights: set a button in the game first.",
                "Left View、Right View、Flash Lights：先在游戏内设置按键。"));   // (launcher) kb.views, shortened
}

// text contains part (both as typed), ignoring case
static bool contains_nocase(const char* text, const char* part)
{
    const size_t n = strlen(part);
    if (!n) return false;
    for (const char* t = text; *t; t++)
        if (!_strnicmp(t, part, n)) return true;
    return false;
}

// Pedals or buttons that are a USB device of their own (a direct-drive base with separate pedals, a rim
// or a button box on its own USB): which device they're read from. Enter or Cross: the next game
// controller found; Delete or Triangle: the wheel's own. The rows below then map that device's axes and
// buttons (wheel_host_win.c reads them from it). [shifter] An H-shifter on its own USB: the gears' device;
// "wheel" there is the wheel's own (a shifter plugged into the wheel while the buttons are a box of their own).
static void wheel_device_rows(const PadEdges& pad, const gt5_menu_wheel& w, bool have)
{
    static const char* const key[3] = { "PS3_WHEEL_PEDAL_DEVICE", "PS3_WHEEL_BUTTON_DEVICE", "PS3_WHEEL_SHIFTER_DEVICE" };
    const char* const label[3] = { T("Pedals from", "踏板来自"), T("Buttons from", "按钮来自"), T("Shifter from", "排挡杆来自") };
    char cur[3][128], val[3][192];
    float max_a = 0, max_c = 0;
    for (int x = 0; x < 3; x++) {
        gt5_setting_stored(key[x], cur[x], sizeof cur[x]);
        if (!cur[x][0] || !_stricmp(cur[x], "wheel")) snprintf(val[x], sizeof val[x], "%s", T("Wheel", "方向盘"));
        else {
            bool there = !have;   // no list to tell without a wheel
            for (int i = 0; i < w.devices && i < GT5_MENU_WHEEL_DEVICES; i++)
                if (contains_nocase(w.device[i], cur[x])) there = true;
            snprintf(val[x], sizeof val[x], there ? "%s" : T("%s (not connected)", "%s（未连接）"), cur[x]);
        }
        const float wa = ImGui::CalcTextSize(label[x]).x, wc = ImGui::CalcTextSize(val[x]).x;
        if (wa > max_a) max_a = wa;
        if (wc > max_c) max_c = wc;
    }
    const MapCols cols = plan_map(max_a, 0.0f, max_c);
    for (int x = 0; x < 3; x++) {
        bool focused = false, rclick = false;
        const bool pressed = map_row(2000 + x, GT5_WHEEL_BUTTONS + 3 + x, label[x], "", val[x], cur[x][0] ? kText : kDim, false, cols,
                                     &focused, &rclick);
        if (ui.bind == BIND_NONE) {
            if (pressed && have) {
                // the game controllers found, the wheel itself left out; after the last one: the wheel's own
                const char* opt[GT5_MENU_WHEEL_DEVICES];
                int n = 0, at = -1;
                for (int i = 0; i < w.devices && i < GT5_MENU_WHEEL_DEVICES; i++) {
                    if (!w.device[i][0] || !_stricmp(w.device[i], w.name)) continue;
                    if (cur[x][0] && !_strnicmp(w.device[i], cur[x], sizeof w.device[i] - 1)) at = n;   // names kept to 63 bytes
                    opt[n++] = w.device[i];
                }
                const char* next = at + 1 < n ? opt[at + 1] : "";
                gt5_setting_set(key[x], next);
                changed();
            } else if (focused && (pad.triangle || ImGui::IsKeyPressed(ImGuiKey_Delete, false))) {
                gt5_setting_set(key[x], "");
                changed();
            }
        }
    }
}

void wheel_screen(const PadEdges& pad)
{
    heading(T("Wheel buttons and pedals", "方向盘按钮和踏板"));
    gt5_menu_wheel w;
    const bool have = wheel_get(&w);
    note_text(help_wheel());
    ImGui::PushTextWrapPos(0.0f);
    if (have) ImGui::TextColored(kLive, "%s  %s", T("Reading:", "正在读取："), w.name[0] ? w.name : T("a steering wheel", "方向盘"));
    else ImGui::TextColored(kNext, "%s", T("No wheel found. Connect it, then restart the game.",
                                           "未找到方向盘。请连接后重启游戏。"));
    if (have && w.pedals[0])
        ImGui::TextColored(w.pedals_found ? kLive : kNext, "%s  %s%s", T("Pedals:", "踏板："), w.pedals,
                           w.pedals_found ? "" : T(" (not connected)", "（未连接）"));
    if (have && w.buttons[0])
        ImGui::TextColored(w.buttons_found ? kLive : kNext, "%s  %s%s", T("Buttons:", "按钮："), w.buttons,
                           w.buttons_found ? "" : T(" (not connected)", "（未连接）"));
    if (have && w.shifter[0])
        ImGui::TextColored(w.shifter_found ? kLive : kNext, "%s  %s%s", T("Shifter:", "排挡杆："), w.shifter,
                           w.shifter_found ? "" : T(" (not connected)", "（未连接）"));
    {   // [inl] the wheel's profile (GT5\controls, made on the launcher's Controls page): the rows below still win over it
        const char* prof = inl_profile_in_use(1);
        if (have && prof && prof[0]) ImGui::TextColored(kLive, "%s  %s", T("Profile:", "配置文件："), prof);
    }
    ImGui::PopTextWrapPos();
    note_text(T("Needs a restart.", "需要重启游戏。"));
    ImGui::Dummy(ImVec2(0, S(4)));
    wheel_device_rows(pad, w, have);
    ImGui::Dummy(ImVec2(0, S(6)));

    // a wait ends by itself
    if ((ui.bind == BIND_WHEEL_BUTTON || ui.bind == BIND_WHEEL_PEDAL) && now_s() - ui.bind_t0 > 10.0) bind_cancel();
    if (ui.bind == BIND_WHEEL_BUTTON && have) {
        // [wheelbind] a button that was down when the wait began (the Cross that chose the row) counts once it is let go
        for (int i = 0; i < (int)sizeof w.button; i++)
            if (!w.button[i]) ui.bind_wheel0.button[i] = 0;
        for (int d = 0; d < w.devices && d < GT5_MENU_WHEEL_DEVICES; d++)
            if (w.device_read[d] && ui.bind_wheel0.device_read[d] && !strcmp(w.device[d], ui.bind_wheel0.device[d]))
                ui.bind_wheel0.device_buttons[d] &= w.device_buttons[d];
        // [shifter] the gears (gear1..gear6, gearr) are all read from one device: the one the gear was put in on.
        // [paddles] R1 / L1 (shift up / down) can be on that device too: paddles on a USB cable of their own (#120).
        const bool gear = !strncmp(gt5_wheel_button(ui.bind_row), "gear", 4);
        const bool paddle = !strcmp(gt5_wheel_button(ui.bind_row), "r1") || !strcmp(gt5_wheel_button(ui.bind_row), "l1");
        bool got = false;
        for (int i = 0; i < (int)sizeof w.button && !got; i++)
            if (w.button[i] && !ui.bind_wheel0.button[i]) {
                ui.wheel.btn[ui.bind_row] = i + 1;
                ui.wheel.sh[ui.bind_row] = 0;
                if (gear && !w.shifter_paddles) gt5_setting_set("PS3_WHEEL_SHIFTER_DEVICE", "");
                got = true;
            }
        if (!got && (gear || paddle)) {
            // a button that went down on another game controller: a shifter on its own USB, or one plugged into the
            // wheel while the buttons come from a box of their own (Buttons from); [paddles] or paddles of their own
            char bdev[128];
            gt5_setting_stored("PS3_WHEEL_BUTTON_DEVICE", bdev, sizeof bdev);
            for (int d = 0; d < w.devices && d < GT5_MENU_WHEEL_DEVICES && !got; d++) {
                if (!w.device_read[d] || !ui.bind_wheel0.device_read[d] || strcmp(w.device[d], ui.bind_wheel0.device[d])) continue;
                const bool is_wheel = !_stricmp(w.device[d], w.name);
                if (bdev[0] ? contains_nocase(w.device[d], bdev) : is_wheel) continue;   // the buttons' own: read above
                const unsigned long long down = w.device_buttons[d] & ~ui.bind_wheel0.device_buttons[d];
                for (int b = 0; b < 64 && !got; b++)
                    if (down & (1ull << b)) {
                        ui.wheel.btn[ui.bind_row] = b + 1;
                        ui.wheel.sh[ui.bind_row] = (unsigned char)paddle;
                        gt5_setting_set("PS3_WHEEL_SHIFTER_DEVICE", is_wheel ? "wheel" : w.device[d]);
                        got = true;
                    }
            }
        }
        if (got) { bind_cancel(); save_wheel(); }
    }
    // A pedal is taken from whichever game controller moved, and that device is kept for it (a player's brake is one
    // USB device, his throttle and clutch another): every controller's axes come with the wheel (wheel_host_win.c).
    static const char* const pedal_dev_key[3] = { "PS3_WHEEL_THROTTLE_DEVICE", "PS3_WHEEL_BRAKE_DEVICE", "PS3_WHEEL_CLUTCH_DEVICE" };
    if (ui.bind == BIND_WHEEL_PEDAL && have) {
        bool got = false;
        for (int i = 0; i < w.devices && i < GT5_MENU_WHEEL_DEVICES && !got; i++) {
            if (!w.device_read[i] || !ui.bind_wheel0.device_read[i] || strcmp(w.device[i], ui.bind_wheel0.device[i])) continue;
            for (int a = 0; a < GT5_WHEEL_AXES; a++) {
                if (fabsf(w.device_axis[i][a] - ui.bind_wheel0.device_axis[i][a]) <= 0.5f) continue;
                ui.wheel.pedal_axis[ui.bind_row] = a;
                // the wheel itself: "wheel"; the pedals' device (Pedals from): nothing of its own; else that device
                char all[128];
                gt5_setting_stored("PS3_WHEEL_PEDAL_DEVICE", all, sizeof all);
                const char* dev = !_stricmp(w.device[i], w.name) ? "wheel" : (all[0] && contains_nocase(w.device[i], all)) ? "" : w.device[i];
                gt5_setting_set(pedal_dev_key[ui.bind_row], dev);
                got = true;
                break;
            }
        }
        if (!got)   // no list of controllers: the pedals' device's axes, as before
            for (int a = 0; a < GT5_WHEEL_AXES; a++)
                if (fabsf(w.axis[a] - ui.bind_wheel0.axis[a]) > 0.5f) { ui.wheel.pedal_axis[ui.bind_row] = a; got = true; break; }
        if (got) { bind_cancel(); save_wheel(); }
    }

    // the values, for the columns
    char pedal_val[3][128], btn_val[GT5_WHEEL_BUTTONS][64];
    float max_a = 0, max_c = ImGui::CalcTextSize(T("Press a button...", "请按下按钮...")).x;
    if (ImGui::CalcTextSize(T("Shift into the gear...", "请挂入该挡位...")).x > max_c)
        max_c = ImGui::CalcTextSize(T("Shift into the gear...", "请挂入该挡位...")).x;
    for (int p = 0; p < 3; p++) {
        const int a = ui.wheel.pedal_axis[p];
        char dev[96];
        gt5_setting_stored(pedal_dev_key[p], dev, sizeof dev);
        if (a == -2) snprintf(pedal_val[p], sizeof pedal_val[p], "%s", T("Default", "默认"));
        else if (a == -1) snprintf(pedal_val[p], sizeof pedal_val[p], "%s", T("None", "无"));
        else snprintf(pedal_val[p], sizeof pedal_val[p], "%s %s%s%s%s", T("Axis", "轴"), gt5_wheel_axis(a), ui.wheel.pedal_inv[p] ? T(", reversed", "，反向") : "",
                      dev[0] && _stricmp(dev, "wheel") ? "  ·  " : "", dev[0] && _stricmp(dev, "wheel") ? dev : "");
        const float wa = ImGui::CalcTextSize(TR(gt5_wheel_pedal_label(p, ui.zh))).x, wc = ImGui::CalcTextSize(pedal_val[p]).x;
        if (wa > max_a) max_a = wa;
        if (wc > max_c) max_c = wc;
    }
    char shifter_dev[96];
    gt5_setting_stored("PS3_WHEEL_SHIFTER_DEVICE", shifter_dev, sizeof shifter_dev);
    const bool shifter_own = shifter_dev[0] && _stricmp(shifter_dev, "wheel");
    const bool sh_paddles = have && w.shifter_paddles;   // [paddles] that device gives R1 / L1, not the gears
    for (int i = 0; i < GT5_WHEEL_BUTTONS; i++) {
        const int n = ui.wheel.btn[i];
        const char* const bn = gt5_wheel_button(i);
        const bool paddle_row = !strcmp(bn, "r1") || !strcmp(bn, "l1");
        const bool on_shifter = shifter_own && (!strncmp(bn, "gear", 4) ? !sh_paddles
                                                : n > 0 ? ui.wheel.sh[i] != 0 : paddle_row && sh_paddles);
        if (n < 0 && on_shifter) snprintf(btn_val[i], sizeof btn_val[i], "%s", T("Default", "默认"));
        else if (n < 0) snprintf(btn_val[i], sizeof btn_val[i], "%s", T("Default", "默认"));
        else if (n == 0) snprintf(btn_val[i], sizeof btn_val[i], "%s", T("None", "无"));
        else if (on_shifter) snprintf(btn_val[i], sizeof btn_val[i], T("Shifter button %d", "排挡杆按钮 %d"), n);
        else snprintf(btn_val[i], sizeof btn_val[i], T("Button %d", "按钮 %d"), n);
        const float wa = ImGui::CalcTextSize(TR(gt5_wheel_button_label(i, ui.zh))).x, wc = ImGui::CalcTextSize(btn_val[i]).x;
        if (wa > max_a) max_a = wa;
        if (wc > max_c) max_c = wc;
    }
    const MapCols cols = plan_map(max_a, 0.0f, max_c);

    ImGui::TextColored(kDim, "%s", T("Pedals", "踏板"));
    for (int p = 0; p < 3; p++) {
        const int a = ui.wheel.pedal_axis[p];
        const bool waiting = ui.bind == BIND_WHEEL_PEDAL && ui.bind_row == p;
        bool focused = false, rclick = false;
        const bool pressed = map_row(1000 + p, GT5_WHEEL_BUTTONS + p, TR(gt5_wheel_pedal_label(p, ui.zh)), "",
                                     waiting ? T("Press the pedal...", "请踩下踏板...") : pedal_val[p], waiting || a != -2 ? kText : kDim, waiting, cols,
                                     &focused, &rclick);
        if (ui.bind == BIND_NONE) {
            if (pressed && have) bind_begin(BIND_WHEEL_PEDAL, p, false);
            else if (rclick || (focused && (pad.square || ImGui::IsKeyPressed(ImGuiKey_Insert, false)))) { if (a >= 0) { ui.wheel.pedal_inv[p] = !ui.wheel.pedal_inv[p]; save_wheel(); } }
            else if (focused && (pad.triangle || ImGui::IsKeyPressed(ImGuiKey_Delete, false))) { ui.wheel.pedal_axis[p] = -2; ui.wheel.pedal_inv[p] = 0; gt5_setting_set(pedal_dev_key[p], ""); save_wheel(); }
        }
    }
    ImGui::Dummy(ImVec2(0, S(6)));
    ImGui::TextColored(kDim, "%s", T("Buttons", "按钮"));
    for (int i = 0; i < GT5_WHEEL_BUTTONS; i++) {
        const int n = ui.wheel.btn[i];
        const bool waiting = ui.bind == BIND_WHEEL_BUTTON && ui.bind_row == i;
        bool focused = false, rclick = false;
        const char* wait_text = !strncmp(gt5_wheel_button(i), "gear", 4) ? T("Shift into the gear...", "请挂入该挡位...")
                                                                          : T("Press a button...", "请按下按钮...");
        const bool pressed = map_row(i, i, TR(gt5_wheel_button_label(i, ui.zh)), "",
                                     waiting ? wait_text : btn_val[i], waiting || n >= 0 ? kText : kDim, waiting, cols,
                                     &focused, &rclick);
        if (ui.bind == BIND_NONE) {
            if (pressed && have) bind_begin(BIND_WHEEL_BUTTON, i, false);
            else if (rclick || (focused && (pad.square || ImGui::IsKeyPressed(ImGuiKey_Insert, false)))) { ui.wheel.btn[i] = 0; ui.wheel.sh[i] = 0; save_wheel(); }
            else if (focused && (pad.triangle || ImGui::IsKeyPressed(ImGuiKey_Delete, false))) { ui.wheel.btn[i] = -1; ui.wheel.sh[i] = 0; save_wheel(); }
        }
    }
}

// ---- the bottom: the keys ----------------------------------------------------------------------------------------

// The keys, in small text at the bottom: as many on a line as fit, on as many lines as it takes.
struct Hints { const char* part[6]; int n; float sep; };
Hints hints_now(char* close, size_t cap)
{
    char key[32], name[48];
    gt5_setting_stored("GT5_MENU_KEY", key, sizeof key);
    key_names(key, name, sizeof name);
    snprintf(close, cap, T("%s  close", "%s  关闭"), name);
    Hints h;
    h.part[0] = T("Up / Down  move", "上 / 下  移动");
    h.part[1] = T("Left / Right  change", "左 / 右  更改");
    h.part[2] = T("Enter or Cross  choose", "Enter 或 ✕  选择");
    h.part[3] = T("Esc or Circle  back", "Esc 或 ○  返回");
    h.part[4] = T("L1 / R1 or Page Up / Down  page", "L1 / R1 或 Page Up / Down  翻页");
    h.part[5] = close;
    h.n = 6;
    h.sep = S(28);
    return h;
}
// A low window keeps the keys to one line: what doesn't fit goes, the page keys first, then Left /
// Right, then the closing key (Up / Down, Enter and Esc always stay).
void hints_one_line(Hints* h, float width)
{
    static const int drop_order[3] = { 4, 1, 5 };
    for (int k = 0; k < 3; k++) {
        float total = 0.0f;
        for (int i = 0; i < h->n; i++) total += (i ? h->sep : 0.0f) + ImGui::CalcTextSize(h->part[i]).x;
        if (total <= width) return;
        const char* drop = nullptr;
        switch (drop_order[k]) {                 // the parts as hints_now() made them
        case 4: drop = T("L1 / R1 or Page Up / Down  page", "L1 / R1 或 Page Up / Down  翻页"); break;
        case 1: drop = T("Left / Right  change", "左 / 右  更改"); break;
        default: drop = h->part[h->n - 1]; break;
        }
        int j = 0;
        for (int i = 0; i < h->n; i++) if (h->part[i] != drop) h->part[j++] = h->part[i];
        h->n = j;
    }
}
int hint_lines(const Hints& h, float width)
{
    int lines = 1;
    float x = 0.0f;
    for (int i = 0; i < h.n; i++) {
        const float w = ImGui::CalcTextSize(h.part[i]).x;
        if (x > 0.0f && x + h.sep + w > width) { lines++; x = 0.0f; }
        x += (x > 0.0f ? h.sep : 0.0f) + w;
    }
    return lines;
}
void hint_draw(const Hints& h, float width)
{
    float x = 0.0f;
    for (int i = 0; i < h.n; i++) {
        const float w = ImGui::CalcTextSize(h.part[i]).x;
        if (x > 0.0f && x + h.sep + w <= width) { ImGui::SameLine(0.0f, h.sep); x += h.sep + w; }
        else x = w;
        ImGui::TextColored(kDim, "%s", h.part[i]);
    }
}

}  // namespace

// [photo] [campath] Photo Mode's and the camera path's own words in the menu's language (gt5_photo.h).
const char* menu_text(const char* en, const char* zh) { return T(en, zh); }

#include "gt5_hud_edit_ui.h"   // [hudlay] the race display as placed: the port's pieces, sector times, fuel, the Race display screen

// ---- language ------------------------------------------------------------------------------------------
// GT5_MENU_LANG, else the launcher's GT5_LAUNCHER_LANG; "" there is the launcher's "Same as Windows": Windows'
// display language when the menu has it, else English.
void ui_set_lang(const char* code)
{
    char b[16];
    snprintf(b, sizeof b, "%s", code ? code : "");
    if (!b[0]) {
        const char* w = "en";
        switch (PRIMARYLANGID(GetUserDefaultUILanguage())) {
        case LANG_CHINESE:    w = "zh"; break;
        case LANG_SPANISH:    w = "es"; break;
        case LANG_PORTUGUESE: w = "pt-br"; break;
        case LANG_FRENCH:     w = "fr"; break;
        case LANG_ITALIAN:    w = "it"; break;
        case LANG_GERMAN:     w = "de"; break;
        default: break;
        }
        snprintf(b, sizeof b, "%s", w);
    }
    ui.zh = !_stricmp(b, "zh");
    ui.lang = nullptr;
    for (const gt5_lang_table& t : k_lang_tables)
        if (t.count > 0 && !_stricmp(b, t.code)) ui.lang = &t;
    static char logged[16] = "?";
    if (strcmp(logged, b)) {
        snprintf(logged, sizeof logged, "%s", b);
        if (ui.lang) fprintf(stderr, "[menu] language %s: %d texts, \"Display\" = \"%s\"\n", b, ui.lang->count, TR("Display"));
        else fprintf(stderr, "[menu] language %s\n", ui.zh ? "zh" : "en");
    }
}

// ---- style ---------------------------------------------------------------------------------------------

void ui_apply_style(float scale)
{
    ImGuiStyle st;
    ImGui::StyleColorsDark(&st);
    st.WindowRounding = 12; st.ChildRounding = 8; st.FrameRounding = 6; st.PopupRounding = 8; st.GrabRounding = 6; st.ScrollbarRounding = 8;
    st.WindowPadding = ImVec2(24, 20); st.FramePadding = ImVec2(12, 7); st.ItemSpacing = ImVec2(12, 8); st.ItemInnerSpacing = ImVec2(8, 6);
    st.ScrollbarSize = 14; st.GrabMinSize = 18;
    st.WindowBorderSize = 1; st.ChildBorderSize = 0; st.FrameBorderSize = 0; st.PopupBorderSize = 1;
    st.SelectableTextAlign = ImVec2(0.0f, 0.5f);
    st.Colors[ImGuiCol_Text] = kText;
    st.Colors[ImGuiCol_TextDisabled] = ImVec4(kDim.x, kDim.y, kDim.z, 0.55f);
    st.Colors[ImGuiCol_WindowBg] = kBg;
    st.Colors[ImGuiCol_ChildBg] = ImVec4(0, 0, 0, 0);
    st.Colors[ImGuiCol_PopupBg] = ImVec4(0.105f, 0.115f, 0.150f, 1.0f);   // an open list is solid: the rows behind it must not show through
    st.Colors[ImGuiCol_Border] = kLine;
    st.Colors[ImGuiCol_FrameBg] = kPanel;
    st.Colors[ImGuiCol_FrameBgHovered] = kNavHot;
    st.Colors[ImGuiCol_FrameBgActive] = kLine;
    st.Colors[ImGuiCol_Button] = kPanel;
    st.Colors[ImGuiCol_ButtonHovered] = kNavHot;
    st.Colors[ImGuiCol_ButtonActive] = kAccent;
    st.Colors[ImGuiCol_Header] = kNavHot;
    st.Colors[ImGuiCol_HeaderHovered] = kNavHot;
    st.Colors[ImGuiCol_HeaderActive] = kAccent;
    st.Colors[ImGuiCol_CheckMark] = kAccentHot;
    st.Colors[ImGuiCol_SliderGrab] = kAccent;
    st.Colors[ImGuiCol_SliderGrabActive] = kAccentHot;
    st.Colors[ImGuiCol_Separator] = kLine;
    st.Colors[ImGuiCol_ScrollbarBg] = ImVec4(0, 0, 0, 0);
    st.Colors[ImGuiCol_ScrollbarGrab] = kNavHot;
    st.Colors[ImGuiCol_ScrollbarGrabHovered] = kLine;
    st.Colors[ImGuiCol_ScrollbarGrabActive] = kDim;
    st.Colors[ImGuiCol_NavCursor] = kBlue;
    st.Colors[ImGuiCol_PlotLines] = kLive;
    st.ScaleAllSizes(scale);
    st.FontSizeBase = 22.0f * scale;
    ImGui::GetStyle() = st;
}

int page_of(const gt5_setting_def* d) { return page_of_row(d); }

void ui_opened()
{
    ui.sub = SUB_NONE;
    ui.bind = BIND_NONE;
    ui.in_content = false;
    ui.focus_nav = true;
    ui.focus_content = false;
    ui.focus_key[0] = 0;
    ui.focus_row = -1;
    ui.popup_was_open = false;
    ui.scrolled_to[0] = 0;
    ui.shown_page = -1;
    // Vulkan can only be picked once the launcher has built it into gt5.exe (then SDL2.dll sits next to it).
    wchar_t exe[MAX_PATH];
    const DWORD n = GetModuleFileNameW(nullptr, exe, MAX_PATH);
    if (n && n < MAX_PATH - 12) {
        wchar_t* cut = wcsrchr(exe, L'\\');
        if (cut) { wcscpy_s(cut + 1, (size_t)(MAX_PATH - (cut + 1 - exe)), L"SDL2.dll");
                   gt5_setting_choice_enable("GT5_RENDERER", "vulkan", GetFileAttributesW(exe) != INVALID_FILE_ATTRIBUTES); }
    }
}

void ui_key_taken(const char* name)
{
    if (ui.bind == BIND_KEY_ROW) {
        ui.focus_row = ui.bind_row;
        if (name) { gt5_kb_bind(&ui.keys, ui.bind_row, name, ui.bind_add); save_keys(); }
    } else if (ui.bind == BIND_MENU_KEY) {
        if (name && strncmp(name, "Mouse", 5)) { gt5_setting_set("GT5_MENU_KEY", !strcmp(name, "F1") ? "" : name); note_changed(); }
        snprintf(ui.focus_key, sizeof ui.focus_key, "GT5_MENU_KEY");
    } else if (ui.bind == BIND_FREECAM_KEY) {
        // [freecam] Delete or Backspace: no key (the row above still switches it)
        if (name && strncmp(name, "Mouse", 5)) {
            const bool none = !_stricmp(name, "Delete") || !_stricmp(name, "Backspace");
            gt5_setting_set("GT5_FREECAM_KEY", none ? "none" : !strcmp(name, "F6") ? "" : name);
            note_changed();
        }
        snprintf(ui.focus_key, sizeof ui.focus_key, "GT5_FREECAM_KEY");
    } else if (ui.bind == BIND_AUTOPILOT_KEY) {
        // [autopilot] Delete or Backspace: no key, as at the start
        if (name && strncmp(name, "Mouse", 5)) {
            gt5_setting_set("GT5_AUTOPILOT_KEY", !_stricmp(name, "Delete") || !_stricmp(name, "Backspace") ? "" : name);
            note_changed();
        }
        snprintf(ui.focus_key, sizeof ui.focus_key, "GT5_AUTOPILOT_KEY");
    }
    ui.bind = BIND_NONE;
}

// ---- the corner readout ---------------------------------------------------------------------------------

void ui_build_osd()
{
    sample_fps();
    gt5_menu_stats st;
    if (!stats_get(&st)) return;
    ImGui::SetNextWindowPos(ImVec2(S(16), S(16)));
    ImGui::SetNextWindowBgAlpha(0.55f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(S(12), S(8)));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::Begin("##osd", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings |
                                   ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoMove);
    ImGui::PushFont(nullptr, small_px());
    stats_lines(st, true);
    ImGui::PopFont();
    ImGui::End();
    ImGui::PopStyleVar(2);
}

// ---- [win] "Quit the game?" ------------------------------------------------------------------------------

// Asked over the game (Esc, the window's X, Alt+F4) or over the menu (its About page). Two buttons, No
// with the focus; Enter or Cross takes the one with the focus, Esc or Circle is No, the mouse clicks.
extern "C" long long ps3_savedata_since_ms(void);   // ps3recomp libs/system/cellSaveData.c
void ui_build_quit()
{
    ImGuiIO& io = ImGui::GetIO();
    const float W = io.DisplaySize.x, H = io.DisplaySize.y;
    ImGui::SetNavCursorVisible(ui.keyboard_last);
    ImGui::GetBackgroundDrawList()->AddRectFilled(ImVec2(0, 0), ImVec2(W, H), IM_COL32(4, 6, 10, 150));
    const float b = base_px();
    const char* yes = T("Yes", "是");
    const char* no = T("No", "否");
    const char* q = T("Quit the game?", "退出游戏？");
    float bw = ImGui::CalcTextSize(yes).x > ImGui::CalcTextSize(no).x ? ImGui::CalcTextSize(yes).x : ImGui::CalcTextSize(no).x;
    bw = floorf(bw + S(72));
    ImGui::SetNextWindowPos(ImVec2(floorf(W * 0.5f), floorf(H * 0.5f)), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(S(36), S(28)));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, kNavHot);
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, kBlue);       // not the red: nothing is wrong
    ImGui::Begin("##quit", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                                    ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoScrollbar);
    ImGui::PushFont(nullptr, b * 1.3f);
    const float qw = ImGui::CalcTextSize(q).x;
    const float row = bw * 2.0f + S(16);
    if (row > qw) ImGui::SetCursorPosX(ImGui::GetCursorPosX() + floorf((row - qw) * 0.5f));
    ImGui::TextUnformatted(q);
    ImGui::PopFont();
    // [last-save] The game writes its save at its own moments (after a race's results, in the menus), so say how old
    // the last one is: money won since then is gone with a Yes.
    const long long since = ps3_savedata_since_ms();
    char last[96];
    if (since < 0) snprintf(last, sizeof last, "%s", T("Not saved since the start", "本次启动后还没有存档"));
    else if (since < 60000) snprintf(last, sizeof last, "%s", T("Saved less than a minute ago", "不到一分钟前已存档"));
    else snprintf(last, sizeof last, T("Last saved %d min ago", "上次存档：%d 分钟前"), (int)(since / 60000));
    const float lw = ImGui::CalcTextSize(last).x;
    if (row > lw) ImGui::SetCursorPosX(ImGui::GetCursorPosX() + floorf((row - lw) * 0.5f));
    ImGui::TextUnformatted(last);
    ImGui::Dummy(ImVec2(0, S(14)));
    if (qw > row) ImGui::SetCursorPosX(ImGui::GetCursorPosX() + floorf((qw - row) * 0.5f));
    bool said_yes = ImGui::Button(yes, ImVec2(bw, b * 2.0f));
    ImGui::SameLine(0.0f, S(16));
    if (ui.quit_focus) { ImGui::SetKeyboardFocusHere(); ui.quit_focus = false; }
    bool said_no = ImGui::Button(no, ImVec2(bw, b * 2.0f));
    ImGui::End();
    ImGui::PopStyleColor(2);
    ImGui::PopStyleVar();
    if (ImGui::IsKeyPressed(ImGuiKey_Escape, false) || ImGui::IsKeyPressed(ImGuiKey_GamepadFaceRight, false)) said_no = true;
    if (said_yes) quit_answer(true);
    else if (said_no) quit_answer(false);
}

// ---- [win] the first-start hint ---------------------------------------------------------------------------

void ui_build_hint(float alpha)
{
    ImGuiIO& io = ImGui::GetIO();
    char key[32], name[48], text[160];
    gt5_setting_stored("GT5_MENU_KEY", key, sizeof key);
    key_names(key, name, sizeof name);
    char pad_mode[16];
    gt5_setting_stored("GT5_MENU_PAD", pad_mode, sizeof pad_mode);
    const char* chord = !_stricmp(pad_mode, "off") ? nullptr : !_stricmp(pad_mode, "l3r3") ? "L3+R3" :
                        !_stricmp(pad_mode, "guide") ? T("Xbox button", "Xbox 键") : "Select+Start";
    if (chord && pad_connected()) snprintf(text, sizeof text, T("%s / %s: settings", "%s / %s：设置"), name, chord);
    else snprintf(text, sizeof text, T("%s: settings", "%s：设置"), name);
    ImGui::PushFont(nullptr, base_px());
    const ImVec2 ts = ImGui::CalcTextSize(text);
    ImGui::PopFont();
    const ImVec2 pad(S(16), S(10));
    const float m = S(24);
    ImGui::SetNextWindowPos(ImVec2(floorf(io.DisplaySize.x - m - ts.x - pad.x * 2.0f), floorf(io.DisplaySize.y - m - ts.y - pad.y * 2.0f)));
    ImGui::SetNextWindowBgAlpha(0.72f * alpha);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, pad);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, alpha);
    ImGui::Begin("##hint", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings |
                                    ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoMove);
    ImGui::PushFont(nullptr, base_px());
    ImGui::TextUnformatted(text);
    ImGui::PopFont();
    ImGui::End();
    ImGui::PopStyleVar(3);
}

// ---- notices: a few plain words, top right, while the menu is closed ----------------------------------

void ui_build_notices()
{
    char lines[GT5_NOTICE_COUNT][192];
    const int n = notices_get(lines, GT5_NOTICE_COUNT);
    if (!n) return;
    const ImGuiIO& io = ImGui::GetIO();
    ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x - S(16), S(16)), ImGuiCond_Always, ImVec2(1.0f, 0.0f));
    ImGui::SetNextWindowBgAlpha(0.7f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(S(14), S(10)));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::Begin("##notices", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings |
                                       ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoMove);
    for (int i = 0; i < n; i++) {
        // In the menu's other languages a notice's first line is looked up in the language file; what
        // follows it (a trophy's name, which the game has in its own language) is shown as it is.
        char* rest = strchr(lines[i], '\n');
        if (ui.zh || !ui.lang) { ImGui::TextUnformatted(lines[i]); continue; }
        if (rest) *rest = '\0';
        ImGui::TextUnformatted(TR(lines[i]));
        if (rest) ImGui::TextUnformatted(rest + 1);
    }
    ImGui::End();
    ImGui::PopStyleVar(2);
}

// ---- [carhud] the pedals and steering, the lap time difference: over the game while the player drives ----

// The car's numbers come from gt5_telemetry.cpp (read from the game once per update of its driver). Both
// displays are off unless switched on (GT5_HUD_INPUTS, GT5_HUD_DELTA) and are not drawn with the HUD hidden.
void ui_build_car(bool inputs, bool delta)
{
    Gt5CarState st;
    if (!gt5_car_state_read(&st)) return;
    const ImGuiIO& io = ImGui::GetIO();
    const float W = io.DisplaySize.x, H = io.DisplaySize.y;
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    const PortPlace pin = port_place("inputs"), pdl = port_place("delta");   // [hudlay] as the player placed them
    if (inputs && !pin.hidden) {
        // Bottom right. Two bars that grow from the middle: the steering above (left and right), under it the
        // brake to the left and the accelerator to the right. No words: nothing to translate, nothing to read.
        PortFade fade(dl, pin.alpha);
        const float k = pin.k, pad = S(10) * k, bar = S(11) * k, r = S(3) * k;
        const ImRect box = inputs_box(pin, W, H);
        const ImVec2 p0 = box.Min, p1 = box.Max;
        dl->AddRectFilled(p0, p1, IM_COL32(8, 10, 14, 150), S(6) * k);
        const float x0 = p0.x + pad, x1 = p1.x - pad, xc = floorf((x0 + x1) * 0.5f), half = xc - x0;
        const ImU32 track = IM_COL32(255, 255, 255, 34);
        float y = p0.y + pad;
        dl->AddRectFilled(ImVec2(x0, y), ImVec2(x1, y + bar), track, r);
        const float sx = xc + fminf(fmaxf(st.steer, -1.0f), 1.0f) * half;
        if (fabsf(sx - xc) >= 1.0f)
            dl->AddRectFilled(ImVec2(fminf(xc, sx), y), ImVec2(fmaxf(xc, sx), y + bar), ImGui::GetColorU32(kBlue), r);
        y += bar + S(10) * k;
        dl->AddRectFilled(ImVec2(x0, y), ImVec2(x1, y + bar), track, r);
        if (st.brake > 0.004f)
            dl->AddRectFilled(ImVec2(xc - st.brake * half, y), ImVec2(xc, y + bar), ImGui::GetColorU32(kAccentHot), r);
        if (st.throttle > 0.004f)
            dl->AddRectFilled(ImVec2(xc, y), ImVec2(xc + st.throttle * half, y + bar), ImGui::GetColorU32(kLive), r);
        dl->AddRectFilled(ImVec2(xc - S(1), p0.y + pad - S(3) * k), ImVec2(xc + S(1), p1.y - pad + S(3) * k), IM_COL32(255, 255, 255, 150));
    }
    if (delta && (st.valid & GT5T_DELTA) && !pdl.hidden) {
        // Top centre, under where the rear-view mirror is: this lap against the best whole lap of this drive
        // at the same place on the track. Green: ahead of it. Amber: behind.
        PortFade fade(dl, pdl.alpha);
        char text[24];
        snprintf(text, sizeof text, "%+.2f", st.delta_s);
        const ImRect q = delta_box(pdl, W, H, text);
        dl->AddRectFilled(q.Min, q.Max, IM_COL32(8, 10, 14, 165), S(6) * pdl.k);
        const ImVec4 col = st.delta_s < -0.005f ? kLive : st.delta_s > 0.005f ? kNext : kText;
        ImGui::PushFont(nullptr, delta_px(pdl));
        dl->AddText(ImVec2(q.Min.x + S(14) * pdl.k, q.Min.y + S(6) * pdl.k), ImGui::GetColorU32(col), text);
        ImGui::PopFont();
    }
}

// ---- [radar] the cars around the player's, from above: over the game while the player drives ----------------

// Where the cars are comes from gt5_telemetry.cpp (gt5_radar_read: the race's car list, read with each update of
// the player's driver), with which way each points: every car is drawn turned that way. Off unless switched on
// (GT5_HUD_RADAR), not drawn with the HUD hidden. "near": only while a car is in range (and a moment after the last
// one left, so it doesn't blink). It fades in and out (moonphase's ask, 23 Dec), and so does a car at the edge. Where on the picture: radar_centre. Three looks (GT5_HUD_RADAR_STYLE):
//   standard  the first one: the player's car in the middle pointing up, red; the others blue (amber while one is
//             beside the player), with a light front end; rings at half the range and at the range.
//   cross     after Le Mans Ultimate's (Desturno's pictures, Discord, 6 Dec): no background (v0.1.197, his ask: the
//             dark disc was distracting), thin lines crossing at the player's car fading outward, faint rings, the
//             cars light rounded boxes with a thin dark edge, and an orange cone from the player's car toward each
//             car close by (radar_close), stronger the closer it is, fading outward.
//   minimal   no background: only the cars, outlined (the player's red, the others white), and a red cone.

// How close a car is to touching the player's, for the cone: 1 touching, 0 or less not close. Beside: overlapping
// lengthwise and up to 1.6 m between the sides (the standard look's amber: |ahead| < 4.6, |right| < 3.5); behind or
// ahead: up to 4 m between the bumpers while level sideways; across a corner the larger of the two gaps counts.
float radar_close(const Gt5RadarCar& o)
{
    const float along = fmaxf(fabsf(o.ahead) - 4.6f, 0.0f) / 4.0f, across = fmaxf(fabsf(o.right) - 1.9f, 0.0f) / 1.6f;
    return 1.0f - fmaxf(along, across);
}

// A fan from p toward the angle th (radians as on the screen: 0 right, pi/2 down), half wide to each side, len long:
// col_in at p, turning to col_out and fading to nothing at its end and at its two sides. Dear ImGui's own shapes have
// one colour; this one is written vertex by vertex. All the way round (half = pi): a soft round glow, no sides.
void radar_fan(ImDrawList* dl, ImVec2 p, float th, float half, float len, ImVec4 col_in, ImVec4 col_out)
{
    const bool full = half > 3.0f;
    const int n = full ? 48 : 32;                                          // steps across
    const int rings = 4;
    const float ring[rings] = { 0.12f, 0.35f, 0.65f, 1.0f }, fade[rings] = { 1.0f, 0.8f, 0.42f, 0.0f };   // along: how far, how strong
    const ImVec2 uv = dl->_Data->TexUvWhitePixel;
    dl->PrimReserve(3 * n + (rings - 1) * 6 * n, 1 + rings * (n + 1));
    const unsigned base = dl->_VtxCurrentIdx;                               // after PrimReserve (it may start a new block)
    dl->PrimWriteVtx(p, uv, ImGui::ColorConvertFloat4ToU32(col_in));
    for (int j = 0; j < rings; j++)
        for (int i = 0; i <= n; i++) {
            const float u = (float)i / (float)n * 2.0f - 1.0f, a = th + u * half, f = ring[j];   // u: -1 .. 1 across
            float side = full ? 1.0f : clampf((1.0f - fabsf(u)) * 2.5f, 0.0f, 1.0f);   // the outer 40 % fades, smoothly
            side = side * side * (3.0f - 2.0f * side);
            const ImVec4 col(col_in.x + (col_out.x - col_in.x) * f, col_in.y + (col_out.y - col_in.y) * f,
                             col_in.z + (col_out.z - col_in.z) * f, (col_in.w + (col_out.w - col_in.w) * f) * fade[j] * side);
            dl->PrimWriteVtx(ImVec2(p.x + cosf(a) * len * f, p.y + sinf(a) * len * f), uv, ImGui::ColorConvertFloat4ToU32(col));
        }
    auto v = [&](int j, int i) { return (ImDrawIdx)(base + 1 + j * (n + 1) + i); };
    for (int i = 0; i < n; i++) { dl->PrimWriteIdx((ImDrawIdx)base); dl->PrimWriteIdx(v(0, i)); dl->PrimWriteIdx(v(0, i + 1)); }
    for (int j = 0; j < rings - 1; j++)
        for (int i = 0; i < n; i++) {
            dl->PrimWriteIdx(v(j, i)); dl->PrimWriteIdx(v(j, i + 1)); dl->PrimWriteIdx(v(j + 1, i + 1));
            dl->PrimWriteIdx(v(j, i)); dl->PrimWriteIdx(v(j + 1, i + 1)); dl->PrimWriteIdx(v(j + 1, i));
        }
}

// A car as a box with rounded corners around p, its front along (ux, uy) on the screen, half hl long and hw wide.
void radar_box(ImDrawList* dl, ImVec2 p, float ux, float uy, float hl, float hw, ImU32 col)
{
    const float r = fminf(hw * 0.5f, hl * 0.3f), th = atan2f(uy, ux), q = IM_PI * 0.5f;
    const float vx = -uy, vy = ux;
    auto at = [&](float a, float b) { return ImVec2(p.x + ux * a + vx * b, p.y + uy * a + vy * b); };
    dl->PathArcTo(at(hl - r, r - hw), r, th - q, th, 3);                   // front corners, then the back's
    dl->PathArcTo(at(hl - r, hw - r), r, th, th + q, 3);
    dl->PathArcTo(at(r - hl, hw - r), r, th + q, th + 2.0f * q, 3);
    dl->PathArcTo(at(r - hl, r - hw), r, th + 2.0f * q, th + 3.0f * q, 3);
    dl->PathFillConvex(col);
}

void ui_build_radar(const RadarLook& look)
{
    const float range_m = look.range_m;
    Gt5Radar rd;
    if (!gt5_radar_read(&rd, range_m)) return;
    static double last_near, last_t;
    static float shown;                                            // 0 not there .. 1 there
    const double t = now_s();
    if (rd.count > 0) last_near = t;
    const float dt = (float)(t - last_t);
    last_t = t;
    if (dt > 0.5f) shown = 0.0f;                                   // it wasn't on the picture until now
    const bool there = !look.near_only || rd.count > 0 || t - last_near <= 1.5;
    shown = clampf(shown + fminf(dt, 0.1f) / (there ? 0.25f : -0.4f), 0.0f, 1.0f);
    if (shown <= 0.0f) return;
    const ImGuiIO& io = ImGui::GetIO();
    const float W = io.DisplaySize.x, H = io.DisplaySize.y;
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    const PortPlace pl = port_place("radar");                      // [hudlay] moved, sized, faded or left out
    if (pl.hidden) return;
    PortFade fade(dl, pl.alpha * shown * shown * (3.0f - 2.0f * shown));
    float R;
    ImVec2 c;
    radar_placed(look, pl, W, H, &c, &R);
    const float k = R / range_m;                                   // pixels a metre
    // A car is 4.6 x 1.9 m (half: 2.3 x 0.95), never smaller than a few pixels at a long range.
    const float hl = fmaxf(2.3f * k, S(5.0f)), hw = fmaxf(0.95f * k, S(2.5f));
    if (look.style == 0) {                                         // standard
        dl->AddCircleFilled(c, R, IM_COL32(8, 10, 14, 120), 64);
        dl->AddCircle(c, R * 0.5f, IM_COL32(255, 255, 255, 45), 48, fmaxf(S(1.0f), 1.0f));
        dl->AddCircle(c, R, IM_COL32(255, 255, 255, 70), 64, fmaxf(S(1.5f), 1.0f));
        // ux,uy: along the car on the screen (its front), vx,vy: across it; the front 30 % lighter
        auto car = [&](ImVec2 p, float ux, float uy, ImU32 body, ImU32 front) {
            const float vx = -uy, vy = ux;
            auto at = [&](float a, float b) { return ImVec2(p.x + ux * a + vx * b, p.y + uy * a + vy * b); };
            dl->AddQuadFilled(at(hl, -hw), at(hl, hw), at(-hl, hw), at(-hl, -hw), body);
            dl->AddQuadFilled(at(hl, -hw), at(hl, hw), at(hl * 0.4f, hw), at(hl * 0.4f, -hw), front);
        };
        dl->PushClipRect(ImVec2(c.x - R, c.y - R), ImVec2(c.x + R, c.y + R), true);
        for (int i = rd.count - 1; i >= 0; i--) {                  // the nearest drawn last, on top
            const Gt5RadarCar& o = rd.car[i];
            const bool beside = fabsf(o.ahead) < 4.6f && fabsf(o.right) < 3.5f;
            const float edge = o.dist / range_m;                   // fades over the outer fifth
            const float a = clampf((1.0f - edge) * 5.0f, 0.0f, 1.0f);
            const ImVec4 col = beside ? kNext : kBlue;
            car(ImVec2(c.x + o.right * k, c.y - o.ahead * k), o.dir_right, -o.dir_ahead,
                ImGui::GetColorU32(ImVec4(col.x, col.y, col.z, a)), IM_COL32(255, 255, 255, (int)(110.0f * a)));
        }
        car(c, 0.0f, -1.0f, ImGui::GetColorU32(kAccent), IM_COL32(255, 255, 255, 110));          // the player's, pointing up
        dl->PopClipRect();
        return;
    }
    const bool cross = look.style == 1;
    if (cross) {
        // [bank] no disc behind it: two faint rings and the lines crossing at the player's car, strongest there and
        // fading out to a little past the edge
        dl->AddCircle(c, R * 0.5f, IM_COL32(255, 255, 255, 50), 48, fmaxf(S(1.0f), 1.0f));
        dl->AddCircle(c, R, IM_COL32(255, 255, 255, 40), 64, fmaxf(S(1.0f), 1.0f));
        const ImU32 on = IM_COL32(255, 255, 255, 130), off = IM_COL32(255, 255, 255, 0);
        const float e = floorf(R * 1.12f), w = fmaxf(S(1.0f), 1.0f) * 0.5f;
        dl->AddRectFilledMultiColor(ImVec2(c.x, c.y - w), ImVec2(c.x + e, c.y + w), on, off, off, on);
        dl->AddRectFilledMultiColor(ImVec2(c.x - e, c.y - w), ImVec2(c.x, c.y + w), off, on, on, off);
        dl->AddRectFilledMultiColor(ImVec2(c.x - w, c.y), ImVec2(c.x + w, c.y + e), on, on, off, off);
        dl->AddRectFilledMultiColor(ImVec2(c.x - w, c.y - e), ImVec2(c.x + w, c.y), off, off, on, on);
    }
    dl->PushClipRect(ImVec2(c.x - R, c.y - R), ImVec2(c.x + R, c.y + R), true);
    // The cones under the cars: one toward each car close by, stronger the closer.
    const ImVec4 hot_in = cross ? ImVec4(1.0f, 0.30f, 0.10f, 0.95f) : ImVec4(0.93f, 0.08f, 0.08f, 0.85f);
    const ImVec4 hot_out = cross ? ImVec4(1.0f, 0.58f, 0.18f, 0.95f) : ImVec4(0.93f, 0.08f, 0.08f, 0.85f);
    for (int i = 0; i < rd.count; i++) {
        const Gt5RadarCar& o = rd.car[i];
        const float closeness = radar_close(o);
        if (closeness <= 0.0f) continue;
        const float s = sqrtf(fminf(closeness, 1.0f));
        radar_fan(dl, c, atan2f(-o.ahead, o.right), 0.66f, R * (cross ? 1.0f : 0.7f),
                  ImVec4(hot_in.x, hot_in.y, hot_in.z, hot_in.w * s), ImVec4(hot_out.x, hot_out.y, hot_out.z, hot_out.w * s));
    }
    // The cars, the nearest drawn last, on top. Minimal: each on a dark box a little larger, to stand out on the road.
    const float ol = fmaxf(S(1.25f), 1.0f);
    for (int i = rd.count - 1; i >= 0; i--) {
        const Gt5RadarCar& o = rd.car[i];
        const float edge = o.dist / range_m;                       // fades over the outer fifth
        const float a = clampf((1.0f - edge) * 5.0f, 0.0f, 1.0f);
        const ImVec2 p(c.x + o.right * k, c.y - o.ahead * k);
        radar_box(dl, p, o.dir_right, -o.dir_ahead, hl + ol, hw + ol, IM_COL32(10, 12, 16, (int)((cross ? 140.0f : 190.0f) * a)));
        radar_box(dl, p, o.dir_right, -o.dir_ahead, hl, hw, cross ? IM_COL32(200, 205, 214, (int)(225.0f * a)) : IM_COL32(245, 246, 248, (int)(255.0f * a)));
    }
    radar_box(dl, c, 0.0f, -1.0f, hl + ol, hw + ol, IM_COL32(10, 12, 16, cross ? 140 : 190));   // the player's, pointing up
    radar_box(dl, c, 0.0f, -1.0f, hl, hw, cross ? IM_COL32(255, 255, 255, 255) : ImGui::GetColorU32(kAccent));
    dl->PopClipRect();
}
// ---- [/radar] -------------------------------------------------------------------------------------------------

// ---- the menu -------------------------------------------------------------------------------------------

void ui_build(const PadEdges& pad)
{
    ImGuiIO& io = ImGui::GetIO();
    const float W = io.DisplaySize.x, H = io.DisplaySize.y;
    sample_fps();
    ImGui::SetNavCursorVisible(ui.keyboard_last);
    memset(&ui.tv, 0, sizeof ui.tv);
    ui.tv.small_px = small_px();

    // Back: out of a wait, out of a map, out of a page, out of the menu. Not when the press closed a
    // list or let go of a slider (Dear ImGui has dealt with it then).
    const bool waiting = ui.bind != BIND_NONE;
    bool back = !ui.popup_was_open && (ImGui::IsKeyPressed(ImGuiKey_Escape, false) || ImGui::IsKeyPressed(ImGuiKey_GamepadFaceRight, false));
    if (waiting) {
        if (back) { if (ui.sub != SUB_NONE) ui.focus_row = ui.bind == BIND_WHEEL_PEDAL ? GT5_WHEEL_BUTTONS + ui.bind_row : ui.bind_row; bind_cancel(); }
        back = false;
    }
    if (ui.sub == SUB_HUD && !waiting) {   // [hudlay] the Race display screen: a small panel, the picture left clear
        hud_edit_screen(pad, back);
        ui.popup_was_open = ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopup) || ImGui::IsAnyItemActive();
        return;
    }
    if (back) {
        if (ui.sub != SUB_NONE) {
            snprintf(ui.focus_key, sizeof ui.focus_key, "%s", ui.sub == SUB_KEYS ? "PS3_KEYS" : "PS3_WHEEL_BUTTONS");
            ui.sub = SUB_NONE;
        } else if (ui.in_content) {
            ui.in_content = false; ui.focus_nav = true;
            ui.focus_content = false; ui.focus_key[0] = 0;   // a focus still on its way into the page is called off
        } else {
            request_close();
        }
    }
    if (!waiting && !ui.popup_was_open && ui.sub == SUB_NONE) {
        int turn = 0;
        if (ImGui::IsKeyPressed(ImGuiKey_GamepadL1, false) || ImGui::IsKeyPressed(ImGuiKey_PageUp, false)) turn = -1;
        if (ImGui::IsKeyPressed(ImGuiKey_GamepadR1, false) || ImGui::IsKeyPressed(ImGuiKey_PageDown, false)) turn = 1;
        if (turn) {
            int at = 0;
            while (at < GT5_MENU_PAGES - 1 && k_page_order[at] != ui.page) at++;
            ui.page = k_page_order[(at + turn + GT5_MENU_PAGES) % GT5_MENU_PAGES];
            if (ui.in_content) ui.focus_content = true; else ui.focus_nav = true;
        }
    }

    // the game behind, dimmed
    ImGui::GetBackgroundDrawList()->AddRectFilled(ImVec2(0, 0), ImVec2(W, H), IM_COL32(4, 6, 10, 150));

    // The panel: the window less a margin, at most about 1500 x 1010 at 100 % (68 x 46 lines of text),
    // in the middle.
    const float b = base_px();
    float pw = W - 2.0f * clampf(W * 0.03f, S(8), S(48)), ph = H - 2.0f * clampf(H * 0.04f, S(8), S(56));
    if (pw > b * 68.0f) pw = b * 68.0f;
    if (ph > b * 46.0f) ph = b * 46.0f;
    pw = floorf(pw); ph = floorf(ph);
    const bool tight = pw < b * 40.0f;           // a narrow window: less padding, a narrower page list
    ImGui::SetNextWindowPos(ImVec2(floorf(W * 0.5f), floorf(H * 0.5f)), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(pw, ph));
    if (tight) ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(S(14), S(14)));
    ImGui::Begin("##gt5menu", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                                       ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoBringToFrontOnFocus);
    if (tight) ImGui::PopStyleVar();
    rect_out(ui.tv.panel, ImGui::GetWindowPos(), ImVec2(ImGui::GetWindowPos().x + pw, ImGui::GetWindowPos().y + ph));
    {
        ImFontBaked* baked = ImGui::GetFontBaked();
        const ImFontGlyph* g = baked->FindGlyph((ImWchar)'H');
        ui.tv.cap_px = g ? g->Y1 - g->Y0 : 0.0f;
        ui.tv.density = baked->RasterizerDensity;
    }
    const float inner_w = ImGui::GetContentRegionAvail().x;

    // the top line: "Settings", the game's name when there is room, "Saved" on the right
    {
        const double t = now_s();
        const char* note = ui.save_failed ? T("Couldn't save settings", "无法保存设置")
                         : (ui.saved_at != 0 && t - ui.saved_at < 2.5) ? T("Saved", "已保存") : nullptr;
        ImGui::PushFont(nullptr, b * 1.3f);
        const float title_w = ImGui::CalcTextSize(T("Settings", "设置")).x;
        ImGui::TextUnformatted(T("Settings", "设置"));
        ImGui::PopFont();
        const float note_w = note ? ImGui::CalcTextSize(note).x : 0.0f;
        const float name_w = ImGui::CalcTextSize(title_text()).x + S(20);
        if (title_w + name_w + note_w + S(40) < inner_w) {
            ImGui::SameLine(0.0f, S(20));
            ImGui::SetCursorPosY(ImGui::GetCursorPosY() + b * 0.36f);
            ImGui::TextColored(kDim, "%s", title_text());
        }
        if (note) {
            ImGui::SameLine(ImGui::GetWindowWidth() - note_w - ImGui::GetStyle().WindowPadding.x);
            ImGui::TextColored(ui.save_failed ? kAccentHot : kLive, "%s", note);
        }
    }
    ImGui::Dummy(ImVec2(0, S(2)));

    // sizes: page list | page, the keys at the bottom (one line, or two in a
    // narrow window that has the height)
    const bool low = H < b * 30.0f;
    char close[64];
    Hints hints = hints_now(close, sizeof close);
    ImGui::PushFont(nullptr, small_px());
    if (low) hints_one_line(&hints, inner_w);
    const float hint_h = (float)hint_lines(hints, inner_w) * ImGui::GetTextLineHeightWithSpacing();
    ImGui::PopFont();
    const float avail_h = ImGui::GetContentRegionAvail().y - hint_h - ImGui::GetStyle().ItemSpacing.y * 2.0f;
    g_show_heading = avail_h >= b * 14.0f;
    ui.tv.help_inline = true;
    const float body_h = floorf(avail_h + ImGui::GetStyle().ItemSpacing.y);
    float nav_w = 0.0f;
    for (int p = 0; p < GT5_MENU_PAGES; p++) { const float w = ImGui::CalcTextSize(page_name(p)).x; if (w > nav_w) nav_w = w; }
    nav_w = floorf(nav_w + S(tight ? 20 : 28) * 2.0f + S(8) * 2.0f);
    if (nav_w < S(110)) nav_w = S(110);
    // the page list's entries share its height, two lines of text each at most (1.4 at least: in a
    // very low window the list scrolls, with the wheel or as the focus moves)
    const float entry_h = floorf(clampf((body_h - S(8) * 2.0f) / (float)GT5_MENU_PAGES - ImGui::GetStyle().ItemSpacing.y, b * 1.4f, b * 2.0f));

    // the page list
    ImGui::PushStyleColor(ImGuiCol_ChildBg, kNav);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(S(8), S(8)));
    ImGui::BeginChild("##nav", ImVec2(nav_w, body_h), ImGuiChildFlags_AlwaysUseWindowPadding, ImGuiWindowFlags_NoScrollbar);
    bool nav_focused = false;
    for (const int p : k_page_order) {
        if (ui.focus_nav && p == ui.page) { ImGui::SetKeyboardFocusHere(); ui.focus_nav = false; }
        const bool sel = p == ui.page;
        if (sel) ImGui::PushStyleColor(ImGuiCol_Header, kAccent);
        ImGui::PushID(p);
        const bool pressed = ImGui::Selectable("##page", sel, 0, ImVec2(0, entry_h));
        ImGui::PopID();
        if (sel) ImGui::PopStyleColor();
        const ImVec2 a = ImGui::GetItemRectMin(), z = ImGui::GetItemRectMax();
        rect_out(ui.tv.nav[p], a, z);
        ImGui::GetWindowDrawList()->AddText(ImVec2(a.x + S(tight ? 12 : 18), floorf((a.y + z.y - ImGui::GetTextLineHeight()) * 0.5f)),
                                            ImGui::GetColorU32(sel ? kText : kDim), page_name(p));
        const bool foc = ImGui::IsItemFocused();
        if (foc) nav_focused = true;
        // The page follows the focus while it moves in the page list (not when the focus only passes
        // through on its way into a page).
        if (foc && !sel && ui.keyboard_last && !ui.focus_nav && !ui.in_content) { ui.page = p; ui.sub = SUB_NONE; bind_cancel(); }
        if (pressed) { ui.page = p; ui.sub = SUB_NONE; bind_cancel(); ui.in_content = true; ui.focus_content = true; }
    }
    if (nav_focused) {
        ui.in_content = false;
        if (ImGui::IsKeyPressed(ImGuiKey_RightArrow, false) || ImGui::IsKeyPressed(ImGuiKey_GamepadDpadRight, false)) {
            ImGui::NavMoveRequestCancel();
            ui.in_content = true; ui.focus_content = true;
        } else if (ImGui::IsKeyPressed(ImGuiKey_LeftArrow, false) || ImGui::IsKeyPressed(ImGuiKey_GamepadDpadLeft, false)) {
            ImGui::NavMoveRequestCancel();
        }
    }
    ImGui::NavMoveRequestTryWrapping(ImGui::GetCurrentWindow(), ImGuiNavMoveFlags_LoopY);
    ImGui::EndChild();
    ImGui::PopStyleVar();
    ImGui::PopStyleColor();

    // the page
    ImGui::SameLine(0.0f, S(tight ? 8 : 12));
    // [scrollmem] Another page, or the menu opened again: a page opens where it was left (JohnnyGusta: the lists
    // grew long enough that scrolling down again every time was a nuisance); a map screen from its top. The page
    // area is one window for every page, still the size of the page before for a frame or two, which would cut a
    // longer page's place short: so the place is given again until the page has been laid out, and only kept
    // from then on.
    if (ui.page != ui.shown_page || ui.sub != ui.shown_sub) {
        ui.shown_page = ui.page; ui.shown_sub = ui.sub;
        ui.scrolled_to[0] = 0;
        g_scroll_restore = 3;
    }
    if (g_scroll_restore > 0) {
        ImGui::SetNextWindowScroll(ImVec2(0.0f, ui.sub == SUB_NONE ? ui.page_scroll[ui.page] : 0.0f));
        g_scroll_restore--;
    }
    if (tight) ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(S(14), S(12)));
    ImGui::BeginChild("##page", ImVec2(0, body_h), ImGuiChildFlags_AlwaysUseWindowPadding, 0);
    if (tight) ImGui::PopStyleVar();
    {
        const ImRect& r = ImGui::GetCurrentWindow()->InnerRect;
        rect_out(ui.tv.page, r.Min, r.Max);
    }
    g_rows = RowState();
    if (ui.sub == SUB_KEYS) keys_screen(pad);
    else if (ui.sub == SUB_WHEEL) wheel_screen(pad);
    else if (ui.page == GT5_PAGE_ABOUT) about_page();
    else settings_page(ui.page, pad);
    if (g_rows.any_focus) ui.in_content = true;
    else ui.scrolled_to[0] = 0;
    ui.focus_content = false;          // asked for and nothing took it (an empty page): don't carry it over
    ui.focus_row = -1;
    if (pad.ry != 0.0f) ImGui::SetScrollY(ImGui::GetScrollY() + pad.ry * S(1100) * io.DeltaTime);
    if (g_scroll_restore == 0 && ui.sub == SUB_NONE) ui.page_scroll[ui.page] = ImGui::GetScrollY();   // [scrollmem]
    ImGui::NavMoveRequestTryWrapping(ImGui::GetCurrentWindow(), ImGuiNavMoveFlags_LoopY);
    ImGui::EndChild();

    // the keys
    ImGui::PushFont(nullptr, small_px());
    ImGui::SetCursorPosY(ImGui::GetCursorPosY() + S(2));
    hint_draw(hints, inner_w);
    ImGui::PopFont();
    ImGui::End();

    ui.popup_was_open = ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopup) || ImGui::IsAnyItemActive();
}

}  // namespace gt5m
