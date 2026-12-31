// gt5_menu.cpp - the in-game settings menu, the part every renderer shares: window messages, the
// controller, fonts, sizes, the window's mode, saving. What is drawn is in gt5_menu_ui.cpp; the drawing
// itself in one file per renderer (gt5_menu_dx12.cpp, gt5_menu_vk.cpp); the API is in gt5_menu.h and
// gt5_menu_vk.h. UTF-8.
//
// Sizes. The player sees the picture the menu is drawn into (the D3D12 frame, the Vulkan swap chain's
// image) stretched to the window, whatever the two sizes are. So the menu is laid out in the window's own
// pixels (Dear ImGui's display is the client area, from WM_SIZE, and its sizes follow the monitor's
// scaling, from WM_DPICHANGED) and drawn into that picture with its pixels per window pixel as Dear
// ImGui's framebuffer scale. Once the picture is stretched back, the text is the size it was laid out
// at, on any window, frame or monitor; and Dear ImGui 1.92 rasterises the glyphs at that framebuffer
// density, so they are as sharp as the picture can hold them.
//
// Dear ImGui's Win32 platform backend isn't used: it reads XInput itself, while here the controller
// comes from the port's own pad code (which also reads DualSense and DualShock 4). The few messages it
// needs are handled below. Both renderers' windows have an HWND on Windows (the Vulkan one is SDL's,
// its window procedure subclassed by the runtime, rsx_vulkan_win32.c), so this code serves both. On Linux
// gt5_menu_sdl.cpp feeds the same handlers from SDL's events, and gt5_menu_win.h has the few window calls.
#include "gt5_menu_internal.h"
#include "gt5_menu_rows.h"
#include "../gt5_auto.h"          // the card's class
#include "../gt5_hud_layout.h"
#include "../gt5_passcard.h"
#include "../gt5_chat.h"
#include "../gt5_telemetry.h"
#include "gt5_look_dx12.h"
#include "gt5_cover.h"
#include "gt5_photo.h"   // [photo] [campath]
#include "gt5_look_files.h"   // [looks2]
#include "gt5_menustyle.h"

#if defined(_WIN32) && !defined(GT5_MENU_SDL)
#include <shellapi.h>
#endif
#include <math.h>
#include <atomic>
#include <thread>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef WM_DPICHANGED
#define WM_DPICHANGED 0x02E0
#endif

volatile long g_gt5_menu_captured;   // gt5_menu.h; `long` there so that plain C on any platform can read it
extern "C" int cellPad_race_pause_state(void);   // cellPad.c: 1 = the race is paused
volatile long g_gt5_menu_pause_on;   // gt5_menu.h: the game stands in that pause (libs/input/cellPad.c)
volatile long g_gt5_menu_pause_want; // gt5_menu.h: the menu or the quit question is open ([win] GT5_MENU_PAUSE)
volatile long g_gt5_menu_times;      // gt5_menu.h: [ftimes] the renderers say when they show a picture
extern "C" int gt5_ghostrace_wanted(void);            // gt5_ghostrace.cpp [ghosts]
extern "C" int gt5_ghostrace_beyond_latin(void);
extern "C" int gt5_race_shown(void);      // gt5_autopilot.cpp
extern "C" int gt5_hud_on_screen(void);   // gt5_hud.cpp: the race display is there
extern "C" int gt5_party_blind(void);     // gt5_party.cpp: 1 no radar now
extern "C" long long gt5_race_view_age_ms(void);   // gt5_freecam.cpp: since a race's camera drew, below 0 = never
extern "C" int rsx_replay_on(void);       // rsx_frame_rate.c: 1 a replay, 0 not, -1 can't tell
volatile long g_gt5_hud_hidden;      // gt5_menu.h: [hudoff] the HUD switched off (its key); never saved
volatile long g_gt5_hud_menu;        // ... the game shows a menu of its own over a race
volatile long g_gt5_mirror_view;     // gt5_menu.h: [mirror] the race the other way round (gt5_chat.cpp)

// [freecam] The free camera (GT5/src/gt5_freecam.cpp): its key, the keys, mouse and controller that fly it
// come from here. While it is on, the game has no input, as while the menu is open.
extern "C" int (*g_gt5_rec_fps)(void);       // gt5_autorate.cpp
extern "C" int  gt5_freecam_on(void);
extern "C" int  gt5_freecam_state(void);     // 0 off, 1 starting, 2 on
extern "C" int  gt5_freecam_set(int on);
extern "C" void gt5_freecam_keys(unsigned keys);
extern "C" void gt5_freecam_mouse(int dx, int dy);
extern "C" void gt5_freecam_wheel(int notches);
extern "C" void gt5_freecam_reset(void);
extern "C" int gt5_freecam_follow(int on);
extern "C" void gt5_freecam_pad(int connected, unsigned buttons, int lx, int ly, int rx, int ry, int l2, int r2);

// [autopilot] The game's AI drives the player's car (GT5/src/gt5_autopilot.cpp): its key.
extern "C" int  gt5_autopilot_found(void);
extern "C" int  gt5_autopilot_on(void);
extern "C" int  gt5_autopilot_set(int on);    // 1 on, 0 off, -1 not possible (LAN play)

// [musicnext] Your own music (GT5/src/gt5_music.cpp): its key for the next song.
extern "C" int  gt5_music_next_song(void);         // 0: none of it plays
extern "C" int  gt5_music_prev_song(void);
extern "C" int  music_host_nonstop(void);           // [flow] libs/codec/music_host.c
namespace gt5m { bool ui_song(bool can, bool race, bool display); bool ui_song_beyond_latin(); void ui_build_song(bool driving); void ui_song_volume(); }   // [song] gt5_menu_ui.cpp

// What the rows ask about this PC (gt5_menu_rows.h RowFacts)
extern "C" int  gt5_auto_in_use(const char* key, char* out, size_t n);                             // gt5_auto.cpp
extern "C" int  gt5_units_own(int* speed, int* power);                                             // gt5_units.cpp
extern "C" int  cellPad_name(char* buf, int cap);                                                  // libs/input/cellPad.h
extern "C" int  rsx_card_known(char* name, size_t n, unsigned* own_mb, int* shared);               // libs/video/rsx_frame_rate.h
extern "C" int  rsx_auto_res_most(void);                                                           // libs/video/rsx_frame_rate.h
extern "C" int  rsx_auto_res_top(void);
extern "C" int  rsx_fg_most(void);                                                                 // libs/video/rsx_framegen.h
extern "C" void ps3_host_language(char* out, size_t n);                                            // libs/system/cellSysutil.c

namespace gt5m {

// The pointer over the picture: the arrow, or none.
static void cursor_set(bool arrow)
{
#ifdef GT5_MENU_IS_SDL
    gt5mw::show_cursor(arrow);
#else
    SetCursor(arrow ? LoadCursorW(nullptr, (LPCWSTR)IDC_ARROW) : nullptr);
#endif
}

Ui ui;

namespace {

// ---- state -----------------------------------------------------------------------------------------

struct FontFile { HANDLE file = INVALID_HANDLE_VALUE; HANDLE map = nullptr; void* data = nullptr; size_t size = 0; int face = 0; };

struct State {
    bool inited = false;
    HWND hwnd = nullptr;
    bool vulkan = false;                  // which renderer draws
    // the renderer: the size of the picture the menu is drawn into, and its backend's NewFrame
    unsigned w = 0, h = 0;
    void (*new_frame)() = nullptr;
    // fonts
    ImFont* font = nullptr;
    ImFont* strong = nullptr;             // the same family, heavier; null = there is none
    FontFile font_main, font_strong, font_sym, font_cjk, font_kr;
    bool fallback_fonts = false;
    // input
    SRWLOCK feed_lock = SRWLOCK_INIT;
    gt5_menu_pad pad = {};
    ULONGLONG pad_at = 0;
    gt5_menu_wheel wheel = {};
    unsigned short pad_prev = 0;
    unsigned pad_hold = 0;                // [wheelbind] buttons and directions left out until they are let go
    double pad_hold_until = 0;            // [wheelbind] now_s(): everything pressed before then is left out too
    volatile LONG toggle_req = 0, chord_hold = 0, release_wait = 0;
    ULONGLONG chord_t0 = 0, release_until = 0;
    int answer_vk = 0;                        // [quickback] the key pressed last in the menu, and a controller's buttons
    unsigned short answer_pad = 0, pad_was = 0;
    bool answer_mouse = false;                // ... or it was the mouse
    bool answer_all = false;                  // the free camera ended: every key and button that flew it
    bool chord_fired = false;
    int buttons_down = 0;
    int swallow_up_vk = 0;
    // settings read through the registry
    unsigned gen = ~0u;
    int menu_vk = VK_F1;
    unsigned short chord_mask = 0;
    bool guide_mode = false, guide_prev = false;   // [guide] GT5_MENU_PAD=guide: the Xbox / PS button
    int  osd = 0;                         // GT5_OSD, the FPS counter: 1 the number, 2 with the details [ftimes]
    unsigned cursor_idle_ms = 3000;   // [curhide] #185 GT5_CURSOR_HIDE: still this long over the picture, no pointer; 0 = never
    POINT cur_pt = {}; ULONGLONG cur_move_ms = 0; bool cur_have = false;      // [curhide] the window thread's (WM_SETCURSOR)
    POINT curf_pt = {}; ULONGLONG curf_move_ms = 0; bool curf_have = false, curf_sent = false;   // [curhide] the frame's
    ULONGLONG curf_next = 0; volatile LONG cur_moved = 0;                     //           its next look; the window thread saw a move
    // [keep] All that the counter and the notices hang on, when nothing else was laid out last (still false: something was).
    struct Still { bool still = false; int osd = 0; unsigned long long notes = 0; unsigned gen = 0, w = 0, h = 0; int cw = 0, ch = 0; float px = 0.0f;
                   bool operator==(const Still&) const = default; } laid;
    bool hud_inputs = false, hud_delta = false;   // [carhud] GT5_HUD_INPUTS, GT5_HUD_DELTA: the pedals, the lap time difference
    bool hud_sectors = false, hud_fuel = false;   // [hudlay] GT5_HUD_SECTORS, GT5_HUD_FUEL: sector times, fuel per lap
    bool hud_off = false;                         // HUD: Off
    bool radar_keep = false;                      // [radar] GT5_HUD_RADAR_KEEP: with the HUD hidden too
    bool hud_radar = false;                       // [radar] GT5_HUD_RADAR: 1 = while driving, near = with a car in range
    RadarLook radar;                              // [radar] its range, place, size and style (gt5_menu_internal.h)
    bool look_can = false, look_on = false;       // [look] the renderer can draw a colour look; one is chosen
    bool menus = true;                            // [menustyle] the game shows its menus: no race view is drawn
    gt5look::Params look = {};                    //        GT5_LOOK and the four GT5_LOOK_* numbers as the shader's
    // window mode
    volatile LONG apply_mode = 0, apply_size = 0, apply_monitor = 0;
    const char* window_by = nullptr;          // [win-why] set while F11 / Alt+Enter changes the window mode (the log line)
    ULONGLONG file_look = 0;                  // GetTickCount64 of the next look at the settings file (gt5_settings_reread)
    volatile LONG64 save_due = 0;             // GetTickCount64 at which the changes are written, 0 = none waiting
#ifndef GT5_MENU_IS_SDL
    WINDOWPLACEMENT windowed_place = {};
    bool have_windowed_place = false;
#endif
    // the renderer's numbers
    SRWLOCK stats_lock = SRWLOCK_INIT;
    gt5_menu_stats stats = {};
    bool have_stats = false;
    // notices (gt5_menu_notice)
    SRWLOCK notice_lock = SRWLOCK_INIT;
    struct Notice { char en[192]; char zh[192]; unsigned ms; ULONGLONG until; bool on; } notice[GT5_NOTICE_COUNT] = {};
    volatile LONG notices_on = 0;          // any notice is waiting or showing
    // [shortcuts] Select held and a button: gt5_shortcuts.h. The hand is the controller's thread's alone.
    ShortcutMap sc_map;
    ShortcutHand sc_hand[8];                     // a controller each
    unsigned short sc_hide[8] = {}, sc_press[8] = {};
    unsigned sc_lists = 0;                       // which of them hold Select long enough for the list
    volatile LONG sc_act = 0, sc_list = 0;
    bool notices_allowed = true;           // GT5_NOTICES
    // time
    LARGE_INTEGER qpf = {}, last = {};
    float applied_scale = 0.0f;
    // what the player sees: the window's client area in its own pixels, and the monitor's scaling
    struct Ready { int w = 0, h = 0, zh = 0; float size = 0.0f; const void* lang = nullptr;     // the window and the language the menu was made ready for
                   bool operator==(const Ready&) const = default; } ready, ready_next;
    double ready_at = 0;
    bool was_open = false;
    int client_w = 0, client_h = 0;
    UINT dpi = 96;
    bool have_frame = false;              // a frame has been laid out (for the tests)
    // [win]
    ULONGLONG last_frame_tick = 0;        // GetTickCount64 at the last frame a renderer could draw the menu into (core_build_frame): is the picture still coming?
    int hint_state = 0;                   // the first-start hint: 0 not decided yet, 1 to show, -1 not
    double hint_first = 0;                // now_s() at the first frame it could be shown in
    // [freecam]
    int freecam_vk = VK_F6;               // GT5_FREECAM_KEY, 0 = none
    char freecam_key[32] = "F6";          // its name, for the notice
    // [hudoff]
    int hud_vk = VK_F7;                   // GT5_HUD_KEY, 0 = none
    char hud_key[32] = "F7";              // its name, for the notice
    int ap_vk = 0;                        // [autopilot] GT5_AUTOPILOT_KEY, no key unless set
    int radar_vk = 0, spotter_vk = 0;     // [radarkey] GT5_RADAR_KEY, GT5_SPOTTER_KEY, no key unless set
    char ap_key[32] = "";                 //             its name, for the notice
    int shot_vk = VK_F8;                  // [shot] GT5_SHOT_KEY, 0 = none
    volatile LONG shot_want = 0;          //        asked for: the renderer takes it with its next picture
    ULONGLONG shot_tick = 0;              //        when it was asked for
    ULONGLONG shot_test_at = 0;           //        GT5_SHOT_TEST_MS (a test switch): one picture by itself, that long after the first frame
    // [rec] the video recorder (gt5_rec_dx12.cpp): its key, off until asked for; a recording under way;
    // the ask to switch it (start or stop)
    int rec_vk = 0;                       // GT5_REC_KEY, 0 = none
    char rec_key[32] = "";                //        its name, for the notice
    volatile LONG rec_want = 0;           //        switched: the renderer takes it with its next picture
    ULONGLONG rec_tick = 0;               //        when it was switched
    volatile LONG rec_on = 0;             //        a recording is under way (the renderer says so)
    ULONGLONG rec_start_tick = 0;         //        when it started (the time limit follows it)
    bool rec_auto = false;                //        this stop is the time limit's, not the player's
    int rec_max_min = 0;                  // GT5_REC_MAX_MIN, 0 = no limit
    int music_vk = 0;                     // [musicnext] GT5_MUSIC_NEXT_KEY (F5 unless set), 0 = none
    int musicprev_vk = 0;                 // [musicprev] GT5_MUSIC_PREV_KEY, 0 = none of its own (Shift + the next song's)
    char music_key[32] = "";              //             its name, for the log
    bool music_key_said = false;          //             the key's line went to the log once
    unsigned fc_keys = 0;                 // the flying keys held (gt5_freecam_keys)
    bool fc_mouse_fresh = true;           // the next mouse movement only centres the cursor
    int fc_last_x = 0, fc_last_y = 0;     // the last position, when the window isn't in front (no centring)
    bool fc_clipped = false;
    ULONGLONG fc_clip_at = 0;
    int fc_shown = 0;                     // 0 nothing said, 1 switched on but not started yet, 2 on
};
State s;

// [ftimes] When the last pictures went to the screen (gt5_menu_shown, called by whichever thread presents), kept only
// while the FPS counter is on.
enum { TIMES = 1024 };                    // a power of two: half a second at 2,000 pictures a second
struct {
    double last;                          // seconds, 0 = none yet
    float ms[TIMES];
    volatile LONG n;                      // written so far; the next goes to n % TIMES
} s_times;
void times_on(bool on)
{
    if (on && !g_gt5_menu_times) { s_times.last = 0.0; InterlockedExchange(&s_times.n, 0); }
    InterlockedExchange(&g_gt5_menu_times, on ? 1 : 0);
}

// [freecam] The game gets its input back once the free camera is off and what flew it is let go (as when
// the menu closes): a key or button held then must not reach the game.
volatile LONG s_fc_was_on;

void update_captured()
{
    const LONG fc = gt5_freecam_on() ? 1 : 0;
    if (InterlockedExchange(&s_fc_was_on, fc) && !fc) {
        s.answer_all = true;
        s.release_until = GetTickCount64() + 150;
        InterlockedExchange(&s.release_wait, 1);
    }
    InterlockedExchange(&g_gt5_menu_captured, (ui.open || ui.quit || s.chord_hold || s.release_wait || fc) ? 1 : 0);
    // [win] the game holds still while the menu or the quit question is open (cellPad.c, GT5_MENU_PAUSE)
    // (a message of the PS3's system stops nothing: the game itself waits for its answer, or takes it back)
    InterlockedExchange(&g_gt5_menu_pause_want, (ui.open || (ui.quit && !ui.ask)) ? 1 : 0);
}

// ---- settings the menu itself goes by ------------------------------------------------------------------

// [hudoff] Is this key one the player drives with (PS3_KEYS, as the Keyboard page writes it)? Whole names
// only: "F7" is not in "F70".
bool key_in_game_map(const char* name)
{
    static char keys[4096];
    gt5_setting_str("PS3_KEYS", keys, sizeof keys);
    const size_t n = strlen(name);
    if (!n) return false;
    for (const char* p = keys; *p; p++) {
        if (_strnicmp(p, name, n) != 0) continue;
        const bool left = p == keys || !isalnum((unsigned char)p[-1]);
        const bool right = !isalnum((unsigned char)p[n]);
        if (left && right) return true;
    }
    return false;
}

void look_say()   // [look] one line in the log when the colour look goes on or off
{
    if (s.look_on) fprintf(stderr, "[look] colour look on: colour %.2f, contrast %.2f, brightness %+.2f, red %.2f, green %.2f, blue %.2f, curve %.2f, old-console lines %d\n",
                           s.look.sat, s.look.contrast, s.look.bright, s.look.gain[0], s.look.gain[1], s.look.gain[2], s.look.gamma,
                           (int)s.look.rows);
    else fprintf(stderr, "[look] colour look off\n");
}
// [look] A look chosen where it can't be drawn (Direct3D 12 drawing the menu itself, a Vulkan window it can't write to, or none of
// its shaders works here): one line, once, so a look set in the launcher isn't silently missing.
void look_not_here()
{
    static bool said;
    if (said || !s.inited || s.look_can || !s.look_on) return;
    said = true;
    fprintf(stderr, "[look] the colour look (with its grain, darker corners, sharpening and colour table) can't be drawn in this run\n");
}

void read_look()   // [look] the colour look the settings ask for, in the menus with their style ([menustyle])
{
    const bool was = s.look_on;
    s.look_on = gt5look::read_settings(&s.look, s.menus);
    if (s.look_on != was && s.look_can) look_say();
    look_not_here();
}

// [menustyle] From the menus into a race or back: the menus' style goes or comes.
void menus_or_race()
{
    const bool menus = gt5look::style_menus(gt5_race_view_age_ms());
    if (menus == s.menus) return;
    s.menus = menus;
    char b[16];
    gt5_setting_str("GT5_MENU_STYLE", b, sizeof b);
    if (b[0]) read_look();
}

void refresh_settings()
{
    if (s.gen == gt5_settings_gen()) return;
    s.gen = gt5_settings_gen();
    char b[64];
    gt5_setting_str("GT5_MENU_KEY", b, sizeof b);
    const int vk = b[0] ? gt5_kb_vk(b) : 0;
    s.menu_vk = vk ? vk : VK_F1;
    // [freecam] GT5_FREECAM_KEY: F6 unless set; "none" = no key (the menu's row still switches it). Never the
    // menu's own key, nor F11 (full screen).
    gt5_setting_str("GT5_FREECAM_KEY", b, sizeof b);
    if (!_stricmp(b, "none")) { s.freecam_vk = 0; s.freecam_key[0] = 0; }
    else {
        const int fk = b[0] ? gt5_kb_vk(b) : 0;
        s.freecam_vk = fk ? fk : VK_F6;
        snprintf(s.freecam_key, sizeof s.freecam_key, "%s", fk ? b : "F6");
        if (s.freecam_vk == s.menu_vk || s.freecam_vk == VK_F11 || s.freecam_vk == VK_ESCAPE) { s.freecam_vk = 0; s.freecam_key[0] = 0; }
    }
    // [hudoff] GT5_HUD_KEY: F7 unless set; "none" = no key. Never the
    // menu's own key, the free camera's, F11 or Esc, and never a key the player drives with (PS3_KEYS).
    gt5_setting_str("GT5_HUD_KEY", b, sizeof b);
    if (!_stricmp(b, "none")) { s.hud_vk = 0; s.hud_key[0] = 0; }
    else {
        const int hk = b[0] ? gt5_kb_vk(b) : 0;
        s.hud_vk = hk ? hk : VK_F7;
        snprintf(s.hud_key, sizeof s.hud_key, "%s", hk ? b : "F7");
        if (s.hud_vk == s.menu_vk || s.hud_vk == s.freecam_vk || s.hud_vk == VK_F11 || s.hud_vk == VK_ESCAPE ||
            key_in_game_map(s.hud_key)) {
            // Said once per key: a player whose F7 "did nothing" had no line to go by (11 Dec 2026).
            static char s_said[sizeof s.hud_key];
            if (strcmp(s_said, s.hud_key)) {
                snprintf(s_said, sizeof s_said, "%s", s.hud_key);
                fprintf(stderr, "[menu] the Hide the HUD key (%s) is taken (%s): it has no key now; GT5_HUD_KEY picks"
                                " another\n", s.hud_key,
                        key_in_game_map(s.hud_key) ? "one of the keyboard keys you drive with, PS3_KEYS"
                                                   : "the menu's key, the free camera's, F11 or Esc");
            }
            s.hud_vk = 0; s.hud_key[0] = 0;
        }
    }
    // [shot] GT5_SHOT_KEY: F8 unless set; "none" = no key. Never one of the keys above, and never a key the
    // player drives with (PS3_KEYS).
    gt5_setting_str("GT5_SHOT_KEY", b, sizeof b);
    if (!_stricmp(b, "none")) s.shot_vk = 0;
    else {
        const int sk = b[0] ? gt5_kb_vk(b) : 0;
        s.shot_vk = sk ? sk : VK_F8;
        if (s.shot_vk == s.menu_vk || s.shot_vk == s.freecam_vk || s.shot_vk == s.hud_vk || s.shot_vk == VK_F11 ||
            s.shot_vk == VK_ESCAPE || key_in_game_map(sk ? b : "F8")) s.shot_vk = 0;
    }
    // [rec] GT5_REC_KEY: no key unless set (the recorder is off by default); "none" = no key. Never one of
    // the keys above, F11, Esc, or a key the player drives with (PS3_KEYS). GT5_REC_FPS (5..60, 60) and
    // GT5_REC_MAX_MIN (minutes, 0 = no limit) are read where they are used.
    gt5_setting_str("GT5_REC_KEY", b, sizeof b);
    {
        int rk = b[0] && _stricmp(b, "none") ? gt5_kb_vk(b) : 0;
        if (rk && (rk == s.menu_vk || rk == s.freecam_vk || rk == s.hud_vk || rk == s.shot_vk ||
                   rk == VK_F11 || rk == VK_ESCAPE || key_in_game_map(b))) rk = 0;
        s.rec_vk = rk;
        if (rk) snprintf(s.rec_key, sizeof s.rec_key, "%s", b);
        else s.rec_key[0] = 0;
    }
    // [autopilot] GT5_AUTOPILOT_KEY: no key unless set (the Game page's row switches it). Never one of the keys
    // above, F11, Esc, or a key the player drives with (PS3_KEYS).
    gt5_setting_str("GT5_AUTOPILOT_KEY", b, sizeof b);
    {
        int ak = b[0] && _stricmp(b, "none") && gt5_autopilot_found() ? gt5_kb_vk(b) : 0;
        if (ak && (ak == s.menu_vk || ak == s.freecam_vk || ak == s.hud_vk || ak == s.shot_vk || ak == s.rec_vk ||
                   ak == VK_F11 || ak == VK_ESCAPE || key_in_game_map(b))) {
            static char s_said[sizeof s.ap_key];
            if (strcmp(s_said, b)) {
                snprintf(s_said, sizeof s_said, "%s", b);
                fprintf(stderr, "[autopilot] no key: %s is taken (another of the port's keys, or one you drive with in "
                                "PS3_KEYS); GT5_AUTOPILOT_KEY can name another\n", b);
            }
            ak = 0;
        }
        s.ap_vk = ak;
        snprintf(s.ap_key, sizeof s.ap_key, "%s", ak ? b : "");
    }
    // [musicnext] GT5_MUSIC_NEXT_KEY: F5 unless set; "none" or "0" = no key. Never one of the keys above, F11, Esc, or a key the player drives with (PS3_KEYS). The log
    // says which key it is at the start and whenever that changes.
    gt5_setting_str("GT5_MUSIC_NEXT_KEY", b, sizeof b);
    {
        const bool none = !_stricmp(b, "none") || !strcmp(b, "0");
        const int k = b[0] && !none ? gt5_kb_vk(b) : 0;
        char name[64];
        snprintf(name, sizeof name, "%s", k ? b : "F5");
        int mk = none ? 0 : k ? k : VK_F5;
        const bool taken = mk && (mk == s.menu_vk || mk == s.freecam_vk || mk == s.hud_vk || mk == s.shot_vk ||
                                  mk == s.rec_vk || mk == s.ap_vk || mk == VK_F11 || mk == VK_ESCAPE || key_in_game_map(name));
        if (taken) mk = 0;
        if ((mk != s.music_vk || !s.music_key_said)) {
            if (mk) fprintf(stderr, "[music] next song key: %s (GT5_MUSIC_NEXT_KEY); with Shift, back to the one before "
                                    "(your own music only)\n", name);
            else if (taken) fprintf(stderr, "[music] no next song key: %s is taken (another of the port's keys, or one "
                                            "you drive with in PS3_KEYS); GT5_MUSIC_NEXT_KEY can name another\n", name);
            else fprintf(stderr, "[music] no next song key (GT5_MUSIC_NEXT_KEY=%s)\n", b);
        }
        s.music_key_said = true;
        s.music_vk = mk;
        // [musicprev] GT5_MUSIC_PREV_KEY: a key of its own for the song before, by the same rules. Unset: Shift with
        // the next song's key.
        gt5_setting_str("GT5_MUSIC_PREV_KEY", b, sizeof b);
        int pk = b[0] && _stricmp(b, "none") && strcmp(b, "0") ? gt5_kb_vk(b) : 0;
        if (pk && (pk == s.menu_vk || pk == s.freecam_vk || pk == s.hud_vk || pk == s.shot_vk || pk == s.rec_vk ||
                   pk == s.ap_vk || pk == s.music_vk || pk == VK_F11 || pk == VK_ESCAPE || key_in_game_map(b))) {
            fprintf(stderr, "[music] no key of its own for the previous song: %s is taken; GT5_MUSIC_PREV_KEY can name another\n", b);
            pk = 0;
        }
        s.musicprev_vk = pk;
        // [radarkey] GT5_RADAR_KEY and GT5_SPOTTER_KEY: no key unless set, by the same rules (LeshaSche, 27 Dec 2026)
        const auto own = [&](const char* key, int other) {
            gt5_setting_str(key, b, sizeof b);
            const int v = b[0] && _stricmp(b, "none") && strcmp(b, "0") && gt5_radar_found() ? gt5_kb_vk(b) : 0;
            if (!v) return 0;
            for (const int t : { s.menu_vk, s.freecam_vk, s.hud_vk, s.shot_vk, s.rec_vk, s.ap_vk, s.music_vk, s.musicprev_vk, other, (int)VK_F11, (int)VK_ESCAPE })
                if (v == t) return 0;
            return key_in_game_map(b) ? 0 : v;
        };
        s.radar_vk = own("GT5_RADAR_KEY", 0);
        s.spotter_vk = own("GT5_SPOTTER_KEY", s.radar_vk);
        snprintf(s.music_key, sizeof s.music_key, "%s", mk ? name : "");
    }
    s.rec_max_min = gt5_setting_int("GT5_REC_MAX_MIN", 0);
    if (s.rec_max_min < 0) s.rec_max_min = 0;
    if (s.rec_max_min > 720) s.rec_max_min = 720;
    gt5_setting_str("GT5_MENU_PAD", b, sizeof b);
    s.guide_mode = !_stricmp(b, "guide");
    s.chord_mask = !_stricmp(b, "off") || s.guide_mode ? 0 : !_stricmp(b, "l3r3") ? (unsigned short)((1 << 1) | (1 << 2))
                                                                                : (unsigned short)((1 << 0) | (1 << 3));
    {   // [shortcuts]
        char list[256];
        gt5_setting_str("GT5_PAD_SHORTCUTS", list, sizeof list);
        const ShortcutMap m = shortcut_map(list);
        AcquireSRWLockExclusive(&s.feed_lock);
        s.sc_map = m;
        ReleaseSRWLockExclusive(&s.feed_lock);
    }
    gt5_setting_str("GT5_OSD", b, sizeof b);
    s.osd = !strcmp(b, "2") ? 2 : gt5_setting_bool("GT5_OSD", 0) != 0;
    times_on(s.osd != 0);
    {   // [curhide] #185
        const int sec = gt5_setting_int("GT5_CURSOR_HIDE", 3);
        s.cursor_idle_ms = sec <= 0 ? 0u : sec > 600 ? 600000u : (unsigned)sec * 1000u;
    }
    s.hud_inputs = gt5_setting_bool("GT5_HUD_INPUTS", 0) != 0;
    s.hud_delta = gt5_setting_bool("GT5_HUD_DELTA", 0) != 0;
    s.hud_sectors = gt5_setting_bool("GT5_HUD_SECTORS", 0) != 0;   // [hudlay]
    s.hud_fuel = gt5_setting_bool("GT5_HUD_FUEL", 0) != 0;
    {   // [radar] the radar: on, how far it looks, where, how big, which look
        gt5_setting_str("GT5_HUD_RADAR", b, sizeof b);
        s.hud_off = gt5_setting_is("GT5_HUD_THEME", "photo") != 0;
        s.hud_radar = gt5_setting_bool("GT5_HUD_RADAR", 0) != 0;
        s.radar_keep = gt5_setting_bool("GT5_HUD_RADAR_KEEP", 0) != 0;
        s.radar.near_only = !_stricmp(b, "near");
        const double r = gt5_setting_float("GT5_HUD_RADAR_RANGE", 20.0);
        s.radar.range_m = r == r ? (float)(r < 10.0 ? 10.0 : r > 200.0 ? 200.0 : r) : 20.0f;
        gt5_setting_str("GT5_HUD_RADAR_POS", b, sizeof b);
        s.radar.pos = !_stricmp(b, "right") ? 1 : !_stricmp(b, "bottom") ? 2 : !_stricmp(b, "top") ? 3 : !_stricmp(b, "custom") ? 4 : 0;
        // The player's own place: X and Y in percent of the picture (its middle). Both set, they win over the position;
        // with the position "custom", one not set is the middle (50).
        const double x = gt5_setting_float("GT5_HUD_RADAR_X", -1.0), y = gt5_setting_float("GT5_HUD_RADAR_Y", -1.0);
        if (x >= 0.0 && y >= 0.0) s.radar.pos = 4;
        s.radar.x = x >= 0.0 ? (float)(x > 100.0 ? 100.0 : x) : 50.0f;
        s.radar.y = y >= 0.0 ? (float)(y > 100.0 ? 100.0 : y) : 50.0f;
        const double z = gt5_setting_float("GT5_HUD_RADAR_SIZE", 100.0);
        s.radar.size = z == z ? (float)(z < 50.0 ? 50.0 : z > 400.0 ? 400.0 : z) / 100.0f : 1.0f;
        gt5_setting_str("GT5_HUD_RADAR_STYLE", b, sizeof b);
        s.radar.style = !_stricmp(b, "cross") ? 1 : !_stricmp(b, "minimal") ? 2 : 0;
    }   // [/radar]
    {   // [look] the colour look: a named one, the four numbers on top of it, the old-console picture (same pass), and
        // [looks2] grain, darker corners, sharpen, a .cube colour table, or a saved look's lines in their place
        // (gt5_look_files.cpp; GT5\looks)
        read_look();
    }
    s.notices_allowed = gt5_setting_bool("GT5_NOTICES", 1) != 0;
    const int sc = gt5_setting_int("GT5_MENU_SCALE", 100);
    ui.size = (sc >= 50 && sc <= 300) ? (float)sc / 100.0f : 1.0f;
    s.applied_scale = 0.0f;
    // The menu speaks the game's language. Older versions had one of its own for the menu, and one for the launcher.
    gt5_setting_str("GT5_MENU_LANG", b, sizeof b);
    if (!b[0]) gt5_setting_str("GT5_LAUNCHER_LANG", b, sizeof b);
    if (!b[0]) gt5_setting_str("PS3_LANG", b, sizeof b);
    ui_set_lang(b);
}

// ---- fonts -------------------------------------------------------------------------------------------
// Dear ImGui's own font is a 13-pixel bitmap: unreadable from a sofa and no Chinese. The menu uses
// Segoe UI (names) and its semibold (values) from Windows' Fonts folder, and further fonts for what it lacks (symbols, Chinese and
// Japanese, Korean) only once such text is about to be drawn. The files are mapped, not read: Windows
// pages in the parts the rasteriser touches, so a 20 MB font collection costs what its used glyphs cost.
// Glyphs are rasterised as they are first drawn (Dear ImGui 1.92's dynamic atlas), at whatever size
// the menu has and at the frame's pixels per window pixel (the framebuffer scale set in build_frame),
// so no glyph ranges are set and a change of size, window or frame needs no rebuild here.

#ifndef GT5_MENU_IS_SDL
bool map_font(const wchar_t* name, FontFile* f)
{
    wchar_t path[MAX_PATH];
    const UINT n = GetWindowsDirectoryW(path, MAX_PATH);
    if (!n || n > MAX_PATH - 40) return false;
    wcscat_s(path, MAX_PATH, L"\\Fonts\\");
    wcscat_s(path, MAX_PATH, name);
    f->file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f->file == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER size;
    if (!GetFileSizeEx(f->file, &size) || size.QuadPart <= 0 || size.QuadPart > 0x7FFFFFFF) { CloseHandle(f->file); f->file = INVALID_HANDLE_VALUE; return false; }
    f->map = CreateFileMappingW(f->file, nullptr, PAGE_READONLY, 0, 0, nullptr);
    f->data = f->map ? MapViewOfFile(f->map, FILE_MAP_READ, 0, 0, 0) : nullptr;
    if (!f->data) {
        if (f->map) CloseHandle(f->map);
        CloseHandle(f->file);
        f->map = nullptr; f->file = INVALID_HANDLE_VALUE;
        return false;
    }
    f->size = (size_t)size.QuadPart;
    return true;
}
void unmap_font(FontFile* f)
{
    if (f->data) UnmapViewOfFile(f->data);
    if (f->map) CloseHandle(f->map);
    if (f->file != INVALID_HANDLE_VALUE) CloseHandle(f->file);
    *f = FontFile();
}
bool map_first(FontFile* f, const wchar_t* const* names, int n, int* which)
{
    for (int i = 0; i < n; i++) if (map_font(names[i], f)) { if (which) *which = i; return true; }
    return false;
}
#else   // Linux: the system's own fonts, as fontconfig picks them (gt5_menu_sdl.cpp)
void unmap_font(FontFile* f) { if (f->data) gt5mw::font_close(f->data, f->size); *f = FontFile(); }
#endif
ImFont* add_font(const FontFile& f, const char* name, ImFont* merge_into)
{
    ImFontConfig cfg;
    cfg.FontDataOwnedByAtlas = false;      // the mapping is ours, and stays for as long as the font
    cfg.MergeMode = merge_into != nullptr;
    cfg.DstFont = merge_into;
    cfg.FontNo = f.face;
    snprintf(cfg.Name, sizeof cfg.Name, "%s", name);
    return ImGui::GetIO().Fonts->AddFontFromMemoryTTF(f.data, (int)f.size, 22.0f, &cfg);
}
void fonts_init()
{
#ifdef GT5_MENU_IS_SDL
    if (gt5mw::font_open(0, &s.font_main.data, &s.font_main.size, &s.font_main.face)) s.font = add_font(s.font_main, "main", nullptr);
    if (s.font && gt5mw::font_open(4, &s.font_strong.data, &s.font_strong.size, &s.font_strong.face)) s.strong = add_font(s.font_strong, "strong", nullptr);
#else
    static const wchar_t* const mains[] = { L"segoeui.ttf", L"tahoma.ttf", L"arial.ttf" };
    static const wchar_t* const strongs[] = { L"seguisb.ttf", L"tahomabd.ttf", L"arialbd.ttf" };
    if (map_first(&s.font_main, mains, 3, nullptr)) s.font = add_font(s.font_main, "main", nullptr);
    if (s.font && map_first(&s.font_strong, strongs, 3, nullptr)) s.strong = add_font(s.font_strong, "strong", nullptr);
#endif
    if (!s.font) s.font = ImGui::GetIO().Fonts->AddFontDefaultVector();   // no font at all: Dear ImGui's own
    ImGui::GetIO().FontDefault = s.font;
}
void add_to_both(const FontFile& f, const char* name)
{
    add_font(f, name, s.font);
    if (s.strong) add_font(f, name, s.strong);
}
void fonts_fallback()
{
    if (s.fallback_fonts || !s.font) return;
    s.fallback_fonts = true;
#ifdef GT5_MENU_IS_SDL
    FontFile* const more[3] = { &s.font_sym, &s.font_cjk, &s.font_kr };
    static const char* const names[3] = { "symbols", "cjk", "korean" };
    for (int i = 0; i < 3; i++)
        if (gt5mw::font_open(i + 1, &more[i]->data, &more[i]->size, &more[i]->face)) add_to_both(*more[i], names[i]);
#else
    static const wchar_t* const syms[] = { L"seguisym.ttf" };
    static const wchar_t* const cjks[] = { L"msyh.ttc", L"msyh.ttf", L"simsun.ttc", L"meiryo.ttc" };
    static const wchar_t* const krs[] = { L"malgun.ttf", L"gulim.ttc" };
    if (map_first(&s.font_sym, syms, 1, nullptr)) add_to_both(s.font_sym, "symbols");
    if (map_first(&s.font_cjk, cjks, 4, nullptr)) add_to_both(s.font_cjk, "cjk");
    if (map_first(&s.font_kr, krs, 2, nullptr)) add_to_both(s.font_kr, "korean");
#endif
}

// ---- the window ---------------------------------------------------------------------------------------

ImGuiKey vk_to_key(WPARAM vk, LPARAM lp)
{
    if (vk >= '0' && vk <= '9') return (ImGuiKey)(ImGuiKey_0 + (vk - '0'));
    if (vk >= 'A' && vk <= 'Z') return (ImGuiKey)(ImGuiKey_A + (vk - 'A'));
    if (vk >= VK_F1 && vk <= VK_F12) return (ImGuiKey)(ImGuiKey_F1 + (vk - VK_F1));
    if (vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9) return (ImGuiKey)(ImGuiKey_Keypad0 + (vk - VK_NUMPAD0));
    switch (vk) {
    case VK_TAB: return ImGuiKey_Tab;
    case VK_LEFT: return ImGuiKey_LeftArrow;
    case VK_RIGHT: return ImGuiKey_RightArrow;
    case VK_UP: return ImGuiKey_UpArrow;
    case VK_DOWN: return ImGuiKey_DownArrow;
    case VK_PRIOR: return ImGuiKey_PageUp;
    case VK_NEXT: return ImGuiKey_PageDown;
    case VK_HOME: return ImGuiKey_Home;
    case VK_END: return ImGuiKey_End;
    case VK_INSERT: return ImGuiKey_Insert;
    case VK_DELETE: return ImGuiKey_Delete;
    case VK_BACK: return ImGuiKey_Backspace;
    case VK_SPACE: return ImGuiKey_Space;
    case VK_RETURN: return (HIWORD(lp) & KF_EXTENDED) ? ImGuiKey_KeypadEnter : ImGuiKey_Enter;
    case VK_ESCAPE: return ImGuiKey_Escape;
    case VK_SHIFT: case VK_LSHIFT: return ImGuiKey_LeftShift;
    case VK_RSHIFT: return ImGuiKey_RightShift;
    case VK_CONTROL: case VK_LCONTROL: return ImGuiKey_LeftCtrl;
    case VK_RCONTROL: return ImGuiKey_RightCtrl;
    case VK_MENU: case VK_LMENU: return ImGuiKey_LeftAlt;
    case VK_RMENU: return ImGuiKey_RightAlt;
    case VK_ADD: return ImGuiKey_KeypadAdd;
    case VK_SUBTRACT: return ImGuiKey_KeypadSubtract;
    default: return ImGuiKey_None;
    }
}

void mods_event(ImGuiIO& io)
{
    io.AddKeyEvent(ImGuiMod_Ctrl, (GetKeyState(VK_CONTROL) & 0x8000) != 0);
    io.AddKeyEvent(ImGuiMod_Shift, (GetKeyState(VK_SHIFT) & 0x8000) != 0);
    io.AddKeyEvent(ImGuiMod_Alt, (GetKeyState(VK_MENU) & 0x8000) != 0);
}

// The menu is laid out in the window's pixels: the mouse's position is the menu's.
void mouse_pos_event(ImGuiIO& io, LPARAM lp)
{
    const ImVec2 to((float)(short)LOWORD(lp), (float)(short)HIWORD(lp));
    if (to.x == io.MousePos.x && to.y == io.MousePos.y) { io.AddMousePosEvent(to.x, to.y); return; }   // Windows says so again when a window changes: no hand on it
    io.AddMousePosEvent(to.x, to.y);
    ui.keyboard_last = ui.pad_last = false;
}

// [win] The game reads the keyboard by polling (cellPad.c), so what answered the menu (Enter on No, a click, a controller's
// button) must be up before the game gets the input back. [quickback] That one key only: every key had to be up, so the gas,
// pressed right after the menu closed, kept the car from the player for 1.65 s (LeshaSche, 27 Dec 2026), and on a controller
// for as long as it was held. The game must also have left the pause the menu asked for (a held Cross is OK on its pause
// screen). Waited for 1.5 s at most (a key some driver reports held for good must not keep the game from its input).
bool answer_up(unsigned short pad)
{
    if (s.answer_all) {
        for (int k = 1; k < 0xFF; k++) if (k != VK_F1 && k != VK_F11 && (GetAsyncKeyState(k) & 0x8000)) return false;
        return pad == 0;
    }
    const int vk = s.answer_vk;
    if (vk && vk != VK_F1 && vk != VK_F11 && (GetAsyncKeyState(vk) & 0x8000)) return false;
    if (s.answer_mouse)
        for (int b = VK_LBUTTON; b <= VK_XBUTTON2; b++)
            if (b != VK_CANCEL && (GetAsyncKeyState(b) & 0x8000)) return false;
    return !(pad & s.answer_pad);
}
// What was pressed last in the menu, a key, the mouse or a controller's buttons: one of them, the others may be the gas.
void answer_with(int vk, bool mouse, unsigned short pad)
{
    s.answer_vk = vk;
    s.answer_mouse = mouse;
    s.answer_pad = pad;
}
bool input_back(unsigned short pad, ULONGLONG now)
{
    // closed again at once: GT5 may still be on its way into the pause, but not every moment of a race has one (the countdown)
    const bool paused = g_gt5_menu_pause_on && (now < s.release_until + 450 || cellPad_race_pause_state() == 1);
    return now >= s.release_until && ((answer_up(pad) && !paused) || now >= s.release_until + 1500);
}

// ---- [freecam] the free camera's keys and mouse ---------------------------------------------------------
// While it is on and neither the menu nor the quit question is open: W A S D (or the arrows) fly, Q / E (or
// Page Down / Up) go down and up, Shift faster, Ctrl slower, the mouse looks, the wheel (or + / -) zooms, the
// middle button (or R) puts the zoom and the horizon back. Its own key switches it on and off. Everything
// else (F1, F11, Esc, Alt+F4) is left to the window.

const int kNoticeFreecam = GT5_NOTICE_FREECAM;

// The notices the runtime's own code sends (the wheel's, a trophy's first line), listed here for the
// language files: lang/gen_lang.py collects this file's ("English", "中文") pairs, and ui_build_notices
// looks a notice's first line up among them.
[[maybe_unused]] const char* const kRuntimeNotices[][2] = {
    { "Trophy earned", "获得奖杯" },
    { "HUD hidden", "HUD 已隐藏" },
    { "Chat connected", "聊天已连接" },
    { "No connection to the chat", "无法连接聊天" },
    { "Chat votes: channel name missing", "聊天投票：缺少频道名称" },
    { "Autopilot on", "自动驾驶已开启" },
    { "Screenshot saved", "截图已保存" },
    { "Screenshot failed", "截图失败" },
    { "Screenshots don't work with this graphics driver", "此显卡驱动不支持截图" },
    { "Recording", "录像中" },
    { "Recording saved", "录像已保存" },
    { "Video saved", "视频已保存" },
    { "Recording failed", "录像失败" },
    { "The last video is still being saved", "上一段视频仍在保存" },
    { "Disk almost full: recording paused", "磁盘将满：录像已暂停" },
    { "Highlights saved", "精彩片段已保存" },
    { "No highlights: this graphics card can't record", "无精彩片段：此显卡无法录像" },
    { "Video recording doesn't work with this graphics driver", "此显卡驱动不支持录像" },
    { "Video recording only works on Windows", "录像仅限 Windows" },
    { "No song to skip", "没有可跳过的歌曲" },
    { "Previous song only works with music from a folder", "上一首仅适用于文件夹中的音乐" },
    { "Wheel not found", "未找到方向盘" },
    { "Wheel not responding", "方向盘无响应" },
    { "Force feedback is off: it pushed the wrong way", "力反馈已关闭：方向相反" },
    { "Turn the wheel a little", "请稍微转动方向盘" },
    { "Pedals not found", "未找到踏板" },
    { "Wheel buttons not found", "未找到方向盘按钮" },
    { "Shifter not found", "未找到排挡杆" },
    { "PSP found: choose Yes when Windows asks", "已找到 PSP：Windows 询问时请选择“是”" },
    { "PSP found, but its driver isn't set up", "已找到 PSP，但驱动尚未安装" },
    { "PSP found, but this user can't open it", "已找到 PSP，但当前用户无法访问" },
    { "PSP in USB mode: start the transfer in its game", "PSP 处于 USB 模式：请在其游戏中开始传输" },
    { "This save needs a game update.", "此存档需要游戏更新。" },
};

unsigned fc_key_bit(WPARAM vk)
{
    switch (vk) {
    case 'W': case VK_UP: return 1;                                   // forward
    case 'S': case VK_DOWN: return 2;                                 // back
    case 'A': case VK_LEFT: return 4;
    case 'D': case VK_RIGHT: return 8;
    case 'E': case VK_PRIOR: return 16;                               // up
    case 'Q': case VK_NEXT: return 32;                                // down
    case VK_SHIFT: case VK_LSHIFT: case VK_RSHIFT: return 64;        // faster
    case VK_CONTROL: case VK_LCONTROL: case VK_RCONTROL: return 128;  // slower
    case 'Z': return 256;                                             // [photo] tilt to the left
    case 'C': return 512;                                             //         and to the right
    default: return 0;
    }
}

bool fc_in_front() { return GetForegroundWindow() == s.hwnd; }

// The cursor kept inside the window while the mouse looks (renewed now and then: Windows drops a clip).
void fc_clip(bool on)
{
    if (on) {
        const ULONGLONG now = GetTickCount64();
        if (s.fc_clipped && now - s.fc_clip_at < 250) return;
        RECT r;
        POINT o = { 0, 0 };
        if (GetClientRect(s.hwnd, &r) && ClientToScreen(s.hwnd, &o) && r.right > 0 && r.bottom > 0) {
            OffsetRect(&r, o.x, o.y);
            ClipCursor(&r);
            s.fc_clipped = true;
            s.fc_clip_at = now;
        }
    } else if (s.fc_clipped) {
        ClipCursor(nullptr);
        s.fc_clipped = false;
        s.fc_mouse_fresh = true;
        PostMessageW(s.hwnd, WM_SETCURSOR, (WPARAM)s.hwnd, MAKELPARAM(HTCLIENT, WM_MOUSEMOVE));
    }
}

// A mouse movement: with the window in front the cursor is hidden and put back in the middle each time, so
// the mouse can turn the camera as far as it likes; behind (nothing to centre), from the last position.
void fc_mouse_move(LPARAM lp)
{
    const int x = (short)LOWORD(lp), y = (short)HIWORD(lp);
    if (fc_in_front()) {
        RECT rc;
        if (!GetClientRect(s.hwnd, &rc) || rc.right <= 0 || rc.bottom <= 0) return;
        POINT c = { rc.right / 2, rc.bottom / 2 };
        if (x == c.x && y == c.y) { s.fc_mouse_fresh = false; return; }   // the move that centred it
        if (!s.fc_mouse_fresh) gt5_freecam_mouse(x - c.x, y - c.y);
        s.fc_mouse_fresh = false;
        fc_clip(true);
        ClientToScreen(s.hwnd, &c);
        SetCursorPos(c.x, c.y);
    } else {
        if (!s.fc_mouse_fresh) gt5_freecam_mouse(x - s.fc_last_x, y - s.fc_last_y);
        s.fc_mouse_fresh = false;
        s.fc_last_x = x; s.fc_last_y = y;
    }
}

// ---- [shot] the screenshot key ---------------------------------------------------------------------------
// The key only asks: the renderer's file takes the picture with the next one it sends to the window
// (gt5_menu_dx12.cpp, gt5_menu_vk.cpp: core_shot_wanted, core_shot_taken) and says how it went (core_shot_done,
// core_shot_no_driver). While no picture is sent to the window the wish is dropped after a moment (core_build_frame).
}  // namespace
void shot_ask()
{
    s.shot_tick = GetTickCount64();
    InterlockedExchange(&s.shot_want, 1);
}
namespace {

// [musicnext] The song keys.
void song_key(bool back)
{
    if (back ? gt5_music_prev_song() : gt5_music_next_song()) return;
    if (back) gt5_menu_notice(GT5_NOTICE_HUD, "Previous song only works with music from a folder", "上一首仅适用于文件夹中的音乐", 4000);
    else gt5_menu_notice(GT5_NOTICE_HUD, "No song to skip", "没有可跳过的歌曲", 4000);
}

// ---- [rec] the video recorder's key -----------------------------------------------------------------------
// The key only asks too, as the screenshot's does: the renderer's file takes it up with the next picture it
// sends to the window (gt5_menu_dx12.cpp), which starts or stops the recording (gt5_rec_dx12.cpp) and says
// how it went (core_rec_started, core_rec_stopped, core_rec_failed_folder). A renderer that takes none
// leaves the wish standing, and core_build_frame says so after a moment. by_limit: the time limit's stop,
// not the player's (the log says which it was).
void rec_toggle(bool by_limit)
{
    s.rec_auto = by_limit;
    s.rec_tick = GetTickCount64();
    InterlockedExchange(&s.rec_want, 1);
}

// The player's key: on or off, and a few words in the corner either way.
void fc_switch()
{
    const bool on = !gt5_freecam_on();
    const int r = gt5_freecam_set(on ? 1 : 0);
    s.fc_keys = 0;
    gt5_freecam_keys(0);
    s.fc_mouse_fresh = true;
    if (on && r > 0) {
        char en[96], zh[96];
        snprintf(en, sizeof en, s.freecam_key[0] ? "Free camera\n%s" : "Free camera", s.freecam_key);
        snprintf(zh, sizeof zh, s.freecam_key[0] ? "自由视角\n%s" : "自由视角", s.freecam_key);
        gt5_menu_notice(kNoticeFreecam, en, zh, 4000);
        s.fc_shown = 1;
    } else {
        gt5_menu_notice(kNoticeFreecam, nullptr, nullptr, 0);
        s.fc_shown = 0;
    }
    update_captured();
}

// [ride] F, or the controller's Square: it goes along with the game's own view, or stands on its own.
void fc_follow()
{
    if (gt5_freecam_state() != 2) return;
    if (gt5_freecam_follow(-1)) gt5_menu_notice(GT5_NOTICE_HUD, "Camera follows", "镜头跟随", 2000);
    else gt5_menu_notice(GT5_NOTICE_HUD, "Camera stays here", "镜头停留", 2000);
}

// ---- [hudoff] the HUD off and on, for videos and screenshots ---------------------------------------------
// The renderer reads g_gt5_hud_hidden at the start of each frame and then draws nothing over the 3D picture.
// The key that gets it back is said in the corner for three seconds (a recording waits them out).
// Pressed while one drives it stays away from the game's own menus: in the pause screen and on the pages before and after a race everything
// is there again. Pressed there it hides those as well, until one drives on.
bool s_hud_all;
bool hud_over_menu()
{
    return cellPad_race_pause_state() == 1 || (rsx_replay_on() == 0 && !gt5_hud_on_screen());
}
void hud_switch(bool hidden)
{
    s_hud_all = hidden && hud_over_menu();
    InterlockedExchange(&g_gt5_hud_hidden, !hidden ? 0 : s_hud_all ? 1 : 2);
    if (hidden) {
        char en[128], zh[128];
        snprintf(en, sizeof en, s.hud_key[0] ? "HUD hidden\n%s" : "HUD hidden", s.hud_key);
        snprintf(zh, sizeof zh, s.hud_key[0] ? "HUD 已隐藏\n%s" : "HUD 已隐藏", s.hud_key);
        gt5_menu_notice(GT5_NOTICE_HUD, en, zh, 3000);
    } else {
        gt5_menu_notice(GT5_NOTICE_HUD, nullptr, nullptr, 0);
    }
    fprintf(stderr, "[menu] HUD %s\n", hidden ? "hidden" : "shown");
}

// ---- [autopilot] the game's AI drives the player's car ----------------------------------------------------
// A few words in the corner either way; they stay longer than the HUD's, as the car then does what it wants.
void ap_switch(bool on)
{
    const int r = gt5_autopilot_set(on ? 1 : 0);
    if (r < 0) {
        gt5_menu_notice(GT5_NOTICE_HUD, "No autopilot in LAN play", "局域网联机时不能使用自动驾驶", 4000);
    } else if (r > 0) {
        char en[128], zh[128];
        snprintf(en, sizeof en, s.ap_key[0] ? "Autopilot on\n%s" : "Autopilot on", s.ap_key);
        snprintf(zh, sizeof zh, s.ap_key[0] ? "自动驾驶已开启\n%s" : "自动驾驶已开启", s.ap_key);
        gt5_menu_notice(GT5_NOTICE_HUD, en, zh, 5000);
    } else {
        gt5_menu_notice(GT5_NOTICE_HUD, "Autopilot off", "自动驾驶已关闭", 3000);
    }
}

// ---- [radarkey] the radar and the spotter off and on, each by a key of its own ------------------------------
// On again means the way it was chosen before (near cars only, beeps), kept in a setting of its own, or the first way there is.
bool setting_switch(const char* key, const char* was_key, const char* first)
{
    char now[16], was[16];
    gt5_setting_str(key, now, sizeof now);
    const bool on = !now[0] || !strcmp(now, "0");
    if (on) gt5_setting_str(was_key, was, sizeof was);
    else gt5_setting_set(was_key, strcmp(now, first) ? now : "");
    gt5_setting_set(key, on ? was[0] ? was : first : "");
    return on;
}
void radar_switch()
{
    if (setting_switch("GT5_HUD_RADAR", "GT5_RADAR_WAS", "1")) gt5_menu_notice(GT5_NOTICE_HUD, "Radar on", "雷达已开启", 2000);
    else gt5_menu_notice(GT5_NOTICE_HUD, "Radar off", "雷达已关闭", 2000);
}
void spotter_switch()
{
    if (setting_switch("GT5_SPOTTER", "GT5_SPOTTER_WAS", "light")) gt5_menu_notice(GT5_NOTICE_HUD, "Spotter on", "语音提示已开启", 2000);
    else gt5_menu_notice(GT5_NOTICE_HUD, "Spotter off", "语音提示已关闭", 2000);
}

// ---- [shortcuts] what Select and a button ask for ------------------------------------------------------------
void lights_step(int dir)
{
    static const int k_power[] = { 100, 300, 600, 1000 };
    if (!gt5_headlamps_power_found()) return;
    const int now = gt5_setting_int("PS3_HEADLIGHT_POWER", 100);
    int i = 0;
    while (i < 3 && k_power[i] < now) i++;
    i += dir;
    i = i < 0 ? 0 : i > 3 ? 3 : i;
    if (i) gt5_setting_set_int("PS3_HEADLIGHT_POWER", k_power[i]);
    else gt5_setting_set("PS3_HEADLIGHT_POWER", "");
    char en[96], zh[96];
    snprintf(en, sizeof en, "Headlight strength\n%d %%", k_power[i]);
    snprintf(zh, sizeof zh, "车灯亮度\n%d %%", k_power[i]);
    gt5_menu_notice(GT5_NOTICE_HUD, en, zh, 2000);
}
void shortcut_do(int act)
{
    switch (act) {
    case SC_SONG_NEXT:   song_key(false); break;
    case SC_SONG_PREV:   song_key(true); break;
    case SC_LIGHTS_UP:   lights_step(1); break;
    case SC_LIGHTS_DOWN: lights_step(-1); break;
    case SC_FREECAM:     fc_switch(); break;
    case SC_HUD:         hud_switch(!gt5_hud_off_now()); break;
    case SC_RADAR:       if (gt5_radar_found()) radar_switch(); break;
    case SC_SPOTTER:     if (gt5_radar_found()) spotter_switch(); break;
    case SC_SHOT:        if (!photo_take_key()) shot_ask(); break;
    case SC_REC:         rec_toggle(false); break;
    case SC_AUTOPILOT:   ap_switch(!gt5_autopilot_on()); break;
    default: return;
    }
    fprintf(stderr, "[shortcuts] %s\n", k_sc_word[act]);
}

// Each frame, on the window's thread: the cursor let go when the free camera is off (or the menu has the
// mouse, or the window isn't in front), and a word when it couldn't start.
void fc_frame()
{
    const int st = gt5_freecam_state();
    if (st == 0 || ui.open || ui.quit || !fc_in_front()) fc_clip(false);
    if (st == 0 && s.fc_shown) {
        // It went off by itself: no race view to fly in (asked for at a menu), or the race ended.
        gt5_menu_notice(kNoticeFreecam, nullptr, nullptr, 0);
        if (s.fc_shown == 1)
            gt5_menu_notice(kNoticeFreecam, "The free camera only works in races and replays",
                            "自由镜头仅可用于比赛和回放", 4000);
        s.fc_shown = 0;
        s.fc_keys = 0;
        gt5_freecam_keys(0);
    } else if (st == 2 && s.fc_shown == 1) {
        s.fc_shown = 2;
    } else if (st != 0 && !s.fc_shown) {
        s.fc_shown = st;            // switched on from the menu's row
    }
    update_captured();
}

void set_open(bool open)
{
    if (!s.inited || ui.open == open) return;
    ImGuiIO& io = ImGui::GetIO();
    if (!open) ui_closing();
    ui.open = open;
    if (open) {
        s.fc_keys = 0;                          // [freecam] the keys go to the menu now
        gt5_freecam_keys(0);
        ui_opened();
        ClipCursor(nullptr);                    // whatever held the mouse in a race lets go
        s.last.QuadPart = 0;
    } else {
        bind_cancel();
        if (gt5_settings_dirty()) InterlockedExchange64(&s.save_due, (LONG64)GetTickCount64());
        // The press that closed the menu must not reach the game: it stays shut out until the
        // controller's buttons are up again.
        s.answer_all = false;
        s.release_until = GetTickCount64() + 150;
        InterlockedExchange(&s.release_wait, 1);
        if (GetCapture() == s.hwnd) ReleaseCapture();
        s.buttons_down = 0;
    }
    io.ClearInputKeys();
    io.ClearInputMouse();
    update_captured();
    // The cursor over the window now, not at the next mouse movement.
    PostMessageW(s.hwnd, WM_SETCURSOR, (WPARAM)s.hwnd, MAKELPARAM(HTCLIENT, WM_MOUSEMOVE));
    fprintf(stderr, "[menu] %s\n", open ? "opened" : "closed");
}

// ---- window mode and size, applied from here (the launcher does the same from outside at start) ------

#ifdef GT5_MENU_IS_SDL
void window_apply(bool mode_changed, bool)
{
    char mode[32], size[32];
    unsigned w = 0, h = 0;
    gt5_setting_stored("GT5_LAUNCH_WINDOW", mode, sizeof mode);
    gt5_setting_stored("PS3_WINDOW_SIZE", size, sizeof size);
    if (sscanf(size, "%ux%u", &w, &h) != 2 || w < 64 || h < 64) w = h = 0;
    gt5mw::window_mode(s.hwnd, mode, w, h, mode_changed);
}
#else
// [win] The frame round a window at its monitor's scaling (the process is per-monitor DPI aware).
void adjust_rect_dpi(RECT* r, DWORD style, DWORD ex, UINT dpi)
{
    typedef BOOL (WINAPI* fn_t)(LPRECT, DWORD, BOOL, DWORD, UINT);
    static fn_t f = (fn_t)(void*)GetProcAddress(GetModuleHandleW(L"user32.dll"), "AdjustWindowRectExForDpi");
    if (f) f(r, style, FALSE, ex, dpi); else AdjustWindowRectEx(r, style, FALSE, ex);
}

// [mon] The monitor PS3_MONITOR names (n: \\.\DISPLAY<n>), the main one when it names none that is there.
HMONITOR chosen_monitor()
{
    struct Find { int want; HMONITOR found; } f = { gt5_setting_int("PS3_MONITOR", 0), nullptr };
    if (f.want > 0) EnumDisplayMonitors(nullptr, nullptr, [](HMONITOR m, HDC, LPRECT, LPARAM lp) -> BOOL {
        Find* const f = (Find*)lp;
        MONITORINFOEXW mi = {};
        mi.cbSize = sizeof mi;
        const wchar_t* const d = GetMonitorInfoW(m, (MONITORINFO*)&mi) ? wcsstr(mi.szDevice, L"DISPLAY") : nullptr;
        if (!d || _wtoi(d + 7) != f->want) return TRUE;
        f->found = m;
        return FALSE;
    }, (LPARAM)&f);
    const POINT origin = { 0, 0 };
    return f.found ? f.found : MonitorFromPoint(origin, MONITOR_DEFAULTTOPRIMARY);
}
// The window goes to another monitor as it is: full screen there, or with its size in the middle.
void window_to_monitor()
{
    const HMONITOR to = chosen_monitor();
    if (to == MonitorFromWindow(s.hwnd, MONITOR_DEFAULTTONEAREST)) return;
    MONITORINFO mi = {};
    mi.cbSize = sizeof mi;
    if (!GetMonitorInfoW(to, &mi)) return;
    const LONG_PTR style = GetWindowLongPtrW(s.hwnd, GWL_STYLE);
    RECT r = mi.rcMonitor;
    const bool zoomed = IsZoomed(s.hwnd) && IsWindowVisible(s.hwnd);
    if (zoomed) ShowWindow(s.hwnd, SW_RESTORE);
    if ((style & WS_POPUP) == 0 || (style & WS_CAPTION) != 0) {
        RECT w;
        GetWindowRect(s.hwnd, &w);
        const int aw = mi.rcWork.right - mi.rcWork.left, ah = mi.rcWork.bottom - mi.rcWork.top;
        const int ww = w.right - w.left < aw ? w.right - w.left : aw, wh = w.bottom - w.top < ah ? w.bottom - w.top : ah;
        r.left = mi.rcWork.left + (aw - ww) / 2; r.top = mi.rcWork.top + (ah - wh) / 2;
        r.right = r.left + ww; r.bottom = r.top + wh;
    }
    SetWindowPos(s.hwnd, nullptr, r.left, r.top, r.right - r.left, r.bottom - r.top, SWP_NOZORDER | SWP_NOACTIVATE);
    if (zoomed) ShowWindow(s.hwnd, SW_MAXIMIZE);
    fprintf(stderr, "[win] the window goes to the monitor at %ld,%ld\n", mi.rcMonitor.left, mi.rcMonitor.top);
}

void window_apply(bool mode_changed, bool monitor_changed)
{
    if (monitor_changed) { window_to_monitor(); return; }
    char mode[32], size[32];
    gt5_setting_stored("GT5_LAUNCH_WINDOW", mode, sizeof mode);
    gt5_setting_stored("PS3_WINDOW_SIZE", size, sizeof size);
    const LONG_PTR style = GetWindowLongPtrW(s.hwnd, GWL_STYLE);
    const bool borderless_now = (style & WS_POPUP) != 0 && (style & WS_CAPTION) == 0;
    HMONITOR mon = MonitorFromWindow(s.hwnd, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi = {};
    mi.cbSize = sizeof mi;
    GetMonitorInfoW(mon, &mi);

    if (!_stricmp(mode, "borderless")) {
        if (borderless_now) return;
        s.windowed_place.length = sizeof s.windowed_place;
        s.have_windowed_place = GetWindowPlacement(s.hwnd, &s.windowed_place) != 0;
        SetWindowLongPtrW(s.hwnd, GWL_STYLE, (style & ~(LONG_PTR)WS_OVERLAPPEDWINDOW) | WS_POPUP);
        SetWindowPos(s.hwnd, nullptr, mi.rcMonitor.left, mi.rcMonitor.top, mi.rcMonitor.right - mi.rcMonitor.left,
                     mi.rcMonitor.bottom - mi.rcMonitor.top, SWP_FRAMECHANGED | SWP_NOZORDER | SWP_NOACTIVATE);
        return;
    }
    if (borderless_now) {
        SetWindowLongPtrW(s.hwnd, GWL_STYLE, (style & ~(LONG_PTR)WS_POPUP) | WS_OVERLAPPEDWINDOW);
        // Back where the window was (rcNormalPosition is in workspace coordinates: the same as the
         // screen's unless a taskbar sits at the top or the left of the main monitor).
        const RECT& n = s.windowed_place.rcNormalPosition;
        if (s.have_windowed_place && n.right > n.left && n.bottom > n.top) {
            MONITORINFO pm = {};
            pm.cbSize = sizeof pm;
            GetMonitorInfoW(MonitorFromRect(&n, MONITOR_DEFAULTTONEAREST), &pm);
            SetWindowPos(s.hwnd, nullptr, n.left + (pm.rcWork.left - pm.rcMonitor.left), n.top + (pm.rcWork.top - pm.rcMonitor.top),
                         n.right - n.left, n.bottom - n.top, SWP_FRAMECHANGED | SWP_NOZORDER | SWP_NOACTIVATE);
        } else {
            SetWindowPos(s.hwnd, nullptr, 0, 0, 0, 0, SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        }
    }
    // Maximizing and restoring are for a window that is on the screen (ShowWindow would show a hidden one).
    const bool shown = IsWindowVisible(s.hwnd) != 0;
    if (!_stricmp(mode, "max")) { if (shown) ShowWindow(s.hwnd, SW_MAXIMIZE); return; }
    if (mode_changed && shown && IsZoomed(s.hwnd)) ShowWindow(s.hwnd, SW_RESTORE);
    // A window: the size asked for, else (coming out of full screen with nothing to go back to) the
    // frame's shape at 720 lines. Kept on the monitor.
    unsigned cw = 0, ch = 0;
    const bool from_full = borderless_now && !s.have_windowed_place;   // [win] nothing to go back to: centred
    if (sscanf(size, "%ux%u", &cw, &ch) != 2 || cw < 64 || ch < 64) {
        if (!from_full) return;
        // [win] 720 lines at 100 % scaling, at this monitor's scaling (the game is DPI aware), in the shape of
        // the picture the game draws: 16:9, or its wide mode's (PS3_ASPECT / PS3_WINDOW_SIZE, display_aspect.c),
        // which the renderer's frame size says (the readout's frame_w x frame_h). Not the back buffer's
        // (s.w x s.h): that is the window's own, in borderless a 21:9 monitor's, and gave a 1707x720 window
        // with bars inside it when the game draws 16:9 there.
        double shape = 16.0 / 9.0;
        gt5_menu_stats st;
        if (stats_get(&st) && st.frame_w > 0 && st.frame_h > 0) shape = (double)st.frame_w / (double)st.frame_h;
        ch = (unsigned)(720u * s.dpi / 96u); cw = (unsigned)((double)ch * shape + 0.5);
    }
    if (shown && IsZoomed(s.hwnd)) ShowWindow(s.hwnd, SW_RESTORE);
    RECT wr = { 0, 0, (LONG)cw, (LONG)ch };
    adjust_rect_dpi(&wr, (DWORD)GetWindowLongPtrW(s.hwnd, GWL_STYLE), (DWORD)GetWindowLongPtrW(s.hwnd, GWL_EXSTYLE), s.dpi);
    int ww = wr.right - wr.left, wh = wr.bottom - wr.top;
    const int aw = mi.rcWork.right - mi.rcWork.left, ah = mi.rcWork.bottom - mi.rcWork.top;
    if (ww > aw || wh > ah) {               // [win] larger than the screen: the same shape, as large as fits
        const double k = (double)aw / ww < (double)ah / wh ? (double)aw / ww : (double)ah / wh;
        ww = (int)(ww * k); wh = (int)(wh * k);
    }
    RECT cur;
    GetWindowRect(s.hwnd, &cur);
    int x = from_full ? mi.rcWork.left + (aw - ww) / 2 : cur.left, y = from_full ? mi.rcWork.top + (ah - wh) / 2 : cur.top;
    if (x + ww > mi.rcWork.right) x = mi.rcWork.right - ww;
    if (y + wh > mi.rcWork.bottom) y = mi.rcWork.bottom - wh;
    if (x < mi.rcWork.left) x = mi.rcWork.left;
    if (y < mi.rcWork.top) y = mi.rcWork.top;
    SetWindowPos(s.hwnd, nullptr, x, y, ww, wh, SWP_NOZORDER | SWP_FRAMECHANGED | SWP_NOACTIVATE);
}
#endif

void on_window_setting(const char* key, const char* old_v, const char* new_v, void*)
{
    if (!_stricmp(key, "GT5_LAUNCH_WINDOW")) {
        // [win-why] Keroppi (Discord, 8 Dec): once, after an update, the window was no longer borderless; nothing
        // said what had changed it. One line per change while the game runs, with where it came from (the start's
        // mode is in the "[win] ..." line rsx_null_backend.c writes).
        fprintf(stderr, "[win] window mode %s -> %s (%s)\n", old_v && *old_v ? old_v : "not set", new_v && *new_v ? new_v : "not set",
                s.window_by ? s.window_by : "the F1 menu, or settings.bat changed while the game ran");
        InterlockedExchange(&s.apply_mode, 1);
    }
    else if (!_stricmp(key, "PS3_MONITOR")) InterlockedExchange(&s.apply_monitor, 1);
    else InterlockedExchange(&s.apply_size, 1);
}

// Any change to any setting, from the menu or from anywhere else, on whatever thread: written to
// settings.bat half a second after the last one, by the window's thread.
void on_any_setting(const char*, const char*, const char*, void*)
{
    InterlockedExchange64(&s.save_due, (LONG64)GetTickCount64() + 500);
}
// The settings file is written by a thread of its own: on a hard disk it takes several pictures' time.
struct { char* text = nullptr; std::atomic<int> state{ 0 }; } g_save;      // 0 idle, 1 writing, 2 written, 3 failed
void save_start()
{
    if (g_save.state) { InterlockedExchange64(&s.save_due, (LONG64)GetTickCount64()); return; }
    g_save.text = gt5_settings_save_text();
    if (!g_save.text) return;
    g_save.state = 1;
    std::thread([] { g_save.state = gt5_settings_save_write(g_save.text) ? 2 : 3; }).detach();
}
void save_if_due()
{
    if (const int was = g_save.state; was >= 2) {
        const bool again = was == 2 && !gt5_settings_save_taken(g_save.text);
        free(g_save.text);
        g_save.text = nullptr;
        g_save.state = 0;
        if (again) InterlockedExchange64(&s.save_due, (LONG64)GetTickCount64());
    }
    if (!g_save.state && GetTickCount64() >= s.file_look) {     // once a second: changed by the launcher, or by hand?
        s.file_look = GetTickCount64() + 1000;
        gt5_settings_reread();
    }
    const LONG64 due = s.save_due;
    if (!due || (LONG64)GetTickCount64() < due) return;
    InterlockedCompareExchange64(&s.save_due, 0, due);
    if (gt5_settings_dirty()) save_start();
}

// ---- a frame -----------------------------------------------------------------------------------------

// The monitor's scaling, as Windows tells the window (96 = 100 %). A window that isn't per-monitor DPI
// aware is told 96 and Windows enlarges it as a picture instead: the menu's size comes out the same.
#ifdef GT5_MENU_IS_SDL
UINT window_dpi() { return gt5mw::window_dpi(s.hwnd); }
#else
UINT window_dpi()
{
    typedef UINT (WINAPI* get_dpi_fn)(HWND);
    static get_dpi_fn get_dpi = (get_dpi_fn)(void*)GetProcAddress(GetModuleHandleW(L"user32.dll"), "GetDpiForWindow");
    const UINT dpi = get_dpi ? get_dpi(s.hwnd) : 96;
    return dpi >= 48 ? dpi : 96;
}
#endif
// The client area, when nothing has said yet (start-up) or a message was missed.
void client_refresh()
{
    RECT rc;
    if (GetClientRect(s.hwnd, &rc) && rc.right > 0 && rc.bottom > 0) { s.client_w = rc.right; s.client_h = rc.bottom; }
}

// The size of what lies over a race (the menu's own sizes follow the picture's height: gt5_menu_ui.cpp M()): 22 at 100 % scaling,
// times the monitor's scaling and GT5_MENU_SCALE, less in a window too small for it.
float text_px()
{
    float px = 22.0f * (float)s.dpi / 96.0f * ui.size;
    if (s.client_w > 0 && s.client_h > 0) {
        float most = (float)s.client_h / 24.0f;
        if (most > (float)s.client_w / 28.0f) most = (float)s.client_w / 28.0f;
        if (px > most) px = most;
    }
    if (px < 9.0f) px = 9.0f;
    return floorf(px * 4.0f + 0.5f) / 4.0f;     // quarter pixels: a window being dragged doesn't make a font a frame
}

void pad_to_imgui(ImGuiIO& io, PadEdges* edges)
{
    gt5_menu_pad p;
    AcquireSRWLockShared(&s.feed_lock);
    p = s.pad;
    const ULONGLONG at = s.pad_at;
    ReleaseSRWLockShared(&s.feed_lock);
    if (!p.connected || GetTickCount64() - at > 500) { memset(&p, 0, sizeof p); p.lx = p.ly = p.rx = p.ry = 128; }
    // [wheelbind] (#177) While the menu waits for a wheel button or a pedal, the wheel's presses are what it waits for,
    // and none of them moves the menu (Circle ended the wait, a dial or the d-pad went to another row). What is still
    // down when the wait ends, or comes in the moment after (the wheel and the pads are read at different times), stays
    // without effect until it is let go. Esc ends the wait, and so do ten seconds.
    const bool bind_wait = ui.open && (ui.bind == BIND_WHEEL_BUTTON || ui.bind == BIND_WHEEL_PEDAL);
    if (bind_wait) s.pad_hold_until = now_s() + 0.35;
    const unsigned held = p.buttons | (p.ly < 48 ? 1u << 16 : 0) | (p.ly > 208 ? 1u << 17 : 0) | (p.lx < 48 ? 1u << 18 : 0) | (p.lx > 208 ? 1u << 19 : 0);
    s.pad_hold = now_s() < s.pad_hold_until ? held : (s.pad_hold & held);
    const unsigned live = held & ~s.pad_hold;
    if (bind_wait) { p.rx = p.ry = 128; p.l2 = p.r2 = 0; }
    const unsigned short b = (unsigned short)(live & 0xFFFFu);
    const bool up = (live & (1u << 4 | 1u << 16)) != 0, down = (live & (1u << 6 | 1u << 17)) != 0;
    const bool left = (live & (1u << 7 | 1u << 18)) != 0, right = (live & (1u << 5 | 1u << 19)) != 0;
    if (p.connected) io.BackendFlags |= ImGuiBackendFlags_HasGamepad; else io.BackendFlags &= ~ImGuiBackendFlags_HasGamepad;
    io.AddKeyEvent(ImGuiKey_GamepadDpadUp, up);
    io.AddKeyEvent(ImGuiKey_GamepadDpadDown, down);
    io.AddKeyEvent(ImGuiKey_GamepadDpadLeft, left);
    io.AddKeyEvent(ImGuiKey_GamepadDpadRight, right);
    io.AddKeyEvent(ImGuiKey_GamepadFaceDown, (b & (1 << 14)) != 0);    // Cross: OK
    io.AddKeyEvent(ImGuiKey_GamepadFaceRight, (b & (1 << 13)) != 0);   // Circle: back
    io.AddKeyEvent(ImGuiKey_GamepadL1, (b & (1 << 10)) != 0);
    io.AddKeyEvent(ImGuiKey_GamepadR1, (b & (1 << 11)) != 0);
    const unsigned short pressed = (unsigned short)(b & ~s.pad_prev);
    edges->square = (pressed & (1 << 15)) != 0;
    edges->triangle = (pressed & (1 << 12)) != 0;
    edges->start = (pressed & (1 << 3)) != 0;
    edges->l2 = (pressed & (1 << 8)) != 0;
    edges->r2 = (pressed & (1 << 9)) != 0;
    edges->fast = p.l2 > 64 || p.r2 > 64;
    const int ry = (int)p.ry - 128;
    edges->ry = ry > 40 || ry < -40 ? (float)ry / 128.0f : 0.0f;
    const int rx = (int)p.rx - 128;   // [hudlay]
    edges->rx = rx > 40 || rx < -40 ? (float)rx / 128.0f : 0.0f;
    if (pressed || up || down || left || right || edges->rx != 0.0f || edges->ry != 0.0f) ui.keyboard_last = ui.pad_last = true;
    s.pad_prev = b;
}

// [win] GT5_MENU_HINT: the first start of an install shows which key opens the menu in a corner for three seconds,
// from three seconds after the first frame (past the boot screens' first black), and never again
// ("shown" is written to settings.bat when it appears). "0" = never; "1" = at every start (tests).
// Opening the menu ends it. Returns how opaque it is now (it fades in and out), 0 = not showing.
float hint_alpha()
{
    if (s.hint_state < 0) return 0.0f;
    const double t = now_s();
    if (s.hint_state == 0) {
        char b[16];
        gt5_setting_stored("GT5_MENU_HINT", b, sizeof b);
        s.hint_state = (!b[0] || !strcmp(b, "1")) ? 1 : -1;
        s.hint_first = t;
        if (s.hint_state < 0) return 0.0f;
    }
    if (ui.open) {                        // the player found the menu: done for good
        char b[16];
        gt5_setting_stored("GT5_MENU_HINT", b, sizeof b);
        if (strcmp(b, "1")) gt5_setting_set("GT5_MENU_HINT", "shown");
        s.hint_state = -1;
        return 0.0f;
    }
    if (ui.quit) return 0.0f;
    const double a = t - s.hint_first - 3.0, len = 3.0;
    if (a < 0.0) return 0.0f;
    if (ui.hint_until == 0.0) {
        ui.hint_until = t + len - (a > 0.0 ? a : 0.0);
        char b[16];
        gt5_setting_stored("GT5_MENU_HINT", b, sizeof b);
        if (strcmp(b, "1")) gt5_setting_set("GT5_MENU_HINT", "shown");
        fprintf(stderr, "[menu] first-start hint shown\n");
    }
    const double left = ui.hint_until - t;
    if (left <= 0.0) { s.hint_state = -1; return 0.0f; }
    float alpha = 1.0f;
    if (a < 0.4) alpha = (float)(a / 0.4);
    if (left < 0.6) alpha = (float)(left / 0.6);
    return alpha < 0.0f ? 0.0f : alpha > 1.0f ? 1.0f : alpha;
}

// [curhide] #185: the pointer has stood still for GT5_CURSOR_HIDE seconds over the game's picture with the menu shut.
// Windows sends WM_SETCURSOR only when the mouse moves, so one is sent now; the window thread hides the pointer there
// (wnd_proc), and the next move brings it back.
static void cursor_frame()
{
    if (!s.cursor_idle_ms || ui.open || ui.quit || !s.hwnd) { s.curf_sent = false; s.curf_next = 0; return; }
    // Ten looks a second: it is about whole seconds, and each is a call into Windows, which can keep it waiting.
    const ULONGLONG now = GetTickCount64();
    if (now < s.curf_next) return;
    s.curf_next = now + 100;
    if (InterlockedExchange(&s.cur_moved, 0)) { s.curf_move_ms = now; s.curf_sent = false; }     // there and back between two looks
    POINT pt;
    if (!GetCursorPos(&pt)) return;
    if (!s.curf_have || pt.x != s.curf_pt.x || pt.y != s.curf_pt.y) {
        s.curf_pt = pt; s.curf_move_ms = now; s.curf_have = true; s.curf_sent = false;
        return;
    }
    if (s.curf_sent || now - s.curf_move_ms < s.cursor_idle_ms) return;
    s.curf_sent = true;
    if (WindowFromPoint(pt) == s.hwnd) PostMessageW(s.hwnd, WM_SETCURSOR, (WPARAM)s.hwnd, MAKELPARAM(HTCLIENT, WM_MOUSEMOVE));
}

// [ask] A message of the PS3's own system (ps3_ask.h), which that drew over the game: asked where the quit question is, with the
// same keys. A question of ours that is open is answered first.
static void ask_look()
{
    ps3_ask q;
    unsigned id = 0;
    const bool there = ps3_ask_look(&q, &id) != 0;
    if (ui.ask && (!there || id != ui.ask)) { ui.ask = 0; quit_close(); }    // the game took it back
    if (!there || ui.quit) return;
    ui.ask = id;
    ui.ask_q = q;
    ui.ask_at = GetTickCount64();
    quit_ask();
}

// Builds the frame's draw data. false: nothing to show.
double ms_since(const LARGE_INTEGER& from)
{
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return s.qpf.QuadPart ? (double)(t.QuadPart - from.QuadPart) * 1000.0 / (double)s.qpf.QuadPart : 0.0;
}

// What the menu writes with is made while the game starts: its fonts, the renderer's pipeline, each letter at its size. So the first
// F1 over a race costs what every other does. Again when the window's size or the language has changed, never while driving.
bool ready_due(bool driving)
{
    if (!s.font || !s.qpf.QuadPart) return false;
    if (s.client_w <= 0 || s.client_h <= 0) client_refresh();
    State::Ready is;
    is.w = s.client_w; is.h = s.client_h; is.zh = ui.zh; is.size = ui.size; is.lang = ui.lang;
    if (s.client_w <= 0 || is == s.ready) return false;
    const double t = now_s();
    if (!(is == s.ready_next)) { s.ready_next = is; s.ready_at = t; }
    if (s.ready.w && (driving || t - s.ready_at < 1.0)) return false;      // (the window's edge is still being pulled)
    s.ready = is;
    return true;
}

// What the notices say now, as one number (their time runs out in there too).
unsigned long long notices_now()
{
    char lines[GT5_NOTICE_COUNT][192];
    const int n = notices_get(lines, GT5_NOTICE_COUNT);
    unsigned long long h = 14695981039346656037ull;
    for (int i = 0; i < n; i++) {
        for (const char* c = lines[i]; ; c++) { h = (h ^ (unsigned char)*c) * 1099511628211ull; if (!*c) break; }
        if ((lines[i][0] == 1 || lines[i][0] == 2) && ui_spoken_moves()) h = (h ^ GetTickCount64()) * 1099511628211ull ^ (unsigned long long)ImGui::GetFrameCount();   // a card that is still coming in
    }
    return h;
}

int build_frame(bool held)
{
    if (!s.inited) return FRAME_NONE;
    menus_or_race();
    refresh_settings();
    ask_look();                                      // [ask] a message of the PS3's system
    if (InterlockedExchange(&s.toggle_req, 0) && !ui.quit) set_open(!ui.open);   // [win] not while the quit question asks
    if (ui.shot_after && !ui.open) { ui.shot_after = false; if (!photo_take_key()) shot_ask(); }   // this picture is the first without the menu
    if (const LONG act = InterlockedExchange(&s.sc_act, 0)) if (!ui.open && !ui.quit) shortcut_do((int)act);   // [shortcuts]
    if (InterlockedExchange(&s.apply_monitor, 0)) window_apply(false, true);
    if (InterlockedExchange(&s.apply_mode, 0)) window_apply(true, false);
    if (InterlockedExchange(&s.apply_size, 0)) window_apply(false, false);
    if (s.release_wait) {
        AcquireSRWLockShared(&s.feed_lock);
        const ULONGLONG now = GetTickCount64();
        const unsigned short held = s.pad.connected && now - s.pad_at <= 500 ? (unsigned short)s.pad.buttons : 0;
        ReleaseSRWLockShared(&s.feed_lock);
        if (input_back(held, now)) { InterlockedExchange(&s.release_wait, 0); update_captured(); }
    }
    fc_frame();
    campath_frame();                      // [campath] the end of a path that played
    cursor_frame();                       // [curhide] the pointer stood still long enough
    save_if_due();
    const float hint = hint_alpha();      // [win] the first-start hint, 0 when not showing
    const bool notes = !ui.open && !ui.quit && s.notices_allowed && s.notices_on;   // [merge] not over the quit question
    // [carhud] The pedals and the lap time difference show while the player drives (gt5_telemetry.cpp has fresh
    // data), not with the HUD hidden. Which way the controller steers goes there too: it tells left from right.
    gt5_telemetry_frame();                                       // [guard]
    const bool driving = gt5_car_state_fresh() != 0;
    if (driving) {
        AcquireSRWLockShared(&s.feed_lock);
        float right = 0.0f;
        if (s.pad.connected && GetTickCount64() - s.pad_at <= 500) {
            right = ((float)s.pad.lx - 128.0f) / 127.0f;
            if (s.pad.buttons & (1 << 7)) right = -1.0f;
            else if (s.pad.buttons & (1 << 5)) right = 1.0f;
            if (g_gt5_mirror_view) right = -right;                       // [mirror] what the game is told
        }
        ReleaseSRWLockShared(&s.feed_lock);
        gt5_telemetry_steer_hint(right);
    }
    if (g_gt5_hud_hidden) {                                    // [hudoff]
        const bool menus = hud_over_menu();
        InterlockedExchange(&g_gt5_hud_menu, menus ? 1 : 0);
        if (s_hud_all && !menus) { s_hud_all = false; InterlockedCompareExchange(&g_gt5_hud_hidden, 2, 1); }
    }
    const bool race = driving && gt5_race_shown() != 0;        // not in the menus before and after a race and its first cameras, where the car drives by itself
    const bool car = race && !ui.open && !ui.quit && (s.hud_inputs || s.hud_delta) && !g_gt5_hud_hidden;
    const bool laps = race && !ui.open && !ui.quit && (s.hud_sectors || s.hud_fuel) && !g_gt5_hud_hidden;   // [hudlay]
    // [radar] As the pedals, but not in a replay: it stood still there (LeshaSche). With the HUD hidden only if the player wants it. It
    // fades out when any of that ends, so it is drawn a moment longer.
    const bool radar_on = race && !ui.open && !ui.quit && s.hud_radar && (!g_gt5_hud_hidden || s.radar_keep) && rsx_replay_on() != 1 && !gt5_party_blind();   // not in Hide and seek
    const bool radar = radar_on || (!ui.open && !ui.quit && ui_radar_fading());
    Gt5PassCard pass_now;
    const bool pass = race && !ui.open && !ui.quit && !g_gt5_hud_hidden && !s.hud_off && gt5_passcard_read(&pass_now);   // [passcard]
    // [chat] With the HUD off by the chat's own vote its box stays: how much longer. Not with the HUD off by the player.
    Gt5ChatShow chat_now;
    const bool chat = race && !ui.open && !ui.quit && gt5_chat_read(&chat_now) && (!g_gt5_hud_hidden || (chat_now.phase == 2 && chat_now.effect == kChatHud));
    const bool photo_up = photo_panel_shown();                     // [photo] Photo Mode's panel (over the game only)
    const bool photo = photo_up && !ui.open && !ui.quit;
    cover_frame(!ui.open && !ui.quit && !gt5_freecam_on(), photo);   // [cover]
    const bool drift = race && !ui.open && !ui.quit && !g_gt5_hud_hidden && !s.hud_off && rsx_replay_on() != 1 && drift_hud_on();   // [drift] gt5_drift_ui.cpp (its best is kept: a replay's isn't the player's)
    const bool calls = race && !ui.open && !ui.quit && !g_gt5_hud_hidden && !s.hud_off && rsx_replay_on() != 1 && ui_calls_due();   // [spotter] [engineer] gt5_spotter_ui.h
    const bool ghosts = race && !ui.open && !ui.quit && !g_gt5_hud_hidden && gt5_ghostrace_wanted() && rsx_replay_on() != 1;   // [ghosts] gt5_ghostrace_ui.cpp
    const bool party = race && !ui.open && !ui.quit && !g_gt5_hud_hidden && !s.hud_off && party_hud_on();   // gt5_party_ui.cpp
    const bool song = ui_song(!ui.open && !ui.quit && !photo, race, !g_gt5_hud_hidden && !s.hud_off && rsx_replay_on() != 1);     // [song] one of the player's own songs starts
    const bool road = !ui.open && !ui.quit && ui_road_due();       // [road] the track editor's road comes into the running game
    const bool cuts = !ui.open && !ui.quit && s.sc_list != 0;      // [shortcuts] what the buttons do, while Select is held
    const bool nothing = !ui.open && !ui.quit && !s.osd && !cuts && !notes && !road && !song && !car && !laps && !radar && !ghosts && !drift && !party && !pass && !chat && !calls && !photo && hint <= 0.0f;
    if (nothing && gt5_passcard_beyond_latin()) fonts_fallback();   // [passcard] while the race loads, not at the first card
    const bool warm = !ui.open && !ui.quit && ready_due(driving);
    if (nothing && !warm) return FRAME_NONE;
    // [keep] The counter and the notices, nothing else, and as they stand in the renderer's overlay already: laying them out and drawing
    // them anew was a fifth of all that follows a picture's last draw. GT5_OVERLAY_KEEP=0: anew with every picture, as before.
    State::Still now;
    if (!warm && !ui.open && !ui.quit && !cuts && !road && !song && !car && !laps && !radar && !ghosts && !drift && !party && !pass && !chat && !calls && !photo && hint <= 0.0f)
        now = { true, s.osd, notes ? notices_now() : 0ull, s.gen, s.w, s.h, s.client_w, s.client_h, text_px() };
    const bool as_before = now.still && now == s.laid;
    if (as_before && held && core_keep() && (!s.osd || ui_osd_same(s.osd == 2))) return FRAME_SAME;
    s.laid = now;
    LARGE_INTEGER began;
    QueryPerformanceCounter(&began);

    ImGuiIO& io = ImGui::GetIO();
    // Text beyond Latin is on its way: the menu in Chinese, the languages' own names, a message in the game's language.
    if (ui.zh || ui.ask || ui.open || warm || gt5_passcard_beyond_latin() || (ghosts && gt5_ghostrace_beyond_latin()) || (song && ui_song_beyond_latin())) fonts_fallback();
    if (s.client_w <= 0 || s.client_h <= 0) client_refresh();
    const float px = text_px();
    if (px != s.applied_scale) {
        s.applied_scale = px;
        ui.scale = px / 22.0f;
        ui_apply_style(ui.scale);
    }
    // Laid out in the window's pixels, drawn in the frame's: after the stretch to the window, one to one.
    const float cw = s.client_w > 0 ? (float)s.client_w : (float)s.w, ch = s.client_h > 0 ? (float)s.client_h : (float)s.h;
    io.DisplaySize = ImVec2(cw, ch);
    io.DisplayFramebufferScale = ImVec2((float)s.w / cw, (float)s.h / ch);
    s.have_frame = true;
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    double dt = s.last.QuadPart ? (double)(t.QuadPart - s.last.QuadPart) / (double)s.qpf.QuadPart : 1.0 / 60.0;
    if (dt <= 0.0) dt = 1.0 / 1000.0;
    if (dt > 0.25) dt = 0.25;
    io.DeltaTime = (float)dt;
    s.last = t;
    PadEdges edges;
    pad_to_imgui(io, &edges);

    if (s.new_frame) s.new_frame();          // the renderer's backend (ImGui_ImplDX12_NewFrame, ImGui_ImplVulkan_NewFrame)
    ImGui::NewFrame();
    if (warm) {                              // one picture with nothing in it: only the letters' texture goes to the card
        ui_ready();
        ImGui::Render();
        ImDrawData* const dd = ImGui::GetDrawData();
        dd->CmdLists.resize(0);
        dd->TotalVtxCount = dd->TotalIdxCount = 0;
        fprintf(stderr, "[menu] made ready in %.1f ms\n", ms_since(began));
        return FRAME_NEW;
    }
    if (ui.ask) ui_build_ask(edges);                 // [ask] the PS3's system asks
    else if (ui.quit) ui_build_quit(edges);          // [win] the question alone, the menu (if open) waits behind it
    else if (ui.open) ui_build(edges);
    if (s.osd && !ui.quit) ui_build_osd(s.osd == 2);     // top right, over the menu too: a change shows at once
    if (!ui.open && !ui.quit) {
        if (road) ui_build_road();                   // [road] instead of the black picture
        if (ghosts) ui_build_ghosts();               // [ghosts] first: they are part of the picture, everything else lies over them
        if (notes) ui_build_notices();               // the top line, in the middle
        if (cuts) ui_build_shortcuts(s.sc_map.at);   // [shortcuts] left, in the middle
        if (car) ui_build_car(s.hud_inputs, s.hud_delta);   // [carhud] bottom right, top centre
        if (laps) ui_build_laps(s.hud_sectors, s.hud_fuel);   // [hudlay] top left, bottom left
        if (radar) ui_build_radar(s.radar, radar_on);          // [radar] left, right, bottom or top middle, or the player's own place
        if (pass) ui_build_passcard();               // [passcard] right, above the middle
        if (chat) ui_build_chat(chat_now);           // [chat] right, in the middle
        if (calls) ui_build_calls();                 // [spotter] [engineer] the edges; right, under the middle
        if (drift) ui_build_drift();                 // [drift] top centre, under the lap time difference
        if (party) ui_build_party();                 // left, above the middle
        if (song) ui_build_song(race);               // [song] bottom left
        if (hint > 0.0f) ui_build_hint(hint);        // bottom right
        if (photo) ui_build_photo();                 // [photo] bottom middle
    }
    ImGui::Render();
    if (ui.open != s.was_open) {
        s.was_open = ui.open;
        bool letters = false;
        for (const ImTextureData* t : ImGui::GetPlatformIO().Textures) letters = letters || t->Status != ImTextureStatus_OK;
        if (ui.open) fprintf(stderr, "[menu] its first picture took %.1f ms%s\n", ms_since(began), letters ? ", with new letters" : "");
    }
    return FRAME_NEW;
}

}  // namespace

// ---- shared with gt5_menu_ui.cpp ----------------------------------------------------------------------

double now_s()
{
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return s.qpf.QuadPart ? (double)t.QuadPart / (double)s.qpf.QuadPart : 0.0;
}
ImFont* strong_font() { return s.strong; }
void request_close() { InterlockedExchange(&s.toggle_req, ui.open ? 1 : 0); }

// [win] "Quit the game?": asked over the game or the menu; Yes posts GT5_MENU_QUIT_MSG to the window
// (rsx_null_backend.c ends the game cleanly), No goes back to where the player was.
void quit_ask()
{
    if (!s.inited || ui.quit) return;
    ImGuiIO& io = ImGui::GetIO();
    ui.quit = true;
    ui.quit_focus = 1;                         // on No
    io.ClearInputKeys();
    io.ClearInputMouse();
    ClipCursor(nullptr);
    if (GetCapture() == s.hwnd) ReleaseCapture();
    s.buttons_down = 0;
    update_captured();
    PostMessageW(s.hwnd, WM_SETCURSOR, (WPARAM)s.hwnd, MAKELPARAM(HTCLIENT, WM_MOUSEMOVE));
    if (!ui.ask) fprintf(stderr, "[menu] quit? asked\n");
}
void quit_answer(bool yes)
{
    if (!ui.quit) return;
    if (ui.ask) { ask_answer(yes ? PS3_ASK_YES : PS3_ASK_NO); return; }
    fprintf(stderr, "[menu] quit? %s\n", yes ? "yes" : "no");
    if (yes) PostMessageW(s.hwnd, GT5_MENU_QUIT_MSG, 0, 0);
    quit_close();
}
void ask_answer(int button)
{
    const unsigned id = ui.ask;
    if (!id) return;
    ui.ask = 0;
    quit_close();
    ps3_ask_reply(id, button);
}
void quit_close()
{
    ImGuiIO& io = ImGui::GetIO();
    ui.quit = false;
    if (!ui.open) io.ClearInputKeys();         // (the menu under it knows that the key or button of the answer is still down)
    io.ClearInputMouse();
    if (GetCapture() == s.hwnd) ReleaseCapture();
    s.buttons_down = 0;
    if (!ui.open) {
        // back to the game: the key or button that said No must be up before the game reads input again
        s.answer_all = false;
        s.release_until = GetTickCount64() + 150;
        InterlockedExchange(&s.release_wait, 1);
    }
    update_captured();
}
bool pad_connected()
{
    AcquireSRWLockShared(&s.feed_lock);
    const bool c = s.pad.connected && GetTickCount64() - s.pad_at <= 2000;
    ReleaseSRWLockShared(&s.feed_lock);
    return c;
}

int notices_get(char out[][192], int max)
{
    int n = 0;
    const ULONGLONG now = GetTickCount64();
    bool any = false;
    AcquireSRWLockExclusive(&s.notice_lock);
    for (int i = 0; i < GT5_NOTICE_COUNT; i++) {
        State::Notice& nt = s.notice[i];
        if (!nt.on) continue;
        if (!nt.until && nt.ms) nt.until = now + nt.ms;     // its time runs from when it is first shown
        if (nt.until && now >= nt.until) { nt.on = false; continue; }
        any = true;
        if (n < max) snprintf(out[n++], 192, "%s", ui.zh && nt.zh[0] ? nt.zh : nt.en);
    }
    InterlockedExchange(&s.notices_on, any ? 1 : 0);
    ReleaseSRWLockExclusive(&s.notice_lock);
    return n;
}

extern "C" void gt5_menu_shown(unsigned)
{
    const double t = now_s(), d = t - s_times.last;
    const bool first = s_times.last <= 0.0;
    s_times.last = t;
    if (first || d <= 0.0 || d > 1.0) return;         // a load, a pause, a minimized window: no picture's time
    const LONG n = s_times.n;
    s_times.ms[(unsigned)n % TIMES] = (float)(d * 1000.0);
    InterlockedExchange(&s_times.n, n + 1);
}
int times_get(float* ms, int max)
{
    // The writer goes on meanwhile: at worst the oldest one read is a newer one's.
    const unsigned end = (unsigned)InterlockedCompareExchange(&s_times.n, 0, 0), have = end < TIMES ? end : TIMES;
    const int n = (int)have < max ? (int)have : max;
    for (int i = 0; i < n; i++) ms[i] = s_times.ms[(end - (unsigned)n + (unsigned)i) % TIMES];
    return n;
}

bool stats_get(gt5_menu_stats* out)
{
    AcquireSRWLockShared(&s.stats_lock);
    *out = s.stats;
    const bool have = s.have_stats;
    ReleaseSRWLockShared(&s.stats_lock);
    return have;
}
bool wheel_get(gt5_menu_wheel* out)
{
    AcquireSRWLockShared(&s.feed_lock);
    *out = s.wheel;
    ReleaseSRWLockShared(&s.feed_lock);
    return out->connected != 0;
}
void bind_begin(int kind, int row, bool add)
{
    ui.bind = kind;
    ui.bind_row = row;
    ui.bind_add = add;
    ui.bind_t0 = now_s();
    wheel_get(&ui.bind_wheel0);
}
void bind_cancel() { ui.bind = BIND_NONE; }

// ---- what the rows and the counter ask about this PC ------------------------------------------------------

int pc_busy()
{
    static unsigned long long was_all, was_idle;
    unsigned long long all = 0, idle = 0;
#ifdef _WIN32
    FILETIME fi, fk, fu;
    if (!GetSystemTimes(&fi, &fk, &fu)) return -1;
    const auto t = [](const FILETIME& f) { return (unsigned long long)f.dwHighDateTime << 32 | f.dwLowDateTime; };
    idle = t(fi);
    all = t(fk) + t(fu);                          // Windows counts the idle time as the kernel's
#else
    FILE* const f = fopen("/proc/stat", "r");
    if (!f) return -1;
    unsigned long long v[8] = {};
    const int n = fscanf(f, "cpu %llu %llu %llu %llu %llu %llu %llu %llu", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5], &v[6], &v[7]);
    fclose(f);
    if (n < 5) return -1;
    for (const unsigned long long x : v) all += x;
    idle = v[3] + v[4];
#endif
    const unsigned long long d = all - was_all, i = idle - was_idle;
    const bool first = !was_all;
    was_all = all;
    was_idle = idle;
    return first || !d || i > d ? -1 : (int)((d - i) * 100 / d);
}

const char* system_language()
{
    static char code[8];
    if (!code[0]) { ps3_host_language(code, sizeof code); if (!code[0]) snprintf(code, sizeof code, "en"); }
    return code;
}

static std::vector<std::string> s_looks, s_tables, s_huds;
void row_facts_files()
{
    static char names[64][64];
    s_looks.clear(); s_tables.clear(); s_huds.clear();
    for (int i = 0, n = gt5look::list_files(".txt", names, 64); i < n; i++) s_looks.push_back(names[i]);
    for (int i = 0, n = gt5look::list_files(".cube", names, 64); i < n; i++) s_tables.push_back(names[i]);
    for (int i = 0, n = gt5_hudlay_theme_count(); i < n; i++)       // a file's name is its id; the built-in ones have names of their own
        if (!strcmp(gt5_hudlay_theme_id(i), gt5_hudlay_theme_name(i))) s_huds.push_back(gt5_hudlay_theme_id(i));
}

static void screens_look(RowFacts* f)
{
    f->screens.clear();
#ifdef GT5_MENU_IS_SDL
    RowFacts::Screen one;
    one.n = 1;
    one.main = true;
    if (gt5mw::screen_mode(s.hwnd, &one.w, &one.h, &one.hz)) f->screens.push_back(one);
    f->here = one;
#else
    EnumDisplayMonitors(nullptr, nullptr, [](HMONITOR m, HDC, LPRECT, LPARAM lp) -> BOOL {
        RowFacts* const f = (RowFacts*)lp;
        MONITORINFOEXW mi = {};
        mi.cbSize = sizeof mi;
        DEVMODEW dm = {};
        dm.dmSize = sizeof dm;
        if (!GetMonitorInfoW(m, (MONITORINFO*)&mi) || !EnumDisplaySettingsW(mi.szDevice, ENUM_CURRENT_SETTINGS, &dm)) return TRUE;
        const wchar_t* const d = wcsstr(mi.szDevice, L"DISPLAY");
        RowFacts::Screen one;
        one.n = d ? _wtoi(d + 7) : 0;
        one.w = (int)dm.dmPelsWidth;
        one.h = (int)dm.dmPelsHeight;
        one.hz = (int)dm.dmDisplayFrequency;
        one.main = (mi.dwFlags & MONITORINFOF_PRIMARY) != 0;
        f->screens.push_back(one);
        if (m == MonitorFromWindow(s.hwnd, MONITOR_DEFAULTTONEAREST)) f->here = one;
        return TRUE;
    }, (LPARAM)f);
#endif
}

void (*g_row_facts_also)(RowFacts* f);             // GT5/linux/test_menu_pages.cpp: another PC than this one
void row_facts(RowFacts* f)
{
    static RowFacts at_screens;                    // asking Windows for the screens takes a moment: every two seconds
    static double at = -10.0;
    const double t = now_s();
    if (t - at > 2.0 || t < at) { at = t; screens_look(&at_screens); }
    f->screens = at_screens.screens;
    f->here = at_screens.here;
    f->vulkan = s.vulkan;
#ifdef GT5_MENU_IS_SDL
    f->windows = false;
    f->made = 1;
#else
    f->windows = true;
#ifdef _WIN32
    f->made = s.vulkan ? 1 : rsx_fg_most();
#else
    f->made = 1;                       // Vulkan: one picture between two
#endif
#endif
    gt5_menu_wheel w;
    f->wheel = wheel_get(&w) ? (w.name[0] ? w.name : "Wheel") : "";
    char name[96] = "";
    f->sony = cellPad_name(name, (int)sizeof name) != 0;
    f->xbox = !f->sony && !strcmp(name, "Xbox");
    f->pad = name;
    unsigned mb = 0;
    int shared = 1;
    f->card = rsx_card_known(nullptr, 0, &mb, &shared) ? gt5_auto_rule::class_of(mb, shared != 0) : 2;
    f->in_use.clear();
    for (const char* key : { "LD_RES_TARGET", "LD_SHADOWS", "LD_REFLECTIONS", "LD_ANISO", "PS3_DETAIL_DIST" })
        if (gt5_auto_in_use(key, name, sizeof name)) f->in_use.emplace_back(key, name);
    f->own_lines = rsx_auto_res_lines(rsx_auto_res_most(), rsx_auto_res_top());
    int mph = 0, power = 0;
    f->units.clear();
    if (gt5_units_own(&mph, &power)) {
        char lang[16];
        gt5_setting_stored("PS3_LANG", lang, sizeof lang);
        const char* const l = lang[0] ? lang : system_language();
        const bool ru = !strcmp(l, "ru");                  // its names as settings_text.txt has them
        const char* const ps = !strcmp(l, "fr") ? "ch" : !strcmp(l, "es") || !strcmp(l, "it") || !strncmp(l, "pt", 2) ? "CV" : "PS";
        f->units = std::string(mph ? (ru ? "миль/ч, " : "mph, ") : ru ? "км/ч, " : "km/h, ") + (power == 1 ? "hp" : power == 2 ? (ru ? "кВт" : "kW") : ps);
    }
    f->freecam = gt5_freecam_on() != 0;
    f->autopilot = gt5_autopilot_on() != 0;
    f->language = system_language();
    f->looks = s_looks;
    f->tables = s_tables;
    f->huds = s_huds;
    if (g_row_facts_also) g_row_facts_also(f);
}
void row_session(const char* key, bool on)
{
    if (!strcmp(key, "GT5_FREECAM")) { if (on != (gt5_freecam_on() != 0)) fc_switch(); }
    else if (on != (gt5_autopilot_on() != 0)) ap_switch(on);
}

// ---- shared with the renderers' files (gt5_menu_dx12.cpp, gt5_menu_vk.cpp) ----------------------------
// A renderer starts the menu in this order: core_begin (the window, the picture's size),
// its own objects, core_context (Dear ImGui's context and the first font), its Dear ImGui backend
// (core_context_abort if that fails), core_finish. Each frame core_build_frame, then it draws Dear
// ImGui's draw data. Stopping: core_shutdown_begin, its GPU idle and its backend shut down,
// core_shutdown_end, its own objects. Everything on the window's thread.

void core_begin(HWND hwnd, unsigned w, unsigned h, const char* version, const char* title)
{
    if (!gt5_settings_path()[0]) gt5_settings_init(nullptr);
    s.hwnd = hwnd;
    s.w = w; s.h = h;
    client_refresh();                         // then WM_SIZE and WM_DPICHANGED keep these
    s.dpi = window_dpi();
    QueryPerformanceFrequency(&s.qpf);
    (void)version; (void)title;
}

void core_context()
{
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;                 // nothing of the menu's is written to disk but settings.bat
    io.LogFilename = nullptr;
    io.ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;
    io.BackendPlatformName = "gt5_menu";
    io.Fonts->TexMinWidth = io.Fonts->TexMinHeight = 1024;     // room for every letter at once: growing throws letters out
    fonts_init();
}

void core_context_abort()
{
    ImGui::DestroyContext();
    unmap_font(&s.font_main); unmap_font(&s.font_strong);
    s = State();
}

void core_finish(void (*renderer_new_frame)(), const char* what)
{
    s.new_frame = renderer_new_frame;
    s.vulkan = !strcmp(what, "Vulkan");
    gt5_settings_on_change("GT5_LAUNCH_WINDOW", on_window_setting, nullptr);
    gt5_settings_on_change("PS3_WINDOW_SIZE", on_window_setting, nullptr);
    gt5_settings_on_change("PS3_MONITOR", on_window_setting, nullptr);
    gt5_settings_on_change(nullptr, on_any_setting, nullptr);
    gt5_menu_stats_clear(&s.stats);
    s.inited = true;
    refresh_settings();
    char key[32];
    gt5_setting_str("GT5_MENU_KEY", key, sizeof key);
    fprintf(stderr, "[menu] settings menu ready: %s opens it (%s %ux%u, window %dx%d at %u dpi, settings in %s)\n", key[0] ? key : "F1",
            what, s.w, s.h, s.client_w, s.client_h, s.dpi, gt5_settings_path());
    look_not_here();   // [look] chosen, but this renderer doesn't draw it
}

bool core_inited() { return s.inited; }

// [look]
void core_look_available(bool yes) { s.look_can = yes; if (yes && s.look_on) look_say(); }
bool core_look_ok() { return s.look_can; }
bool core_look(gt5look::Params* out)
{
    if (!s.look_can || !s.look_on) return false;
    if (out) *out = s.look;
    return true;
}
// [shot]
bool core_shot_wanted() { return s.shot_want != 0; }
void core_shot_taken() { InterlockedExchange(&s.shot_want, 0); }
void core_shot_folder_utf8(char* out, size_t n)
{
    gt5_setting_str("GT5_SHOT_DIR", out, n);
    if (!out[0]) snprintf(out, n, "screenshots");
}
#ifndef GT5_MENU_IS_SDL
void core_shot_folder(wchar_t* out, size_t n)
{
    char b[520];
    core_shot_folder_utf8(b, sizeof b);
    if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, b, -1, out, (int)n) &&
        !MultiByteToWideChar(CP_ACP, 0, b, -1, out, (int)n))
        swprintf(out, n, L"screenshots");
}
#endif
void core_shot_no_driver()              // Vulkan: the window's pictures can't be copied
{
    gt5_menu_notice(GT5_NOTICE_HUD, "Screenshots don't work with this graphics driver", "此显卡驱动不支持截图", 4000);
    fprintf(stderr, "[shot] no screenshot: this driver doesn't let the window's pictures be copied\n");
}
void core_shot_done(const char* name)   // any thread
{
    if (name) gt5_menu_notice(GT5_NOTICE_HUD, "Screenshot saved", "截图已保存", 3000);
    else gt5_menu_notice(GT5_NOTICE_HUD, "Screenshot failed", "截图失败", 4000);
}

// [rec] The video recorder (gt5_rec_dx12.cpp): the renderer's file asks whether a recording is wanted or
// under way, takes the wish up, and says what happened. The words below are the one-time log lines that
// prove a recording started and stopped, and the corner notice with them.
#ifndef GT5_MENU_IS_SDL
static void rec_wide_to_utf8(const wchar_t* w, char* out, size_t n)
{
    if (!w || !w[0]) { if (n) out[0] = 0; return; }
    const int k = WideCharToMultiByte(CP_UTF8, 0, w, -1, out, (int)n, nullptr, nullptr);
    if (k <= 0 && n) out[0] = 0;
}
#endif
bool core_rec_wanted() { return s.rec_want != 0; }
void core_rec_taken() { InterlockedExchange(&s.rec_want, 0); }
// The menu itself is never in the video (its picture is taken before the menu is laid over it), but the game's own pause screen
// behind it was: the menu pauses the race. So a recording begins, and goes on, once the game has: 0.7 s after the
// pause went off, as its bar slides out for almost half a second (seen 26 Dec 2026).
bool core_rec_held()
{
    static ULONGLONG since;
    const ULONGLONG now = GetTickCount64();
    if (g_gt5_menu_pause_want || g_gt5_menu_pause_on) since = now;
    return since && now - since < 700;
}
void core_rec_set_on(bool on)
{
    if (on && !s.rec_on) { s.rec_start_tick = GetTickCount64(); s.rec_auto = false; }
    InterlockedExchange(&s.rec_on, on ? 1 : 0);
}
// [campath] The camera path records what it plays (gt5_camera_path.cpp): the record key's wish, on or off, unless
// it is that already or a wish is still waiting.
void rec_switch(bool on) { if ((s.rec_on != 0) != on && !s.rec_want) rec_toggle(false); }
bool rec_is_on() { return s.rec_on != 0; }
#ifndef GT5_MENU_IS_SDL
#ifdef _WIN32
// [autorate] gt5_autorate.cpp: the video's rate while the recorder runs, 0 = it doesn't.
static const int s_rec_told = (g_gt5_rec_fps = [] { return s.rec_on ? core_rec_fps() : 0; }, 0);
#endif
void core_rec_folder(wchar_t* out, size_t n)
{
    char b[520];
    gt5_setting_str("GT5_REC_DIR", b, sizeof b);
    if (!b[0]) snprintf(b, sizeof b, "screenshots\\replays");
    if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, b, -1, out, (int)n) &&
        !MultiByteToWideChar(CP_ACP, 0, b, -1, out, (int)n))
        swprintf(out, n, L"screenshots\\replays");
}
#endif
int core_rec_fps()
{
    const int f = gt5_setting_int("GT5_REC_FPS", 60);
    return f >= 5 && f <= 60 ? f : 60;
}
#ifndef GT5_MENU_IS_SDL
void core_rec_started(const wchar_t* folder, unsigned fps, bool video)
{
    char f[600];
    rec_wide_to_utf8(folder, f, sizeof f);
    char most[80] = "no time limit";
    if (s.rec_max_min > 0) snprintf(most, sizeof most, "it stops by itself after %d minute(s), GT5_REC_MAX_MIN", s.rec_max_min);
    fprintf(stderr, "[rec] recording started: %s (%u pictures a second; %s; %s)\n", f, fps, most,
            video ? "FFmpeg writes the video as it runs"
                  : "PNG pictures, made into a video by GT5\\scripts\\encode_replays.ps1");
    // A fixed first line, so the other languages find it in kRuntimeNotices; under it the key that stops it.
    char en[96], zh[96];
    snprintf(en, sizeof en, s.rec_key[0] ? "Recording\n%s" : "Recording", s.rec_key);
    snprintf(zh, sizeof zh, s.rec_key[0] ? "录像中\n%s" : "录像中", s.rec_key);
    gt5_menu_notice(GT5_NOTICE_HUD, en, zh, 4000);
}
void core_rec_stopped(const wchar_t* folder, unsigned frames, unsigned dropped, unsigned failed, double seconds,
                      bool video)
{
    char f[600];
    rec_wide_to_utf8(folder, f, sizeof f);
    const bool by_limit = s.rec_auto;
    s.rec_auto = false;
    // The counts so far: the recorder's thread finishes the last pictures (and the video's end) after this, and
    // its "[rec] the recording is finished" line has the final ones.
    fprintf(stderr, "[rec] recording stopped%s: %s - %u pictures in %.1f s so far (%u repeats, %u not written)\n",
            by_limit ? " by the time limit" : "", f, frames, seconds, dropped, failed);
    gt5_menu_notice(GT5_NOTICE_HUD, video ? "Video saved" : "Recording saved", video ? "视频已保存" : "录像已保存", 6000);
}
#endif
void core_rec_failed_folder()
{
    fprintf(stderr, "[rec] the recording could not start: its folder can't be made\n");
    gt5_menu_notice(GT5_NOTICE_HUD, "Recording failed", "录像失败", 4000);
}

static volatile LONG s_keep = -1;
bool core_keep()
{
    if (s_keep < 0) { const char* e = getenv("GT5_OVERLAY_KEEP"); s_keep = !(e && *e == '0'); }
    return s_keep != 0;
}

void core_box(unsigned w, unsigned h, int box[4])
{
    const ImDrawData* const dd = ImGui::GetDrawData();
    box[0] = box[1] = 0; box[2] = (int)w; box[3] = (int)h;
    if (!dd || dd->TotalVtxCount > 4000) return;             // the menu itself: all of it, and not worth the walk
    float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
    for (const ImDrawList* const l : dd->CmdLists)
        for (const ImDrawVert& v : l->VtxBuffer) {
            if (v.pos.x < x0) x0 = v.pos.x;
            if (v.pos.x > x1) x1 = v.pos.x;
            if (v.pos.y < y0) y0 = v.pos.y;
            if (v.pos.y > y1) y1 = v.pos.y;
        }
    if (!(x1 >= x0 && y1 >= y0)) { box[2] = box[3] = 0; return; }
    // Whole steps of 32, so it stays where it is while the digits change.
    const float sx = dd->FramebufferScale.x / 32.0f, sy = dd->FramebufferScale.y / 32.0f, most = 1000.0f;
    const auto at = [&](float v, float up) { return (int)floorf(v < 0.0f ? 0.0f : v > most ? most : v) * 32 + (int)up; };
    box[0] = at((x0 - dd->DisplayPos.x - 1.0f) * sx, 0.0f); box[1] = at((y0 - dd->DisplayPos.y - 1.0f) * sy, 0.0f);
    box[2] = at((x1 - dd->DisplayPos.x + 1.0f) * sx, 32.0f); box[3] = at((y1 - dd->DisplayPos.y + 1.0f) * sy, 32.0f);
    if (box[2] > (int)w) box[2] = (int)w;
    if (box[3] > (int)h) box[3] = (int)h;
    if (box[0] >= box[2] || box[1] >= box[3]) box[0] = box[1] = box[2] = box[3] = 0;
}

int core_build_frame(bool held)
{
    // [win] The picture is still coming (gt5_menu_ask_quit). Each renderer calls this only when it has
    // something to draw the menu into (D3D12: its overlay texture; Vulkan: its overlay image).
    const ULONGLONG frame_before = s.last_frame_tick;
    s.last_frame_tick = GetTickCount64();
    // [rec] While the menu is open: a wish waits, and the time limit's clock stands still.
    if (core_rec_held()) {
        s.rec_tick = s.last_frame_tick;
        if (s.rec_on && frame_before) s.rec_start_tick += s.last_frame_tick - frame_before;
    }
    // [shot] The test switch's one picture, and a wish no renderer took: no picture went to the window meanwhile.
    if (!s.shot_test_at) {
        const char* t = getenv("GT5_SHOT_TEST_MS");
        s.shot_test_at = t && atoi(t) > 0 ? s.last_frame_tick + (ULONGLONG)atoi(t) : ~0ULL;
    } else if (s.shot_test_at != ~0ULL && s.last_frame_tick >= s.shot_test_at) {
        s.shot_test_at = ~0ULL;
        shot_ask();
    }
    if (s.shot_want && s.last_frame_tick - s.shot_tick > 1500) {
        InterlockedExchange(&s.shot_want, 0);
        fprintf(stderr, "[shot] no screenshot: no picture went to the window\n");
    }
    // [rec] A switch no renderer took: Linux has no recorder, or Vulkan's driver doesn't let the window's pictures be copied. And the time limit, when there is one: a
    // recording that runs past GT5_REC_MAX_MIN stops by itself (its next picture takes the stop up).
    if (s.rec_want && !s.rec_on && s.last_frame_tick - s.rec_tick > 1500) {
        InterlockedExchange(&s.rec_want, 0);
#ifdef GT5_MENU_IS_SDL
        gt5_menu_notice(GT5_NOTICE_HUD, "Video recording only works on Windows", "录像仅限 Windows", 4000);
#else
        gt5_menu_notice(GT5_NOTICE_HUD, "Video recording doesn't work with this graphics driver", "此显卡驱动不支持录像", 4000);
#endif
        fprintf(stderr, "[rec] no video: the window's pictures can't be had here\n");
    }
    if (s.rec_on && s.rec_max_min > 0 && s.rec_start_tick &&
        GetTickCount64() - s.rec_start_tick > (ULONGLONG)s.rec_max_min * 60000ull)
        rec_toggle(true);
    return build_frame(held);
}

void core_set_size(unsigned w, unsigned h)
{
    s.w = w; s.h = h;
    s.applied_scale = 0.0f;
}

void core_shutdown_begin()
{
    s.inited = false;
    InterlockedExchange(&g_gt5_menu_captured, 0);
    InterlockedExchange(&g_gt5_menu_pause_want, 0);
    if (gt5_settings_dirty()) gt5_settings_save();
}

void core_shutdown_end()
{
    ImGui::DestroyContext();
    unmap_font(&s.font_main); unmap_font(&s.font_strong); unmap_font(&s.font_sym); unmap_font(&s.font_cjk); unmap_font(&s.font_kr);
    s = State();
    ui = Ui();
}

}  // namespace gt5m

using namespace gt5m;

// ---- the API ------------------------------------------------------------------------------------------

extern "C" int gt5_menu_is_open(void) { return ui.open ? 1 : 0; }

extern "C" int gt5_menu_ask_quit(void)
{
    // [win] Only when the overlay can be seen: the menu is up and frames still come (a stopped picture
    // would hide the question, and the window would never close). [merge] Renderer-neutral: the frame
    // time is taken in core_build_frame, which each renderer reaches only with something to draw into.
    if (!s.inited) return 0;
    if (!s.last_frame_tick || GetTickCount64() - s.last_frame_tick > 1500) return 0;
    if (ui.quit) return 2;
    quit_ask();
    return 1;
}
extern "C" void gt5_menu_set_open(int open) { set_open(open != 0); }

extern "C" int gt5_menu_wndproc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp, LRESULT* result)
{
    if (!s.inited || hwnd != s.hwnd) return 0;
    ImGuiIO& io = ImGui::GetIO();
    if (result) *result = 0;
    switch (msg) {
    // What the player sees: the menu sizes itself from these (and lets them through).
    case WM_SIZE:
        if (wp != SIZE_MINIMIZED && LOWORD(lp) > 0 && HIWORD(lp) > 0) { s.client_w = LOWORD(lp); s.client_h = HIWORD(lp); }
        return 0;
    case WM_DPICHANGED:                        // the window moved to a monitor with another scaling, or it changed
        if (LOWORD(wp) >= 48) s.dpi = LOWORD(wp);
        return 0;
    case WM_KEYDOWN:
    case WM_SYSKEYDOWN: {
        const bool repeat = (lp & (1L << 30)) != 0;
        // F11 and Alt+Enter: borderless full screen and back, as in most PC games, with the menu open or
        // closed (not while a key is being chosen for a row, and not when F11 is the menu's own key).
        const bool full_key = (msg == WM_KEYDOWN && wp == VK_F11 && s.menu_vk != VK_F11) ||
                              (msg == WM_SYSKEYDOWN && wp == VK_RETURN && (lp & (1L << 29)));
        if (full_key && ui.bind != BIND_KEY_ROW) {
            if (!repeat) {
                static char back[32] = "windowed";      // what to return to: a window, or a maximised one
                char mode[32];
                gt5_setting_stored("GT5_LAUNCH_WINDOW", mode, sizeof mode);
                s.window_by = wp == VK_F11 ? "F11" : "Alt+Enter";   // [win-why] for the log line
                if (!_stricmp(mode, "borderless")) gt5_setting_set("GT5_LAUNCH_WINDOW", back);
                else {
                    snprintf(back, sizeof back, "%s", mode[0] ? mode : "windowed");
                    gt5_setting_set("GT5_LAUNCH_WINDOW", "borderless");
                }
                s.window_by = nullptr;
                s.swallow_up_vk = (int)wp;
            }
            return 1;
        }
        // GT5_SHOT_MENU=1, for tests: the screenshot key with the menu open, the menu in the picture (gt5_menu_dx12.cpp).
        static const bool shot_menu = [] { const char* e = getenv("GT5_SHOT_MENU"); return e && atoi(e) > 0; }();
        if (shot_menu && (ui.open || ui.quit) && msg == WM_KEYDOWN && (int)wp == VK_F8) { shot_ask(); s.swallow_up_vk = (int)wp; return 1; }
        if (!ui.open && !ui.quit) {
            refresh_settings();
            if ((int)wp == s.menu_vk && !repeat) { set_open(true); s.swallow_up_vk = (int)wp; return 1; }
            // Windows sends F10 as a system key (WM_SYSKEYDOWN, it would open the window menu): without Alt held
            // it is a plain press of F10 for the keys below. Its release is swallowed with the others, so the
            // window menu never opens.
            const bool plain = msg == WM_KEYDOWN || (msg == WM_SYSKEYDOWN && wp == VK_F10 && !(lp & (1L << 29)));
            // [freecam] its key, and while it is on the keys that fly it
            if (plain && s.freecam_vk && (int)wp == s.freecam_vk) {
                if (!repeat) fc_switch();
                s.swallow_up_vk = (int)wp;
                return 1;
            }
            // [hudoff] its key
            if (plain && s.hud_vk && (int)wp == s.hud_vk) {
                if (!repeat) hud_switch(!gt5_hud_off_now());
                s.swallow_up_vk = (int)wp;
                return 1;
            }
            // [autopilot] its key
            if (plain && s.ap_vk && (int)wp == s.ap_vk) {
                if (!repeat) ap_switch(!gt5_autopilot_on());
                s.swallow_up_vk = (int)wp;
                return 1;
            }
            // [shot] its key
            if (plain && s.shot_vk && (int)wp == s.shot_vk) {
                if (!repeat && !photo_take_key()) shot_ask();   // [photo] Photo Mode's panel takes it for its photo
                s.swallow_up_vk = (int)wp;
                return 1;
            }
            // [rec] its key
            if (plain && s.rec_vk && (int)wp == s.rec_vk) {
                if (!repeat) rec_toggle(false);
                s.swallow_up_vk = (int)wp;
                return 1;
            }
            // [musicnext] its key: the next song of your own music (in a race too; a notice while the game's own
            // music plays). Only reaches here with the window in front and the menu closed.
            if (plain && s.music_vk && (int)wp == s.music_vk) {
                if (!repeat) song_key(GetKeyState(VK_SHIFT) < 0);
                s.swallow_up_vk = (int)wp;
                return 1;
            }
            if (plain && s.radar_vk && (int)wp == s.radar_vk) {           // [radarkey]
                if (!repeat) radar_switch();
                s.swallow_up_vk = (int)wp;
                return 1;
            }
            if (plain && s.spotter_vk && (int)wp == s.spotter_vk) {
                if (!repeat) spotter_switch();
                s.swallow_up_vk = (int)wp;
                return 1;
            }
            // [flow] Ctrl with Page Up / Page Down: the player's nonstop music louder and quieter.
            if (msg == WM_KEYDOWN && (wp == VK_PRIOR || wp == VK_NEXT) && GetKeyState(VK_CONTROL) < 0 && music_host_nonstop()) {
                int v = gt5_setting_int("GT5_MUSIC_NONSTOP_VOLUME", 70) + (wp == VK_PRIOR ? 5 : -5);
                v = v < 0 ? 0 : v > 100 ? 100 : v;
                gt5_setting_set_int("GT5_MUSIC_NONSTOP_VOLUME", v);
                ui_song_volume();                    // on the song's card
                s.swallow_up_vk = (int)wp;
                return 1;
            }
            if (plain && s.musicprev_vk && (int)wp == s.musicprev_vk) {   // [musicprev]
                if (!repeat) song_key(true);
                s.swallow_up_vk = (int)wp;
                return 1;
            }
            if (msg == WM_KEYDOWN && gt5_freecam_on()) {
                // [photo] [campath] Photo Mode's keys and the camera path's, before the ones that fly the camera
                if (photo_key((unsigned)wp, repeat) || campath_key((unsigned)wp, repeat, GetKeyState(VK_SHIFT) < 0)) {
                    s.swallow_up_vk = (int)wp;
                    return 1;
                }
                if (const unsigned bit = fc_key_bit(wp)) { s.fc_keys |= bit; gt5_freecam_keys(s.fc_keys); return 1; }
                if (wp == VK_ADD || wp == VK_OEM_PLUS) { gt5_freecam_wheel(1); return 1; }
                if (wp == VK_SUBTRACT || wp == VK_OEM_MINUS) { gt5_freecam_wheel(-1); return 1; }
                if (wp == 'R') { if (!repeat) gt5_freecam_reset(); return 1; }
                if (wp == 'F') { if (!repeat) fc_follow(); return 1; }
            }
            return 0;
        }
        ui.keyboard_last = true;
        ui.pad_last = false;
        if (!repeat) answer_with((int)wp, false, 0);   // [quickback] if this one closes the menu, the game waits for its release
        if (ui.quit) {                         // [win] the quit question has the keys (Esc is its No)
            if (msg == WM_SYSKEYDOWN && wp == VK_F4) return 0;        // Alt+F4 again: the window's (it quits)
            if ((int)wp == s.menu_vk) return 1;
            mods_event(io);
            const ImGuiKey k = vk_to_key(wp, lp);
            if (k != ImGuiKey_None) io.AddKeyEvent(k, true);
            return 1;
        }
        if (ui.bind == BIND_KEY_ROW) {
            // The next key is the one being chosen: it never reaches the menu's own navigation.
            if (!repeat) {
                s.swallow_up_vk = (int)wp;
                if (wp == VK_ESCAPE) ui_key_taken(nullptr);
                // The menu's own key and F11 (full screen) are never a game button's key.
                else if ((int)wp != s.menu_vk && wp != VK_F11) {
                    const char* name = gt5_kb_key_from_vk((int)wp, (long long)lp); if (name) ui_key_taken(name);
                }
            }
            return 1;
        }
        if ((int)wp == s.menu_vk) { if (!repeat) { set_open(false); s.swallow_up_vk = (int)wp; } return 1; }
        if (msg == WM_SYSKEYDOWN && wp == VK_F4) return 0;            // Alt+F4 stays the window's
        mods_event(io);
        const ImGuiKey k = vk_to_key(wp, lp);
        if (k != ImGuiKey_None) io.AddKeyEvent(k, true);
        return 1;
    }
    case WM_KEYUP:
    case WM_SYSKEYUP: {
        if (s.swallow_up_vk && (int)wp == s.swallow_up_vk) { s.swallow_up_vk = 0; return 1; }
        if (!ui.open && !ui.quit) {
            // [freecam] a flying key let go (also once it is off: nothing stays held for next time)
            if (const unsigned bit = fc_key_bit(wp)) {
                const bool had = (s.fc_keys & bit) != 0;
                s.fc_keys &= ~bit;
                gt5_freecam_keys(s.fc_keys);
                if (had && gt5_freecam_on()) return 1;
            }
            return 0;
        }
        mods_event(io);
        const ImGuiKey k = vk_to_key(wp, lp);
        if (k != ImGuiKey_None) io.AddKeyEvent(k, false);
        return 1;
    }
    case WM_CHAR:
    case WM_SYSCHAR:
    case WM_DEADCHAR:
        return ui.open || ui.quit || s.swallow_up_vk ? 1 : 0;
    case WM_SYSCOMMAND:
        return (ui.open || ui.quit) && (wp & 0xFFF0) == SC_KEYMENU ? 1 : 0;        // Alt alone doesn't open the window menu
    case WM_MOUSEMOVE:
        if (!ui.open && !ui.quit) {
            if (gt5_freecam_on()) { fc_mouse_move(lp); return 1; }   // [freecam] the mouse looks
            return 0;
        }
        mouse_pos_event(io, lp);
        return 1;
    case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK:
    case WM_RBUTTONDOWN: case WM_RBUTTONDBLCLK:
    case WM_MBUTTONDOWN: case WM_MBUTTONDBLCLK:
    case WM_XBUTTONDOWN: case WM_XBUTTONDBLCLK: {
        if (!ui.open && !ui.quit) {
            // [freecam] the middle button: the zoom and the horizon back
            if (gt5_freecam_on() && (msg == WM_MBUTTONDOWN || msg == WM_MBUTTONDBLCLK)) { gt5_freecam_reset(); return 1; }
            return 0;
        }
        answer_with(0, true, 0);               // [quickback]
        if ((msg == WM_XBUTTONDOWN || msg == WM_XBUTTONDBLCLK) && ui.bind == BIND_KEY_ROW) {
            ui_key_taken(GET_XBUTTON_WPARAM(wp) == XBUTTON1 ? "Mouse4" : "Mouse5");
            if (result) *result = TRUE;
            return 1;
        }
        const int button = (msg == WM_LBUTTONDOWN || msg == WM_LBUTTONDBLCLK) ? 0 :
                           (msg == WM_RBUTTONDOWN || msg == WM_RBUTTONDBLCLK) ? 1 :
                           (msg == WM_MBUTTONDOWN || msg == WM_MBUTTONDBLCLK) ? 2 : -1;
        if (button >= 0) {
            if (s.buttons_down++ == 0) SetCapture(hwnd);
            mouse_pos_event(io, lp);
            io.AddMouseButtonEvent(button, true);
        }
        return 1;
    }
    case WM_LBUTTONUP: case WM_RBUTTONUP: case WM_MBUTTONUP: case WM_XBUTTONUP: {
        if (!ui.open && !ui.quit) return 0;
        const int button = msg == WM_LBUTTONUP ? 0 : msg == WM_RBUTTONUP ? 1 : msg == WM_MBUTTONUP ? 2 : -1;
        if (button >= 0) {
            if (s.buttons_down > 0 && --s.buttons_down == 0 && GetCapture() == hwnd) ReleaseCapture();
            io.AddMouseButtonEvent(button, false);
        }
        return 1;
    }
    case WM_MOUSEWHEEL:
        if (!ui.open && !ui.quit) {
            if (gt5_freecam_on()) {                                   // [freecam] the wheel zooms
                static int rest;
                rest += GET_WHEEL_DELTA_WPARAM(wp);
                const int notches = rest / WHEEL_DELTA;
                rest -= notches * WHEEL_DELTA;
                if (notches) gt5_freecam_wheel(notches);
                return 1;
            }
            return 0;
        }
        io.AddMouseWheelEvent(0.0f, (float)GET_WHEEL_DELTA_WPARAM(wp) / (float)WHEEL_DELTA);
        ui.keyboard_last = ui.pad_last = false;
        return 1;
    case WM_SETCURSOR:
        // The arrow over the picture while the menu is open, whatever hid it for the game.
        if ((ui.open || ui.quit) && LOWORD(lp) == HTCLIENT) { cursor_set(true); if (result) *result = TRUE; return 1; }
        // [freecam] no cursor over the picture while the mouse looks
        if (!ui.open && !ui.quit && LOWORD(lp) == HTCLIENT && gt5_freecam_on() && fc_in_front()) { cursor_set(false); if (result) *result = TRUE; return 1; }
        // [curhide] #185: none either once it has stood still for GT5_CURSOR_HIDE seconds (cursor_frame sends the
        // message that says so); a move brings it back at once, a click alone doesn't.
        if (!ui.open && !ui.quit && LOWORD(lp) == HTCLIENT && s.cursor_idle_ms) {
            POINT pt;
            const ULONGLONG now = GetTickCount64();
            if (GetCursorPos(&pt) && (!s.cur_have || pt.x != s.cur_pt.x || pt.y != s.cur_pt.y)) { s.cur_pt = pt; s.cur_move_ms = now; s.cur_have = true; InterlockedExchange(&s.cur_moved, 1); }
            if (s.cur_have && now - s.cur_move_ms >= s.cursor_idle_ms) { cursor_set(false); if (result) *result = TRUE; return 1; }
        }
        return 0;
    case WM_KILLFOCUS:
        if (ui.open || ui.quit) { io.AddFocusEvent(false); s.buttons_down = 0; }
        // [freecam] keys let go elsewhere never come back here as key-ups
        s.fc_keys = 0;
        gt5_freecam_keys(0);
        s.fc_mouse_fresh = true;
        fc_clip(false);
        return 0;
    case WM_SETFOCUS:
        if (ui.open || ui.quit) io.AddFocusEvent(true);
        return 0;
    default:
        return 0;
    }
}

// [shortcuts] The controllers' buttons, before the game has them: which it doesn't get, and which it gets besides. cellPad.c, each
// time it has read them.
extern "C" void gt5_menu_shortcuts(int port, unsigned short buttons, unsigned short* hide, unsigned short* press)
{
    *hide = *press = 0;
    if (port < 0 || port >= 8) return;
    AcquireSRWLockExclusive(&s.feed_lock);
    const bool can = s.inited && !ui.open && !ui.quit && !s.release_wait && !(s.chord_hold && !(s.chord_mask & SC_SELECT)) && !g_pad_intercept;
    const ShortcutStep r = shortcut_step(s.sc_hand[port], s.sc_map, buttons, GetTickCount64(), can);
    s.sc_hide[port] = r.hide;
    s.sc_press[port] = r.press;
    s.sc_lists = (s.sc_lists & ~(1u << port)) | (r.list && !(buttons & SC_START) ? 1u << port : 0u);
    InterlockedExchange(&s.sc_list, s.sc_lists ? 1 : 0);
    ReleaseSRWLockExclusive(&s.feed_lock);
    if (r.act) InterlockedExchange(&s.sc_act, r.act);
    *hide = r.hide;
    *press = r.press;
}

extern "C" void gt5_menu_feed_pad(const gt5_menu_pad* pad)
{
    if (!pad) return;
    const ULONGLONG now = GetTickCount64();
    AcquireSRWLockExclusive(&s.feed_lock);
    s.pad = *pad;
    s.pad_at = now;
    // The buttons that open and close the menu, held together for half a second. The game is shut out
    // from the moment both are down, so it never sees the pair (it has seen the first of the two).
    const unsigned short mask = s.chord_mask;
    const bool down = s.inited && mask && pad->connected && (pad->buttons & mask) == mask;
    if (down) {
        if (!s.chord_t0) { s.chord_t0 = now; s.chord_fired = false; InterlockedExchange(&s.chord_hold, 1); }
        else if (!s.chord_fired && now - s.chord_t0 >= 500) { s.chord_fired = true; InterlockedExchange(&s.toggle_req, 1); }
    } else if (s.chord_t0) {
        s.chord_t0 = 0;
        InterlockedExchange(&s.chord_hold, 0);
        // let go: if the menu didn't open, the game gets the controller back once the buttons are up
        if (!ui.open) { s.answer_all = false; answer_with(0, false, mask); s.release_until = now + 100; InterlockedExchange(&s.release_wait, 1); }
    }
    if (ui.open || ui.quit) { if (const unsigned short fresh = (unsigned short)(pad->buttons & ~s.pad_was)) answer_with(0, false, fresh); }   // [quickback]
    s.pad_was = pad->buttons;
    if (s.release_wait && !down && input_back(pad->buttons, now)) InterlockedExchange(&s.release_wait, 0);
    // [guide] GT5_MENU_PAD=guide: one press of the Xbox button (a PlayStation pad's PS button) opens or closes the
    // menu. The game never sees that button, so nothing needs shutting out.
    const bool guide = s.inited && s.guide_mode && pad->connected && pad->guide;
    if (guide && !s.guide_prev) { answer_with(0, false, 0); InterlockedExchange(&s.toggle_req, 1); }
    s.guide_prev = guide;
    ReleaseSRWLockExclusive(&s.feed_lock);
    // [freecam] the controller flies it (sticks, triggers, L1 / R1 slower / faster, the d-pad zooms, R3 puts
    // the zoom back), but not while the menu has it or the menu's button pair is being held
    const bool fc_pad = pad->connected && !ui.open && !ui.quit && !s.chord_hold;
    unsigned short hide = 0, press = 0;   // [shortcuts]
    for (int i = 0; i < 8; i++) { hide |= s.sc_hide[i]; press |= s.sc_press[i]; }
    const unsigned short got = (unsigned short)((pad->buttons & ~hide) | press);
    gt5_freecam_pad(fc_pad ? 1 : 0, got, pad->lx, pad->ly, pad->rx, pad->ry, pad->l2, pad->r2);
    static unsigned fc_was;            // [ride] Square, which is Photo Mode's while its panel is up
    if (fc_pad && gt5_freecam_on() && !photo_panel_shown() && (got & ~fc_was & (1u << 15))) fc_follow();
    fc_was = got;
    photo_pad(fc_pad, got);   // [photo] Triangle, Cross, Square and Circle, Select in Photo Mode
    update_captured();
}

extern "C" void gt5_menu_notice(int id, const char* en, const char* zh, unsigned ms)
{
    if (id < 0 || id >= GT5_NOTICE_COUNT) return;
    AcquireSRWLockExclusive(&s.notice_lock);
    State::Notice& nt = s.notice[id];
    if (!en || !*en) nt.on = false;
    else {
        snprintf(nt.en, sizeof nt.en, "%s", en);
        snprintf(nt.zh, sizeof nt.zh, "%s", zh ? zh : "");
        nt.ms = ms;
        nt.until = 0;
        nt.on = true;
    }
    bool any = false;
    for (int i = 0; i < GT5_NOTICE_COUNT; i++) any = any || s.notice[i].on;
    InterlockedExchange(&s.notices_on, any ? 1 : 0);
    ReleaseSRWLockExclusive(&s.notice_lock);
}

extern "C" void gt5_menu_feed_wheel(const gt5_menu_wheel* wheel)
{
    if (!wheel) return;
    AcquireSRWLockExclusive(&s.feed_lock);
    s.wheel = *wheel;
    s.wheel.name[sizeof s.wheel.name - 1] = 0;
    ReleaseSRWLockExclusive(&s.feed_lock);
}

extern "C" void gt5_menu_stats_clear(gt5_menu_stats* st)
{
    if (!st) return;
    memset(st, 0, sizeof *st);
    st->game_fps = st->shown_fps = st->drawn_fps = st->made_fps = st->cpu_cores = st->gpu_ms = -1.0f;
    st->draws = st->frame_w = st->frame_h = st->display_hz = -1;
}

extern "C" void gt5_menu_set_stats(const gt5_menu_stats* st)
{
    if (!st) return;
    AcquireSRWLockExclusive(&s.stats_lock);
    s.stats = *st;
    s.stats.gpu_name[sizeof s.stats.gpu_name - 1] = 0;
    s.have_stats = true;
    ReleaseSRWLockExclusive(&s.stats_lock);
}

extern "C" void gt5_menu_test_keep(int on) { s_keep = on; }
extern "C" void gt5_menu_test_goto(int page, int sub)
{
    if (page >= 0 && page < GT5_MENU_PAGES) ui_goto(page, sub);
}
extern "C" int gt5_menu_test_bind_row(int row)
{
    if (ui.sub == SUB_KEYS) { bind_begin(BIND_KEY_ROW, row, false); return 1; }
    if (ui.sub == SUB_WHEEL) { bind_begin(row >= GT5_WHEEL_BUTTONS ? BIND_WHEEL_PEDAL : BIND_WHEEL_BUTTON, row >= GT5_WHEEL_BUTTONS ? row - GT5_WHEEL_BUTTONS : row, false); return 1; }
    return 0;
}
extern "C" int gt5_menu_test_page(void) { return ui.page; }
extern "C" int gt5_menu_test_focus(const char* id)
{
    const ListRow* const r = row_by_id(id);
    if (!r) return 0;
    ui_goto(r->place, SUB_NONE);
    snprintf(ui.focus_key, sizeof ui.focus_key, "%s", id);
    return 1;
}
extern "C" int gt5_menu_test_info_get(gt5_menu_test_info* out)
{
    if (!out || !s.inited || !s.have_frame) return 0;
    memset(out, 0, sizeof *out);
    out->client_w = s.client_w; out->client_h = s.client_h; out->dpi = (int)s.dpi;
    const float across = (float)s.client_w * 9.0f / 16.0f;
    out->text_px = 27.0f * (across < (float)s.client_h ? across : (float)s.client_h) / 1080.0f * ui.size;
    out->density = ImGui::GetIO().DisplayFramebufferScale.y;
    memcpy(out->panel, ui.tv.panel, sizeof out->panel);
    memcpy(out->page, ui.tv.page, sizeof out->page);
    memcpy(out->focus, ui.tv.focus, sizeof out->focus);
    memcpy(out->nav, ui.tv.nav, sizeof out->nav);
    out->cuts = ui.tv.cuts;
    snprintf(out->cut_text, sizeof out->cut_text, "%s", ui.tv.cut_text);
    snprintf(out->focus_key, sizeof out->focus_key, "%s", ui.tv.focus_key);
    return 1;
}
