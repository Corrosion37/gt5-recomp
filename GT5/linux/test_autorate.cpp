// test_autorate.cpp - Frame rate on Automatic (gt5_autorate.cpp) without the game: the screen's own rate from the first look on, and
// what makes it less. Run it in a folder of its own.
// Build: clang++ -std=c++17 -I../src test_autorate.cpp; exit 0 = all right.
#include "../src/gt5_autorate.cpp"

#ifndef _WIN32
#include <stdlib.h>
#include <unistd.h>
#endif

static int s_bad, s_n;
static void check(const char* what, bool ok, double got)
{
    s_n++;
    if (!ok) s_bad++;
    printf("  %s %s (%.6g)\n", ok ? "ok   " : "WRONG", what, got);
}
static int s_cool, s_auto = 1, s_mhz, s_sync = 1, s_lan, s_rec, s_race = -7, s_menu = -7, s_sets;
static long long s_view = -1;
static int s_late, s_hold = -1;
static unsigned s_serial;
extern "C" {
long long gt5_race_view_age_ms(void) { return s_view; }
unsigned gt5_highfps_serial(void) { return s_serial; }
int gt5_highfps_late(void) { return s_late; }
void gt5_highfps_hold(int at60) { s_hold = at60; s_late = 0; }
int gt5_cool_level(void) { return s_cool; }
int rsx_high_rate_auto(void) { return s_auto; }
void rsx_high_rate_auto_set(int a, int b) { s_race = a; s_menu = b; s_sets++; }
void rsx_high_rate_screen_read(int* a, int* b, int* c) { *a = s_mhz; *b = s_sync; *c = -1; }
int rsx_frame_rate_net_talks(void) { return s_lan; }
}
static int after(int beats = 15) { for (int i = 0; i < beats; i++) gt5_autorate_beat(); return s_race == s_menu ? s_race : -1; }

int main()
{
#ifndef _WIN32
    char dir[] = "/tmp/test_autorateXXXXXX";       // it writes a folder of its own
    if (!mkdtemp(dir) || chdir(dir)) return 2;
#endif
    remove("scratch/race_clock.txt");
    const bool mains = !on_battery() && (std::this_thread::sleep_for(std::chrono::milliseconds(300)), !on_battery());
    if (!mains) { printf("this computer runs on its battery: only that is checked\n"); s_mhz = 144000; return after(60) != 0; }
    check("no picture shown yet: nothing is said", after(100) == -7, s_race);
    s_mhz = 240000;
    check("the first look: the screen's own rate, in races and menus", after(1) == 240000, s_race);
    after(600);
    check("nothing changes: said once", s_sets == 1, s_sets);
    s_mhz = 143981;
    check("another screen", after() == 143981, s_race);
    s_sync = 2;
    check("a picture waits for two refreshes", after() == 71990, s_race);
    s_sync = 0;
    check("vertical sync off: the screen's all the same", after() == 143981, s_race);
    s_sync = 1;
    s_mhz = 59940;
    check("a 60 Hz screen: the game's own", after() == 0, s_race);
    s_mhz = 165000;
    s_cool = 1;
    check("Run cooler: 60", after() == 0, s_race);
    s_cool = 0;
    check("... off again: at once", after() == 165000, s_race);
    s_lan = 1;
    check("a LAN room: 60", after() == 0, s_race);
    s_lan = 0;
    g_gt5_rec_fps = [] { return s_rec; };
    after();
    s_rec = 60;
    check("a video at 60 on 165 Hz: 120", after() == 120000, s_race);
    s_rec = 30;
    check("a video at 30: 150", after() == 150000, s_race);
    s_mhz = 100000; s_rec = 60;
    check("a video at 60 on 100 Hz: 60", after() == 0, s_race);
    s_mhz = 240000;
    check("on 240 Hz: all of it", after() == 240000, s_race);
    s_rec = 0;
    s_auto = 0;
    s_mhz = 144000;
    check("a rate of the player's own: nothing is set", after() == 240000, s_race);
    s_auto = 1;
    check("Automatic again: at once", after(1) == 144000, s_race);
    // ---- races that fall behind real time ----
    const auto race = [](bool behind, int seconds = 70) {             // how it began: 1 at 60
        s_view = 0;
        gt5_autorate_beat();
        const int hold = s_hold;
        for (int i = 0; i < seconds * 60; i++) { s_serial = !hold && !s_late; if (behind && !hold && i == 600) s_late = 80; gt5_autorate_beat(); }
        s_view = 5000; s_serial = 0;
        gt5_autorate_beat();
        return hold;
    };
    check("a race that keeps time: nothing", race(false) == 0 && race(false) == 0, s_hold);
    check("one that falls behind, and the next: both begin at the screen's rate", race(true) == 0 && race(true) == 0, s_hold);
    check("the third: too", race(true) == 0, s_hold);
    int at60 = 0;
    for (int i = 0; i < 9; i++) at60 += race(true);
    check("then nine at 60", at60 == 9, at60);
    check("the tenth tries, and falls behind", race(true) == 0, 0);
    at60 = 0;
    for (int i = 0; i < 9; i++) at60 += race(true);
    check("nine more at 60", at60 == 9, at60);
    check("this one keeps time for a minute", race(false) == 0, 0);
    check("... so the next begins with it", race(false) == 0 && race(true) == 0, 0);
    check("and one more that falls behind is the third again", race(false) == 1, 0);
    s_auto = 0;
    check("a rate of the player's own: never held from the start", race(true) == 0 && race(true) == 0, 0);
    s_auto = 1;
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    int kept[2] = {-1, -1};
    if (FILE* f = fopen("scratch/race_clock.txt", "rb")) { if (fscanf(f, "late %d races %d", &kept[0], &kept[1]) != 2) kept[0] = -1; fclose(f); }
    check("kept for the next session", kept[0] == 3, kept[0]);
#ifndef _WIN32
    {
        const auto put = [](const char* dir, const char* file, const char* text) {
            mkdir("supply", 0777);
            mkdir((std::string("supply/") + dir).c_str(), 0777);
            if (FILE* f = fopen((std::string("supply/") + dir + "/" + file).c_str(), "wb")) { fputs(text, f); fclose(f); }
        };
        check("no batteries at all", gt5_autorate_battery("nowhere") == 0, 0);
        put("AC0", "type", "Mains\n"); put("AC0", "online", "0\n");
        put("hidpp0", "type", "Battery\n"); put("hidpp0", "scope", "Device\n"); put("hidpp0", "status", "Discharging\n");
        check("a mouse's battery doesn't count", gt5_autorate_battery("supply") == 0, 0);
        put("BAT0", "type", "Battery\n"); put("BAT0", "status", "Charging\n");
        check("a laptop that is plugged in", gt5_autorate_battery("supply") == 0, 0);
        put("BAT0", "status", "Discharging\n");
        check("... and one that isn't", gt5_autorate_battery("supply") == 1, 1);
    }
#endif
    printf("%s (%d checks)\n", s_bad ? "FAILED" : "all ok", s_n);
    return s_bad ? 1 : 0;
}
