// gt5_party_ui.cpp - the party games' panel (GT5_PARTY): the game and its clock, what one is just now, who leads, and the last piece of
// news. At the left, above the middle, while the player drives. What it shows comes from gt5_party.cpp, on every renderer the menu draws on.
#include "gt5_menu_internal.h"
#include "gt5_lang_data.h"
#include "../gt5_party.h"

#include <chrono>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <unordered_map>

extern "C" int gt5_party_wanted(void);

namespace gt5m {
namespace {

using namespace party;

const ImVec4 kPText(232 / 255.f, 234 / 255.f, 240 / 255.f, 1.0f);       // as gt5_menu_ui.cpp's kText
const ImVec4 kPDim(150 / 255.f, 156 / 255.f, 172 / 255.f, 1.0f);        // kDim
const ImVec4 kPLive(110 / 255.f, 205 / 255.f, 130 / 255.f, 1.0f);       // kLive
const ImVec4 kPNext(240 / 255.f, 180 / 255.f, 70 / 255.f, 1.0f);        // kNext
const ImVec4 kPRed(236 / 255.f, 56 / 255.f, 62 / 255.f, 1.0f);          // kAccentHot

float PS(float v) { return v * ui.scale; }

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

std::string with(const char* f, const char* a, const char* b = "")
{
    char t[160];
    snprintf(t, sizeof t, f, a, b);
    return t;
}
std::string clock_text(int ms)
{
    char t[16];
    const int s = ms <= 0 ? 0 : (ms + 999) / 1000;
    snprintf(t, sizeof t, "%d:%02d", s / 60, s % 60);
    return t;
}
std::string score_text(const State& s, const Row& r)
{
    if (s.game != G_CAT) return clock_text(r.score < 1000 ? 0 : r.score - 999);
    char t[16];
    snprintf(t, sizeof t, "%d", r.score);
    return t;
}
const char* name_of(const State& s, int i) { return i >= 0 && i < s.n ? s.row[i].name : ""; }
int first_as(const State& s, uint8_t role) { for (int i = 0; i < s.n; i++) if (s.row[i].role == role) return i; return -1; }

const char* title(uint8_t game)
{
    return game == G_TAG ? DT("Tag", "抓人") : game == G_HIDE ? DT("Hide and seek", "捉迷藏") : DT("Cat and mouse", "猫鼠追逐");
}

// The big line: what one is or does now.
std::string big(const View& v, ImVec4* col)
{
    const State& s = v.s;
    const uint8_t me = v.me >= 0 ? s.row[v.me].role : (uint8_t)NONE;
    *col = kPText;
    if (s.phase == WAIT) { *col = kPDim; return DT("Waiting for players", "等待玩家"); }
    if (s.phase == OVER) {
        if (s.news != WON || s.who >= s.n) return DT("Draw", "平局");
        *col = s.who == v.me ? kPLive : kPText;
        return with(DT("%s wins", "%s 获胜"), name_of(s, s.who));
    }
    switch (me) {
    case IT: *col = kPRed; return DT("You're it", "你来抓");
    case FREE: { const int it = first_as(s, IT); return it >= 0 ? with(DT("%s is it", "%s 来抓"), name_of(s, it)) : ""; }
    case HIDER: *col = kPLive; return s.phase == RUN ? DT("Hidden", "已躲藏") : DT("Hide", "快躲起来");
    case SEEKER: *col = kPRed; return s.phase == RUN ? DT("Seek", "快去找") : DT("Wait", "稍等");
    case LEAD: *col = kPLive; return DT("Lead", "领跑");
    case CHASE: *col = kPRed; return DT("Chase", "追赶");
    default: *col = kPDim; return DT("Watching", "观战");
    }
}

std::string news_text(const State& s)
{
    const char *a = name_of(s, s.who), *b = name_of(s, s.whom);
    switch (s.news) {
    case TAGGED: return *a ? with(DT("%s tagged %s", "%s 抓到了 %s"), a, b) : with(DT("%s is it", "%s 来抓"), b);
    case FOUND: return with(DT("%s found %s", "%s 找到了 %s"), a, b);
    case PASSED: return with(DT("%s got past", "%s 超过去了"), a);
    case ESCAPED: return with(DT("%s got away", "%s 逃脱了"), a);
    default: return "";
    }
}

std::string small_line(const View& v)
{
    const State& s = v.s;
    char t[96];
    if (s.phase == READY) return DT("Get ready", "准备");
    if (s.phase != RUN && s.phase != HIDING) return "";
    if (s.game == G_HIDE) {
        int n = 0;
        for (int i = 0; i < s.n; i++) n += s.row[i].role == HIDER;
        snprintf(t, sizeof t, DT("%d hidden", "%d 人躲藏中"), n);
        return t;
    }
    const int i = s.game == G_CAT ? first_as(s, LEAD) : v.me;
    if (i < 0 || s.row[i].gap == kNoGap) return "";
    snprintf(t, sizeof t, s.row[i].gap < 1000 && s.game == G_CAT ? "%.1f m" : "%.0f m", s.row[i].gap / 10.0);
    return t;
}

}  // namespace

bool party_hud_on()
{
    View v;
    return gt5_party_wanted() != 0 && gt5_party_view(&v) != 0;
}

void ui_build_party()
{
    View v;
    if (!gt5_party_view(&v)) return;
    const State& s = v.s;
    const double now = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
    const ImGuiIO& io = ImGui::GetIO();
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    const float b = ImGui::GetStyle().FontSizeBase, pad = PS(12), w = PS(300);
    const float big_px = floorf(b * 1.35f), small_px = floorf(b * 0.9f);
    const auto size = [&](float px, const std::string& t) { ImGui::PushFont(nullptr, px); const ImVec2 r = ImGui::CalcTextSize(t.c_str()); ImGui::PopFont(); return r; };
    const auto put = [&](float px, float x, float y, const ImVec4& c, const std::string& t) { ImGui::PushFont(nullptr, px); dl->AddText(ImVec2(floorf(x), floorf(y)), ImGui::GetColorU32(c), t.c_str()); ImGui::PopFont(); };

    ImVec4 col;
    std::string head = big(v, &col);
    float head_px = big_px;
    const float room_for = w - 2 * pad;
    if (const float hw = size(head_px, head).x; hw > room_for) head_px = floorf(head_px * room_for / hw);   // a long name
    const std::string under = small_line(v), said = now - v.news_at < 4.0 && s.phase != OVER ? news_text(s) : "";

    // Who leads: three, and oneself.
    int order[kMax], n = 0;
    for (int i = 0; i < s.n; i++) if (s.phase != WAIT && s.row[i].role != NONE && (s.row[i].role != WATCH || s.row[i].score)) order[n++] = i;
    for (int i = 1; i < n; i++) for (int k = i; k > 0 && s.row[order[k]].score > s.row[order[k - 1]].score; k--) std::swap(order[k], order[k - 1]);
    int rows = n < 4 ? n : 4;
    for (int i = 4; i < n; i++) if (order[i] == v.me) order[3] = v.me;

    const float line = floorf(b * 1.25f), sl = size(small_px, "Ag").y;
    const float h = pad + sl + PS(6) + size(head_px, head).y + (under.empty() ? 0.0f : PS(2) + sl) + (rows ? PS(10) + rows * line : 0.0f) + pad;
    const float x = PS(28), y0 = floorf(io.DisplaySize.y * 0.34f);
    const bool hit = v.me >= 0 && now - v.news_at < 0.8 && (s.news == TAGGED || s.news == FOUND) && s.whom == v.me;
    dl->AddRectFilled(ImVec2(x, y0), ImVec2(x + w, y0 + h), hit ? IM_COL32(170, 24, 32, 210) : IM_COL32(8, 10, 14, 165), PS(6));
    float y = y0 + pad;
    put(small_px, x + pad, y, kPDim, title(s.game));
    if (s.phase != WAIT && s.phase != OVER) {
        const int left = s.left - (int)((now - v.at) * 1000.0);
        const std::string t = clock_text(left);
        put(small_px, x + w - pad - size(small_px, t).x, y, left < 10500 ? kPNext : kPText, t);
    }
    y += sl + PS(6);
    put(head_px, x + pad, y, hit ? kPText : col, head);
    y += size(head_px, head).y;
    if (!under.empty()) { y += PS(2); put(small_px, x + pad, y, kPDim, under); y += sl; }
    if (rows) y += PS(10);
    for (int i = 0; i < rows; i++) {
        const Row& r = s.row[order[i]];
        const bool hunts = r.role == IT || r.role == SEEKER || r.role == CHASE;
        dl->AddCircleFilled(ImVec2(x + pad + PS(4), y + line * 0.5f), PS(4), ImGui::GetColorU32(!r.here ? ImVec4(1, 1, 1, 0.2f) : hunts ? kPRed : kPLive));
        const std::string sc = score_text(s, r);
        put(small_px, x + pad + PS(18), y + (line - sl) * 0.5f, order[i] == v.me ? kPText : kPDim, r.name);
        put(small_px, x + w - pad - size(small_px, sc).x, y + (line - sl) * 0.5f, order[i] == v.me ? kPText : kPDim, sc);
        y += line;
    }
    if (!said.empty()) {                          // under the panel, as wide as two long names make it
        const float top = y0 + h + PS(6), wide = size(small_px, said).x + 2 * pad;
        dl->AddRectFilled(ImVec2(x, top), ImVec2(x + (wide > w ? wide : w), top + sl + pad), IM_COL32(8, 10, 14, 165), PS(6));
        put(small_px, x + pad, top + pad * 0.5f, kPNext, said);
    }
}

}  // namespace gt5m
