// gt5_menu_rows.cpp - see gt5_menu_rows.h. The launcher's app/Rows.cs does the same for its pages: a change of a rule here
// is one there. UTF-8.
#include "gt5_menu_rows.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>
#include <map>

#include "gt5_menu_list.h"
#include "gt5_settings.h"

namespace gt5m {
namespace {

typedef std::vector<std::pair<std::string, std::string>> Pairs;

bool ieq(const std::string& a, const char* b)
{
    size_t i = 0;
    for (; i < a.size() && b[i]; i++)
        if (tolower((unsigned char)a[i]) != tolower((unsigned char)b[i])) return false;
    return i == a.size() && !b[i];
}
// v is one of "a|b|c".
bool one_of(const std::string& v, const std::string& list)
{
    size_t from = 0;
    for (;;) {
        const size_t bar = list.find('|', from);
        if (ieq(v, list.substr(from, bar == std::string::npos ? bar : bar - from).c_str())) return true;
        if (bar == std::string::npos) return false;
        from = bar + 1;
    }
}
std::string first(const std::string& list) { return list.substr(0, list.find('|')); }

Pairs pairs(const char* text)
{
    Pairs out;
    for (const char* p = text ? text : ""; *p;) {
        while (*p == ' ') p++;
        const char* e = p;
        while (*e && *e != ' ') e++;
        const std::string one(p, e);
        const size_t eq = one.find('=');
        if (eq != std::string::npos) out.emplace_back(one.substr(0, eq), one.substr(eq + 1));
        p = e;
    }
    return out;
}

// One look at the settings: each is read once however many rows ask for it.
struct Look {
    const RowFacts& f;
    std::map<std::string, std::string> have;
    explicit Look(const RowFacts& facts) : f(facts) {}
    const std::string& get(const std::string& key)
    {
        const auto it = have.find(key);
        if (it != have.end()) return it->second;
        char b[512];
        if (key == "GT5_FREECAM") snprintf(b, sizeof b, "%s", f.freecam ? "1" : "");
        else if (key == "GT5_AUTOPILOT") snprintf(b, sizeof b, "%s", f.autopilot ? "1" : "");
        else if (key == "lang") {                    // the game's language: chosen, or the system's
            gt5_setting_stored("PS3_LANG", b, sizeof b);
            if (!b[0]) snprintf(b, sizeof b, "%s", f.language.c_str());
        }
        else gt5_setting_stored(key.c_str(), b, sizeof b);
        std::string v = b;
        while (!v.empty() && v.back() == ' ') v.pop_back();
        return have.emplace(key, v).first->second;
    }
    bool holds(const std::string& w);
    bool there(const char* when)
    {
        for (const char* p = when ? when : ""; *p;) {
            while (*p == ' ') p++;
            const char* e = p;
            while (*e && *e != ' ') e++;
            if (e > p) {
                const bool no = *p == '!';
                bool yes = false;                    // one+other: one of them is enough
                for (const char *a = p + (no ? 1 : 0), *b; a < e; a = b + 1) {
                    b = a;
                    while (b < e && *b != '+') b++;
                    yes |= holds(std::string(a, b));
                }
                if (yes == no) return false;
            }
            p = e;
        }
        return true;
    }
    bool in(const RowPick& p)
    {
        for (const auto& s : p.is) if (!one_of(get(s.first), s.second)) return false;
        return !p.is.empty();
    }
};

// The renderer in use can do this value of the setting.
bool can(const char* key, const std::string& value)
{
    const gt5_setting_def* d = gt5_settings_find(key);
    if (!d) return true;
    for (int i = 0; i < d->n_choices; i++)
        if (ieq(value, d->choices[i].value)) return !(gt5_setting_choice_flags(key, i) & GT5_CF_UNAVAILABLE);
    return true;
}
bool key_here(const char* key)
{
    const unsigned flags = gt5_setting_flags(key);
    return !(flags & GT5_SF_HIDDEN) && (!(flags & GT5_SF_NEEDS_HOST) || (flags & GT5_SF_ENABLED));
}

bool Look::holds(const std::string& w)
{
    if (w == "dx12") return !f.vulkan;
    if (w == "vulkan") return f.vulkan;
    if (w == "fg3") return !f.vulkan && f.made >= 2;
    if (w == "fg4") return !f.vulkan && f.made >= 3;
    if (w == "rtx") return key_here("LD_AA") && can("LD_AA", "dlss_q");
    if (w == "fsr") return key_here("LD_AA") && can("LD_AA", "fsr_q");
    if (w == "xess") return key_here("LD_AA") && can("LD_AA", "xess_q");
    if (w == "smaa") return key_here("LD_AA") && can("LD_AA", "smaa");
    if (w == "hdr") return key_here("LD_HDR") && can("LD_HDR", "1");
    if (w == "monitors2") return f.screens.size() > 1;
    if (w == "wide") return f.here.w * 9 > f.here.h * 16 + f.here.h / 4;
    if (w == "wheel") return !f.wheel.empty();
    if (w == "sony") return f.sony;
    if (w == "xbox") return f.xbox;
    if (w == "windows") return f.windows;
    const size_t eq = w.find('=');
    return eq != std::string::npos && one_of(get(w.substr(0, eq)), w.substr(eq + 1));
}

const char* in_lang(const char* const name[LANGS], int lang) { return lang > 0 && lang < LANGS && name[lang] ? name[lang] : name[0]; }
const char* word(Word w, int lang) { return in_lang(k_word[w], lang); }

RowPick listed(const ListRow& r, const ListValue& v, int lang)
{
    RowPick p;
    p.name = in_lang(v.name, lang);
    if (r.key[0]) {
        p.sets.emplace_back(r.key, first(v.value));
        p.is.emplace_back(r.key, v.value);
    }
    for (const auto& s : pairs(v.sets)) {
        p.sets.emplace_back(s.first, first(s.second));
        if (!r.key[0]) p.is.push_back(s);
    }
    return p;
}
RowPick single(const std::string& name, const char* key, const std::string& value, const std::string& is)
{
    RowPick p;
    p.name = name;
    p.sets.emplace_back(key, value);
    p.is.emplace_back(key, is);
    return p;
}

// ---- Quality ----
const ListRow& quality_row() { return *row_by_id("quality"); }
int own_step(const RowFacts& f) { return f.card <= 0 ? 1 : f.card >= 3 ? 3 : 2; }
bool unset(const std::string& v) { return v.empty() || ieq(v, "auto"); }
// What the graphics card's own step gives a switch that isn't set. false: Quality has nothing to do with it.
bool of_quality(const RowFacts& f, const std::string& key, std::string* out)
{
    for (const auto& s : pairs(quality_row().values[own_step(f)].sets))
        if (s.first == key) { *out = first(s.second); return true; }
    return false;
}
const std::string* in_use(const RowFacts& f, const std::string& key)
{
    for (const auto& s : f.in_use) if (s.first == key) return &s.second;
    return nullptr;
}
int quality_at(Look& k, const std::vector<RowPick>& picks)
{
    bool none = true;
    for (const auto& s : picks[0].is) if (!unset(k.get(s.first))) { none = false; break; }
    if (none) {                                      // the card's own step, or one below it when the races took the shadows down
        static const char* const by[] = { "standard", "high", "ultra" };
        const auto rank = [](const std::string& v) { for (int i = 0; i < 3; i++) if (one_of(by[i], v)) return i; return 2; };
        const std::string* const now = in_use(k.f, "LD_SHADOWS");
        int i = own_step(k.f);
        for (std::string gives; now && i > 1; i--) {
            for (const auto& s : picks[(size_t)i].is) if (s.first == "LD_SHADOWS") gives = s.second;
            if (rank(gives) <= rank(*now)) break;
        }
        return i;
    }
    for (size_t i = 0; i < picks.size(); i++) if (k.in(picks[i])) return (int)i;
    for (size_t i = 0; i < picks.size(); i++) {      // a switch that isn't set is what the card's own step makes of it
        bool all = true;
        for (const auto& s : picks[i].is) {
            std::string v = k.get(s.first);
            if (unset(v)) { v.clear(); of_quality(k.f, s.first, &v); }
            if (!one_of(v, s.second)) { all = false; break; }
        }
        if (all) return (int)i;
    }
    return -1;
}

// ---- the values only this PC knows ----
void resolutions(Look& k, const char* key, std::vector<RowPick>* out)
{
    const int w = std::max(k.f.here.w, k.f.here.h), h = std::max(1, std::min(k.f.here.w, k.f.here.h));
    std::vector<int> steps = { 540, 720, 900, 1080, 1440, 2160, 2880 };
    // Nothing written is what this PC takes by itself, and that may be less than the screen has: then the screen's own is written as
    // its number, or choosing it would bring the smaller one back.
    int own = k.f.own_lines;
    if (own < 240 || own * 100 >= h * 99) own = h;
    const auto add = [&](int n) { if (n >= 240 && n <= 4320 && std::find(steps.begin(), steps.end(), n) == steps.end()) steps.push_back(n); };
    add(h);
    add(own);
    add(atoi(k.get(key).c_str()));                   // one from settings.bat stays in the list while it is in force
    std::sort(steps.begin(), steps.end());           // right is more, here and in every row of sizes
    for (const int n : steps) {
        char name[48], lines[16];
        snprintf(name, sizeof name, "%d x %d", (int)floor((double)n * w / h / 2.0 + 0.5) * 2, n);
        snprintf(lines, sizeof lines, "%d", n);
        out->push_back(single(name, key, n == own ? "" : lines, std::string(n == own ? "|auto|" : "") + lines));
    }
}
void rates(Look& k, const char* key, std::vector<RowPick>* out)
{
    const int hz = k.f.here.hz > 0 ? k.f.here.hz : 60;
    char n[16], name[64];
    snprintf(n, sizeof n, "%d", hz);
    const std::string form = word(W_0_SCREEN, k.f.lang);
    const size_t at = form.find("{0}");
    snprintf(name, sizeof name, "%s%s%s", form.substr(0, at).c_str(), n, at == std::string::npos ? "" : form.substr(at + 3).c_str());
    const int now = atoi(k.get(key).c_str());
    const bool above = now >= hz - 1;                // more than this screen has: the screen's
    const RowPick own = single(name, key, "", std::string("|display|0|auto|") + n + (above ? "|" + k.get(key) : ""));
    std::vector<int> steps = { 30, 60, 90, 120, 144, 165, 240 };
    if (now > 0 && !above && std::find(steps.begin(), steps.end(), now) == steps.end()) steps.push_back(now);
    std::sort(steps.begin(), steps.end());
    for (const int s : steps) {
        snprintf(n, sizeof n, "%d", s);
        if (s < hz - 1 && (can(key, n) || s == now)) out->push_back(single(n, key, n, n));
    }
    out->push_back(own);
    out->push_back(single(word(W_NO_LIMIT, k.f.lang), key, "max", "max"));
}
void monitors(Look& k, const char* key, std::vector<RowPick>* out)
{
    for (const RowFacts::Screen& s : k.f.screens) {
        char name[64], n[16];
        snprintf(name, sizeof name, "%d: %d x %d, %d %s", s.n, s.w, s.h, s.hz, k.f.lang == 7 ? "Гц" : "Hz");   // 7: Russian
        snprintf(n, sizeof n, "%d", s.n);
        out->push_back(single(name, key, s.main ? "" : n, s.main ? std::string("|0|") + n : n));
    }
}
// The game's languages in their own words. This menu and the launcher follow the one chosen where they have it.
const struct { const char* code; const char* name; } k_tongue[] = {
    { "en", "English (US)" }, { "en-gb", "English (UK)" }, { "fr", "Français" }, { "es", "Español" }, { "de", "Deutsch" }, { "it", "Italiano" },
    { "nl", "Nederlands" }, { "pt", "Português" }, { "pt-br", "Português (Brasil)" }, { "ru", "Русский" }, { "pl", "Polski" }, { "tr", "Türkçe" },
    { "fi", "Suomi" }, { "sv", "Svenska" }, { "da", "Dansk" }, { "no", "Norsk" }, { "ja", "日本語" }, { "ko", "한국어" },
    { "zh-t", "中文（繁體）" }, { "zh-s", "中文（简体）" },
};
void languages(Look& k, const char* key, std::vector<RowPick>* out)
{
    const char* own = k_tongue[0].name; const char* code = k_tongue[0].code;
    for (const auto& t : k_tongue) if (k.f.language == t.code) { own = t.name; code = t.code; }
    out->push_back(single(own, key, "", std::string("|") + code));        // the system's: nothing written, so it goes on following it
    for (const auto& t : k_tongue) if (strcmp(t.name, own)) out->push_back(single(t.name, key, t.code, t.code));
    for (RowPick& p : *out) {                        // older versions had a language of its own for the menu and the launcher
        p.sets.emplace_back("GT5_MENU_LANG", "");
        p.sets.emplace_back("GT5_LAUNCHER_LANG", "");
    }
}
void controllers(Look& k, const char* key, std::vector<RowPick>* out)
{
    const std::string now = k.get(key);                 // the launcher can name one wheel, by its number or a part of its name
    const bool off = one_of(now, "off|0|no");
    if (!k.f.wheel.empty()) out->push_back(single(k.f.wheel, key, "", off ? "|on|1" : "|on|1|" + now));
    out->push_back(single(k.f.pad.empty() ? word(W_KEYBOARD, k.f.lang) : k.f.pad, key, "off", k.f.wheel.empty() && !off ? "off|" + now : "off|0|no"));
}

// The scenery's shadows come with Ultra shadows when nobody chose (gt5_envshadow.cpp).
bool ultra_shadows(Look& k)
{
    std::string v = k.get("LD_SHADOWS");
    const std::string* const now = in_use(k.f, "LD_SHADOWS");
    if (unset(v) && now) v = *now;
    else if (unset(v)) of_quality(k.f, "LD_SHADOWS", &v);
    return one_of(v, "ultra|4");
}

std::vector<RowPick> picks_of(Look& k, const ListRow& r)
{
    std::vector<RowPick> out;
    if (r.kind == K_TOGGLE) {
        const int own = !strcmp(r.key, "PS3_TRACK_SHADOWS") ? ultra_shadows(k) : -1;   // what it is by itself isn't written: it goes on by the shadows
        out.push_back(single(word(W_OFF, k.f.lang), r.key, own == 0 ? "" : first(r.off), r.off));
        out.push_back(single(word(W_ON, k.f.lang), r.key, own == 1 ? "" : first(r.on), r.on));
        return out;
    }
    if (r.kind != K_CHOICE) return out;
    switch (r.source) {
    case S_RESOLUTIONS: resolutions(k, r.key, &out); return out;
    case S_RATES: rates(k, r.key, &out); return out;
    case S_MONITORS: monitors(k, r.key, &out); return out;
    case S_LANGUAGES: languages(k, r.key, &out); return out;
    case S_CONTROLLERS: controllers(k, r.key, &out); return out;
    default: break;
    }
    int stands = -1;                                 // a hidden value that says here what another would be elsewhere
    for (int i = 0; i < r.n; i++)
        if (r.values[i].hidden && r.values[i].when && k.there(r.values[i].when) && k.in(listed(r, r.values[i], k.f.lang))) stands = i;
    for (int i = 0; i < r.n; i++) {
        const ListValue& v = r.values[i];
        RowPick p = listed(r, v, k.f.lang);
        if (r.source == S_QUALITY && i == own_step(k.f))   // the step the card has by itself: nothing set, so it goes on having it
            for (auto& s : p.sets) s.second.clear();
        // One that isn't offered here stays in the list as long as it is the one in force; under a name that is there already it is
        // that one (4x where the card makes one picture between two: 2x).
        const bool offered = !v.hidden && k.there(v.when) && (!r.key[0] || can(r.key, first(v.value)));
        if (offered) {
            bool same = false;
            for (RowPick& o : out) if (o.name == p.name) { if (k.in(p)) o = p; else o.sets = p.sets; same = true; }
            if (!same) out.push_back(p);
            continue;
        }
        if (r.source == S_QUALITY || !k.in(p)) continue;
        bool chosen = false;                         // in force because nobody chose anything: another one says that here
        for (const auto& i : p.is) chosen = chosen || !k.get(i.first).empty();
        if (!chosen) continue;
        if (stands >= 0 ? i != stands : v.hidden && !k.there(v.when)) continue;
        bool same = false;
        for (RowPick& o : out) if (o.name == p.name) { if (!k.in(o)) o.is = p.is; same = true; }
        if (!same) out.push_back(p);
    }
    if (!strcmp(r.id, "units") && !k.f.units.empty() && !out.empty() && out[0].name != k.f.units) {   // the game's Options have a say in its own
        RowPick was = out[0];                        // what the language alone would give is one to choose then
        for (auto& i : was.is) if (!i.second.empty() && i.second[0] == '|') i.second.erase(0, 1);
        for (size_t i = 0; i < was.sets.size(); i++) was.sets[i].second = first(was.is[i].second);
        for (size_t i = 1; i < out.size(); i++) if (out[i].name == k.f.units && !k.in(out[i])) { out.erase(out.begin() + (long long)i); break; }
        out[0].name = k.f.units;
        out.insert(out.begin() + 1, was);
    }
    if (r.source == S_LOOKS) {
        for (RowPick& p : out)
            for (const char* other : { "GT5_LOOK_FILE", "GT5_LOOK_LUT" }) { p.sets.emplace_back(other, ""); p.is.emplace_back(other, ""); }
        const auto add = [&](const std::string& name, const char* key, const std::string& file, const char* other) {
            RowPick p = single(name, key, file, file);
            p.sets.emplace_back(other, "");
            out.push_back(p);
        };
        for (const std::string& n : k.f.looks) add(n, "GT5_LOOK_FILE", n, "GT5_LOOK_LUT");
        for (const std::string& n : k.f.tables) add(n.substr(0, n.rfind('.')), "GT5_LOOK_LUT", n, "GT5_LOOK_FILE");
    }
    if (r.source == S_HUD)
        for (const std::string& n : k.f.huds) {
            bool own = false;
            for (int i = 0; i < r.n; i++) own = own || one_of(n, r.values[i].value);
            if (!own) out.push_back(single(n, r.key, n, n));
        }
    return out;
}

int at_of(Look& k, const ListRow& r, const std::vector<RowPick>& picks)
{
    if (r.source == S_QUALITY) return quality_at(k, picks);
    if (!strcmp(r.key, "PS3_TRACK_SHADOWS") && unset(k.get(r.key))) return ultra_shadows(k);
    if (r.key[0] && unset(k.get(r.key)))             // nobody chose it: what it is now
        if (const std::string* const now = in_use(k.f, r.key))
            for (size_t i = 0; i < picks.size(); i++) if (one_of(*now, picks[i].is[0].second)) return (int)i;
    for (size_t i = 0; i < picks.size(); i++) if (k.in(picks[i])) return (int)i;
    if (!r.key[0]) return -1;
    const std::string& v = k.get(r.key);
    std::string q;                                   // not set, and nothing in the list for that: what Quality gives it
    if (unset(v) && of_quality(k.f, r.key, &q))
        for (size_t i = 0; i < picks.size(); i++) if (one_of(q, picks[i].is[0].second)) return (int)i;
    if (r.kind == K_TOGGLE) return !(v.empty() || ieq(v, "0") || ieq(v, "off") || ieq(v, "no") || ieq(v, "false"));
    if (r.source == S_MONITORS)                      // the one chosen isn't plugged in now
        for (size_t i = 0; i < picks.size(); i++) if (one_of("", picks[i].is[0].second)) return (int)i;
    return -1;
}

double number_of(Look& k, const ListRow& r)
{
    const std::string& v = k.get(r.key);
    if (v.empty()) return r.shown;
    std::string s = v;
    for (char& c : s) if (c == ',') c = '.';
    const char* p = s.c_str();
    double whole = 0.0, part = 0.0, tenth = 0.1;     // by hand: strtod follows the locale
    const bool neg = *p == '-';
    if (neg || *p == '+') p++;
    if (!isdigit((unsigned char)*p)) return r.shown;
    for (; isdigit((unsigned char)*p); p++) whole = whole * 10.0 + (*p - '0');
    if (*p == '.') for (p++; isdigit((unsigned char)*p); p++, tenth *= 0.1) part += (*p - '0') * tenth;
    return neg ? -(whole + part) : whole + part;
}

std::string def(const std::string& key)
{
    const gt5_setting_def* d = gt5_settings_find(key.c_str());
    return d ? d->def : "";
}
// The switches a row writes.
std::vector<std::string> keys_of(const RowView& v)
{
    std::vector<std::string> out;
    if (v.row->kind == K_NUMBER) out.push_back(v.row->key);
    for (const RowPick& p : v.picks) for (const auto& s : p.sets) if (std::find(out.begin(), out.end(), s.first) == out.end()) out.push_back(s.first);
    return out;
}
// What the row's switches are when nobody chose anything.
bool as_it_comes(Look& k, const ListRow& r, const RowView& v)
{
    if (r.kind == K_ACTION || r.source == S_CONTROLLERS || !strcmp(r.key, "GT5_FREECAM") || !strcmp(r.key, "GT5_AUTOPILOT")) return true;
    bool none = true;
    for (const std::string& key : keys_of(v)) none = none && (unset(k.get(key)) || ieq(k.get(key), def(key).c_str()));
    if (none) return true;
    if (r.source == S_QUALITY) return v.at == own_step(k.f);
    if (r.kind == K_NUMBER) return fabs(v.number - r.shown) < r.step * 0.01;
    if (v.at < 0) return false;
    std::string q;
    for (const auto& s : v.picks[(size_t)v.at].is) {
        if (one_of(def(s.first), s.second)) continue;
        if (!(def(s.first).empty() && of_quality(k.f, s.first, &q) && one_of(q, s.second))) return false;
    }
    return true;
}

// The keys whose change waits for the next start. The map screens' rows have their own.
bool waits(const ListRow& r, const RowView& v)
{
    static const char* const wheel[] = { "PS3_WHEEL_BUTTONS", "PS3_WHEEL_PEDALS", "PS3_WHEEL_PEDAL_DEVICE", "PS3_WHEEL_BUTTON_DEVICE", "PS3_WHEEL_SHIFTER_DEVICE",
                                         "PS3_WHEEL_THROTTLE_DEVICE", "PS3_WHEEL_BRAKE_DEVICE", "PS3_WHEEL_CLUTCH_DEVICE" };
    if (r.kind == K_ACTION) {
        if (!strcmp(r.id, "wheel")) for (const char* key : wheel) if (gt5_setting_pending_restart(key)) return true;
        return !strcmp(r.id, "keys") && gt5_setting_pending_restart("PS3_KEYS");
    }
    if (r.key[0]) return !r.live && gt5_setting_pending_restart(r.key);
    if (r.live) return false;
    for (const RowPick& p : v.picks) for (const auto& s : p.sets) if (gt5_setting_pending_restart(s.first.c_str())) return true;
    return false;
}

bool view_in(Look& k, const ListRow& r, RowView* v)
{
    if (!k.there(r.when) || (r.found && !r.found())) return false;
    if (r.key[0] && !key_here(r.key)) return false;
    const Pairs s = !r.key[0] && r.n && r.source != S_QUALITY ? pairs(r.values[0].sets) : Pairs();
    if (!s.empty() && !key_here(s[0].first.c_str())) return false;
    *v = RowView();
    v->row = &r;
    v->name = in_lang(r.name, k.f.lang);
    v->picks = picks_of(k, r);
    if (r.kind == K_CHOICE && r.source != S_CONTROLLERS && v->picks.size() < 2) return false;
    if (r.kind == K_NUMBER) {
        v->number = number_of(k, r);
        v->value = number_text(r, v->number);
    } else if (r.kind == K_CHOICE || r.kind == K_TOGGLE) {
        v->at = at_of(k, r, v->picks);
        if (v->at >= 0) v->value = v->picks[(size_t)v->at].name;
        else if (!r.key[0] || k.get(r.key).empty()) v->value = word(W_CUSTOM, k.f.lang);
        else v->value = k.get(r.key) + (r.unit ? r.unit : "");
    }
    v->changed = !as_it_comes(k, r, *v);
    v->restart = waits(r, *v);
    return true;
}

void put(const std::string& key, const std::string& value)
{
    if (key == "GT5_FREECAM" || key == "GT5_AUTOPILOT") row_session(key.c_str(), !value.empty() && value != "0");
    else gt5_setting_set(key.c_str(), value.c_str());
}
// Upscaling and Anti-aliasing are one switch of the game's: an upscaler puts the player's anti-aliasing aside, Off brings it back.
bool upscaler(const std::string& aa) { return ieq(aa.substr(0, 2), "dl") || ieq(aa.substr(0, 3), "fsr") || ieq(aa.substr(0, 4), "xess"); }
void upscaling_pick(const std::string& to)
{
    char now[64], kept[64];
    gt5_setting_stored("LD_AA", now, sizeof now);
    gt5_setting_stored("LD_AA_PLAIN", kept, sizeof kept);
    if (upscaler(to)) {
        if (!upscaler(now)) put("LD_AA_PLAIN", now);
        put("LD_AA", to);
    } else if (upscaler(now)) {
        put("LD_AA", upscaler(kept) ? "" : kept);
        put("LD_AA_PLAIN", "");
    }
}

}  // namespace

int rows_count() { return (int)(sizeof k_rows / sizeof k_rows[0]); }
const ListRow* row_by_id(const char* id)
{
    for (const ListRow& r : k_rows) if (!strcmp(r.id, id)) return &r;
    return nullptr;
}
const char* group_name(int g, int lang) { return g >= 0 && g < (int)(sizeof k_group_name / sizeof k_group_name[0]) ? in_lang(k_group_name[g], lang) : ""; }
const char* place_name(int p, int lang)
{
    static const Word w[PLACES] = { W_GRAPHICS, W_CONTROLS, W_GAME, W_ALL };
    return p >= 0 && p < PLACES ? word(w[p], lang) : "";
}
const char* word_custom(int lang) { return word(W_CUSTOM, lang); }

std::string number_text(const ListRow& r, double v)
{
    char b[48];
    snprintf(b, sizeof b, "%.1f", v);
    std::string s = b;
    for (char& c : s) if (c == ',') c = '.';
    if (s.size() > 2 && s.compare(s.size() - 2, 2, ".0") == 0) s.resize(s.size() - 2);
    if (s == "-0") s = "0";
    return s + (r.unit ? r.unit : "");
}

bool row_view(const ListRow& r, const RowFacts& f, RowView* out)
{
    Look k(f);
    return view_in(k, r, out);
}
std::vector<RowView> rows_now(const RowFacts& f)
{
    std::vector<RowView> out;
    Look k(f);
    RowView v;
    for (const ListRow& r : k_rows) if (view_in(k, r, &v)) out.push_back(v);
    return out;
}

int row_next(const RowView& v, int dir)
{
    const int n = (int)v.picks.size();
    if (n < 2 || !dir) return -1;
    if (v.at < 0) return dir > 0 ? 0 : n - 1;
    const ListRow& r = *v.row;
    const bool sizes = r.source == S_RESOLUTIONS || r.source == S_RATES || (r.unit && r.unit[0]);
    if (sizes && (dir > 0 ? v.at == n - 1 : !v.at)) return -1;   // past the largest comes no small one
    return (v.at + (dir > 0 ? 1 : n - 1)) % n;
}
void row_pick(const RowView& v, int pick)
{
    if (pick < 0 || pick >= (int)v.picks.size()) return;
    if (!strcmp(v.row->id, "upscaling")) { upscaling_pick(v.picks[(size_t)pick].sets[0].second); return; }
    for (const auto& s : v.picks[(size_t)pick].sets) put(s.first, s.second);
}
void row_reset(const RowView& v)
{
    if (!strcmp(v.row->id, "upscaling")) { upscaling_pick(""); return; }
    for (const std::string& key : keys_of(v)) put(key, def(key));
}
bool row_step_number(const RowView& v, int dir, int steps)
{
    const ListRow& r = *v.row;
    if (r.kind != K_NUMBER || !dir) return false;
    // from a number between two steps to the next one
    const double at = (v.number - r.min) / r.step;
    double to = dir > 0 ? floor(at + 1e-6) + steps : ceil(at - 1e-6) - steps;
    double n = r.min + to * r.step;
    n = n < r.min ? r.min : n > r.max ? r.max : n;
    if (fabs(n - v.number) < r.step * 0.01) return false;
    return gt5_setting_set_number(r.key, n) != 0;
}

}  // namespace gt5m
