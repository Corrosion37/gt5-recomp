// gt5_drift_ui.cpp - [drift] the drift display (GT5_HUD_DRIFT): the drift angle and the port's own drift points,
// over the game while the player drives, beside the mirror (a piece of the HUD layout: "drift").
// Off unless switched on; not drawn with the HUD hidden or the menu open. While nothing drifts it stands back.
//
// The best run of every track is kept in laps\drift.txt (from the GT5 folder), one line a track: its number and the points.
// The launcher shows them (Live.cs).
//
// Where the numbers come from: gt5_telemetry.cpp's update of the player's car (its velocity, Gt5CarState.vel) and
// the radar's read of the same update (gt5_radar_world: the car's front and right in the world). The telemetry
// reads the radar's part while this display is on (GT5_HUD_DRIFT in its refresh), also with the radar off; the
// radar's checks run as they do for the radar (gt5_telemetry.cpp, [radar]). Where the radar can't read the race's
// car list (no race organizer seen) there is no angle and nothing is drawn. The points: gt5_drift.h.
// Every renderer the menu draws on (DirectX 12, Vulkan).
#include "gt5_menu_internal.h"
#include "gt5_drift.h"
#include "imgui_internal.h"
#include "gt5_lang_data.h"
#include "../gt5_telemetry.h"

#include <math.h>
#include <stdio.h>
#include <string.h>
#include <filesystem>
#include <map>
#include <string>
#include <unordered_map>

extern "C" unsigned gt5_race_course(void);       // gt5_telemetry.cpp: the race's track, 0 not known

namespace gt5m {
ImRect drift_box(float W, float H);       // gt5_hud_edit_ui.h: as the HUD layout has it

namespace {

const ImVec4 kDriftText(232 / 255.f, 234 / 255.f, 240 / 255.f, 1.0f);   // as gt5_menu_ui.cpp's kText
const ImVec4 kDriftDim(150 / 255.f, 156 / 255.f, 172 / 255.f, 1.0f);    // kDim
const ImVec4 kDriftLive(110 / 255.f, 205 / 255.f, 130 / 255.f, 1.0f);   // kLive
const ImVec4 kDriftNext(240 / 255.f, 180 / 255.f, 70 / 255.f, 1.0f);    // kNext
const ImVec4 kDriftRed(236 / 255.f, 56 / 255.f, 62 / 255.f, 1.0f);      // kAccentHot

float DS(float v) { return v * ui.scale; }

// As gt5_menu_ui.cpp's T(): Chinese, or the English looked up in the language's table (GT5/lang/<code>.txt).
const char* DT(const char* en, const char* zh)
{
    if (ui.zh && zh) return zh;
    static const gt5_lang_table* built = nullptr;
    static std::unordered_map<std::string, const char*> map;
    if (!ui.lang || !en || !*en) return en;
    if (built != ui.lang) {
        map.clear();
        for (const gt5_lang_pair* p = ui.lang->pairs; p->en; p++) map.emplace(p->en, p->tr);
        built = ui.lang;
    }
    const auto it = map.find(en);
    return it == map.end() ? en : it->second;
}

struct Drift {
    unsigned gen = ~0u;
    bool on = false;
    gt5drift::Score score;
    double last_t = 0.0;
    uint32_t last_seq = 0;
    float shown = 0.0f;          // the angle shown, a little smoothed
    bool said = false;
    unsigned course = 0;         // the track the best run is of
    double course_at = -10.0;    // when it was looked at last
    std::map<unsigned, float> best;
    bool read = false;
    int banked = 0;
    double banked_at = -10.0;    // the last run was banked then
    double busy_at = -10.0;      // it drifted last
    double here_at = -10.0;      // a race began, or it was switched on: it is there for a moment without a drift, too
    float bright = 0.0f;         // 0 gone .. 1 all there
};
Drift d;

const char* const k_file = "laps/drift.txt";

void bests_read()
{
    if (d.read) return;
    d.read = true;
    if (FILE* f = fopen(k_file, "r")) {
        unsigned c;
        float v;
        while (fscanf(f, "%u %f", &c, &v) == 2) if (v > 0.0f && v < 1e9f) d.best[c] = v;
        fclose(f);
    }
}
// Written beside it first: a full disk or a stop in the middle leaves the old one.
void bests_write()
{
    std::error_code ec;
    std::filesystem::create_directories("laps", ec);
    const std::string tmp = std::string(k_file) + ".new";
    FILE* f = fopen(tmp.c_str(), "w");
    if (!f) return;
    for (const auto& b : d.best) fprintf(f, "%u %.0f\n", b.first, b.second);
    if (fclose(f) == 0) std::filesystem::rename(tmp, k_file, ec);
}
// The best run belongs to the track; on one that isn't known it is this drive's.
void track(double now)
{
    if (now - d.course_at < 1.0) return;
    d.course_at = now;
    const unsigned c = gt5_race_course();
    if (c == d.course) return;
    bests_read();
    d.course = c;
    d.score = gt5drift::Score();
    const auto it = d.best.find(c);
    if (c && it != d.best.end()) d.score.best = it->second;
}

void refresh()
{
    if (d.gen == g_gt5_settings_gen) return;
    d.gen = g_gt5_settings_gen;
    const bool on = gt5_setting_bool("GT5_HUD_DRIFT", 0) != 0;
    if (on != d.on) {
        d.score = gt5drift::Score();
        d.last_t = 0.0;
        fprintf(stderr, "[drift] drift display %s\n", on ? "on: angle and points while driving" : "off");
    }
    d.on = on;
}

// "12 345": the points with a thin gap every three digits, no decimals.
void points_text(char* out, size_t n, float v)
{
    char raw[24];
    snprintf(raw, sizeof raw, "%.0f", v < 0.0f ? 0.0f : v);
    const size_t len = strlen(raw);
    size_t o = 0;
    for (size_t i = 0; i < len && o + 2 < n; i++) {
        if (i && (len - i) % 3 == 0) out[o++] = ' ';
        out[o++] = raw[i];
    }
    out[o] = 0;
}

}  // namespace

bool drift_hud_on()
{
    refresh();
    return d.on;
}

void ui_build_drift()
{
    refresh();
    if (!d.on) return;
    Gt5CarState st;
    Gt5RadarWorld w;
    if (!gt5_car_state_read(&st) || !(st.valid & GT5T_VELOCITY) || !gt5_radar_world(&w)) return;
    if (w.seq != st.seq && fabs(w.host_time - st.host_time) > 0.1) return;   // the heading of another moment
    // The velocity over the ground in the world's x, y (gt5_telemetry.cpp: vel = {x, z-up, -y} of the game's)
    const float v[2] = { st.vel[0], -st.vel[2] };
    const float a = gt5drift::angle_deg(v, w.fwd, w.right);
    const float abs_a = fabsf(a);
    if (st.seq != d.last_seq) {                         // the points move on with the game's updates only
        track(st.host_time);
        if (d.last_t <= 0.0 || st.host_time - d.last_t > 3.0) d.here_at = st.host_time;
        const float dt = d.last_t > 0.0 ? (float)(st.host_time - d.last_t) : 0.0f;
        gt5drift::step(d.score, a, st.speed_ms, dt, st.host_time);
        d.last_t = st.host_time;
        d.last_seq = st.seq;
        if (d.score.drifting || d.score.run > 0.0f) d.busy_at = st.host_time;
        if (d.score.banked != d.banked) {
            d.banked = d.score.banked;
            d.banked_at = st.host_time;
            if (d.score.record && d.course) { d.best[d.course] = d.score.best; bests_write(); }
        }
        if (!d.said) {
            d.said = true;
            fprintf(stderr, "[drift] first reading: angle %.1f degrees at %.0f km/h, track %u, best %.0f\n", a, st.speed_ms * 3.6f, d.course, d.score.best);
        }
    }
    d.shown += (abs_a - d.shown) * 0.35f;
    const bool busy = st.host_time - d.busy_at < 4.0 || st.host_time - d.here_at < 6.0;
    d.bright += ((busy ? 1.0f : 0.0f) - d.bright) * fminf(ImGui::GetIO().DeltaTime * (busy ? 12.0f : 3.0f), 1.0f);

    const ImGuiIO& io = ImGui::GetIO();
    const float W = io.DisplaySize.x, H = io.DisplaySize.y;
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    const ImRect box = drift_box(W, H);
    float k, alpha;
    if (!drift_placed(&k, &alpha)) return;
    const float see = alpha * d.bright;
    if (see < 0.01f) return;                                 // nobody drifts: the picture is free
    const auto ink = [&](ImVec4 c, float more = 1.0f) { c.w *= see * more; return ImGui::ColorConvertFloat4ToU32(c); };
    const auto dark = [&](int of255) { return IM_COL32(8, 10, 14, (int)((float)of255 * see)); };
    const auto light = [&](int of255) { return IM_COL32(255, 255, 255, (int)((float)of255 * see)); };
    ImFont* const f = ImGui::GetFont();
    const auto mid = [&](float px, float x, float y, ImU32 c, const char* s) {
        dl->AddText(f, px, ImVec2(floorf(x - f->CalcTextSizeA(px, FLT_MAX, 0.0f, s).x * 0.5f), y), c, s);
    };
    const float b = ImGui::GetStyle().FontSizeBase * k, u = ui.scale * k;
    dl->AddRectFilled(box.Min, box.Max, dark(172), 7.0f * u);
    const float xc = floorf((box.Min.x + box.Max.x) * 0.5f);
    const bool spin = abs_a > gt5drift::kSpinAngle && st.speed_ms >= gt5drift::kMinSpeed, in = d.score.drifting;
    const ImVec4 acol = spin ? kDriftRed : !in ? kDriftDim : abs_a > 60.0f ? kDriftNext : kDriftLive;
    // The angle on an arc: straight on in the middle, 90 degrees to each side; the needle to the side the car slides to.
    const ImVec2 c(xc, box.Min.y + 82.0f * u);
    const float R = 66.0f * u, up = -IM_PI * 0.5f, wide = 7.0f * u;
    dl->PathArcTo(c, R, up - IM_PI * 0.5f, up + IM_PI * 0.5f, 40);
    dl->PathStroke(light(38), wide);
    const float at = fminf(d.shown, 90.0f) / 90.0f * IM_PI * 0.5f * (a < 0.0f ? -1.0f : 1.0f);
    if (fabsf(at) > 0.02f) {
        dl->PathArcTo(c, R, fminf(up, up + at), fmaxf(up, up + at), 28);
        dl->PathStroke(ink(acol), wide);
    }
    for (int i = -3; i <= 3; i++) {                          // a mark every 30 degrees
        const float th = up + IM_PI / 6.0f * (float)i, r0 = R - 9.0f * u, r1 = R - (i ? 13.0f : 16.0f) * u;
        dl->AddLine(ImVec2(c.x + cosf(th) * r0, c.y + sinf(th) * r0), ImVec2(c.x + cosf(th) * r1, c.y + sinf(th) * r1), light(i ? 90 : 170), 1.5f * u);
    }
    char text[48];
    snprintf(text, sizeof text, "%.0f\xC2\xB0", d.shown);
    mid(b * 1.9f, xc + b * 0.16f, c.y - b * 1.95f, ink(in || spin ? kDriftText : kDriftDim), text);
    // The run: its points, and how much more they count for the changes of side. Banked: lit for two seconds.
    const float y = c.y + 7.0f * u, since = (float)(st.host_time - d.banked_at);
    const bool running = d.score.run > 0.0f, fresh = !running && since < 2.0f;
    points_text(text, sizeof text, running ? d.score.run : d.score.last);
    if (running || d.score.last > 0.0f)
        mid(b * 1.9f, xc, y, ink(running ? kDriftText : fresh ? (d.score.record ? kDriftLive : kDriftNext) : kDriftDim), text);
    if (running && d.score.chain > 0) {
        char x[16];
        snprintf(x, sizeof x, "\xC3\x97%.4g", gt5drift::times(d.score));
        const float w0 = f->CalcTextSizeA(b * 1.9f, FLT_MAX, 0.0f, text).x;
        dl->AddText(f, b * 0.95f, ImVec2(floorf(xc + w0 * 0.5f + 7.0f * u), y + b * 0.18f), ink(kDriftNext), x);
    }
    const float yb = y + b * 1.9f + 5.0f * u;
    if (d.score.spun) mid(b * 0.95f, xc, yb, ink(kDriftRed), DT("Spun", "打滑失控"));
    else if (fresh && d.score.record) mid(b * 0.95f, xc, yb, ink(kDriftLive), DT("New best", "新纪录"));
    else if (d.score.best > 0.0f) {
        char p[24];
        points_text(p, sizeof p, d.score.best);
        snprintf(text, sizeof text, "%s %s", DT("Best", "最佳"), p);
        mid(b * 0.95f, xc, yb, ink(kDriftDim), text);
    }
}

}  // namespace gt5m
