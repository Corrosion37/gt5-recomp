// test_menu_stubs.h - the parts of the game the in-game menu's pages ask, for test_menu_sdl.cpp: everything is found, so
// every row shows; nobody drives.
#include "gt5_telemetry.h"
#include "gt5_passcard.h"
#include "gt5_ghostrace.h"
#include "gt5_party.h"
#include "gt5_chat.h"
#include "gt5_courselive.h"
static Gt5ChatShow s_chat;         // [chat] phase 0: nothing
static int s_driving;              // [passcard] the test says when
static int s_on_screen = 1;       // ... and whether the race display is there
static Gt5PassCard s_card;
static int s_pad_kind = 3;         // what was pressed last: 1 keys, 2 an Xbox controller, 3 a PlayStation one
static int s_card_busy;            // the graphics card, percent; 0 = it doesn't say
YES(gt5_autopilot_found) NO(gt5_autopilot_lan) NO(gt5_autopilot_on) YES(gt5_bspeclight_found) YES(gt5_car_detail_found)
YES(gt5_cardirt_found) YES(gt5_fineglass_found) YES(gt5_headlamps_power_found) YES(gt5_car_shadow_rough_found) YES(gt5_carshadow_found) YES(gt5_chasecam_found) YES(gt5_chaseswing_found) YES(gt5_hardmode_found) YES(gt5_hardcore_found) YES(gt5_headlamps_found) YES(gt5_stdcockpit_found) YES(gt5_cockpit_steady_found)
YES(gt5_room_found) YES(gt5_splitbots_found) YES(gt5_pspcars_found) YES(gt5_freecam_found) NO(gt5_freecam_on) NO(gt5_freecam_state) YES(gt5_governor_found) YES(gt5_idlerate_menu_found)
YES(gt5_interior_found) YES(gt5_menufill_found) YES(gt5_mirror_found) YES(gt5_orbit_found) YES(gt5_outside_fov_found)
NO(rsx_auto_res_now) YES(gt5_sunglare_found) YES(gt5_logos_found) YES(gt5_endurance_found) YES(gt5_engineer_found) YES(gt5_bumps_found) YES(gt5_rain_found) YES(gt5_units_found) YES(gt5_vibration_found) YES(gt5_world_detail_found) NO(ps3_display_wide)
static party::View s_party;        // a party game goes on when its time is set
int gt5_party_view(party::View* out) { *out = s_party; return s_party.at > 0.0; }
bool gt5_courselive_sheet(Gt5RoadSheet* o) { *o = Gt5RoadSheet(); return false; }      // [road] no road changes here
extern "C" {
int gt5_party_wanted(void) { return s_party.at > 0.0; }
int gt5_party_blind(void) { return 0; }
int gt5_car_passes_found(void) { return 3; }
int gt5_envshadow_found(void) { return 31; }
int gt5_hud_found(void) { return 7; }
int gt5_skip_found(void) { return 3; }
int gt5_world_shadow_found(void) { return 7; }
uint32_t gt5_hud_pieces_reach(void) { return ~0u; }
int gt5_autopilot_set(int) { return 0; }
int gt5_freecam_set(int) { return 0; }
void gt5_freecam_keys(unsigned) {}
void gt5_freecam_mouse(int, int) {}
void gt5_freecam_wheel(int) {}
void gt5_freecam_reset(void) {}
int gt5_freecam_follow(int) { return 0; }
void gt5_freecam_pad(int, unsigned, int, int, int, int, int, int) {}
int gt5_music_next_song(void) { return 0; }
int gt5_music_prev_song(void) { return 0; }
int music_host_song(char*, int, char*, int, unsigned*) { return 0; }      // [song] no music of the player's own
unsigned gt5_race_course(void) { return 0; }
int music_host_nonstop(void) { return 0; }
int music_host_nonstop_live(void) { return 0; }
int music_host_levels(float*, int) { return 0; }
int gt5_menu_status_row(float*, float*) { return 0; }
int gt5_menu_loading(float*) { return 0; }
int gt5_replay_panel(float*, float*) { return 0; }
float gt5_race_gauges(void) { return 1.0f; }
int gt5_spotter_light(float*, float*) { return 0; }
int gt5_engineer_card(char*, size_t, float*, float*, int*) { return 0; }
int gt5_telemetry_found(void) { return 1; }
int gt5_telemetry_race_found(void) { return 1; }
int gt5_car_state_fresh(void) { return s_driving; }
int gt5_race_shown(void) { return s_on_screen; }
int gt5_hud_on_screen(void) { return s_on_screen; }
int gt5_car_state_read(Gt5CarState*) { return 0; }
void gt5_telemetry_steer_hint(float) {}
void gt5_telemetry_frame(void) {}
int gt5_radar_found(void) { return 1; }
int gt5_showcar_found(void) { return 1; }
int gt5_passcard_found(void) { return 1; }
int gt5_passcard_rows_found(void) { return 1; }
int gt5_passcard_beyond_latin(void) { return s_card.name[0] && passcard::beyond_latin(s_card.name); }
int gt5_passcard_read(Gt5PassCard* out) { if (s_card.alpha <= 0.0f) return 0; *out = s_card; return 1; }
int gt5_chat_read(Gt5ChatShow* out) { if (!s_chat.phase) return 0; *out = s_chat; return 1; }
int gt5_radar_read(Gt5Radar*, float) { return 0; }
int gt5_ghostrace_wanted(void) { return 0; }                              // [ghosts] test_ghostrace.cpp has them
int gt5_ghostrace_beyond_latin(void) { return 0; }
int gt5_ghostrace_read(Gt5GhostPicture*) { return 0; }
int gt5_radar_world(Gt5RadarWorld*) { return 0; }
const char* inl_profile_in_use(int) { return ""; }
float ps3_display_aspect(void) { return 16.0f / 9.0f; }
int rsx_auto_res_own(void) { return 1080; }
int rsx_auto_res_most(void) { return 2160; }
int rsx_auto_res_top(void) { return 0; }
long long ps3_savedata_since_ms(void) { return -1; }
int s_race_pause = -1;
int cellPad_race_pause_state(void) { return s_race_pause; }
int rsx_replay_on(void) { return 0; }
long long s_view_age = -1;
long long gt5_race_view_age_ms(void) { return s_view_age; }
volatile int g_pad_intercept;                                            // cellPad.c: no system dialog
volatile long g_rsx_cover, g_rsx_cover_steps;                            // rsx_cover.h
volatile long long g_rsx_steps_ms;
unsigned long long cellPad_now_ms(void) { return 0; }
void (*g_rsx_cover_take)(const unsigned char*, unsigned, unsigned, unsigned, unsigned, unsigned);
double ps3_display_picture_shape(unsigned w, unsigned h) { return (double)w / h; }
int gt5_auto_in_use(const char*, char*, size_t) { return 0; }
int gt5_units_own(int*, int*) { return 0; }
int cellPad_name(char* buf, int cap) { snprintf(buf, (size_t)cap, "DualSense"); return 1; }
int cellPad_symbol_device(void) { return s_pad_kind; }
int rsx_card_known(char*, size_t, unsigned* own_mb, int* shared) { *own_mb = 16000; *shared = 0; return 1; }
void rsx_card_time_read(unsigned long long* us, unsigned* pictures)     // as busy as the test says
{
    static unsigned long long at;
    static unsigned n;
    static Uint32 was = SDL_GetTicks();
    const Uint32 t = SDL_GetTicks();
    at += (unsigned long long)(t - was) * 10u * (unsigned)s_card_busy;
    was = t;
    n += s_card_busy != 0;
    *us = at;
    *pictures = n;
}
void ps3_host_language(char* out, size_t n) { snprintf(out, n, "en"); }
}
