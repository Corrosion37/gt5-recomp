// test_stepblend.cpp - Cones, boards and the race display's needles above 60 pictures a second (gt5_stepblend.cpp), on the game's
// own code: a small interpreter runs, from an executable of the game, the function that writes a step's list of things, the one
// that draws them and the ones the drawing asks, the rings the step numbers come from, and the race display's hand-over, its
// taking and its "block of player i". Around them the real wrappers, and test_highfps.cpp's made-up race and clock.
// Checked: what is drawn against where every thing was at the picture's moment; that the game's lists and the display's own
// copies hold what the steps wrote and nothing else.
// Build (from GT5/linux, ps3recomp beside GT5): clang++ -std=c++20 -O2 -pthread -I../src -I../../ps3recomp/runtime/ppu
//   -I../../ps3recomp/include test_stepblend.cpp ../src/gt5_stepblend.cpp ../src/gt5_highfps.cpp ../src/gt5_find.cpp -o test_stepblend
// Run: test_stepblend <EBOOT.elf> [off], once for each release; off = with GT5_STEP_BLEND=0. Exit 0 = everything right.
#define GT5_TEST_BLEND
#define main test_highfps_main
#include "test_highfps.cpp"
#undef main

#include <set>

struct gt5_stepblend_places { uint32_t write, draw, get, block, next; };
extern "C" {
int gt5_stepblend_find(gt5_stepblend_places* out);
void gt5_stepblend_hud(uint32_t state);
int gt5_pre_hud_publish(ppu_context* ctx);
static int s_hud_asked;
void gt5_hud_each_picture(void) { s_hud_asked++; }
}

// ---- the interpreter -----------------------------------------------------------------------------------------------------

static const uint32_t RAM = 0x02400000, STACK = 0x023FF000, MINE = 0x02300000;   // the test's guest memory: its end, a stack, what is put there
enum { RUN, DRAW, HUD };                           // what a call in the code does: runs; the drawing's are looked at; the display's locks and copies
static int s_mode;
static long s_ran;
static std::map<uint32_t, std::function<void(ppu_context*)>> s_mine;   // the test's own functions, by a made-up address
static std::function<void(ppu_context*)> s_bl, s_hud_bl;

static uint64_t rd64(uint32_t a) { return (uint64_t)rd(a) << 32 | rd(a + 4); }
static void wr64(uint32_t a, uint64_t v) { wr(a, (uint32_t)(v >> 32)); wr(a + 4, (uint32_t)v); }
static void exec(ppu_context* c, uint32_t pc);
static void go(ppu_context* c, uint32_t to)
{
    const auto r = s_reg.find(to);
    if (r != s_reg.end()) { r->second(c); return; }
    const auto m = s_mine.find(to);
    if (m != s_mine.end()) { m->second(c); return; }
    exec(c, to);
}
static void stop(uint32_t pc, uint32_t w)
{
    printf("  the interpreter doesn't know %08X at %08X\n", w, pc);
    fflush(stdout);
    exit(3);
}
static void set_cr(ppu_context* c, int f, double a, double b, bool so = false)
{
    const uint32_t v = a < b ? 8 : a > b ? 4 : a == b ? 2 : (so ? 1 : 1);
    c->cr = (c->cr & ~(15u << (28 - 4 * f))) | v << (28 - 4 * f);
}
static void exec(ppu_context* c, uint32_t pc)
{
    auto& g = c->gpr;
    auto& f = c->fpr;
    const auto ea = [&](uint32_t a) { if (a < 0x10000 || a >= RAM - 16) { printf("  an address of %08X at %08X\n", a, pc); fflush(stdout); exit(3); } return a; };
    for (;; pc += 4) {
        if (++s_ran > 400000000L) { printf("  it doesn't end\n"); exit(3); }
        const uint32_t w = rd(pc), op = w >> 26, d = (w >> 21) & 31, a = (w >> 16) & 31, b = (w >> 11) & 31;
        const int64_t si = (int16_t)w;
        const uint32_t ui = w & 0xFFFF;
        const uint64_t ra0 = a ? g[a] : 0;
        const auto cc0 = [&](uint64_t v) { if (w & 1) set_cr(c, 0, (double)(int64_t)v, 0.0); };
        const auto cond = [&]() -> bool {
            bool ok = true;
            if (!(d & 4)) { c->ctr--; ok = ((uint32_t)c->ctr != 0) != ((d >> 1) & 1); }
            if (!(d & 16)) ok &= ((c->cr >> (31 - a)) & 1) == ((d >> 3) & 1);
            return ok;
        };
        switch (op) {
        case 7: g[d] = (uint64_t)((int64_t)g[a] * si); break;                                               // mulli
        case 8: g[d] = (uint64_t)(si - (int64_t)g[a]); break;                                               // subfic
        case 10: if (d & 1) { const uint64_t x = g[a]; set_cr(c, d >> 2, x < ui ? -1 : x > ui, 0); } else { const uint32_t x = (uint32_t)g[a]; set_cr(c, d >> 2, x < ui ? -1 : x > ui, 0); } break;
        case 11: if (d & 1) set_cr(c, d >> 2, (double)((int64_t)g[a] < si ? -1 : (int64_t)g[a] > si), 0); else set_cr(c, d >> 2, (int32_t)g[a], (double)si); break;
        case 14: g[d] = ra0 + (uint64_t)si; break;                                                          // addi
        case 15: g[d] = ra0 + ((uint64_t)si << 16); break;                                                  // addis
        case 16: if (cond()) { const uint32_t to = pc + (uint32_t)(int32_t)(int16_t)(w & 0xFFFC); if (w & 1) { c->lr = pc + 4; go(c, to); } else pc = to - 4; } break;
        case 18: {
            const uint32_t to = pc + (((w & 0x03FFFFFC) ^ 0x02000000) - 0x02000000);
            if (!(w & 1)) { pc = to - 4; break; }
            c->lr = pc + 4;
            if (s_mode == RUN) { go(c, to); break; }
            wr64(ea((uint32_t)g[1] + 0x28), g[2]);                                                          // as the way into another module does
            if (s_mode == HUD) s_hud_bl(c); else s_bl(c);
            break;
        }
        case 19:
            if (((w >> 1) & 1023) == 16) { if (cond()) return; break; }                                     // blr
            if (((w >> 1) & 1023) == 528) { if (w & 1) { c->lr = pc + 4; go(c, (uint32_t)c->ctr); break; } go(c, (uint32_t)c->ctr); return; }
            if (((w >> 1) & 1023) == 150) break;                                                            // isync
            if (((w >> 1) & 1023) == 0) { c->cr = (c->cr & ~(15u << (28 - 4 * (d >> 2)))) | ((c->cr >> (28 - 4 * (a >> 2))) & 15) << (28 - 4 * (d >> 2)); break; }
            stop(pc, w); break;
        case 21: case 23: {                                                                                 // rlwinm, rlwnm
            const uint32_t sh = op == 21 ? b : (uint32_t)g[b] & 31, mb = (w >> 6) & 31, me = (w >> 1) & 31, x = (uint32_t)g[d], r = sh ? x << sh | x >> (32 - sh) : x;
            const uint32_t m = mb <= me ? (0xFFFFFFFFu >> mb) & (0xFFFFFFFFu << (31 - me)) : (0xFFFFFFFFu >> mb) | (0xFFFFFFFFu << (31 - me));
            g[a] = r & m; cc0((uint64_t)(int64_t)(int32_t)g[a]); break;
        }
        case 24: g[a] = g[d] | ui; break;
        case 25: g[a] = g[d] | (uint64_t)ui << 16; break;
        case 26: g[a] = g[d] ^ ui; break;
        case 28: g[a] = g[d] & ui; set_cr(c, 0, (double)(int64_t)g[a], 0); break;
        case 30: {                                                                                          // rldicl, rldicr
            const uint32_t sh = b | (w & 2) << 4, mx = ((w >> 6) & 31) | (w & 32), xo = (w >> 2) & 7;
            const uint64_t x = g[d], r = sh ? x << sh | x >> (64 - sh) : x;
            if (xo == 0) g[a] = r & (~0ull >> mx); else if (xo == 1) g[a] = r & (~0ull << (63 - mx)); else stop(pc, w);
            cc0(g[a]); break;
        }
        case 31: {
            const uint32_t x = (w >> 1) & 1023;
            switch (x) {
            case 0: if (d & 1) set_cr(c, d >> 2, (double)((int64_t)g[a] < (int64_t)g[b] ? -1 : (int64_t)g[a] > (int64_t)g[b]), 0); else set_cr(c, d >> 2, (int32_t)g[a], (int32_t)g[b]); break;
            case 32: if (d & 1) set_cr(c, d >> 2, g[a] < g[b] ? -1 : g[a] > g[b], 0); else set_cr(c, d >> 2, (uint32_t)g[a], (uint32_t)g[b]); break;
            case 11: g[d] = (uint64_t)(uint32_t)g[a] * (uint32_t)g[b] >> 32; break;
            case 75: g[d] = (uint64_t)(uint32_t)((int64_t)(int32_t)g[a] * (int32_t)g[b] >> 32); break;
            case 235: g[d] = (uint64_t)((int64_t)(int32_t)g[a] * (int32_t)g[b]); cc0(g[d]); break;
            case 266: g[d] = g[a] + g[b]; cc0(g[d]); break;
            case 40: g[d] = g[b] - g[a]; cc0(g[d]); break;
            case 104: g[d] = 0 - g[a]; cc0(g[d]); break;
            case 28: g[a] = g[d] & g[b]; cc0(g[a]); break;
            case 444: g[a] = g[d] | g[b]; cc0(g[a]); break;
            case 316: g[a] = g[d] ^ g[b]; cc0(g[a]); break;
            case 24: g[a] = (g[b] & 32) ? 0 : (uint32_t)((uint32_t)g[d] << (g[b] & 31)); break;             // slw
            case 824: g[a] = (uint64_t)(int64_t)((int32_t)g[d] >> b); cc0(g[a]); break;                      // srawi
            case 922: g[a] = (uint64_t)(int64_t)(int16_t)g[d]; cc0(g[a]); break;                             // extsh
            case 954: g[a] = (uint64_t)(int64_t)(int8_t)g[d]; cc0(g[a]); break;                              // extsb
            case 986: g[a] = (uint64_t)(int64_t)(int32_t)g[d]; cc0(g[a]); break;                             // extsw
            case 339: g[d] = b == 0 && a == 8 ? c->lr : c->ctr; break;                                       // mfspr
            case 467: if (a == 8) c->lr = g[d]; else if (a == 9) c->ctr = g[d]; else stop(pc, w); break;
            case 19: g[d] = c->cr; break;                                                                    // mfcr, mfocrf
            case 144: { uint32_t m = 0; for (int k = 0; k < 8; k++) if ((w >> 12) >> k & 1) m |= 15u << (4 * k); c->cr = (c->cr & ~m) | ((uint32_t)g[d] & m); break; }
            case 20: g[d] = rd(ea((uint32_t)(ra0 + g[b]))); break;                                           // lwarx
            case 150: wr(ea((uint32_t)(ra0 + g[b])), (uint32_t)g[d]); set_cr(c, 0, 0, 0); break;             // stwcx.
            case 23: g[d] = rd(ea((uint32_t)(ra0 + g[b]))); break;                                           // lwzx
            case 598: case 854: break;                                                                       // sync, eieio
            case 231: { const uint32_t to = ea((uint32_t)(ra0 + g[b])) & ~15u; for (int k = 0; k < 16; k++) vm_base[to + k] = c->vr[d]._u8[k]; break; }   // stvx (zeros only: see vxor)
            default: stop(pc, w);
            }
            break;
        }
        case 4: if ((w & 0x7FF) == 1220 && a == b) { memset(&c->vr[d], 0, 16); break; } stop(pc, w); break;  // vxor v,x,x
        case 32: g[d] = rd(ea((uint32_t)(ra0 + si))); break;
        case 33: { const uint32_t e = ea((uint32_t)(g[a] + si)); g[d] = rd(e); g[a] = e; break; }
        case 34: g[d] = vm_base[ea((uint32_t)(ra0 + si))]; break;
        case 36: wr(ea((uint32_t)(ra0 + si)), (uint32_t)g[d]); break;
        case 38: vm_base[ea((uint32_t)(ra0 + si))] = (unsigned char)g[d]; break;
        case 40: { const uint32_t e = ea((uint32_t)(ra0 + si)); g[d] = (uint32_t)vm_base[e] << 8 | vm_base[e + 1]; break; }
        case 44: { const uint32_t e = ea((uint32_t)(ra0 + si)); vm_base[e] = (unsigned char)(g[d] >> 8); vm_base[e + 1] = (unsigned char)g[d]; break; }
        case 48: f[d] = rf(ea((uint32_t)(ra0 + si))); break;
        case 52: wf(ea((uint32_t)(ra0 + si)), f[d]); break;
        case 50: { const uint64_t v = rd64(ea((uint32_t)(ra0 + si))); memcpy(&f[d], &v, 8); break; }
        case 54: { uint64_t v; memcpy(&v, &f[d], 8); wr64(ea((uint32_t)(ra0 + si)), v); break; }
        case 58: g[d] = rd64(ea((uint32_t)(ra0 + (si & ~3)))); break;
        case 62: { const uint32_t e = ea((uint32_t)(ra0 + (si & ~3))); wr64(e, g[d]); if (w & 1) g[a] = e; break; }
        case 59: {
            const uint32_t x = (w >> 1) & 31, e = (w >> 6) & 31;
            if (x == 20) f[d] = (float)(f[a] - f[b]); else if (x == 21) f[d] = (float)(f[a] + f[b]); else if (x == 25) f[d] = (float)(f[a] * f[e]); else stop(pc, w);
            if (s_mode == DRAW && x == 25 && d == 31 && a == e) f[31] = 1.0;                                 // how far things are drawn: the game sets it at its start
            break;
        }
        case 63: {
            const uint32_t x = (w >> 1) & 1023;
            if (x == 0) set_cr(c, d >> 2, f[a], f[b]); else if (x == 40) f[d] = -f[b]; else if (x == 72) f[d] = f[b]; else stop(pc, w);
            break;
        }
        default: stop(pc, w);
        }
    }
}
static ppu_context fresh()
{
    ppu_context c = {};
    c.gpr[1] = STACK;
    return c;
}
static uint64_t method(uint32_t opd, uint32_t r3, uint32_t r4 = 0, uint32_t r5 = 0)      // as the game calls a class' function
{
    ppu_context c = fresh();
    c.gpr[2] = rd(opd + 4); c.gpr[3] = r3; c.gpr[4] = r4; c.gpr[5] = r5;
    for (int i = 14; i < 32; i++) c.gpr[i] = 0x1000 + i;
    go(&c, rd(opd));
    CHECK(c.gpr[1] == STACK, "the stack comes back as it was");
    for (int i = 14; i < 32; i++) CHECK(c.gpr[i] == 0x1000u + i, "r%d is kept", i);
    return c.gpr[3];
}
static uint32_t s_code[3];
template <int I> static void lifted_fn(ppu_context* c) { exec(c, s_code[I]); }

// ---- the world -----------------------------------------------------------------------------------------------------------

struct Known { uint32_t write, draw, get, block, next, publish, take, five, three; };
static const Known kVersions[] = {                 // read in the disassembly
    {0x45D5EC, 0xEA7DE0, 0xEA7BC4, 0x180, 0x484, 0x28FB88, 0, 0xBD5134, 0xBD51FC},
    {0x45D5F0, 0xEA7DE0, 0xEA7BC4, 0x180, 0x484, 0x28FB8C, 0, 0xBD5134, 0xBD51FC},
    {0x4E11E4, 0xFADB4C, 0xFAD92C, 0x1B0, 0x514, 0x2CAE54, 0, 0xCBD178, 0xCBD240},
    {0x3EEED4, 0xD4BFB8, 0xD4BDB4, 0x1E8, 0x5BC, 0x2385D0, 0, 0xA8BA58, 0xA8BB0C},
    {0x3EF904, 0xD4E0D0, 0xD4DECC, 0x1E8, 0x5BC, 0x238730, 0, 0xA8DB9C, 0xA8DC50}};
static Known s_k;
static gt5_stepblend_places s_b;

static const int N = 40, PLAYERS = 2;
static const uint32_t REND = MINE, IMPL = MINE + 0x100, LISTS = MINE + 0x1000, MODEL = MINE + 0x3000, SHAPE = MINE + 0x3100, SHAPES = MINE + 0x3200,
                      TABLE = MINE + 0x3300, PHYS = MINE + 0x3800, LISTER = MINE + 0x3900, OPDS = MINE + 0x3A00, VTS = MINE + 0x3C00, ARGS = MINE + 0x3E00,
                      GOT = MINE + 0x4000, ZERO = MINE + 0x4800, HANDLE = MINE + 0x4900, SHOWN = MINE + 0x5000;
static int s_reset_step = -1;                      // thing 7 is put back in its place in this step

static gt5hf::Pose turned(double x, double y, double z, double about_x, double about_z)
{
    const double a = sin(about_x / 2), b = cos(about_x / 2), p = sin(about_z / 2), q = cos(about_z / 2);
    gt5hf::Pose r;
    r.q[0] = (float)(q * a); r.q[1] = (float)(p * a); r.q[2] = (float)(p * b); r.q[3] = (float)(q * b);
    r.p[0] = (float)x; r.p[1] = (float)y; r.p[2] = (float)z;
    return r;
}
// Most things stand. 3, 4 and 5 were hit (at 60, 30 and 5 m a second, turning up to 25 radians a second), 6 rocks, 7 flies and is
// put back. Between the steps too.
static gt5hf::Pose thing_at(int i, double n)
{
    const double t = n / 59.94;
    if (i == 3) return turned(10 + 60 * t, 1 + 0.1 * sin(t), 5, 25 * t, 0.3);
    if (i == 4) return turned(40, 2, 9 - 30 * t, 3 * t, 9 * t);
    if (i == 5) return turned(60 + 5 * t, 0.2, 9, 0, 6.3 * t);
    if (i == 6) return turned(70, 0, 3, 0.3 * sin(9 * t), 0);
    if (i == 7) return s_reset_step >= 0 && n > s_reset_step - 0.5 ? turned(90, 0, 0, 0, 0) : turned(120 + 20 * t, 3, 1, 5 * t, 0);
    return turned(100 + 3 * i, 0, -4, 0, 0.1 * i);
}
// As a step writes it: the same rotation, now and then with the other sign.
static gt5hf::Pose thing(int i, double n)
{
    gt5hf::Pose p = thing_at(i, n);
    if (i >= 3 && i <= 7 && n == floor(n) && ((int)n * 7 + i) % 3 == 0) for (float& q : p.q) q = -q;
    return p;
}
static float dial(int player, int k, double n)     // revs, speed ...: what the step writes, a line between two steps
{
    static const double at[6] = {6000, 55, 0.5, 0.2, 0.1, 0.7}, up[6] = {35, 0.25, 0.01, 0.004, 0.002, 0.003};
    return (float)(at[k] + player * 0.1 * at[k] + up[k] * (n < 0 ? 0 : fmod(n, 97.0)));     // (falls back: a change of gear)
}
static const uint32_t kField[6] = {0x08, 0x14, 0x1C, 0x20, 0x24, 0x2C};

static uint32_t block_of(int copy, int player) { return SHOWN + 0x44 + (uint32_t)copy * s_k.block + (uint32_t)player * s_k.next; }
static uint32_t state_size() { return s_k.next * 3 + 0x44; }
static std::vector<unsigned char> s_written[2];    // what the newest step wrote into each player's block

static void blend_step(ppu_context* c)
{
    const uint32_t o = (uint32_t)c->gpr[3], m = o + MET[0];
    if (!s_paused) {
        const uint32_t w = rd(m + 0x30), l = rd(m + 0x80);
        s_step_n++;
        state_write(STATES + 0x100 * w, s_world(s_step_n));
        s_state_step[w] = s_step_n;
        // the things: the game's own function, called as the race does
        s_mode = RUN;
        wr(ARGS + 0x30, m);
        method(s_b.write, REND, ARGS, PHYS);
        CHECK(rd(IMPL + 0xD4) == l && (rd(IMPL + 0xD0) >> l & 1), "the step's list is %u", l);
        for (int i = 0; i < N; i++) {
            const gt5hf::Pose p = thing(i, s_step_n);
            const uint32_t e = rd(IMPL + 0xA0 + 16 * l + 4) + 32 * i;
            for (int k = 0; k < 4; k++) CHECK(rf(e + 4 * k) == p.q[k], "thing %d as the step wrote it", i);
            for (int k = 0; k < 3; k++) CHECK(rf(e + 16 + 4 * k) == p.p[k], "thing %d as the step wrote it", i);
        }
        // the race display: its block, then the game's own hand-over
        const int copy = vm_base[SHOWN + 1];
        for (int p = 0; p < PLAYERS; p++) {
            const uint32_t b = block_of(copy, p);
            for (uint32_t k = 0; k < s_k.block; k++) vm_base[b + k] = (unsigned char)(k * 7 + s_step_n * 13 + p);
            for (int k = 0; k < 6; k++) wf(b + kField[k], dial(p, k, s_step_n));
            s_written[p].assign(vm_base + b, vm_base + b + s_k.block);
        }
        ppu_context h = fresh();
        h.gpr[3] = SHOWN;
        CHECK(gt5_pre_hud_publish(&h) == 0 && h.gpr[3] == SHOWN, "the game's function runs as well");
        s_mode = HUD;
        exec(&h, s_k.publish);
        s_mode = RUN;
        CHECK(vm_base[SHOWN + 2] == copy && vm_base[SHOWN + 1] != copy, "handed over");
        ppu_context r = fresh();                    // the game's own rings
        r.gpr[3] = m + 0x30; exec(&r, s_k.five);
        r.gpr[3] = m + 0x80; exec(&r, s_k.three);
    }
    meter_publish(o + MET[1]);
}
static void blend_take(ppu_context* c)
{
    const uint32_t m = (uint32_t)c->gpr[3] + MET[0];
    fake_take(c);
    wr(m + 0x84, rd(m + 0x88));
    const uint32_t l = rd(m + 0x84);
    wr(IMPL + 0xD8, rd(IMPL + 0xD0) >> l & 1 ? l : ~0u);
}
struct Drawn { gt5hf::Pose p[N]; int n; };
static Drawn s_drawn;
static double s_off_m, s_off_deg, s_off_dial;      // the largest errors
static long s_between, s_plain, s_dials, s_cuts;
static const char* s_what = "";

static void look_at_pass()
{
    s_mode = DRAW;
    s_drawn.n = 0;
    int last = -1;
    s_bl = [&](ppu_context* c) {
        const uint32_t sp = (uint32_t)c->gpr[1], q = (uint32_t)c->gpr[4], p = (uint32_t)c->gpr[5], m = (uint32_t)c->gpr[3];
        if (q > sp && p == q + 16 && m == p + 16 && s_drawn.n < N) {           // rotation and place to a matrix
            gt5hf::Pose& d = s_drawn.p[s_drawn.n++];
            for (int k = 0; k < 4; k++) d.q[k] = rf(q + 4 * k);
            for (int k = 0; k < 3; k++) d.p[k] = rf(p + 4 * k);
            last = s_drawn.n;
        }
        memset(vm_base + sp - 0x800, 0xAA, 0x800);                             // a function uses the stack below its caller's
        for (int k = 0x10; k < 0x18; k++) vm_base[sp + k] = 0xAA;              // ... its caller's place for the way back
        for (int k = 0x30; k < 0x70; k++) vm_base[sp + k] = 0xAA;              // ... and for arguments
        const uint32_t up = rd(sp + 4);                                        // ... the drawing's own caller's too, at any time
        for (int k = 0x30; k < 0x70; k++) vm_base[up + k] = 0xAA;
        for (int k = 3; k < 13; k++) c->gpr[k] = 0xAAAAAAAA;
        c->gpr[0] = 0xAAAAAAAA;
        for (int k = 0; k < 14; k++) c->fpr[k] = NAN;
        c->gpr[3] = ZERO;                                                      // the view's place and direction, or nothing
    };
    method(s_b.draw, IMPL, ZERO);
    s_mode = RUN;
    CHECK(last == N, "%s: %d of %d things are drawn", s_what, s_drawn.n, N);
}
static double turn_between(const gt5hf::Pose& a, const gt5hf::Pose& b)
{
    double d = 0;
    for (int i = 0; i < 4; i++) d += (double)a.q[i] * b.q[i];
    return 2 * acos(std::min(1.0, fabs(d))) * 180 / 3.14159265358979;
}
static bool s_blends = true;
static void blend_car(ppu_context* c)              // the car, and then everything else of the picture
{
    fake_car(c);
    const uint32_t m = ORG + MET[0];
    const int older = s_state_step[rd(m + 0x38)], newer = s_state_step[rd(m + 0x34)];
    const double a = rf(m + 0x90);
    std::vector<unsigned char> lists(vm_base + LISTS, vm_base + LISTS + 3 * 32 * N), impl(vm_base + IMPL, vm_base + IMPL + 0xE0);
    for (int pass = 0; pass < 2; pass++) {
        look_at_pass();
        for (int i = 0; i < N && s_drawn.n == N; i++) {
            const gt5hf::Pose is = s_drawn.p[i], end = thing(i, newer);
            const bool blended = s_blends && gt5_highfps_serial() && older != newer && a < 1.0;
            const bool cut = i == 7 && s_reset_step >= 0 && older < s_reset_step && newer >= s_reset_step;
            const gt5hf::Pose should = blended && !cut ? thing(i, older + (newer - older) * a) : end;
            double d = 0;
            for (int k = 0; k < 3; k++) d += (is.p[k] - should.p[k]) * (is.p[k] - should.p[k]);
            d = sqrt(d);
            const double deg = turn_between(is, should);
            if (blended && !cut) { s_off_m = std::max(s_off_m, d); s_off_deg = std::max(s_off_deg, deg); s_between++; }
            else { CHECK(memcmp(&is, &should, sizeof is) == 0, "%s: thing %d is off by %.3f m where the newest step is shown", s_what, i, d); s_plain++; s_cuts += cut; }
            // (4 tumbles about two axes: a blend is a tenth of a degree off there, two when it goes back before its step)
            CHECK(d < 0.003 && deg < 0.2, "%s: thing %d is off by %.4f m, %.2f degrees (step %d to %d, %.3f)", s_what, i, d, deg, older, newer, a);
        }
    }
    CHECK(!memcmp(lists.data(), vm_base + LISTS, lists.size()) && !memcmp(impl.data(), vm_base + IMPL, impl.size()), "%s: the drawing writes into the game's lists", s_what);
    // the race display's update: before it, ours; then the game's own way to a block, and what it reads there
    const int copy = vm_base[SHOWN];
    std::vector<unsigned char> before(vm_base + SHOWN, vm_base + SHOWN + state_size());
    gt5_stepblend_hud(SHOWN);
    const bool blended = s_blends && gt5_highfps_serial() && older != newer && a < 1.0;
    for (int p = 0; p < PLAYERS; p++) {
        const uint32_t b = block_of(copy, p);
        for (int k = 0; k < 6; k++) {
            if (blended && older >= 1) {
                const double t = a > 0 ? a : 0, is = rf(b + kField[k]), should = dial(p, k, older) * (1 - t) + dial(p, k, newer) * t;
                s_off_dial = std::max(s_off_dial, fabs(is / should - 1));
                CHECK(fabs(is / should - 1) < 1e-5, "%s: player %d's dial %d shows %.4f instead of %.4f", s_what, p, k, is, should);
                s_dials++;
            }
            if (blended) memcpy(vm_base + b + kField[k], &before[b - SHOWN + kField[k]], 4);        // (for the comparison)
        }
    }
    CHECK(!memcmp(before.data(), vm_base + SHOWN, before.size()), "%s: something else of the race display is changed", s_what);
    if (blended) gt5_stepblend_hud(SHOWN);
}
static void blend_end(ppu_context*)                // the display's own taking, at a picture's end
{
    ppu_context h = fresh();
    h.gpr[3] = SHOWN;
    s_mode = HUD;
    exec(&h, s_k.take);
    s_mode = RUN;
    if (!s_step_n) return;
    for (int which : {0, 2})                       // its copy, and the one the next step goes on from: as the newest step wrote them
        for (int p = 0; p < PLAYERS; p++)
            CHECK(!memcmp(s_written[p].data(), vm_base + block_of(vm_base[SHOWN + which], p), s_k.block), "%s: copy %d of player %d isn't the step's", s_what, which, p);
}

static uint32_t opd_for(int i, std::function<void(ppu_context*)> f)
{
    const uint32_t code = MINE + 0xF0000 + 16 * i, opd = OPDS + 8 * i;
    s_mine[code] = f;
    wr(opd, code); wr(opd + 4, 0);
    return opd;
}
static void set_up()                               // the objects the game's functions work on, as the disassembly has them
{
    memset(vm_base + MINE, 0, 0xA0000);
    wr(REND + 8, IMPL);
    vm_base[IMPL + 0x14] = 1;
    wr(IMPL + 8, MODEL); wr(IMPL + 0xC, IMPL + 0x9C);
    for (int i = 0; i < 3; i++) { const uint32_t v = IMPL + 0xA0 + 16 * i, l = LISTS + 32 * N * i; wr(v + 4, l); wr(v + 8, l + 32 * N); wr(v + 12, l + 32 * N); }
    // vtables: the part's, from the executable; the physics', the test's own
    const gt5_find_segs* s = gt5_find_segments();
    const uint32_t slot = gt5_find_word(s_b.get, s->data_lo, s->data_hi);
    CHECK(slot != 0, "the part's vtable");
    wr(IMPL + 0x9C, slot - 0xC);
    wr(MODEL + 0x30, TABLE); wr(MODEL + 0xA4, SHAPES); wr(SHAPES, SHAPE); wf(SHAPE + 0x20, 1e6);
    wr(PHYS, VTS); wr(LISTER, VTS + 0x80);
    const uint32_t list = opd_for(0, [](ppu_context* c) { c->gpr[3] = LISTER; });
    wr(VTS + 0x30, list); wr(VTS + 0x34, list);
    wr(VTS + 0x80 + 8, opd_for(1, [](ppu_context* c) { c->gpr[3] = N; }));
    wr(VTS + 0x80 + 0xC, opd_for(2, [](ppu_context* c) {
        const int i = (int)c->gpr[4];
        const uint32_t out = (uint32_t)c->gpr[5];
        const gt5hf::Pose p = thing(i, s_step_n), was = thing(i, s_step_n - 1);
        for (int k = 0; k < 4; k++) wf(GOT + 4 * k, p.q[k]);
        for (int k = 0; k < 3; k++) wf(GOT + 16 + 4 * k, p.p[k]);
        wr(out, 0); wr(out + 4, GOT); wr(out + 8, GOT + 16);
        c->gpr[3] = s_step_n <= 1 || memcmp(&p, &was, sizeof p) != 0;          // 0: not moved, the writer copies the last list's
        for (int k = 4; k < 13; k++) c->gpr[k] = 0xAAAAAAAA;
    }));
    wr(HANDLE, SHOWN);
    vm_base[SHOWN] = 0; vm_base[SHOWN + 1] = 1; vm_base[SHOWN + 2] = 2; vm_base[SHOWN + 3] = PLAYERS;
}
static void start_race()
{
    reset_game();
    set_up();
    const uint32_t r = ORG + MET[0] + 0x80;
    wr(r, 2); wr(r + 4, 0); wr(r + 8, 1);
    s_step_n = 0;
}
static void a_race(const char* what, int want, int pictures, double draw_lo, double draw_hi, double card = 900, int reset = -1, bool stops = false)
{
    s_what = what;
    s_reset_step = reset;
    start_race();
    s_want = want;
    s_off_m = s_off_deg = s_off_dial = 0;
    s_between = s_plain = s_dials = s_cuts = 0;
    World w;
    w.lag = [](int) { return rnd(40, 250); };
    const auto s = race(w, pictures, [=](int) { return rnd(draw_lo, draw_hi); }, [=](int) { return rnd(100, card); }, [=](int i) { s_paused = stops && i % 200 > 120; });
    printf("  %-44s %6.1f a second: %6ld blended, %6ld as they are; at most %.1f mm, %.2f degrees, dials %.1e\n", what, rate(s, s.size() / 4), s_between, s_plain,
           s_off_m * 1000, s_off_deg, s_off_dial);
}

static void run_all(bool off)
{
    s_world = [](int n) { return pose(speed_x(n)); };
    const int f = gt5_stepblend_find(&s_b);
    CHECK(f == 3, "found: %d", f);
    if (f != 3) return;
    int same = 0;
    for (const Known& k : kVersions)
        if (rd(s_b.write) == k.write && rd(s_b.draw) == k.draw && rd(s_b.get) == k.get && s_b.block == k.block && s_b.next == k.next && rd(k.publish) >> 16 == 0xF821 &&
            (rd(k.five) == 0x81030000 && rd(k.three) == 0x81430000)) { s_k = k; same++; }
    CHECK(same == 1, "one version's places: %08X %08X %08X, %X %X", rd(s_b.write), rd(s_b.draw), rd(s_b.get), s_b.block, s_b.next);
    if (same != 1) return;
    // the display's taking: lbz +0 and +2, stb +2 and +0 of the same register, near the hand-over; its first instruction
    for (uint32_t a = s_k.publish - 0x1000; a < s_k.publish && !s_k.take; a += 4) {
        std::set<uint32_t> n;
        for (int k = 0; k < 12; k++) n.insert(rd(a + 4 * k) & 0xFC1FFFFF);
        for (uint32_t r = 14; r < 32; r++)
            if (n.count(0x88000000 | r << 16) && n.count(0x88000002 | r << 16) && n.count(0x98000000 | r << 16) && n.count(0x98000002 | r << 16)) s_k.take = a;
    }
    CHECK(s_k.take != 0, "the display's taking");
    while (s_k.take && rd(s_k.take) >> 16 != 0xF821) s_k.take -= 4;
    printf("  things: written %08X, drawn %08X, asked %08X; the race display: block %X, taken %08X\n", rd(s_b.write), rd(s_b.draw), rd(s_b.get), s_b.block, s_k.take);
    const uint32_t opds[] = {s_p.step, s_p.take, s_p.end, s_p.car, s_screens[0], s_screens[1], s_screens[2], s_b.write, s_b.draw, s_b.get};
    void (*const fakes[])(ppu_context*) = {blend_step, blend_take, blend_end, blend_car, fake_screen, fake_screen, fake_screen, lifted_fn<0>, lifted_fn<1>, lifted_fn<2>};
    uint32_t code[10];
    for (int i = 0; i < 10; i++) { code[i] = rd(opds[i]); function_table[i].addr = code[i]; function_table[i].func = fakes[i]; }
    function_table_count = 10;
    for (int i = 0; i < 3; i++) s_code[i] = code[7 + i];
    s_hud_bl = [](ppu_context* c) {                // a copy inside the state, or a lock
        const uint32_t to = (uint32_t)c->gpr[3], from = (uint32_t)c->gpr[4], n = (uint32_t)c->gpr[5];
        if (n == s_k.block && to > SHOWN && from > SHOWN && to < SHOWN + state_size() && from < SHOWN + state_size()) memcpy(vm_base + to, vm_base + from, n);
    };

    s_want = 0;
    s_loaded_fn();
    for (int i = 0; i < 10; i++) CHECK(rd(opds[i]) == code[i], "place %d is touched at 60", i);
    a_race("60, as the game has it", 0, 200, 4000, 7000);
    CHECK(!s_between && s_hud_asked == 0, "nothing in between at 60");
    s_want = 144000;
    s_changed("GT5_SPEED", "", "144", nullptr);
    s_blends = !off;
    for (int i = 7; i < 10; i++) CHECK((rd(opds[i]) == opds[i]) == !off, "place %d %s", i, off ? "is wrapped" : "isn't wrapped");
    CHECK(s_hud_asked == !off, "the race display's update is asked for");
    a_race("144", 144000, 1500, 2500, 5000);
    a_race("240", 240000, 2500, 1000, 3000);
    a_race("90", 90000, 800, 4000, 9000);
    a_race("no limit", -1, 3000, 900, 1500);
    a_race("120, long waits for the card", 120000, 1200, 1000, 3000, 6000);
    a_race("120, thing 7 is put back", 120000, 900, 2000, 4000, 900, 200);
    CHECK(off || s_cuts > 0, "the put back thing was looked at");
    a_race("120, the race stands and goes on", 120000, 1200, 2000, 4000, 900, -1, true);
    a_race("60 again", 0, 200, 4000, 7000);
    CHECK(!s_between, "nothing in between at 60");
    CHECK(s_ran > 1000000, "the test itself: the game's code ran (%ld)", s_ran);
}

int main(int argc, char** argv)
{
    if (argc < 2) { printf("test_stepblend <EBOOT.elf> [off]\n"); return 2; }
    const bool off = argc > 2 && !strcmp(argv[2], "off");
#ifdef _WIN32
    _putenv_s("GT5_STEP_BLEND", off ? "0" : "");
#else
    if (off) setenv("GT5_STEP_BLEND", "0", 1); else unsetenv("GT5_STEP_BLEND");
#endif
    vm_base = (unsigned char*)calloc(1, RAM);
    executable(argv[1]);
    if (!s_bad) run_all(off);
    if (s_bad) printf("%d of %d WRONG\n", s_bad, s_checks);
    else printf("ok, %d checks\n", s_checks);
    return s_bad != 0;
}
