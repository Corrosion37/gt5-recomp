// gt5_hud_edit_ui.h - [hudlay] the race display as the player places it, on the menu's side (included by gt5_menu_ui.cpp
// after its own helpers, in namespace gt5m; UTF-8):
//   - the port's own pieces (pedals, lap time difference, radar, sector times, fuel per lap) where the layout puts them,
//     at its size and opacity, or left out (port_place, PortFade);
//   - sector times and fuel per lap (ui_build_laps), worked out from gt5_telemetry.cpp's lap distance, lap times and fuel;
//   - the Game page's two rows (the theme, "your own places") and the "Race display" screen (SUB_HUD): a small panel at
//     one side, an outline over the picture for every piece, the picked one in red. Pick a piece (the list, L1/R1, or
//     a click on its outline), move it (the Move button then the arrows or the d-pad, the right stick, or dragging it
//     with the mouse), size it (the row, or the mouse wheel over it), fade it, hide it, put it back; pick a theme or
//     save what is on screen as a theme of your own (GT5\hud\My theme N.txt).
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
// where the mirror is; sectors: top left, under GT5's position and lap; fuel: bottom left, above GT5's digital row.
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
    return kept_on((W - ts.x) * 0.5f - pd.x + p.dx, H * 0.2f + p.dy, ts.x + pd.x * 2.0f, ts.y + pd.y * 2.0f, W, H);
}
float laps_px(const PortPlace& p) { return floorf(base_px() * 1.05f * p.k); }
const char* const k_sectors_sample = "S1 0:00.00   S2 0:00.00   S3 0:00.00";
ImRect laps_box(const PortPlace& p, float W, float H, const char* sample, bool bottom)
{
    ImGui::PushFont(nullptr, laps_px(p));
    const ImVec2 ts = ImGui::CalcTextSize(sample);
    ImGui::PopFont();
    const ImVec2 pd(S(12) * p.k, S(6) * p.k);
    const float w = ts.x + pd.x * 2.0f, h = ts.y + pd.y * 2.0f;
    return kept_on(S(24) + p.dx, (bottom ? H * 0.84f - h : H * 0.2f) + p.dy, w, h, W, H);
}

// The radar as the settings have it now (gt5_menu.cpp reads the same for drawing it).
RadarLook radar_look_now()
{
    RadarLook l;
    char b[32];
    gt5_setting_str("GT5_HUD_RADAR", b, sizeof b);
    l.near_only = !_stricmp(b, "near");
    const double r = gt5_setting_float("GT5_HUD_RADAR_RANGE", 30.0);
    l.range_m = r == r ? (float)(r < 10.0 ? 10.0 : r > 200.0 ? 200.0 : r) : 30.0f;
    gt5_setting_str("GT5_HUD_RADAR_POS", b, sizeof b);
    l.pos = !_stricmp(b, "right") ? 1 : !_stricmp(b, "bottom") ? 2 : !_stricmp(b, "top") ? 3 : !_stricmp(b, "custom") ? 4 : 0;
    const double x = gt5_setting_float("GT5_HUD_RADAR_X", -1.0), y = gt5_setting_float("GT5_HUD_RADAR_Y", -1.0);
    if (x >= 0.0 && y >= 0.0) l.pos = 4;
    l.x = x >= 0.0 ? (float)(x > 100.0 ? 100.0 : x) : 50.0f;
    l.y = y >= 0.0 ? (float)(y > 100.0 ? 100.0 : y) : 50.0f;
    const double z = gt5_setting_float("GT5_HUD_RADAR_SIZE", 100.0);
    l.size = z == z ? (float)(z < 50.0 ? 50.0 : z > 200.0 ? 200.0 : z) / 100.0f : 1.0f;
    return l;
}
// The radar's middle and radius with the layout's place and size on top (kept on the picture).
void radar_placed(const RadarLook& look, const PortPlace& p, float W, float H, ImVec2* c, float* R)
{
    *R = floorf(radar_radius(look.size) * p.k);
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

// [hudlay] Sector times (top left) and fuel per lap (bottom left), while the player drives; GT5_HUD_SECTORS,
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
        const PortPlace p = port_place("sectors");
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

// ---- the theme list ---------------------------------------------------------------------------------------------

// The folder is read again at most every two seconds (the Game page asks every frame).
int themes_now(bool again = false)
{
    static double at = -10.0;
    static int n = 0;
    const double t = now_s();
    if (again || t - at > 2.0) { n = gt5_hudlay_theme_count(); at = t; }
    return n;
}
// The built-in themes' names in the menu's language; a file's is its name.
const char* theme_label(int i, void*)
{
    const char* id = gt5_hudlay_theme_id(i);
    if (!strcmp(id, "gt5")) return "GT5";
    if (!strcmp(id, "clean")) return T("Clean", "简洁");
    if (!strcmp(id, "corner")) return T("Corner meter", "仪表在角落");
    if (!strcmp(id, "photo")) return T("Photo", "拍照");
    if (!strcmp(id, "widecentre")) return T("Wide centre", "宽屏居中");
    return gt5_hudlay_theme_name(i);
}
bool theme_ok(int, void*) { return true; }

int theme_box(float width, bool* focused, bool* hovered)
{
    const int n = themes_now(), cur = gt5_hudlay_theme_current();
    char stored[64];
    gt5_setting_str("GT5_HUD_THEME", stored, sizeof stored);
    const char* preview = cur >= 0 ? theme_label(cur, nullptr) : stored;   // a file that is gone: its name
    const int pick = choice_box(preview, n, cur, theme_label, theme_ok, nullptr, focused, hovered, width);
    if (pick >= 0 && pick != cur) {
        const char* id = gt5_hudlay_theme_id(pick);
        gt5_setting_set("GT5_HUD_THEME", !strcmp(id, "gt5") ? "" : id);
        changed();
    }
    return pick;
}

// The Game page's two rows (setting_row calls them for their keys).
bool hudlay_theme_row(float width, bool* focused, bool* hovered)
{
    theme_box(width, focused, hovered);
    return true;
}
bool hudlay_layout_row(float width, bool* focused, bool* hovered)
{
    int own = 0;
    for (int i = 0; i < gt5_hudlay_count(); i++) own += gt5_hudlay_own(i) ? 1 : 0;
    char text[96];
    if (own) snprintf(text, sizeof text, T("Change...   (%d pieces of your own)", "更改...   （%d 个自定义部件）"), own);
    else snprintf(text, sizeof text, "%s", T("Change...", "更改..."));
    if (value_button(text, width)) {
        ui.sub = SUB_HUD;
        ui.focus_content = true;
        themes_now(true);
    }
    *focused = ImGui::IsItemFocused();
    *hovered = ImGui::IsItemHovered();
    return true;
}

// ---- the Race display screen ------------------------------------------------------------------------------------

struct HudEditor {
    int sel = 0;
    bool moving = false;         // the arrows move the piece (the Move button pressed)
    float carry_x = 0.0f, carry_y = 0.0f;
    double held_since = 0.0;
    bool dragging = false;
    ImVec2 drag_from;
    int drag_dx = 0, drag_dy = 0;
    char said[200] = "";
    double said_until = 0.0;
};
HudEditor g_he;

// The pieces' names in the menu's language (gt5_hud_layout.cpp has them in English, for the logs and the files).
const char* piece_label(int i, void*)
{
    struct N { const char* key; const char* en; const char* zh; };
    static const N k[] = {
        { "position", "Position and lap", "名次和圈数" },
        { "times", "Race and lap times", "比赛和单圈时间" },
        { "drivers", "List of drivers", "车手列表" },
        { "laptime", "Lap time in the middle", "中间的单圈时间" },
        { "map", "Course map", "赛道地图" },
        { "dials", "Round dials", "圆形仪表" },
        { "row", "Digital row, all of it", "整排数字显示" },
        { "tyres", "Tyres", "轮胎" },
        { "fuel", "Fuel", "燃油" },
        { "pedals", "Pedals in the row", "数字显示中的踏板" },
        { "speed", "Speed", "车速" },
        { "gear", "Gear and warning lights", "挡位和警示灯" },
        { "revs", "Rev counter in the row", "数字显示中的转速表" },
        { "boost", "Boost", "增压" },
        { "gbar", "G bar", "G 值条" },
        { "messages", "Wrong-way sign", "逆行提示" },
        { "radar", "Radar", "雷达" },
        { "inputs", "Pedals and steering", "踏板和转向" },
        { "delta", "Lap time difference", "圈速差" },
        { "sectors", "Sector times", "分段时间" },
        { "fuelinfo", "Fuel per lap", "每圈油耗" },
    };
    const Gt5HudPieceInfo* in = gt5_hudlay_info(i);
    if (!in) return "";
    for (const N& x : k) if (!strcmp(x.key, in->key)) return T(x.en, x.zh);
    return in->label;
}

// Can this piece change here? GT5's own: when gt5_hud.cpp found the race display; the port's own: always.
bool piece_ok(int i, void*)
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
        else if (!strcmp(in->key, "delta")) *out = delta_box(p, W, H, "+0.00");
        else if (!strcmp(in->key, "sectors")) *out = laps_box(p, W, H, k_sectors_sample, false);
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

void hud_say(const char* text)
{
    snprintf(g_he.said, sizeof g_he.said, "%s", text);
    g_he.said_until = now_s() + 5.0;
}

void edit_put(int i, Gt5HudEdit e)
{
    gt5_hudlay_edit(i, &e);
    changed();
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
            if (!piece_ok(i, nullptr) || !piece_box(i, &r)) continue;
            Gt5HudEdit e;
            gt5_hudlay_get(i, &e);
            const bool sel = i == g_he.sel;
            const ImU32 col = sel ? ImGui::GetColorU32(kAccentHot) : IM_COL32(255, 255, 255, e.hidden ? 50 : 110);
            if (sel) dl->AddRectFilled(r.Min, r.Max, IM_COL32(214, 32, 40, 40), S(4));
            dl->AddRect(r.Min, r.Max, col, S(4), sel ? t2 : t1);
            if (!sel && !e.hidden) continue;
            char name[96];
            snprintf(name, sizeof name, "%s%s", piece_label(i, nullptr), e.hidden ? T(" (hidden)", "（已隐藏）") : "");
            ImGui::PushFont(nullptr, small_px());
            const ImVec2 ts = ImGui::CalcTextSize(name);
            ImVec2 at(r.Min.x, r.Min.y - ts.y - S(6));
            if (at.y < S(2)) at.y = r.Max.y + S(4);
            dl->AddRectFilled(ImVec2(at.x - S(4), at.y - S(2)), ImVec2(at.x + ts.x + S(4), at.y + ts.y + S(2)), IM_COL32(8, 10, 14, 200), S(3));
            dl->AddText(at, sel ? ImGui::GetColorU32(kText) : IM_COL32(255, 255, 255, 160), name);
            ImGui::PopFont();
        }
}

// The arrows (after Move), the d-pad (after Move), the right stick (always): the picked piece moves; L2/R2 or Shift faster.
void hud_keys_move(const PadEdges& pad)
{
    if (!piece_ok(g_he.sel, nullptr)) return;
    const ImGuiIO& io = ImGui::GetIO();
    const bool fast = pad.fast || io.KeyShift;
    int tap_x = 0, tap_y = 0;
    float vx = 0.0f, vy = 0.0f;
    if (g_he.moving) {
        struct K { ImGuiKey a, b; int dx, dy; } keys[] = {
            { ImGuiKey_LeftArrow, ImGuiKey_GamepadDpadLeft, -1, 0 }, { ImGuiKey_RightArrow, ImGuiKey_GamepadDpadRight, 1, 0 },
            { ImGuiKey_UpArrow, ImGuiKey_GamepadDpadUp, 0, -1 }, { ImGuiKey_DownArrow, ImGuiKey_GamepadDpadDown, 0, 1 } };
        bool any_down = false;
        for (const K& k : keys) {
            if (ImGui::IsKeyPressed(k.a, false) || ImGui::IsKeyPressed(k.b, false)) { tap_x += k.dx; tap_y += k.dy; g_he.held_since = now_s(); }
            if (ImGui::IsKeyDown(k.a) || ImGui::IsKeyDown(k.b)) {
                any_down = true;
                if (now_s() - g_he.held_since > 0.3) { vx += (float)k.dx; vy += (float)k.dy; }
            }
        }
        if (any_down || tap_x || tap_y) ImGui::NavMoveRequestCancel();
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
void hud_mouse()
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
    if (ImGui::IsWindowHovered(ImGuiHoveredFlags_AnyWindow) || ImGui::IsAnyItemActive() || ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopup))
        return;
    // the piece under the pointer: the picked one first, else the smallest box
    int under = -1;
    float area = 1e30f;
    for (int i = 0; i < gt5_hudlay_count(); i++) {
        ImRect r;
        if (!piece_ok(i, nullptr) || !piece_box(i, &r) || !r.Contains(io.MousePos)) continue;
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

// A label on the left, the widget beside it.
void edit_label(const char* text, float lw)
{
    ImGui::AlignTextToFramePadding();
    ImGui::TextColored(kText, "%s", text);
    ImGui::SameLine(lw);
}

// A number row: a slider, Left/Right step it (L2/R2 or Shift: five steps).
bool edit_number(const char* id, int* v, int lo, int hi, int step, const char* fmt, float w, const PadEdges& pad)
{
    ImGui::PushID(id);
    ImGui::SetNextItemWidth(w);
    float f = (float)*v;
    bool edited = ImGui::SliderFloat("##n", &f, (float)lo, (float)hi, fmt, ImGuiSliderFlags_AlwaysClamp);
    if (ImGui::IsItemFocused() && !ImGui::IsItemActive()) {
        const int dir = step_keys();
        if (dir) { f += (float)(dir * step * (pad.fast || ImGui::GetIO().KeyShift ? 5 : 1)); edited = true; }
    }
    ImGui::PopID();
    if (!edited) return false;
    int n = (int)floorf(f / (float)step + 0.5f) * step;
    n = n < lo ? lo : n > hi ? hi : n;
    if (n == *v) return false;
    *v = n;
    return true;
}

// "My theme 1", "My theme 2", ...: the first name no theme has yet.
void next_theme_name(char* out, size_t cap)
{
    const int n = themes_now(true);
    for (int k = 1; k < 1000; k++) {
        snprintf(out, cap, "My theme %d", k);
        bool taken = false;
        for (int i = 0; i < n && !taken; i++) taken = !_stricmp(gt5_hudlay_theme_id(i), out);
        if (!taken) return;
    }
}

}  // namespace

// The screen itself (ui_build calls it instead of the panel while ui.sub == SUB_HUD). back: Esc or Circle this frame.
void hud_edit_screen(const PadEdges& pad, bool back)
{
    ImGuiIO& io = ImGui::GetIO();
    const float W = io.DisplaySize.x, H = io.DisplaySize.y;
    const int n = gt5_hudlay_count();
    if (g_he.sel < 0 || g_he.sel >= n) g_he.sel = 0;
    if (back) {
        if (g_he.moving) g_he.moving = false;
        else {
            ui.sub = SUB_NONE;
            snprintf(ui.focus_key, sizeof ui.focus_key, "GT5_HUD_LAYOUT");
            g_he.dragging = false;
            return;
        }
    }
    // L1 / R1 (Page Up / Down): the piece before or after (ones that can't change here are skipped)
    int turn = 0;
    if (!ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopup)) {
        if (ImGui::IsKeyPressed(ImGuiKey_GamepadL1, false) || ImGui::IsKeyPressed(ImGuiKey_PageUp, false)) turn = -1;
        if (ImGui::IsKeyPressed(ImGuiKey_GamepadR1, false) || ImGui::IsKeyPressed(ImGuiKey_PageDown, false)) turn = 1;
    }
    for (int k = 0; turn && k < n; k++) {
        g_he.sel = (g_he.sel + turn + n) % n;
        if (piece_ok(g_he.sel, nullptr)) break;
    }
    hud_outlines();
    hud_keys_move(pad);
    hud_mouse();

    // the panel: on the side away from the picked piece, in the middle of the height
    const float b = base_px();
    ImRect sel_box;
    const bool has_box = piece_box(g_he.sel, &sel_box);
    const float pw = floorf(fminf(b * 23.0f, W * 0.46f));
    const bool on_left = has_box && sel_box.GetCenter().x > W * 0.5f;
    ImGui::SetNextWindowPos(ImVec2(on_left ? S(24) : W - S(24), floorf(H * 0.5f)), ImGuiCond_Always, ImVec2(on_left ? 0.0f : 1.0f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(pw, 0.0f), ImGuiCond_Always);   // as tall as what is in it
    ImGui::SetNextWindowBgAlpha(0.9f);
    ImGui::Begin("##hudedit", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                                       ImGuiWindowFlags_NoScrollWithMouse);
    ImGui::PushFont(nullptr, b * 1.18f);
    ImGui::TextUnformatted(T("Race display", "比赛显示"));
    ImGui::PopFont();
    ImGui::PushFont(nullptr, small_px());
    ImGui::PushTextWrapPos(0.0f);
    if (!(gt5_hud_found() & 4))
        ImGui::TextColored(kDim, "%s", T("GT5's own pieces can't be moved in this game version: only the port's.", "此游戏版本中无法移动 GT5 自带的部件：只能移动移植版自己的部件。"));
    else if (!(gt5_hud_found() & 8))
        ImGui::TextColored(kDim, "%s", T("GT5's own pieces can be moved in this game version, not sized, faded or hidden.", "此游戏版本中 GT5 自带的部件只能移动，不能缩放、调透明度或隐藏。"));
    ImGui::TextColored(kDim, "%s", T("The outlines show where each piece goes. GT5's own pieces change on the picture when the race goes on.", "框线显示每个部件的位置。GT5 自带的部件在比赛继续后在画面上改变。"));
    ImGui::PopTextWrapPos();
    ImGui::PopFont();
    ImGui::Dummy(ImVec2(0, S(4)));

    const float lw = floorf(b * 7.5f), ww = pw - lw - ImGui::GetStyle().WindowPadding.x * 2.0f;
    bool focused = false, hovered = false;
    // theme
    edit_label(T("Theme", "主题"), lw);
    ImGui::PushID("theme");
    theme_box(ww, &focused, &hovered);
    ImGui::PopID();
    // piece
    edit_label(T("Piece", "部件"), lw);
    ImGui::PushID("piece");
    if (ui.focus_content) { ImGui::SetKeyboardFocusHere(); ui.focus_content = false; }
    const int pick = choice_box(piece_label(g_he.sel, nullptr), n, g_he.sel, piece_label, piece_ok, nullptr, &focused, &hovered, ww);
    if (pick >= 0) g_he.sel = pick;
    ImGui::PopID();
    const int i = g_he.sel;
    const bool can = piece_ok(i, nullptr), sizes = piece_sizes(i);
    Gt5HudEdit e;
    gt5_hudlay_get(i, &e);
    ImGui::BeginDisabled(!can);
    // place
    edit_label(T("Place", "位置"), lw);
    {
        char v[96];
        if (g_he.moving) snprintf(v, sizeof v, "%s", T("Moving: arrows or d-pad; Enter or Cross stops", "移动中：方向键；按 Enter 或 ✕ 停止"));
        else snprintf(v, sizeof v, T("Move...   (%d, %d)", "移动...   (%d, %d)"), e.dx, e.dy);
        if (g_he.moving) ImGui::PushStyleColor(ImGuiCol_Button, kAccent);
        ImGui::PushID("move");
        if (value_button(v, ww)) g_he.moving = !g_he.moving;
        ImGui::PopID();
        if (g_he.moving) ImGui::PopStyleColor();
        if (g_he.moving && !ImGui::IsItemFocused()) g_he.moving = false;   // the focus went elsewhere (the mouse)
    }
    ImGui::BeginDisabled(!sizes);
    edit_label(T("Size", "大小"), lw);
    if (edit_number("size", &e.size, 25, 300, 5, "%.0f %%", ww, pad)) edit_put(i, e);
    edit_label(T("Opacity", "不透明度"), lw);
    if (edit_number("opacity", &e.opacity, 0, 100, 5, "%.0f %%", ww, pad)) edit_put(i, e);
    edit_label(T("Shown", "显示"), lw);
    {
        bool shown = !e.hidden;
        ImGui::PushID("shown");
        if (toggle(&shown, &focused, &hovered)) { e.hidden = shown ? 0 : 1; edit_put(i, e); }
        ImGui::PopID();
    }
    ImGui::EndDisabled();
    ImGui::EndDisabled();
    ImGui::Dummy(ImVec2(0, S(4)));
    // put back, save
    const float bw = floorf((pw - ImGui::GetStyle().WindowPadding.x * 2.0f - S(8)) * 0.5f);
    ImGui::PushID("back1");
    if (value_button(T("Put this piece back", "恢复此部件"), bw, nullptr, true)) { gt5_hudlay_reset(i); changed(); }
    ImGui::PopID();
    ImGui::SameLine(0.0f, S(8));
    ImGui::PushID("backall");
    if (value_button(T("Put all back", "全部恢复"), bw, nullptr, true)) { gt5_hudlay_reset(-1); changed(); hud_say(T("Every piece is where the theme has it.", "所有部件已回到主题的位置。")); }
    ImGui::PopID();
    ImGui::PushID("save");
    const bool save = value_button(T("Save as a theme", "另存为主题"), pw - ImGui::GetStyle().WindowPadding.x * 2.0f, nullptr, true);
    ImGui::PopID();
    if (save) {
        char name[48], line[200];
        next_theme_name(name, sizeof name);
        const char* why = gt5_hudlay_save_theme(name);
        themes_now(true);
        changed();
        if (why) snprintf(line, sizeof line, "%s: %s", T("Not saved", "未保存"), why);
        else snprintf(line, sizeof line, T("Saved as GT5\\hud\\%s.txt and picked. Rename the file there if you like.", "已保存为 GT5\\hud\\%s.txt 并选用。可以在那里重命名该文件。"), name);
        hud_say(line);
    }
    // what happened, and the keys
    ImGui::PushFont(nullptr, small_px());
    ImGui::PushTextWrapPos(0.0f);
    if (g_he.said[0] && now_s() < g_he.said_until) ImGui::TextColored(kLive, "%s", g_he.said);
    ImGui::TextColored(kDim, "%s", T("L1/R1: next piece. Right stick or Move and the arrows: move it (L2/R2 or Shift: faster). Mouse: drag a piece, the wheel sizes it. Esc or Circle: back.",
                                     "L1/R1：下一个部件。右摇杆，或“移动”后用方向键：移动它（L2/R2 或 Shift：更快）。鼠标：拖动部件，滚轮调整大小。Esc 或 ○：返回。"));
    ImGui::PopTextWrapPos();
    ImGui::PopFont();
    ImGui::End();
}
