// gt5_menu_ui.cpp - what the F1 menu puts on the screen. UTF-8.
//
// The menu: the left half of the picture, four tabs, one list. A row is a name and a value between two arrows; the rows are
// GT5/config/settings.toml's (gt5_menu_rows.cpp says which are there and what a press does). The key map, the wheel map and the
// HUD editor are the same list with other lines in it. Everything is drawn here with Dear ImGui's draw list and moved by lead():
// no widgets of Dear ImGui's, so mouse, keyboard and controller do the same everywhere.
//
// Also here: the question before the game quits, the PS3's own messages, the FPS counter, the notices, and what is drawn over a
// race (pedals, lap time difference, the overtaken car's card, the radar; sector times and fuel in gt5_hud_edit_ui.h).
#include "gt5_menu_internal.h"
#include "gt5_menu_rows.h"
#include "gt5_photo.h"
#include "../gt5_passcard.h"
#include "../gt5_telemetry.h"
#include "../gt5_hud_layout.h"   // [hudlay]

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "gt5_lang_data.h"
#include <string>
#include <unordered_map>
#include <vector>
#include "imgui_internal.h"   // ImRect, ImTextCharFromUtf8

extern "C" {
int gt5_hud_found(void);
int ps3_display_wide(void);
int cellPad_symbol_device(void);                             // libs/input/cellPad.h: what was used last: 1 keys, 2 Xbox, 3 PlayStation
int gt5_radar_read(struct Gt5Radar* out, float range_m);
long long ps3_savedata_since_ms(void);                       // libs/system/cellSaveData.c
void rsx_card_time_read(unsigned long long* us, unsigned* pictures);   // libs/video/rsx_frame_rate.h
}

namespace gt5m {

namespace {

const ImVec4 kText(1.0f, 1.0f, 1.0f, 1.0f);
const ImVec4 kDim(152 / 255.f, 160 / 255.f, 173 / 255.f, 1.0f);
const ImVec4 kSoft(196 / 255.f, 202 / 255.f, 212 / 255.f, 1.0f);
const ImVec4 kAccent(224 / 255.f, 32 / 255.f, 43 / 255.f, 1.0f);
const ImVec4 kAccentHot(236 / 255.f, 56 / 255.f, 62 / 255.f, 1.0f);
const ImVec4 kBlue(64 / 255.f, 140 / 255.f, 230 / 255.f, 1.0f);
const ImVec4 kLive(110 / 255.f, 205 / 255.f, 130 / 255.f, 1.0f);
const ImVec4 kNext(240 / 255.f, 180 / 255.f, 70 / 255.f, 1.0f);
const ImU32 kPanel = IM_COL32(10, 11, 15, 252), kBox = IM_COL32(10, 11, 15, 179), kRowHot = IM_COL32(255, 255, 255, 23), kCap = IM_COL32(255, 255, 255, 36);
ImU32 c32(const ImVec4& c, float alpha = 1.0f) { return ImGui::ColorConvertFloat4ToU32(ImVec4(c.x, c.y, c.z, c.w * alpha)); }

// Languages other than English and Chinese: the English text looked up in gt5_lang_data.h (GT5/lang/<code>.txt). A text with no
// translation shows in English.
const char* TR(const char* en)
{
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
const char* T(const char* en, const char* zh) { return ui.zh && zh ? zh : TR(en); }

// Two sizes. S: what lies over a race, by the monitor's scaling (gt5_menu.cpp text_px). M: the menu, the questions, the counter and
// the notices, in points of a picture 1080 high, so they look the same on every screen.
float S(float v) { return v * ui.scale; }
float M(float v)
{
    const ImVec2 d = ImGui::GetIO().DisplaySize;
    const float h = d.x * 9.0f / 16.0f < d.y ? d.x * 9.0f / 16.0f : d.y;
    return v * h / 1080.0f * ui.size;
}
float base_px() { return ImGui::GetStyle().FontSizeBase; }
float small_px() { return base_px() * 0.82f; }
const float kLeft = 46.0f;                   // where the lines of the menu begin
float clampf(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }
void rect_out(float* out, const ImVec2& a, const ImVec2& b) { out[0] = a.x; out[1] = a.y; out[2] = b.x; out[3] = b.y; }

// ---- text -------------------------------------------------------------------------------------------------------------------

ImFont* plain() { return ImGui::GetFont(); }
ImFont* strong() { ImFont* f = strong_font(); return f ? f : plain(); }
float wide_of(ImFont* f, float px, const char* t) { return f->CalcTextSizeA(px, FLT_MAX, 0.0f, t).x; }

// The text as it fits: a little smaller, and if that isn't enough cut after a whole character, with "...". Cuts are counted: the
// picture test wants none. A name that isn't ours (a wheel's, a file's) keeps its size and may be cut.
const char* fitted(ImFont* f, float* px, const char* text, float room, char* buf, size_t cap, bool ours)
{
    const float w = wide_of(f, *px, text);
    if (w <= room || room <= 0.0f) return text;
    const float k = room / w;
    if (ours) *px *= k > 0.88f ? k * 0.995f : 0.88f;
    if (ours && k > 0.88f) return text;
    static const char dots[] = "\xE2\x80\xA6";
    const float most = room - wide_of(f, *px, dots);
    const char* const end = text + strlen(text);
    size_t keep = 0;
    for (const char* p = text; p < end;) {
        unsigned int c = 0;
        const int n = ImTextCharFromUtf8(&c, p, end);
        if (n <= 0 || f->CalcTextSizeA(*px, FLT_MAX, 0.0f, text, p + n).x > most) break;
        p += n;
        if (c != ' ' && c != '(' && c != 0x3000 && c != 0xFF08) keep = (size_t)(p - text);
    }
    if (keep + sizeof dots > cap) keep = cap > sizeof dots ? cap - sizeof dots : 0;
    snprintf(buf, cap, "%.*s%s", (int)keep, text, dots);
    if (ours) { ui.tv.cuts++; snprintf(ui.tv.cut_text, sizeof ui.tv.cut_text, "%s", text); }
    return buf;
}
// At height y (its middle); where: 0 from x on, 1 around x, 2 up to x. Returns its width.
float put(ImDrawList* dl, ImFont* f, float px, float x, float y, ImU32 col, const char* text, int where = 0, float room = 0.0f, bool ours = true)
{
    char b[256];
    if (room > 0.0f) text = fitted(f, &px, text, room, b, sizeof b, ours);
    const ImVec2 s = f->CalcTextSizeA(px, FLT_MAX, 0.0f, text);
    x -= where == 1 ? s.x * 0.5f : where == 2 ? s.x : 0.0f;
    dl->AddText(f, px, ImVec2(floorf(x + 0.5f), floorf(y - s.y * 0.5f + 0.5f)), col, text);
    return s.x;
}
void chevron(ImDrawList* dl, float x, float y, float r, int dir, ImU32 col)
{
    const ImVec2 p[3] = { ImVec2(x - (float)dir * r * 0.5f, y - r), ImVec2(x + (float)dir * r * 0.5f, y), ImVec2(x - (float)dir * r * 0.5f, y + r) };
    dl->AddPolyline(p, 3, col, fmaxf(M(2.6f), 1.4f));
}
// Take it back: an arrow that goes round, against the clock.
void round_arrow(ImDrawList* dl, float x, float y, float r, ImU32 col)
{
    const float a0 = -2.2f, a1 = 2.9f, h = r * 0.95f;
    dl->PathArcTo(ImVec2(x, y), r, a0, a1, 24);
    dl->PathStroke(col, fmaxf(M(2.4f), 1.3f));
    const ImVec2 e(x + cosf(a0) * r, y + sinf(a0) * r);
    dl->AddTriangleFilled(ImVec2(e.x - h * 0.75f, e.y + h * 0.45f), ImVec2(e.x + h * 0.35f, e.y + h * 0.6f), ImVec2(e.x - h * 0.25f, e.y - h * 0.65f), col);
}
// From the next start on: a clock.
void small_clock(ImDrawList* dl, float x, float y, float r, ImU32 col)
{
    const float w = fmaxf(M(2.0f), 1.2f);
    const ImVec2 hands[3] = { ImVec2(x, y - r * 0.58f), ImVec2(x, y), ImVec2(x + r * 0.48f, y) };
    dl->AddCircle(ImVec2(x, y), r, col, 24, w);
    dl->AddPolyline(hands, 3, col, w);
}

// ---- keys --------------------------------------------------------------------------------------------------------------------

// What was pressed this frame, whatever it was pressed on.
struct Keys {
    int up_down = 0, left_right = 0, tab = 0, group = 0, edge = 0;     // edge: Home, End
    bool enter = false, back = false, add = false, clear = false, quit = false;
    float held = 0.0f;                                                  // how long Left or Right is down
};
bool hit(ImGuiKey a, ImGuiKey b, bool repeat = false) { return ImGui::IsKeyPressed(a, repeat) || ImGui::IsKeyPressed(b, repeat); }
bool g_unseen;                              // ui_ready lays the pages out: every line of them, and nobody presses anything
Keys keys_now(const PadEdges& pad)
{
    Keys k;
    if (g_unseen) return k;
    const auto held = [](ImGuiKey a, ImGuiKey b) { return fmaxf(ImGui::GetKeyData(a)->DownDuration, ImGui::GetKeyData(b)->DownDuration); };
    k.up_down = (int)hit(ImGuiKey_DownArrow, ImGuiKey_GamepadDpadDown, true) - (int)hit(ImGuiKey_UpArrow, ImGuiKey_GamepadDpadUp, true);
    k.left_right = (int)hit(ImGuiKey_RightArrow, ImGuiKey_GamepadDpadRight, true) - (int)hit(ImGuiKey_LeftArrow, ImGuiKey_GamepadDpadLeft, true);
    k.held = fmaxf(held(ImGuiKey_RightArrow, ImGuiKey_GamepadDpadRight), held(ImGuiKey_LeftArrow, ImGuiKey_GamepadDpadLeft));
    k.tab = (int)hit(ImGuiKey_PageDown, ImGuiKey_GamepadR1) - (int)hit(ImGuiKey_PageUp, ImGuiKey_GamepadL1);
    if (ImGui::IsKeyPressed(ImGuiKey_Tab, false)) k.tab = ImGui::GetIO().KeyShift ? -1 : 1;
    k.group = pad.r2 ? 1 : pad.l2 ? -1 : 0;
    k.edge = (int)ImGui::IsKeyPressed(ImGuiKey_End, false) - (int)ImGui::IsKeyPressed(ImGuiKey_Home, false);
    k.enter = hit(ImGuiKey_Enter, ImGuiKey_GamepadFaceDown) || hit(ImGuiKey_KeypadEnter, ImGuiKey_Space);
    k.back = hit(ImGuiKey_Escape, ImGuiKey_GamepadFaceRight) || ImGui::IsKeyPressed(ImGuiKey_Backspace, false);
    k.add = pad.square || ImGui::IsKeyPressed(ImGuiKey_Insert, false);
    k.clear = pad.triangle || ImGui::IsKeyPressed(ImGuiKey_Delete, false);
    k.quit = pad.square || ImGui::IsKeyPressed(ImGuiKey_Q, false);
    return k;
}

// The row of keys at the bottom. A cap is what is printed on the key or button; a click on one does what it says.
enum Cap { CAP_NONE, CAP_TAB_L, CAP_TAB_R, CAP_GROUP_L, CAP_GROUP_R, CAP_ARROWS, CAP_OK, CAP_BACK, CAP_ADD, CAP_CLEAR, CAP_QUIT, CAP_STICK };
struct Hint { Cap a, b; const char* says; };
enum Hand { ON_KEYS, ON_XBOX, ON_PS };
Hand hand_now() { return !ui.pad_last ? ON_KEYS : cellPad_symbol_device() == 2 ? ON_XBOX : ON_PS; }
const char* cap_text(Cap c, Hand h)
{
    switch (c) {
    case CAP_TAB_L:   return h == ON_KEYS ? "PgUp" : h == ON_XBOX ? "LB" : "L1";
    case CAP_TAB_R:   return h == ON_KEYS ? "PgDn" : h == ON_XBOX ? "RB" : "R1";
    case CAP_GROUP_L: return h == ON_KEYS ? "" : h == ON_XBOX ? "LT" : "L2";
    case CAP_GROUP_R: return h == ON_KEYS ? "" : h == ON_XBOX ? "RT" : "R2";
    case CAP_STICK:   return h == ON_KEYS ? "" : h == ON_XBOX ? "RS" : "R";
    case CAP_OK:      return h == ON_KEYS ? "Enter" : h == ON_XBOX ? "A" : "x";
    case CAP_BACK:    return h == ON_KEYS ? "Esc" : h == ON_XBOX ? "B" : "o";
    case CAP_ADD:     return h == ON_KEYS ? "Ins" : h == ON_XBOX ? "X" : "#";
    case CAP_CLEAR:   return h == ON_KEYS ? "Del" : h == ON_XBOX ? "Y" : "^";
    case CAP_QUIT:    return h == ON_KEYS ? "Q" : h == ON_XBOX ? "X" : "#";
    default:          return "";
    }
}
const float kCapPx = 23.0f, kHintPx = 25.0f, kCapH = 36.0f;
float cap_width(Cap c, Hand h, float k)
{
    if (c == CAP_ARROWS) return M(64) * k;
    const float w = wide_of(strong(), M(kCapPx) * k, cap_text(c, h)) + M(18) * k;
    return fmaxf(w, M(kCapH) * k);
}
void cap_draw(ImDrawList* dl, Cap c, Hand h, float x, float y, float k, float alpha = 1.0f)
{
    const float w = cap_width(c, h, k), hh = M(kCapH) * k * 0.5f, cx = x + w * 0.5f, r = M(8.5f) * k, t = fmaxf(M(2.6f) * k, 1.3f);
    dl->AddRectFilled(ImVec2(x, y - hh), ImVec2(x + w, y + hh), IM_COL32(255, 255, 255, (int)(36 * alpha)), M(6) * k);
    const ImU32 col = c32(kText, alpha);
    const char* const s = cap_text(c, h);
    if (c == CAP_ARROWS) {
        for (const int d : { -1, 1 }) {
            const float ax = cx + (float)d * M(13) * k, len = M(8) * k, head = M(5.5f) * k;
            dl->AddLine(ImVec2(ax - len, y), ImVec2(ax + len, y), col, t);
            const ImVec2 p[3] = { ImVec2(ax + (float)d * (len - head), y - head), ImVec2(ax + (float)d * len, y), ImVec2(ax + (float)d * (len - head), y + head) };
            dl->AddPolyline(p, 3, col, t);
        }
    } else if (h == ON_PS && *s == 'x') {
        dl->AddLine(ImVec2(cx - r * 0.8f, y - r * 0.8f), ImVec2(cx + r * 0.8f, y + r * 0.8f), col, t);
        dl->AddLine(ImVec2(cx - r * 0.8f, y + r * 0.8f), ImVec2(cx + r * 0.8f, y - r * 0.8f), col, t);
    } else if (h == ON_PS && *s == 'o') dl->AddCircle(ImVec2(cx, y), r, col, 24, t);
    else if (h == ON_PS && *s == '#') dl->AddRect(ImVec2(cx - r * 0.85f, y - r * 0.85f), ImVec2(cx + r * 0.85f, y + r * 0.85f), col, 0.0f, t);
    else if (h == ON_PS && *s == '^') dl->AddTriangle(ImVec2(cx, y - r), ImVec2(cx + r, y + r * 0.75f), ImVec2(cx - r, y + r * 0.75f), col, t);
    else put(dl, strong(), M(kCapPx) * k, cx, y, col, s, 1);
}
// Drawn from x0 on, as small as it takes to end before x1. Returns the one the mouse clicked.
Cap hints_draw(ImDrawList* dl, const Hint* h, int n, float x0, float x1, float y)
{
    const Hand hand = hand_now();
    const auto there = [&](const Hint& i) { return i.a == CAP_ARROWS || *cap_text(i.a, hand); };
    const float gap = 7.0f, after = 11.0f, next = 26.0f;
    float w = 0.0f, w0 = 0.0f;
    for (int i = 0; i < n; i++)
        if (there(h[i])) {
            w += cap_width(h[i].a, hand, 1.0f) + (h[i].b ? M(gap) + cap_width(h[i].b, hand, 1.0f) : 0.0f) + M(after) + wide_of(plain(), M(kHintPx), h[i].says) + M(next);
            if (!i) w0 = w;
        }
    const float room = x1 - x0 + M(next);
    int first = 0;
    if (w > room && n > 3 && h[0].a == CAP_TAB_L) { first = 1; w -= w0; }       // the pages are in sight above
    const float k = w > room ? room / w : 1.0f;
    const ImGuiIO& io = ImGui::GetIO();
    Cap clicked = CAP_NONE;
    float x = x0;
    for (int i = first; i < n; i++) {
        if (!there(h[i])) continue;
        const float from = x;
        cap_draw(dl, h[i].a, hand, x, y, k);
        x += cap_width(h[i].a, hand, k);
        const float second = x + M(gap) * k * 0.5f;
        if (h[i].b) { x += M(gap) * k; cap_draw(dl, h[i].b, hand, x, y, k); x += cap_width(h[i].b, hand, k); }
        x += M(after) * k;
        x += put(dl, plain(), M(kHintPx) * k, x, y, c32(kDim), h[i].says);
        const ImRect r(ImVec2(from, y - M(26)), ImVec2(x, y + M(26)));
        if (r.Contains(io.MousePos) && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) clicked = h[i].b && io.MousePos.x > second ? h[i].b : h[i].a;
        x += M(next) * k;
    }
    return clicked;
}

// A window of Dear ImGui's that only draws: where, how big, how far seen through.
ImDrawList* sheet(const char* name, const ImRect& r)
{
    ImGui::SetNextWindowPos(r.Min);
    ImGui::SetNextWindowSize(r.GetSize());
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowMinSize, ImVec2(1, 1));
    ImGui::Begin(name, nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoNav |
                                ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoFocusOnAppearing);
    ImGui::PopStyleVar(2);
    return ImGui::GetWindowDrawList();
}

// ---- the list ----------------------------------------------------------------------------------------------------------------

struct Line {
    std::string name, sub, value;
    int  id = 0;
    bool head = false;          // a word above the lines of a group
    bool arrows = false;        // the value goes left and right
    bool opens = false;         // Enter opens or does something
    bool changed = false;       // by the player: it can be taken back
    bool later = false;         // from the next start on
    bool ours = true;           // the value is our word; else a device's or a file's name
    bool waiting = false;       // for a key, a button, a pedal
    bool dim = false;           // as it comes (the maps)
};
struct ListView { int sel = 0; float at = -1.0f; bool still = false; float row = 0.0f; };   // at: scrolled by so much; still: a click must not scroll it; row: how high a line is, 0 = by their number
struct Press { int line = -1, dir = 0; bool enter = false, add = false, clear = false, moved = false; };

float line_height(const std::vector<Line>& l) { return M(l.size() > 9 ? 68.0f : 86.0f); }

// The lines in `box`; what was pressed on which. The mouse takes a line by passing over it, the keys from where that left it.
Press lead(ImDrawList* dl, const ImRect& box, const std::vector<Line>& lines, ListView* v, const Keys& k, bool idle)
{
    Press p;
    const int n = (int)lines.size();
    if (!n) return p;
    const ImGuiIO& io = ImGui::GetIO();
    const float rh = v->row > 0.0f ? v->row : line_height(lines), hh = M(62), w = box.GetWidth();
    std::vector<float> top((size_t)n + 1, 0.0f);
    for (int i = 0; i < n; i++) top[(size_t)i + 1] = top[(size_t)i] + (lines[(size_t)i].head ? hh : rh);
    const float over = fmaxf(0.0f, top[(size_t)n] - box.GetHeight());
    const auto walk = [&](int from, int dir) { for (int i = 0; i < n; i++) { from = (from + dir + n) % n; if (!lines[(size_t)from].head) break; } return from; };
    if (v->sel < 0 || v->sel >= n) v->sel = 0;
    if (lines[(size_t)v->sel].head) v->sel = walk(v->sel, 1);
    const int was = v->sel;
    const float x_l = box.Min.x + w * 0.575f, x_v = box.Min.x + w * 0.745f, x_r = box.Min.x + w * 0.915f;
    bool click = false;
    if (!idle) {
        if (k.up_down) { v->sel = walk(v->sel, k.up_down); v->still = false; }
        if (k.edge) { v->sel = k.edge < 0 ? walk(n - 1, 1) : walk(0, -1); v->still = false; }
        if (k.group) {                                                 // to the group's first line, the one before it, the next one
            int h = v->sel;
            for (int turn = 0; turn < (k.group < 0 ? 2 : 1); turn++) {
                do h += k.group; while (h > 0 && h < n && !lines[(size_t)h].head);
                if (k.group < 0 && turn == 0 && h + 1 < v->sel) break;
            }
            v->sel = walk(h < 0 ? n - 1 : h >= n ? n - 1 : h, 1);
            v->still = false;
        }
        if (box.Contains(io.MousePos) && !ui.keyboard_last) {
            if (io.MouseWheel != 0.0f && over > 0.0f) { v->at = clampf(v->at - io.MouseWheel * rh, 0.0f, over); v->still = true; }
            for (int i = 0; i < n; i++) {
                const float y = box.Min.y + top[(size_t)i] - fmaxf(v->at, 0.0f);
                if (!lines[(size_t)i].head && io.MousePos.y >= y && io.MousePos.y < y + rh) { if (v->sel != i) { v->sel = i; v->still = true; } click = true; }
            }
            click = click && ImGui::IsMouseClicked(ImGuiMouseButton_Left);
        }
    }
    const Line& s = lines[(size_t)v->sel];
    p.moved = v->sel != was;
    if (!idle) {
        const float x = io.MousePos.x;
        p.line = v->sel;
        p.clear = k.clear;
        if (click && s.changed && x > x_r + M(18)) { p.clear = true; click = false; }
        if (s.arrows) p.dir = k.left_right ? k.left_right : click ? (x < (x_l + x_v) * 0.5f ? (x > x_l - M(40) ? -1 : 0) : 1) : k.enter ? 1 : 0;
        p.enter = s.opens && (k.enter || click || (!s.arrows && k.left_right > 0));
        p.add = k.add;
        if (!p.dir && !p.enter && !p.add && !p.clear) p.line = -1;
    }
    // the picked line stays in sight, with one more beyond it
    if (!v->still) {
        const float a = top[(size_t)v->sel] - (v->sel && lines[(size_t)v->sel - 1].head ? hh : 0.0f) - rh * 0.5f, b = top[(size_t)v->sel + 1] + rh * 0.5f - box.GetHeight();
        const float to = clampf(v->at < 0.0f ? 0.0f : v->at, fminf(b, a), fmaxf(a, b));
        const float goal = clampf(v->at > a ? a : v->at < b ? b : to, 0.0f, over);
        v->at = v->at < 0.0f ? goal : fabsf(goal - v->at) < 1.0f ? goal : v->at + (goal - v->at) * fminf(1.0f, io.DeltaTime * 18.0f);
    }
    v->at = clampf(v->at, 0.0f, over);

    dl->PushClipRect(box.Min, box.Max, true);
    const float px = M(27), left = box.Min.x + M(kLeft);
    for (int i = 0; i < n; i++) {
        const Line& l = lines[(size_t)i];
        const float y0 = floorf(box.Min.y + top[(size_t)i] - v->at), y1 = floorf(box.Min.y + top[(size_t)i + 1] - v->at), y = (y0 + y1) * 0.5f;
        const float seen = (fminf(y1, box.Max.y) - fmaxf(y0, box.Min.y)) / (y1 - y0), alpha = clampf((seen - 0.7f) / 0.3f, 0.0f, 1.0f);
        if (alpha <= 0.0f && !g_unseen) continue;                                   // no halves of words at the list's ends: a line fades there
        const int first = dl->VtxBuffer.Size;
        struct Fade { ImDrawList* dl; int first; float by; ~Fade() { for (int v = first; by < 1.0f && v < dl->VtxBuffer.Size; v++) { ImU32& c = dl->VtxBuffer[v].col; c = (c & 0x00FFFFFFu) | (ImU32)((float)(c >> 24) * by) << 24; } } } fade{ dl, first, alpha };
        if (l.head) { put(dl, plain(), M(24), left, y + M(10), c32(kDim), l.name.c_str(), 0, w * 0.8f); continue; }
        const bool sel = i == v->sel;
        if (sel) { dl->AddRectFilled(ImVec2(box.Min.x, y0), ImVec2(box.Max.x, y1), l.waiting ? c32(kAccent, 0.85f) : kRowHot); rect_out(ui.tv.focus, ImVec2(box.Min.x, y0), ImVec2(box.Max.x, y1)); }
        const bool has_value = l.arrows || !l.value.empty();
        const float room = (has_value ? x_l - M(24) : x_r - M(24)) - left - (l.later ? M(34) : 0.0f);
        const float used = put(dl, plain(), px, left, y, c32(kText), l.name.c_str(), 0, room);
        if (!l.sub.empty() && used + M(20) + wide_of(plain(), M(24), l.sub.c_str()) < room) put(dl, plain(), M(24), left + used + M(20), y, c32(kDim), l.sub.c_str());
        if (l.later) small_clock(dl, left + used + M(24), y, M(9), c32(kDim));
        const ImU32 arrow = c32(sel ? kText : kDim);
        if (l.arrows) { chevron(dl, x_l, y, M(8), -1, arrow); chevron(dl, x_r, y, M(8), 1, arrow); }
        else if (l.opens && !l.waiting) chevron(dl, x_r, y, M(8), 1, arrow);
        if (!l.value.empty()) put(dl, strong(), px, x_v, y, c32(l.dim ? kDim : kText), l.value.c_str(), 1, x_r - x_l - M(44), l.ours);
        if (l.changed) round_arrow(dl, x_r + M(35), y, M(8), arrow);
    }
    dl->PopClipRect();
    if (over > 0.0f) {                                                 // how far down it is
        const float len = box.GetHeight() * box.GetHeight() / top[(size_t)n], y = box.Min.y + (box.GetHeight() - len) * v->at / over, x = box.Max.x - M(6);
        dl->AddRectFilled(ImVec2(x, y), ImVec2(x + M(4), y + len), IM_COL32(255, 255, 255, 50), M(2));
    }
    return p;
}

// ---- the page of a tab ----------------------------------------------------------------------------------------------------------

struct {
    std::vector<RowView> rows;          // as they were at the last look
    unsigned gen = ~0u;
    double at = -1.0;
    int lang = -1;
    RowFacts facts;
    ListView view[PLACES];
    std::string sel[PLACES];            // the picked row's id: rows come and go
    // A row whose change takes the picture a moment: written when the presses have come to an end.
    const ListRow* wait = nullptr;
    RowView wait_view;
    int wait_pick = -1;
    double wait_at = 0.0;
    bool changed = false;               // the picked row is one the player changed
} g_page;

bool settles(const ListRow& r)
{
    static const char* const ids[] = { "quality", "resolution", "upscaling", "rate", "framegen", "window", "monitor", "language", "antialiasing", "renderer", "ld_shadows", "ld_tex_detail", "ld_aniso" };
    for (const char* id : ids) if (!strcmp(id, r.id)) return true;
    return false;
}
void settle(bool now)
{
    if (!g_page.wait || (!now && now_s() - g_page.wait_at < 0.35)) return;
    if (g_page.wait_pick != g_page.wait_view.at) row_pick(g_page.wait_view, g_page.wait_pick);
    g_page.wait = nullptr;
}
void rows_look()
{
    const double t = now_s();
    if (g_page.gen == g_gt5_settings_gen && g_page.lang == lang_column() && t - g_page.at < 0.25) return;
    g_page.gen = g_gt5_settings_gen;
    g_page.lang = lang_column();
    g_page.at = t;
    row_facts(&g_page.facts);
    g_page.facts.lang = g_page.lang;
    g_page.rows = rows_now(g_page.facts);
}

void open_sub(int sub)
{
    settle(true);
    ui.sub = sub;
    ui.bind = BIND_NONE;
    ui.sub_view_new = true;
    if (sub == SUB_KEYS) {
        char b[1200];
        gt5_setting_stored("PS3_KEYS", b, sizeof b);
        gt5_kb_parse(b, &ui.keys);
    } else if (sub == SUB_WHEEL) {
        char b[600], p[200];
        gt5_setting_stored("PS3_WHEEL_BUTTONS", b, sizeof b);
        gt5_setting_stored("PS3_WHEEL_PEDALS", p, sizeof p);
        gt5_wheel_parse(b, p, &ui.wheel);
    }
}
// What a row without a value does, and the word in its value's place: the key that does the same.
void act(const char* id)
{
    if (!strcmp(id, "keys")) open_sub(SUB_KEYS);
    else if (!strcmp(id, "wheel")) open_sub(SUB_WHEEL);
    else if (!strcmp(id, "hudedit")) open_sub(SUB_HUD);
    else if (!strcmp(id, "shot")) { ui.shot_after = true; request_close(); }
    else if (!strcmp(id, "record")) { rec_switch(!rec_is_on()); request_close(); }
}
std::string key_of(const char* id)
{
    char b[64] = "";
    if (!strcmp(id, "record") && rec_is_on()) return T("On", "开");
    if (!strcmp(id, "shot")) { gt5_setting_str("GT5_SHOT_KEY", b, sizeof b); if (!b[0]) return "F8"; }
    else if (!strcmp(id, "record")) gt5_setting_str("GT5_REC_KEY", b, sizeof b);
    return !_stricmp(b, "none") ? "" : gt5_kb_pretty(b) ? gt5_kb_pretty(b) : b;
}

Press tab_page(ImDrawList* dl, const ImRect& box, const Keys& k)
{
    settle(false);
    rows_look();
    const int page = ui.page;
    std::vector<Line> lines;
    std::vector<const RowView*> of;
    ListView& view = g_page.view[page];
    int group = -1;
    if (ui.focus_key[0]) { g_page.sel[page] = ui.focus_key; ui.focus_key[0] = 0; view.at = -1.0f; view.still = false; }
    gt5_menu_stats now;
    const int room_hz = stats_get(&now) && now.fg_full == 1 ? now.display_hz : 0;
    for (const RowView& v : g_page.rows) {
        const ListRow& r = *v.row;
        if (r.place != page) continue;
        if (page == P_ALL && r.group != group) {
            group = r.group;
            Line h;
            h.head = true;
            h.name = group_name(group, g_page.lang);
            lines.push_back(h);
            of.push_back(nullptr);
        }
        Line l;
        l.name = v.name;
        l.value = r.kind == K_ACTION ? key_of(r.id) : v.value;
        if (g_page.wait == &r) l.value = v.picks.size() > (size_t)g_page.wait_pick ? v.picks[(size_t)g_page.wait_pick].name : l.value;
        else if (room_hz > 0 && !strcmp(r.id, "framegen")) {                // on, and the screen shows no more than the game draws already
            char no[96];
            snprintf(no, sizeof no, T("no room at %d Hz", "%d Hz 下无空间"), room_hz);
            l.value += std::string(" (") + no + ")";
        }
        l.arrows = r.kind == K_NUMBER || r.kind == K_TOGGLE || (r.kind == K_CHOICE && v.picks.size() > 1);
        l.opens = r.kind == K_ACTION;
        l.changed = v.changed;
        l.later = v.restart;
        l.ours = r.source != S_CONTROLLERS && r.source != S_LOOKS && r.source != S_HUD;
        if (g_page.sel[page] == r.id) view.sel = (int)lines.size();
        lines.push_back(l);
        of.push_back(&v);
    }
    const Press p = lead(dl, box, lines, &view, k, false);
    if (view.sel >= 0 && view.sel < (int)of.size() && of[(size_t)view.sel]) {
        const RowView& v = *of[(size_t)view.sel];
        g_page.sel[page] = v.row->id;
        snprintf(ui.tv.focus_key, sizeof ui.tv.focus_key, "%s", v.row->id);
        if (g_page.wait && g_page.wait != v.row) settle(true);
        g_page.changed = v.changed || g_page.wait == v.row;
        if (p.line >= 0 && p.clear) { if (g_page.wait == v.row) g_page.wait = nullptr; if (v.changed) row_reset(v); }
        else if (p.line >= 0 && p.enter) act(v.row->id);
        else if (p.line >= 0 && p.dir && v.row->kind == K_NUMBER) row_step_number(v, p.dir, k.held > 1.6f ? 5 : 1);
        else if (p.line >= 0 && p.dir && settles(*v.row)) {
            if (g_page.wait != v.row) { g_page.wait = v.row; g_page.wait_view = v; g_page.wait_pick = v.at; }
            RowView now = g_page.wait_view;
            now.at = g_page.wait_pick;
            const int to = row_next(now, p.dir);
            if (to >= 0) g_page.wait_pick = to;
            g_page.wait_at = now_s();
        } else if (p.line >= 0 && p.dir) row_pick(v, row_next(v, p.dir));
    }
    return p;
}

// ---- the key map and the wheel map -------------------------------------------------------------------------------------------------

void save_keys()
{
    char b[1200];
    gt5_kb_format(&ui.keys, b, sizeof b);
    gt5_setting_set("PS3_KEYS", b);
}
void save_wheel()
{
    char b[600], p[200];
    gt5_wheel_format_buttons(&ui.wheel, b, sizeof b);
    gt5_wheel_format_pedals(&ui.wheel, p, sizeof p);
    gt5_setting_set("PS3_WHEEL_BUTTONS", b);
    gt5_setting_set("PS3_WHEEL_PEDALS", p);
}

ListView g_map;
enum { ID_RESET = 9000, ID_DEVICE = 2000, ID_PEDAL = 1000 };
Line head_line(const char* name) { Line l; l.head = true; l.name = name; return l; }

int keys_page(ImDrawList* dl, const ImRect& box, const Keys& k)
{
    std::vector<Line> lines;
    Line reset;
    reset.name = T("Reset", "重置");
    reset.opens = true;
    reset.id = ID_RESET;
    lines.push_back(reset);
    for (int b = 0; b < GT5_KB_BUTTONS; b++) {
        if (b == GT5_KB_FIRST_WHEEL && !gt5_setting_is("PS3_WHEEL_MODEL", "dfgt")) break;   // [rtakeys] they reach the game only as that wheel's
        Line l;
        l.id = b;
        const char* const does = gt5_kb_action_label(b, ui.zh);
        const char* const button = TR(gt5_kb_button_label(b, ui.zh));
        const bool nothing = does[0] == '(' || !strncmp(does, "（", 3);
        l.name = nothing ? button : TR(does);
        if (!nothing) l.sub = button;
        for (int i = 0; i < gt5_kb_count(&ui.keys, b); i++) l.value += std::string(i ? " / " : "") + gt5_kb_pretty(ui.keys.key[b][i]);
        l.opens = true;
        if (ui.bind == BIND_KEY_ROW && ui.bind_row == b) { l.waiting = true; l.value = T("Press a key...", "请按一个键..."); }
        lines.push_back(l);
    }
    const Press p = lead(dl, box, lines, &g_map, k, ui.bind != BIND_NONE);
    if (p.line >= 0) {
        const int id = lines[(size_t)p.line].id;
        if (id == ID_RESET) { if (p.enter) { gt5_kb_defaults(&ui.keys); save_keys(); } }
        else if (p.enter || p.add) bind_begin(BIND_KEY_ROW, id, p.add);
        else if (p.clear) { gt5_kb_clear(&ui.keys, id); save_keys(); }
    }
    return lines[(size_t)g_map.sel].id;
}

// text contains part (both as typed), ignoring case
bool contains_nocase(const char* text, const char* part)
{
    const size_t n = strlen(part);
    if (!n) return false;
    for (const char* t = text; *t; t++)
        if (!_strnicmp(t, part, n)) return true;
    return false;
}

const char* const k_pedal_device[3] = { "PS3_WHEEL_THROTTLE_DEVICE", "PS3_WHEEL_BRAKE_DEVICE", "PS3_WHEEL_CLUTCH_DEVICE" };
const char* const k_part_device[3] = { "PS3_WHEEL_PEDAL_DEVICE", "PS3_WHEEL_BUTTON_DEVICE", "PS3_WHEEL_SHIFTER_DEVICE" };

// The button or pedal the menu waits for: what went down since the wait began.
void wheel_wait(const gt5_menu_wheel& w, bool have)
{
    if (ui.bind != BIND_WHEEL_BUTTON && ui.bind != BIND_WHEEL_PEDAL) return;
    if (now_s() - ui.bind_t0 > 10.0) { bind_cancel(); return; }        // a wait ends by itself
    if (!have) return;
    bool got = false;
    if (ui.bind == BIND_WHEEL_BUTTON) {
        // [wheelbind] a button that was down when the wait began (the Cross that chose the row) counts once it is let go
        for (int i = 0; i < (int)sizeof w.button; i++)
            if (!w.button[i]) ui.bind_wheel0.button[i] = 0;
        for (int d = 0; d < w.devices && d < GT5_MENU_WHEEL_DEVICES; d++)
            if (w.device_read[d] && ui.bind_wheel0.device_read[d] && !strcmp(w.device[d], ui.bind_wheel0.device[d]))
                ui.bind_wheel0.device_buttons[d] &= w.device_buttons[d];
        // [shifter] the gears (gear1..gear6, gearr) are all read from one device: the one the gear was put in on.
        // [paddles] R1 / L1 (shift up / down) can be on that device too: paddles on a USB cable of their own (#120).
        const bool gear = !strncmp(gt5_wheel_button(ui.bind_row), "gear", 4);
        const bool paddle = !strcmp(gt5_wheel_button(ui.bind_row), "r1") || !strcmp(gt5_wheel_button(ui.bind_row), "l1");
        for (int i = 0; i < (int)sizeof w.button && !got; i++)
            if (w.button[i] && !ui.bind_wheel0.button[i]) {
                ui.wheel.btn[ui.bind_row] = i + 1;
                ui.wheel.sh[ui.bind_row] = 0;
                if (gear && !w.shifter_paddles) gt5_setting_set("PS3_WHEEL_SHIFTER_DEVICE", "");
                got = true;
            }
        if (!got && (gear || paddle)) {
            // a button that went down on another game controller: a shifter on its own USB, or one plugged into the
            // wheel while the buttons come from a box of their own (Buttons from); [paddles] or paddles of their own
            char bdev[128];
            gt5_setting_stored("PS3_WHEEL_BUTTON_DEVICE", bdev, sizeof bdev);
            for (int d = 0; d < w.devices && d < GT5_MENU_WHEEL_DEVICES && !got; d++) {
                if (!w.device_read[d] || !ui.bind_wheel0.device_read[d] || strcmp(w.device[d], ui.bind_wheel0.device[d])) continue;
                const bool is_wheel = !_stricmp(w.device[d], w.name);
                if (bdev[0] ? contains_nocase(w.device[d], bdev) : is_wheel) continue;   // the buttons' own: read above
                const unsigned long long down = w.device_buttons[d] & ~ui.bind_wheel0.device_buttons[d];
                for (int b = 0; b < 64 && !got; b++)
                    if (down & (1ull << b)) {
                        ui.wheel.btn[ui.bind_row] = b + 1;
                        ui.wheel.sh[ui.bind_row] = (unsigned char)paddle;
                        gt5_setting_set("PS3_WHEEL_SHIFTER_DEVICE", is_wheel ? "wheel" : w.device[d]);
                        got = true;
                    }
            }
        }
    } else {
        // A pedal is taken from whichever game controller moved, and that device is kept for it (a player's brake is one
        // USB device, the throttle and clutch another): every controller's axes come with the wheel (wheel_host_win.c).
        for (int i = 0; i < w.devices && i < GT5_MENU_WHEEL_DEVICES && !got; i++) {
            if (!w.device_read[i] || !ui.bind_wheel0.device_read[i] || strcmp(w.device[i], ui.bind_wheel0.device[i])) continue;
            for (int a = 0; a < GT5_WHEEL_AXES; a++) {
                if (fabsf(w.device_axis[i][a] - ui.bind_wheel0.device_axis[i][a]) <= 0.5f) continue;
                ui.wheel.pedal_axis[ui.bind_row] = a;
                // the wheel itself: "wheel"; the pedals' device (Pedals from): nothing of its own; else that device
                char all[128];
                gt5_setting_stored("PS3_WHEEL_PEDAL_DEVICE", all, sizeof all);
                gt5_setting_set(k_pedal_device[ui.bind_row], !_stricmp(w.device[i], w.name) ? "wheel" : (all[0] && contains_nocase(w.device[i], all)) ? "" : w.device[i]);
                got = true;
                break;
            }
        }
        if (!got)   // no list of controllers: the pedals' device's axes, as before
            for (int a = 0; a < GT5_WHEEL_AXES; a++)
                if (fabsf(w.axis[a] - ui.bind_wheel0.axis[a]) > 0.5f) { ui.wheel.pedal_axis[ui.bind_row] = a; got = true; break; }
    }
    if (got) { bind_cancel(); save_wheel(); }
}

int wheel_page(ImDrawList* dl, const ImRect& box, const Keys& k)
{
    gt5_menu_wheel w;
    const bool have = wheel_get(&w);
    wheel_wait(w, have);
    std::vector<Line> lines;
    Line l;
    l.name = T("Reset", "重置");
    l.opens = true;
    l.id = ID_RESET;
    lines.push_back(l);
    // Pedals, buttons or a shifter that are a USB device of their own: which device they are read from. The lines below then map
    // that device's axes and buttons (wheel_host_win.c reads them from it).
    const char* other[GT5_MENU_WHEEL_DEVICES];
    int others = 0;
    for (int i = 0; i < w.devices && i < GT5_MENU_WHEEL_DEVICES; i++)
        if (w.device[i][0] && _stricmp(w.device[i], w.name)) other[others++] = w.device[i];
    const char* const part[3] = { T("Pedals from", "踏板来自"), T("Buttons from", "按钮来自"), T("Shifter from", "排挡杆来自") };
    int from[3] = { -1, -1, -1 };
    char dev[3][128];
    for (int x = 0; x < 3; x++) {
        gt5_setting_stored(k_part_device[x], dev[x], sizeof dev[x]);
        const bool own = !dev[x][0] || !_stricmp(dev[x], "wheel");
        for (int i = 0; i < others && !own; i++) if (!_strnicmp(other[i], dev[x], 63) || contains_nocase(other[i], dev[x])) from[x] = i;
        if (own && !others) continue;                                  // nothing else is plugged in
        l = Line();
        l.id = ID_DEVICE + x;
        l.name = part[x];
        l.value = own ? T("Wheel", "方向盘") : dev[x];
        l.arrows = others > 0;
        lines.push_back(l);
    }
    lines.push_back(head_line(T("Pedals", "踏板")));
    for (int p = 0; p < 3; p++) {
        const int a = ui.wheel.pedal_axis[p];
        l = Line();
        l.id = ID_PEDAL + p;
        l.name = TR(gt5_wheel_pedal_label(p, ui.zh));
        l.value = a == -2 ? T("Default", "默认") : a == -1 ? T("None", "无") : std::string(T("Axis", "轴")) + " " + gt5_wheel_axis(a) + (ui.wheel.pedal_inv[p] ? T(", reversed", "，反向") : "");
        l.dim = a == -2;
        l.opens = true;
        if (ui.bind == BIND_WHEEL_PEDAL && ui.bind_row == p) { l.waiting = true; l.value = T("Press the pedal...", "请踩下踏板..."); l.dim = false; }
        lines.push_back(l);
    }
    lines.push_back(head_line(T("Buttons", "按钮")));
    const bool shifter_own = dev[2][0] && _stricmp(dev[2], "wheel");
    const bool sh_paddles = have && w.shifter_paddles;                 // [paddles] that device gives R1 / L1, not the gears
    for (int i = 0; i < GT5_WHEEL_BUTTONS; i++) {
        const int n = ui.wheel.btn[i];
        const char* const bn = gt5_wheel_button(i);
        const bool gear = !strncmp(bn, "gear", 4), paddle = !strcmp(bn, "r1") || !strcmp(bn, "l1");
        const bool on_shifter = shifter_own && (gear ? !sh_paddles : n > 0 ? ui.wheel.sh[i] != 0 : paddle && sh_paddles);
        char v[64];
        snprintf(v, sizeof v, on_shifter ? T("Shifter button %d", "排挡杆按钮 %d") : T("Button %d", "按钮 %d"), n);
        l = Line();
        l.id = i;
        l.name = TR(gt5_wheel_button_label(i, ui.zh));
        l.value = n < 0 ? T("Default", "默认") : n == 0 ? T("None", "无") : v;
        l.dim = n < 0;
        l.opens = true;
        if (ui.bind == BIND_WHEEL_BUTTON && ui.bind_row == i) {
            l.waiting = true;
            l.dim = false;
            l.value = gear ? T("Shift into the gear...", "请挂入该挡位...") : T("Press a button...", "请按下按钮...");
        }
        lines.push_back(l);
    }
    const Press p = lead(dl, box, lines, &g_map, k, ui.bind != BIND_NONE);
    if (p.line >= 0) {
        const int id = lines[(size_t)p.line].id;
        if (id == ID_RESET) {
            if (p.enter) {
                gt5_wheel_parse("", "", &ui.wheel);
                for (const char* key : k_part_device) gt5_setting_set(key, "");
                for (const char* key : k_pedal_device) gt5_setting_set(key, "");
                save_wheel();
            }
        } else if (id >= ID_DEVICE) {
            const int x = id - ID_DEVICE;
            if (p.clear) gt5_setting_set(k_part_device[x], "");
            else if (p.dir && others) {
                const int to = (from[x] + 1 + (p.dir > 0 ? 1 : others)) % (others + 1);     // the wheel's own first
                gt5_setting_set(k_part_device[x], to ? other[to - 1] : "");
            }
        } else if (id >= ID_PEDAL) {
            const int x = id - ID_PEDAL;
            if (p.enter && have) bind_begin(BIND_WHEEL_PEDAL, x, false);
            else if (p.add && ui.wheel.pedal_axis[x] >= 0) { ui.wheel.pedal_inv[x] = !ui.wheel.pedal_inv[x]; save_wheel(); }
            else if (p.clear) { ui.wheel.pedal_axis[x] = -2; ui.wheel.pedal_inv[x] = 0; gt5_setting_set(k_pedal_device[x], ""); save_wheel(); }
        } else if (p.enter && have) bind_begin(BIND_WHEEL_BUTTON, id, false);
        else if (p.add || p.clear) { ui.wheel.btn[id] = p.add ? 0 : -1; ui.wheel.sh[id] = 0; save_wheel(); }
    }
    return lines[(size_t)g_map.sel].id;
}

// ---- the radar's place -----------------------------------------------------------------------------------------------------------

float radar_radius(float size)
{
    const ImGuiIO& io = ImGui::GetIO();
    return floorf(fminf(S(84) * size, fminf(io.DisplaySize.x, io.DisplaySize.y) * 0.3f));
}
ImVec2 radar_centre(float W, float H, float R, int pos, float x, float y)
{
    const float m = S(24);
    if (pos == 4) return ImVec2(clampf(floorf(W * x / 100.0f), R, fmaxf(R, W - R)), clampf(floorf(H * y / 100.0f), R, fmaxf(R, H - R)));
    return pos == 1 ? ImVec2(floorf(W - m - R), floorf(H * 0.56f))
         : pos == 2 ? ImVec2(floorf(W * 0.5f), floorf(H - m - R))
         : pos == 3 ? ImVec2(floorf(W * 0.5f), floorf(H * 0.25f + R))
                    : ImVec2(floorf(m + R), floorf(H * 0.56f));
}
}  // namespace

// [photo] [campath] Photo Mode's and the camera path's own words in the menu's language (gt5_photo.h).
const char* menu_text(const char* en, const char* zh) { return T(en, zh); }

// The menu's language as a column of the list's names (gt5_menu_rows.h).
int lang_column()
{
    if (ui.zh) return 1;
    static const char* const codes[LANGS] = { "en", "zh", "es", "pt-br", "fr", "it", "de", "ru" };
    for (int i = 2; ui.lang && i < LANGS; i++) if (!_stricmp(ui.lang->code, codes[i])) return i;
    return 0;
}

#include "gt5_hud_edit_ui.h"   // [hudlay] the race display as placed: the port's pieces, sector times, fuel, the screen that moves them

// ---- language and style --------------------------------------------------------------------------------------------------------

// A language of the game's (PS3_LANG), or "" for the system's. English where the menu hasn't it.
void ui_set_lang(const char* code)
{
    char b[16];
    snprintf(b, sizeof b, "%s", code && *code ? code : system_language());
    if (!_strnicmp(b, "zh", 2)) b[2] = 0;
    if (!_strnicmp(b, "pt", 2)) snprintf(b, sizeof b, "pt-br");
    ui.zh = !_stricmp(b, "zh");
    ui.lang = nullptr;
    for (const gt5_lang_table& t : k_lang_tables)
        if (t.count > 0 && !_stricmp(b, t.code)) ui.lang = &t;
    static char logged[16] = "?";
    if (strcmp(logged, b)) {
        snprintf(logged, sizeof logged, "%s", b);
        fprintf(stderr, "[menu] language %s\n", ui.lang ? ui.lang->code : ui.zh ? "zh" : "en");
    }
}

// Photo Mode's panel and the camera path are the only ones left with Dear ImGui's own windows.
void ui_apply_style(float scale)
{
    ImGuiStyle st;
    ImGui::StyleColorsDark(&st);
    st.WindowRounding = 8; st.FrameRounding = 6;
    st.WindowPadding = ImVec2(24, 20); st.FramePadding = ImVec2(12, 7); st.ItemSpacing = ImVec2(12, 8); st.ItemInnerSpacing = ImVec2(8, 6);
    st.WindowBorderSize = 0;
    st.Colors[ImGuiCol_Text] = kText;
    st.Colors[ImGuiCol_TextDisabled] = kDim;
    st.Colors[ImGuiCol_WindowBg] = ImVec4(10 / 255.f, 11 / 255.f, 15 / 255.f, 0.99f);
    st.ScaleAllSizes(scale);
    st.FontSizeBase = 22.0f * scale;
    ImGui::GetStyle() = st;
}

void ui_opened()
{
    ui.sub = SUB_NONE;
    ui.bind = BIND_NONE;
    ui.shot_after = false;
    g_page.gen = ~0u;
    g_page.wait = nullptr;
    row_facts_files();
#ifndef GT5_MENU_IS_SDL
    // Vulkan can only be picked once the launcher has built it into gt5.exe (then SDL2.dll sits next to it).
    wchar_t exe[MAX_PATH];
    const DWORD n = GetModuleFileNameW(nullptr, exe, MAX_PATH);
    if (n && n < MAX_PATH - 12) {
        wchar_t* cut = wcsrchr(exe, L'\\');
        if (cut) { wcscpy_s(cut + 1, (size_t)(MAX_PATH - (cut + 1 - exe)), L"SDL2.dll");
                   gt5_setting_choice_enable("GT5_RENDERER", "vulkan", GetFileAttributesW(exe) != INVALID_FILE_ATTRIBUTES); }
    }
#endif
}
void ui_closing() { settle(true); }
void ui_goto(int page, int sub)
{
    settle(true);
    ui.page = page;
    ui.sub = SUB_NONE;
    ui.bind = BIND_NONE;
    g_page.view[page] = ListView();
    g_page.sel[page].clear();
    if (sub != SUB_NONE) open_sub(sub);
}

void ui_key_taken(const char* name)
{
    if (ui.bind == BIND_KEY_ROW && name) { gt5_kb_bind(&ui.keys, ui.bind_row, name, ui.bind_add); save_keys(); }
    ui.bind = BIND_NONE;
}

// ---- the menu ----------------------------------------------------------------------------------------------------------------------

void ui_build(const PadEdges& pad)
{
    ui.tv.cuts = 0;
    ui.tv.focus_key[0] = 0;
    memset(ui.tv.focus, 0, sizeof ui.tv.focus);
    const Keys k = keys_now(pad);
    if (ui.sub_view_new) { g_map = ListView(); ui.sub_view_new = false; }
    if (ui.sub == SUB_HUD) { hud_edit_screen(pad, k); return; }

    const ImVec2 d = ImGui::GetIO().DisplaySize;
    const float w = floorf(fminf(M(760), d.x * 0.8f));       // the rest of the picture stays in sight: what is changed shows there
    const ImRect all(ImVec2(0, 0), ImVec2(w, d.y));
    ImDrawList* const dl = sheet("##menu", all);
    dl->AddRectFilled(all.Min, all.Max, kPanel);
    rect_out(ui.tv.panel, all.Min, all.Max);

    // the tabs, or the name of the map
    const float left = M(kLeft), y = M(74), px = M(27);
    int to = ui.page;
    if (ui.sub == SUB_NONE) {
        float x[PLACES], wide = 0.0f;
        for (int i = 0; i < PLACES; i++) wide += (x[i] = wide_of(strong(), px, place_name(i, lang_column())));
        const float gap = fminf(M(54), (w - left * 2.0f - wide) / (float)(PLACES - 1));
        float at = left;
        for (int i = 0; i < PLACES; i++) {
            const bool on = i == ui.page;
            const ImRect r(ImVec2(at - gap * 0.4f, y - M(38)), ImVec2(at + x[i] + gap * 0.4f, y + M(38)));
            const bool over = r.Contains(ImGui::GetIO().MousePos) && !ui.keyboard_last;
            put(dl, on ? strong() : plain(), px, on ? at : at + x[i] * 0.5f, y, c32(on ? kText : over ? kSoft : kDim), place_name(i, lang_column()), on ? 0 : 1);
            if (on) dl->AddRectFilled(ImVec2(at, y + M(26)), ImVec2(at + x[i], y + M(31)), c32(kAccent), M(2));
            if (over && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) to = i;
            rect_out(ui.tv.nav[i], r.Min, r.Max);
            at += x[i] + gap;
        }
        if (k.tab) to = (ui.page + k.tab + PLACES) % PLACES;
    } else {
        const float at = ui.sub == SUB_KEYS ? 0.0f : 1.0f;
        put(dl, strong(), px, left, y, c32(kText), at == 0.0f ? T("Keyboard keys", "键盘按键") : T("Wheel", "方向盘"), 0, w - left * 2.0f);
    }

    const float bottom = d.y - M(50);
    const ImRect box(ImVec2(0, M(129)), ImVec2(w, bottom - M(46)));
    rect_out(ui.tv.page, box.Min, box.Max);
    Cap clicked;
    if (ui.sub == SUB_NONE) {
        tab_page(dl, box, k);
        Hint h[5] = { { CAP_TAB_L, CAP_TAB_R, T("Tab", "页面") }, { CAP_ARROWS, CAP_NONE, T("Change", "更改") } };
        int n = 2;
        if (g_page.changed) h[n++] = { CAP_CLEAR, CAP_NONE, T("Reset", "重置") };
        h[n++] = { CAP_BACK, CAP_NONE, T("Close", "关闭") };
        h[n++] = { CAP_QUIT, CAP_NONE, T("Quit game", "退出游戏") };
        clicked = hints_draw(dl, h, n, left, w - M(24), bottom);
        if (clicked == CAP_TAB_L || clicked == CAP_TAB_R) to = (ui.page + (clicked == CAP_TAB_R ? 1 : PLACES - 1)) % PLACES;
        if (k.back || clicked == CAP_BACK) request_close();
        else if (ui.sub == SUB_NONE && (k.quit || clicked == CAP_QUIT)) quit_ask();
    } else {
        const bool wheel = ui.sub == SUB_WHEEL;
        const int id = wheel ? wheel_page(dl, box, k) : keys_page(dl, box, k);
        const bool wait = ui.bind != BIND_NONE, reset = id == ID_RESET, device = wheel && !reset && id >= ID_DEVICE, pedal = wheel && !reset && !device && id >= ID_PEDAL;
        Hint h[4];
        int n = 0;
        if (!wait && device) h[n++] = { CAP_ARROWS, CAP_NONE, T("Change", "更改") };
        else if (!wait) h[n++] = { CAP_OK, CAP_NONE, reset ? T("Reset", "重置") : T("Change", "更改") };
        if (!wait && !reset && !device) h[n++] = { CAP_ADD, CAP_NONE, !wheel ? T("Add", "添加") : pedal ? T("Reverse direction", "反向") : T("None", "无") };
        if (!wait && !reset) h[n++] = { CAP_CLEAR, CAP_NONE, wheel ? T("Default", "默认") : T("Clear", "清除") };
        h[n++] = { CAP_BACK, CAP_NONE, wait ? T("Cancel", "取消") : T("Back", "返回") };
        clicked = hints_draw(dl, h, n, left, w - M(24), bottom);
        if (k.back || clicked == CAP_BACK) {
            if (wait) bind_cancel();
            else { ui.focus_key[0] = 0; ui.sub = SUB_NONE; }
        }
    }
    if (to != ui.page) { settle(true); ui.page = to; g_page.view[to].at = -1.0f; g_page.view[to].still = false; }
    ImGui::End();
}

// ---- questions ----------------------------------------------------------------------------------------------------------------------

namespace {
// A few words, a dim line under them, and one or two buttons side by side in the middle of the picture. Returns the button
// pressed, -1 = none, -2 = Esc or Circle.
int question(const PadEdges& pad, const char* title, const char* under, const char* const* button, int n)
{
    static int s_sel;
    const ImGuiIO& io = ImGui::GetIO();
    const Keys k = keys_now(pad);
    const float W = io.DisplaySize.x, H = io.DisplaySize.y, px = M(32), upx = M(26), bpx = M(29), m = M(44), gap = M(18), bh = M(68);
    if (ui.quit_focus >= 0) { s_sel = ui.quit_focus < n ? ui.quit_focus : 0; ui.quit_focus = -1; }
    float bw = M(170);
    for (int i = 0; i < n; i++) bw = fmaxf(bw, wide_of(strong(), bpx, button[i]) + M(64));
    const float row = bw * (float)n + gap * (float)(n - 1), most = W * 0.6f;
    const ImVec2 ts = strong()->CalcTextSizeA(px, FLT_MAX, most, title), us = *under ? plain()->CalcTextSizeA(upx, FLT_MAX, most, under) : ImVec2(0, 0);
    const float w = fmaxf(fmaxf(row, ts.x), us.x) + m * 2.0f, h = m + ts.y + (us.y > 0.0f ? M(12) + us.y : 0.0f) + M(34) + bh + m;
    const ImRect r(ImVec2(floorf((W - w) * 0.5f), floorf((H - h) * 0.5f)), ImVec2(floorf((W + w) * 0.5f), floorf((H + h) * 0.5f)));
    ImGui::GetBackgroundDrawList()->AddRectFilled(ImVec2(0, 0), ImVec2(W, H), IM_COL32(4, 6, 10, 150));
    ImDrawList* const dl = sheet("##question", r);
    dl->AddRectFilled(r.Min, r.Max, kPanel, M(8));
    float y = r.Min.y + m;
    dl->AddText(strong(), px, ImVec2(floorf(r.GetCenter().x - ts.x * 0.5f), floorf(y)), c32(kText), title, nullptr, most);
    y += ts.y;
    if (us.y > 0.0f) { y += M(12); dl->AddText(plain(), upx, ImVec2(floorf(r.GetCenter().x - us.x * 0.5f), floorf(y)), c32(kDim), under, nullptr, most); y += us.y; }
    y += M(34);
    int pressed = -1;
    if (k.left_right || k.up_down) s_sel = (s_sel + (k.left_right + k.up_down > 0 ? 1 : n - 1)) % n;
    float x = r.GetCenter().x - row * 0.5f;
    for (int i = 0; i < n; i++, x += bw + gap) {
        const ImRect b(ImVec2(floorf(x), floorf(y)), ImVec2(floorf(x + bw), floorf(y + bh)));
        const bool over = b.Contains(io.MousePos) && !ui.keyboard_last;
        if (over) s_sel = i;
        if (over && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) pressed = i;
    }
    x = r.GetCenter().x - row * 0.5f;
    for (int i = 0; i < n; i++, x += bw + gap) {
        dl->AddRectFilled(ImVec2(floorf(x), floorf(y)), ImVec2(floorf(x + bw), floorf(y + bh)), i == s_sel ? c32(kAccent) : IM_COL32(255, 255, 255, 26), M(6));
        put(dl, strong(), bpx, x + bw * 0.5f, y + bh * 0.5f, c32(kText), button[i], 1);
    }
    ImGui::End();
    if (k.enter) pressed = s_sel;
    return pressed >= 0 ? pressed : k.back ? -2 : -1;
}
}

// Before the game quits (Square or Q in the menu, Esc, the window's X, Alt+F4): No has the focus. The game writes its save at its own
// moments (after a race's results, in the menus): how old the last one is, is what the answer hangs on.
void ui_build_quit(const PadEdges& pad)
{
    const long long since = ps3_savedata_since_ms();
    char last[96] = "";                          // the game saves by itself, at its own moments: only when that is a while ago
    if (since >= 60000) snprintf(last, sizeof last, T("Saved %d min ago", "%d 分钟前已存档"), (int)(since / 60000));
    const char* const button[2] = { T("Quit", "退出"), T("Cancel", "取消") };
    const int b = question(pad, T("Quit game?", "退出游戏？"), last, button, 2);
    if (b != -1) quit_answer(b == 0);
}

// [ask] A message of the PS3's own system: the game's words (or the system's own for an error) and its buttons, with the focus where
// the game puts the cursor. Circle or Esc closes it only when the game allows that. A press from before it appeared doesn't answer it.
void ui_build_ask(const PadEdges& pad)
{
    const ps3_ask& q = ui.ask_q;
    char said[1100];
    if (q.what == PS3_ASK_ERROR) snprintf(said, sizeof said, "%s\n(%08X)", T("An error has occurred.", "发生错误。"), q.number);
    else if (q.what == PS3_ASK_NO_SPACE && q.number) snprintf(said, sizeof said, T("Not enough free space on the drive. You need %u MB more.", "磁盘空间不足，还需要 %u MB。"), q.number);
    else if (q.what == PS3_ASK_NO_SPACE) snprintf(said, sizeof said, "%s", T("Not enough free space on the drive.", "磁盘空间不足。"));
    else if (q.what == PS3_ASK_BROKEN) snprintf(said, sizeof said, "%s", T("The game's data on the drive is damaged.", "磁盘上的游戏数据已损坏。"));
    else if (q.what == PS3_ASK_SAVE) snprintf(said, sizeof said, "%s", T("The game could not be saved.", "游戏未能存档。"));
    else snprintf(said, sizeof said, "%s", q.text);
    const bool two = q.buttons == PS3_ASK_YESNO;
    const char* const button[2] = { two ? T("Yes", "是") : q.buttons == PS3_ASK_OK ? "OK" : q.buttons == PS3_ASK_LEAVE ? T("Quit game", "退出游戏") : T("Close", "关闭"), T("No", "否") };
    if (ui.quit_focus >= 0) ui.quit_focus = two && q.on_no;
    const int b = question(pad, said, "", button, two ? 2 : 1);
    int answer = b == 0 ? PS3_ASK_YES : b == 1 ? PS3_ASK_NO : b == -2 && !q.no_cancel ? PS3_ASK_ESCAPE : 0;
    if (answer == PS3_ASK_YES && q.buttons == PS3_ASK_CLOSE) answer = PS3_ASK_ESCAPE;
    if (answer && GetTickCount64() - ui.ask_at > 400) ask_answer(answer);
}

// ---- the FPS counter --------------------------------------------------------------------------------------------------------------

namespace {
struct {
    double at = 0.0;
    int fps = -1, cpu = -1, gpu = -1;
    float ms = 0.0f;
    unsigned long long card_us = 0;
    unsigned card_pictures = 0;
    double card_at = 0.0;
    float wide = 0.0f;                          // what the counter takes of the top line, from the right
    int laid_fps = -2;                          // the number, and when it was laid out last
    double laid_at = 0.0;
} g_count;

// Twice a second: the pictures that reached the screen in the last half second, whoever made them.
void count_now(bool details)
{
    const double t = now_s();
    if (t - g_count.at < 0.5) return;
    g_count.at = t;
    static float ms[1024];
    const int n = times_get(ms, 1024);
    float sum = 0.0f;
    int k = 0;
    while (k < n && sum < 500.0f) sum += ms[n - 1 - k++];
    if (k > 1 && sum > 0.0f) { g_count.ms = sum / (float)k; g_count.fps = (int)(1000.0f / g_count.ms + 0.5f); }
    if (!details) return;
    g_count.cpu = pc_busy();
    unsigned long long us = 0;
    unsigned pictures = 0;
    rsx_card_time_read(&us, &pictures);
    const double d = t - g_count.card_at;
    g_count.gpu = pictures != g_count.card_pictures && us >= g_count.card_us && d > 0.1 && d < 3.0 ? (int)clampf((float)((double)(us - g_count.card_us) / d / 10000.0) + 0.5f, 0.0f, 100.0f) : -1;
    g_count.card_us = us; g_count.card_pictures = pictures; g_count.card_at = t;
}
}

// The counter is one line in the outermost corner. The game keeps the margin of an old TV free all round: its clock and lap times begin
// at 2.8 % of the picture's height, so nothing of it is covered. In points of a picture 1080 high, whatever the menu's own size is.
namespace { float P(float v) { return M(v) / ui.size; } }

// The number changes twice a second at most. The line of the last pictures changes with each of them: drawn with every picture up to
// 80 a second, above that with every second or third.
bool ui_osd_same(bool details)
{
    count_now(details);
    return details ? now_s() - g_count.laid_at < 0.012 : g_count.fps == g_count.laid_fps;
}

void ui_build_osd(bool details)
{
    g_count.wide = 0.0f;
    count_now(details);
    g_count.laid_fps = g_count.fps;
    g_count.laid_at = now_s();
    if (g_count.fps < 0) return;
    ImDrawList* const dl = ImGui::GetForegroundDrawList();
    const float wide = ImGui::GetIO().DisplaySize.x, right = wide - P(10), y = P(16);
    char b[64];
    snprintf(b, sizeof b, "%d", g_count.fps);
    if (!details) {
        for (int i = 0; i < 12; i++)                                   // dark all round it: it is read on a white sky too
            put(dl, strong(), P(27), right + cosf((float)i * 0.5236f) * P(1.8f) + P(0.6f), y + sinf((float)i * 0.5236f) * P(1.8f) + P(0.6f), IM_COL32(0, 0, 0, 80), b, 2);
        put(dl, strong(), P(27), right, y, c32(kText), b, 2);
        return;
    }
    // From the right: the number, a picture's time, the graphics card, the processor, the last pictures. Each ends at a place of its
    // own, so nothing moves with the digits.
    const float px = P(20), gap = P(16), gw = P(150);
    float x = right - fmaxf(wide_of(strong(), P(27), "888"), wide_of(strong(), P(27), b)) - gap;
    const float ms_at = x;
    x -= wide_of(plain(), px, "88.8 ms") + gap;
    const float gpu_at = x;
    if (g_count.gpu >= 0) x -= wide_of(plain(), px, "GPU 100 %") + gap;
    const float cpu_at = x;
    if (g_count.cpu >= 0) x -= wide_of(plain(), px, "CPU 100 %") + gap;
    g_count.wide = wide - (x - gw - P(12));
    dl->AddRectFilled(ImVec2(x - gw - P(12), 0.0f), ImVec2(wide, P(30)), kBox, P(6), ImDrawFlags_RoundBottomLeft);
    put(dl, strong(), P(27), right, y, c32(kText), b, 2);
    snprintf(b, sizeof b, "%.1f ms", g_count.ms);
    put(dl, plain(), px, ms_at, y, c32(kSoft), b, 2);
    if (g_count.gpu >= 0) { snprintf(b, sizeof b, "GPU %d %%", g_count.gpu); put(dl, plain(), px, gpu_at, y, c32(kSoft), b, 2); }
    if (g_count.cpu >= 0) { snprintf(b, sizeof b, "CPU %d %%", g_count.cpu); put(dl, plain(), px, cpu_at, y, c32(kSoft), b, 2); }
    // The newest at the right: a steady rate is a level line, a late picture a peak.
    static float ms[1024];
    const int have = times_get(ms, 240);
    if (have < 2) return;
    const float bottom = P(26), gh = P(21), top = 3.0f * g_count.ms;
    static ImVec2 p[240];
    for (int i = 0; i < have; i++) p[i] = ImVec2(x - gw + gw * (float)(240 - have + i) / 239.0f, bottom - gh * fminf(ms[i], top) / top);
    dl->AddPolyline(p, have, c32(kSoft), fmaxf(P(2.0f), 1.2f));
}

void ui_ready()
{
    ImGuiIO& io = ImGui::GetIO();
    io.MousePos = ImVec2(-FLT_MAX, -FLT_MAX);
    for (bool& b : io.MouseClicked) b = false;
    const Ui was = ui;
    const PadEdges none;
    g_unseen = true;
    ui.sub = SUB_NONE;
    for (int p = 0; p < PLACES; p++) { ui.page = p; ui_build(none); }
    for (const RowView& r : g_page.rows) for (const RowPick& p : r.picks) wide_of(strong(), M(27), p.name.c_str());
    static const char abc[] = " !\"#$%&'()*+,-./0123456789:;<=>?@ABCDEFGHIJKLMNOPQRSTUVWXYZ[\\]^_`abcdefghijklmnopqrstuvwxyz{|}~\xC2\xB0";
    for (ImFont* const f : { plain(), strong() }) for (const float px : { 24.0f, 27.0f }) wide_of(f, M(px), abc);
    wide_of(strong(), P(27), "0123456789");
    wide_of(plain(), P(20), "0123456789. msCPUG%");
    ui.quit_focus = 1;
    ui_build_quit(none);
    g_unseen = false;
    ui = was;
    for (ListView& v : g_page.view) v = ListView();
}

// ---- small things over the game -------------------------------------------------------------------------------------------------------

// Once in the life of an installation: which key opens the menu.
void ui_build_hint(float alpha)
{
    const ImGuiIO& io = ImGui::GetIO();
    char key[32], mode[16];
    gt5_setting_stored("GT5_MENU_KEY", key, sizeof key);
    gt5_setting_stored("GT5_MENU_PAD", mode, sizeof mode);
    const char* const name = key[0] && gt5_kb_pretty(key) ? gt5_kb_pretty(key) : "F1";
    const char* cap[2] = { name, nullptr };
    if (pad_connected() && _stricmp(mode, "off")) {
        cap[0] = !_stricmp(mode, "l3r3") ? "L3" : !_stricmp(mode, "guide") ? name : "Select";
        cap[1] = !_stricmp(mode, "l3r3") ? "R3" : !_stricmp(mode, "guide") ? nullptr : "Start";
    }
    const char* const says = T("Settings", "设置");
    const float px = M(26), pad = M(20), ch = M(42), h = M(74), m = M(32), gap = M(10);
    float w = pad * 2.0f + wide_of(plain(), px, says) + M(6);
    for (const char* c : cap) if (c) w += wide_of(strong(), px, c) + M(24) + gap;
    ImDrawList* const dl = ImGui::GetForegroundDrawList();
    const float x0 = io.DisplaySize.x - m - w, y0 = io.DisplaySize.y - m - h, y = y0 + h * 0.5f;
    dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x0 + w, y0 + h), IM_COL32(10, 11, 15, (int)(200 * alpha)), M(8));
    float x = x0 + pad;
    for (const char* c : cap) {
        if (!c) continue;
        const float cw = wide_of(strong(), px, c) + M(24);
        dl->AddRectFilled(ImVec2(x, y - ch * 0.5f), ImVec2(x + cw, y + ch * 0.5f), IM_COL32(255, 255, 255, (int)(36 * alpha)), M(6));
        put(dl, strong(), px, x + cw * 0.5f, y, c32(kText, alpha), c, 1);
        x += cw + gap;
    }
    put(dl, plain(), px, x + M(6), y, c32(kText, alpha), says);
}

// The notices (gt5_menu_notice): a few plain words in one line, while the menu is closed. In the same free margin as the counter, in the
// middle: nothing of the game is there in any view or menu (at the bottom right are the pedals, and a wide screen's gear and revs).
void ui_build_notices()
{
    char lines[GT5_NOTICE_COUNT][192];
    const int n = notices_get(lines, GT5_NOTICE_COUNT);
    std::string text;
    for (int i = 0; i < n; i++) {
        // In the menu's other languages a notice's first line is looked up in the language file; what follows it (a trophy's
        // name, which the game has in its own language) is shown as it is.
        std::string t = lines[i];
        const size_t cut = t.find('\n');
        if (!ui.zh && ui.lang) t = TR(t.substr(0, cut).c_str()) + (cut == std::string::npos ? std::string() : t.substr(cut));
        for (size_t at; (at = t.find('\n')) != std::string::npos; ) t.replace(at, 1, "  \xC2\xB7  ");
        text += (i ? "      " : "") + t;
    }
    if (text.empty()) return;
    ImDrawList* const dl = ImGui::GetForegroundDrawList();
    const float mid = floorf(ImGui::GetIO().DisplaySize.x * 0.5f), px = P(20), pad = P(16);
    const float w = fminf(wide_of(plain(), px, text.c_str()), (mid - g_count.wide - pad * 2.0f) * 2.0f);
    dl->AddRectFilled(ImVec2(mid - w * 0.5f - pad, 0.0f), ImVec2(mid + w * 0.5f + pad, P(30)), kBox, P(6), ImDrawFlags_RoundBottom);
    put(dl, plain(), px, mid, P(16), c32(kText), text.c_str(), 1, w + 1.0f, false);
}

// ---- [passcard] the car just overtaken ---------------------------------------------------------------------

void ui_build_passcard()
{
    Gt5PassCard c;
    if (!gt5_passcard_read(&c)) return;
    const ImGuiIO& io = ImGui::GetIO();
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    char head[96];
    snprintf(head, sizeof head, T("Overtaken, now P%d", "已超越，现为第 %d 位"), c.place);
    // Some names begin with the maker's: it isn't said twice.
    const size_t m = strlen(c.maker);
    const char* const name = m && !_strnicmp(c.name, c.maker, m) && c.name[m] == ' ' ? c.name + m + 1 : c.name;
    const float big = base_px() * 1.18f, tiny = small_px(), pad = S(14), most = floorf(io.DisplaySize.x * 0.34f);
    ImFont* const f = ImGui::GetFont();
    const ImVec2 s0 = f->CalcTextSizeA(tiny, FLT_MAX, 0.0f, head), s1 = f->CalcTextSizeA(big, FLT_MAX, 0.0f, c.maker),
                 s2 = f->CalcTextSizeA(base_px(), FLT_MAX, most - 2.0f * pad, name);
    float w = s0.x > s1.x ? s0.x : s1.x;
    w = (s2.x > w ? s2.x : w) + 2.0f * pad;
    const float h = s0.y + (c.maker[0] ? s1.y : 0.0f) + (name[0] ? s2.y : 0.0f) + S(2) * 2.0f + S(9) * 2.0f;
    const float x = floorf(io.DisplaySize.x - S(16) - w), y0 = floorf(io.DisplaySize.y * 0.24f);
    const auto a = [&](ImVec4 col) { col.w *= c.alpha; return ImGui::GetColorU32(col); };
    dl->AddRectFilled(ImVec2(x, y0), ImVec2(x + w, y0 + h), a(ImVec4(8 / 255.0f, 10 / 255.0f, 14 / 255.0f, 0.68f)), S(6));
    dl->AddRectFilled(ImVec2(x, y0 + S(8)), ImVec2(x + S(3), y0 + h - S(8)), a(kLive));
    float y = y0 + S(9);
    dl->AddText(f, tiny, ImVec2(x + pad, y), a(kDim), head);
    y += s0.y + S(2);
    if (c.maker[0]) { dl->AddText(f, big, ImVec2(x + pad, y), a(kText), c.maker); y += s1.y + S(2); }
    if (name[0]) dl->AddText(f, base_px(), ImVec2(x + pad, y), a(kText), name, nullptr, most - 2.0f * pad);
}

// ---- [carhud] the pedals and steering, the lap time difference: over the game while the player drives ----

// The car's numbers come from gt5_telemetry.cpp (read from the game once per update of its driver). Both
// displays are off unless switched on (GT5_HUD_INPUTS, GT5_HUD_DELTA) and are not drawn with the HUD hidden.
void ui_build_car(bool inputs, bool delta)
{
    Gt5CarState st;
    if (!gt5_car_state_read(&st)) return;
    const ImGuiIO& io = ImGui::GetIO();
    const float W = io.DisplaySize.x, H = io.DisplaySize.y;
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    const PortPlace pin = port_place("inputs"), pdl = port_place("delta");   // [hudlay] as the player placed them
    if (inputs && !pin.hidden) {
        // Bottom right. Two bars that grow from the middle: the steering above (left and right), under it the
        // brake to the left and the accelerator to the right. No words: nothing to translate, nothing to read.
        PortFade fade(dl, pin.alpha);
        const float k = pin.k, pad = S(10) * k, bar = S(11) * k, r = S(3) * k;
        const ImRect box = inputs_box(pin, W, H);
        const ImVec2 p0 = box.Min, p1 = box.Max;
        dl->AddRectFilled(p0, p1, IM_COL32(8, 10, 14, 150), S(6) * k);
        const float x0 = p0.x + pad, x1 = p1.x - pad, xc = floorf((x0 + x1) * 0.5f), half = xc - x0;
        const ImU32 track = IM_COL32(255, 255, 255, 34);
        float y = p0.y + pad;
        dl->AddRectFilled(ImVec2(x0, y), ImVec2(x1, y + bar), track, r);
        const float sx = xc + fminf(fmaxf(st.steer, -1.0f), 1.0f) * half;
        if (fabsf(sx - xc) >= 1.0f)
            dl->AddRectFilled(ImVec2(fminf(xc, sx), y), ImVec2(fmaxf(xc, sx), y + bar), ImGui::GetColorU32(kBlue), r);
        y += bar + S(10) * k;
        dl->AddRectFilled(ImVec2(x0, y), ImVec2(x1, y + bar), track, r);
        if (st.brake > 0.004f)
            dl->AddRectFilled(ImVec2(xc - st.brake * half, y), ImVec2(xc, y + bar), ImGui::GetColorU32(kAccentHot), r);
        if (st.throttle > 0.004f)
            dl->AddRectFilled(ImVec2(xc, y), ImVec2(xc + st.throttle * half, y + bar), ImGui::GetColorU32(kLive), r);
        dl->AddRectFilled(ImVec2(xc - S(1), p0.y + pad - S(3) * k), ImVec2(xc + S(1), p1.y - pad + S(3) * k), IM_COL32(255, 255, 255, 150));
    }
    if (delta && (st.valid & GT5T_DELTA) && !pdl.hidden) {
        // Top centre, under where the rear-view mirror is: this lap against the best whole lap of this drive
        // at the same place on the track. Green: ahead of it. Amber: behind.
        PortFade fade(dl, pdl.alpha);
        char text[24];
        snprintf(text, sizeof text, "%+.2f", st.delta_s);
        const ImRect q = delta_box(pdl, W, H, text);
        dl->AddRectFilled(q.Min, q.Max, IM_COL32(8, 10, 14, 165), S(6) * pdl.k);
        const ImVec4 col = st.delta_s < -0.005f ? kLive : st.delta_s > 0.005f ? kNext : kText;
        ImGui::PushFont(nullptr, delta_px(pdl));
        dl->AddText(ImVec2(q.Min.x + S(14) * pdl.k, q.Min.y + S(6) * pdl.k), ImGui::GetColorU32(col), text);
        ImGui::PopFont();
    }
}

// ---- [radar] the cars around the player's, from above: over the game while the player drives ----------------

// Where the cars are comes from gt5_telemetry.cpp (gt5_radar_read: the race's car list, read with each update of
// the player's driver), with which way each points: every car is drawn turned that way. Off unless switched on
// (GT5_HUD_RADAR), not drawn with the HUD hidden. "near": only while a car is in range (and a moment after the last
// one left, so it doesn't blink). It fades in and out (moonphase's ask, 23 Dec), and so does a car at the edge. Where on the picture: radar_centre. Three looks (GT5_HUD_RADAR_STYLE):
//   standard  the first one: the player's car in the middle pointing up, red; the others blue (amber while one is
//             beside the player), with a light front end; rings at half the range and at the range.
//   cross     after Le Mans Ultimate's (Desturno's pictures, Discord, 6 Dec): no background (v0.1.197, his ask: the
//             dark disc was distracting), thin lines crossing at the player's car fading outward, faint rings, the
//             cars light rounded boxes with a thin dark edge, and an orange cone from the player's car toward each
//             car close by (radar_close), stronger the closer it is, fading outward.
//   minimal   no background: only the cars, outlined (the player's red, the others white), and a red cone.

// How close a car is to touching the player's, for the cone: 1 touching, 0 or less not close. Beside: overlapping
// lengthwise and up to 1.6 m between the sides (the standard look's amber: |ahead| < 4.6, |right| < 3.5); behind or
// ahead: up to 4 m between the bumpers while level sideways; across a corner the larger of the two gaps counts.
float radar_close(const Gt5RadarCar& o)
{
    const float along = fmaxf(fabsf(o.ahead) - 4.6f, 0.0f) / 4.0f, across = fmaxf(fabsf(o.right) - 1.9f, 0.0f) / 1.6f;
    return 1.0f - fmaxf(along, across);
}

// A fan from p toward the angle th (radians as on the screen: 0 right, pi/2 down), half wide to each side, len long:
// col_in at p, turning to col_out and fading to nothing at its end and at its two sides. Dear ImGui's own shapes have
// one colour; this one is written vertex by vertex. All the way round (half = pi): a soft round glow, no sides.
void radar_fan(ImDrawList* dl, ImVec2 p, float th, float half, float len, ImVec4 col_in, ImVec4 col_out)
{
    const bool full = half > 3.0f;
    const int n = full ? 48 : 32;                                          // steps across
    const int rings = 4;
    const float ring[rings] = { 0.12f, 0.35f, 0.65f, 1.0f }, fade[rings] = { 1.0f, 0.8f, 0.42f, 0.0f };   // along: how far, how strong
    const ImVec2 uv = dl->_Data->TexUvWhitePixel;
    dl->PrimReserve(3 * n + (rings - 1) * 6 * n, 1 + rings * (n + 1));
    const unsigned base = dl->_VtxCurrentIdx;                               // after PrimReserve (it may start a new block)
    dl->PrimWriteVtx(p, uv, ImGui::ColorConvertFloat4ToU32(col_in));
    for (int j = 0; j < rings; j++)
        for (int i = 0; i <= n; i++) {
            const float u = (float)i / (float)n * 2.0f - 1.0f, a = th + u * half, f = ring[j];   // u: -1 .. 1 across
            float side = full ? 1.0f : clampf((1.0f - fabsf(u)) * 2.5f, 0.0f, 1.0f);   // the outer 40 % fades, smoothly
            side = side * side * (3.0f - 2.0f * side);
            const ImVec4 col(col_in.x + (col_out.x - col_in.x) * f, col_in.y + (col_out.y - col_in.y) * f,
                             col_in.z + (col_out.z - col_in.z) * f, (col_in.w + (col_out.w - col_in.w) * f) * fade[j] * side);
            dl->PrimWriteVtx(ImVec2(p.x + cosf(a) * len * f, p.y + sinf(a) * len * f), uv, ImGui::ColorConvertFloat4ToU32(col));
        }
    auto v = [&](int j, int i) { return (ImDrawIdx)(base + 1 + j * (n + 1) + i); };
    for (int i = 0; i < n; i++) { dl->PrimWriteIdx((ImDrawIdx)base); dl->PrimWriteIdx(v(0, i)); dl->PrimWriteIdx(v(0, i + 1)); }
    for (int j = 0; j < rings - 1; j++)
        for (int i = 0; i < n; i++) {
            dl->PrimWriteIdx(v(j, i)); dl->PrimWriteIdx(v(j, i + 1)); dl->PrimWriteIdx(v(j + 1, i + 1));
            dl->PrimWriteIdx(v(j, i)); dl->PrimWriteIdx(v(j + 1, i + 1)); dl->PrimWriteIdx(v(j + 1, i));
        }
}

// A car as a box with rounded corners around p, its front along (ux, uy) on the screen, half hl long and hw wide.
void radar_box(ImDrawList* dl, ImVec2 p, float ux, float uy, float hl, float hw, ImU32 col)
{
    const float r = fminf(hw * 0.5f, hl * 0.3f), th = atan2f(uy, ux), q = IM_PI * 0.5f;
    const float vx = -uy, vy = ux;
    auto at = [&](float a, float b) { return ImVec2(p.x + ux * a + vx * b, p.y + uy * a + vy * b); };
    dl->PathArcTo(at(hl - r, r - hw), r, th - q, th, 3);                   // front corners, then the back's
    dl->PathArcTo(at(hl - r, hw - r), r, th, th + q, 3);
    dl->PathArcTo(at(r - hl, hw - r), r, th + q, th + 2.0f * q, 3);
    dl->PathArcTo(at(r - hl, r - hw), r, th + 2.0f * q, th + 3.0f * q, 3);
    dl->PathFillConvex(col);
}

void ui_build_radar(const RadarLook& look)
{
    const float range_m = look.range_m;
    Gt5Radar rd;
    if (!gt5_radar_read(&rd, range_m)) return;
    static double last_near, last_t;
    static float shown;                                            // 0 not there .. 1 there
    const double t = now_s();
    if (rd.count > 0) last_near = t;
    const float dt = (float)(t - last_t);
    last_t = t;
    if (dt > 0.5f) shown = 0.0f;                                   // it wasn't on the picture until now
    const bool there = !look.near_only || rd.count > 0 || t - last_near <= 1.5;
    shown = clampf(shown + fminf(dt, 0.1f) / (there ? 0.25f : -0.4f), 0.0f, 1.0f);
    if (shown <= 0.0f) return;
    const ImGuiIO& io = ImGui::GetIO();
    const float W = io.DisplaySize.x, H = io.DisplaySize.y;
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    const PortPlace pl = port_place("radar");                      // [hudlay] moved, sized, faded or left out
    if (pl.hidden) return;
    PortFade fade(dl, pl.alpha * shown * shown * (3.0f - 2.0f * shown));
    float R;
    ImVec2 c;
    radar_placed(look, pl, W, H, &c, &R);
    const float k = R / range_m;                                   // pixels a metre
    // A car is 4.6 x 1.9 m (half: 2.3 x 0.95), never smaller than a few pixels at a long range.
    const float hl = fmaxf(2.3f * k, S(5.0f)), hw = fmaxf(0.95f * k, S(2.5f));
    if (look.style == 0) {                                         // standard
        dl->AddCircleFilled(c, R, IM_COL32(8, 10, 14, 120), 64);
        dl->AddCircle(c, R * 0.5f, IM_COL32(255, 255, 255, 45), 48, fmaxf(S(1.0f), 1.0f));
        dl->AddCircle(c, R, IM_COL32(255, 255, 255, 70), 64, fmaxf(S(1.5f), 1.0f));
        // ux,uy: along the car on the screen (its front), vx,vy: across it; the front 30 % lighter
        auto car = [&](ImVec2 p, float ux, float uy, ImU32 body, ImU32 front) {
            const float vx = -uy, vy = ux;
            auto at = [&](float a, float b) { return ImVec2(p.x + ux * a + vx * b, p.y + uy * a + vy * b); };
            dl->AddQuadFilled(at(hl, -hw), at(hl, hw), at(-hl, hw), at(-hl, -hw), body);
            dl->AddQuadFilled(at(hl, -hw), at(hl, hw), at(hl * 0.4f, hw), at(hl * 0.4f, -hw), front);
        };
        dl->PushClipRect(ImVec2(c.x - R, c.y - R), ImVec2(c.x + R, c.y + R), true);
        for (int i = rd.count - 1; i >= 0; i--) {                  // the nearest drawn last, on top
            const Gt5RadarCar& o = rd.car[i];
            const bool beside = fabsf(o.ahead) < 4.6f && fabsf(o.right) < 3.5f;
            const float edge = o.dist / range_m;                   // fades over the outer fifth
            const float a = clampf((1.0f - edge) * 5.0f, 0.0f, 1.0f);
            const ImVec4 col = beside ? kNext : kBlue;
            car(ImVec2(c.x + o.right * k, c.y - o.ahead * k), o.dir_right, -o.dir_ahead,
                ImGui::GetColorU32(ImVec4(col.x, col.y, col.z, a)), IM_COL32(255, 255, 255, (int)(110.0f * a)));
        }
        car(c, 0.0f, -1.0f, ImGui::GetColorU32(kAccent), IM_COL32(255, 255, 255, 110));          // the player's, pointing up
        dl->PopClipRect();
        return;
    }
    const bool cross = look.style == 1;
    if (cross) {
        // [bank] no disc behind it: two faint rings and the lines crossing at the player's car, strongest there and
        // fading out to a little past the edge
        dl->AddCircle(c, R * 0.5f, IM_COL32(255, 255, 255, 50), 48, fmaxf(S(1.0f), 1.0f));
        dl->AddCircle(c, R, IM_COL32(255, 255, 255, 40), 64, fmaxf(S(1.0f), 1.0f));
        const ImU32 on = IM_COL32(255, 255, 255, 130), off = IM_COL32(255, 255, 255, 0);
        const float e = floorf(R * 1.12f), w = fmaxf(S(1.0f), 1.0f) * 0.5f;
        dl->AddRectFilledMultiColor(ImVec2(c.x, c.y - w), ImVec2(c.x + e, c.y + w), on, off, off, on);
        dl->AddRectFilledMultiColor(ImVec2(c.x - e, c.y - w), ImVec2(c.x, c.y + w), off, on, on, off);
        dl->AddRectFilledMultiColor(ImVec2(c.x - w, c.y), ImVec2(c.x + w, c.y + e), on, on, off, off);
        dl->AddRectFilledMultiColor(ImVec2(c.x - w, c.y - e), ImVec2(c.x + w, c.y), off, off, on, on);
    }
    dl->PushClipRect(ImVec2(c.x - R, c.y - R), ImVec2(c.x + R, c.y + R), true);
    // The cones under the cars: one toward each car close by, stronger the closer.
    const ImVec4 hot_in = cross ? ImVec4(1.0f, 0.30f, 0.10f, 0.95f) : ImVec4(0.93f, 0.08f, 0.08f, 0.85f);
    const ImVec4 hot_out = cross ? ImVec4(1.0f, 0.58f, 0.18f, 0.95f) : ImVec4(0.93f, 0.08f, 0.08f, 0.85f);
    for (int i = 0; i < rd.count; i++) {
        const Gt5RadarCar& o = rd.car[i];
        const float closeness = radar_close(o);
        if (closeness <= 0.0f) continue;
        const float s = sqrtf(fminf(closeness, 1.0f));
        radar_fan(dl, c, atan2f(-o.ahead, o.right), 0.66f, R * (cross ? 1.0f : 0.7f),
                  ImVec4(hot_in.x, hot_in.y, hot_in.z, hot_in.w * s), ImVec4(hot_out.x, hot_out.y, hot_out.z, hot_out.w * s));
    }
    // The cars, the nearest drawn last, on top. Minimal: each on a dark box a little larger, to stand out on the road.
    const float ol = fmaxf(S(1.25f), 1.0f);
    for (int i = rd.count - 1; i >= 0; i--) {
        const Gt5RadarCar& o = rd.car[i];
        const float edge = o.dist / range_m;                       // fades over the outer fifth
        const float a = clampf((1.0f - edge) * 5.0f, 0.0f, 1.0f);
        const ImVec2 p(c.x + o.right * k, c.y - o.ahead * k);
        radar_box(dl, p, o.dir_right, -o.dir_ahead, hl + ol, hw + ol, IM_COL32(10, 12, 16, (int)((cross ? 140.0f : 190.0f) * a)));
        radar_box(dl, p, o.dir_right, -o.dir_ahead, hl, hw, cross ? IM_COL32(200, 205, 214, (int)(225.0f * a)) : IM_COL32(245, 246, 248, (int)(255.0f * a)));
    }
    radar_box(dl, c, 0.0f, -1.0f, hl + ol, hw + ol, IM_COL32(10, 12, 16, cross ? 140 : 190));   // the player's, pointing up
    radar_box(dl, c, 0.0f, -1.0f, hl, hw, cross ? IM_COL32(255, 255, 255, 255) : ImGui::GetColorU32(kAccent));
    dl->PopClipRect();
}
}  // namespace gt5m
