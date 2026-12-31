// test_menu_sdl.cpp - the in-game menu as the Linux build has it, on a real Vulkan device, without the game: opened by F1
// and by the controller's Select + Start, driven by keys, the controller and the mouse, a setting changed and written to
// settings.sh, screenshots, the messages of the PS3's own system, "Quit the game?" on Esc and on the window's X. SDL's "dummy"
// video driver: there is no window to see.
//
//   test_menu_sdl [folder]      also writes what is on the screen as pictures (.ppm) there
//
// Built from src/menu/{gt5_menu,gt5_menu_ui,gt5_menu_vk,gt5_menu_sdl,gt5_menu_rows,gt5_drift_ui,gt5_ghostrace_ui,gt5_shot_file,gt5_shot_vk}.cpp, gt5_binds.c, Dear
// ImGui and the runtime's gt5_settings.c (linux/check_build.sh). On Windows with -DGT5_MENU_SDL.
#include "test_menu_host.h"
#include "gt5_look_dx12.h"
#include "gt5_look_files.h"
#include "gt5_look_grades.h"
#include "gt5_look_vk.h"
#include "gt5_menustyle.h"
#include <math.h>
#include "ps3_ask.h"
#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_STATIC
#define STBI_ONLY_PNG
#include "stb_image.h"

// The PNG a screenshot made: size and colour of the picture's corner and its middle, unpacked by the test itself (stb_image).
static std::vector<std::string> shots()
{
    std::vector<std::string> v;
    std::error_code ec;
    for (const auto& e : std::filesystem::directory_iterator("test_shots", ec)) v.push_back(e.path().string());
    std::sort(v.begin(), v.end());
    return v;
}
static bool is_the_game(const std::string& f)
{
    int w = 0, h = 0, n = 0;
    unsigned char* p = stbi_load(f.c_str(), &w, &h, &n, 3);
    bool ok = p && w == (int)W && h == (int)H;
    for (uint32_t k = 0; ok && k < W * H; k++) ok = p[k * 3u] == 51 && p[k * 3u + 1u] == 77 && p[k * 3u + 2u] == 128;
    if (!ok) printf("%s: %d x %d, first pixel %d %d %d\n", f.c_str(), w, h, p ? p[0] : -1, p ? p[1] : -1, p ? p[2] : -1);
    stbi_image_free(p);
    return ok;
}
static std::string value(const char* k) { char b[256]; gt5_setting_stored(k, b, sizeof b); return b; }
static std::string file()
{
    std::string s; char b[4096]; size_t n;
    FILE* f = fopen("test_menu.sh", "rb");
    while (f && (n = fread(b, 1, sizeof b, f)) > 0) s.append(b, n);
    if (f) fclose(f);
    return s;
}

// ---- [look] the colour look, against its arithmetic on the processor (gt5_look.cpp) -------------------------------------
static std::vector<float> s_cube; static unsigned s_cube_n;
static void look_test(const char* what, bool menus = false)
{
    gt5look::Params p;
    const bool on = gt5look::read_settings(&p, menus);
    for (int k = 0; k < 5; k++) picture();                    // the settings are read, a new table is on the card
    const unsigned char* in = (const unsigned char*)pat_map; const unsigned char* out = (const unsigned char*)map;
    const unsigned frame = gt5lookvk::frames(), block = p.rows > 0.0f ? gt5look::block_size(p, H) : 0u;
    unsigned worst = 0, changed = 0, off = 0;
    for (unsigned y = 0; y < H; y++)
        for (unsigned x = 0; x < W; x++) {
            unsigned sx, sy;
            gt5look::block_source(block, x, y, W, H, &sx, &sy);
            const auto px = [&](unsigned a, unsigned b, float* c) { const unsigned char* q = in + ((size_t)b * W + a) * 4u; for (int i = 0; i < 3; i++) c[i] = (float)q[i] / 255.0f; };
            float c[3], nb[4][3], t[3], v[3];
            px(sx, sy, c);
            if (!block) {
                px(sx, sy ? sy - 1 : 0, nb[0]); px(sx, sy < H - 1 ? sy + 1 : sy, nb[1]); px(sx ? sx - 1 : 0, sy, nb[2]); px(sx < W - 1 ? sx + 1 : sx, sy, nb[3]);
                gt5look::sharpen_model(p, c, nb, t); memcpy(c, t, sizeof c);
            }
            gt5look::model(p, c, t);
            gt5look::lut_model(s_cube.empty() ? nullptr : s_cube.data(), s_cube_n, p.lut_mix, t, v);
            const float vig = gt5look::vignette_model(p, x, y, W, H), gr = gt5look::grain_model(p, x, y, frame);
            for (float& f : v) { f = f * vig + gr; f = f < 0.0f ? 0.0f : f > 1.0f ? 1.0f : f; }
            gt5look::block_colour(block, x, y, v, t);
            const unsigned char* o = out + ((size_t)y * W + x) * 4u; const unsigned char* q = in + ((size_t)y * W + x) * 4u;
            for (int i = 0; i < 3; i++) {
                const unsigned d = (unsigned)abs((int)o[i] - (int)(t[i] * 255.0f + 0.5f));
                if (d > worst) worst = d;
                off += d > 1;
                changed += o[i] != q[i];
            }
        }
    printf("    %-34s off by %u of 255 at most (%u values by more than 1), %u values changed\n", what, worst, off, changed);
    check(on && changed > W * H / 50u && off < 200u, what);
}
static void named_look(const char* name, const char* what)   // a look with a name is a colour table (gt5_look_grades.h)
{
    gt5look::grade_table(*gt5look::grade_of(name), &s_cube, &s_cube_n);
    for (int k = 0; k < 20; k++) picture();                    // the table before it is given back
    look_test(what);
    s_cube.clear(); s_cube_n = 0;
}

int main(int argc, char** argv)
{
    enum { SELECT = 1, START = 1 << 3, UP = 1 << 4, RIGHT = 1 << 5, DOWN = 1 << 6, LEFT = 1 << 7, CIRCLE = 1 << 13, CROSS = 1 << 14 };
    if (argc > 1) dir = argv[1];
    setvbuf(stdout, nullptr, _IONBF, 0);
    SDL_SetHint(SDL_HINT_VIDEODRIVER, "dummy");
    if (SDL_Init(SDL_INIT_VIDEO) != 0) { printf("SDL: %s\n", SDL_GetError()); return 3; }
    win = SDL_CreateWindow("test", 0, 0, (int)W, (int)H, SDL_WINDOW_HIDDEN);
    if (!win) { printf("SDL window: %s\n", SDL_GetError()); return 3; }
    FILE* f = fopen("test_menu.sh", "wb");
    fputs("# mine\nexport GT5_MENU_HINT=shown\nexport GT5_MENU_LANG=en\n", f);
    fclose(f);
    gt5_settings_init("test_menu.sh");
    gt5_setting_set("GT5_MENU_HINT", "shown"); gt5_setting_set("GT5_MENU_LANG", "en");      // (play.sh would have set them)
    vulkan_start();
    gt5_menu_vk_init_info mi = {};
    mi.hwnd = win; mi.instance = inst; mi.physical_device = phys; mi.device = dev; mi.queue = queue; mi.queue_family = family;
    mi.get_instance_proc_addr = gipa; mi.queue_lock = [](int) {}; mi.width = W; mi.height = H; mi.version = "test";
    check(gt5_menu_vk_init(&mi) == 1, "the menu starts");
    gt5_menu_vk_swapchain_usage(VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT);
    gt5_menu_vk_swapchain(VK_FORMAT_R8G8B8A8_UNORM, W, H, 3, img);
    gt5_setting_enable("LD_RES_TARGET", 1);
    gt5_setting_set_apply("LD_RES_TARGET", GT5_APPLY_LIVE);

    check(wait_ms(100) == 0, "closed: the picture is the game's, every pixel");
    check(!gt5_menu_input_captured(), "and the game has its input");

    key(SDL_SCANCODE_F1);
    check(gt5_menu_is_open() && wait_ms(200, "menu_display") > W * H / 4u, "F1 opens it over the picture");
    check(gt5_menu_input_captured() && g_gt5_menu_pause_want, "the game gets no input then, and holds still");
    left_over = 0;
    key(SDL_SCANCODE_DOWN); key(SDL_SCANCODE_UP);
    check(left_over == 0, "the keys are the menu's");
    key(SDL_SCANCODE_F1);
    check(!gt5_menu_is_open(), "F1 closes it");
    wait_ms(300);
    check(!gt5_menu_input_captured() && picture() == 0, "and the game has its input and its picture back");

    // the controller
    press(START);
    check(!gt5_menu_is_open(), "Start alone, or Select alone, is the game's");
    press(SELECT | START, 200);
    wait_ms(150);
    check(!gt5_menu_is_open(), "both for a fifth of a second: not opened by accident");
    press(SELECT | START, 700);
    check(gt5_menu_is_open(), "both held for half a second open it");
    gt5_menu_test_focus("resolution");
    wait_ms(100);
    const std::string before = value("LD_RES_TARGET");
    press(RIGHT);
    check(value("LD_RES_TARGET") == before, "... which waits a moment, as more presses may come");
    wait_ms(500, "menu_changed");
    const std::string after = value("LD_RES_TARGET");
    printf("Resolution: \"%s\" -> \"%s\"\n", before.c_str(), after.c_str());
    check(before != after, "the controller changes Resolution");
    wait_ms(700);
    check(file() == "# mine\nexport GT5_MENU_HINT=shown\nexport GT5_MENU_LANG=en\nexport LD_RES_TARGET=" + after + "\n",
          "settings.sh has it half a second later, the other lines as they were");
    press(CIRCLE);
    check(!gt5_menu_is_open(), "Circle closes it");
    wait_ms(300);

    for (int p = 0; p < GT5_MENU_PAGES; p++) {
        char name[32];
        gt5_menu_set_open(1);
        gt5_menu_test_goto(p, 0);
        snprintf(name, sizeof name, "menu_page%d", p);
        wait_ms(120, name);
    }
    gt5_setting_set("GT5_MENU_LANG", "de");
    gt5_menu_test_goto(0, 0);
    wait_ms(150, "menu_de");
    gt5_setting_set("GT5_MENU_LANG", "zh");
    wait_ms(250, "menu_zh");
    gt5_setting_set("GT5_MENU_LANG", "en");
    wait_ms(250);                                                // laid out in English again: the click below goes where the tabs are then
    gt5_menu_test_info ti;
    check(gt5_menu_test_info_get(&ti) && ti.client_w == (int)W && ti.client_h == (int)H && ti.text_px >= (float)H / 45.0f - 1.0f && !ti.cuts,
          "laid out for the window, the text a readable size");
    printf("text %.1f pixels high, menu %.0f x %.0f\n", ti.text_px, ti.panel[2] - ti.panel[0], ti.panel[3] - ti.panel[1]);

    // the mouse: the second tab
    mouse((int)(ti.nav[1][0] + ti.nav[1][2]) / 2, (int)(ti.nav[1][1] + ti.nav[1][3]) / 2, true);
    int took = 60;
    for (wait_ms(60); gt5_menu_test_page() == 0 && took < 2000; took += 60) wait_ms(60);      // (a slow PC draws few pictures in 60 ms)
    printf("the tab's page was there after %d ms\n", took);
    check(gt5_menu_test_page() != 0, "a click on a tab goes there");
    gt5_menu_set_open(0);
    wait_ms(300);

    // the colour look
    {
        unsigned char* p = (unsigned char*)pat_map;
        for (unsigned y = 0; y < H; y++)
            for (unsigned x = 0; x < W; x++, p += 4) {
                p[0] = (unsigned char)(x * 255u / (W - 1)); p[1] = (unsigned char)(y * 255u / (H - 1)); p[2] = (unsigned char)((x * 7u ^ y * 13u) & 255u); p[3] = 255;
            }
        s_pattern = true;
        const auto set = [](const char* k, const char* v) { gt5_setting_set(k, v); };
        for (int k = 0; k < 4; k++) picture();
        check(memcmp(map, pat_map, (size_t)W * H * 4u) == 0 && gt5lookvk::frames() == 0, "no look: the picture byte for byte, and no pass");
        for (const char* l : { "vivid", "cool", "mono", "bleach" }) { set("GT5_LOOK", l); named_look(l, l); }
        set("GT5_LOOK", ""); set("GT5_LOOK_COLOUR", "140"); set("GT5_LOOK_CONTRAST", "80"); set("GT5_LOOK_BRIGHT", "6"); set("GT5_LOOK_WARM", "-9"); look_test("the four numbers");
        for (const char* k : { "GT5_LOOK_COLOUR", "GT5_LOOK_CONTRAST", "GT5_LOOK_BRIGHT", "GT5_LOOK_WARM" }) set(k, "");
        set("GT5_LOOK_SHARPEN", "80"); look_test("sharpen"); set("GT5_LOOK_SHARPEN", "");
        set("GT5_LOOK_VIGNETTE", "70"); look_test("vignette"); set("GT5_LOOK_VIGNETTE", "");
        set("GT5_LOOK_GRAIN", "90"); look_test("grain"); set("GT5_LOOK_GRAIN", "");
        set("GT5_LOOK_PIXELS", "240"); look_test("retro pixels"); set("GT5_LOOK_PIXELS", "");
        std::filesystem::create_directories("looks");
        for (const unsigned n : { 9u, 17u }) {
            const std::string name = "test_" + std::to_string(n) + ".cube";
            FILE* c = fopen(("looks/" + name).c_str(), "wb");
            s_cube.clear(); s_cube_n = n;
            if (c) {
                fprintf(c, "LUT_3D_SIZE %u\n", n);
                for (unsigned i = 0; i < n * n * n; i++) {
                    const float r = (float)(i % n) / (float)(n - 1), g = (float)(i / n % n) / (float)(n - 1), b = (float)(i / n / n) / (float)(n - 1);
                    const float v[3] = { 1.0f - r * 0.8f, g * g, 0.25f + 0.5f * b };
                    char line[80];
                    snprintf(line, sizeof line, "%.6f %.6f %.6f", v[0], v[1], v[2]);
                    fprintf(c, "%s\n", line);
                    float w[3] = {};
                    if (sscanf(line, "%f %f %f", &w[0], &w[1], &w[2]) == 3) for (const float f : w) s_cube.push_back(f);
                }
                fclose(c);
            }
            set("GT5_LOOK_LUT", name.c_str()); set("GT5_LOOK_LUT_MIX", "70");
            for (int k = 0; k < 20; k++) picture();           // the table before it is given back
            look_test(n == 9u ? "a colour table" : "another one");
        }
        {   // [menustyle] a style of the menus: over the player's table, gone in a race, back after it
            const std::vector<float> own = s_cube; const unsigned own_n = s_cube_n;
            const auto style = [&](const char* name, bool with_own) { set("GT5_MENU_STYLE", name); gt5look::style_table(gt5look::style_of(name), with_own ? own.data() : nullptr, with_own ? own_n : 0u, 0.7f, &s_cube, &s_cube_n); };
            const auto age = [](long long ms) { s_view_age = ms; for (int k = 0; k < 20; k++) picture(); };
            style("night", true); look_test("a menu style over a table", true);
            s_cube = own; s_cube_n = own_n; age(10); look_test("in a race: the player's table alone");
            set("GT5_LOOK_LUT", ""); set("GT5_LOOK_LUT_MIX", "");
            for (int k = 0; k < 4; k++) picture();
            check(memcmp(map, pat_map, (size_t)W * H * 4u) == 0, "a race without a look: the picture byte for byte");
            age(300);
            check(memcmp(map, pat_map, (size_t)W * H * 4u) == 0, "still, a moment after its camera's last picture");
            style("night", false); age(5000); look_test("the menus again: the style", true);
            for (const char* n : { "bright", "classic" }) { style(n, false); age(5000); look_test(n, true); }   // (age: the table before it is given back)
            set("GT5_MENU_STYLE", "someone's"); for (int k = 0; k < 4; k++) picture();
            check(memcmp(map, pat_map, (size_t)W * H * 4u) == 0, "a style that isn't one changes nothing");
            set("GT5_MENU_STYLE", ""); s_view_age = -1;
        }
        s_cube.clear(); s_cube_n = 0;
        // a new swap chain, a screenshot, the menu over it (a look without grain: grain is another one in each picture)
        set("GT5_LOOK", "golden");
        gt5_menu_vk_swapchain(VK_FORMAT_R8G8B8A8_UNORM, W, H, 3, img);
        named_look("golden", "golden, after a new swap chain");
        std::filesystem::remove_all("test_shots");
        set("GT5_SHOT_DIR", "test_shots");
        const std::vector<unsigned char> shown((const unsigned char*)map, (const unsigned char*)map + (size_t)W * H * 4u);
        key(SDL_SCANCODE_F8); wait_ms(1200);
        int w = 0, h = 0, n = 0;
        unsigned char* png = shots().empty() ? nullptr : stbi_load(shots()[0].c_str(), &w, &h, &n, 4);
        check(png && w == (int)W && h == (int)H && memcmp(png, shown.data(), shown.size()) == 0, "a screenshot has the look");
        stbi_image_free(png);
        std::filesystem::remove_all("test_shots");
        set("GT5_SHOT_DIR", ""); set("GT5_LOOK", "");
        wait_ms(5000);
        const unsigned passes = gt5lookvk::frames();
        for (int k = 0; k < 4; k++) picture();
        check(memcmp(map, pat_map, (size_t)W * H * 4u) == 0 && gt5lookvk::frames() == passes, "off again: the picture byte for byte, and no pass");
        s_pattern = false;
        std::filesystem::remove_all("looks");
    }

    // [ftimes] the FPS counter: the number, and the details
    {
        const auto shown = [](int count, int ms) { for (int i = 0; i < count; i++) { GT5_MENU_SHOWN(0); SDL_Delay((Uint32)ms); } };
        check(!g_gt5_menu_times, "off: the renderers aren't asked for their pictures' times");
        gt5_setting_set("GT5_OSD", "1");
        check(wait_ms(600) == 0 && g_gt5_menu_times, "on: they are, and nothing is shown until there is a number");
        for (int i = 0; i < 10; i++) { shown(8, 6); picture(); }
        const unsigned fps = picture("osd_fps");
        check(fps > 60u && s_lowest * 1000u < H * 28u, "the number, above the game's clock and lap times (2.8 % of the height)");
        gt5_setting_set("GT5_OSD", "2");
        s_card_busy = 63;
        for (int i = 0; i < 16; i++) { shown(8, 6); picture(); }
        shown(1, 40); shown(20, 6);
        const unsigned both = picture("osd_details");
        check(both > fps + H * 3u && s_lowest * 1000u < H * 28u, "the details in one line there");
        gt5_menu_set_open(1); wait_ms(100, "osd_menu"); gt5_menu_set_open(0); wait_ms(300);
        // [keep] The counter's picture is kept while its number stands: the same picture as one laid out and drawn anew.
        for (const char* mode : { "1", "2" }) {
            gt5_setting_set("GT5_OSD", mode);
            bool same = true;
            for (int k = 0; k < 30; k++) {
                unsigned n = 1;
                for (int again = 0; n && again < 3; again++) {       // (the number changes twice a second: maybe just between the two)
                    SDL_Delay(14);
                    picture();
                    const std::vector<unsigned char> kept((const unsigned char*)map, (const unsigned char*)map + (size_t)W * H * 4u);
                    gt5_menu_test_keep(0); picture(); gt5_menu_test_keep(1);
                    n = memcmp(kept.data(), map, kept.size()) != 0;
                }
                same = same && !n;
            }
            check(same, mode[0] == '1' ? "the kept counter: the same picture" : "with the details too");
        }
        gt5_setting_set("GT5_OSD", "");
        check(wait_ms(100) == 0 && !g_gt5_menu_times, "off: every pixel is the game's again");
    }
    // [passcard] the card of an overtaken car
    {
        const auto card = [](const char* maker, const char* name, int place, float alpha) {
            snprintf(s_card.maker, sizeof s_card.maker, "%s", maker); snprintf(s_card.name, sizeof s_card.name, "%s", name);
            s_card.place = place; s_card.alpha = alpha;
        };
        card("Mazda", "RX-7 GT-X (FC) '90", 4, 1.0f);
        check(wait_ms(100) == 0, "nobody drives: no card");
        s_driving = 1;
        const unsigned full = wait_ms(100, "card");
        check(full > 5000u, "an overtaken car: its card");
        s_card.alpha = 0.5f; check(wait_ms(60, "card_half") > 5000u, "... fading");
        card("Nissan", "SKYLINE GT-R V\xE3\x83\xBBspec II (R32) '94", 12, 1.0f); wait_ms(300, "card_jp");
        card("Mercedes-Benz", "SLR McLaren (R199) '03 with a name that goes on for longer than the card is wide, twice over", 2, 1.0f); wait_ms(60, "card_long");
        card("Alfa Romeo", "Alfa Romeo Giulia Sprint GTA 1600 '65", 1, 1.0f); wait_ms(60, "card_twice");
        gt5_setting_set("GT5_MENU_LANG", "de"); card("Citro\xC3\xABn", "2CV Type A '54", 3, 1.0f); wait_ms(100, "card_de"); gt5_setting_set("GT5_MENU_LANG", "en");
        gt5_menu_set_open(1); wait_ms(100); gt5_menu_set_open(0); wait_ms(300);
        g_gt5_hud_hidden = 1; check(wait_ms(60) == 0, "with the HUD hidden: none"); g_gt5_hud_hidden = 0;
        s_on_screen = 0; check(wait_ms(60) == 0, "in the menus before and after a race, where the car drives by itself: none"); s_on_screen = 1;
        s_card.alpha = 0.0f; s_card.name[0] = 0; s_driving = 0;
        check(wait_ms(60) == 0, "and gone");
    }
    // [hudoff] F7: the race's displays go, the game's own menus over the race stay; pressed there it hides them too, until one drives on
    {
        const auto at = [](int pause, int shown) { s_race_pause = pause; s_on_screen = shown; wait_ms(60); return gt5_hud_off_now(); };
        s_driving = 1; at(0, 1);
        key(SDL_SCANCODE_F7); check(at(0, 1) == 1, "F7 in a race: no HUD");
        check(at(1, 1) == 0 && g_gt5_hud_hidden, "... but the pause screen is there");
        check(at(0, 1) == 1, "... and driving on: none again");
        check(at(0, 0) == 0, "... the pages after the race are there");
        key(SDL_SCANCODE_F7); check(at(0, 0) == 1, "F7 on such a page hides it");
        check(at(0, 1) == 1 && at(1, 1) == 0, "... until one drives on: the next pause screen is there");
        at(0, 1); key(SDL_SCANCODE_F7); check(at(0, 1) == 0 && !g_gt5_hud_hidden, "F7 again: the HUD");
        s_race_pause = -1; s_driving = 0; s_on_screen = 1; wait_ms(60);
    }
    // [chat] what the stream's chat votes on
    {
        s_chat = { 1, { 0, 4, 5 }, { 0, 0, 0 }, -1, 90.0f };
        check(wait_ms(100) == 0, "nobody drives: no votes");
        s_driving = 1;
        check(wait_ms(100, "chat_begins") > 5000u, "the votes: a box");
        s_chat.votes[0] = 7; s_chat.votes[2] = 12; s_chat.left = 41.3f; wait_ms(60, "chat_votes");
        s_chat.choice[1] = -1; s_chat.left = 8.2f; wait_ms(60, "chat_two");
        s_chat = { 2, { 0, 0, 0 }, { 0, 0, 0 }, 5, 27.0f }; check(wait_ms(60, "chat_mirror") > 3000u, "what won: a smaller one");
        g_gt5_hud_hidden = 1; check(wait_ms(60) == 0, "with the HUD hidden: none");
        s_chat.effect = 4; check(wait_ms(60, "chat_hud") > 3000u, "... but by the chat's own vote");
        g_gt5_hud_hidden = 0;
        gt5_setting_set("GT5_MENU_LANG", "de");
        for (int e = 0; e < 6; e++) { char n[24]; s_chat.effect = e; snprintf(n, sizeof n, "chat_de_%d", e); wait_ms(60, n); }
        gt5_setting_set("GT5_MENU_LANG", "ru"); s_chat.effect = 3; wait_ms(100, "chat_ru");
        s_chat = { 1, { 1, 2, 3 }, { 3, 130, 45 }, -1, 60.0f }; wait_ms(60, "chat_ru_votes");
        gt5_setting_set("GT5_MENU_LANG", "en");
        s_on_screen = 0; check(wait_ms(60) == 0, "before and after a race: none"); s_on_screen = 1;
        s_chat.phase = 0; s_driving = 0;
        check(wait_ms(60) == 0, "and gone");
    }
    // messages of the PS3's system
    {
        int b = 99;
        const auto ask = [](int what, int buttons, const char* text, int on_no = 0, int no_cancel = 0) {
            ps3_ask q = {};
            q.what = what; q.buttons = buttons; q.number = what == PS3_ASK_NO_SPACE ? 34 : 0x80022A01u; q.on_no = on_no; q.no_cancel = no_cancel;
            snprintf(q.text, sizeof q.text, "%s", text);
            return ps3_ask_open(&q);
        };
        unsigned id = ask(PS3_ASK_TEXT, PS3_ASK_YESNO, "The system data is damaged. It has to be deleted before the game can start.\nDelete it?", 1, 1);
        press(CROSS);
        check(!ps3_ask_result(id, &b), "a button that was pressed just as it came up doesn't answer it");
        check(wait_ms(500, "ask_yesno") > 1000u && gt5_menu_input_captured(), "a question of the system is shown, and has the input");
        check(!g_gt5_menu_pause_want, "the game isn't made to pause for it");
        press(CIRCLE);
        check(!ps3_ask_result(id, &b) && wait_ms(60) > 1000u, "Circle doesn't close one that has to be answered");
        key(SDL_SCANCODE_F1);
        check(!gt5_menu_is_open(), "F1 doesn't open the menu over it");
        press(CROSS);
        check(ps3_ask_result(id, &b) && b == PS3_ASK_NO && wait_ms(300) == 0, "the cursor was on No: Cross says No, and it is gone");
        id = ask(PS3_ASK_TEXT, PS3_ASK_YESNO, "Use it?", 1); wait_ms(500);
        press(LEFT); press(CROSS);
        check(ps3_ask_result(id, &b) && b == PS3_ASK_YES, "Left and Cross say Yes");
        id = ask(PS3_ASK_TEXT, PS3_ASK_YESNO, "Use it?"); wait_ms(500);
        key(SDL_SCANCODE_RETURN);
        check(ps3_ask_result(id, &b) && b == PS3_ASK_YES, "the cursor on Yes: Enter says Yes");
        id = ask(PS3_ASK_TEXT, PS3_ASK_YESNO, "Use it?"); wait_ms(500);
        key(SDL_SCANCODE_ESCAPE);
        check(!quit && ps3_ask_result(id, &b) && b == PS3_ASK_ESCAPE, "Esc closes one that may be closed, and doesn't ask to quit");
        id = ask(PS3_ASK_ERROR, PS3_ASK_OK, ""); check(wait_ms(500, "ask_error") > 1000u, "an error code");
        for (int y = (int)H / 2 - 60; y < (int)H * 3 / 4 && !ps3_ask_result(id, &b); y += 8) { b = 99; mouse((int)W / 2, y, true); }
        check(b == PS3_ASK_YES, "a click on OK");
        id = ask(PS3_ASK_NO_SPACE, PS3_ASK_OK, "", 0, 1); check(wait_ms(500, "ask_space") > 1000u, "no space on the drive");
        press(CROSS); check(ps3_ask_result(id, &b) && b == PS3_ASK_YES, "... OK");
        id = ask(PS3_ASK_SAVE, PS3_ASK_OK, ""); wait_ms(500, "ask_save");
        press(CIRCLE); check(ps3_ask_result(id, &b) && b == PS3_ASK_ESCAPE, "a save that failed");
        id = ask(PS3_ASK_TEXT, PS3_ASK_CLOSE, "Checking the data."); wait_ms(500, "ask_close");
        ps3_ask_close(id);
        check(wait_ms(300) == 0 && !gt5_menu_input_captured() && !ps3_ask_pending(), "the game takes one back: gone, and the input is the game's");
        id = ask(PS3_ASK_TEXT, PS3_ASK_LEAVE, "The data was deleted. Please start the game again.", 0, 1); wait_ms(500, "ask_leave");
        press(CIRCLE); check(!ps3_ask_result(id, &b), "the last message of a game that goes no further stays");
        press(CROSS); check(ps3_ask_result(id, &b), "... until its button is pressed");
        gt5_menu_set_open(1); wait_ms(300);
        id = ask(PS3_ASK_TEXT, PS3_ASK_OK, "Over the menu."); wait_ms(500, "ask_menu");
        press(CROSS);
        check(ps3_ask_result(id, &b) && gt5_menu_is_open(), "over the open menu, which is there again afterwards");
        gt5_menu_set_open(0); wait_ms(300);
        gt5_setting_set("GT5_MENU_LANG", "de");
        id = ask(PS3_ASK_BROKEN, PS3_ASK_OK, ""); wait_ms(500, "ask_german"); press(CROSS); ps3_ask_result(id, &b);
        id = ask(PS3_ASK_TEXT, PS3_ASK_LEAVE, "Ende."); wait_ms(500, "ask_leave_german"); press(CROSS); ps3_ask_result(id, &b);
        gt5_setting_set("GT5_MENU_LANG", "en"); wait_ms(300);
    }
    // the screenshot key: the picture without the menu and the notices
    std::filesystem::remove_all("test_shots");
    gt5_setting_set("GT5_SHOT_DIR", "test_shots");
    gt5_menu_vk_swapchain_usage(VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT);
    key(SDL_SCANCODE_F8);
    check(wait_ms(300, "shot_no_driver") > 100u && shots().empty(), "F8 on a driver that can't: a word in the corner, no file");
    wait_ms(5000);
    gt5_menu_vk_swapchain_usage(VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT);
    left_over = 0;
    key(SDL_SCANCODE_F8);
    const unsigned said = wait_ms(1200, "shot_said");
    check(left_over == 0 && shots().size() == 1u && is_the_game(shots()[0]), "F8 saves the picture as a PNG, every pixel the game's");
    check(said > 100u, "and a word in the corner says so");
    key(SDL_SCANCODE_F8); wait_ms(1200);
    check(shots().size() == 2u && is_the_game(shots()[0]) && is_the_game(shots()[1]), "again while that word is up: it isn't in the picture");
    key(SDL_SCANCODE_F8); key(SDL_SCANCODE_F8);
    check(wait_ms(1200) > 100u && shots().size() == 3u, "two presses within a few pictures: one more, and nothing is wrong");
    gt5_menu_set_open(1); wait_ms(200);
    key(SDL_SCANCODE_F8); wait_ms(1200);
    printf("with the menu open: %u files\n", (unsigned)shots().size());
    gt5_menu_set_open(0); wait_ms(300);
    const std::string blocked = "test_shots/file";
    if (FILE* b = fopen(blocked.c_str(), "wb")) fclose(b);
    gt5_setting_set("GT5_SHOT_DIR", blocked.c_str());
    key(SDL_SCANCODE_F8);
    check(wait_ms(1000, "shot_folder") > 100u, "a folder that can't be made: a word in the corner");
    wait_ms(5000);
    std::filesystem::remove_all("test_shots");

    // the window: F11 and Alt+Enter, the row, the size
    const auto full = [] { return (SDL_GetWindowFlags(win) & SDL_WINDOW_FULLSCREEN_DESKTOP) == SDL_WINDOW_FULLSCREEN_DESKTOP; };
    gt5_setting_set("GT5_LAUNCH_WINDOW", "windowed"); wait_ms(60);
    int w0 = 0, h0 = 0, w1 = 0, h1 = 0;
    SDL_GetWindowSize(win, &w0, &h0);
    left_over = 0;
    key(SDL_SCANCODE_F11); wait_ms(60);
    check(full() && value("GT5_LAUNCH_WINDOW") == "borderless" && left_over == 0, "F11: full screen, and the setting says so");
    key(SDL_SCANCODE_F11); wait_ms(60);
    SDL_GetWindowSize(win, &w1, &h1);
    check(!full() && value("GT5_LAUNCH_WINDOW") == "windowed" && w1 == w0 && h1 == h0, "F11 again: the window as it was");
    for (int up = 0; up < 2; up++) {
        SDL_Event e; memset(&e, 0, sizeof e);
        e.type = up ? SDL_KEYUP : SDL_KEYDOWN; e.key.windowID = SDL_GetWindowID(win); e.key.state = up ? SDL_RELEASED : SDL_PRESSED;
        e.key.keysym.scancode = SDL_SCANCODE_RETURN; e.key.keysym.sym = SDLK_RETURN; e.key.keysym.mod = KMOD_LALT;
        SDL_PushEvent(&e); picture(); picture();
    }
    wait_ms(60);
    check(full(), "Alt+Enter does the same");
    gt5_setting_set("GT5_LAUNCH_WINDOW", "windowed"); wait_ms(60);
    gt5_setting_set("PS3_WINDOW_SIZE", "1600x900"); wait_ms(60);
    SDL_GetWindowSize(win, &w1, &h1);
    check(!full() && w1 == 1600 && h1 == 900, "Window size counts at once");
    gt5_setting_set("PS3_WINDOW_SIZE", ""); SDL_SetWindowSize(win, w0, h0); wait_ms(60);

    // quitting
    key(SDL_SCANCODE_ESCAPE);
    check(!quit && wait_ms(100, "menu_quit") > 1000u, "Esc asks \"Quit the game?\"");
    press(CIRCLE);
    check(!quit && wait_ms(300) == 0, "No goes back to the game");
    window_event(SDL_WINDOWEVENT_CLOSE);
    SDL_Event q; memset(&q, 0, sizeof q); q.type = SDL_QUIT; SDL_PushEvent(&q);      // SDL's own, behind the last window's close
    picture();
    check(!quit && wait_ms(100) > 1000u, "the window's X asks too");
    press(LEFT); press(CROSS);
    wait_ms(60);
    check(quit, "Yes ends the game");
    quit = false;
    SDL_PushEvent(&q); picture();
    check(quit, "a signal (Ctrl+C) ends it without a question");

    vkDeviceWaitIdle(dev);
    gt5_menu_vk_shutdown();
    remove("test_menu.sh");
    printf("%s\n", s_bad ? "FAILED" : "ok");
    fflush(stdout);
    _Exit(s_bad);
}
