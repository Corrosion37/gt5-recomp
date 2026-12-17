// gt5_drift_ui.cpp - [drift] the drift display (GT5_HUD_DRIFT): the drift angle and the port's own drift points,
// over the game while the player drives, top centre under the lap time difference. Off unless switched on; not
// drawn with the HUD hidden or the menu open. Job wlook, item 42 of the 17 Dec list.
//
// Where the numbers come from: gt5_telemetry.cpp's update of the player's car (its velocity, Gt5CarState.vel) and
// the radar's read of the same update (gt5_radar_world: the car's front and right in the world). The telemetry
// reads the radar's part while this display is on (GT5_HUD_DRIFT in its refresh), also with the radar off; the
// radar's checks run as they do for the radar (gt5_telemetry.cpp, [radar]). Where the radar can't read the race's
// car list (no race organizer seen) there is no angle and nothing is drawn. The points: gt5_drift.h.
// Every renderer the menu draws on (DirectX 12, Vulkan). Never seen in a race when written.
#include "gt5_menu_internal.h"
#include "gt5_drift.h"
#include "gt5_lang_data.h"
#include "../gt5_telemetry.h"

#include <math.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <unordered_map>

namespace gt5m {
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
};
Drift d;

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
        const float dt = d.last_t > 0.0 ? (float)(st.host_time - d.last_t) : 0.0f;
        gt5drift::step(d.score, abs_a, st.speed_ms, dt, st.host_time);
        d.last_t = st.host_time;
        d.last_seq = st.seq;
        if (!d.said) {
            d.said = true;
            fprintf(stderr, "[drift] first reading: angle %.1f degrees at %.0f km/h\n", a, st.speed_ms * 3.6f);
        }
    }
    d.shown += (abs_a - d.shown) * 0.35f;

    const ImGuiIO& io = ImGui::GetIO();
    const float W = io.DisplaySize.x, H = io.DisplaySize.y;
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    const float b = ImGui::GetStyle().FontSizeBase;
    // Top centre, under where the lap time difference is (gt5_menu_ui.cpp: H * 0.2 and one line of 1.5x text).
    const float y0 = floorf(H * 0.2f + b * 1.5f + DS(12) + DS(10));
    const float bw = DS(260), pad = DS(12);
    char angle[16], run[32], best[64];
    snprintf(angle, sizeof angle, "%.0f\xC2\xB0", d.shown);                  // "32°"
    const float run_v = d.score.run > 0.0f ? d.score.run : d.score.last;
    points_text(run, sizeof run, run_v);
    char bp[24];
    points_text(bp, sizeof bp, d.score.best);
    snprintf(best, sizeof best, "%s %s", DT("Best", "最佳"), bp);
    ImGui::PushFont(nullptr, floorf(b * 1.6f));
    const ImVec2 as = ImGui::CalcTextSize(angle);
    ImGui::PopFont();
    ImGui::PushFont(nullptr, floorf(b * 1.15f));
    const ImVec2 rs = ImGui::CalcTextSize(run);
    ImGui::PopFont();
    const float small_px = floorf(b * 0.9f);
    ImGui::PushFont(nullptr, small_px);
    const char* note = d.score.spun ? DT("Spun", "打滑失控") : nullptr;
    const ImVec2 bs = ImGui::CalcTextSize(best);
    const ImVec2 ns = note ? ImGui::CalcTextSize(note) : ImVec2(0, 0);
    ImGui::PopFont();
    const float h = pad + as.y + DS(6) + DS(6) + DS(6) + rs.y + DS(2) + bs.y + pad;
    const ImVec2 p0(floorf((W - bw) * 0.5f), y0), p1(p0.x + bw, p0.y + h);
    dl->AddRectFilled(p0, p1, IM_COL32(8, 10, 14, 165), DS(6));
    float y = p0.y + pad;
    // The angle, big, in the middle: white below 10 degrees, green in a drift, amber past 60.
    const ImVec4 acol = abs_a < gt5drift::kMinAngle || st.speed_ms < gt5drift::kMinSpeed ? kDriftDim
                      : abs_a > 60.0f ? kDriftNext : kDriftLive;
    ImGui::PushFont(nullptr, floorf(b * 1.6f));
    dl->AddText(ImVec2(floorf((W - as.x) * 0.5f), y), ImGui::GetColorU32(acol), angle);
    ImGui::PopFont();
    y += as.y + DS(6);
    // A bar from the middle toward the side the car slides to, full at 90 degrees.
    const float x0 = p0.x + pad, x1 = p1.x - pad, xc = floorf((x0 + x1) * 0.5f), half = xc - x0;
    dl->AddRectFilled(ImVec2(x0, y), ImVec2(x1, y + DS(6)), IM_COL32(255, 255, 255, 34), DS(3));
    const float f = fminf(abs_a / 90.0f, 1.0f) * (a < 0.0f ? -1.0f : 1.0f);
    if (fabsf(f) * half >= 1.0f)
        dl->AddRectFilled(ImVec2(fminf(xc, xc + f * half), y), ImVec2(fmaxf(xc, xc + f * half), y + DS(6)), ImGui::GetColorU32(acol), DS(3));
    dl->AddRectFilled(ImVec2(xc - DS(1), y - DS(2)), ImVec2(xc + DS(1), y + DS(8)), IM_COL32(255, 255, 255, 150));
    y += DS(6) + DS(6);
    // The run going on (or the last one, dimmed), then the best and a word after a spin.
    ImGui::PushFont(nullptr, floorf(b * 1.15f));
    dl->AddText(ImVec2(floorf((W - rs.x) * 0.5f), y), ImGui::GetColorU32(d.score.run > 0.0f ? kDriftText : kDriftDim), run);
    ImGui::PopFont();
    y += rs.y + DS(2);
    ImGui::PushFont(nullptr, small_px);
    if (note) {
        const float gap = DS(14), tw = bs.x + gap + ns.x, tx = floorf((W - tw) * 0.5f);
        dl->AddText(ImVec2(tx, y), ImGui::GetColorU32(kDriftDim), best);
        dl->AddText(ImVec2(tx + bs.x + gap, y), ImGui::GetColorU32(kDriftRed), note);
    } else {
        dl->AddText(ImVec2(floorf((W - bs.x) * 0.5f), y), ImGui::GetColorU32(kDriftDim), best);
    }
    ImGui::PopFont();
}

}  // namespace gt5m
