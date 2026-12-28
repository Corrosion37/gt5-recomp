// test_menu_pages.cpp - pictures of everything the in-game menu can show, in every language, at one size, and a check that no
// text was cut and nothing lies outside its place.
//
//   test_menu_pages <folder> <width> <height> [languages, "en,de"] [what, "graphics"]
//
// Writes <folder>/<width>x<height>_<language>_<what>.png and one sheet per language with all of them side by side, small.
// Built as test_menu_sdl.cpp is (test_menu_host.h).
#include "test_menu_host.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STB_IMAGE_WRITE_STATIC
#include "stb_image_write.h"
#include "gt5_menu_rows.h"
#include "gt5_hud_layout.h"
#include "ps3_ask.h"

namespace gt5m { extern void (*g_row_facts_also)(RowFacts* f); }

static std::string s_lang, s_only;
static std::vector<std::vector<unsigned char>> s_small;       // this language's, for the sheet
static unsigned s_sw, s_sh;

// The game's picture: a road's greys and greens, so what is seen through and what is written straight on it can be judged.
static bool s_white;                                          // the sky is
static void scene()
{
    unsigned char* p = (unsigned char*)pat_map;
    for (uint32_t y = 0; y < H; y++)
        for (uint32_t x = 0; x < W; x++, p += 4) {
            const float u = (float)x / (float)W, v = (float)y / (float)H, d = v - 0.45f;
            float c[3] = { 0.62f + 0.3f * v, 0.74f + 0.2f * v, 0.9f };                                  // sky
            if (s_white) c[0] = c[1] = c[2] = 1.0f;
            if (d > 0.0f) {
                const float road = fabsf(u - 0.52f) / (d * 1.5f + 0.02f);
                const float g = 0.03f * (float)((x * 7u ^ y * 13u) % 8u) / 8.0f;
                if (road < 0.92f) c[0] = c[1] = c[2] = 0.34f + g;
                else if (road < 1.0f) c[0] = c[1] = c[2] = 0.86f;
                else { c[0] = 0.24f + g; c[1] = 0.40f + g; c[2] = 0.17f + g; }
            }
            for (int i = 0; i < 3; i++) p[i] = (unsigned char)(c[i] * 255.0f > 255.0f ? 255.0f : c[i] * 255.0f);
            p[3] = 255;
        }
    s_pattern = true;
}

static void save(const char* what)
{
    const unsigned char* p = (const unsigned char*)map;
    std::vector<unsigned char> rgb((size_t)W * H * 3u);
    for (size_t k = 0; k < (size_t)W * H; k++) memcpy(&rgb[k * 3u], p + k * 4u, 3);
    const std::string f = dir + "/" + std::to_string(W) + "x" + std::to_string(H) + "_" + s_lang + "_" + what + ".png";
    stbi_write_png(f.c_str(), (int)W, (int)H, 3, rgb.data(), (int)W * 3);
    const unsigned k = (W + 959u) / 960u;                      // boxes of k x k
    s_sw = W / k; s_sh = H / k;
    std::vector<unsigned char> s((size_t)s_sw * s_sh * 3u);
    for (unsigned y = 0; y < s_sh; y++)
        for (unsigned x = 0; x < s_sw; x++)
            for (int c = 0; c < 3; c++) {
                unsigned sum = 0;
                for (unsigned j = 0; j < k; j++) for (unsigned i = 0; i < k; i++) sum += rgb[((size_t)(y * k + j) * W + x * k + i) * 3u + (unsigned)c];
                s[((size_t)y * s_sw + x) * 3u + (unsigned)c] = (unsigned char)(sum / (k * k));
            }
    s_small.push_back(std::move(s));
}
static void shoot(const char* what)
{
    if (!s_only.empty() && !strstr(what, s_only.c_str())) return;
    picture(); picture();
    gt5_menu_test_info ti;
    const bool have = gt5_menu_test_info_get(&ti) != 0;
    save(what);
    char line[256];
    if (gt5_menu_is_open()) {
        snprintf(line, sizeof line, "%ux%u %s %s: nothing is cut%s%s", W, H, s_lang.c_str(), what, have && ti.cuts ? ": " : "", have && ti.cuts ? ti.cut_text : "");
        check(have && !ti.cuts, line);
        const bool in = ti.panel[0] >= 0.0f && ti.panel[1] >= 0.0f && ti.panel[2] <= (float)W + 0.5f && ti.panel[3] <= (float)H + 0.5f &&
                        (!ti.focus[2] || (ti.focus[1] >= ti.page[1] - 1.0f && ti.focus[3] <= ti.page[3] + 1.0f));
        if (!in) { snprintf(line, sizeof line, "%ux%u %s %s: the picked row is on its page", W, H, s_lang.c_str(), what); check(false, line); }
        if (ti.text_px < (float)(H < W * 9u / 16u ? H : W * 9u / 16u) / 45.0f) check(false, "text is a 45th of the picture's height");
    }
}
static void sheet()
{
    if (s_small.empty()) return;
    const unsigned across = 3, down = ((unsigned)s_small.size() + across - 1) / across;
    std::vector<unsigned char> all((size_t)across * s_sw * down * s_sh * 3u, 40);
    for (size_t i = 0; i < s_small.size(); i++)
        for (unsigned y = 0; y < s_sh; y++)
            memcpy(&all[(((i / across) * s_sh + y) * across * s_sw + (i % across) * s_sw) * 3u], &s_small[i][(size_t)y * s_sw * 3u], (size_t)s_sw * 3u - 6u);
    stbi_write_png((dir + "/sheet_" + std::to_string(W) + "x" + std::to_string(H) + "_" + s_lang + ".png").c_str(), (int)(across * s_sw), (int)(down * s_sh), 3, all.data(), (int)(across * s_sw) * 3);
    s_small.clear();
}

int main(int argc, char** argv)
{
    if (argc < 4) return 2;
    dir = argv[1];
    W = (uint32_t)atoi(argv[2]); H = (uint32_t)atoi(argv[3]);
    const std::string langs = argc > 4 ? argv[4] : "en,de,fr,es,it,pt-br,ru,zh-s";
    s_only = argc > 5 ? argv[5] : "";
    setvbuf(stdout, nullptr, _IONBF, 0);
    std::filesystem::create_directories(dir);
    SDL_SetHint(SDL_HINT_VIDEODRIVER, "dummy");
    if (SDL_Init(SDL_INIT_VIDEO) != 0) return 3;
    win = SDL_CreateWindow("test", 0, 0, (int)W, (int)H, SDL_WINDOW_HIDDEN);
    remove("test_pages.bat");
#ifdef _WIN32                                      // what an install's settings file says
    _putenv("LD_RES_TARGET=auto"); _putenv("PS3_SKIP_INTRO=once"); _putenv("PAD_BACKGROUND=1"); _putenv("GT5_LAUNCH_WINDOW=borderless");
#else
    setenv("LD_RES_TARGET", "auto", 1); setenv("PS3_SKIP_INTRO", "once", 1); setenv("PAD_BACKGROUND", "1", 1); setenv("GT5_LAUNCH_WINDOW", "borderless", 1);
#endif
    gt5_settings_init("test_pages.bat");
    gt5_setting_set("GT5_MENU_HINT", "shown");
    vulkan_start();
    gt5_menu_vk_init_info mi = {};
    mi.hwnd = win; mi.instance = inst; mi.physical_device = phys; mi.device = dev; mi.queue = queue; mi.queue_family = family;
    mi.get_instance_proc_addr = gipa; mi.queue_lock = [](int) {}; mi.width = W; mi.height = H; mi.version = "test";
    if (gt5_menu_vk_init(&mi) != 1) return 3;
    gt5_menu_vk_swapchain_usage(VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT);
    gt5_menu_vk_swapchain(VK_FORMAT_R8G8B8A8_UNORM, W, H, 3, img);
    scene();
    // a PC with everything: a fast wide card, two screens, HDR, a wheel and a controller
    for (const char* k : { "LD_RES_TARGET", "LD_SHADOWS", "LD_REFLECTIONS", "LD_AA", "LD_HDR", "LD_HDR_PAPER", "LD_FRAMEGEN" }) gt5_setting_enable(k, 1);
    for (const char* v : { "dlaa", "dlss_q", "dlss_b", "dlss_p", "dlss_u" }) gt5_setting_choice_enable("LD_AA", v, 1);
    gt5_setting_choice_enable("LD_HDR", "1", 1);
    gt5m::g_row_facts_also = [](gt5m::RowFacts* f) {
        f->vulkan = false; f->windows = true; f->made = 3;
        f->here = { 1, (int)W, (int)H, 240, true };
        f->screens = { f->here, { 2, 1920, 1080, 60, false } };
    };
    gt5_menu_wheel w = {};
    w.connected = 1; w.devices = 3;
    snprintf(w.name, sizeof w.name, "Logitech G29 Driving Force Racing Wheel");
    snprintf(w.device[0], sizeof w.device[0], "%s", w.name); snprintf(w.device[1], sizeof w.device[1], "Heusinkveld Sprint Pedals"); snprintf(w.device[2], sizeof w.device[2], "TH8A Shifter");
    gt5_menu_feed_wheel(&w);

    for (size_t at = 0; at < langs.size();) {
        const size_t end = std::min(langs.find(',', at), langs.size());
        s_lang = langs.substr(at, end - at);
        at = end + 1;
        gt5_setting_set("PS3_LANG", s_lang.c_str());
        pad.connected = 1; s_pad_kind = 3;
        gt5_menu_set_open(1);
        wait_ms(200);
        press(1 << 6); press(1 << 4);                          // the controller's symbols at the bottom
        const char* const page[] = { "graphics", "controls", "game", "all" };
        for (int p = 0; p < 3; p++) { gt5_menu_test_goto(p, 0); wait_ms(60); shoot(page[p]); }
        s_pad_kind = 2;
        for (int n = 1; n <= 12; n++) {                       // the long list, a screen of it at a time
            gt5_menu_test_goto(3, 0);
            wait_ms(30);
            static char was[64];
            for (int i = 1; i < n; i++) press(1 << 9, 30);     // R2: a group on
            gt5_menu_test_info ti;
            gt5_menu_test_info_get(&ti);
            if (n > 1 && !strcmp(was, ti.focus_key)) break;
            snprintf(was, sizeof was, "%s", ti.focus_key);
            wait_ms(500);
            char name[32];
            snprintf(name, sizeof name, "all_%02d", n);
            shoot(name);
            if (n == 11) break;
        }
        key(SDL_SCANCODE_DOWN);                                // the keyboard's names at the bottom
        gt5_menu_test_goto(1, 1); wait_ms(80); shoot("keys");
        gt5_menu_test_bind_row(3); wait_ms(40); shoot("keys_wait"); key(SDL_SCANCODE_ESCAPE);
        gt5_menu_test_goto(1, 2); wait_ms(80); shoot("wheel");
        s_pad_kind = 3; press(1 << 6); press(1 << 6);
        shoot("wheel_pad");
        gt5_menu_test_goto(3, 3); wait_ms(80); shoot("hud");
        gt5_menu_test_goto(0, 0); wait_ms(40);
        press(1 << 15); wait_ms(100); shoot("quit"); press(1 << 13);
        gt5_setting_set("LD_AA", "dlss_q"); gt5_setting_set("LD_FRAMEGEN", "1"); gt5_setting_set("PS3_CAR_DETAIL", "150"); wait_ms(100);
        shoot("graphics_changed");
        gt5_menu_stats full;                                   // frame generation on, and a screen the drawn frames fill
        gt5_menu_stats_clear(&full);
        full.fg_full = 1; full.display_hz = 60; gt5_menu_set_stats(&full); wait_ms(40);
        shoot("graphics_full");
        full.fg_full = 0; gt5_menu_set_stats(&full);
        gt5_setting_set("LD_AA", ""); gt5_setting_set("LD_FRAMEGEN", ""); gt5_setting_set("PS3_CAR_DETAIL", "");
        // the counter, over the game and over the menu
        s_card_busy = 63;
        const auto shown = [](int n) { for (int i = 0; i < n; i++) { GT5_MENU_SHOWN(0); SDL_Delay(i % 53 == 52 ? 15 : 6); } };
        gt5_setting_set("GT5_OSD", "1"); picture();
        for (int i = 0; i < 6; i++) { shown(60); picture(); }
        shoot("graphics_fps");
        gt5_menu_set_open(0); picture();
        shoot("fps");
        s_white = true; scene(); shoot("fps_white"); s_white = false; scene();
        gt5_setting_set("GT5_OSD", "2"); picture();
        for (int i = 0; i < 6; i++) { shown(60); picture(); }
        gt5_menu_notice(GT5_NOTICE_HUD, "Trophy earned\nThe Legend of the Highway Patrol", "\xE8\x8E\xB7\xE5\xBE\x97\xE5\xA5\x96\xE6\x9D\xAF\nThe Legend of the Highway Patrol", 0);
        shoot("details");
        gt5_menu_notice(GT5_NOTICE_HUD, nullptr, nullptr, 0);
        gt5_setting_set("GT5_OSD", "");
        ps3_ask q = {};
        q.what = PS3_ASK_NO_SPACE; q.buttons = PS3_ASK_OK; q.number = 34;
        const unsigned id = ps3_ask_open(&q);
        wait_ms(100); shoot("ask"); ps3_ask_close(id); wait_ms(60);
        sheet();
    }
    printf("%s\n", s_bad ? "FAILED" : "ok");
    fflush(stdout);
    _Exit(s_bad);
}
