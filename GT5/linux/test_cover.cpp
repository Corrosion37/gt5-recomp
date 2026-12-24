// test_cover.cpp - the picture on the launcher's first page (src/menu/gt5_cover.cpp) without the game: what is made of a renderer's
// rows, and that a dark or an empty picture isn't kept. Windows. Writes scratch\launcher.jpg under the current folder.
#include "../src/menu/gt5_cover.cpp"

volatile long g_rsx_cover;
void (*g_rsx_cover_take)(const unsigned char*, unsigned, unsigned, unsigned, unsigned, unsigned);
static double s_shape;
extern "C" double ps3_display_picture_shape(unsigned, unsigned) { return s_shape; }
extern "C" int cellPad_race_pause_state(void) { return 0; }
extern "C" long long gt5_race_view_age_ms(void) { return -1; }
extern "C" int rsx_replay_on(void) { return 0; }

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
    gt5m::cover_frame(true, false);
    check("not in a race's first moment", g_rsx_cover == 0);
    printf(s_bad ? "FAILED\n" : "all ok\n");
    return s_bad;
}
