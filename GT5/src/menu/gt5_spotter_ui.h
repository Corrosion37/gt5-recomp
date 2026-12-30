// gt5_spotter_ui.h - what the spotter and the race engineer show instead of saying it (gt5_spotter.cpp). Part of gt5_menu_ui.cpp.
//
// The spotter's lights (GT5_SPOTTER=light): a bar of light at the edge of the picture on the side a car is on, amber, red when the
// two are about to touch; it comes and goes softly. The engineer's sentences (GT5_ENGINEER, unless they are only heard): a card at
// the right, low enough to leave the list of drivers alone, for as long as it takes to read.
#pragma once

extern "C" int gt5_spotter_light(float* left, float* right);
extern "C" int gt5_engineer_card(char* text, size_t cap, float* age, float* stay, int* act);

static float s_lights[2];                    // as drawn: 0 .. 1
static float s_lights_near[2];

// Anything to draw now?
bool ui_calls_due()
{
    float l = 0.0f, r = 0.0f, age, stay;
    char t[8];
    int act;
    const bool on = gt5_spotter_light(&l, &r) != 0;
    return (on && (l > 0.0f || r > 0.0f)) || s_lights[0] > 0.0f || s_lights[1] > 0.0f || gt5_engineer_card(t, sizeof t, &age, &stay, &act);
}

static void spotter_lights()
{
    float near_[2] = {};
    if (!gt5_spotter_light(&near_[0], &near_[1])) near_[0] = near_[1] = 0.0f;
    const ImGuiIO& io = ImGui::GetIO();
    const float W = io.DisplaySize.x, H = io.DisplaySize.y, dt = fminf(io.DeltaTime, 0.1f);
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    for (int i = 0; i < 2; i++) {
        const float want = near_[i] > 0.0f ? 1.0f : 0.0f;
        s_lights[i] = clampf(s_lights[i] + (want > 0.0f ? dt / 0.10f : -dt / 0.35f), 0.0f, 1.0f);
        if (want > 0.0f) s_lights_near[i] += (near_[i] - s_lights_near[i]) * fminf(dt * 10.0f, 1.0f);
        if (s_lights[i] <= 0.0f) { s_lights_near[i] = 0.35f; continue; }
        const float a = s_lights[i] * s_lights[i] * (3.0f - 2.0f * s_lights[i]), n = clampf((s_lights_near[i] - 0.45f) / 0.5f, 0.0f, 1.0f);
        const ImVec4 col(kNext.x + (kAccentHot.x - kNext.x) * n, kNext.y + (kAccentHot.y - kNext.y) * n, kNext.z + (kAccentHot.z - kNext.z) * n, 1.0f);
        const auto at = [&](float k) { return ImGui::ColorConvertFloat4ToU32(ImVec4(col.x, col.y, col.z, a * k)); };
        // A bar with a glow into the picture, in the middle of the edge's height. Four strips, so that its ends are soft.
        const float cy = H * 0.52f, half = S(150), wide = S(46) + S(26) * s_lights_near[i], e = i ? W : 0.0f, d = i ? -1.0f : 1.0f;
        const float ys[5] = { cy - half, cy - half * 0.45f, cy, cy + half * 0.45f, cy + half };
        const float ks[5] = { 0.0f, 0.42f, 0.55f, 0.42f, 0.0f };
        for (int k = 0; k < 4; k++) {
            const ImVec2 p0(i ? e - wide : e, ys[k]), p1(i ? e : e + wide, ys[k + 1]);
            const ImU32 t = at(ks[k]), b = at(ks[k + 1]), none = at(0.0f);
            if (i) dl->AddRectFilledMultiColor(p0, p1, none, t, b, none); else dl->AddRectFilledMultiColor(p0, p1, t, none, none, b);
        }
        const float bx = e + d * S(14), bw = S(5), bh = S(74);
        dl->AddRectFilled(ImVec2(fminf(bx, bx + d * bw) - S(1), cy - bh - S(1)), ImVec2(fmaxf(bx, bx + d * bw) + S(1), cy + bh + S(1)), IM_COL32(8, 10, 14, (int)(120.0f * a)), S(3.5f));
        dl->AddRectFilled(ImVec2(fminf(bx, bx + d * bw), cy - bh), ImVec2(fmaxf(bx, bx + d * bw), cy + bh), at(0.95f), S(2.5f));
    }
}

static void engineer_card()
{
    char text[256];
    float age, stay;
    int act;
    if (!gt5_engineer_card(text, sizeof text, &age, &stay, &act)) return;
    const float in = clampf(age / 0.28f, 0.0f, 1.0f), out = clampf((stay - age) / 0.35f, 0.0f, 1.0f);
    const float ease = 1.0f - (1.0f - in) * (1.0f - in) * (1.0f - in), a = ease * out;
    const ImGuiIO& io = ImGui::GetIO();
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    ImFont* const f = ImGui::GetFont();
    const float px = base_px() * 1.3f, tiny = small_px(), pad = S(14), most = fminf(S(500), io.DisplaySize.x * 0.30f);
    const ImVec2 q = f->CalcTextSizeA(px, FLT_MAX, most - 2.0f * pad, text);
    const char* const head = T("Engineer", "工程师");
    const float hw = f->CalcTextSizeA(tiny, FLT_MAX, 0.0f, head).x, bars = S(18);
    const float w = floorf(fmaxf(q.x, hw + bars + S(8)) + 2.0f * pad), h = floorf(S(9) * 2.0f + tiny + S(3) + q.y);
    const float x = floorf(io.DisplaySize.x - S(16) - w + (1.0f - ease) * S(28)), y = floorf(io.DisplaySize.y * 0.735f);   // under GT5's list of the cars
    const auto c = [&](ImVec4 v, float k) { v.w *= a * k; return ImGui::GetColorU32(v); };
    dl->AddRectFilled(ImVec2(x, y), ImVec2(x + w, y + h), c(ImVec4(8 / 255.0f, 10 / 255.0f, 14 / 255.0f, 0.72f), 1.0f), S(6));
    dl->AddRectFilled(ImVec2(x, y + S(8)), ImVec2(x + S(3), y + h - S(8)), c(act ? kNext : kBlue, 1.0f));
    // The radio: three bars that move while the sentence is new.
    const float by = y + S(9) + tiny * 0.82f, live = clampf((1.6f - age) / 0.5f, 0.0f, 1.0f);
    for (int i = 0; i < 3; i++) {
        const float up = tiny * (0.28f + 0.42f * live * fabsf(sinf(age * (9.0f + 2.3f * (float)i) + (float)i * 1.7f)));
        dl->AddRectFilled(ImVec2(x + pad + S(5) * (float)i, by - up), ImVec2(x + pad + S(5) * (float)i + S(3), by), c(act ? kNext : kBlue, 1.0f), S(1));
    }
    dl->AddText(f, tiny, ImVec2(x + pad + bars, y + S(9)), c(kDim, 1.0f), head);
    dl->AddText(f, px, ImVec2(x + pad, y + S(9) + tiny + S(3)), c(kText, 1.0f), text, nullptr, most - 2.0f * pad);
}

void ui_build_calls()
{
    spotter_lights();
    engineer_card();
}
