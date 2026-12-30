// gt5_look_files.cpp - [looks2] the colour look's settings and files (job wlook, 17 Dec; ReShade-like looks asked for
// on Discord): gt5_menu.cpp asks read_settings() each time the settings change, and the result goes to the look's
// pass (gt5_look_dx12.cpp, DirectX 12). Everything here is off unless set; off = the picture as before.
//
//   GT5_LOOK           a named look: a colour table made of the numbers in gt5_look_grades.h (vivid, warm, cool, soft, mono, film,
//                      dramatic, faded, vintage, bleach, golden, night, teal, console), some with grain and darker corners
//   GT5_LOOK_COLOUR, _CONTRAST, _BRIGHT, _WARM, _PIXELS   the picture before it (from_settings, pixels_from_setting)
//   GT5_LOOK_GRAIN     film grain, percent (100 = strong: noise of 10 % of full white, new each frame)
//   GT5_LOOK_VIGNETTE  darker corners, percent (100 = the corners at 30 %)
//   GT5_LOOK_SHARPEN   sharpening, percent (100 = strong); limited by each pixel's neighbours: no rims
//   GT5_LOOK_LUT       a colour table: the name of a .cube file (3D, 2..64 a side) in GT5\looks
//   GT5_LOOK_LUT_MIX   how much of the table, percent (100 if not set)
//   GT5_LOOK_FILE      a saved look: the name of a .txt file in GT5\looks whose GT5_LOOK* lines are used instead of
//                      the settings above (the launcher's Colours > Save look writes one; a file can be shared)
//   GT5_MENU_STYLE     other colours for the game's menus: a table of ours, after the player's (gt5_menustyle.cpp)
//
// The looks folder is GT5\looks (next to settings.bat). Only names are taken from the settings and from look files,
// never paths: a look file someone shares can't make the game read anything outside that folder, and its lines can
// change nothing but the look. UTF-8.
#include "gt5_menu_win.h"

#include "gt5_look_files.h"
#include "gt5_look_dx12.h"
#include "gt5_look_grades.h"
#include "gt5_menustyle.h"
#include "gt5_settings.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <mutex>
#include <string>
#include <vector>

#ifndef _WIN32
#include <dirent.h>
#include <strings.h>
#define sscanf_s sscanf
#define SLASH "/"
static int fopen_s(FILE** f, const char* path, const char* mode) { *f = fopen(path, mode); return *f ? 0 : 1; }
#else
#define SLASH "\\"
#endif

namespace gt5look {
namespace {

const char* const k_keys[] = {"GT5_LOOK", "GT5_LOOK_COLOUR", "GT5_LOOK_CONTRAST", "GT5_LOOK_BRIGHT", "GT5_LOOK_WARM",
                              "GT5_LOOK_PIXELS", "GT5_LOOK_GRAIN", "GT5_LOOK_VIGNETTE", "GT5_LOOK_SHARPEN",
                              "GT5_LOOK_LUT", "GT5_LOOK_LUT_MIX"};
const int k_nkeys = (int)(sizeof k_keys / sizeof k_keys[0]);

struct Files {
    std::string file;               // GT5_LOOK_FILE as last read
    std::string vals[k_nkeys];      // its lines (only GT5_LOOK* keys), "" = not in the file
    bool file_ok = false;
    std::string text;               // the file's text as last read (its "in use" line only when it changes)
    ULONGLONG read_at = 0;          // when it was last read (GetTickCount64)
    std::string lut;                // the player's table (its name), "" = none
    std::vector<float> lut_rgb;     // its colours
    unsigned lut_n = 0;             // 0 = none, or its file can't be used
    std::string sent;               // which table is with the renderer: its name, or a style's
    std::string said;               // the last line written about the extras, to write it once
};
Files f;
// read_settings is called by gt5_menu.cpp's refresh_settings, which runs on the render thread (each frame) and on the
// window's thread (a key pressed while the menu is closed): one at a time, or the strings above could be torn.
std::mutex g_read_mx;

bool name_ok(const char* n)
{
    if (!n || !*n || strlen(n) > 120) return false;
    for (const char* p = n; *p; p++)
        if (*p == '\\' || *p == '/' || *p == ':' || (unsigned char)*p < 32) return false;
    return strcmp(n, ".") && strcmp(n, "..");
}

double num(const char* v, double if_unset)
{
    if (!v || !*v) return if_unset;
    char* e = nullptr;
    const double d = strtod(v, &e);
    return e != v && d == d ? d : if_unset;
}

bool read_file(const std::string& path, std::string* out, size_t cap)
{
    FILE* fp = nullptr;
    if (fopen_s(&fp, path.c_str(), "rb") || !fp) return false;
    out->clear();
    char buf[65536];
    size_t n;
    while ((n = fread(buf, 1, sizeof buf, fp)) > 0) {
        if (out->size() + n > cap) { fclose(fp); return false; }
        out->append(buf, n);
    }
    fclose(fp);
    return true;
}

// A look file's lines: KEY=VALUE (or set "KEY=VALUE", as settings.bat has them), # or REM for notes.
void load_look_file(const char* name)
{
    // The same saved look again (any setting changed, maybe every frame while a slider moves or a HUD piece is
    // dragged): the file is read at most once a second, and said in the log only when it changed.
    const bool same = f.file_ok && f.file == name;
    const ULONGLONG now = GetTickCount64();
    if (same && now - f.read_at < 1000) return;
    std::string text;
    const bool read = *name && name_ok(name) && read_file(looks_dir() + SLASH + name + ".txt", &text, 64 * 1024);
    if (same && read && text == f.text) { f.read_at = now; return; }
    f.file = name;
    f.file_ok = false;
    f.text.clear();
    for (std::string& v : f.vals) v.clear();
    if (!*name) return;
    if (!read) {
        fprintf(stderr, "[look] saved look \"%s\" isn't in the looks folder: the look settings are used\n", name);
        return;
    }
    f.text = text;
    f.read_at = now;
    size_t at = 0;
    while (at < text.size()) {
        size_t e = text.find('\n', at);
        if (e == std::string::npos) e = text.size();
        std::string l = text.substr(at, e - at);
        at = e + 1;
        while (!l.empty() && (l.back() == '\r' || l.back() == ' ' || l.back() == '"')) l.pop_back();
        size_t s = 0;
        while (s < l.size() && (l[s] == ' ' || l[s] == '\t' || l[s] == '@')) s++;
        if (!_strnicmp(l.c_str() + s, "set ", 4)) s += 4;
        while (s < l.size() && (l[s] == ' ' || l[s] == '"')) s++;
        const size_t eq = l.find('=', s);
        if (eq == std::string::npos) continue;
        const std::string key = l.substr(s, eq - s), val = l.substr(eq + 1);
        for (int i = 0; i < k_nkeys; i++)
            if (!_stricmp(key.c_str(), k_keys[i])) f.vals[i] = val.substr(0, 120);
    }
    f.file_ok = true;
    fprintf(stderr, "[look] saved look \"%s\" in use\n", name);
}

// The value in force: the saved look's line when one is chosen and has it, else the setting.
std::string get(int i)
{
    if (f.file_ok && !f.vals[i].empty()) return f.vals[i];
    if (f.file_ok) return "";               // a saved look leaves out what it doesn't say
    char b[160];
    gt5_setting_str(k_keys[i], b, sizeof b);
    return b;
}

void load_lut(const std::string& name)
{
    if (name == f.lut) return;
    f.lut = name;
    f.sent = "?";
    if (name.empty() && f.lut_n) fprintf(stderr, "[look] colour table off\n");
    f.lut_rgb.clear();
    f.lut_n = 0;
    if (name.empty()) return;
    std::string text, why;
    std::vector<float> rgb;
    unsigned n = 0;
    if (!name_ok(name.c_str()) || !read_file(looks_dir() + SLASH + name, &text, 16u << 20)) {
        fprintf(stderr, "[look] colour table \"%s\" isn't in the looks folder: no table\n", name.c_str());
        return;
    }
    if (!parse_cube(text.data(), text.size(), &rgb, &n, &why)) {
        fprintf(stderr, "[look] colour table \"%s\" not used: %s\n", name.c_str(), why.c_str());
        return;
    }
    fprintf(stderr, "[look] colour table \"%s\": %ux%ux%u\n", name.c_str(), n, n, n);
    f.lut_rgb.swap(rgb);
    f.lut_n = n;
}

// The table the picture goes through, to the renderer if it hasn't got it: the player's own, else the named look's; in the menus
// a style's with that one in it. Returns how much of it counts.
float send_lut(int style, const Grade* g, float mix)
{
    if (f.lut_n) g = nullptr;
    else mix = 1.0f;
    char b[96];
    snprintf(b, sizeof b, "%d/%.3f/%s/", style, style ? mix : 0.0f, g ? g->name : "");
    const std::string want = b + f.lut;
    if (want != f.sent) {
        std::vector<float> own, rgb;
        unsigned n = f.lut_n;
        const float* p = n ? f.lut_rgb.data() : nullptr;
        if (g) { grade_table(*g, &own, &n); p = own.data(); }
        if (style) {
            unsigned sn = 0;
            style_table(style, p, n, mix, &rgb, &sn);
            lut_set(rgb.data(), sn);
        } else if (n || lut_size()) lut_set(p, n);
        f.sent = want;
    }
    return style ? 1.0f : f.lut_n ? mix : g ? 1.0f : 0.0f;
}

}  // namespace

std::string looks_dir()
{
    std::string d = gt5_settings_path();
    const size_t s = d.find_last_of("\\/");
    d = s == std::string::npos ? std::string(".") : d.substr(0, s);
    return d + SLASH "looks";
}

bool parse_cube(const char* text, size_t len, std::vector<float>* rgb, unsigned* n_out, std::string* why)
{
    unsigned n = 0;
    float dmin[3] = {0, 0, 0}, dmax[3] = {1, 1, 1};
    rgb->clear();
    size_t at = 0, line = 0;
    while (at < len) {
        size_t e = at;
        while (e < len && text[e] != '\n') e++;
        std::string l(text + at, e - at);
        at = e + 1;
        line++;
        while (!l.empty() && isspace((unsigned char)l.back())) l.pop_back();
        size_t s = 0;
        while (s < l.size() && isspace((unsigned char)l[s])) s++;
        if (s == l.size() || l[s] == '#') continue;
        const char* p = l.c_str() + s;
        // The .cube words, written in small letters and compared without case: an upper-case literal of that shape
        // would count as a setting for GT5\scripts\settings_check.py.
        const auto kw = [p](const char* w) { return !_strnicmp(p, w, strlen(w)); };
        if (kw("title")) continue;
        if (kw("lut_1d_size")) { *why = "a 1D table; only 3D tables (LUT_3D_SIZE) are used"; return false; }
        if (kw("lut_3d_input_range")) { *why = "LUT_3D_INPUT_RANGE isn't supported"; return false; }
        if (kw("lut_3d_size")) {
            const int v = atoi(p + 11);
            if (v < 2 || v > 64) { *why = "its size isn't 2 to 64"; return false; }
            n = (unsigned)v;
            rgb->reserve(3 * (size_t)n * n * n);
            continue;
        }
        if (kw("domain_min") || kw("domain_max")) {
            float* d = kw("domain_min") ? dmin : dmax;
            if (sscanf_s(p + 10, "%f %f %f", &d[0], &d[1], &d[2]) != 3) { *why = "a DOMAIN line doesn't read"; return false; }
            continue;
        }
        if (isalpha((unsigned char)*p)) continue;   // another keyword: left out
        float c[3];
        if (sscanf_s(p, "%f %f %f", &c[0], &c[1], &c[2]) != 3) {
            char b[64];
            snprintf(b, sizeof b, "line %u doesn't read as three numbers", (unsigned)line);
            *why = b;
            return false;
        }
        if (!n) { *why = "colours come before LUT_3D_SIZE"; return false; }
        if (rgb->size() >= 3 * (size_t)n * n * n) { *why = "more colours than its size says"; return false; }
        for (int i = 0; i < 3; i++) rgb->push_back(c[i]);
    }
    for (int i = 0; i < 3; i++)
        if (fabsf(dmin[i]) > 1e-6f || fabsf(dmax[i] - 1.0f) > 1e-6f) { *why = "its DOMAIN isn't 0 to 1"; return false; }
    if (!n) { *why = "no LUT_3D_SIZE line"; return false; }
    if (rgb->size() != 3 * (size_t)n * n * n) {
        char b[96];
        snprintf(b, sizeof b, "%u colours where its size says %u", (unsigned)(rgb->size() / 3), n * n * n);
        *why = b;
        return false;
    }
    *n_out = n;
    return true;
}

bool read_settings(Params* out, bool menus)
{
    std::lock_guard<std::mutex> lk(g_read_mx);
    char b[160];
    gt5_setting_str("GT5_LOOK_FILE", b, sizeof b);
    if (f.file != b || f.file_ok) load_look_file(b);   // read again at each change: the file may have been saved again
    const Grade* g = grade_of(get(0).c_str());
    bool on = from_settings(num(get(1).c_str(), 100), num(get(2).c_str(), 100), num(get(3).c_str(), 0),
                            num(get(4).c_str(), 0), out);
    if (pixels_from_setting(get(5).c_str(), out)) on = true;
    const auto pct = [](double v) { return v != v ? 0.0f : (float)(v < 0.0 ? 0.0 : v > 100.0 ? 1.0 : v / 100.0); };
    out->grain = pct(num(get(6).c_str(), 0)) * 0.10f;
    out->vignette = pct(num(get(7).c_str(), 0)) * 0.70f;
    out->sharpen = pct(num(get(8).c_str(), 0));
    load_lut(get(9));
    if (f.lut_n) g = nullptr;                // a table of the player's own is the look
    if (g) {                                 // what the look brings along, where the player set nothing
        if (get(6).empty()) out->grain = g->grain * 0.10f;
        if (get(7).empty()) out->vignette = g->corners * 0.70f;
        if (g->rows && !(out->rows > 0.0f)) out->rows = (float)g->rows;
    }
    gt5_setting_str("GT5_MENU_STYLE", b, sizeof b);
    out->lut_mix = send_lut(menus ? style_of(b) : 0, g, pct(num(get(10).c_str(), 100)));
    const bool extra = out->grain > 0.0f || out->vignette > 0.0f || out->sharpen > 0.0f || out->lut_mix > 0.0f;
    snprintf(b, sizeof b, "grain %.3f, vignette %.2f, sharpen %.2f, colour table %.2f", out->grain, out->vignette,
             out->sharpen, out->lut_mix);
    if (extra && f.said != b) fprintf(stderr, "[look] also: %s\n", b);
    f.said = extra ? b : "";
    return on || extra;
}

int list_files(const char* ext, char (*names)[64], int max)
{
#ifndef _WIN32
    DIR* const dir = opendir(looks_dir().c_str());
    if (!dir) return 0;
    int n = 0;
    const size_t el = strlen(ext);
    for (struct dirent* e; n < max && (e = readdir(dir)) != nullptr; ) {
        size_t l = strlen(e->d_name);
        if (l <= el || strcasecmp(e->d_name + l - el, ext)) continue;
        if (!strcmp(ext, ".txt")) l -= el;
        if (l >= 64) continue;
        memcpy(names[n], e->d_name, l);
        names[n++][l] = 0;
    }
    closedir(dir);
#else
    WIN32_FIND_DATAA fd;
    const std::string pat = looks_dir() + "\\*" + ext;
    HANDLE h = FindFirstFileA(pat.c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return 0;
    int n = 0;
    const size_t el = strlen(ext);
    do {
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        size_t l = strlen(fd.cFileName);
        if (l <= el || _stricmp(fd.cFileName + l - el, ext)) continue;
        if (!strcmp(ext, ".txt")) l -= el;       // a saved look goes by its name alone
        if (l >= 64) continue;                   // a row holds 63 characters; a longer .cube name ran into the next one
        memcpy(names[n], fd.cFileName, l);
        names[n][l] = 0;
        n++;
    } while (n < max && FindNextFileA(h, &fd));
    FindClose(h);
#endif
    // in name order (FindFirstFile's order is the folder's)
    for (int i = 1; i < n; i++)
        for (int j = i; j > 0 && _stricmp(names[j - 1], names[j]) > 0; j--) {
            char t[64];
            memcpy(t, names[j], 64); memcpy(names[j], names[j - 1], 64); memcpy(names[j - 1], t, 64);
        }
    return n;
}

}  // namespace gt5look
