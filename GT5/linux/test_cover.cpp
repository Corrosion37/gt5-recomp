// test_cover.cpp - the picture on the launcher's first page (src/menu/gt5_cover.cpp) without the game: what is made of a renderer's
// rows, that a dark or an empty picture isn't kept, and when one is asked for. Windows. Writes scratch\launcher.jpg under the current
// folder.
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif
static ULONGLONG s_clock = 1000000;
static ULONGLONG test_clock() { return s_clock; }
#define GetTickCount64 test_clock
#include "../src/menu/gt5_cover.cpp"

volatile long g_rsx_cover, g_rsx_cover_steps;
volatile long long g_rsx_steps_ms;
extern "C" unsigned long long cellPad_now_ms(void) { return s_clock; }
void (*g_rsx_cover_take)(const unsigned char*, unsigned, unsigned, unsigned, unsigned, unsigned);
static double s_shape;
extern "C" double ps3_display_picture_shape(unsigned, unsigned) { return s_shape; }
static int s_pause, s_replay;
static long long s_view = -1;
extern "C" int cellPad_race_pause_state(void) { return s_pause; }
extern "C" long long gt5_race_view_age_ms(void) { return s_view; }
extern "C" int rsx_replay_on(void) { return s_replay; }
// Is a picture asked for within so many seconds of this? around: the game puts its picture together in steps (a page around a race)
static bool asked(double seconds, bool free, bool photo, bool around)
{
    g_rsx_cover = 0;
    for (double t = 0; t < seconds && !g_rsx_cover; t += 0.1) { s_clock += 100; if (around) g_rsx_steps_ms = (long long)s_clock; gt5m::cover_frame(free, photo); }
    return g_rsx_cover == 1;
}

static int s_bad;
static void check(const char* what, bool ok) { printf("  %s %s\n", ok ? "ok" : "WRONG", what); s_bad += !ok; }

// A road under a sky, and a bright mark one pixel in 40 that a careless reduction would lose or double.
static std::vector<uint8_t> scene(unsigned w, unsigned h, unsigned pitch, int light)
{
    std::vector<uint8_t> px((size_t)pitch * h, 0xAA);
    for (unsigned y = 0; y < h; y++)
        for (unsigned x = 0; x < w; x++) {
            uint8_t* const d = &px[(size_t)y * pitch + x * 4];
            const bool sky = y < h / 2;
            d[0] = (uint8_t)((sky ? 90 : 70) * light / 100); d[1] = (uint8_t)((sky ? 140 : 72) * light / 100); d[2] = (uint8_t)((sky ? 220 : 74) * light / 100);
        }
    return px;
}
static bool there(const wchar_t* f) { return GetFileAttributesW(f) != INVALID_FILE_ATTRIBUTES; }
static int run(unsigned w, unsigned h, unsigned pitch, float shape, int light)
{
    gt5m::s_state = gt5m::WAITS;
    const auto px = scene(w, h, pitch, light);
    s_shape = shape;
    gt5m::take(px.data(), w, h, pitch, 1920, 1080);
    for (int i = 0; i < 1000 && gt5m::s_state == gt5m::WRITES; i++) Sleep(10);
    return gt5m::s_state;
}
int main()
{
    const wchar_t* const file = L"scratch\\launcher.jpg";
    DeleteFileW(file);
    check("a night too dark isn't kept", run(3840, 2160, 3840 * 4, 16.0f / 9, 12) == gt5m::WAITS && !there(file));
    {
        gt5m::Picture p;
        double a, b;
        const std::vector<uint8_t> grey(1920 * 1080 * 4, 128);
        check("one plain surface neither", gt5m::smaller(grey, 1920, 1080, 16.0f / 9, &p) && !gt5m::worth_it(p, &a, &b) && p.px[0] == 128 && p.px.back() == 128);
    }
    check("4K comes out 1600 x 900", run(3840, 2160, 3840 * 4, 16.0f / 9, 100) == gt5m::KEPT && there(file) && !there(L"scratch\\launcher.new"));
    {
        gt5m::Picture p;
        gt5m::smaller(scene(3440, 1440, 3440 * 4, 100), 3440, 1440, 3440.0f / 1440, &p);
        check("21:9 keeps its shape", p.w == 1600 && p.h == 670);
        check("red, green, blue in their places", p.px[0] == 220 && p.px[1] == 140 && p.px[2] == 90 && p.px[p.px.size() - 1] == 70);
        gt5m::smaller(scene(1920, 1080, 1920 * 4, 100), 1920, 1080, 3440.0f / 1440, &p);
        check("a wide picture held in a 16:9 one is as the window shows it", p.w == 1600 && p.h == 670);
        gt5m::smaller(scene(1280, 720, 1280 * 4, 100), 1280, 720, 16.0f / 9, &p);
        check("a small one isn't made larger", p.w == 1280 && p.h == 720);
    }
    check("rows with room between them", run(1366, 768, 5632, 1366.0f / 768, 100) == gt5m::KEPT);
    gt5m::s_state = gt5m::WAITS;
    s_pause = 0; s_view = 5;
    check("never in a race the player drives", !asked(120, true, false, false));
    s_pause = -1; s_view = -1;
    check("not in the menus", !asked(120, true, false, false));
    s_pause = 1; s_view = 5;                 // what the game says on the pages around a race
    check("not in the first seconds of the page before a race", !asked(4, true, false, true));
    check("then yes, a picture in steps only", asked(2, true, false, true) && g_rsx_cover_steps == 1);
    const unsigned at[4] = { 96, 54, 1728, 972 };
    check("so not the race's first picture", !rsx_cover_fits(at, 0, 1920, 1080) && rsx_cover_fits(at, 1, 1920, 1080));
    check("half a minute until the next try", !asked(25, true, false, true) && asked(10, true, false, true));
    gt5m::s_state = gt5m::KEPT;
    check("one is kept: no other for five minutes", !asked(260, true, false, true));
    check("then a new one", asked(60, true, false, true));
    check("not under the menu", !asked(60, false, false, true));
    s_replay = 1;
    check("a replay, any picture", asked(60, true, false, false) && g_rsx_cover_steps == 0);
    s_replay = 0; s_pause = 0; s_view = 5;
    s_clock += 100; gt5m::cover_frame(true, false);
    check("not taken any more when the replay is over", g_rsx_cover == 0 && g_rsx_cover_steps == 1);
    g_rsx_cover = 2; s_clock += 100; gt5m::cover_frame(true, false);
    check("a copy under way is left alone", g_rsx_cover == 2);
    s_pause = -1; s_view = 5;
    check("the demo", asked(60, true, false, false));
    s_view = -1;
    check("Photo Mode, under its panel too", asked(60, false, true, false));
    for (int i = 0; i < 12; i++) asked(60, true, false, true);
    check("twelve tries, no more", !asked(600, true, false, true));
    g_rsx_cover_steps = 0;
    const unsigned hd[4] = { 64, 36, 1152, 648 }, all[4] = { 0, 0, 1920, 1080 }, box[4] = { 672, 54, 1152, 972 }, mid[4] = { 480, 270, 960, 540 };
    check("the whole frame", rsx_cover_fits(at, 0, 1920, 1080) && rsx_cover_fits(hd, 0, 1280, 720) && rsx_cover_fits(all, 0, 1920, 1080));
    check("not a picture in its box", !rsx_cover_fits(box, 0, 1920, 1080) && !rsx_cover_fits(mid, 1, 1920, 1080));
    printf(s_bad ? "FAILED\n" : "all ok\n");
    return s_bad;
}
