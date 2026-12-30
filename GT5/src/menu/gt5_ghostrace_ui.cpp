// gt5_ghostrace_ui.cpp - "Race the ghosts" (GT5_GHOST_RACE): the ghost laps' cars over the finished picture, each with its name and how
// far it is ahead or behind, and a short table of all of them. What is where: gt5_ghostrace.cpp.
//
// A ghost is a plain see-through car in a colour of its own (gt5_ghostlap.h, shape): the game's car models aren't used. It
// fades where it would cover the player's car, and with the distance: nothing hides it behind a hill. Not drawn with the HUD
// hidden or the menu open. Only the table is drawn while the picture's camera isn't known or isn't for the whole screen (two
// players: each has half of it).
#include "gt5_menu_internal.h"
#include "../gt5_ghostrace.h"

#include <algorithm>
#include <math.h>
#include <stdio.h>
#include <string.h>

extern "C" double ps3_display_picture_shape(unsigned frame_w, unsigned frame_h);   // display_aspect.c

namespace gt5m {
namespace {

float GS(float v) { return v * ui.scale; }
float smooth(float x, float from, float to) { x = (x - from) / (to - from); x = x < 0.0f ? 0.0f : x > 1.0f ? 1.0f : x; return x * x * (3.0f - 2.0f * x); }

const unsigned char kColour[gt5ghost::kMost][3] = {
    { 80, 200, 255 }, { 255, 170, 60 }, { 150, 230, 90 }, { 235, 110, 220 }, { 255, 225, 90 }, { 110, 235, 200 }, { 165, 145, 255 } };
ImU32 colour(int n, float light, float a)
{
    const unsigned char* c = kColour[n % gt5ghost::kMost];
    auto f = [&](int v) { const float x = v * light; return (int)(x > 255.0f ? 255.0f : x); };
    return IM_COL32(f(c[0]), f(c[1]), f(c[2]), (int)(255.0f * a));
}

void gap_text(char* o, size_t n, double s) { if (fabs(s) >= 60.0) snprintf(o, n, "%c%d:%04.1f", s < 0 ? '-' : '+', (int)(fabs(s) / 60.0), fmod(fabs(s), 60.0)); else snprintf(o, n, "%+.2f", s); }
void lap_text(char* o, size_t n, double ms, int tenths)
{
    const unsigned t = ms > 0.0 ? (unsigned)ms : 0u;
    if (tenths) snprintf(o, n, "%u:%02u.%u", t / 60000u, t / 1000u % 60u, t % 1000u / 100u);
    else snprintf(o, n, "%u:%02u.%03u", t / 60000u, t / 1000u % 60u, t % 1000u);
}

// One flat piece of a ghost's car, its corners (in the car's axes) going round to the left as seen from outside; from inside it
// isn't drawn. up: how much it faces the sky, for its light.
struct Pen { ImDrawList* dl; const gt5ghost::Camera* cam; const Gt5GhostCar* g; float W, H; };
bool piece(const Pen& e, const double (*v)[3], int n, ImVec2* p, int* pn, float* up)
{
    double at[8][3], c[9][3];
    for (int i = 0; i < n; i++) {
        double w[3];
        gt5ghost::turn(e.g->q, v[i], w);
        for (int k = 0; k < 3; k++) w[k] += e.g->p[k];
        e.cam->see(w, at[i]);
    }
    const double *a = at[0], *b = at[n / 4], *c0 = at[n / 2], *d = at[n - 1 - (n / 4 - 1)];
    const double x[3] = { c0[0] - a[0], c0[1] - a[1], c0[2] - a[2] }, y[3] = { d[0] - b[0], d[1] - b[1], d[2] - b[2] };
    const double m[3] = { x[1] * y[2] - x[2] * y[1], x[2] * y[0] - x[0] * y[2], x[0] * y[1] - x[1] * y[0] };
    const double len = sqrt(m[0] * m[0] + m[1] * m[1] + m[2] * m[2]);
    // right, up, away is a left-handed frame: m points into the car
    if (len < 1e-9 || m[0] * a[0] + m[1] * a[1] + m[2] * a[2] <= 0.0) return false;
    *up = (float)fmax(-m[1] / len, 0.0);
    const int k = gt5ghost::cut_near(at, n, 0.3, c);
    if (k < 3) return false;
    float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f, area = 0.0f;
    for (int i = 0; i < k; i++) {
        float xy[2];
        e.cam->screen(c[i], xy);
        p[i] = ImVec2(xy[0] * e.W, xy[1] * e.H);
        x0 = fminf(x0, p[i].x); x1 = fmaxf(x1, p[i].x); y0 = fminf(y0, p[i].y); y1 = fmaxf(y1, p[i].y);
    }
    if (!(x1 > 0.0f && x0 < e.W && y1 > 0.0f && y0 < e.H)) return false;
    for (int i = 0; i < k; i++) { const ImVec2 &u = p[i], &w = p[(i + 1) % k]; area += u.x * w.y - w.x * u.y; }
    if (area < 0.0f) std::reverse(p, p + k);                           // the way round Dear ImGui smooths the edges for
    *pn = k;
    return true;
}

// One ghost's car. a: how strong. *top: the middle of its roof on the screen; false: not in front of the eye.
bool car(ImDrawList* dl, const gt5ghost::Camera& cam, const Gt5GhostCar& g, float W, float H, float a, ImVec2* top)
{
    const Pen e = { dl, &cam, &g, W, H };
    ImVec2 p[9];
    int n;
    float up;
    const float line = fmaxf(GS(1.2f), 1.0f);
    const double r = 0.32, y = 0.12;                                   // the wheels: their size, their middle's height
    for (int k = 0; k < 4; k++) {                                      // the tread, behind and in front
        const double side = k & 1 ? 1.0 : -1.0, z = k & 2 ? 1.36 : -1.36, out = 0.90 * side, in = 0.66 * side;
        for (int back = 0; back < 2; back++) {
            const double s = back ? 1.0 : -1.0, zz = z + s * r * 0.92, l = back ? in : out, rr = back ? out : in, x0 = side > 0 ? l : rr, x1 = side > 0 ? rr : l;
            const double q[4][3] = { { x0, y - r, zz }, { x1, y - r, zz }, { x1, y + r * 0.4, zz }, { x0, y + r * 0.4, zz } };
            if (piece(e, q, 4, p, &n, &up)) dl->AddConvexPolyFilled(p, n, colour(g.number, 0.18f, a * 0.8f));
        }
    }
    const gt5ghost::Shape& sh = gt5ghost::shape();
    for (int f = 0; f < gt5ghost::kFaces; f++) {
        double v[4][3];
        for (int i = 0; i < 4; i++) memcpy(v[i], sh.v[sh.face[f][i]], sizeof v[i]);
        if (!piece(e, v, 4, p, &n, &up)) continue;
        const bool glass = f >= 8 && f <= 11;
        dl->AddConvexPolyFilled(p, n, glass ? colour(g.number, 0.35f, a * 0.6f) : colour(g.number, 0.62f + 0.38f * up, a * 0.6f));
        dl->AddPolyline(p, n, colour(g.number, 1.25f, a * 0.85f), line, ImDrawFlags_Closed);
    }
    for (int k = 0; k < 4; k++) {                                      // the side of a wheel, over the body
        const double side = k & 1 ? 1.0 : -1.0, z = k & 2 ? 1.36 : -1.36;
        double v[8][3];
        for (int i = 0; i < 8; i++) { const double t = (i + 0.5) * 0.7853981633974483 * side; v[i][0] = 0.90 * side; v[i][1] = y + r * sin(t); v[i][2] = z - r * cos(t); }
        if (piece(e, v, 8, p, &n, &up)) dl->AddConvexPolyFilled(p, n, colour(g.number, 0.18f, a * 0.8f));
    }
    for (int k = 0; k < 2; k++) {                                      // the tail lights, on the back
        const double x = k ? 0.38 : -0.76;
        const double v[4][3] = { { x, 0.30, 2.09 }, { x + 0.38, 0.30, 2.09 }, { x + 0.38, 0.44, 2.08 }, { x, 0.44, 2.08 } };
        if (piece(e, v, 4, p, &n, &up)) dl->AddConvexPolyFilled(p, n, IM_COL32(255, 60, 50, (int)(220.0f * a)));
    }
    const double roof[3] = { 0.0, 1.3, 0.5 };
    double w[3], s[3];
    gt5ghost::turn(g.q, roof, w);
    for (int k = 0; k < 3; k++) w[k] += g.p[k];
    cam.see(w, s);
    if (s[2] < 0.5) return false;
    float xy[2];
    cam.screen(s, xy);
    *top = ImVec2(xy[0] * W, xy[1] * H);
    return true;
}

// The longest beginning of a name that fits.
void cut_name(char* o, size_t n, const char* name, float width)
{
    snprintf(o, n, "%s", name);
    size_t len = strlen(o);
    while (len && ImGui::CalcTextSize(o).x > width) { do len--; while (len && ((unsigned char)o[len] & 0xC0) == 0x80); o[len] = 0; }
}

}  // namespace

void ui_build_ghosts()
{
    static Gt5GhostPicture g;                                          // the window's thread only
    if (!gt5_ghostrace_read(&g)) return;
    const ImGuiIO& io = ImGui::GetIO();
    const float W = io.DisplaySize.x, H = io.DisplaySize.y, b = ImGui::GetStyle().FontSizeBase;
    ImDrawList* dl = ImGui::GetBackgroundDrawList();

    // The camera is for a picture of this shape; half a screen or a mirror has another.
    const double shape = ps3_display_picture_shape((unsigned)(W * io.DisplayFramebufferScale.x + 0.5f), (unsigned)(H * io.DisplayFramebufferScale.y + 0.5f));
    const bool cars = g.camera.ok && shape > 0.0 && fabs(g.camera.shape() / shape - 1.0) < 0.2;
    static int said = -1;
    if (g.camera.ok && said != (cars ? 1 : 0)) {
        said = cars ? 1 : 0;
        fprintf(stderr, "[ghosts] %s (the camera's picture is %.2f wide, the screen's %.2f)\n", cars ? "the ghosts' cars are drawn" : "only the table: the camera isn't for the whole screen", g.camera.shape(), shape);
    }
    if (cars) {
        struct One { int i; float d; } order[gt5ghost::kMost];
        int n = 0;
        for (int i = 0; i < g.cars; i++) {
            if (!g.car[i].there) continue;
            double p[3] = { g.car[i].p[0], g.car[i].p[1], g.car[i].p[2] }, s[3];
            g.camera.see(p, s);
            order[n++] = One{ i, (float)sqrt(s[0] * s[0] + s[1] * s[1] + s[2] * s[2]) };
        }
        std::sort(order, order + n, [](const One& x, const One& y) { return x.d > y.d; });         // the nearest last, on top
        struct Tag { const Gt5GhostCar* c; ImVec2 top; float a; } tag[gt5ghost::kMost];
        int tags = 0;
        for (int k = 0; k < n; k++) {
            const Gt5GhostCar& c = g.car[order[k].i];
            const float dx = c.p[0] - g.me[0], dy = c.p[1] - g.me[1], dz = c.p[2] - g.me[2], me = sqrtf(dx * dx + dy * dy + dz * dz);
            const float near_ = smooth(me, 1.5f, 6.0f) * smooth(order[k].d, 1.5f, 5.0f), a = near_ * (1.0f - smooth(order[k].d, 220.0f, 420.0f));
            ImVec2 top;
            if (a <= 0.01f || !car(dl, g.camera, c, W, H, a, &top)) continue;
            const float ta = near_ * (1.0f - smooth(order[k].d, 120.0f, 220.0f));
            if (ta > 0.02f && top.x >= 0.0f && top.x <= W && top.y >= 0.0f && top.y <= H) tag[tags++] = Tag{ &c, top, ta };
        }
        ImVec4 taken[gt5ghost::kMost];
        int nt = 0;
        ImGui::PushFont(nullptr, floorf(b * 0.82f));
        for (int k = tags - 1; k >= 0; k--) {                          // the nearest first; one that would lie over another is left out
            const Gt5GhostCar& c = *tag[k].c;
            const float ta = tag[k].a;
            char name[64], gap[24] = "";
            cut_name(name, sizeof name, c.name[0] ? c.name : c.car, GS(180));
            if (c.gap_known) gap_text(gap, sizeof gap, c.gap_s);
            const ImVec2 ns = ImGui::CalcTextSize(name), gs = ImGui::CalcTextSize(gap);
            const float w = ns.x + (gap[0] ? GS(8) + gs.x : 0.0f), x = floorf(tag[k].top.x - w * 0.5f), y = floorf(tag[k].top.y - ns.y - GS(8));
            const ImVec4 r(x - GS(7), y - GS(3), x + w + GS(7), y + ns.y + GS(3));
            bool free_ = true;
            for (int i = 0; i < nt; i++) free_ = free_ && (r.z <= taken[i].x || r.x >= taken[i].z || r.w <= taken[i].y || r.y >= taken[i].w);
            if (!free_) continue;
            taken[nt++] = r;
            dl->AddRectFilled(ImVec2(r.x, r.y), ImVec2(r.z, r.w), IM_COL32(8, 10, 14, (int)(150.0f * ta)), GS(4));
            dl->AddText(ImVec2(x, y), colour(c.number, 1.15f, ta), name);
            if (gap[0]) dl->AddText(ImVec2(x + ns.x + GS(8), y), IM_COL32(232, 234, 240, (int)(255.0f * ta)), gap);
        }
        ImGui::PopFont();
    }

    // The table: who leads at the place where the player is; the player's own line has the lap clock.
    struct Row { const Gt5GhostCar* c; double gap; } row[gt5ghost::kMost + 1];
    int n = 0;
    bool all = true;
    for (int i = 0; i < g.cars; i++) { row[n++] = Row{ &g.car[i], g.car[i].gap_s }; all = all && g.car[i].gap_known; }
    row[n++] = Row{ nullptr, 0.0 };
    if (all) std::stable_sort(row, row + n, [](const Row& x, const Row& y) { return x.gap > y.gap; });
    const float px = floorf(b * 0.85f), lh = floorf(px * 1.5f), bw = GS(270), pad = GS(8);
    const ImVec2 p0(floorf(W * 0.025f), floorf(H * 0.36f)), p1(p0.x + bw, p0.y + pad * 2 + lh * n);
    dl->AddRectFilled(p0, p1, IM_COL32(8, 10, 14, 150), GS(6));
    ImGui::PushFont(nullptr, px);
    for (int i = 0; i < n; i++) {
        const float y = p0.y + pad + lh * i, ty = floorf(y + (lh - ImGui::GetTextLineHeight()) * 0.5f);
        const Gt5GhostCar* c = row[i].c;
        char pos[8], name[64] = "", right[24];
        snprintf(pos, sizeof pos, "%d", i + 1);
        if (!c) dl->AddRectFilled(ImVec2(p0.x, y), ImVec2(p1.x, y + lh), IM_COL32(255, 255, 255, 34));
        if (all) dl->AddText(ImVec2(p0.x + GS(10), ty), IM_COL32(150, 156, 172, 255), pos);
        if (c) dl->AddRectFilled(ImVec2(p0.x + GS(30), y + lh * 0.22f), ImVec2(p0.x + GS(34), y + lh * 0.78f), colour(c->number, 1.0f, 1.0f), GS(1));
        ImU32 col = IM_COL32(232, 234, 240, 255);
        if (!c) lap_text(right, sizeof right, g.lap_ms, 1);
        else if (c->gap_known) { gap_text(right, sizeof right, c->gap_s); col = c->gap_s > 0.0 ? IM_COL32(240, 150, 120, 255) : IM_COL32(110, 205, 130, 255); }
        else { lap_text(right, sizeof right, c->time_ms, 0); col = IM_COL32(150, 156, 172, 255); }
        const ImVec2 rs = ImGui::CalcTextSize(right);
        dl->AddText(ImVec2(floorf(p1.x - GS(10) - rs.x), ty), col, right);
        if (c) {
            cut_name(name, sizeof name, c->name[0] ? c->name : c->car, bw - GS(42) - GS(18) - rs.x);
            dl->AddText(ImVec2(p0.x + GS(42), ty), IM_COL32(232, 234, 240, 255), name);
        }
    }
    ImGui::PopFont();
}

}  // namespace gt5m
