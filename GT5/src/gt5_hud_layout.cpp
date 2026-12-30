// [hudlay] The race display's pieces as the player has placed them (see gt5_hud_layout.h).
//
// GT5_HUD_THEME   ""          = as the game (also "gt5")
//                 clean       = no list of drivers, G bar, pedal row piece or boost; the lap time in the middle fainter
//                 corner      = the round dials and the digital speed in the bottom right corner
//                 photo       = everything hidden (the F7 key hides the game's menus too)
//                 widecentre  = the pieces at the sides 160 points nearer the middle, the round dials a little smaller
//                 other       = GT5\hud\<name>.txt, a theme of the player's (the menu's "Save as a theme" writes one)
// GT5_HUD_LAYOUT  the player's own changes on top of the theme, one piece after another:
//                 piece:across,down,size,opacity[,hide] or piece:hide, separated by ";" (the menu writes it)
//
// A theme file is plain text, one piece a line ("piece = across, down, size %, opacity %" or "piece = hide"),
// "#" starts a comment; pieces it doesn't name stay as the game has them, names it doesn't know are skipped (a
// theme made by a later version still loads). The pieces' names are in k_pieces below and in docs\SETTINGS.md.
#include "gt5_hud_layout.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>
#include <filesystem>
#include <mutex>
#include <string>
#include <vector>

#ifndef GT5_HUDLAY_TEST
extern "C" size_t gt5_setting_str(const char* key, char* buf, size_t cap);
extern "C" int gt5_setting_set(const char* key, const char* value);
extern "C" void gt5_settings_on_change(const char* key,
                                       void (*fn)(const char* key, const char* old_value, const char* new_value, void* user),
                                       void* user);
#else
// the unit test's stand-ins (tools\hudlay_test.cpp)
extern "C" size_t gt5_setting_str(const char* key, char* buf, size_t cap);
extern "C" int gt5_setting_set(const char* key, const char* value);
extern "C" void gt5_settings_on_change(const char*, void (*)(const char*, const char*, const char*, void*), void*);
#endif

namespace {

// The pieces. GT5's own: the race display's widgets by the names its code asks for (Europe 1.00 0x000484E8 fills
// them in: InfoLeft holds RacePosition and LapNumber, InfoRight TotalTime, BestLap, LastLap and RacerPane, Info the
// lap time in the middle (Current, SectionTime, DiffTime), Panel the round dials (Speedmeter, Tachometer), Parette
// the digital row). The boxes are where they are at 16:9 (read off a 1080p picture, about).
const Gt5HudPieceInfo k_pieces[] = {
    { "position", "Position and lap", GT5_HUDP_GAME, "InfoLeft", { nullptr, nullptr }, 0.0f, 0.0f, 40, 40, 400, 145 },
    { "times", "Race and lap times", GT5_HUDP_GAME, "InfoRight", { nullptr, nullptr }, 1.0f, 0.0f, 1500, 40, 1880, 200 },
    { "drivers", "List of drivers", GT5_HUDP_GAME, "InfoRight", { "RacerPane", nullptr }, 1.0f, 0.0f, 1490, 380, 1800, 770 },
    { "laptime", "Lap time in the middle", GT5_HUDP_GAME, "Info", { nullptr, nullptr }, 0.5f, 0.0f, 760, 195, 1100, 260 },
    { "map", "Course map", GT5_HUDP_GAME, "MapClip", { nullptr, nullptr }, 0.0f, 0.5f, 0, 0, 0, 0 },
    { "dials", "Round dials", GT5_HUDP_GAME, "Panel", { nullptr, nullptr }, 0.5f, 1.0f, 590, 860, 1330, 1075 },
    { "row", "Digital row, all of it", GT5_HUDP_GAME, "Parette", { nullptr, nullptr }, 0.5f, 1.0f, 30, 940, 1740, 1070 },
    { "tyres", "Tyres", GT5_HUDP_GAME, "Parette", { "Tire", nullptr }, 0.5f, 0.5f, 35, 945, 180, 1045 },
    { "fuel", "Fuel", GT5_HUDP_GAME, "Parette", { "Gas", nullptr }, 0.5f, 0.5f, 185, 945, 330, 1045 },
    { "pedals", "Pedals in the row", GT5_HUDP_GAME, "Parette", { "Input", nullptr }, 0.5f, 0.5f, 335, 945, 485, 1045 },
    { "speed", "Speed", GT5_HUDP_GAME, "Parette", { "speed", nullptr }, 0.5f, 0.5f, 490, 945, 635, 1045 },
    { "gear", "Gear and warning lights", GT5_HUDP_GAME, "Parette", { "Indicator", "gear" }, 0.5f, 0.5f, 1280, 945, 1425, 1045 },
    { "revs", "Rev counter in the row", GT5_HUDP_GAME, "Parette", { "Tacho", nullptr }, 0.5f, 0.5f, 1430, 945, 1730, 1045 },
    { "boost", "Boost", GT5_HUDP_GAME, "Parette", { "Boost", nullptr }, 0.5f, 0.5f, 0, 0, 0, 0 },
    { "gbar", "G bar", GT5_HUDP_GAME, "Parette", { "Gmonitor", nullptr }, 0.5f, 0.5f, 805, 1015, 1110, 1065 },
    { "messages", "Wrong-way sign", GT5_HUDP_GAME, "WongWay", { nullptr, nullptr }, 0.5f, 0.5f, 0, 0, 0, 0 },
    { "radar", "Radar", GT5_HUDP_PORT, nullptr, { nullptr, nullptr }, 0.5f, 0.5f, 0, 0, 0, 0 },
    { "inputs", "Pedals and steering", GT5_HUDP_PORT, nullptr, { nullptr, nullptr }, 1.0f, 1.0f, 0, 0, 0, 0 },
    { "lapdiff", "Lap time difference", GT5_HUDP_PORT, nullptr, { nullptr, nullptr }, 0.5f, 0.0f, 0, 0, 0, 0 },
    { "drift", "Drift score", GT5_HUDP_PORT, nullptr, { nullptr, nullptr }, 0.5f, 0.0f, 0, 0, 0, 0 },
    { "splits", "Sector times", GT5_HUDP_PORT, nullptr, { nullptr, nullptr }, 0.0f, 0.0f, 0, 0, 0, 0 },
    { "fuelinfo", "Fuel per lap", GT5_HUDP_PORT, nullptr, { nullptr, nullptr }, 0.0f, 0.0f, 0, 0, 0, 0 },
};
const int kN = (int)(sizeof k_pieces / sizeof k_pieces[0]);
static_assert(sizeof k_pieces / sizeof k_pieces[0] <= HUDLAY_PIECES_MAX, "too many pieces for the header");

// The built-in themes, in the file format.
struct Builtin { const char* id; const char* name; const char* text; };
const Builtin k_builtin[] = {
    { "gt5", "GT5", "" },
    { "clean", "Clean",
      "drivers = hide\ngbar = hide\npedals = hide\nboost = hide\nlaptime = 0, 0, 100, 75\n" },
    { "corner", "Corner meter",
      "dials = 555, 5, 80, 100\nspeed = 645, 0, 100, 100\n" },
    { "photo", "Photo",
      "position = hide\ntimes = hide\nlaptime = hide\nmap = hide\ndials = hide\nrow = hide\n"
      "radar = hide\ninputs = hide\nlapdiff = hide\ndrift = hide\nsplits = hide\nfuelinfo = hide\nmessages = hide\n" },
    { "widecentre", "Wide centre",
      "position = 160, 0, 100, 100\ntimes = -160, 0, 100, 100\nmap = 160, 0, 100, 100\ndials = 0, 0, 90, 100\n"
      "tyres = 160, 0, 100, 100\nfuel = 160, 0, 100, 100\npedals = 160, 0, 100, 100\nspeed = 160, 0, 100, 100\n"
      "gear = -160, 0, 100, 100\nrevs = -160, 0, 100, 100\nboost = -160, 0, 100, 100\n" },
};
const int kBuiltin = (int)(sizeof k_builtin / sizeof k_builtin[0]);

const Gt5HudEdit kPlain = { 0, 0, 100, 100, 0 };

// Two of the port's pieces lay on the game's own and stand elsewhere since; a layout made before names them the old way and stays
// what it was: moved from the old place.
struct Renamed { const char *was, *key; int dy; };
const Renamed k_renamed[] = { { "delta", "lapdiff", -54 }, { "sectors", "splits", -617 } };

std::mutex s_mx;
Gt5HudEdit s_theme[kN], s_own[kN], s_now[kN];
unsigned char s_theme_set[kN], s_own_set[kN];
volatile uint32_t s_gen = 1;
bool s_away[kN];                            // out of sight for a party game
std::vector<std::string> s_files;          // the theme files' ids (names without .txt), sorted
bool s_writing;                            // our own GT5_HUD_LAYOUT write: its change call is ours
void (*s_listen[4])(void);                 // told after what is in force changed (gt5_hud.cpp)

void tell()
{
    for (auto fn : s_listen)
        if (fn) fn();
}

int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

void fix(Gt5HudEdit* e)
{
    e->dx = clampi(e->dx, -3840, 3840);
    e->dy = clampi(e->dy, -1080, 1080);
    e->size = clampi(e->size, 25, 300);
    e->opacity = clampi(e->opacity, 0, 100);
    e->hidden = e->hidden ? 1 : 0;
}

// A theme's id as a file name: letters, digits, space, - _ . only, not starting with a dot.
bool id_ok(const char* s)
{
    if (!s || !*s || *s == '.' || strlen(s) > 40) return false;
    for (const char* p = s; *p; p++)
        if (!isalnum((unsigned char)*p) && *p != ' ' && *p != '-' && *p != '_' && *p != '.') return false;
    return true;
}

void scan_files()
{
    s_files.clear();
    std::error_code ec;
    for (const auto& de : std::filesystem::directory_iterator(gt5_hudlay_folder(), ec)) {
        if (ec) break;
        const std::filesystem::path p = de.path();
        if (!de.is_regular_file(ec) || p.extension() != ".txt") continue;
        // [hunt] not stem().string(): it throws on Windows for a letter outside the ANSI code page (a layout file
        // named in Japanese), which stopped the game; id_ok leaves such a name out.
        const auto u8 = p.stem().u8string();
        const std::string id(reinterpret_cast<const char*>(u8.data()), u8.size());
        bool builtin = false;
        for (const Builtin& b : k_builtin) builtin |= !strcmp(b.id, id.c_str());
        if (!builtin && id_ok(id.c_str())) s_files.push_back(id);
    }
    std::sort(s_files.begin(), s_files.end());
}

bool read_text(const char* path, std::string* out)
{
    FILE* f = fopen(path, "rb");
    if (!f) return false;
    char buf[4096];
    size_t n;
    out->clear();
    while ((n = fread(buf, 1, sizeof buf, f)) > 0 && out->size() < 65536) out->append(buf, n);
    fclose(f);
    return true;
}

// Under s_mx: what is in force from the theme and the player's own.
void combine()
{
    for (int i = 0; i < kN; i++) s_now[i] = s_own_set[i] ? s_own[i] : s_theme_set[i] ? s_theme[i] : kPlain;
    s_gen = s_gen + 1;
}

void load_theme()
{
    char id[64];
    gt5_setting_str("GT5_HUD_THEME", id, sizeof id);
    std::string text;
    bool known = !id[0];
    for (const Builtin& b : k_builtin)
        if (!strcmp(b.id, id)) { text = b.text; known = true; }
    if (!known && id_ok(id)) {
        const std::string path = std::string(gt5_hudlay_folder()) + "/" + id + ".txt";
        known = read_text(path.c_str(), &text);
    }
    if (!known) {
        static std::string said;
        if (said != id) fprintf(stderr, "[hudlay] the theme \"%s\" isn't there (GT5\\hud\\%s.txt): the game's places\n", id, id);
        said = id;
    }
    Gt5HudEdit e[kN];
    unsigned char set[kN];
    const int named = gt5_hudlay_parse(text.c_str(), e, set, kN);
    {
        std::lock_guard<std::mutex> lk(s_mx);
        memcpy(s_theme, e, sizeof e);
        memcpy(s_theme_set, set, sizeof set);
        combine();
    }
    if (id[0] && known) fprintf(stderr, "[hudlay] theme %s: %d piece%s placed\n", id, named, named == 1 ? "" : "s");
    tell();
}

void load_own()
{
    char b[2048];
    gt5_setting_str("GT5_HUD_LAYOUT", b, sizeof b);
    Gt5HudEdit e[kN];
    unsigned char set[kN];
    gt5_hudlay_parse(b, e, set, kN);
    {
        std::lock_guard<std::mutex> lk(s_mx);
        memcpy(s_own, e, sizeof e);
        memcpy(s_own_set, set, sizeof set);
        combine();
    }
    tell();
}

// Under s_mx: GT5_HUD_LAYOUT from s_own.
void write_own_locked(char* out, int cap)
{
    gt5_hudlay_write(s_own, s_own_set, kN, out, cap);
}

void store_own()
{
    char b[2048];
    {
        std::lock_guard<std::mutex> lk(s_mx);
        write_own_locked(b, sizeof b);
    }
    s_writing = true;
    gt5_setting_set("GT5_HUD_LAYOUT", b);
    s_writing = false;
}

void theme_changed(const char*, const char*, const char*, void*) { load_theme(); }
void own_changed(const char*, const char*, const char*, void*)
{
    if (!s_writing) load_own();
}

}  // namespace

extern "C" int gt5_hudlay_count(void) { return kN; }
extern "C" const Gt5HudPieceInfo* gt5_hudlay_info(int i) { return i >= 0 && i < kN ? &k_pieces[i] : nullptr; }
extern "C" int gt5_hudlay_find(const char* key)
{
    for (int i = 0; key && i < kN; i++)
        if (!strcmp(k_pieces[i].key, key)) return i;
    return -1;
}
extern "C" uint32_t gt5_hudlay_gen(void) { return s_gen; }
extern "C" void gt5_hudlay_get(int i, Gt5HudEdit* out)
{
    std::lock_guard<std::mutex> lk(s_mx);
    *out = i >= 0 && i < kN ? s_now[i] : kPlain;
}
extern "C" int gt5_hudlay_is_plain(const Gt5HudEdit* e)
{
    return !e->dx && !e->dy && e->size == 100 && e->opacity == 100 && !e->hidden;
}
extern "C" int gt5_hudlay_any(int kind)
{
    std::lock_guard<std::mutex> lk(s_mx);
    for (int i = 0; i < kN; i++)
        if (k_pieces[i].kind == kind && (!gt5_hudlay_is_plain(&s_now[i]) || s_away[i])) return 1;
    return 0;
}
extern "C" void gt5_hudlay_hide(const char* key, int on)
{
    const int i = gt5_hudlay_find(key);
    if (i < 0) return;
    {
        std::lock_guard<std::mutex> lk(s_mx);
        s_away[i] = on != 0;
        s_gen = s_gen + 1;
    }
    tell();
}
extern "C" void gt5_hudlay_shown(int i, Gt5HudEdit* out)
{
    std::lock_guard<std::mutex> lk(s_mx);
    *out = i >= 0 && i < kN ? s_now[i] : kPlain;
    if (i >= 0 && i < kN && s_away[i]) out->hidden = 1;
}
extern "C" int gt5_hudlay_own(int i)
{
    std::lock_guard<std::mutex> lk(s_mx);
    return i >= 0 && i < kN && s_own_set[i];
}

extern "C" void gt5_hudlay_edit(int i, const Gt5HudEdit* e)
{
    if (i < 0 || i >= kN) return;
    Gt5HudEdit v = *e;
    fix(&v);
    {
        std::lock_guard<std::mutex> lk(s_mx);
        s_own[i] = v;
        s_own_set[i] = 1;
        combine();
    }
    store_own();
    tell();
}

extern "C" void gt5_hudlay_reset(int i)
{
    {
        std::lock_guard<std::mutex> lk(s_mx);
        for (int k = 0; k < kN; k++)
            if (i < 0 || k == i) s_own_set[k] = 0;
        combine();
    }
    store_own();
    tell();
}

extern "C" void gt5_hudlay_listen(void (*fn)(void))
{
    for (auto& l : s_listen)
        if (!l || l == fn) { l = fn; return; }
}

extern "C" const char* gt5_hudlay_folder(void) { return "hud"; }

extern "C" int gt5_hudlay_theme_count(void)
{
    std::lock_guard<std::mutex> lk(s_mx);
    scan_files();
    return kBuiltin + (int)s_files.size();
}
extern "C" const char* gt5_hudlay_theme_id(int i)
{
    if (i >= 0 && i < kBuiltin) return k_builtin[i].id;
    i -= kBuiltin;
    return i >= 0 && i < (int)s_files.size() ? s_files[(size_t)i].c_str() : "";
}
extern "C" const char* gt5_hudlay_theme_name(int i)
{
    return i >= 0 && i < kBuiltin ? k_builtin[i].name : gt5_hudlay_theme_id(i);
}
extern "C" int gt5_hudlay_theme_current(void)
{
    char id[64];
    gt5_setting_str("GT5_HUD_THEME", id, sizeof id);
    if (!id[0]) return 0;                      // "as the game" is the theme "GT5"
    for (int i = 0; i < kBuiltin; i++)
        if (!strcmp(k_builtin[i].id, id)) return i;
    for (size_t i = 0; i < s_files.size(); i++)
        if (s_files[i] == id) return kBuiltin + (int)i;
    return -1;
}

extern "C" const char* gt5_hudlay_save_theme(const char* name)
{
    if (!id_ok(name)) return "use letters, digits, spaces, - and _ only";
    for (const Builtin& b : k_builtin)
        if (!strcmp(b.id, name)) return "that name is a built-in theme's";
    Gt5HudEdit now[kN];
    {
        std::lock_guard<std::mutex> lk(s_mx);
        memcpy(now, s_now, sizeof now);
    }
    static char text[8192];
    gt5_hudlay_write_file(now, kN, name, text, sizeof text);
    std::error_code ec;
    std::filesystem::create_directories(gt5_hudlay_folder(), ec);
    const std::string path = std::string(gt5_hudlay_folder()) + "/" + name + ".txt";
    FILE* f = fopen(path.c_str(), "wb");
    if (!f) return "the file couldn't be written";
    const bool ok = fwrite(text, 1, strlen(text), f) == strlen(text);
    if (fclose(f) != 0 || !ok) return "the file couldn't be written";
    fprintf(stderr, "[hudlay] saved the theme %s (GT5\\hud\\%s.txt)\n", name, name);
    {
        std::lock_guard<std::mutex> lk(s_mx);
        scan_files();
        memset(s_own_set, 0, sizeof s_own_set);
    }
    s_writing = true;
    gt5_setting_set("GT5_HUD_LAYOUT", "");
    s_writing = false;
    char was[64];
    gt5_setting_str("GT5_HUD_THEME", was, sizeof was);
    if (strcmp(was, name)) gt5_setting_set("GT5_HUD_THEME", name);   // its change call loads it
    else load_theme();                                               // the same name: written over, read again
    return nullptr;
}

extern "C" void gt5_hudlay_start(void)
{
    {
        std::lock_guard<std::mutex> lk(s_mx);
        for (int i = 0; i < kN; i++) s_theme[i] = s_own[i] = s_now[i] = kPlain;
        scan_files();
    }
    load_theme();
    load_own();
    gt5_settings_on_change("GT5_HUD_THEME", theme_changed, nullptr);
    gt5_settings_on_change("GT5_HUD_LAYOUT", own_changed, nullptr);
}

// ---- text -----------------------------------------------------------------------------------------------------

// Lines or ";"-separated entries: "piece = a, b, c, d[, hide]", "piece: ...", "piece = hide". Returns how many
// pieces were named.
extern "C" int gt5_hudlay_parse(const char* text, Gt5HudEdit* edits, unsigned char* set, int n)
{
    for (int i = 0; i < n; i++) { edits[i] = kPlain; set[i] = 0; }
    int named = 0;
    const char* p = text ? text : "";
    while (*p) {
        const char* end = p;
        while (*end && *end != '\n' && *end != ';') end++;
        std::string line(p, (size_t)(end - p));
        p = *end ? end + 1 : end;
        const size_t hash = line.find('#');
        if (hash != std::string::npos) line.resize(hash);
        size_t sep = line.find_first_of("=:");
        if (sep == std::string::npos) continue;
        std::string key = line.substr(0, sep), val = line.substr(sep + 1);
        while (!key.empty() && isspace((unsigned char)key.back())) key.pop_back();
        while (!key.empty() && isspace((unsigned char)key[0])) key.erase(0, 1);
        for (char& c : key) c = (char)tolower((unsigned char)c);
        int from_dy = 0;
        for (const Renamed& r : k_renamed) if (key == r.was) { key = r.key; from_dy = r.dy; }
        const int i = gt5_hudlay_find(key.c_str());
        if (i < 0 || i >= n) continue;
        Gt5HudEdit e = kPlain;
        int nums[4] = { 0, 0, 100, 100 }, k = 0;
        const char* v = val.c_str();
        while (*v) {
            while (*v && (isspace((unsigned char)*v) || *v == ',' || *v == '%')) v++;
            if (!*v) break;
            if (!strncmp(v, "hide", 4) || !strncmp(v, "hidden", 6) || !strncmp(v, "off", 3)) {
                e.hidden = 1;
                while (*v && isalpha((unsigned char)*v)) v++;
                continue;
            }
            char* after = nullptr;
            const long x = strtol(v, &after, 10);
            if (after == v) { v++; continue; }      // a word it doesn't know: skipped
            if (k < 4) nums[k++] = (int)x;
            v = after;
        }
        e.dx = nums[0]; e.dy = nums[1] + (nums[0] || nums[1] ? from_dy : 0); e.size = nums[2]; e.opacity = nums[3];
        fix(&e);
        edits[i] = e;
        if (!set[i]) named++;
        set[i] = 1;
    }
    return named;
}

extern "C" int gt5_hudlay_write(const Gt5HudEdit* edits, const unsigned char* set, int n, char* out, int cap)
{
    int len = 0;
    if (cap > 0) out[0] = 0;
    for (int i = 0; i < n && i < kN; i++) {
        if (!set[i]) continue;
        const Gt5HudEdit& e = edits[i];
        char one[96];
        if (e.hidden && !e.dx && !e.dy && e.size == 100 && e.opacity == 100) snprintf(one, sizeof one, "%s:hide", k_pieces[i].key);
        else snprintf(one, sizeof one, "%s:%d,%d,%d,%d%s", k_pieces[i].key, e.dx, e.dy, e.size, e.opacity, e.hidden ? ",hide" : "");
        const int need = (int)strlen(one) + (len ? 1 : 0);
        if (len + need >= cap) break;
        len += snprintf(out + len, (size_t)(cap - len), "%s%s", len ? ";" : "", one);
    }
    return len;
}

extern "C" int gt5_hudlay_write_file(const Gt5HudEdit* edits, int n, const char* name, char* out, int cap)
{
    int len = snprintf(out, (size_t)cap,
                       "# GT5 Recomp race display theme: %s\n"
                       "# One piece a line:  piece = across, down, size %%, opacity %%   or   piece = hide\n"
                       "# Across and down are points of the 1920 x 1080 display. Pieces not named here stay where the game has them.\n",
                       name ? name : "");
    for (int i = 0; i < n && i < kN && len < cap; i++) {
        const Gt5HudEdit& e = edits[i];
        if (gt5_hudlay_is_plain(&e)) continue;
        if (e.hidden && !e.dx && !e.dy && e.size == 100 && e.opacity == 100)
            len += snprintf(out + len, (size_t)(cap - len), "%s = hide\n", k_pieces[i].key);
        else
            len += snprintf(out + len, (size_t)(cap - len), "%s = %d, %d, %d, %d%s\n", k_pieces[i].key, e.dx, e.dy, e.size,
                            e.opacity, e.hidden ? ", hide" : "");
    }
    return len < cap ? len : cap - 1;
}
