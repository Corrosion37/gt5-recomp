// test_trees.cpp - gt5_trees.cpp without the game, on real executables: are the trees' draw call and its places found, what
// distance does the draw call see at each step, and on 1.00, with a stand-in that hands out the trees' memory as the game's
// function does (its order, its shares, its checks): is anything ever written past the end, does the view keep all its
// trees, do the mirrors keep the ones they had.
// Build: clang++ -std=c++17 -I../src -I<runtime>/runtime/ppu -I<runtime>/include test_trees.cpp ../src/gt5_find.cpp
// test_function_table.o (test_function_table.c, as C); run: test_trees EBOOT.elf, one process for each file. Exit 0 = all right.
#include "../src/gt5_trees.cpp"

#include <map>
#include <random>
#include <stdlib.h>
#include <vector>

extern "C" {
unsigned char* vm_base;
PPU_THREAD_LOCAL void (*g_trampoline_fn)(void*);
void test_function_table_add(uint64_t addr, void (*func)(void*));   // test_function_table.c
static std::map<uint64_t, void (*)(ppu_context*)> s_fn;
void ppu_register_function(uint64_t at, void (*fn)(ppu_context*)) { s_fn[at] = fn; }
static double s_set;
volatile unsigned g_gt5_settings_gen = 1;
double gt5_setting_float(const char*, double unset) { return s_set > 0 ? s_set : unset; }
static void (*s_on)(void);
void ps3_on_loaded(void (*fn)(void)) { s_on = fn; }
}

static int s_bad;
static void check(const char* what, bool ok, double got)
{
    if (!ok) s_bad++;
    printf("  %s %s (%.6g)\n", ok ? "ok   " : "WRONG", what, got);
}
static void wrf(uint32_t ea, float f) { wr32(ea, bits(f)); }
static uint32_t be(const unsigned char* p) { return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }

static const uint32_t kSelf = 0x02000000, kView = 0x02000100, kData = 0x02000200, kWork = 0x02000400, kPtr = 0x02001000;
struct group { float d2; int size; };
static std::vector<group> s_groups[2][3];      // set, picture kind
static int64_t s_written, s_half_size;
static float s_mirror, s_road, s_env, s_view;  // what the last draw saw
static int s_drawn, s_near, s_near_all;        // groups drawn; those inside the track's own distance, and how many there are
static float s_own;
static bool s_overrun, s_tail;

static void game_set(uint32_t self, const std::vector<group>& g, float far2, int share)
{
    int32_t budget = (int32_t)rd32(self + kLeft) / share, groups = 128;
    uint32_t asked = 0;
    for (const group& x : g) {
        const bool near_one = x.d2 <= s_own * s_own;
        s_near_all += near_one;
        if (x.d2 > far2) continue;
        asked += x.size;
        if (budget < x.size || groups <= 0) continue;
        if ((int32_t)rd32(self + kLeft) < x.size) continue;             // the writer's own check
        s_written += x.size;
        if (s_written > s_half_size) s_overrun = true;
        budget -= x.size;
        groups--;
        wr32(self + kLeft, rd32(self + kLeft) - x.size);
        s_drawn++;
        s_near += near_one;
    }
    wr32(self + kAsked, rd32(self + kAsked) + asked);
}
static void game_draw(ppu_context* ctx)       // stands in for the game's draw call
{
    const uint32_t self = (uint32_t)ctx->gpr[3];
    s_view = rdf(self + s_at.view); s_env = rdf(self + s_at.env); s_mirror = rdf(self + s_at.mirror); s_road = rdf(self + s_at.road);
    if (!s_at.shares) return;
    const uint32_t pass = rd32(rd32((uint32_t)ctx->gpr[4]) + s_at.pass);
    if (pass > 4) return;
    static const int kind[5] = {0, 1, 1, 1, 2};
    const bool halved = vm_base[self + kHalved] != 0;
    const float far_ = pass == 0 ? s_view : pass == 1 ? s_env : pass == 4 ? s_road : s_mirror;
    float far2 = far_ * far_;
    if (halved && pass && far_ > 400.0f) far2 = 160000.0f;
    const int share = (pass == 0 || pass == 4 ? 1 : 8) * (halved ? 2 : 1);
    s_drawn = s_near = s_near_all = 0;
    for (int set = 1; set >= 0; set--)
        if (vm_base[self + (set ? kSetB : kSetA)]) game_set(self, s_groups[set][kind[pass]], far2, share);
}
static void draw(uint32_t pass)
{
    static ppu_context ctx;
    ctx.gpr[3] = kSelf;
    ctx.gpr[4] = kView;
    wr32(kData + s_at.pass, pass);
    s_own = pass == 0 ? 1000.0f : pass == 4 ? 250.0f : 100.0f;
    const auto f = s_fn.find(rd32(s_at.opd));  // as an indirect call does: the function at the descriptor's first word
    if (f != s_fn.end()) f->second(&ctx);
}
static void swap_half()                        // 0x0047CFB8
{
    wr32(kSelf + kHalf, rd32(kSelf + kHalf) ^ 1);
    wr32(kSelf + kLeft, rd32(kSelf + kSize) / 2);
    wr32(kSelf + kAsked, 0);
    s_half_size = rd32(kSelf + kSize) / 2;
    s_written = 0;
}
static void set_track()
{
    wrf(kSelf + s_at.view, 1000.0f); wrf(kSelf + s_at.env, 100.0f); wrf(kSelf + s_at.mirror, 100.0f); wrf(kSelf + s_at.road, 250.0f);
}
static bool as_set()
{
    return rdf(kSelf + s_at.view) == 1000.0f && rdf(kSelf + s_at.env) == 100.0f && rdf(kSelf + s_at.mirror) == 100.0f && rdf(kSelf + s_at.road) == 250.0f;
}

int main(int argc, char** argv)
{
    vm_base = (unsigned char*)calloc(1, 0x02100000);
    FILE* f = argc > 1 ? fopen(argv[1], "rb") : nullptr;
    if (!f) { printf("test_trees EBOOT.elf\n"); return 1; }
    std::vector<unsigned char> d;
    fseek(f, 0, SEEK_END);
    d.resize((size_t)ftell(f));
    fseek(f, 0, SEEK_SET);
    if (fread(d.data(), 1, d.size(), f) != d.size()) return 1;
    fclose(f);
    const uint32_t ph = be(&d[0x24]);
    for (int i = 0; i < d[0x39]; i++) {
        const unsigned char* p = &d[ph + 0x38 * i];
        const uint32_t off = be(p + 12), va = be(p + 20), fs = be(p + 36);
        if (be(p) == 1 && fs && va + fs <= 0x02000000) memcpy(vm_base + va, &d[off], fs);
    }
    for (uint32_t ea = 0x01600000; ea < 0x01C00000; ea += 4)
        if (rd32(ea) >= 0x10000 && rd32(ea) < 0x01300000 && !(rd32(ea) & 3) && rd32(ea + 4) >= 0x01600000 && rd32(ea + 4) < 0x02000000)
            test_function_table_add(rd32(ea), (void (*)(void*))game_draw);
    const gt5_trees_places p = gt5_trees_find();
    printf("draw call %08X -> %08X, picture at +0x%X, distances +0x%X +0x%X +0x%X +0x%X, work memory in %08X, %s\n", p.opd, p.draw, p.pass, p.view, p.env,
           p.mirror, p.road, p.memory, p.shares ? "shares" : "no shares");
    check("found", p.opd && p.draw && p.mirror && p.memory, p.mirror);
    if (!p.opd) { printf("FAILED\n"); return 1; }
    const uint32_t was = rd32(p.opd);
    s_on();
    check("the descriptor leads to the wrapper", s_fn.count(rd32(p.opd)) && rd32(p.opd) != was, 1);

    wr32(kView, kData);
    wr32(p.memory, kWork);
    wr32(kWork, 0x60000000);                   // {the end, where it is at}: 1 MB free
    wr32(kWork + 4, 0x60100000);
    set_track();
    vm_base[kSelf + kSetA] = 1;
    if (p.shares) { wr32(kSelf + kSize, 0x400000); swap_half(); }
    const auto frames = [&](int n) { for (int i = 0; i < n; i++) { draw(0); if (p.shares) swap_half(); } };
    draw(2);
    check("step 0: the mirrors' own distance", s_mirror == 100.0f && s_road == 250.0f, s_mirror);
    check("the driver can act", gt5_trees_step(1) == 1, 1);
    if (p.shares) {
        draw(2);
        check("not in a race's first two seconds (1.00)", s_mirror == 100.0f, s_mirror);
        frames(130);
    }
    for (int k = 1; k <= 3; k++) {
        gt5_trees_step(k);
        draw(2);
        check("the back mirror", s_mirror == 100.0f * (k + 1) && s_road == 250.0f && s_env == 100.0f && s_view == 1000.0f, s_mirror);
        check("put back after it", as_set(), 0);
        draw(3);
        check("the side mirrors", s_mirror == 100.0f * (k + 1), s_mirror);
        draw(4);
        check("the road's reflection", s_road == 250.0f * (1 + k * 0.5f) && s_mirror == 100.0f, s_road);
        draw(1);
        check("the paint: the game's", s_env == 100.0f && s_mirror == 100.0f, s_env);
        draw(0);
        check("the view: the game's", s_view == 1000.0f && s_mirror == 100.0f, s_view);
    }
    wrf(kSelf + p.view, 220.0f);
    draw(2);
    check("never farther than the view's", s_mirror == 220.0f, s_mirror);
    wrf(kSelf + p.mirror, 300.0f);
    draw(2);
    check("a mirror already farther: left alone", s_mirror == 300.0f, s_mirror);
    set_track();
    wr32(kWork + 4, 0x60020000);
    draw(2);
    check("little work memory: the game's", s_mirror == 100.0f, s_mirror);
    wr32(kWork + 4, 0x5FFF0000);
    draw(2);
    check("no sense in it: the game's", s_mirror == 100.0f, s_mirror);
    wr32(kWork + 4, 0x60100000);
    s_set = 100.0;
    g_gt5_settings_gen = g_gt5_settings_gen + 1;
    draw(2);
    check("PS3_MIRROR_TREES=100: the game's", s_mirror == 100.0f, s_mirror);
    s_set = 250.0;
    g_gt5_settings_gen = g_gt5_settings_gen + 1;
    gt5_trees_step(0);
    draw(2);
    check("PS3_MIRROR_TREES=250: at every step", s_mirror == 250.0f, s_mirror);
    s_set = 0;
    g_gt5_settings_gen = g_gt5_settings_gen + 1;
    wr32(kData + p.pass, 9);
    draw(2);
    draw(7);
    check("another picture: only the call", s_mirror == 100.0f, s_mirror);

    if (p.shares) {
        // Random tracks and camera ways: the same frames with the game's own distances and with the raised ones.
        std::mt19937 rng(1);
        const auto r = [&](int lo, int hi) { return lo + (int)(rng() % (unsigned)(hi - lo + 1)); };
        long lost_view = 0, lost_near = 0, more = 0, wrong = 0, draws = 0, back = 0, farther = 0;
        for (int race = 0; race < 400; race++) {
            const int both = r(0, 2) == 0, halved = r(0, 3) == 0, order = r(0, 2), tight = r(1, 20);
            const int n = r(20, 220), side = r(1, 3);
            std::vector<group> all[2][3];
            int64_t total = 0;
            for (int s = 0; s < 2; s++)
                for (int k = 0; k < 3; k++)
                    for (int i = 0; i < n; i++) {
                        const float dist = (float)r(5, 1200);
                        const group g = {dist * dist, r(4, 160) * 16};
                        all[s][k].push_back(g);
                        if (s <= both && k == 0) total += g.size;
                    }
            const uint32_t size = (uint32_t)(total * 2 * (10 + tight) / 14) & ~31u;   // from too small for the view to twice of it
            std::vector<int> seen[2];
            for (int with = 0; with < 2; with++) {
                s_room = gt5_trees_room();
                gt5_trees_step(with ? r(1, 3) : 0);
                vm_base[kSelf + kSetA] = 1; vm_base[kSelf + kSetB] = (unsigned char)both; vm_base[kSelf + kHalved] = (unsigned char)halved;
                wr32(kSelf + kSize, size);
                std::mt19937 way(race);
                swap_half();
                for (int fr = 0; fr < 260; fr++) {
                    for (int s = 0; s < 2; s++)
                        for (int k = 0; k < 3; k++) {
                            s_groups[s][k].clear();
                            const unsigned dens = 30 + way() % 40 + (fr > 200 ? 25 : 0);   // later the view shows more than before
                            for (const group& g : all[s][k]) if (way() % 100 < dens) s_groups[s][k].push_back(g);
                        }
                    std::vector<uint32_t> passes = {1};
                    if (order == 0) passes.push_back(0);
                    for (int i = 0; i < side; i++) passes.push_back(i ? 3 : 2);
                    if (order == 1) passes.push_back(4);
                    if (order != 0) passes.push_back(0);
                    for (uint32_t ps : passes) {
                        draw(ps);
                        draws++;
                        wrong += s_overrun || !as_set() || s_written > s_half_size || (int64_t)rd32(kSelf + kLeft) != s_half_size - s_written;
                        seen[with].push_back(ps == 0 ? s_drawn : s_near);
                        if (with && ps > 1 && fr >= 130) farther += (ps == 4 ? s_road > 250.0f : s_mirror > 100.0f);
                        if (with && ps > 1) more += s_drawn - s_near;
                    }
                    swap_half();
                }
                if (with && s_room.top <= gt5_trees_steps) back++;
            }
            size_t at = 0;
            for (int fr = 0; fr < 260; fr++) {
                std::vector<int> ps = {1};
                if (order == 0) ps.push_back(0);
                for (int i = 0; i < side; i++) ps.push_back(2);
                if (order == 1) ps.push_back(4);
                if (order != 0) ps.push_back(0);
                for (int q : ps) {
                    const int a = seen[0][at], b = seen[1][at];
                    at++;
                    if (q == 0 && b < a) lost_view++;
                    if (q >= 2 && b < a) lost_near++;
                }
            }
        }
        printf("  %ld draws, %ld of them farther, %ld groups more in mirrors and road; races that went back a step %ld; draws with fewer in the view %ld,"
               " with fewer near ones in a mirror %ld\n", draws, farther, more, back, lost_view, lost_near);
        check("never past the end, all words put back, the rest counted right", wrong == 0, (double)wrong);
        check("more trees in the mirrors", more > 100000, (double)more);
        check("the view loses groups in fewer than 1 of 1000 frames of these tight tracks", lost_view * 1000 < 400 * 260, (double)lost_view);
        check("near trees missing in fewer than 1 of 1000 mirrors", lost_near * 1000 < draws / 4, (double)lost_near);
    }
    printf("%s\n", s_bad ? "FAILED" : "all ok");
    return s_bad ? 1 : 0;
}
