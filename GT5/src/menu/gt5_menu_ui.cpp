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
#include "gt5_photo.h"   // [photo] [campath] their rows on the Game page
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

// [freecam] The free camera's two rows on the Game page. Not in the settings registry: the first is the
// camera itself, on or off now (never saved); the second its key (GT5_FREECAM_KEY in settings.bat, F6 when
// not set). Shown only when the executable has one.
const gt5_setting_def k_freecam_rows[] = {
    { "GT5_FREECAM", GT5_SET_BOOL, GT5_APPLY_LIVE, GT5_PAGE_GAME, 0, "",
      "Free camera", "自由视角",
      "Race or replay: WASD and mouse, or the sticks.",
      "比赛或回放中：WASD 加鼠标，或摇杆。",
      "1", "", 0, 0, 0, 0, NULL, NULL, 0 },
    { "GT5_FREECAM_KEY", GT5_SET_STRING, GT5_APPLY_LIVE, GT5_PAGE_GAME, 0, "",
      "Free camera key", "自由视角按键",
      NULL, NULL,
      NULL, NULL, 0, 0, 0, 0, NULL, NULL, 0 },
};

// [autopilot] The autopilot's two rows on the Game page, as the free camera's: on or off now (never saved), and its
// key (GT5_AUTOPILOT_KEY in settings.bat, none when not set). Shown only when the executable has what it needs.
const gt5_setting_def k_autopilot_rows[] = {
    { "GT5_AUTOPILOT", GT5_SET_BOOL, GT5_APPLY_LIVE, GT5_PAGE_GAME, 0, "",
      "Autopilot", "自动驾驶",
      "The game's own AI drives your car in a race, until you switch this off. It takes over a moment after the start.",
      "比赛中由游戏自带的 AI 驾驶你的赛车，直到关闭此项。发车片刻后接管。",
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
      "Hide the HUD", "隐藏 HUD",
      "For videos and screenshots: nothing is drawn over the 3D picture, the game's own menus in a race included. The F7 key switches it too. Shown again at the next start.",
      "用于录像和截图：3D 画面上不再绘制任何内容，包括比赛中的游戏菜单。也可按 F7 键切换。下次启动时恢复显示。",
      "1", "", 0, 0, 0, 0, NULL, NULL, 0 };

// [gamehud] The game's own race display (gt5_hud.cpp), under the HUD row on the Game page: which speedometer, and its
// pieces at the edges of a wide picture. Not in the settings registry: in settings.bat, read at once. Each is shown
// only when the executable has what it needs; the second waits for a picture wider than 16:9 (row_idle_reason).
const gt5_choice k_ch_hud_meter[] = {       /* (launcher) hmeter */
    { "",        "As in the game", "游戏原样", 0 },
    { "dials",   "Round dials", "圆形仪表", 0 },
    { "digital", "Digital", "数字显示", 0 },
};
const gt5_choice k_ch_hud_wide[] = {        /* (launcher) hwide */
    { "",     "As in the game", "游戏原样", 0 },
    { "1",    "At the edges", "在两侧边缘", 0 },
    { "half", "Halfway to the edges", "在中间与边缘之间", 0 },
};
const gt5_setting_def k_gamehud_rows[] = {
    { "GT5_HUD_METER", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_GAME, 0, "",
      "Speedometer in a race", "比赛中的车速表",
      "The game shows two round dials in the bumper view and a digital row in the others. This picks one of them for every view.",
      "游戏在保险杠视角显示两个圆形仪表，在其他视角显示一排数字。此项为所有视角选定其中一种。",
      NULL, NULL, 0, 0, 0, 0, NULL, k_ch_hud_meter, (int)(sizeof k_ch_hud_meter / sizeof k_ch_hud_meter[0]) },
    { "GT5_HUD_WIDE", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_GAME, 0, "",
      "Race display on a wide screen", "宽屏上的比赛显示",
      "With a picture wider than 16:9, the lap, the map and the tyres move out to the left, the times and the rev counter to the right. The round dials and the messages stay in the middle.",
      "画面宽于 16:9 时，圈数、地图和轮胎移到左侧，时间和转速表移到右侧。圆形仪表和提示信息留在中间。",
      NULL, NULL, 0, 0, 0, 0, NULL, k_ch_hud_wide, (int)(sizeof k_ch_hud_wide / sizeof k_ch_hud_wide[0]) },
};

// [units] Power and torque in the player's unit (gt5_units.cpp), under the game's language on the Game page. Not in the
// settings registry: in settings.bat, read at once. Shown only when the executable has what they need.
const gt5_choice k_ch_unit_power[] = {      /* (launcher) upower */
    { "",   "As in the game", "游戏原样", 0 },
    { "hp", "HP", "HP", 0 },
    { "ps", "PS", "PS", 0 },
    { "cv", "CV", "CV", 0 },
    { "ch", "CH", "CH", 0 },
    { "kw", "kW", "kW", 0 },
};
const gt5_choice k_ch_unit_torque[] = {     /* (launcher) utorque */
    { "",     "As in the game", "游戏原样", 0 },
    { "ftlb", "ft-lb", "ft-lb", 0 },
    { "kgfm", "kgf-m", "kgf-m", 0 },
    { "nm",   "Nm", "Nm", 0 },
};
const gt5_setting_def k_unit_rows[] = {
    { "GT5_UNIT_POWER", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_GAME, 0, "",
      "Unit for power", "功率单位",
      "PS, CV and CH are one unit with three names. Not set, the game goes by its language: HP in American English. A page that is already open shows the change when you open it again.",
      "PS、CV 和 CH 是同一单位的三种名称。未设置时由游戏语言决定：美式英语为 HP。已打开的页面重新打开后才会显示更改。",
      NULL, NULL, 0, 0, 0, 0, NULL, k_ch_unit_power, (int)(sizeof k_ch_unit_power / sizeof k_ch_unit_power[0]) },
    { "GT5_UNIT_TORQUE", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_GAME, 0, "",
      "Unit for torque", "扭矩单位",
      "Also goes by the game's language when it is not set. Kilometres or miles: the game's own Options > Units.",
      "未设置时同样由游戏语言决定。公里或英里：在游戏自带的“选项 > 单位”中选择。",
      NULL, NULL, 0, 0, 0, 0, NULL, k_ch_unit_torque, (int)(sizeof k_ch_unit_torque / sizeof k_ch_unit_torque[0]) },
};

// [carhud] The car's data (gt5_telemetry.cpp), under the HUD row on the Game page: the two displays the menu
// draws in a race, and the data for other programs. Not in the settings registry: in settings.bat, read at once.
// Shown only when the executable has what the reader needs.
const gt5_choice k_ch_telemetry[] = {       /* (launcher) tele */
    { "",         "Off", "关", 0 },
    { "dirt",     "DiRT Rally format (SimHub, port 20777)", "DiRT Rally 格式（SimHub，端口 20777）", 0 },
    { "outgauge", "OutGauge format (rev lights, port 4444)", "OutGauge 格式（转速灯，端口 4444）", 0 },
    { "gt7",      "Gran Turismo 7 format (programs made for GT7)", "Gran Turismo 7 格式（为 GT7 制作的程序）", 0 },   // [gt7]
};
const gt5_setting_def k_carhud_rows[] = {
    { "GT5_HUD_INPUTS", GT5_SET_BOOL, GT5_APPLY_LIVE, GT5_PAGE_GAME, 0, "",
      "Show pedals and steering", "显示踏板和转向",
      "In a race, bottom right: the steering above, the brake to the left and the accelerator to the right.",
      "比赛中显示在右下角：上方为转向，左侧为刹车，右侧为油门。",
      "1", "", 0, 0, 0, 0, NULL, NULL, 0 },
    { "GT5_HUD_DELTA", GT5_SET_BOOL, GT5_APPLY_LIVE, GT5_PAGE_GAME, 0, "",
      "Show lap time difference", "显示圈速差",
      "This lap against your best whole lap of this drive, at the same place on the track. It shows from the lap after your first whole lap.",
      "当前圈与本次驾驶中最快完整圈在赛道同一位置的时间差。跑完第一个完整圈后的下一圈开始显示。",
      "1", "", 0, 0, 0, 0, NULL, NULL, 0 },
    { "GT5_TELEMETRY", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_GAME, 0, "",
      "Send car data to other programs", "向其他程序发送车辆数据",
      "For dashboards, rev lights and bass shakers: revs, speed, gear, pedals and lap times go out over UDP while you drive. To this PC unless GT5_TELEMETRY_ADDR in settings.bat names another address.",
      "用于仪表盘、转速灯和震动器：驾驶时通过 UDP 发送转速、速度、挡位、踏板和圈速。默认只发到本机，除非在 settings.bat 中用 GT5_TELEMETRY_ADDR 指定其他地址。",
      NULL, NULL, 0, 0, 0, 0, NULL, k_ch_telemetry, (int)(sizeof k_ch_telemetry / sizeof k_ch_telemetry[0]) },
};

// [radar] The radar (gt5_telemetry.cpp reads where the race's cars are), under the car's rows on the Game page. Not
// in the settings registry: in settings.bat, read at once. Shown only when the executable has what the reader needs.
const gt5_choice k_ch_radar[] = {           /* (launcher) hradar */
    { "",     "Off", "关", 0 },
    { "1",    "While driving", "驾驶时", 0 },
    { "near", "Only with a car close by", "仅在附近有车时", 0 },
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
    { "bottom", "Bottom middle", "底部中间", 0 },
    { "top",    "Top middle", "顶部中间", 0 },
    { "custom", "Own place", "自定义位置", 0 },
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
      "In a race, a small view from above: your car red in the middle, the cars around it blue (amber when beside you), rings at half the range and at the range.",
      "比赛中显示一个小俯视图：你的车为红色位于中间，周围的车为蓝色（在你旁边时为琥珀色），圆环分别表示一半范围和完整范围。",
      NULL, NULL, 0, 0, 0, 0, NULL, k_ch_radar, (int)(sizeof k_ch_radar / sizeof k_ch_radar[0]) },
    { "GT5_HUD_RADAR_STYLE", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_GAME, 0, "",
      "Radar style", "雷达样式",
      "Standard: rings, the other cars blue (amber beside you). Crosshair: lines through your car, faint rings, light grey cars, and an orange cone toward any car close beside, behind or ahead of you. Minimal: no background, only the cars and a red cone.",
      "标准：带圆环，其他车为蓝色（在你旁边时为琥珀色）。十字线：穿过你的车的直线、淡淡的圆环、浅灰色的车，并有一个橙色扇形指向紧挨在你旁边、后方或前方的车。极简：没有背景，只有车和红色扇形。",
      NULL, NULL, 0, 0, 0, 0, NULL, k_ch_radar_style, (int)(sizeof k_ch_radar_style / sizeof k_ch_radar_style[0]) },
    { "GT5_HUD_RADAR_RANGE", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_GAME, 0, "",
      "Radar range", "雷达范围",
      "How far the radar looks around your car. Cars farther away are left out.",
      "雷达在你的车周围探测的距离。更远的车不显示。",
      NULL, NULL, 0, 0, 0, 0, NULL, k_ch_radar_range, (int)(sizeof k_ch_radar_range / sizeof k_ch_radar_range[0]) },
    { "GT5_HUD_RADAR_POS", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_GAME, 0, "",
      "Radar position", "雷达位置",
      "Own place: the two rows below say where, in percent of the picture.",
      "自定义位置：由下面两行设定位置，以画面的百分比表示。",
      NULL, NULL, 0, 0, 0, 0, NULL, k_ch_radar_pos, (int)(sizeof k_ch_radar_pos / sizeof k_ch_radar_pos[0]) },
    { "GT5_HUD_RADAR_X", GT5_SET_INT, GT5_APPLY_LIVE, GT5_PAGE_GAME, 0, "",
      "Own place: left to right", "自定义位置：左右",
      "0 % is the left edge, 50 % the middle, 100 % the right edge. The whole radar stays on the picture.",
      "0% 为左边缘，50% 为中间，100% 为右边缘。雷达始终完整显示在画面内。",
      NULL, NULL, 0, 100, 1, 50, "%", NULL, 0 },
    { "GT5_HUD_RADAR_Y", GT5_SET_INT, GT5_APPLY_LIVE, GT5_PAGE_GAME, 0, "",
      "Own place: top to bottom", "自定义位置：上下",
      "0 % is the top edge, 50 % the middle, 100 % the bottom edge. The whole radar stays on the picture.",
      "0% 为上边缘，50% 为中间，100% 为下边缘。雷达始终完整显示在画面内。",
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
      "Race display theme", "比赛显示主题",
      "Where the race display's pieces are. GT5: as the game has them. Clean: fewer pieces. Corner meter: the round dials in the bottom right corner. Photo: nothing but the wrong-way sign. Wide centre: the pieces at the sides nearer the middle. Your own themes are files in GT5\\hud.",
      "比赛显示各部件的位置。GT5：游戏原样。简洁：部件更少。仪表在角落：圆形仪表在右下角。拍照：只保留逆行提示。宽屏居中：两侧部件更靠近中间。你自己的主题是 GT5\\hud 中的文件。",
      NULL, NULL, 0, 0, 0, 0, NULL, NULL, 0 },
    { "GT5_HUD_LAYOUT", GT5_SET_STRING, GT5_APPLY_LIVE, GT5_PAGE_GAME, 0, "",
      "Race display: your own places", "比赛显示：你自己的位置",
      "Move, size, fade or hide each piece of the race display, GT5's own and the port's (pedals, lap time difference, radar, sector times, fuel). Your changes go on top of the theme.",
      "移动、缩放、淡化或隐藏比赛显示的每个部件，包括 GT5 自带的和移植版的（踏板、圈速差、雷达、分段时间、燃油）。你的更改叠加在主题之上。",
      NULL, NULL, 0, 0, 0, 0, NULL, NULL, 0 },
};
// Sector times and fuel per lap, drawn by the menu like the pedals (gt5_hud_edit_ui.h: ui_build_laps).
const gt5_setting_def k_laps_rows[] = {
    { "GT5_HUD_SECTORS", GT5_SET_BOOL, GT5_APPLY_LIVE, GT5_PAGE_GAME, 0, "",
      "Show sector times", "显示分段时间",
      "In a race, top left: this lap cut in three by distance, green when it is your best of this drive. They start after one whole lap.",
      "比赛中显示在左上角：按距离把本圈分成三段，是本次驾驶中最快时显示为绿色。跑完一整圈后开始显示。",
      "1", "", 0, 0, 0, 0, NULL, NULL, 0 },
    { "GT5_HUD_FUEL", GT5_SET_BOOL, GT5_APPLY_LIVE, GT5_PAGE_GAME, 0, "",
      "Show fuel per lap", "显示每圈油耗",
      "In a race where the car uses fuel, bottom left: what is left, what a lap takes and about how many laps that is (from the second whole lap).",
      "在会消耗燃油的比赛中显示在左下角：剩余燃油、每圈消耗以及大约还能跑几圈（从第二个完整圈开始）。",
      "1", "", 0, 0, 0, 0, NULL, NULL, 0 },
};
// [spotter] Car left / right, spoken or beeped (gt5_spotter.cpp), from the radar's data: under the radar's rows.
const gt5_choice k_ch_spotter[] = {         /* (launcher) spotter */
    { "",      "Off", "关", 0 },
    { "voice", "Spoken", "语音", 0 },
    { "beep",  "Beeps", "提示音", 0 },
};
const gt5_setting_def k_spotter_rows[] = {
    { "GT5_SPOTTER", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_GAME, 0, "",
      "Spotter", "语音提示",
      "In a race: \"car left\", \"car right\", \"three wide\" and \"clear\" when a car is beside you, from the radar's data. Spoken by Windows' own voice, or as beeps on the side the car is on.",
      "比赛中有车在你旁边时提示“左侧有车”、“右侧有车”、“三车并排”和“安全”，数据来自雷达。由 Windows 自带的语音朗读，或在车所在一侧发出提示音。",
      NULL, NULL, 0, 0, 0, 0, NULL, k_ch_spotter, (int)(sizeof k_ch_spotter / sizeof k_ch_spotter[0]) },
    { "GT5_SPOTTER_VOLUME", GT5_SET_INT, GT5_APPLY_LIVE, GT5_PAGE_GAME, 0, "",
      "Spotter volume", "语音提示音量",
      "Its own volume: the game's sound doesn't change it.",
      "独立的音量：游戏的音量不影响它。",
      NULL, NULL, 0, 100, 5, 50, "%", NULL, 0 },
};

// [look] The colour look (gt5_look_dx12.cpp), at the end of the Display page. Not in the settings registry:
// in settings.bat, read at once. Shown only when the renderer in use can draw it (Direct3D 12).
const gt5_choice k_ch_look[] = {            /* (launcher) look */
    { "",      "As in the game", "游戏原样", 0 },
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
    { "240", "240 lines (1999)", "240 行（1999）", 0 },
    { "144", "144 lines", "144 行", 0 },
};
const gt5_setting_def k_look_rows[] = {
    { "GT5_LOOK", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_DISPLAY, 0, "",
      "Colour look", "色彩风格",
      "Changes the colours of the whole picture, the game's own menus included. The four rows below work on top of it. Not with frame generation.",
      "改变整个画面的色彩，包括游戏自带的菜单。下面四项在此基础上叠加。开启帧生成时无效。",
      NULL, NULL, 0, 0, 0, 0, NULL, k_ch_look, (int)(sizeof k_ch_look / sizeof k_ch_look[0]) },
    { "GT5_LOOK_COLOUR", GT5_SET_INT, GT5_APPLY_LIVE, GT5_PAGE_DISPLAY, 0, "",
      "Colour strength", "色彩浓度",
      "100 is the game's own. Lower is paler, 0 is black and white.",
      "100 为游戏原样。数值越低越淡，0 为黑白。",
      NULL, NULL, 0, 200, 5, 100, "%", NULL, 0 },
    { "GT5_LOOK_CONTRAST", GT5_SET_INT, GT5_APPLY_LIVE, GT5_PAGE_DISPLAY, 0, "",
      "Contrast", "对比度",
      "100 is the game's own.",
      "100 为游戏原样。",
      NULL, NULL, 50, 150, 2, 100, "%", NULL, 0 },
    { "GT5_LOOK_BRIGHT", GT5_SET_INT, GT5_APPLY_LIVE, GT5_PAGE_DISPLAY, 0, "",
      "Brightness", "亮度",
      "0 is the game's own.",
      "0 为游戏原样。",
      NULL, NULL, -20, 20, 1, 0, NULL, NULL, 0 },
    { "GT5_LOOK_WARM", GT5_SET_INT, GT5_APPLY_LIVE, GT5_PAGE_DISPLAY, 0, "",
      "Warmth", "色温",
      "0 is the game's own. Higher is warmer (more red), lower is cooler (more blue).",
      "0 为游戏原样。数值越高越暖（偏红），越低越冷（偏蓝）。",
      NULL, NULL, -20, 20, 1, 0, NULL, NULL, 0 },
    { "GT5_LOOK_PIXELS", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_DISPLAY, 0, "",
      "Old-console picture", "老主机画面",
      "Big square pixels and fewer colours, like a late-1990s console. Only a look: the game does not run faster with it. Not with frame generation.",
      "大方块像素、较少颜色，像 1990 年代末的主机。仅是画面风格：游戏不会因此变快。开启帧生成时无效。",
      NULL, NULL, 0, 0, 0, 0, NULL, k_ch_look_pixels, (int)(sizeof k_ch_look_pixels / sizeof k_ch_look_pixels[0]) },
};

// [outfov] The outside views' field of view, under the cockpit view's on the Game page. Not in the
// settings registry: PS3_OUTSIDE_FOV in settings.bat, read by gt5_cockpit.cpp at once. Shown only when the
// executable has the race camera it needs.
const gt5_choice k_ch_outside_fov[] = {     /* (launcher) ofov, the same steps as the cockpit's */
    { "",    "As in the game", "游戏原样", 0 },
    { "-10", "10° narrower", "缩小 10°", 0 }, { "-5", "5° narrower", "缩小 5°", 0 },
    { "5",   "5° wider", "加宽 5°", 0 },   { "10", "10° wider", "加宽 10°", 0 }, { "15", "15° wider", "加宽 15°", 0 },
    { "20",  "20° wider", "加宽 20°", 0 }, { "25", "25° wider", "加宽 25°", 0 }, { "30", "30° wider", "加宽 30°", 0 },
    { "40",  "40° wider", "加宽 40°", 0 },
};
const gt5_setting_def k_outside_fov_row = {
    "PS3_OUTSIDE_FOV", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_GAME, 0, "",
    "Outside views: field of view", "车外视角：视野",
    "Bumper, roof and chase views. The cockpit view has its own row.",
    "保险杠、车顶和追尾视角。车内视角另有设置。",
    NULL, NULL, 0, 0, 0, 0, NULL, k_ch_outside_fov, (int)(sizeof k_ch_outside_fov / sizeof k_ch_outside_fov[0]) };

// [chasecam] The chase view's distance and height (GitHub #65), under the outside views' field of view on the Game
// page. Not in the settings registry: PS3_CHASE_DIST and PS3_CHASE_HEIGHT in settings.bat, percent of each car's own,
// read by gt5_cockpit.cpp's hook the next time the game sets the chase view up (every tick in a race, as read
// statically). Shown only in executables the hook is made for (Europe 1.00, Europe and US 2.11).
const gt5_choice k_ch_chase_pct[] = {       /* (launcher) chdist / chhigh */
    { "",    "As in the game", "游戏原样", 0 },
    { "50",  "50 %", NULL, 0 }, { "60", "60 %", NULL, 0 }, { "70", "70 %", NULL, 0 }, { "80", "80 %", NULL, 0 },
    { "90",  "90 %", NULL, 0 }, { "110", "110 %", NULL, 0 }, { "125", "125 %", NULL, 0 }, { "150", "150 %", NULL, 0 },
    { "200", "200 %", NULL, 0 },
};
const gt5_setting_def k_chase_rows[] = {
    { "PS3_CHASE_DIST", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_GAME, 0, "",
      "Chase view: distance", "追尾视角：距离",
      "How far behind the car the chase camera sits, against each car's own. Lower is closer.",
      "追尾视角镜头离车有多远，以每辆车自己的距离为准。数值越低越近。",
      NULL, NULL, 0, 0, 0, 0, NULL, k_ch_chase_pct, (int)(sizeof k_ch_chase_pct / sizeof k_ch_chase_pct[0]) },
    { "PS3_CHASE_HEIGHT", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_GAME, 0, "",
      "Chase view: height", "追尾视角：高度",
      "How high above the car the chase camera sits, against each car's own. Lower is nearer the road.",
      "追尾视角镜头在车上方多高，以每辆车自己的高度为准。数值越低越贴近路面。",
      NULL, NULL, 0, 0, 0, 0, NULL, k_ch_chase_pct, (int)(sizeof k_ch_chase_pct / sizeof k_ch_chase_pct[0]) },
};

// [orbit] The chase view turned with the controller's right stick, under the chase view's rows on the Game page. Not in
// the settings registry: GT5_ORBIT_CAM in settings.bat, read by gt5_cockpit.cpp at once. Shown only where the race
// camera's update is found (the same as the outside views' field of view).
const gt5_setting_def k_orbit_row =
    { "GT5_ORBIT_CAM", GT5_SET_BOOL, GT5_APPLY_LIVE, GT5_PAGE_GAME, 0, "",
      "Look around with the right stick", "右摇杆环视",
      "Push the controller's right stick left or right to look around: the chase camera swings around your car (all the way across shows its side), and the bumper, cockpit and roof views turn to that side. Let go and it swings back. In replays, or when GT5's own controller settings don't use up and down (by default they accelerate and brake), the stick points the camera: pull it back to look behind (in the chase view, at the car's front).",
      "将手柄右摇杆向左或向右推即可环视：追尾镜头会绕着你的车转动（推到底可看到车的侧面），保险杠、车内和车顶视角则转向该侧。松开后镜头回到原位。在回放中，或在 GT5 自身的手柄设置未使用上下方向时（默认用于油门和刹车），摇杆直接决定镜头方向：向后拉可向后看（追尾视角下为车头）。",
      "1", "", 0, 0, 0, 0, NULL, NULL, 0 };

// <settings-gen menu-rows> made by GT5/scripts/settings_gen.py from GT5/config/settings.toml: change that file, not these lines
// [texlow] Smaller and unfiltered textures, last on the Display page. LD_TEX_DETAIL and LD_TEX_FILTER in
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
      "Smaller textures on cars and tracks: a little less work for a slow graphics chip, and the look of an older game.",
      "车辆和赛道使用更小的贴图：略微减轻较慢显卡的负担，并带来老游戏的观感。",
      NULL, NULL, 0, 0, 0, 0, NULL, k_ch_tex_detail, (int)(sizeof k_ch_tex_detail / sizeof k_ch_tex_detail[0]) },
    { "LD_TEX_FILTER", GT5_SET_CHOICE, GT5_APPLY_RESTART, GT5_PAGE_DISPLAY, 0, "",
      "Texture filtering", "贴图过滤",
      "Sharp pixels: the textures on cars and tracks are not smoothed, as on a 1990s console. Only a look.",
      "锐利像素：车辆和赛道的贴图不做平滑处理，如同 1990 年代的主机。仅是画面风格。",
      NULL, NULL, 0, 0, 0, 0, NULL, k_ch_tex_filter, (int)(sizeof k_ch_tex_filter / sizeof k_ch_tex_filter[0]) },
};

// [carlod] Car detail: how far away the cars switch to their simpler models, last on the Performance page. Not
// in the runtime's settings registry: PS3_CAR_DETAIL in settings.bat, read by gt5_carlod.cpp at once. Shown only when
// the executable has the cars' render calls and level-of-detail numbers it needs.
const gt5_choice k_ch_car_detail[] = {
    { "",    "As in the game", "游戏原样", 0 },
    { "200", "200 % (more detail)", "200 %（更多细节）", 0 },
    { "140", "140 %", NULL, 0 },
    { "70",  "70 %", NULL, 0 },
    { "50",  "50 % (faster)", "50 %（更快）", 0 },
    { "35",  "35 %", NULL, 0 },
    { "20",  "20 %", NULL, 0 },
    { "10",  "10 % (simplest)", "10 %（最简）", 0 },
};
const gt5_setting_def k_car_detail_row = {
    "PS3_CAR_DETAIL", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_PERFORMANCE, 0, "",
    "Car detail", "车辆细节",
    "How far away cars switch to simpler models. Lower: simpler cars sooner, less work for the processor.",
    "车辆切换为简化模型的距离。越低：车辆越早简化，处理器负担越小。",
    NULL, NULL, 0, 0, 0, 0, NULL, k_ch_car_detail, (int)(sizeof k_ch_car_detail / sizeof k_ch_car_detail[0]) };

// [detail] One setting for how light the game should be: GT5_DETAIL. Nothing in the game reads it: picking a step
// writes the settings in k_detail_keys (the launcher's Detail page does the same with DetailTable, made from the same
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
    { "GT5_SPEED",            { "",  "",         "",         "30",       "30" } },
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
    "Detail", "细节",
    "How much of the picture to give up for speed, in one step. Lighter: simpler cars sooner, plain shadows. Light: also a simpler track, shorter shadows, no cars in reflections, no spectators. Very light: also no car shadows, fewer shadow layers, no rain on the glass, reflections redrawn less often, 720p, half-size textures, the 30 fps game. 1999: the lowest of everything, no mirror, 240p, big pixels. Each step sets the other rows; change one of them and this says Custom.",
    "一步决定为速度放弃多少画面。较轻：车辆更早简化，普通阴影。轻：赛道也简化，阴影更短，反射中不显示车辆，无观众。很轻：车辆不投射阴影，阴影层更少，车窗无雨滴，反射重绘更少，720p，贴图减半，30 帧模式。1999：一切最低，无后视镜，240p，大像素。每一档都会设置其他各项；改动其中任何一项后，这里显示“自定义”。",
    NULL, NULL, 0, 0, 0, 0, NULL, k_ch_detail, (int)(sizeof k_ch_detail / sizeof k_ch_detail[0]) };

// [gov] Automatic detail, under Detail. GT5_AUTO_DETAIL in settings.bat, read by gt5_governor.cpp at its next pass.
// Shown only when the executable has a lever it uses and the car's data that tells when the player drives.
const gt5_setting_def k_auto_detail_row = {
    "GT5_AUTO_DETAIL", GT5_SET_BOOL, GT5_APPLY_LIVE, GT5_PAGE_PERFORMANCE, 0, "",
    "Automatic detail", "自动细节",
    "While you drive, the game lowers the least noticeable detail for a while when your PC can't keep up, and brings it back when it can. Your own settings stay as they are.",
    "驾驶时，如果电脑跟不上，游戏会暂时降低最不显眼的细节，跟得上时再恢复。你自己的设置保持不变。",
    "1", "", 0, 0, 0, 0, NULL, NULL, 0 };

// [bspec-light] Watching B-Spec, under Automatic detail. GT5_BSPEC_LIGHT in settings.bat, read by gt5_bspeclight.cpp
// at once. Shown only when the executable has the car's data and the race camera that tell a race nobody drives.
const gt5_setting_def k_bspec_light_row = {
    "GT5_BSPEC_LIGHT", GT5_SET_BOOL, GT5_APPLY_LIVE, GT5_PAGE_PERFORMANCE, 0, "",
    "Watching B-Spec", "观看 B-Spec",
    "While a race nobody drives is on the screen (B-Spec, or the lap after your finish), the game runs at 30 fps with simpler cars, track and shadows, and lets other programs go first. Your own settings come back the moment you drive. Replays stay as they are.",
    "当屏幕上是无人驾驶的比赛（B-Spec，或你冲线后的那一圈）时，游戏以 30 帧运行，车辆、赛道和阴影更简单，并让其他程序优先。你一开始驾驶，你自己的设置就立即恢复。回放保持原样。",
    "1", "", 0, 0, 0, 0, NULL, NULL, 0 };

// [cool] Run cooler, Menu frame rate and Lighter in the background, under Watching B-Spec. GT5_COOL is read by the
// runtime (gt5_cool_level) and gt5_idlerate.cpp, the other two by gt5_idlerate.cpp, all at once. Menu frame rate is
// shown only when the build has the 30 fps switch (gt5_idlerate_menu_found).
const gt5_choice k_ch_cool[] = {
    { "",  "Off", "关", 0 },
    { "1", "1: a little cooler", "1：稍凉一些", 0 },
    { "2", "2: cooler", "2：更凉", 0 },
    { "3", "3: coolest (30 fps game)", "3：最凉（30 帧游戏）", 0 },
};
const gt5_choice k_ch_menu_fps[] = {
    { "",   "With Run cooler", "随“降低发热”", 0 },
    { "30", "30 fps", "30 fps", 0 },
    { "60", "60 fps", "60 fps", 0 },
};
const gt5_choice k_ch_background[] = {
    { "",  "With Run cooler", "随“降低发热”", 0 },
    { "1", "On", "开", 0 },
    { "0", "Off", "关", 0 },
};
const gt5_setting_def k_cool_rows[] = {
    { "GT5_COOL", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_PERFORMANCE, 0, "",
      "Run cooler", "降低发热",
      "For a PC that runs hot or loud: while the game waits for something, the processor rests instead of spinning. 1: waiting threads nap, menus and the pause screen run at 30 fps, and the game gets lighter while its window is behind others; on big processors this cost about 1 % of the frame rate in a test, often nothing. 2: also the game's own short waits nap and frames are timed less tightly; not measured yet, it may cost a few frames a second and now and then a frame shown a little late. 3: also the whole game at 30 fps at real speed, as Frame rate 30, except in a LAN room or online party: the most saved; turn on Frame generation to see 60. Menu frame rate, Lighter in the background and Frame rate, when you set them yourself, win over this.",
      "适合发热或噪音大的电脑：游戏等待时，处理器休息而不是空转。1：等待中的线程会小睡，菜单和暂停画面以 30 帧运行，窗口在其他窗口后面时游戏更轻；在强处理器上的一次测试中约损失 1% 帧率，往往没有影响。2：游戏自身的短暂等待也会小睡，帧的定时不那么紧；尚未测量，可能损失几帧，偶尔有一帧稍晚显示。3：整个游戏也以 30 帧、真实速度运行（同帧率 30），局域网房间或在线派对中除外：节省最多；打开帧生成可看到 60 帧。你自己设置的菜单帧率、后台减负和帧率优先于这里。",
      NULL, NULL, 0, 0, 0, 0, NULL, k_ch_cool, (int)(sizeof k_ch_cool / sizeof k_ch_cool[0]) },
    { "GT5_MENU_FPS", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_PERFORMANCE, 0, "",
      "Menu frame rate", "菜单帧率",
      "The game's menus and a race's pause screen at 30 frames a second, still at real speed, with a third less work for the processor. Back to your own frame rate the moment a race runs. Not while the game loads, plays a video or is in a LAN room or online party. With Run cooler: 30 from level 1.",
      "游戏菜单和比赛暂停画面以每秒 30 帧运行，速度不变，处理器负担减少三分之一。比赛一开始就恢复你自己的帧率。加载、播放视频或在局域网房间、在线派对中时不生效。随“降低发热”：从 1 级起为 30。",
      NULL, NULL, 0, 0, 0, 0, NULL, k_ch_menu_fps, (int)(sizeof k_ch_menu_fps / sizeof k_ch_menu_fps[0]) },
    { "GT5_BACKGROUND", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_PERFORMANCE, 0, "",
      "Lighter in the background", "后台减负",
      "When the game's window is behind other windows or minimized and no pad or key has been used for 10 seconds, the game runs at 30 fps and lets other programs go first: in menus, the pause screen and replays, never while a race runs. Back to normal the moment its window is in front or you play. Not in a LAN room or online party. With Run cooler: on from level 1.",
      "当游戏窗口在其他窗口后面或已最小化，并且 10 秒内没有使用手柄或按键时，游戏以 30 帧运行并让其他程序优先：仅限菜单、暂停画面和回放，比赛进行中从不生效。窗口回到前面或你开始游戏时立即恢复。在局域网房间或在线派对中不生效。随“降低发热”：从 1 级起开启。",
      NULL, NULL, 0, 0, 0, 0, NULL, k_ch_background, (int)(sizeof k_ch_background / sizeof k_ch_background[0]) },
};

// [world] Track detail, under Car detail: the same percentage for the track's own objects (PS3_WORLD_DETAIL,
// gt5_carlod.cpp, at once). Shown only when the executable has the call it wraps.
const gt5_choice k_ch_world_detail[] = {
    { "",    "As in the game", "游戏原样", 0 },
    { "200", "200 % (more detail)", "200 %（更多细节）", 0 },
    { "140", "140 %", NULL, 0 },
    { "70",  "70 %", NULL, 0 },
    { "50",  "50 % (faster)", "50 %（更快）", 0 },
    { "35",  "35 %", NULL, 0 },
    { "20",  "20 %", NULL, 0 },
    { "10",  "10 % (simplest)", "10 %（最简）", 0 },
};
const gt5_setting_def k_world_detail_row = {
    "PS3_WORLD_DETAIL", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_PERFORMANCE, 0, "",
    "Track detail", "赛道细节",
    "How far away the track's objects switch to simpler models. Lower: simpler scenery sooner, less work for the processor.",
    "赛道物体切换为简化模型的距离。越低：景物越早简化，处理器负担越小。",
    NULL, NULL, 0, 0, 0, 0, NULL, k_ch_world_detail, (int)(sizeof k_ch_world_detail / sizeof k_ch_world_detail[0]) };

// [dist] Detail distance, under Track detail: Car detail and Track detail times this, for fast PCs (PS3_DETAIL_DIST,
// gt5_carlod.cpp, at once). Shown when the executable has the cars' level-of-detail numbers.
const gt5_choice k_ch_detail_dist[] = {
    { "",    "As in the game", "游戏原样", 0 },
    { "150", "150 %", NULL, 0 },
    { "200", "200 %", NULL, 0 },
    { "300", "300 % (fast PCs)", "300 %（高性能电脑）", 0 },
};
const gt5_setting_def k_detail_dist_row = {
    "PS3_DETAIL_DIST", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_PERFORMANCE, 0, "",
    "Detail distance", "细节距离",
    "For fast PCs: cars and the track keep their detailed models this much further away. Works on top of Car detail and Track detail.",
    "适合高性能电脑：车辆和赛道在更远的距离仍保持精细模型。在“车辆细节”和“赛道细节”之上叠加生效。",
    NULL, NULL, 0, 0, 0, 0, NULL, k_ch_detail_dist, (int)(sizeof k_ch_detail_dist / sizeof k_ch_detail_dist[0]) };

// [world] The track's shadows and the simplest-models switch, under Track detail (PS3_SHADOW_DIST,
// PS3_SHADOW_CASCADES, PS3_LIGHT_SHADOWS, PS3_WORLD_ROUGHEST; gt5_carlod.cpp, at once). Shown only when the
// executable has the track's per-view call. Shadow layers 0: gt5_envshadow.cpp [off].
const gt5_choice k_ch_shadow_dist[] = {
    { "",   "As in the game", "游戏原样", 0 },
    { "75", "75 %", NULL, 0 },
    { "50", "50 %", NULL, 0 },
    { "25", "25 %", NULL, 0 },
    { "10", "10 %", NULL, 0 },
};
const gt5_choice k_ch_shadow_layers[] = {
    { "",  "As in the game", "游戏原样", 0 },
    { "2", "2", NULL, 0 },
    { "1", "1", NULL, 0 },
    { "0", "Off", "关", 0 },
};
const gt5_choice k_ch_light_shadows[] = {
    { "",  "As in the game", "游戏原样", 0 },
    { "1", "One lamp", "一盏灯", 0 },
    { "0", "None", "无", 0 },
};
const gt5_setting_def k_world_rows[] = {
    { "PS3_SHADOW_DIST", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_PERFORMANCE, 0, "",
      "Shadow distance", "阴影距离",
      "How far from the camera a track's sun shadows reach. Lower: fewer things in the shadow pass, less work for the processor.",
      "赛道上太阳阴影离镜头多远为止。越低：阴影绘制的物体越少，处理器负担越小。",
      NULL, NULL, 0, 0, 0, 0, NULL, k_ch_shadow_dist, (int)(sizeof k_ch_shadow_dist / sizeof k_ch_shadow_dist[0]) },
    { "PS3_SHADOW_CASCADES", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_PERFORMANCE, 0, "",
      "Shadow layers", "阴影层数",
      "A track's sun shadow is drawn in several layers, near to far. Fewer layers: less work, rougher shadows further away. Off: no sun shadows on the track, the least work.",
      "赛道的太阳阴影由近到远分几层绘制。层数越少：负担越小，远处阴影越粗糙。关：赛道上没有太阳阴影，负担最小。",
      NULL, NULL, 0, 0, 0, 0, NULL, k_ch_shadow_layers, (int)(sizeof k_ch_shadow_layers / sizeof k_ch_shadow_layers[0]) },
    { "PS3_WORLD_ROUGHEST", GT5_SET_BOOL, GT5_APPLY_LIVE, GT5_PAGE_PERFORMANCE, 0, "",
      "Simplest models", "最简模型",
      "On a track everything, the cars too, is drawn as its simplest model at any distance. The plainest picture, the least work.",
      "在赛道上，所有物体（包括车辆）在任何距离都用最简模型绘制。画面最朴素，负担最小。",
      "1", "", 0, 0, 0, 0, NULL, NULL, 0 },
    { "PS3_LIGHT_SHADOWS", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_PERFORMANCE, 0, "",
      "Shadows from lamps", "灯光阴影",
      "How many of a track's own lamps cast shadows (night tracks). Fewer: less work for the processor.",
      "赛道自身的灯有多少盏投射阴影（夜间赛道）。越少：处理器负担越小。",
      NULL, NULL, 0, 0, 0, 0, NULL, k_ch_light_shadows, (int)(sizeof k_ch_light_shadows / sizeof k_ch_light_shadows[0]) },
};

// [race] Fewer cars a race (PS3_RACE_CARS, gt5_racecars.cpp: from the next race), the mirror pass
// (PS3_NO_MIRROR, gt5_mirror.cpp), the spectators and the car windows' effect (PS3_NO_CROWD, PS3_NO_WINDOW_FX,
// gt5_carlod.cpp): at once. The last three are shown only when the executable has the call they switch.
const gt5_choice k_ch_race_cars[] = {
    { "",   "As in the game", "游戏原样", 0 },
    { "12", "12", NULL, 0 },
    { "8",  "8", NULL, 0 },
    { "6",  "6", NULL, 0 },
    { "4",  "4", NULL, 0 },
};
const gt5_setting_def k_race_rows[] = {
    { "PS3_RACE_CARS", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_PERFORMANCE, 0, "",
      "Cars in a race", "比赛车辆数",
      "The most cars a race starts with: fewer cars is the biggest saving on a slow processor. From the next race. Licence tests, missions and other events that name their own cars keep them. Not in LAN play.",
      "一场比赛起步时最多有多少辆车：车越少，对慢速处理器的帮助越大。从下一场比赛起生效。驾照考试、任务等自带车辆名单的赛事保持原样。局域网对战中无效。",
      NULL, NULL, 0, 0, 0, 0, NULL, k_ch_race_cars, (int)(sizeof k_ch_race_cars / sizeof k_ch_race_cars[0]) },
    { "PS3_NO_MIRROR", GT5_SET_BOOL, GT5_APPLY_LIVE, GT5_PAGE_PERFORMANCE, 0, "",
      "No rear-view mirror", "无后视镜",
      "The picture in the rear-view mirrors of the cockpit view and the bumper view is not drawn, so the game no longer draws the track a second time looking back. The mirror housings are part of the car and still show.",
      "不绘制车内视角和保险杠视角后视镜中的画面，游戏不必再向后把赛道绘制一遍。后视镜外壳属于车身，仍会显示。",
      "1", "", 0, 0, 0, 0, NULL, NULL, 0 },
    { "PS3_NO_CROWD", GT5_SET_BOOL, GT5_APPLY_LIVE, GT5_PAGE_PERFORMANCE, 0, "",
      "No spectators", "无观众",
      "The crowd at the trackside is not drawn.",
      "不绘制赛道边的观众。",
      "1", "", 0, 0, 0, 0, NULL, NULL, 0 },
    { "PS3_NO_WINDOW_FX", GT5_SET_BOOL, GT5_APPLY_LIVE, GT5_PAGE_PERFORMANCE, 0, "",
      "No rain and dirt on the glass", "车窗无雨滴和污渍",
      "The cockpit view's rain drops and dirt on the car windows are not run: less work for the processor in that view. The glass itself is still drawn, wet tracks included.",
      "不运行座舱视角车窗上的雨滴和污渍效果：该视角下处理器负担更小。车窗玻璃本身照常绘制，湿滑赛道上也一样。",
      "1", "", 0, 0, 0, 0, NULL, NULL, 0 },
};

// [rates] The sun shadow map and the cars' reflection cube at most 60/N times a second (PS3_SHADOW_RATE,
// PS3_ENVMAP_RATE, gt5_envshadow.cpp: at once), and car interiors not loaded (PS3_NO_INTERIOR, gt5_racecars.cpp:
// from the next race). Each is shown only when the executable has what it switches.
const gt5_choice k_ch_redraw[] = {
    { "",  "Every frame", "每帧", 0 },
    { "2", "30 times a second", "每秒 30 次", 0 },
    { "4", "15 times a second", "每秒 15 次", 0 },
    { "8", "8 times a second", "每秒 8 次", 0 },
};
const gt5_setting_def k_rate_rows[] = {
    { "PS3_SHADOW_RATE", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_PERFORMANCE, 0, "",
      "Sun shadows redrawn", "太阳阴影重绘",
      "How often the sun's shadows are redrawn. Less often: less work for the processor, but in a race the shadows of moving cars jump at each redraw and can look like they flicker.",
      "太阳阴影多久重绘一次。次数越少，处理器负担越小，但比赛中移动车辆的阴影会在每次重绘时跳动，看起来像闪烁。",
      NULL, NULL, 0, 0, 0, 0, NULL, k_ch_redraw, (int)(sizeof k_ch_redraw / sizeof k_ch_redraw[0]) },
    { "PS3_ENVMAP_RATE", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_PERFORMANCE, 0, "",
      "Reflections redrawn", "反射重绘",
      "How often the surroundings mirrored in the cars' paint are redrawn. Less often: less work for the processor; the reflections lag a little.",
      "车漆上映出的周围环境多久重绘一次。次数越少，处理器负担越小；反射会略有滞后。",
      NULL, NULL, 0, 0, 0, 0, NULL, k_ch_redraw, (int)(sizeof k_ch_redraw / sizeof k_ch_redraw[0]) },
    { "PS3_NO_INTERIOR", GT5_SET_BOOL, GT5_APPLY_LIVE, GT5_PAGE_PERFORMANCE, 0, "",
      "No car interiors", "不加载车内饰",
      "The cars of a race are loaded without their cockpit interior, the game's own lighter setting. From the next race. Experimental: the cockpit view may look empty.",
      "比赛中的车辆不加载座舱内饰，这是游戏自带的轻量设置。从下一场比赛起生效。实验性：座舱视角可能显得空荡。",
      "1", "", 0, 0, 0, 0, NULL, NULL, 0 },
};

// [carpass] The cars left out of the shadow and the reflection pass, under Car detail. PS3_CAR_NO_SHADOW and
// PS3_CAR_NO_REFLECT in settings.bat, read by gt5_carlod.cpp at once. Each is shown only when the executable has
// the render call it switches.
const gt5_setting_def k_car_pass_rows[] = {
    { "PS3_CAR_NO_SHADOW", GT5_SET_BOOL, GT5_APPLY_LIVE, GT5_PAGE_PERFORMANCE, 0, "",
      "Cars cast no shadows", "车辆不投射阴影",
      "The cars are left out of the shadow pass: less work for the processor. The track's own shadows stay.",
      "车辆不参与阴影绘制：减轻处理器负担。赛道自身的阴影保留。",
      "1", "", 0, 0, 0, 0, NULL, NULL, 0 },
    { "PS3_CAR_NO_REFLECT", GT5_SET_BOOL, GT5_APPLY_LIVE, GT5_PAGE_PERFORMANCE, 0, "",
      "No cars in reflections", "反射中不显示车辆",
      "Other cars don't show in a car's paint and glass: less work for the processor. The track still does.",
      "车漆和玻璃的反射中不再出现其他车辆：减轻处理器负担。赛道仍会反射。",
      "1", "", 0, 0, 0, 0, NULL, NULL, 0 },
};

// [near] Which cars cast shadows, under "Cars cast no shadows" (PS3_CAR_SHADOW_NEAR, PS3_CAR_SHADOW_DIST;
// gt5_carshadow.cpp through gt5_carlod.cpp, at once). Shown only when the executable has what it reads.
const gt5_choice k_ch_car_shadow_near[] = {
    { "",  "Every car", "所有车辆", 0 },
    { "5", "Yours and the 5 nearest", "你的车和最近的 5 辆", 0 },
    { "3", "Yours and the 3 nearest", "你的车和最近的 3 辆", 0 },
    { "1", "Yours and the nearest", "你的车和最近的 1 辆", 0 },
    { "0", "Only yours", "只有你的车", 0 },
};
const gt5_choice k_ch_car_shadow_dist[] = {
    { "",   "Any distance", "任何距离", 0 },
    { "80", "80 m", NULL, 0 },
    { "50", "50 m", NULL, 0 },
    { "30", "30 m", NULL, 0 },
    { "15", "15 m", NULL, 0 },
};
const gt5_setting_def k_car_shadow_rows[] = {
    { "PS3_CAR_SHADOW_NEAR", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_PERFORMANCE, 0, "",
      "Car shadows", "车辆阴影",
      "Which cars cast a shadow. Fewer: less work for the processor. Your car keeps its shadow; the cars furthest away lose theirs first.",
      "哪些车辆投射阴影。越少：处理器负担越小。你的车始终保留阴影；离得最远的车最先失去阴影。",
      NULL, NULL, 0, 0, 0, 0, NULL, k_ch_car_shadow_near, (int)(sizeof k_ch_car_shadow_near / sizeof k_ch_car_shadow_near[0]) },
    { "PS3_CAR_SHADOW_DIST", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_PERFORMANCE, 0, "",
      "Car shadow distance", "车辆阴影距离",
      "Cars further from the camera than this cast no shadow. Your car keeps its shadow.",
      "比这更远的车辆不投射阴影。你的车始终保留阴影。",
      NULL, NULL, 0, 0, 0, 0, NULL, k_ch_car_shadow_dist, (int)(sizeof k_ch_car_shadow_dist / sizeof k_ch_car_shadow_dist[0]) },
};

// [rough] The cars' simplest models in the shadow pass only (PS3_CAR_SHADOW_ROUGH, gt5_carlod.cpp: at once). Shown
// only when the executable has the shadow call and the game's roughest-level bit.
const gt5_setting_def k_car_rough_row = {
    "PS3_CAR_SHADOW_ROUGH", GT5_SET_BOOL, GT5_APPLY_LIVE, GT5_PAGE_PERFORMANCE, 0, "",
    "Simplest cars in shadows", "阴影中使用最简车辆模型",
    "The cars' shadows are drawn from their simplest models: less work for the processor. The cars themselves look as before.",
    "车辆的阴影用其最简模型绘制：减轻处理器负担。车辆本身的样子不变。",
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
    "Far shadows redrawn", "远处阴影重绘",
    "How often the sun's shadows further from the camera are redrawn. The shadows near the camera are still redrawn every frame. Less often: less work for the processor; far shadows lag a little behind moving cars.",
    "离镜头较远的太阳阴影多久重绘一次。镜头附近的阴影仍然每帧重绘。次数越少，处理器负担越小；远处阴影会略微落后于移动的车辆。",
    NULL, NULL, 0, 0, 0, 0, NULL, k_ch_far_redraw, (int)(sizeof k_ch_far_redraw / sizeof k_ch_far_redraw[0]) };
// </settings-gen menu-rows>

int detail_step_of(const char* v)
{
    for (int i = 0; i < kDetailSteps; i++) if (!strcmp(v, k_detail_step[i])) return i;
    return -1;
}
// A key's stored value as the table writes it ("1080" is the Resolution's own "").
void detail_stored(const char* key, char* out, size_t n)
{
    gt5_setting_stored(key, out, n);
    if (!strcmp(key, "LD_RES_TARGET") && !strcmp(out, "1080")) out[0] = 0;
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

// [csteady] The cockpit view's head movement and level horizon, under its seat height on the Game page.
// Not in the settings registry: PS3_COCKPIT_HEAD and PS3_COCKPIT_LEVEL in settings.bat, read by
// gt5_cockpit.cpp at once. Shown only when the executable has the in-car camera they need.
const gt5_choice k_ch_cockpit_head[] = {    /* (launcher) chead */
    { "",   "As in the game", "游戏原样", 0 },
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
    { "1", "On: a tracker on this PC", "开：本机上的追踪软件", 0 },
    { "2", "On: from the network too (phone app)", "开：也接收网络（手机应用）", 0 },
};
const gt5_setting_def k_cockpit_steady_rows[] = {
    { "PS3_COCKPIT_HEAD", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_GAME, 0, "",
      "Cockpit view: head movement", "车内视角：头部晃动",
      "How much the driver's head moves with braking, corners and bumps.",
      "刹车、过弯和颠簸时驾驶员头部的晃动幅度。",
      NULL, NULL, 0, 0, 0, 0, NULL, k_ch_cockpit_head, (int)(sizeof k_ch_cockpit_head / sizeof k_ch_cockpit_head[0]) },
    { "PS3_COCKPIT_LEVEL", GT5_SET_BOOL, GT5_APPLY_LIVE, GT5_PAGE_GAME, 0, "",
      "Cockpit view: keep the horizon level", "车内视角：保持地平线水平",
      "The view turns with the car but never tilts sideways.",
      "视角随车转动，但不会左右倾斜。",
      "1", "", 0, 0, 0, 0, NULL, NULL, 0 },
    { "PS3_COCKPIT_LOOK", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_GAME, 0, "",
      "Cockpit view: look into turns", "车内视角：转弯时看向弯道",
      "The view turns toward the steering, this far at full lock.",
      "视角随转向转动，满舵时转到此角度。",
      NULL, NULL, 0, 0, 0, 0, NULL, k_ch_cockpit_look, (int)(sizeof k_ch_cockpit_look / sizeof k_ch_cockpit_look[0]) },
    // [headtrack] gt5_headtrack.cpp: PS3_HEADTRACK in settings.bat, read at once.
    { "PS3_HEADTRACK", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_GAME, 0, "",
      "Cockpit view: head tracking", "车内视角：头部追踪",
      "Your own head turns the driver's. Needs OpenTrack or a phone app sending \"UDP over network\" to this PC, port 4242.",
      "你的头部带动驾驶员的头部。需要 OpenTrack 或手机应用以“UDP over network”方式发送到本机的 4242 端口。",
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
const char* label_of(const gt5_setting_def* d) { return ui.zh && d->label_zh ? d->label_zh : TR(d->label_en); }
const char* help_of(const gt5_setting_def* d) { return ui.zh && d->help_zh ? d->help_zh : TR(d->help_en); }
const char* choice_label(const gt5_choice* c) { return ui.zh && c->label_zh ? c->label_zh : TR(c->label_en); }

const char* page_name(int p)
{
    switch (p) {
    case GT5_PAGE_DISPLAY: return T("Display", "画面");                 // (launcher) nav.*
    case GT5_PAGE_PERFORMANCE: return T("Performance", "性能");
    case GT5_PAGE_CONTROLS: return T("Controls", "操控");
    case GT5_PAGE_GAME: return T("Game", "游戏");
    case GT5_PAGE_SOUND: return T("Sound", "声音");
    default: return T("About", "关于");
    }
}

const char* row_idle_reason(const char* key);
// [hudlay] the Game page's race display rows (gt5_hud_edit_ui.h)
bool hudlay_theme_row(float width, bool* focused, bool* hovered);
bool hudlay_layout_row(float width, bool* focused, bool* hovered);

// The one test for "is there a row for this setting" (the page, the help box's size, the help under a
// row). A row of its own on a page: not one the launcher keeps for itself, not part of another row
// (GT5_SF_NO_ROW), and not one the renderer in use does nothing with (gt5_setting_hide: Vulkan, until
// it has it). With now, also not one that can't be used right now, which is simply not shown, nothing
// greyed out: the renderer didn't enable it (GT5_SF_NEEDS_HOST), or another setting leaves it idle
// (row_idle_reason). Without now: every row that may come and go (the help box is sized once for all).
bool has_row(const gt5_setting_def* d, bool now = false)
{
    if (d->page == GT5_PAGE_NONE || (d->flags & GT5_SF_NO_ROW)) return false;
    const unsigned flags = gt5_setting_flags(d->key);
    if (flags & GT5_SF_HIDDEN) return false;
    if (!now) return true;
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

void set_help_setting(const gt5_setting_def* d)
{
    snprintf(ui.help_key, sizeof ui.help_key, "%s", d->key);
    ui.help_text[0] = 0;
}
void set_help_text(const char* text)
{
    ui.help_key[0] = 0;
    snprintf(ui.help_text, sizeof ui.help_text, "%s", text);
}

void changed() { note_changed(); }

// The menu's own help texts (the settings' are in the registry).
const char* help_nav() { return T("Up and Down pick a page; Right, Enter or Cross goes into it.", "上下选择页面；按右、Enter 或 ✕ 进入。"); }
const char* help_keys()
{
    return T("Enter or Cross on a row, then press the key you want (Esc cancels). Insert or Square adds a second key; Delete or Triangle clears the row.",
             "在一行上按 Enter 或 ✕，然后按下想要的键（Esc 取消）。Insert 或 □ 添加第二个键；Delete 或 △ 清除该行。");
}
const char* help_wheel()
{
    return T("Enter or Cross on a row, then press the wheel's button, put the shifter in the gear or push the pedal down (Esc cancels). Insert or Square: none (a pedal: reversed). Delete or Triangle: as the wheel has it.",
             "在一行上按 Enter 或 ✕，然后按下方向盘上的按钮、把排挡杆挂入该挡位或把踏板踩到底（Esc 取消）。Insert 或 □：无（踏板：反向）。Delete 或 △：按方向盘默认。");
}
const char* help_link(bool url)
{
    return url ? T("Opens the page in your web browser.", "在浏览器中打开该页面。")
               : T("The game's log files. Add them when you report a problem.", "游戏的日志文件。报告问题时请附上。");
}
const char* note_unavailable() { return T("Not in this version yet.", "此版本尚不可用。"); }
const char* note_restart() { return T("A change applies after the game restarts.", "更改在重启游戏后生效。"); }

// [restartmark] When a row's change takes effect. A key in the settings registry says it there (the renderer can
// make one live at start-up); a row of the menu's own (texture detail, car detail, the cockpit...) says it in its
// own definition. gt5_setting_apply_of() answers "after a restart" for any key it doesn't know, so asking it about
// the menu's own rows marked live rows as restart ones and left the real restart ones (texture detail and
// filtering) with no mark under their label (JohnnyGusta, Discord #ideas, 5 Dec 2026).
gt5_setting_apply row_apply(const gt5_setting_def* d)
{
    return gt5_settings_find(d->key) ? gt5_setting_apply_of(d->key) : d->apply;
}

// The help box's height: what the longest help any row or screen can show needs at this width, so the
// box keeps one size while the focus moves (a box that grew and shrank would move the page under it).
// Measured again only when the width, the text size or the language changes.
float help_box_need(float wrap_w, float pad_y)
{
    static float last_w = -1.0f, last_px = -1.0f, need = 0.0f;
    static bool last_zh = false;
    static const gt5_lang_table* last_lang = nullptr;
    if (wrap_w == last_w && base_px() == last_px && ui.zh == last_zh && ui.lang == last_lang) return need;
    last_w = wrap_w; last_px = base_px(); last_zh = ui.zh; last_lang = ui.lang;
    const float gap = ImGui::GetStyle().ItemSpacing.y;
    float most = 0.0f;
    ImGui::PushFont(nullptr, help_px());
    const float note_h = ImGui::CalcTextSize(note_restart(), nullptr, false, wrap_w).y;
    const char* own[] = { help_nav(), help_keys(), help_wheel(), help_link(true), help_link(false) };
    for (const char* t : own) {
        const float h = ImGui::CalcTextSize(t, nullptr, false, wrap_w).y;
        if (h > most) most = h;
    }
    for (int i = 0; i < gt5_settings_count(); i++) {
        const gt5_setting_def* d = gt5_settings_at(i);
        if (!has_row(d)) continue;
        float h = 0.0f;
        if (help_of(d)) h += ImGui::CalcTextSize(help_of(d), nullptr, false, wrap_w).y + gap;
        if (!strcmp(d->key, "LD_FRAMEGEN")) {
            const gt5_setting_def* m = gt5_settings_find("LD_FRAMEGEN_MULT");
            if (m && help_of(m) && has_row(m)) h += ImGui::CalcTextSize(help_of(m), nullptr, false, wrap_w).y + gap;
        }
        h += note_h + gap;          // "applies after a restart" or "not in this version yet": the game may say either at start-up
        ImGui::PopFont();
        h += ImGui::CalcTextSize(label_of(d), nullptr, false, wrap_w).y + gap;   // the label, in the body's size
        ImGui::PushFont(nullptr, help_px());
        if (h - gap > most) most = h - gap;
    }
    ImGui::PopFont();
    need = floorf(most + pad_y * 2.0f + 1.0f);
    return need;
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
float g_help_needs = 0.0f;      // the height the help text took in the last frame
bool g_inline_help = false;     // the focused row shows its help itself, there is no box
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
const char* fg_label(int i, void*) { return i == 2 ? T("Only in replays", "仅在回放中") : i ? T("On", "开") : T("Off", "关"); }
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
        if (hdr_in_force()) return T("not used while HDR is on", "开启 HDR 时不使用");
    }
    if (!strcmp(key, "LD_HDR_PAPER") || !strcmp(key, "LD_HDR_PEAK")) {   // [hdr]
        gt5_setting_stored("LD_HDR", v, sizeof v);
        if (strcmp(v, "1")) return T("turn HDR on first", "请先开启 HDR");
    }
    if (!strcmp(key, "LD_DLSS_PRESET")) {
        gt5_setting_stored("LD_AA", v, sizeof v);
        if (_strnicmp(v, "dlaa", 4) && _strnicmp(v, "dlss", 4))
            return T("pick DLAA or a DLSS mode above first", "请先在上方选择 DLAA 或 DLSS 模式");
    } else if (!strcmp(key, "GT5_FSR_UP_VERSION")) {
        gt5_setting_stored("LD_AA", v, sizeof v);
        if (_strnicmp(v, "fsr", 3)) return T("pick an FSR mode above first", "请先在上方选择 FSR 模式");
    } else if (!strcmp(key, "LD_DLSS_SCALE")) {
        gt5_setting_stored("LD_AA", v, sizeof v);
        if (_stricmp(v, "dlss_c"))
            return T("only for \"DLSS: custom scale\" above", "仅用于上方的“DLSS：自定义比例”");
    } else if (!strcmp(key, "LD_FG_METHOD")) {
        if (!fg_is_on()) return T("turn frame generation on first", "请先开启帧生成");
    } else if (!strcmp(key, "LD_FRAMEGEN_MULT")) {
        if (!fg_is_on()) return T("turn frame generation on first", "请先开启帧生成");
        if (fg_one_frame()) return T("2x with this generator", "此生成器为 2x");
    } else if (!strcmp(key, "PS3_WINDOW_SIZE")) {
        gt5_setting_stored("GT5_LAUNCH_WINDOW", v, sizeof v);
        if (v[0] && _stricmp(v, "windowed"))
            return T("only in window mode", "仅在窗口模式下有效");
    } else if (!strcmp(key, "PS3_MOUSE_STEER_SENS") || !strcmp(key, "PS3_MOUSE_STEER_CENTER")) {
        if (!gt5_setting_bool("PS3_MOUSE_STEER", 0))
            return T("turn \"Steer with the mouse\" on first", "请先开启“用鼠标转向”");
    } else if (!strcmp(key, "PS3_PAD_STEER_LOCK")) {   // [padsteer] #86; [tilt] the tilt turns the same wheel
        if (!gt5_setting_bool("PS3_PAD_STEER", 0) && !gt5_setting_bool("PS3_TILT_STEER", 0))
            return T("turn \"Steer with the stick, without delay\" on first", "请先开启“用摇杆转向，无延迟”");
        if (gt5_setting_bool("PS3_MOUSE_STEER", 0))
            return T("not used while the mouse steers", "鼠标转向时不使用");
    } else if (!strcmp(key, "PS3_TILT_STEER_ANGLE")) {
        if (!gt5_setting_bool("PS3_TILT_STEER", 0))
            return T("turn \"Steer by tilting the controller\" on first", "请先开启“倾斜手柄转向”");
        if (gt5_setting_bool("PS3_MOUSE_STEER", 0))
            return T("not used while the mouse steers", "鼠标转向时不使用");
    } else if (!strcmp(key, "PS3_WHEEL_RANGE") || !strcmp(key, "PS3_WHEEL_FFB") || !strcmp(key, "PS3_WHEEL_FFB_INVERT") ||
               !strcmp(key, "PS3_WHEEL_BUTTONS") || !strcmp(key, "PS3_WHEEL_MODEL")) {
        gt5_setting_stored("PS3_WHEEL", v, sizeof v);
        if (!_stricmp(v, "off") || !_stricmp(v, "0") || !_stricmp(v, "no"))
            return T("the steering wheel is switched off above", "上方已关闭方向盘");
        if (gt5_setting_bool("PS3_MOUSE_STEER", 0))
            return T("not used while the mouse steers", "鼠标转向时不使用");
        if (gt5_setting_bool("PS3_PAD_STEER", 0) || gt5_setting_bool("PS3_TILT_STEER", 0))
            return T("not used while the stick steers the wheel", "摇杆转向时不使用");
    } else if (!strncmp(key, "GT5_LOOK", 8)) {
        // [look] The look is drawn by the menu's overlay pass, which the renderer leaves out on the frames frame
        // generation makes (rsx_live_draw.c, fg_real): with it always on the look never shows (Desturno). Frame
        // generation in replays only leaves races as they were.
        gt5_setting_stored("LD_FRAMEGEN", v, sizeof v);
        if (fg_is_on() && _stricmp(v, "replay")) return T("not with frame generation", "开启帧生成时无效");
    } else if (!strncmp(key, "GT5_AUTOPILOT", 13)) {    // [autopilot]
        if (gt5_autopilot_lan()) return T("not in LAN play", "局域网联机时不可用");
    } else if (!strcmp(key, "GT5_HUD_WIDE")) {          // [gamehud]
        if (!ps3_display_wide()) return T("only with a picture wider than 16:9", "仅在画面宽于 16:9 时有效");
    } else if (!strcmp(key, "GT5_SPOTTER_VOLUME")) {    // [spotter]
        gt5_setting_str("GT5_SPOTTER", v, sizeof v);
        if (!v[0] || !strcmp(v, "0")) return T("turn the spotter on first", "请先开启语音提示");
    } else if (!strncmp(key, "GT5_HUD_RADAR_", 14)) {   // [radar] its other rows with it off, the own place's without it
        if (!gt5_setting_bool("GT5_HUD_RADAR", 0))
            return T("turn the radar on first", "请先开启雷达");
        if ((!strcmp(key, "GT5_HUD_RADAR_X") || !strcmp(key, "GT5_HUD_RADAR_Y")) && !radar_own_place())
            return T("only for \"Own place\" above", "仅用于上方的“自定义位置”");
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
        ImGui::TextColored(kNext, "%s", T("applies after a restart", "重启游戏后生效"));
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
    if (unavailable && aa_row) { text = st.aa_state; col = kNext; text2 = T("add NVIDIA DLSS or AMD FSR in the launcher first", "请先在启动器中添加 NVIDIA DLSS 或 AMD FSR"); }
    else if (unavailable) text = T("not in this version yet", "此版本尚不可用");
    else if (idle) text = idle;
    else if (!strcmp(d->key, "GT5_SPEED") && gt5_setting_is("GT5_SPEED", "30") && !fg_is_on()) {
        // [fps30] 30 with frame generation off: where to fill it back up to 60 (only where that row is shown).
        const gt5_setting_def* fg = gt5_settings_find("LD_FRAMEGEN");
        if (fg && has_row(fg, true))
            text = T("frame generation (Display page) can show 60 again", "“画面”页的帧生成可让屏幕重新显示 60 帧");
    }
    else if (!strcmp(d->key, "LD_FRAMEGEN") && have && st.fg_state[0]) { text = st.fg_state; col = kLive; }   // what is made and shown now, or why not
    else if (aa_row) {
        char cur[32];
        gt5_setting_stored("LD_AA", cur, sizeof cur);
        if (cur[0]) { text = st.aa_state; col = kLive; }    // "DLAA, 2304x972" / "not in this frame (menu or 2D)"
    }
    else if (gt5_setting_pending_restart(d->key)) { text = T("restart the game to apply", "请重启游戏以应用"); col = kNext; }
    else if (gt5_setting_apply_of(d->key) != GT5_APPLY_LIVE) text = T("applies after a restart", "重启游戏后生效");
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

void setting_row(const gt5_setting_def* d, const PadEdges& pad)
{
    ImGui::PushID(d->key);
    const unsigned flags = gt5_setting_flags(d->key);
    const bool unavailable = (flags & GT5_SF_NEEDS_HOST) && !(flags & GT5_SF_ENABLED);
    const char* idle = unavailable ? nullptr : row_idle_reason(d->key);
    // A row that can't be used right now never gets here: the page asks has_row(d, true) first.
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
    if (focused) { g_rows.any_focus = true; set_help_setting(d); note_focus(d->key); }
    else if (hovered && !ui.keyboard_last) set_help_setting(d);
    // [freecam] a row of the menu's own (not in the registry): its help as plain text
    if ((focused || (hovered && !ui.keyboard_last)) && !gt5_settings_find(d->key))
        set_help_text(help_of(d) ? help_of(d) : "");
    float bottom = label_bottom > item_max.y ? label_bottom : item_max.y;

    // In a low window there is no box for the help under the page: the row with the focus shows its
    // help itself, under its label and value.
    // (Whether it waits for a restart, or isn't there yet, the small line under the label says.)
    // [mousetip] Only while the keyboard or a pad moves the focus. With the mouse, the help appeared under the row a
    // click had just focused and left the row focused before it, so the rows moved while the button was down and
    // the click landed on something else, or on the help (JohnnyGusta: half the clicks needed a second one). The
    // mouse gets the help as a tooltip.
    if (!ui.keyboard_last && hovered && help_of(d) && !ImGui::IsAnyItemActive()) mouse_help_tip(d->key, help_of(d));
    if (g_inline_help && focused && ui.keyboard_last && help_of(d)) {
        ImGui::SetCursorScreenPos(ImVec2(at_screen.x, bottom + S(6)));
        ImGui::PushFont(nullptr, help_px());
        ImGui::PushTextWrapPos(at.x + g_row.full);
        ImGui::TextColored(kDim, "%s", help_of(d));
        if (!strcmp(d->key, "LD_FRAMEGEN")) {
            const gt5_setting_def* m = gt5_settings_find("LD_FRAMEGEN_MULT");
            if (m && help_of(m) && has_row(m)) ImGui::TextColored(kDim, "%s", help_of(m));
        }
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

void stats_lines(const gt5_menu_stats& st, bool compact)
{
    char line[256];
    size_t n = 0;
    line[0] = 0;
    #define ADD(...) do { n += (size_t)snprintf(line + n, sizeof line - n, "%s", n ? "    " : ""); n += (size_t)snprintf(line + n, sizeof line - n, __VA_ARGS__); if (n >= sizeof line) n = sizeof line - 1; } while (0)
    if (st.game_fps >= 0) ADD(T("Game %.0f fps", "游戏 %.0f 帧"), st.game_fps);
    if (st.shown_fps >= 0) ADD(T("Shown %.0f", "显示 %.0f"), st.shown_fps);
    if (st.drawn_fps >= 0 && !compact) ADD(T("Drawn %.0f", "绘制 %.0f"), st.drawn_fps);
    if (st.made_fps >= 0 && (st.made_fps > 0.5f || !compact)) ADD(T("Made %.0f", "生成 %.0f"), st.made_fps);
    if (n) ImGui::TextUnformatted(line);
    n = 0; line[0] = 0;
    if (st.cpu_cores >= 0) ADD(T("CPU %.1f cores busy", "CPU 占用 %.1f 核"), st.cpu_cores);
    if (st.gpu_ms >= 0) ADD(T("GPU %.1f ms a frame", "GPU 每帧 %.1f 毫秒"), st.gpu_ms);
    if (n) ImGui::TextUnformatted(line);
    if (compact) return;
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
        if (c.pc_pct >= 0) ADD(T("Whole PC %.0f%% busy", "整机处理器占用 %.0f%%"), c.pc_pct);
        if (c.ghz > 0) ADD(T("Clock %.1f GHz", "频率 %.1f GHz"), c.ghz);
        if (c.zones && c.zone_moved) ADD(T("Thermal zone %.0f C", "温度区 %.0f C"), c.zone_c);
        if (c.passive_pct >= 0 && c.passive_pct < 99.5f) ADD(T("Held to %.0f%% for heat", "因发热限制在 %.0f%%"), c.passive_pct);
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
        ImGui::TextColored(kDim, "%s", T("No numbers from the game yet.", "游戏尚未提供数据。"));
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
            ImGui::PlotLines("##fps", ui.fps_hist, ui.fps_n, 0, T("game frames a second", "游戏帧率"), 0.0f, top * 1.1f,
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
    if (!stats_get(&st) || st.game_fps < 0) return;
    const double t = now_s();
    if (t - ui.fps_t < 0.5) return;
    ui.fps_t = t;
    const int cap = (int)(sizeof ui.fps_hist / sizeof ui.fps_hist[0]);
    if (ui.fps_n == cap) { memmove(ui.fps_hist, ui.fps_hist + 1, (size_t)(cap - 1) * sizeof(float)); ui.fps_n--; }
    ui.fps_hist[ui.fps_n++] = st.game_fps;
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
    ImGui::TextColored(kNext, "%s %s", T("Restart the game to apply:", "重启游戏后生效："), list);
    ImGui::PopTextWrapPos();
}

void settings_page(int page, const PadEdges& pad)
{
    if (g_show_heading) heading(page_name(page));     // in a low window the page list says which page it is
    if (page == GT5_PAGE_PERFORMANCE) readout_block();
    if (page == GT5_PAGE_PERFORMANCE) detail_follow();            // [detail]
    plan_rows();
    for (int i = 0; i < gt5_settings_count(); i++) {
        const gt5_setting_def* d = gt5_settings_at(i);
        if (d->page != page || !has_row(d, true)) continue;
        setting_row(d, pad);
        if (!strcmp(d->key, "PS3_LANG") && gt5_units_found())                // [units] the language picks them if not set
            for (const gt5_setting_def& r : k_unit_rows) setting_row(&r, pad);
        if (!strcmp(d->key, "PS3_COCKPIT_FOV") && gt5_outside_fov_found())   // [outfov] next to the cockpit's
            setting_row(&k_outside_fov_row, pad);
        if (!strcmp(d->key, "PS3_COCKPIT_FOV") && gt5_chasecam_found())      // [chasecam] under the outside views'
            for (const gt5_setting_def& r : k_chase_rows) setting_row(&r, pad);
        if (!strcmp(d->key, "PS3_COCKPIT_FOV") && gt5_orbit_found())         // [orbit] under the chase view's
            setting_row(&k_orbit_row, pad);
        if (!strcmp(d->key, "PS3_COCKPIT_HEIGHT") && gt5_cockpit_steady_found())   // [csteady]
            for (const gt5_setting_def& r : k_cockpit_steady_rows) setting_row(&r, pad);
    }
    if (page == GT5_PAGE_GAME && gt5_freecam_found())        // [freecam]
        for (const gt5_setting_def& d : k_freecam_rows) setting_row(&d, pad);
    if (page == GT5_PAGE_GAME && gt5_freecam_found()) {      // [photo] [campath] what the free camera can do
        int n = 0;
        const gt5_setting_def* r = photo_rows(&n);
        for (int i = 0; i < n; i++) setting_row(&r[i], pad);
        r = campath_rows(&n);
        for (int i = 0; i < n; i++) setting_row(&r[i], pad);
    }
    if (page == GT5_PAGE_GAME && gt5_autopilot_found())      // [autopilot]
        for (const gt5_setting_def& d : k_autopilot_rows) setting_row(&d, pad);
    if (page == GT5_PAGE_GAME) setting_row(&k_hud_row, pad);  // [hudoff]
    if (page == GT5_PAGE_GAME)                                // [gamehud]
        for (int i = 0; i < 2; i++)
            if (gt5_hud_found() & (1 << i)) setting_row(&k_gamehud_rows[i], pad);
    if (page == GT5_PAGE_GAME)                                // [hudlay] the port's own pieces can be placed everywhere
        for (const gt5_setting_def& d : k_hudlay_rows) setting_row(&d, pad);
    if (page == GT5_PAGE_GAME && gt5_telemetry_found()) {     // [carhud]
        for (const gt5_setting_def& d : k_carhud_rows) setting_row(&d, pad);
        for (const gt5_setting_def& d : k_laps_rows) setting_row(&d, pad);   // [hudlay]
    }
    if (page == GT5_PAGE_GAME && gt5_radar_found()) {         // [radar] a row not in use now is left out
        for (const gt5_setting_def& d : k_radar_rows) if (!row_idle_reason(d.key)) setting_row(&d, pad);
        for (const gt5_setting_def& d : k_spotter_rows) if (!row_idle_reason(d.key)) setting_row(&d, pad);   // [spotter]
    }
    if (page == GT5_PAGE_DISPLAY && core_look_ok())           // [look]
        for (const gt5_setting_def& d : k_look_rows) setting_row(&d, pad);
    wlook_rows(page, 0, setting_row, pad);                        // [wlook] grain, corners, sharpen, colour table, saved look
    if (page == GT5_PAGE_DISPLAY)                                 // [texlow]
        for (const gt5_setting_def& d : k_tex_rows) setting_row(&d, pad);
    if (page == GT5_PAGE_PERFORMANCE) setting_row(&k_detail_row, pad);   // [detail]
    if (page == GT5_PAGE_PERFORMANCE && gt5_governor_found())   // [gov]
        setting_row(&k_auto_detail_row, pad);
    if (page == GT5_PAGE_PERFORMANCE && gt5_bspeclight_found())   // [bspec-light]
        setting_row(&k_bspec_light_row, pad);
    if (page == GT5_PAGE_PERFORMANCE) {                           // [cool] Run cooler, Menu frame rate, background
        setting_row(&k_cool_rows[0], pad);
        if (gt5_idlerate_menu_found()) setting_row(&k_cool_rows[1], pad);
        setting_row(&k_cool_rows[2], pad);
    }
    if (page == GT5_PAGE_PERFORMANCE && gt5_car_detail_found())   // [carlod]
        setting_row(&k_car_detail_row, pad);
    if (page == GT5_PAGE_PERFORMANCE && gt5_world_detail_found()) // [world]
        setting_row(&k_world_detail_row, pad);
    if (page == GT5_PAGE_PERFORMANCE && gt5_car_detail_found()) setting_row(&k_detail_dist_row, pad);   // [dist]
    if (page == GT5_PAGE_PERFORMANCE && (gt5_world_shadow_found() & 1))   // [world]
        for (int i = 0; i < 4; i++)
            if (i < 3 || (gt5_world_shadow_found() & 2)) setting_row(&k_world_rows[i], pad);
    if (page == GT5_PAGE_PERFORMANCE) {                           // [race]
        setting_row(&k_race_rows[0], pad);
        if (gt5_mirror_found()) setting_row(&k_race_rows[1], pad);
        if (gt5_skip_found() & 1) setting_row(&k_race_rows[2], pad);
        if (gt5_skip_found() & 2) setting_row(&k_race_rows[3], pad);
        if (gt5_envshadow_found() & 1) setting_row(&k_rate_rows[0], pad);   // [rates]
        if (gt5_envshadow_found() & 8) setting_row(&k_far_rate_row, pad);    // [far] under "Sun shadows redrawn"
        if (gt5_envshadow_found() & 4) setting_row(&k_rate_rows[1], pad);
        if (gt5_interior_found()) setting_row(&k_rate_rows[2], pad);
    }
    if (page == GT5_PAGE_PERFORMANCE)                             // [carpass]
        for (int i = 0; i < 2; i++) {
            if (gt5_car_passes_found() & (1 << i)) setting_row(&k_car_pass_rows[i], pad);
            if (i == 0 && (gt5_car_passes_found() & 1) && gt5_carshadow_found())   // [near] under "Cars cast no shadows"
                for (const gt5_setting_def& r : k_car_shadow_rows) setting_row(&r, pad);
            if (i == 0 && gt5_car_shadow_rough_found()) setting_row(&k_car_rough_row, pad);   // [rough]
        }
    wlook_rows(page, 1, setting_row, pad);   // [wlook] sun glare, shadow reach (Display), drift (Game), shadow fade (Performance)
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
        set_help_text(help_link(url != nullptr));
    }
}

void about_page()
{
    if (g_show_heading) heading(page_name(GT5_PAGE_ABOUT));
    ImGui::PushFont(nullptr, base_px() * 1.3f);
    ImGui::TextUnformatted(title_text());
    ImGui::PopFont();
    ImGui::TextColored(kDim, "%s", T("PC recompilation", "PC 重编译版"));                               // (launcher) subtitle
    ImGui::Dummy(ImVec2(0, S(8)));
    ImGui::PushTextWrapPos(0.0f);
    ImGui::Text("%s:  %s", T("Version", "版本"), version_text()[0] ? version_text() : T("development build", "开发版本"));   // (launcher) version, devbuild
    gt5_menu_stats st;
    if (stats_get(&st) && st.gpu_name[0]) ImGui::Text("%s:  %s", T("Graphics card", "显卡"), st.gpu_name);
    ImGui::Dummy(ImVec2(0, S(10)));
    ImGui::TextUnformatted(T("An unofficial PC port of Gran Turismo 5 made by static recompilation. It needs your own copy of the game; nothing from the game is distributed.",
                             "通过静态重编译制作的非官方《GT赛车5》PC 移植版。需要你自己拥有的游戏副本；不分发任何游戏内容。"));   // (launcher) help.about
    ImGui::PopTextWrapPos();
    ImGui::Dummy(ImVec2(0, S(10)));
    float w = S(380);
    if (w > ImGui::GetContentRegionAvail().x) w = ImGui::GetContentRegionAvail().x;
    link_button(T("Report a problem", "报告问题"), "https://github.com/MormonFTP-hub/gt5-recomp/issues/new/choose", w);   // (launcher) help.*
    link_button(T("Read the FAQ", "常见问题"), "https://github.com/MormonFTP-hub/gt5-recomp#faq", w);
    link_button(T("Version history", "版本历史"), "https://github.com/MormonFTP-hub/gt5-recomp/blob/main/VERSIONS.md", w);
    link_button(T("Changelog", "更新日志"), "https://github.com/MormonFTP-hub/gt5-recomp/blob/main/CHANGELOG.md", w);
    link_button(T("Open the logs folder", "打开日志文件夹"), nullptr, w);
    {   // [win] the way to quit with a controller alone
        ImGui::PushID("##quitgame");
        const char* qt = T("Quit the game", "退出游戏");
        const bool pressed = value_button(qt, w, nullptr, true);
        ImGui::PopID();
        if (pressed) quit_ask();
        if (ImGui::IsItemFocused()) {
            g_rows.any_focus = true;
            note_focus(qt);
            show_whole_row(qt, ImGui::GetItemRectMin(), ImGui::GetItemRectMax());
            set_help_text("");
        }
    }
    ImGui::Dummy(ImVec2(0, S(8)));
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextColored(kDim, "%s", T("Discord: mormonftp", "Discord：mormonftp"));
    ImGui::TextColored(kDim, "%s Dear ImGui %s (MIT).", T("The menu is drawn with", "菜单绘制使用"), ImGui::GetVersion());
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
    const char* help = help_keys();
    if (g_inline_help) note_text(help);
    float rw = S(300);
    if (rw > ImGui::GetContentRegionAvail().x) rw = ImGui::GetContentRegionAvail().x;
    if (value_button(T("Reset to defaults", "恢复默认"), rw, nullptr, true)) { bind_cancel(); gt5_kb_defaults(&ui.keys); save_keys(); }   // (launcher) kb.reset
    if (ImGui::IsItemFocused()) { g_rows.any_focus = true; set_help_text(help); note_focus("reset"); }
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
            note_text(T("A wheel's +, -, dial and Enter: these keys work only while the game sees a Driving Force GT (Wheel the game sees, on the Controls page), a real wheel or one steered by a controller or the mouse.",
                        "方向盘的 +、-、旋钮和 Enter：这些按键仅在游戏识别为 Driving Force GT 时有效（见“控制”页的“游戏识别的方向盘”），可以是真实方向盘，也可以是用手柄或鼠标操控的方向盘。"));   // (launcher) kb.wheel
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
        if (focused) set_help_text(help);
    }
    ImGui::Dummy(ImVec2(0, S(6)));
    note_text(T("The rows are GT5's own pad buttons: change a button's job in the game's options and its key follows. Left View, Right View and Flash Lights have no button at first: give them one in the game, then a key here.",
                "这些行是 GT5 自己的手柄按钮：在游戏选项中更改按钮的功能后，对应的按键也随之改变。“左视角”“右视角”和“闪灯”默认没有按钮：先在游戏中分配一个，再在这里设置按键。"));   // (launcher) kb.views, shortened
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
    const char* help = T("Only for pedals, wheel buttons or a shifter that plug in with their own USB cable. Enter or Cross: the next device found. Delete or Triangle: the wheel's own. Then set the pedals and buttons below.",
                         "仅用于单独插 USB 线的踏板、方向盘按钮或排挡杆。Enter 或 ✕：下一个找到的设备。Delete 或 △：方向盘自带的。然后在下方设置踏板和按钮。");
    char cur[3][128], val[3][192];
    float max_a = 0, max_c = 0;
    for (int x = 0; x < 3; x++) {
        gt5_setting_stored(key[x], cur[x], sizeof cur[x]);
        if (!cur[x][0] || !_stricmp(cur[x], "wheel")) snprintf(val[x], sizeof val[x], "%s", T("The wheel", "方向盘本身"));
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
        if (focused) set_help_text(help);
    }
}

void wheel_screen(const PadEdges& pad)
{
    heading(T("Wheel buttons and pedals", "方向盘按钮和踏板"));
    gt5_menu_wheel w;
    const bool have = wheel_get(&w);
    const char* help = help_wheel();
    if (g_inline_help) note_text(help);
    ImGui::PushTextWrapPos(0.0f);
    if (have) ImGui::TextColored(kLive, "%s  %s", T("Reading:", "正在读取："), w.name[0] ? w.name : T("a steering wheel", "方向盘"));
    else ImGui::TextColored(kNext, "%s", T("No steering wheel found, so a button can't be picked by pressing it. Plug the wheel in before starting the game.",
                                           "未找到方向盘，因此无法通过按下按钮来选择。请在启动游戏前连接方向盘。"));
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
    note_text(T("Changes here apply after a restart.", "此处的更改在重启游戏后生效。"));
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
    float max_a = 0, max_c = ImGui::CalcTextSize(T("Press a button on the wheel...", "请按下方向盘上的按钮...")).x;
    if (ImGui::CalcTextSize(T("Put the shifter in that gear...", "请将排挡杆挂入该挡位...")).x > max_c)
        max_c = ImGui::CalcTextSize(T("Put the shifter in that gear...", "请将排挡杆挂入该挡位...")).x;
    for (int p = 0; p < 3; p++) {
        const int a = ui.wheel.pedal_axis[p];
        char dev[96];
        gt5_setting_stored(pedal_dev_key[p], dev, sizeof dev);
        if (a == -2) snprintf(pedal_val[p], sizeof pedal_val[p], "%s", T("As the wheel has it", "按方向盘默认"));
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
        if (n < 0 && on_shifter) snprintf(btn_val[i], sizeof btn_val[i], "%s", T("As the shifter has it", "按排挡杆默认"));
        else if (n < 0) snprintf(btn_val[i], sizeof btn_val[i], "%s", T("As the wheel has it", "按方向盘默认"));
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
                                     waiting ? T("Push the pedal down...", "请踩下踏板...") : pedal_val[p], waiting || a != -2 ? kText : kDim, waiting, cols,
                                     &focused, &rclick);
        if (ui.bind == BIND_NONE) {
            if (pressed && have) bind_begin(BIND_WHEEL_PEDAL, p, false);
            else if (rclick || (focused && (pad.square || ImGui::IsKeyPressed(ImGuiKey_Insert, false)))) { if (a >= 0) { ui.wheel.pedal_inv[p] = !ui.wheel.pedal_inv[p]; save_wheel(); } }
            else if (focused && (pad.triangle || ImGui::IsKeyPressed(ImGuiKey_Delete, false))) { ui.wheel.pedal_axis[p] = -2; ui.wheel.pedal_inv[p] = 0; gt5_setting_set(pedal_dev_key[p], ""); save_wheel(); }
        }
        if (focused) set_help_text(help);
    }
    ImGui::Dummy(ImVec2(0, S(6)));
    ImGui::TextColored(kDim, "%s", T("Buttons", "按钮"));
    for (int i = 0; i < GT5_WHEEL_BUTTONS; i++) {
        const int n = ui.wheel.btn[i];
        const bool waiting = ui.bind == BIND_WHEEL_BUTTON && ui.bind_row == i;
        bool focused = false, rclick = false;
        const char* wait_text = !strncmp(gt5_wheel_button(i), "gear", 4) ? T("Put the shifter in that gear...", "请将排挡杆挂入该挡位...")
                                                                          : T("Press a button on the wheel...", "请按下方向盘上的按钮...");
        const bool pressed = map_row(i, i, TR(gt5_wheel_button_label(i, ui.zh)), "",
                                     waiting ? wait_text : btn_val[i], waiting || n >= 0 ? kText : kDim, waiting, cols,
                                     &focused, &rclick);
        if (ui.bind == BIND_NONE) {
            if (pressed && have) bind_begin(BIND_WHEEL_BUTTON, i, false);
            else if (rclick || (focused && (pad.square || ImGui::IsKeyPressed(ImGuiKey_Insert, false)))) { ui.wheel.btn[i] = 0; ui.wheel.sh[i] = 0; save_wheel(); }
            else if (focused && (pad.triangle || ImGui::IsKeyPressed(ImGuiKey_Delete, false))) { ui.wheel.btn[i] = -1; ui.wheel.sh[i] = 0; save_wheel(); }
        }
        if (focused) set_help_text(help);
    }
}

// ---- the bottom: help for what the focus is on, and the keys -----------------------------------------------

void footer(float height)
{
    ImGui::PushStyleColor(ImGuiCol_ChildBg, kNav);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(S(18), S(12)));
    ImGui::BeginChild("##help", ImVec2(0, height), ImGuiChildFlags_AlwaysUseWindowPadding, ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoScrollbar);
    const gt5_setting_def* d = ui.help_key[0] ? gt5_settings_find(ui.help_key) : nullptr;
    ImGui::PushTextWrapPos(0.0f);
    if (d) {
        ImGui::TextColored(kText, "%s", label_of(d));
        const char* h = help_of(d);
        const unsigned flags = gt5_setting_flags(d->key);
        ImGui::PushFont(nullptr, help_px());
        if (h) ImGui::TextColored(kDim, "%s", h);
        if (!strcmp(d->key, "LD_FRAMEGEN")) {
            const gt5_setting_def* m = gt5_settings_find("LD_FRAMEGEN_MULT");
            if (m && help_of(m) && has_row(m)) ImGui::TextColored(kDim, "%s", help_of(m));
        }
        if ((flags & GT5_SF_NEEDS_HOST) && !(flags & GT5_SF_ENABLED))
            ImGui::TextColored(kNext, "%s", note_unavailable());
        else if (row_apply(d) == GT5_APPLY_RESTART)   /* [restartmark] the menu's own rows by their own definition */
            ImGui::TextColored(kNext, "%s", note_restart());
        ImGui::PopFont();
    } else if (ui.help_text[0]) {
        ImGui::PushFont(nullptr, help_px());
        ImGui::TextColored(kDim, "%s", ui.help_text);
        ImGui::PopFont();
    }
    ImGui::PopTextWrapPos();
    g_help_needs = ImGui::GetCursorPosY() - ImGui::GetStyle().ItemSpacing.y + ImGui::GetStyle().WindowPadding.y;   // for the next frame
    ImGui::EndChild();
    ImGui::PopStyleVar();
    ImGui::PopStyleColor();
}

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
    ui.help_key[0] = 0;
    ui.help_text[0] = 0;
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
// one left, so it doesn't blink). Where on the picture: radar_centre. Three looks (GT5_HUD_RADAR_STYLE):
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
    static double last_near;
    const double t = now_s();
    if (rd.count > 0) last_near = t;
    if (look.near_only && rd.count == 0 && t - last_near > 1.5) return;
    const ImGuiIO& io = ImGui::GetIO();
    const float W = io.DisplaySize.x, H = io.DisplaySize.y;
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    const PortPlace pl = port_place("radar");                      // [hudlay] moved, sized, faded or left out
    if (pl.hidden) return;
    PortFade fade(dl, pl.alpha);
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
        auto car = [&](ImVec2 p, float ux, float uy, ImU32 body) {
            const float vx = -uy, vy = ux;
            auto at = [&](float a, float b) { return ImVec2(p.x + ux * a + vx * b, p.y + uy * a + vy * b); };
            dl->AddQuadFilled(at(hl, -hw), at(hl, hw), at(-hl, hw), at(-hl, -hw), body);
            dl->AddQuadFilled(at(hl, -hw), at(hl, hw), at(hl * 0.4f, hw), at(hl * 0.4f, -hw), IM_COL32(255, 255, 255, 110));
        };
        dl->PushClipRect(ImVec2(c.x - R, c.y - R), ImVec2(c.x + R, c.y + R), true);
        for (int i = rd.count - 1; i >= 0; i--) {                  // the nearest drawn last, on top
            const Gt5RadarCar& o = rd.car[i];
            const bool beside = fabsf(o.ahead) < 4.6f && fabsf(o.right) < 3.5f;
            const float edge = o.dist / range_m;                   // fades over the outer fifth
            const float a = edge > 0.8f ? 1.0f - (edge - 0.8f) * 3.0f : 1.0f;
            const ImVec4 col = beside ? kNext : kBlue;
            car(ImVec2(c.x + o.right * k, c.y - o.ahead * k), o.dir_right, -o.dir_ahead,
                ImGui::GetColorU32(ImVec4(col.x, col.y, col.z, fmaxf(a, 0.4f))));
        }
        car(c, 0.0f, -1.0f, ImGui::GetColorU32(kAccent));          // the player's, pointing up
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
        const float a = fmaxf(edge > 0.8f ? 1.0f - (edge - 0.8f) * 3.0f : 1.0f, 0.4f);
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
            ui.page = (ui.page + turn + GT5_PAGE_COUNT) % GT5_PAGE_COUNT;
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
        const char* note = ui.save_failed ? T("Settings couldn't be saved", "无法保存设置")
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

    // sizes: page list | page, the help under them, the keys at the bottom (one line, or two in a
    // narrow window that has the height)
    const bool low = H < b * 30.0f;
    char close[64];
    Hints hints = hints_now(close, sizeof close);
    ImGui::PushFont(nullptr, small_px());
    if (low) hints_one_line(&hints, inner_w);
    const float hint_h = (float)hint_lines(hints, inner_w) * ImGui::GetTextLineHeightWithSpacing();
    ImGui::PopFont();
    const float avail_h = ImGui::GetContentRegionAvail().y - hint_h - ImGui::GetStyle().ItemSpacing.y * 2.0f;
    // The help box: as tall as the longest help needs at this width (one size while the focus moves),
    // never under three lines and never more than two fifths of the room. When that would leave the
    // page less than about four rows, there is no box: the focused row shows its help itself.
    float help_h = help_box_need(inner_w - S(18) * 2.0f, S(12));
    if (help_h < b * 3.4f) help_h = b * 3.4f;
    if (help_h > avail_h * 0.42f) help_h = avail_h * 0.42f;
    help_h = floorf(help_h);
    (void)help_h;
    g_inline_help = true;                       // no box under the page: a row's few words show under it when it has the focus
    g_show_heading = avail_h >= b * 14.0f;
    ui.tv.help_inline = g_inline_help;
    const float body_h = floorf(g_inline_help ? avail_h + ImGui::GetStyle().ItemSpacing.y : avail_h - help_h);
    float nav_w = 0.0f;
    for (int p = 0; p < GT5_PAGE_COUNT; p++) { const float w = ImGui::CalcTextSize(page_name(p)).x; if (w > nav_w) nav_w = w; }
    nav_w = floorf(nav_w + S(tight ? 20 : 28) * 2.0f + S(8) * 2.0f);
    if (nav_w < S(110)) nav_w = S(110);
    // the page list's entries share its height, two lines of text each at most (1.4 at least: in a
    // very low window the list scrolls, with the wheel or as the focus moves)
    const float entry_h = floorf(clampf((body_h - S(8) * 2.0f) / (float)GT5_PAGE_COUNT - ImGui::GetStyle().ItemSpacing.y, b * 1.4f, b * 2.0f));

    // the page list
    ImGui::PushStyleColor(ImGuiCol_ChildBg, kNav);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(S(8), S(8)));
    ImGui::BeginChild("##nav", ImVec2(nav_w, body_h), ImGuiChildFlags_AlwaysUseWindowPadding, ImGuiWindowFlags_NoScrollbar);
    bool nav_focused = false;
    for (int p = 0; p < GT5_PAGE_COUNT; p++) {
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
        if (!g_inline_help) set_help_text(help_nav());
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

    if (!g_inline_help) {
        footer(help_h);
        ui.tv.help_cut = g_help_needs > help_h + 1.0f;
    }

    // the keys
    ImGui::PushFont(nullptr, small_px());
    ImGui::SetCursorPosY(ImGui::GetCursorPosY() + S(2));
    hint_draw(hints, inner_w);
    ImGui::PopFont();
    ImGui::End();

    ui.popup_was_open = ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopup) || ImGui::IsAnyItemActive();
}

}  // namespace gt5m
