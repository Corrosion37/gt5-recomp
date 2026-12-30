// gt5_menu_internal.h - shared between gt5_menu.cpp (window, input, sizes), gt5_menu_ui.cpp (what is
// on screen) and the renderers' files (gt5_menu_dx12.cpp, gt5_menu_vk.cpp). Not part of the menu's API.
#pragma once

#include "ps3_ask.h"      // ps3recomp runtime/settings [ask]
#include "gt5_menu_win.h"   // <windows.h> and <d3d12.h>, or their few names over SDL2 (Linux)

#include "imgui.h"
#include "gt5_binds.h"
#include "gt5_shortcuts.h"
extern "C" int gt5_headlamps_power_found(void);   // gt5_headlamps.cpp: this version's lamps can be made stronger
extern "C" volatile int g_pad_intercept;           // cellPad.c: a system dialog has the input
#include "gt5_menu.h"
#include "gt5_settings.h"
#include "gt5_look_dx12.h"

struct gt5_lang_table;   // gt5_lang_data.h

struct Gt5ChatShow;                          // ../gt5_chat.h

namespace gt5m {

enum Sub { SUB_NONE = 0, SUB_KEYS = 1, SUB_WHEEL = 2, SUB_HUD = 3 };   // over the four pages: the key map, the wheel map, the HUD's parts
enum BindKind { BIND_NONE = 0, BIND_KEY_ROW, BIND_WHEEL_BUTTON, BIND_WHEEL_PEDAL };

// What the pad did this frame, beyond the keys Dear ImGui has a name for here.
struct PadEdges {
    bool square = false, triangle = false, start = false, l2 = false, r2 = false;   // pressed now
    float ry = 0.0f;          // right stick, -1 up .. +1 down, past its dead zone
    float rx = 0.0f;          // right stick, -1 left .. +1 right ([hudlay] moves a piece on the Race display screen)
    bool fast = false;        // L2 or R2 held: bigger steps
};

struct Ui {
    bool open = false;
    bool quit = false;              // [win] "Quit the game?" is asking (over the game, or over the menu)
    int  quit_focus = -1;           // ... put the focus on this button (0, 1), -1 = leave it
    unsigned ask = 0;               // [ask] `quit` is a message of the PS3's system instead (ps3_ask.h): its number
    ps3_ask ask_q = {};             // ... what it says
    unsigned long long ask_at = 0;  // ... and since when (GetTickCount64)
    double hint_until = 0;          // [win] the first-start hint shows until then (now_s())
    int  page = 0;                  // gt5_menu_rows.h Place
    int  sub = SUB_NONE;
    bool sub_view_new = false;      // that list starts at its top
    char focus_key[64] = "";        // go to this row of the page (its id)
    bool shot_after = false;        // a screenshot, once the menu has closed
    bool keyboard_last = true;      // the last input was keys or the pad (not the mouse)
    bool pad_last = false;          // ... the pad
    bool zh = false;
    const gt5_lang_table* lang = nullptr;   // a translation of the English texts (Spanish, ...), or none
    float scale = 1.0f;             // what lies over a race: 1 = 100 % scaling, normal size
    float size = 1.0f;              // GT5_MENU_SCALE: the menu's and the counter's own size
    // waiting for a key or a wheel button
    int  bind = BIND_NONE;
    int  bind_row = 0;
    bool bind_add = false;
    gt5_menu_wheel bind_wheel0;     // the wheel when the wait began
    double bind_t0 = 0;
    // maps being edited
    gt5_keymap keys;
    gt5_wheelmap wheel;
    // what the last frame laid out, in the window's pixels (gt5_menu_test_info_get)
    struct {
        float panel[4], page[4], focus[4], nav[GT5_MENU_PAGES][4];
        int   cuts;
        char  cut_text[128];
        char  focus_key[64];
    } tv = {};
};

extern Ui ui;

// gt5_menu.cpp
double       now_s();
const char*  system_language();              // the PC's, as PS3_LANG names it, "en" when the game hasn't it
bool         stats_get(gt5_menu_stats* out);
int          times_get(float* ms, int max);  // [ftimes] the last pictures' times, oldest first
int          pc_busy();                      // how busy the PC's processor was since the last call, percent; -1 = not known
ImFont*      strong_font();                  // the heavier of the menu's two
bool         wheel_get(gt5_menu_wheel* out);
void         bind_begin(int kind, int row, bool add);
void         bind_cancel();
void         request_close();
void         quit_ask();                     // [win] Square or Q in the menu
void         quit_answer(bool yes);          // [win] the quit question's Yes or No
void         quit_close();                   // ... the question goes away, the keys back to the game or the menu
void         ask_answer(int button);         // [ask] PS3_ASK_YES (also OK), _NO, _ESCAPE
bool         pad_connected();                // [win] a controller is there (for the hint's words)
int          notices_get(char out[][192], int max);   // the notices to show now, in the menu's language
void         shot_ask();                     // [shot] a screenshot of the next picture
struct RowFacts;
void         row_facts(RowFacts* f);         // gt5_menu_rows.h
void         row_facts_files();              // ... the player's files are looked for again (the menu opens)

// gt5_menu.cpp, for the renderers' files. Starting: core_begin (the window, the size of the picture the
// menu is drawn into), the renderer's own objects, core_context (Dear ImGui's
// context and the first font), the renderer's Dear ImGui backend (core_context_abort when it fails),
// core_finish. A frame: core_build_frame (FRAME_NONE: nothing to show; called only when the renderer has
// something to draw the menu into: it also tells the quit question the picture still comes), then the renderer draws
// ImGui::GetDrawData(). FRAME_SAME: what was drawn last is what is to be shown, nothing was built. That is the answer only when
// `held` says that the renderer still has it. Stopping: core_shutdown_begin, the renderer's GPU idle and its backend shut down,
// core_shutdown_end, the renderer's own objects. All on the window's thread.
void         core_begin(HWND hwnd, unsigned w, unsigned h, const char* version, const char* title);
void         core_context();
void         core_context_abort();
void         core_finish(void (*renderer_new_frame)(), const char* what);   // what: "frame", "swap chain" (the log line)
bool         core_inited();
enum { FRAME_NONE, FRAME_NEW, FRAME_SAME };
int          core_build_frame(bool held);
bool         core_keep();                    // GT5_OVERLAY_KEEP: what lies over the picture is drawn only when it changed (0: each time)
void         core_box(unsigned w, unsigned h, int box[4]);   // what ImGui::GetDrawData() covers of a picture of w x h: left, top, right, bottom
void         core_set_size(unsigned w, unsigned h);   // the picture the menu is drawn into has a new size
void         core_shutdown_begin();
void         core_shutdown_end();
// [look] The colour look (gt5_look_dx12.cpp, Direct3D 12): the renderer says whether it can draw one (its
// rows show only then) and asks each frame for the numbers (false: no look chosen).
void         core_look_available(bool yes);
bool         core_look_ok();
bool         core_look(gt5look::Params* out);
// [shot] The screenshot key (gt5_shot_dx12.cpp, gt5_shot_vk.cpp): the renderer asks each frame whether a picture is
// wanted, says that it has taken the wish up, and afterwards how it went (the file's name, or NULL; any thread).
bool         core_shot_wanted();
void         core_shot_taken();
void         core_shot_folder(wchar_t* out, size_t n);   // GT5_SHOT_DIR, or "screenshots"
void         core_shot_folder_utf8(char* out, size_t n);
void         core_shot_done(const char* name);
void         core_shot_no_driver();                  // Vulkan: the driver doesn't let the window's pictures be copied
// [rec] The video recorder (gt5_rec_dx12.cpp, Direct3D 12): the renderer asks each frame whether a recording
// is wanted or under way, takes the wish up (its next picture starts or stops the recording), and tells the
// menu's core what happened, which is where the log lines and the notice are (core_rec_started, ...).
bool         core_rec_wanted();
void         core_rec_taken();
bool         core_rec_held();                                 // the menu is open, or the game still stands in the pause made for it
void         core_rec_set_on(bool on);
void         core_rec_folder(wchar_t* out, size_t n);   // GT5_REC_DIR, or "screenshots\replays"
int          core_rec_fps();
void         core_rec_started(const wchar_t* folder, unsigned fps, bool video);
void         core_rec_stopped(const wchar_t* folder, unsigned frames, unsigned dropped, unsigned failed, double seconds,
                              bool video);
void         core_rec_failed_folder();

// gt5_menu_ui.cpp
void         ui_opened();
void         ui_closing();                   // what waits to be written is
void         ui_goto(int page, int sub);     // tests
void         ui_build(const PadEdges& pad);  // the menu, between NewFrame and Render
void         ui_build_osd(bool details);     // the FPS counter
bool         ui_osd_same(bool details);      // ... would look as it did when it was laid out last
void         ui_ready();                     // everything the menu can write, laid out once and not shown
void         ui_build_ask(const PadEdges& pad);    // [ask] a message of the PS3's system
void         ui_build_quit(const PadEdges& pad);   // [win] "Quit the game?" (over the game or the menu)
void         ui_build_hint(float alpha);     // [win] the first start's word on which key opens the menu
void         ui_build_notices();  // the notices (gt5_menu_notice), top right, below what is there
void         ui_build_shortcuts(const unsigned char* at);   // [shortcuts] what each button does with Select held (gt5_shortcuts.h)
bool         ui_road_due();                           // [road] gt5_courselive.cpp changes the road: its line over the black picture
void         ui_build_road();
bool         ui_spoken_moves();                       // a card of somebody speaking is due or still coming in
int          lang_column();                  // the menu's language as a column of gt5_menu_rows.h's names
void         ui_build_car(bool inputs, bool delta);   // [carhud] the pedals and steering, the lap time difference
void         ui_build_laps(bool sectors, bool fuel);  // [hudlay] sector times, fuel per lap (gt5_hud_edit_ui.h)
// [radar] How the radar is drawn: the GT5_HUD_RADAR_* settings as gt5_menu.cpp reads them.
struct RadarLook {
    float range_m = 20.0f;     // GT5_HUD_RADAR_RANGE, metres
    float size = 1.0f;         // GT5_HUD_RADAR_SIZE, percent / 100
    int   pos = 0;             // GT5_HUD_RADAR_POS: 0 left, 1 right, 2 bottom middle, 3 top middle, 4 the player's own place
    float x = 50.0f, y = 50.0f;   // the own place: GT5_HUD_RADAR_X and _Y, its middle in percent of the picture's width, height
    int   style = 0;           // GT5_HUD_RADAR_STYLE: 0 round, 1 "cross", 2 "minimal"
    bool  near_only = false;   // GT5_HUD_RADAR=near
};
void         ui_build_radar(const RadarLook& look, bool on);   // [radar] the cars around, from above; on 0: it fades out
bool         ui_calls_due();                          // [spotter] [engineer] a light or a sentence to draw (gt5_spotter_ui.h)
void         ui_build_calls();
bool         ui_radar_fading();                       // still on the picture, a moment after the last one with it on
void         ui_build_passcard();            // [passcard] the car just overtaken, right (gt5_passcard.cpp)
void         ui_build_chat(const ::Gt5ChatShow& c);   // [chat] what the stream's chat votes on, right (gt5_chat.cpp)
const int    kChatHud = 4;                   // chat::HUD
bool         drift_hud_on();                 // [drift] GT5_HUD_DRIFT (gt5_drift_ui.cpp; reads it when the settings change)
void         ui_build_ghosts();              // [ghosts] the ghost laps' cars and their table (gt5_ghostrace_ui.cpp)
bool         drift_placed(float* k, float* alpha);    //         its size and opacity; false: left out (gt5_hud_edit_ui.h, drift_box too)
void         ui_build_drift();               // [drift] drift angle and points, top centre
bool         party_hud_on();                 // GT5_PARTY and a game that goes on (gt5_party_ui.cpp)
void         ui_build_party();               // the party game's panel, left
void         ui_key_taken(const char* key_name);   // a key arrived for the row that waits (NULL = cancelled)
void         ui_apply_style(float scale);
void         ui_set_lang(const char* code);  // en, zh, es, pt-br, fr, it, de, ru, or another of PS3_LANG's; "" = the system's

}  // namespace gt5m
