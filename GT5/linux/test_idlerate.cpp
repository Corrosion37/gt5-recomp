// test_idlerate.cpp - gt5_idlerate.cpp on Linux, without the game: with GT5_BACKGROUND=1 the game is asked to run at
// 30 fps once its window has lost the keyboard (SDL's own note of it) and nobody plays, and back to normal once the
// window has it again; before SDL has started, and with the setting off, nothing is asked. SDL and the game are stood
// in for here. About eight seconds.
// Build: clang++ -std=c++20 -DGT5_FOCUS_SDL -I../src -I<SDL2's include> test_idlerate.cpp. Exit 0 = all right.
#define SDL_MAIN_HANDLED
#include "gt5_idlerate.cpp"

static std::atomic<int> s_started{0}, s_focus{1}, s_low{0}, s_asked{0};
static char s_bgv[8] = "1";
static void (*s_loaded)(void);

extern "C" {
Uint32 SDL_WasInit(Uint32 f) { return s_started ? f : 0; }
SDL_Window* SDL_GetKeyboardFocus(void) { return s_focus ? reinterpret_cast<SDL_Window*>(&s_focus) : nullptr; }
void ps3_on_loaded(void (*fn)(void)) { s_loaded = fn; }
size_t gt5_setting_str(const char* key, char* buf, size_t cap)
{
    snprintf(buf, cap, "%s", strcmp(key, "GT5_BACKGROUND") ? "" : s_bgv);
    return strlen(buf);
}
int gt5_cool_level(void) { return 0; }
void gt5_settings_on_change(const char*, void (*)(const char*, const char*, const char*, void*), void*) {}
long long gt5_race_view_age_ms(void) { return 60000; }          // a menu
int cellPad_race_pause_state(void) { return -1; }
unsigned long long cellPad_last_activity_ms(void) { return 1; }
unsigned long long cellPad_now_ms(void) { return 60000; }       // nobody has played for a minute
int gt5_menu_is_open(void) { return 0; }
int rsx_replay_on(void) { return 0; }
int rsx_frame_rate_has_switch(void) { return 1; }
void rsx_rate_request(int who, int on) { if (who == 2) { s_low = on; s_asked++; } }
volatile unsigned long long g_fs_read_bytes;
volatile unsigned g_vdec_au_count;
volatile unsigned ps3net_rx_count;
}

static int s_bad;
static void look(const char* what, int want)
{
    const bool ok = s_low == want;
    printf("[%s] %s: %s\n", ok ? "PASS" : "FAIL", what, s_low ? "30 fps" : "as set");
    if (!ok) s_bad = 1;
}
static void wait_ms(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }

int main()
{
    if (!s_loaded) { printf("[FAIL] nothing registered\n"); return 1; }
    s_loaded();                       // the watcher starts three seconds after the game's load
    s_focus = 0;
    wait_ms(4500);
    look("no window yet", 0);
    s_started = 1; s_focus = 1;
    wait_ms(700);
    look("the window is in front", 0);
    s_focus = 0;
    wait_ms(1500);
    look("another window is in front", 1);
    s_focus = 1;
    wait_ms(700);
    look("in front again", 0);
    s_bgv[0] = '0';
    s_focus = 0;
    wait_ms(1200);
    look("turned off", 0);
    printf("%s\n", s_bad ? "FAILED" : "PASS");
    fflush(stdout);
    _Exit(s_bad);
}
