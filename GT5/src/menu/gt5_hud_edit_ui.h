// gt5_hud_edit_ui.h - [hudlay] the race display as the player places it, on the menu's side (included by gt5_menu_ui.cpp
// after its own helpers, in namespace gt5m; UTF-8):
//   - the port's own pieces (pedals, lap time difference, radar, sector times, fuel per lap) where the layout puts them,
//     at its size and opacity, or left out (port_place, PortFade);
//   - sector times and fuel per lap (ui_build_laps), worked out from gt5_telemetry.cpp's lap distance, lap times and fuel;
//   - "Move HUD parts" (SUB_HUD): an outline over the picture for every piece, the picked one in red, and a small list beside it.
// GT5's own pieces are moved by gt5_hud.cpp when the race display updates; the outlines are where they will be (read off
// a 16:9 picture, so about): GT5's pause screen, which the menu opens in a race, may hide the display itself meanwhile.

extern "C" float ps3_display_aspect(void);
extern "C" uint32_t gt5_hud_pieces_reach(void);   // gt5_hud.cpp: the pieces of the game's this executable lets us reach

namespace {

// ---- the port's pieces as placed ----------------------------------------------------------------------------------

struct PortPlace { float dx = 0.0f, dy = 0.0f, k = 1.0f, alpha = 1.0f; bool hidden = false; };

// Window pixels a point of the game's 1080-high canvas is.
float hud_u() { return ImGui::GetIO().DisplaySize.y / 1080.0f; }

PortPlace port_place(const char* key)
{
    PortPlace p;
    const int i = gt5_hudlay_find(key);
    if (i < 0) return p;
    Gt5HudEdit e;
    gt5_hudlay_get(i, &e);
    p.dx = floorf((float)e.dx * hud_u());
    p.dy = floorf((float)e.dy * hud_u());
    p.k = (float)e.size / 100.0f;
    p.alpha = (float)e.opacity / 100.0f;
    p.hidden = e.hidden != 0;
    return p;
}

// What is drawn into dl while one of these is alive comes out at alpha times its own opacity.
struct PortFade {
    ImDrawList* dl;
    int from;
    float a;
    PortFade(ImDrawList* d, float alpha) : dl(d), from(d->VtxBuffer.Size), a(alpha) {}
    ~PortFade()
    {
        if (a >= 0.999f) return;
        for (int i = from; i < dl->VtxBuffer.Size; i++) {
            ImU32& c = dl->VtxBuffer[i].col;
            const float al = (float)((c >> IM_COL32_A_SHIFT) & 0xFF) * a;
            c = (c & ~IM_COL32_A_MASK) | ((ImU32)(al + 0.5f) << IM_COL32_A_SHIFT);
        }
    }
};

// The boxes the port's pieces take (window pixels), as they are drawn. pedals: bottom right; delta: top centre, under
// the lap time; drift: beside the mirror; sectors and fuel: bottom left, above GT5's digital row.
// Moved as far as the player likes, but kept on the picture.
ImRect kept_on(float x, float y, float w, float h, float W, float H)
{
    const ImVec2 a(floorf(clampf(x, 0.0f, fmaxf(0.0f, W - w))), floorf(clampf(y, 0.0f, fmaxf(0.0f, H - h))));
    return ImRect(a, ImVec2(a.x + w, a.y + h));
}
ImRect inputs_box(const PortPlace& p, float W, float H)
{
    // width and height not rounded (only the corner, in kept_on): with no layout, the box the pedals always had
    const float w = S(220) * p.k, h = S(52) * p.k, m = S(24);
    return kept_on(W - m - w + p.dx, H - m - h + p.dy, w, h, W, H);
}
float delta_px(const PortPlace& p) { return floorf(base_px() * 1.5f * p.k); }
ImRect delta_box(const PortPlace& p, float W, float H, const char* text)
{
    ImGui::PushFont(nullptr, delta_px(p));
    const ImVec2 ts = ImGui::CalcTextSize(text);
    ImGui::PopFont();
    const ImVec2 pd(S(14) * p.k, S(6) * p.k);
    return kept_on((W - ts.x) * 0.5f - pd.x + p.dx, H * 0.25f + p.dy, ts.x + pd.x * 2.0f, ts.y + pd.y * 2.0f, W, H);
}
// The drift display: beside the mirror, on the right, where it hides nothing of the road.
ImRect drift_box_at(const PortPlace& p, float W, float H)
{
    const float w = S(196) * p.k, h = S(89) * p.k + base_px() * (1.9f + 0.95f) * p.k + S(16) * p.k;
    return kept_on(W * 0.5f + H * 0.327f + p.dx, H * 0.058f + p.dy, w, h, W, H);
}
float laps_px(const PortPlace& p) { return floorf(base_px() * 1.05f * p.k); }
const char* const k_sectors_sample = "S1 0:00.00   S2 0:00.00   S3 0:00.00";
// low: the lower of the two lines at the left, just above GT5's digital row; the other one above it.
ImRect laps_box(const PortPlace& p, float W, float H, const char* sample, bool low)
{
    ImGui::PushFont(nullptr, laps_px(p));
    const ImVec2 ts = ImGui::CalcTextSize(sample);
    ImGui::PopFont();
    const ImVec2 pd(S(12) * p.k, S(6) * p.k);
    const float w = ts.x + pd.x * 2.0f, h = ts.y + pd.y * 2.0f;
    return kept_on(S(24) + p.dx, H * 0.84f - h - (low ? 0.0f : S(39)) + p.dy, w, h, W, H);
}

// The radar as the settings have it now (gt5_menu.cpp reads the same for drawing it).
RadarLook radar_look_now()
{
    RadarLook l;
    char b[32];
    gt5_setting_str("GT5_HUD_RADAR", b, sizeof b);
    l.near_only = !_stricmp(b, "near");
    const double r = gt5_setting_float("GT5_HUD_RADAR_RANGE", 20.0);
    l.range_m = r == r ? (float)(r < 10.0 ? 10.0 : r > 200.0 ? 200.0 : r) : 20.0f;
    gt5_setting_str("GT5_HUD_RADAR_POS", b, sizeof b);
    l.pos = !_stricmp(b, "right") ? 1 : !_stricmp(b, "bottom") ? 2 : !_stricmp(b, "top") ? 3 : !_stricmp(b, "custom") ? 4 : 0;
    const double x = gt5_setting_float("GT5_HUD_RADAR_X", -1.0), y = gt5_setting_float("GT5_HUD_RADAR_Y", -1.0);
    if (x >= 0.0 && y >= 0.0) l.pos = 4;
    l.x = x >= 0.0 ? (float)(x > 100.0 ? 100.0 : x) : 50.0f;
    l.y = y >= 0.0 ? (float)(y > 100.0 ? 100.0 : y) : 50.0f;
    const double z = gt5_setting_float("GT5_HUD_RADAR_SIZE", 100.0);
    l.size = z == z ? (float)(z < 50.0 ? 50.0 : z > 400.0 ? 400.0 : z) / 100.0f : 1.0f;
    return l;
}
// The radar's middle and radius with the layout's place and size on top (kept on the picture).
void radar_placed(const RadarLook& look, const PortPlace& p, float W, float H, ImVec2* c, float* R)
{
    *R = floorf(fminf(radar_radius(look.size) * p.k, fminf(W, H) * 0.5f));     // both sizes together: never larger than the picture
    ImVec2 m = radar_centre(W, H, radar_radius(look.size), look.pos, look.x, look.y);
    m.x = clampf(m.x + p.dx, *R, fmaxf(*R, W - *R));
    m.y = clampf(m.y + p.dy, *R, fmaxf(*R, H - *R));
    *c = m;
}

// ---- sector times and fuel per lap --------------------------------------------------------------------------------

// The lap is cut in three by distance: thirds of the last whole lap's length (one followed from the line to the line).
// A sector's time is when the car passed its end (between two updates: in proportion). Updates missed for longer than
// half a second (the menu, F7, a pause) leave that lap out.
struct LapWatch {
    int lap = -1;
    bool followed = false;       // this lap was watched from its start
    float len = 0.0f;            // the last whole lap's length, metres; 0 = none yet
    float prev_d = 0.0f;
    uint32_t prev_t = 0;
    double prev_host = 0.0;
    uint32_t split[3] = {}, last[3] = {}, best[3] = {};
    int have = 0, last_have = 0;
    double done_at = -10.0;      // host time the last whole lap ended (its sectors stay lit a moment)
    uint32_t seq = 0;            // the update last looked at (the menu draws more often than the game updates)
    // fuel
    float fuel_start = -1.0f;    // at the start of this lap (watched), -1 = not known
    float per_lap = 0.0f;        // what the last whole lap took (parts of the tank), 0 = not known
};
LapWatch g_lw;

void lap_watch(const Gt5CarState& st)
{
    LapWatch& w = g_lw;
    if (!(st.valid & GT5T_LAP)) { w = LapWatch(); return; }
    if (st.seq == w.seq && w.prev_host > 0.0) return;
    w.seq = st.seq;
    const bool dist = (st.valid & GT5T_DISTANCE) != 0;
    const bool gap = w.prev_host > 0.0 && st.host_time - w.prev_host > 0.5;
    const bool fuel = (st.valid & GT5T_FUEL) && st.fuel_capacity > 0.0f;
    // The same lap number with its clock gone back: the race was started again, or it is another race that began at
    // the lap the last one was left at (as gt5_telemetry.cpp's derive tells a new drive). Nothing of the last one
    // counts: not its lap length (the sectors' marks), its best sectors or its fuel per lap.
    if (w.lap >= 0 && st.lap == w.lap && st.lap_time_ms + 1000 < w.prev_t) w.lap = -1;
    if (st.lap != w.lap) {
        const bool next = w.lap > 0 && st.lap == w.lap + 1 && w.followed && !gap;
        if (next && w.prev_d > 50.0f) {
            w.len = w.prev_d;
            // the lap's time: the game's last lap when it is there already, else the clock a moment ago
            uint32_t total = st.last_lap_ms;
            if (!total || total + 250 < w.prev_t || total > w.prev_t + 250) total = w.prev_t;
            if (w.have == 2 && total > w.split[0] + w.split[1]) {
                w.split[2] = total - w.split[0] - w.split[1];
                w.have = 3;
            }
            if (w.have == 3) {
                for (int i = 0; i < 3; i++) {
                    w.last[i] = w.split[i];
                    if (!w.best[i] || w.split[i] < w.best[i]) w.best[i] = w.split[i];
                }
                w.last_have = 3;
                w.done_at = st.host_time;
            }
            if (fuel && w.fuel_start >= 0.0f && w.fuel_start - st.fuel > 0.0f)
                w.per_lap = (w.fuel_start - st.fuel) / st.fuel_capacity;
        }
        if (st.lap < w.lap || w.lap < 0) {   // a restart, another race: nothing of the last one counts
            w.len = 0.0f; w.last_have = 0; w.per_lap = 0.0f;
            memset(w.best, 0, sizeof w.best);
        }
        w.lap = st.lap;
        w.followed = w.lap > 0 && !gap && dist && st.lap_distance_m < 50.0f;
        w.have = 0;
        w.fuel_start = fuel && w.followed ? st.fuel : -1.0f;
    } else if (gap || !dist) {
        w.followed = false;      // part of this lap went unseen
    } else if (w.followed && w.len > 0.0f && w.have < 2) {
        const float mark = w.len * (float)(w.have + 1) / 3.0f, d = st.lap_distance_m;
        if (w.prev_d < mark && d >= mark && d > w.prev_d && st.lap_time_ms >= w.prev_t) {
            const float f = (mark - w.prev_d) / (d - w.prev_d);
            const uint32_t at = w.prev_t + (uint32_t)((float)(st.lap_time_ms - w.prev_t) * f);
            const uint32_t before = w.have ? w.split[0] : 0;
            w.split[w.have++] = at > before ? at - before : 0;
        }
    }
    w.prev_d = dist ? st.lap_distance_m : 0.0f;
    w.prev_t = st.lap_time_ms;
    w.prev_host = st.host_time;
}

void sector_text(uint32_t ms, char* out, size_t cap)
{
    if (!ms) { snprintf(out, cap, "--.--"); return; }
    const unsigned cs = (ms + 5) / 10, s = cs / 100;
    if (s >= 60) snprintf(out, cap, "%u:%02u.%02u", s / 60, s % 60, cs % 100);
    else snprintf(out, cap, "%u.%02u", s, cs % 100);
}

}  // namespace

// [drift] For gt5_drift_ui.cpp: the box, and its size and opacity. False: it is left out.
ImRect drift_box(float W, float H) { return drift_box_at(port_place("drift"), W, H); }
bool drift_placed(float* k, float* alpha)
{
    const PortPlace p = port_place("drift");
    *k = p.k;
    *alpha = p.alpha;
    return !p.hidden;
}

// [hudlay] Sector times (bottom left) and fuel per lap (bottom left), while the player drives; GT5_HUD_SECTORS,
// GT5_HUD_FUEL. The lap's numbers are followed whenever either is on.
void ui_build_laps(bool sectors, bool fuel)
{
    Gt5CarState st;
    if (!gt5_car_state_read(&st)) return;
    lap_watch(st);
    const ImGuiIO& io = ImGui::GetIO();
    const float W = io.DisplaySize.x, H = io.DisplaySize.y;
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    const LapWatch& w = g_lw;
    if (sectors && (st.valid & GT5T_LAP)) {
        const PortPlace p = port_place("splits");
        if (!p.hidden) {
            PortFade fade(dl, p.alpha);
            const ImRect r = laps_box(p, W, H, k_sectors_sample, false);
            dl->AddRectFilled(r.Min, r.Max, IM_COL32(8, 10, 14, 165), S(6) * p.k);
            ImGui::PushFont(nullptr, laps_px(p));
            float x = r.Min.x + S(12) * p.k;
            const float y = r.Min.y + S(6) * p.k;
            // the last whole lap's in colour for five seconds after the line
            const bool just = w.have == 0 && w.last_have == 3 && st.host_time - w.done_at < 5.0;
            for (int i = 0; i < 3; i++) {
                // this lap's when passed; else the last lap's, dim; before any whole lap: dashes
                const bool now = i < w.have || just;
                const uint32_t ms = i < w.have ? w.split[i] : w.last_have ? w.last[i] : 0;
                char t[24], cell[32];
                sector_text(ms, t, sizeof t);
                snprintf(cell, sizeof cell, "S%d %s", i + 1, t);
                const ImVec4 col = !now ? kDim : (w.best[i] && ms <= w.best[i]) || !w.best[i] ? kLive : kNext;
                dl->AddText(ImVec2(x, y), ImGui::GetColorU32(col), cell);
                x += ImGui::CalcTextSize("S1 0:00.00   ").x;
            }
            ImGui::PopFont();
        }
    }
    if (fuel && (st.valid & GT5T_FUEL) && st.fuel_capacity > 0.0f) {
        const PortPlace p = port_place("fuelinfo");
        if (!p.hidden) {
            PortFade fade(dl, p.alpha);
            const float left = st.fuel / st.fuel_capacity;
            char line[128];
            int n = snprintf(line, sizeof line, T("Fuel %.0f %%", "燃油 %.0f%%"), left * 100.0f);
            if (w.per_lap > 0.0f && n > 0 && n < (int)sizeof line) {
                n += snprintf(line + n, sizeof line - (size_t)n, "   ");
                n += snprintf(line + n, sizeof line - (size_t)n, T("%.1f %% a lap", "每圈 %.1f%%"), w.per_lap * 100.0f);
                n += snprintf(line + n, sizeof line - (size_t)n, "   ");
                snprintf(line + n, sizeof line - (size_t)n, T("about %d laps", "约 %d 圈"), (int)floorf(left / w.per_lap));
            }
            const ImRect r = laps_box(p, W, H, line, true);
            dl->AddRectFilled(r.Min, r.Max, IM_COL32(8, 10, 14, 165), S(6) * p.k);
            ImGui::PushFont(nullptr, laps_px(p));
            dl->AddText(ImVec2(r.Min.x + S(12) * p.k, r.Min.y + S(6) * p.k), ImGui::GetColorU32(left < 0.1f ? kNext : kText), line);
            ImGui::PopFont();
        }
    }
}

namespace {

// ---- Move HUD parts -------------------------------------------------------------------------------------------

struct HudEditor {
    int sel = 0;
    bool moving = false;         // the arrows move the piece (the Move button pressed)
    float carry_x = 0.0f, carry_y = 0.0f;
    double held_since = 0.0;
    bool dragging = false;
    ImVec2 drag_from;
    int drag_dx = 0, drag_dy = 0;
    bool left = false;           // the list is at the left
    ListView view;
};
HudEditor g_he;

// The pieces' names in the menu's language (gt5_hud_layout.cpp has them in English, for the logs and the files).
const char* piece_label(int i)
{
    struct N { const char* key; const char* en; const char* zh; };
    static const N k[] = {
        { "position", "Position and lap", "名次和圈数" },
        { "times", "Race and lap times", "比赛和单圈时间" },
        { "drivers", "Driver list", "车手列表" },
        { "laptime", "Centre lap time", "中间的单圈时间" },
        { "map", "Track map", "赛道地图" },
        { "dials", "Round dials", "圆形仪表" },
        { "row", "Digital row", "整排数字显示" },
        { "tyres", "Tyres", "轮胎" },
        { "fuel", "Fuel", "燃油" },
        { "pedals", "Digital pedals", "数字显示的踏板" },
        { "speed", "Speed", "车速" },
        { "gear", "Gear and warnings", "挡位和警示灯" },
        { "revs", "Digital rev counter", "数字显示的转速表" },
        { "boost", "Boost", "增压" },
        { "gbar", "G bar", "G 值条" },
        { "messages", "Wrong-way sign", "逆行提示" },
        { "radar", "Radar", "雷达" },
        { "inputs", "Pedals and steering", "踏板和转向" },
        { "lapdiff", "Lap time difference", "圈速差" },
        { "drift", "Drift score", "漂移得分" },
        { "splits", "Sector times", "分段时间" },
        { "fuelinfo", "Fuel per lap", "每圈油耗" },
    };
    const Gt5HudPieceInfo* in = gt5_hudlay_info(i);
    if (!in) return "";
    for (const N& x : k) if (!strcmp(x.key, in->key)) return T(x.en, x.zh);
    return in->label;
}

// Can this piece change here? GT5's own: when gt5_hud.cpp found the race display; the port's own: always.
bool piece_ok(int i)
{
    const Gt5HudPieceInfo* in = gt5_hudlay_info(i);
    return in && (in->kind == GT5_HUDP_PORT || ((gt5_hud_found() & 4) && i < 32 && ((gt5_hud_pieces_reach() >> i) & 1)));
}
bool piece_sizes(int i)
{
    const Gt5HudPieceInfo* in = gt5_hudlay_info(i);
    return in && (in->kind == GT5_HUDP_PORT || (gt5_hud_found() & 8));
}

// GT5_HUD_WIDE's push toward the edges for a piece of the game's (window pixels): -1 left, +1 right, 0 none.
int wide_side(const char* key)
{
    static const char* const left[] = { "position", "map", "tyres", "fuel", "pedals", "speed" };
    static const char* const right[] = { "times", "gear", "revs", "boost" };
    for (const char* k : left) if (!strcmp(k, key)) return -1;
    for (const char* k : right) if (!strcmp(k, key)) return 1;
    return 0;
}
float wide_shift()
{
    if (!ps3_display_wide()) return 0.0f;
    const int pc = gt5_setting_is("GT5_HUD_WIDE", "1") ? 100 : gt5_setting_is("GT5_HUD_WIDE", "half") ? 50 : 0;
    const float beyond = floorf((1080.0f * ps3_display_aspect() - 1920.0f) * 0.5f);
    return beyond > 0.0f ? floorf(beyond * (float)pc / 100.0f) : 0.0f;
}

// A piece of the game's: the one it sits in (the times for the list of drivers, the digital row for its parts), or -1.
int parent_piece(const Gt5HudPieceInfo* in)
{
    if (!in->child[0]) return -1;
    for (int j = 0; j < gt5_hudlay_count(); j++) {
        const Gt5HudPieceInfo* o = gt5_hudlay_info(j);
        if (o->kind == GT5_HUDP_GAME && !o->child[0] && !strcmp(o->widget, in->widget)) return j;
    }
    return -1;
}

// Canvas box (points) through one piece's place and size: scaled about its point, then moved.
void through(const Gt5HudPieceInfo* in, const Gt5HudEdit& e, float side_shift, float b[4])
{
    const float ax = in->x0 + in->ax * (float)(in->x1 - in->x0), ay = in->y0 + in->ay * (float)(in->y1 - in->y0);
    const float k = (float)e.size / 100.0f;
    for (int c = 0; c < 4; c += 2) {
        b[c] = ax + (b[c] - ax) * k + (float)e.dx + side_shift;
        b[c + 1] = ay + (b[c + 1] - ay) * k + (float)e.dy;
    }
}

// Where piece i is drawn now, in window pixels; false when that isn't known (no box read for it).
bool piece_box(int i, ImRect* out)
{
    const Gt5HudPieceInfo* in = gt5_hudlay_info(i);
    if (!in) return false;
    const ImGuiIO& io = ImGui::GetIO();
    const float W = io.DisplaySize.x, H = io.DisplaySize.y;
    if (in->kind == GT5_HUDP_PORT) {
        const PortPlace p = port_place(in->key);
        if (!strcmp(in->key, "inputs")) *out = inputs_box(p, W, H);
        else if (!strcmp(in->key, "drift")) *out = drift_box_at(p, W, H);
        else if (!strcmp(in->key, "lapdiff")) *out = delta_box(p, W, H, "+0.00");
        else if (!strcmp(in->key, "splits")) *out = laps_box(p, W, H, k_sectors_sample, false);
        else if (!strcmp(in->key, "fuelinfo")) *out = laps_box(p, W, H, "Fuel 100 %   9.9 % a lap   about 99 laps", true);
        else if (!strcmp(in->key, "radar")) {
            ImVec2 c; float R;
            radar_placed(radar_look_now(), p, W, H, &c, &R);
            *out = ImRect(ImVec2(c.x - R, c.y - R), ImVec2(c.x + R, c.y + R));
        } else return false;
        return true;
    }
    if (in->x1 <= in->x0) return false;
    float b[4] = { (float)in->x0, (float)in->y0, (float)in->x1, (float)in->y1 };
    Gt5HudEdit e;
    gt5_hudlay_get(i, &e);
    const float shift = wide_shift();
    const int up = parent_piece(in);
    through(in, e, in->child[0] ? 0.0f : shift * (float)wide_side(in->key), b);
    if (up >= 0) {
        Gt5HudEdit pe;
        gt5_hudlay_get(up, &pe);
        // the row's parts go to the edges themselves; the list of drivers with the times
        const float s = !strcmp(in->key, "drivers") ? shift : shift * (float)wide_side(in->key);
        through(gt5_hudlay_info(up), pe, 0.0f, b);
        b[0] += s; b[2] += s;
    }
    const float u = H / 1080.0f;
    *out = ImRect(ImVec2(W * 0.5f + (b[0] - 960.0f) * u, b[1] * u), ImVec2(W * 0.5f + (b[2] - 960.0f) * u, b[3] * u));
    return true;
}

void edit_put(int i, Gt5HudEdit e)
{
    gt5_hudlay_edit(i, &e);
}

// The outlines over the picture: every piece with a known box, the picked one in red and named.
void hud_outlines()
{
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    const float t1 = fmaxf(S(1.0f), 1.0f), t2 = fmaxf(S(2.5f), 2.0f);
    for (int pass = 0; pass < 2; pass++)
        for (int i = 0; i < gt5_hudlay_count(); i++) {
            if ((i == g_he.sel) != (pass == 1)) continue;
            ImRect r;
            if (!piece_ok(i) || !piece_box(i, &r)) continue;
            Gt5HudEdit e;
            gt5_hudlay_get(i, &e);
            const bool sel = i == g_he.sel;
            const ImU32 col = sel ? ImGui::GetColorU32(kAccentHot) : IM_COL32(255, 255, 255, e.hidden ? 50 : 110);
            if (sel) dl->AddRectFilled(r.Min, r.Max, IM_COL32(214, 32, 40, 40), S(4));
            dl->AddRect(r.Min, r.Max, col, S(4), sel ? t2 : t1);
            if (!sel && !e.hidden) continue;
            char name[96];
            snprintf(name, sizeof name, "%s%s", piece_label(i), e.hidden ? T(" (hidden)", "（已隐藏）") : "");
            ImGui::PushFont(nullptr, M(27));
            const ImVec2 ts = ImGui::CalcTextSize(name);
            const float in = M(12), up = M(6);
            ImVec2 at(fmaxf(r.Min.x, 0.0f) + in, r.Min.y - ts.y - up * 2.0f);
            if (at.y < up * 2.0f) at.y = r.Max.y + up * 2.0f;
            dl->AddRectFilled(ImVec2(at.x - in, at.y - up), ImVec2(at.x + ts.x + in, at.y + ts.y + up), IM_COL32(10, 11, 15, 230), M(6));
            dl->AddText(at, sel ? ImGui::GetColorU32(kText) : IM_COL32(255, 255, 255, 160), name);
            ImGui::PopFont();
        }
}

// The arrows and the d-pad (after Enter on Position), the right stick (always): the picked piece moves; L2/R2 or Shift faster.
void hud_keys_move(const PadEdges& pad)
{
    if (!piece_ok(g_he.sel)) return;
    const ImGuiIO& io = ImGui::GetIO();
    const bool fast = pad.fast || io.KeyShift;
    int tap_x = 0, tap_y = 0;
    float vx = 0.0f, vy = 0.0f;
    if (g_he.moving) {
        struct K { ImGuiKey a, b; int dx, dy; } keys[] = {
            { ImGuiKey_LeftArrow, ImGuiKey_GamepadDpadLeft, -1, 0 }, { ImGuiKey_RightArrow, ImGuiKey_GamepadDpadRight, 1, 0 },
            { ImGuiKey_UpArrow, ImGuiKey_GamepadDpadUp, 0, -1 }, { ImGuiKey_DownArrow, ImGuiKey_GamepadDpadDown, 0, 1 } };
        for (const K& k : keys) {
            if (ImGui::IsKeyPressed(k.a, false) || ImGui::IsKeyPressed(k.b, false)) { tap_x += k.dx; tap_y += k.dy; g_he.held_since = now_s(); }
            if ((ImGui::IsKeyDown(k.a) || ImGui::IsKeyDown(k.b)) && now_s() - g_he.held_since > 0.3) { vx += (float)k.dx; vy += (float)k.dy; }
        }
    }
    vx += pad.rx;
    vy += pad.ry;
    if (!tap_x && !tap_y && vx == 0.0f && vy == 0.0f) return;
    const float speed = fast ? 900.0f : 220.0f;   // points a second
    g_he.carry_x += vx * speed * io.DeltaTime;
    g_he.carry_y += vy * speed * io.DeltaTime;
    const int mx = (int)g_he.carry_x, my = (int)g_he.carry_y;
    g_he.carry_x -= (float)mx;
    g_he.carry_y -= (float)my;
    Gt5HudEdit e;
    gt5_hudlay_get(g_he.sel, &e);
    const int step = fast ? 10 : 1;
    e.dx += tap_x * step + mx;
    e.dy += tap_y * step + my;
    edit_put(g_he.sel, e);
}

// The mouse over the picture (not over the panel): a click picks the piece under it and drags it; the wheel sizes it.
void hud_mouse(const ImRect& panel)
{
    const ImGuiIO& io = ImGui::GetIO();
    if (g_he.dragging) {
        if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) { g_he.dragging = false; return; }
        Gt5HudEdit e;
        gt5_hudlay_get(g_he.sel, &e);
        const float u = hud_u();
        const int dx = g_he.drag_dx + (int)floorf((io.MousePos.x - g_he.drag_from.x) / u + 0.5f);
        const int dy = g_he.drag_dy + (int)floorf((io.MousePos.y - g_he.drag_from.y) / u + 0.5f);
        if (dx != e.dx || dy != e.dy) { e.dx = dx; e.dy = dy; edit_put(g_he.sel, e); }
        return;
    }
    if (ui.keyboard_last || panel.Contains(io.MousePos)) return;
    // the piece under the pointer: the picked one first, else the smallest box
    int under = -1;
    float area = 1e30f;
    for (int i = 0; i < gt5_hudlay_count(); i++) {
        ImRect r;
        if (!piece_ok(i) || !piece_box(i, &r) || !r.Contains(io.MousePos)) continue;
        const float a = r.GetWidth() * r.GetHeight() * (i == g_he.sel ? 0.0f : 1.0f);
        if (a < area) { area = a; under = i; }
    }
    if (under < 0) return;
    if (io.MouseWheel != 0.0f && piece_sizes(under)) {
        Gt5HudEdit e;
        gt5_hudlay_get(under, &e);
        g_he.sel = under;
        e.size += io.MouseWheel > 0.0f ? 5 : -5;
        edit_put(under, e);
    }
    if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
        g_he.sel = under;
        Gt5HudEdit e;
        gt5_hudlay_get(under, &e);
        g_he.dragging = true;
        g_he.drag_from = io.MousePos;
        g_he.drag_dx = e.dx;
        g_he.drag_dy = e.dy;
        ui.keyboard_last = false;
    }
}

// The screen itself (ui_build draws it in the menu's place while ui.sub == SUB_HUD): a small list at the side away from the picked
// piece. A piece is picked in its first line, with L1/R1 or by clicking it; it moves with the right stick, with the mouse, or with
// the arrows after Enter on Position; the mouse wheel over it changes its size.
void hud_edit_screen(const PadEdges& pad, const Keys& k)
{
    ImGuiIO& io = ImGui::GetIO();
    const float W = io.DisplaySize.x, H = io.DisplaySize.y;
    const int n = gt5_hudlay_count();
    if (g_he.sel < 0 || g_he.sel >= n) g_he.sel = 0;
    const auto turn = [&](int dir) { for (int j = 0; j < n; j++) { g_he.sel = (g_he.sel + dir + n) % n; if (piece_ok(g_he.sel)) break; } };
    if (!piece_ok(g_he.sel)) turn(1);
    const bool was_moving = g_he.moving;
    if (was_moving && (k.enter || k.back)) g_he.moving = false;
    else if (k.back) { ui.sub = SUB_NONE; g_he.dragging = false; return; }
    if (k.tab) { g_he.moving = false; turn(k.tab); }

    enum { L_PIECE, L_PLACE, L_SIZE, L_OPACITY, L_SHOWN, L_RESET, L_RESET_ALL };
    const int i = g_he.sel;
    Gt5HudEdit e;
    gt5_hudlay_get(i, &e);
    std::vector<Line> lines;
    const auto line = [&](int id, const char* name, const std::string& value, bool arrows, bool opens) {
        Line l;
        l.id = id; l.name = name; l.value = value; l.arrows = arrows; l.opens = opens;
        lines.push_back(l);
    };
    char b[64];
    line(L_PIECE, T("Piece", "部件"), piece_label(i), true, false);
    snprintf(b, sizeof b, "%d, %d", e.dx, e.dy);
    line(L_PLACE, T("Position", "位置"), b, false, true);
    lines.back().waiting = g_he.moving;
    if (piece_sizes(i)) {
        snprintf(b, sizeof b, "%d %%", e.size);
        line(L_SIZE, T("Size", "大小"), b, true, false);
        snprintf(b, sizeof b, "%d %%", e.opacity);
        line(L_OPACITY, T("Opacity", "不透明度"), b, true, false);
        line(L_SHOWN, T("Shown", "显示"), e.hidden ? T("Off", "关") : T("On", "开"), true, false);
    }
    line(L_RESET, T("Reset", "重置"), "", false, true);
    line(L_RESET_ALL, T("Reset all", "全部重置"), "", false, true);

    ImRect sel_box;
    const bool on_left = !piece_box(i, &sel_box) || sel_box.GetCenter().x > W * 0.5f;
    if (!g_he.dragging) g_he.left = on_left;
    g_he.view.row = M(64);
    const float w = floorf(fminf(M(820), W * 0.6f)), h = floorf(M(24) + M(64) * (float)lines.size() + M(84)), m = M(32);
    const float x0 = floorf(g_he.left ? m : W - m - w), y0 = floorf((H - h) * 0.5f);
    const ImRect panel(ImVec2(x0, y0), ImVec2(x0 + w, y0 + h));
    hud_outlines();
    hud_keys_move(pad);
    hud_mouse(panel);

    ImDrawList* const dl = sheet("##hudedit", panel);
    dl->AddRectFilled(panel.Min, panel.Max, kPanel, M(8));
    rect_out(ui.tv.panel, panel.Min, panel.Max);
    const ImRect box(ImVec2(x0, y0 + M(24)), ImVec2(x0 + w, y0 + h - M(84)));
    rect_out(ui.tv.page, box.Min, box.Max);
    const Press p = lead(dl, box, lines, &g_he.view, k, was_moving || g_he.dragging);
    if (p.line >= 0) {
        const int id = lines[(size_t)p.line].id, by = p.dir * (pad.fast || io.KeyShift || k.held > 1.6f ? 20 : 5);
        gt5_hudlay_get(i, &e);
        if (id == L_PIECE && p.dir) turn(p.dir);
        else if (id == L_PLACE && p.enter) g_he.moving = true;
        else if (id == L_SIZE && p.dir) { e.size = (int)clampf((float)(e.size + by), 25.0f, 300.0f); edit_put(i, e); }
        else if (id == L_OPACITY && p.dir) { e.opacity = (int)clampf((float)(e.opacity + by), 0.0f, 100.0f); edit_put(i, e); }
        else if (id == L_SHOWN && p.dir) { e.hidden = !e.hidden; edit_put(i, e); }
        else if (id == L_RESET && p.enter) gt5_hudlay_reset(i);
        else if (id == L_RESET_ALL && p.enter) gt5_hudlay_reset(-1);
    }
    const Hint hint[] = { { CAP_TAB_L, CAP_TAB_R, T("Piece", "部件") }, { CAP_STICK, CAP_NONE, T("Move", "移动") },
                          { CAP_BACK, CAP_NONE, g_he.moving ? T("Done", "完成") : T("Back", "返回") } };
    const Cap c = hints_draw(dl, hint, 3, x0 + M(kLeft), x0 + w - M(24), y0 + h - M(46));
    if (c == CAP_TAB_L || c == CAP_TAB_R) turn(c == CAP_TAB_R ? 1 : -1);
    if (c == CAP_BACK) { if (g_he.moving) g_he.moving = false; else ui.sub = SUB_NONE; }
    ImGui::End();
}

}  // namespace
