// gt5_photo.cpp - [photo] Photo Mode in the free camera, in any race or replay, Arcade included (asked for on
// 17 Dec 2026; GT5's own Photo Mode is only in GT Mode's replays and Photo Travel). UTF-8.
//
// The player: in the free camera (F6), P (or Triangle) opens a small panel at the bottom. While it is open the
// picture on the screen is the photo as it will be saved: the free camera draws the scene again and again
// from points spread over a lens's opening, each picture moved by a fraction of a pixel, and the average so far
// is shown in its place. What lies at the focus distance stays sharp; with the opening wider (a smaller
// f-number) what is nearer or farther blurs as through a real lens, and the edges come out smooth. Moving the
// camera starts the average again. Enter, F8 or Cross saves it: a 16-bit PNG (the average of many pictures
// has more than 8 bits of colour), GT5_<date>_<time>_photo.png in the screenshot folder, and, when a crop, a
// border or a caption is chosen, a framed copy beside it (gt5_photo_file.cpp). The keys: 1 and 2 focus nearer
// and farther, 3 and 4 less and more blur, Z and C tilt the camera (the free camera's own), P or Esc close.
// The HUD is hidden while the panel is open and comes back when it closes.
//
// Pause the race or the replay first: a running one blurs whatever moves, as the pictures are taken one frame
// after another. No shutter time of its own: at 60 pictures a second a "long exposure" would show a car as
// a row of copies, not as a blur.
//
// How the frames line up. The free camera takes the lens point it is given (gt5_freecam_lens) at the first view
// or projection the game asks for in a frame, and keeps it for the whole frame. This file gives a new point
// every GT5_PHOTO_HOLD pictures sent to the window (2 unless set) and adds in only the last picture of each
// point: that picture was drawn with one point throughout, however many frames the game's pictures lag
// behind. A run of pictures after the camera moved is let go first (the settle).
//
// Direct3D 12 with frame generation off only (the pass is drawn in gt5_menu_overlay_blit, which frame
// generation and Vulkan don't use): elsewhere the panel says so in a line and nothing else happens.
#include "gt5_menu_internal.h"
#include "gt5_photo.h"
#include "gt5_photo_file.h"
#include "../gt5_photo_math.h"

#include <atomic>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

// GT5/src/gt5_freecam.cpp
extern "C" int gt5_freecam_state(void);        // 0 off, 1 starting, 2 on
extern "C" void gt5_freecam_lens(double ox_m, double oy_m, double focus_m, double jx, double jy);
extern "C" unsigned gt5_freecam_moves(void);
extern "C" int gt5_freecam_pose(double pose[7]);
// ps3recomp libs/input/cellPad.c: 1 paused, 0 running, -1 not known or not a driven race
extern "C" int cellPad_race_pause_state(void);
extern "C" volatile long g_gt5_hud_hidden;     // gt5_menu.cpp [hudoff]

namespace gt5m {
namespace {

// The f-numbers the keys and the controller step through; 0 = no blur (the edges are still smoothed).
const double kStops[] = { 0.0, 16.0, 11.0, 8.0, 5.6, 4.0, 2.8, 2.0, 1.4, 1.0, 0.7, 0.5 };
const int kStopCount = (int)(sizeof kStops / sizeof kStops[0]);
const double kFocusMin = 0.3, kFocusMax = 2000.0;

struct Photo {
    SRWLOCK lk = SRWLOCK_INIT;                 // the settings below and the last file's name
    std::atomic<bool> panel{false};
    std::atomic<bool> renderer{false};         // a renderer that takes photos has started (photo_renderer)
    std::atomic<unsigned long long> plan_tick{0};   // GetTickCount64() of the renderer's last photo_plan
    std::atomic<unsigned long long> open_tick{0};
    std::atomic<unsigned> gen{1};              // the lens or the count changed: the average starts again
    std::atomic<int> take{0};                  // a save is wanted (when the average is whole)
    std::atomic<int> saving{0};
    std::atomic<unsigned> n{0}, target{64};    // pictures in the average, and how many it takes
    // the settings (under lk)
    double focus = 6.0;
    double fnum = 0.0;
    int samples = 64, hold = 2;
    char crop[16] = "", border[16] = "", caption[260] = "";
    double read_t = -10.0;
    // the renderer's side (its thread only)
    unsigned seen_moves = 0, seen_gen = 0, w = 0, h = 0, k = 0, held = 0, settle = 0;
    bool lens_set = false;
    // what is being written (under lk)
    wchar_t folder[520] = L"screenshots";
    SYSTEMTIME when = {};
    double saved_fnum = 0.0, saved_focus = 0.0;
    unsigned saved_n = 0;
    char saved_crop[16] = "", saved_border[16] = "", saved_caption[260] = "";
    char last[200] = "";
    unsigned long long last_tick = 0;
    bool last_ok = true;
    // the HUD, hidden by the panel
    bool hud_ours = false;
    // the controller (its feed's thread)
    unsigned pad_prev = 0;
    unsigned long long pad_t = 0, sel_t = 0;
    bool sel_alone = false;
    std::atomic<bool> pad_last{false};         // the last photo key came from the controller (the panel's help line)
    std::atomic<bool> aperture_dirty{false};   // the keys changed the opening: written to settings.bat on the menu's thread
};
Photo p;

const char* TX(const char* en, const char* zh) { return menu_text(en, zh); }

// The notice's first line, fixed, so the menu's other languages find it (a notice's first line is looked up).
[[maybe_unused]] const char* const kPhotoNotices[][2] = {
    { "Photo saved", "照片已保存" },
};

double clampd(double v, double lo, double hi) { return v < lo ? lo : v > hi ? hi : v; }

bool camera_on() { return gt5_freecam_state() == 2; }

// The settings from settings.bat (the F1 rows and the launcher write them), at most twice a second.
void read_settings(bool now)
{
    const double t = now_s();
    AcquireSRWLockExclusive(&p.lk);
    if (!now && t - p.read_t < 0.5) { ReleaseSRWLockExclusive(&p.lk); return; }
    p.read_t = t;
    char b[64];
    gt5_setting_str("GT5_PHOTO_APERTURE", b, sizeof b);
    const double f = p.aperture_dirty.load() ? p.fnum : b[0] ? clampd(atof(b), 0.0, 64.0) : 0.0;   // a key's change not written yet wins
    int n = gt5_setting_int("GT5_PHOTO_SAMPLES", 64);
    n = n <= 16 ? 16 : n <= 32 ? 32 : n <= 64 ? 64 : n <= 128 ? 128 : 256;
    int hold = gt5_setting_int("GT5_PHOTO_HOLD", 2);
    hold = hold < 1 ? 1 : hold > 8 ? 8 : hold;
    const bool changed = f != p.fnum || n != p.samples || hold != p.hold;
    p.fnum = f; p.samples = n; p.hold = hold;
    gt5_setting_str("GT5_PHOTO_CROP", p.crop, sizeof p.crop);
    gt5_setting_str("GT5_PHOTO_BORDER", p.border, sizeof p.border);
    gt5_setting_str("GT5_PHOTO_CAPTION", p.caption, sizeof p.caption);
    ReleaseSRWLockExclusive(&p.lk);
    if (changed) p.gen.fetch_add(1);
}

void hud_restore()
{
    if (p.hud_ours && g_gt5_hud_hidden) InterlockedExchange(&g_gt5_hud_hidden, 0);
    p.hud_ours = false;
}

void open_panel()
{
    AcquireSRWLockExclusive(&p.lk);
    p.read_t = -10.0;   // the settings are read again with the next picture (the renderer's thread)
    ReleaseSRWLockExclusive(&p.lk);
    if (!g_gt5_hud_hidden) { InterlockedExchange(&g_gt5_hud_hidden, 1); p.hud_ours = true; }
    p.take.store(0);
    p.open_tick.store(GetTickCount64());
    p.gen.fetch_add(1);
    p.panel.store(true);
    fprintf(stderr, "[photo] Photo Mode open\n");
}

void close_panel()
{
    if (!p.panel.exchange(false)) return;
    p.take.store(0);
    hud_restore();
    fprintf(stderr, "[photo] Photo Mode closed\n");
}

// The opening one stop wider (+1: more blur) or narrower (-1), wrapping when asked to; kept in settings.bat.
void step_aperture(int dir, bool wrap)
{
    AcquireSRWLockExclusive(&p.lk);
    int i = 0;
    for (int k = 0; k < kStopCount; k++) if (fabs(kStops[k] - p.fnum) < 0.05) i = k;
    i += dir;
    if (i >= kStopCount) i = wrap ? 0 : kStopCount - 1;
    if (i < 0) i = 0;
    p.fnum = kStops[i];
    ReleaseSRWLockExclusive(&p.lk);
    p.aperture_dirty.store(true);   // kept in settings.bat by photo_panel_shown(), on the menu's own thread
    p.gen.fetch_add(1);
}

// The opening the keys chose, into settings.bat (the menu's thread, as the F1 rows write it). The value goes in
// before the mark comes off, so read_settings() never takes the old one back.
void aperture_keep()
{
    if (!p.aperture_dirty.load()) return;
    AcquireSRWLockShared(&p.lk);
    const double f = p.fnum;
    ReleaseSRWLockShared(&p.lk);
    char v[16];
    if (f > 0.0) snprintf(v, sizeof v, "%g", f);
    else v[0] = 0;
    gt5_setting_set("GT5_PHOTO_APERTURE", v);
    p.aperture_dirty.store(false);
}

void scale_focus(double k)
{
    AcquireSRWLockExclusive(&p.lk);
    p.focus = clampd(p.focus * k, kFocusMin, kFocusMax);
    ReleaseSRWLockExclusive(&p.lk);
    p.gen.fetch_add(1);
}

void take()
{
    if (p.saving.load()) return;
    p.take.store(1);
}

// The free camera is given picture k's point of the lens.
void set_lens(unsigned k, double fnum, double focus, unsigned w, unsigned h)
{
    double pose[7];
    const double fov = gt5_freecam_pose(pose) ? pose[6] : 60.0;
    double ox, oy, px, py;
    gt5photomath::lens_sample(k, gt5photomath::aperture_radius_m(fov, fnum), &ox, &oy, &px, &py);
    gt5_freecam_lens(ox, oy, focus, w ? 2.0 * px / w : 0.0, h ? 2.0 * py / h : 0.0);
    p.lens_set = true;
}

void lens_off()
{
    if (!p.lens_set) return;
    gt5_freecam_lens(0.0, 0.0, 0.0, 0.0, 0.0);
    p.lens_set = false;
}

const gt5_choice k_ch_aperture[] = {
    { "",    "Off: all sharp", "关：全部清晰", 0 },
    { "16",  "f/16", "f/16", 0 },
    { "11",  "f/11", "f/11", 0 },
    { "8",   "f/8", "f/8", 0 },
    { "5.6", "f/5.6", "f/5.6", 0 },
    { "4",   "f/4", "f/4", 0 },
    { "2.8", "f/2.8", "f/2.8", 0 },
    { "2",   "f/2", "f/2", 0 },
    { "1.4", "f/1.4", "f/1.4", 0 },
    { "1",   "f/1", "f/1", 0 },
    { "0.7", "f/0.7", "f/0.7", 0 },
    { "0.5", "f/0.5", "f/0.5", 0 },
};
const gt5_choice k_ch_samples[] = {
    { "16",  "16", "16", 0 },
    { "32",  "32", "32", 0 },
    { "",    "64", "64", 0 },
    { "128", "128", "128", 0 },
    { "256", "256", "256", 0 },
};
const gt5_choice k_ch_crop[] = {             /* (launcher) pcrop */
    { "",     "Whole picture", "完整画面", 0 },
    { "4:5",  "4:5", "4:5", 0 },
    { "1:1",  "1:1", "1:1", 0 },
    { "3:2",  "3:2", "3:2", 0 },
    { "16:9", "16:9", "16:9", 0 },
    { "21:9", "21:9", "21:9", 0 },
    { "9:16", "9:16", "9:16", 0 },
};
const gt5_choice k_ch_border[] = {           /* (launcher) pborder */
    { "",        "None", "无", 0 },
    { "white",   "White", "白色", 0 },
    { "black",   "Black", "黑色", 0 },
    { "gallery", "Wide white margin", "宽白边", 0 },
};
const gt5_choice k_ch_caption[] = {          /* (launcher) pcaption */
    { "",     "None", "无", 0 },
    { "date", "Date and time", "日期和时间", 0 },
};
const gt5_setting_def k_photo_rows[] = {
    { "GT5_PHOTO_APERTURE", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_GAME, 0, "",
      "Photo Mode: lens opening", "照片模式：光圈",
      "In the free camera, P or Triangle opens Photo Mode. A wider opening (a smaller f-number) blurs what is nearer or farther than the focus, as a real lens does. Off: everything sharp, edges smoothed. Keys 3 and 4 change it there too.",
      "在自由视角中按 P 或三角键打开照片模式。光圈越大（f 值越小），比焦点近或远的部分越模糊，与真实镜头一样。关：全部清晰，边缘平滑。在照片模式中也可用 3 和 4 键调整。",
      NULL, NULL, 0, 0, 0, 0, NULL, k_ch_aperture, (int)(sizeof k_ch_aperture / sizeof k_ch_aperture[0]) },
    { "GT5_PHOTO_SAMPLES", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_GAME, 0, "",
      "Photo Mode: pictures per photo", "照片模式：每张照片的画面数",
      "A photo is the average of this many pictures, each from another point of the lens. More gives a smoother blur and takes longer: 64 take about two seconds.",
      "一张照片是这么多画面的平均，每个画面来自镜头上的不同位置。越多模糊越平滑，耗时也越长：64 张约需两秒。",
      NULL, NULL, 0, 0, 0, 0, NULL, k_ch_samples, (int)(sizeof k_ch_samples / sizeof k_ch_samples[0]) },
    { "GT5_PHOTO_CROP", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_GAME, 0, "",
      "Photos: crop", "照片：裁切",
      "Photos and F8 screenshots also get a framed copy beside them with this crop, the border and the caption. The original file stays as it is.",
      "照片和 F8 截图旁会另存一份带此裁切、边框和说明文字的副本。原文件保持不变。",
      NULL, NULL, 0, 0, 0, 0, NULL, k_ch_crop, (int)(sizeof k_ch_crop / sizeof k_ch_crop[0]) },
    { "GT5_PHOTO_BORDER", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_GAME, 0, "",
      "Photos: border", "照片：边框",
      NULL, NULL,
      NULL, NULL, 0, 0, 0, 0, NULL, k_ch_border, (int)(sizeof k_ch_border / sizeof k_ch_border[0]) },
    { "GT5_PHOTO_CAPTION", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_GAME, 0, "",
      "Photos: caption", "照片：说明文字",
      "Your own text can be set in the launcher (Photos) or as GT5_PHOTO_CAPTION in settings.bat; {date} in it becomes the date.",
      "可在启动器（照片）或 settings.bat 的 GT5_PHOTO_CAPTION 中设置自己的文字；其中的 {date} 会替换为日期。",
      NULL, NULL, 0, 0, 0, 0, NULL, k_ch_caption, (int)(sizeof k_ch_caption / sizeof k_ch_caption[0]) },
};

}  // namespace

// ---- the keys and the controller ---------------------------------------------------------------------------

bool photo_key(unsigned vk, bool repeat)
{
    if (!camera_on()) { close_panel(); return false; }
    p.pad_last.store(false);
    if (!p.panel.load()) {
        if (vk == 'P' && !repeat) { open_panel(); return true; }
        return false;
    }
    switch (vk) {
    case 'P': case VK_ESCAPE: if (!repeat) close_panel(); return true;
    case '1': scale_focus(repeat ? 1.0 / 1.025 : 1.0 / 1.05); return true;   // held: about 2x a second
    case '2': scale_focus(repeat ? 1.025 : 1.05); return true;
    case '3': if (!repeat) step_aperture(-1, false); return true;
    case '4': if (!repeat) step_aperture(+1, false); return true;
    case VK_RETURN: if (!repeat) take(); return true;
    default: return false;
    }
}

bool photo_take_key()
{
    if (!p.panel.load() || !camera_on()) return false;
    take();
    return true;
}

void photo_pad(bool usable, unsigned buttons)
{
    const unsigned long long now = GetTickCount64();
    const double dt = p.pad_t && now > p.pad_t ? (double)(now - p.pad_t) / 1000.0 : 0.0;
    p.pad_t = now;
    const unsigned pressed = buttons & ~p.pad_prev, released = p.pad_prev & ~buttons;
    p.pad_prev = buttons;
    // Select changes the opening when it is let go after a short press with no other button: held with Start it
    // is the menu's own pair (GT5_MENU_PAD), which must not change anything here.
    if ((pressed & 1u) && buttons == 1u) { p.sel_alone = true; p.sel_t = now; }
    else if (buttons & ~1u) p.sel_alone = false;
    const bool sel_tap = (released & 1u) && p.sel_alone && now - p.sel_t < 450;
    if (released & 1u) p.sel_alone = false;
    if (!usable || !camera_on()) { p.sel_alone = false; return; }
    if (pressed) p.pad_last.store(true);
    // CELL_PAD_CTRL_*: select 1<<0, triangle 1<<12, circle 1<<13, cross 1<<14, square 1<<15
    if (pressed & (1u << 12)) { if (p.panel.load()) close_panel(); else open_panel(); return; }
    if (!p.panel.load()) return;
    if (pressed & (1u << 14)) take();
    if (sel_tap) step_aperture(+1, true);   // the next stop, round to "off" after the widest
    if (dt > 0.0 && dt < 0.25) {
        if (buttons & (1u << 15)) scale_focus(exp(-0.9 * dt));   // Square: nearer (half the distance in ~0.8 s)
        if (buttons & (1u << 13)) scale_focus(exp(0.9 * dt));    // Circle: farther
    }
}

bool photo_panel_shown()
{
    aperture_keep();
    if (p.panel.load() && !camera_on()) close_panel();   // the free camera went off (or the race ended)
    return p.panel.load();
}

const gt5_setting_def* photo_rows(int* n)
{
    if (n) *n = (int)(sizeof k_photo_rows / sizeof k_photo_rows[0]);
    return k_photo_rows;
}

// ---- the renderer's side ------------------------------------------------------------------------------------

void photo_renderer(bool can) { p.renderer.store(can); }

bool photo_wanted() { return p.panel.load() || p.lens_set; }

void photo_plan(unsigned w, unsigned h, gt5photogpu::Frame* f)
{
    *f = gt5photogpu::Frame();
    p.plan_tick.store(GetTickCount64());
    if (!p.panel.load() || !camera_on()) { lens_off(); p.n.store(0); return; }
    read_settings(false);
    AcquireSRWLockShared(&p.lk);
    const double focus = p.focus, fnum = p.fnum;
    const unsigned samples = (unsigned)p.samples, hold = (unsigned)p.hold;
    char crop[16];
    memcpy(crop, p.crop, sizeof crop);
    ReleaseSRWLockShared(&p.lk);
    // The crop's guide: the part a framed copy keeps.
    gt5photofile::Look look;
    gt5photofile::look_from_settings(crop, "", "", &look);
    if (look.crop != gt5photofile::CROP_NONE && w && h) {
        unsigned x, y, cw, ch;
        gt5photofile::crop_rect(look.crop, w, h, &x, &y, &cw, &ch);
        f->crop[0] = (float)x; f->crop[1] = (float)y; f->crop[2] = (float)(x + cw); f->crop[3] = (float)(y + ch);
    }
    const unsigned moves = gt5_freecam_moves(), g = p.gen.load();
    if (moves != p.seen_moves || g != p.seen_gen || w != p.w || h != p.h || !p.lens_set) {
        p.seen_moves = moves; p.seen_gen = g; p.w = w; p.h = h;
        p.k = 0; p.held = 0; p.settle = 2 + hold;
        p.n.store(0);
        p.target.store(samples);
        set_lens(0, fnum, focus, w, h);
    }
    const unsigned n = p.n.load();
    if (n >= samples) {
        f->preview = true;
        if (p.take.load() && !p.saving.load()) {
            p.take.store(0);
            p.saving.store(1);
            f->save = true;
            AcquireSRWLockExclusive(&p.lk);
            core_shot_folder(p.folder, sizeof p.folder / sizeof p.folder[0]);
            GetLocalTime(&p.when);
            p.saved_fnum = fnum; p.saved_focus = focus; p.saved_n = n;
            memcpy(p.saved_crop, p.crop, sizeof p.saved_crop);
            memcpy(p.saved_border, p.border, sizeof p.saved_border);
            memcpy(p.saved_caption, p.caption, sizeof p.saved_caption);
            ReleaseSRWLockExclusive(&p.lk);
        }
        return;
    }
    if (p.settle) { p.settle--; return; }
    if (++p.held >= hold) {
        p.held = 0;
        f->accumulate = true;
        f->weight = 1.0f / (float)(n + 1);
        p.n.store(n + 1);
        p.k++;
        set_lens(n + 1 < samples ? p.k : 0, fnum, focus, w, h);   // the whole photo: back to the middle of the lens
    }
    f->preview = f->accumulate || n > 0;
}

void photo_save_failed()
{
    fprintf(stderr, "[photo] the photo could not be read back from the graphics card\n");
    p.saving.store(0);
    AcquireSRWLockExclusive(&p.lk);
    p.last_ok = false;
    p.last[0] = 0;
    p.last_tick = GetTickCount64();
    ReleaseSRWLockExclusive(&p.lk);
}

// On gt5_photo_dx12.cpp's thread: the photo's rows in light, to the files.
void photo_written(const float* rgba, unsigned w, unsigned h, size_t pitch)
{
    AcquireSRWLockShared(&p.lk);
    std::wstring folder = p.folder;
    const SYSTEMTIME when = p.when;
    const double fnum = p.saved_fnum, focus = p.saved_focus;
    const unsigned n = p.saved_n;
    std::string crop = p.saved_crop, border = p.saved_border, caption = p.saved_caption;
    ReleaseSRWLockShared(&p.lk);
    bool ok = false;
    std::filesystem::path file, framed;
    if (rgba && w && h) {
        std::vector<uint16_t> rgb16;
        std::vector<uint8_t> bgr;
        try { rgb16.resize((size_t)w * h * 3); bgr.resize((size_t)w * h * 3); } catch (...) { rgb16.clear(); }
        if (!rgb16.empty()) {
            // The screen's curve back on, at 16 bits; and an 8-bit copy for the framed picture.
            for (unsigned y = 0; y < h; y++) {
                const float* src = rgba + (size_t)y * pitch;
                uint16_t* d16 = &rgb16[(size_t)y * w * 3];
                uint8_t* d8 = &bgr[(size_t)y * w * 3];
                for (unsigned x = 0; x < w; x++, src += 4, d16 += 3, d8 += 3) {
                    for (int c = 0; c < 3; c++) {
                        const double v = gt5photomath::linear_to_srgb((double)src[c]);
                        d16[c] = (uint16_t)(v * 65535.0 + 0.5);
                    }
                    d8[0] = (uint8_t)((d16[2] * 255u + 32767u) / 65535u);
                    d8[1] = (uint8_t)((d16[1] * 255u + 32767u) / 65535u);
                    d8[2] = (uint8_t)((d16[0] * 255u + 32767u) / 65535u);
                }
            }
            ok = gt5photofile::free_name(folder, when, L"_photo", &file) && gt5photofile::write_png16(file, rgb16.data(), w, h);
            gt5photofile::Look look;
            if (ok && gt5photofile::look_from_settings(crop.c_str(), border.c_str(), caption.c_str(), &look))
                gt5photofile::write_framed(file, look, bgr.data(), w, h, when, &framed);
        }
    }
    const std::string name = ok ? gt5photofile::utf8(file.filename().wstring()) : std::string();
    if (ok) {
        fprintf(stderr, "[photo] %s (%ux%u, 16 bits a colour, %u pictures, %s%.1f, focus %.1f m)%s%s\n",
                gt5photofile::utf8(file.wstring()).c_str(), w, h, n, fnum > 0.0 ? "f/" : "no blur", fnum > 0.0 ? fnum : 0.0, focus,
                framed.empty() ? "" : "; framed copy ", framed.empty() ? "" : gt5photofile::utf8(framed.filename().wstring()).c_str());
        char en[240], zh[240];
        snprintf(en, sizeof en, "Photo saved\n%.180s", name.c_str());
        snprintf(zh, sizeof zh, "照片已保存\n%.180s", name.c_str());
        gt5_menu_notice(GT5_NOTICE_HUD, en, zh, 4000);
    } else {
        fprintf(stderr, "[photo] the photo could not be written to %s\n", gt5photofile::utf8(folder).c_str());
        gt5_menu_notice(GT5_NOTICE_HUD, "Photo not saved: the log says why", "照片未保存：原因见日志", 5000);
    }
    AcquireSRWLockExclusive(&p.lk);
    p.last_ok = ok;
    snprintf(p.last, sizeof p.last, "%s", name.c_str());
    p.last_tick = GetTickCount64();
    ReleaseSRWLockExclusive(&p.lk);
    p.saving.store(0);
}

// [shot] The screenshot key's picture, written: a framed copy beside it when a crop, a border or a caption is
// chosen (gt5_shot_dx12.cpp's thread).
void photo_shot_framed(const std::filesystem::path& file, const uint8_t* bgr, unsigned w, unsigned h)
{
    char crop[16], border[16], caption[260];
    gt5_setting_str("GT5_PHOTO_CROP", crop, sizeof crop);
    gt5_setting_str("GT5_PHOTO_BORDER", border, sizeof border);
    gt5_setting_str("GT5_PHOTO_CAPTION", caption, sizeof caption);
    gt5photofile::Look look;
    if (!bgr || !gt5photofile::look_from_settings(crop, border, caption, &look)) return;
    SYSTEMTIME when;
    GetLocalTime(&when);
    std::filesystem::path out;
    if (gt5photofile::write_framed(file, look, bgr, w, h, when, &out))
        fprintf(stderr, "[photo] framed copy %s\n", gt5photofile::utf8(out.filename().wstring()).c_str());
    else
        fprintf(stderr, "[photo] the framed copy of %s could not be written\n", gt5photofile::utf8(file.filename().wstring()).c_str());
}

// ---- the panel ----------------------------------------------------------------------------------------------

void ui_build_photo()
{
    const ImGuiIO& io = ImGui::GetIO();
    const float sc = ui.scale > 0.0f ? ui.scale : 1.0f;
    AcquireSRWLockShared(&p.lk);
    const double focus = p.focus, fnum = p.fnum;
    char last[200];
    memcpy(last, p.last, sizeof last);
    const bool last_ok = p.last_ok;
    const unsigned long long last_tick = p.last_tick;
    ReleaseSRWLockShared(&p.lk);
    const unsigned long long now = GetTickCount64();
    const bool live = p.renderer.load() && now - p.plan_tick.load() < 1000;
    const unsigned n = p.n.load(), target = p.target.load();

    ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x * 0.5f, io.DisplaySize.y - 18.0f * sc), ImGuiCond_Always, ImVec2(0.5f, 1.0f));
    ImGui::SetNextWindowBgAlpha(0.72f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(16.0f * sc, 10.0f * sc));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::Begin("##photo", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings |
                                     ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoMove);
    const ImVec4 text(232 / 255.f, 234 / 255.f, 240 / 255.f, 1.0f), dim(150 / 255.f, 156 / 255.f, 172 / 255.f, 1.0f),
                 good(110 / 255.f, 205 / 255.f, 130 / 255.f, 1.0f), next(240 / 255.f, 180 / 255.f, 70 / 255.f, 1.0f);
    char line[256];
    if (fnum > 0.0) snprintf(line, sizeof line, "%s   %s %.1f m   f/%g", TX("Photo Mode", "照片模式"), TX("Focus", "对焦"), focus, fnum);
    else snprintf(line, sizeof line, "%s   %s %.1f m   %s", TX("Photo Mode", "照片模式"), TX("Focus", "对焦"), focus, TX("no blur", "无虚化"));
    ImGui::TextColored(text, "%s", line);
    if (!live && now - p.open_tick.load() > 600) {
        ImGui::TextColored(next, "%s", TX("Photo Mode works with DirectX 12 and frame generation off.", "照片模式需要 DirectX 12 并关闭帧生成。"));
    } else {
        const float frac = target ? (float)n / (float)target : 0.0f;
        snprintf(line, sizeof line, "%u / %u", n, target);
        ImGui::PushStyleColor(ImGuiCol_PlotHistogram, n >= target ? good : ImVec4(64 / 255.f, 140 / 255.f, 230 / 255.f, 1.0f));
        ImGui::ProgressBar(frac > 1.0f ? 1.0f : frac, ImVec2(360.0f * sc, 0.0f), line);
        ImGui::PopStyleColor();
        if (p.saving.load()) ImGui::TextColored(dim, "%s", TX("Saving...", "正在保存..."));
        else if (last_tick && now - last_tick < 4000) {
            if (last_ok) ImGui::TextColored(good, "%s  %s", TX("Saved", "已保存"), last);
            else ImGui::TextColored(next, "%s", TX("Photo not saved: the log says why", "照片未保存：原因见日志"));
        } else if (p.take.load()) ImGui::TextColored(dim, "%s", TX("Saved when the photo is complete", "照片完成后保存"));
        else if (cellPad_race_pause_state() == 0) ImGui::TextColored(next, "%s", TX("Pause the race first for a sharp photo", "先暂停比赛，照片才清晰"));
        else if (n >= target) ImGui::TextColored(good, "%s", TX("Ready: Enter, F8 or Cross saves it", "就绪：按回车、F8 或叉键保存"));
        else ImGui::TextColored(dim, "%s", TX("Hold the camera still", "请保持镜头静止"));
    }
    ImGui::TextColored(dim, "%s", !p.pad_last.load()
        ? TX("1 2 focus   3 4 blur   Z C tilt   Enter save   P close", "1 2 对焦   3 4 虚化   Z C 倾斜   回车 保存   P 关闭")
        : TX("Square Circle focus   Select blur   Left Right tilt   Cross save   Triangle close", "方块 圆圈 对焦   选择键 虚化   左 右 倾斜   叉 保存   三角 关闭"));
    ImGui::End();
    ImGui::PopStyleVar(2);
}

}  // namespace gt5m
