// ppc_run.h - runs functions of the game's executable, one instruction after the other, for tests without the game. One thread, plain
// integer and floating point code, no vectors. From the interpreter in test_menuclock.cpp; here calls go into the functions they name.
// PPC_VECTORS defined before it: with the vectors of ppc_vec.h. The test provides: vm_base (4 GB of guest memory that is there when
// touched), ppc_enter (true: it has done the call itself) and ppc_syscall (r11 its number).
#pragma once
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "ppu_context.h"
extern "C" uint8_t* vm_base;
static bool ppc_enter(uint32_t to, ppu_context* c);
static bool ppc_syscall(ppu_context* c);
static bool ppc_stop;                       // an instruction it doesn't know, or the test wants out
static uint32_t rd(uint32_t ea) { uint32_t v; memcpy(&v, vm_base + ea, 4); return __builtin_bswap32(v); }
static void wr(uint32_t ea, uint32_t v) { v = __builtin_bswap32(v); memcpy(vm_base + ea, &v, 4); }
static double rf(uint32_t ea) { const uint32_t u = rd(ea); float f; memcpy(&f, &u, 4); return f; }
static void wf(uint32_t ea, double d) { const float f = (float)d; uint32_t u; memcpy(&u, &f, 4); wr(ea, u); }
static uint64_t c_ca;
static void ppc_run(uint32_t pc, ppu_context* c);
static void ppc_call(uint32_t to, ppu_context* c) { if (!ppc_enter(to, c)) ppc_run(to, c); }
static uint64_t rot(uint64_t v, unsigned n) { n &= 63; return n ? v << n | v >> (64 - n) : v; }
static uint64_t mask64(unsigned b, unsigned e)
{
    const uint64_t x = ~0ull >> b, y = ~0ull << (63 - e);
    return b <= e ? x & y : x | y;
}
static double dbl(uint64_t u) { double d; memcpy(&d, &u, 8); return d; }
static uint64_t raw(double d) { uint64_t u; memcpy(&u, &d, 8); return u; }

#ifdef PPC_VECTORS
#include "ppc_vec.h"
#else
static bool ppc_vec(uint32_t, uint32_t, ppu_context*) { return false; }
#endif

static void ppc_run(uint32_t pc, ppu_context* c)
{
    const uint64_t back = c->lr, sp = c->gpr[1];           // done when it is back there, with the stack as it was
    const uint32_t first = pc;
    uint64_t* const r = c->gpr;
    double* const f = c->fpr;
    auto ea_ok = [](uint32_t) { return true; };
    auto set_cr = [&](unsigned bf, int v) { c->cr = (c->cr & ~(0xFu << (28 - 4 * bf))) | (uint32_t)(v < 0 ? 8 : v > 0 ? 4 : 2) << (28 - 4 * bf); };
    auto cr0 = [&](uint64_t v) { set_cr(0, (int64_t)v < 0 ? -1 : v != 0); };
    auto r64 = [&](uint32_t ea) { return (uint64_t)rd(ea) << 32 | rd(ea + 4); };
    auto w64 = [&](uint32_t ea, uint64_t v) { wr(ea, (uint32_t)(v >> 32)); wr(ea + 4, (uint32_t)v); };
    for (unsigned long long n = 0; !(pc == (uint32_t)back && r[1] == sp); n++) {
        if (n > 400000000ull || pc < 0x10000 || pc >= 0x02000000 || ppc_stop) {
            if (!ppc_stop) {
                printf("  the interpreter got lost at %08X (from %08X), called by", pc, first);
                uint32_t f = (uint32_t)r[1];
                for (int k = 0; k < 30 && f >= 0x10000 && f < 0xF0000000u; k++) { const uint32_t up = rd(f + 4); if (up <= f || up - f > 0x10000) break; printf(" %08X", rd(up + 20)); f = up; }
                printf("\n");
            }
            ppc_stop = true;
            break;
        }
        const uint32_t w = rd(pc), op = w >> 26, t = w >> 21 & 31, a = w >> 16 & 31, b = w >> 11 & 31, x = w >> 1 & 0x3FF;
        const int64_t si = (int16_t)w;
        const uint32_t d = (uint32_t)((a ? r[a] : 0) + (uint64_t)si), ds = (uint32_t)((a ? r[a] : 0) + (uint64_t)(int64_t)(int16_t)(w & 0xFFFC));
        const uint32_t ix = (uint32_t)((a ? r[a] : 0) + r[b]);
        uint32_t next = pc + 4;
        bool ok = true;
        auto rc = [&](uint64_t v) { if (w & 1) cr0(v); };
        switch (op) {
        case 7: r[t] = (uint64_t)((int64_t)r[a] * si); break;
        case 8: c_ca = (uint64_t)si >= r[a]; r[t] = (uint64_t)si - r[a]; break;
        case 10: { const unsigned bf = w >> 23 & 7; const uint64_t u = w & 0xFFFF, v = w >> 21 & 1 ? r[a] : (uint32_t)r[a]; set_cr(bf, v < u ? -1 : v > u); break; }
        case 11: { const unsigned bf = w >> 23 & 7; const int64_t v = w >> 21 & 1 ? (int64_t)r[a] : (int32_t)r[a]; set_cr(bf, v < si ? -1 : v > si); break; }
        case 12: case 13: { const uint64_t v = r[a] + (uint64_t)si; c_ca = v < r[a]; r[t] = v; if (op == 13) cr0(v); break; }
        case 14: r[t] = (a ? r[a] : 0) + (uint64_t)si; break;
        case 15: r[t] = (a ? r[a] : 0) + (uint64_t)(si * 65536); break;
        case 16: {
            const uint32_t bo = t, bi = a;
            if (!(bo & 4)) c->ctr--;
            const bool ctr_ok = (bo & 4) || ((c->ctr != 0) != !!(bo & 2)), cond = (bo & 16) || ((c->cr >> (31 - bi) & 1) == (bo >> 3 & 1));
            if (ctr_ok && cond) next = pc + (uint32_t)(int32_t)(int16_t)(w & 0xFFFC);
            if (w & 1) ok = false;
            break;
        }
        case 18: {
            int32_t o = (int32_t)(w & 0x03FFFFFC);
            if (o & 0x02000000) o -= 0x04000000;
            const uint32_t to = pc + (uint32_t)o;
            if (w & 1) { c->lr = pc + 4; ppc_call(to, c); if (ppc_stop) return; next = pc + 4; }
            else if (to - first > 0x8000u && ppc_enter(to, c)) { if (ppc_stop) return; next = (uint32_t)c->lr; }      // the last call of a function: a jump
            else next = to;
            break;
        }
        case 19:
            if (x == 16 || x == 528) {
                const uint32_t bo = t, bi = a;
                const bool cond = (bo & 16) || ((c->cr >> (31 - bi) & 1) == (bo >> 3 & 1));
                if (!cond) break;
                if (x == 16) { next = (uint32_t)c->lr; break; }
                const uint32_t to = (uint32_t)c->ctr;
                if (w & 1) c->lr = pc + 4;
                if (w & 1) { ppc_call(to, c); if (ppc_stop) return; next = pc + 4; }
                else if (ppc_enter(to, c)) { if (ppc_stop) return; next = (uint32_t)c->lr; }                              // through a stub into another part of the program
                else next = to;
            } else if (x == 150) {}
            else if (x == 0) c->cr = (c->cr & ~(0xFu << (28 - (t & 28)))) | (c->cr >> (28 - (a & 28)) & 15) << (28 - (t & 28));      // mcrf
            else if (x == 449 || x == 193 || x == 289 || x == 257 || x == 33) {
                const uint32_t p = c->cr >> (31 - a) & 1, q = c->cr >> (31 - b) & 1;
                const uint32_t v = x == 449 ? p | q : x == 193 ? p ^ q : x == 289 ? !(p ^ q) : x == 257 ? p & q : !(p | q);
                c->cr = (c->cr & ~(1u << (31 - t))) | v << (31 - t);
            } else ok = false;
            break;
        case 17: if (!ppc_syscall(c)) ok = false; break;
        case 20: case 21: case 23: {
            const unsigned sh = op == 23 ? (unsigned)(r[b] & 31) : b, mb = w >> 6 & 31, me = w >> 1 & 31;
            const uint32_t v = (uint32_t)r[t], q = sh ? v << sh | v >> (32 - sh) : v;
            const uint64_t m = mask64(32 + mb, 32 + me), both = (uint64_t)q << 32 | q;
            r[a] = op != 20 ? both & m : (both & m) | (r[a] & ~m);
            rc((uint64_t)(int64_t)(int32_t)r[a]);
            break;
        }
        case 24: r[a] = r[t] | (w & 0xFFFF); break;
        case 25: r[a] = r[t] | (uint64_t)(w & 0xFFFF) << 16; break;
        case 26: r[a] = r[t] ^ (w & 0xFFFF); break;
        case 27: r[a] = r[t] ^ (uint64_t)(w & 0xFFFF) << 16; break;
        case 28: r[a] = r[t] & (w & 0xFFFF); cr0(r[a]); break;
        case 29: r[a] = r[t] & (uint64_t)(w & 0xFFFF) << 16; cr0(r[a]); break;
        case 30: {
            const unsigned sh = b | (w & 2) << 4, m6 = (w >> 6 & 31) | (w & 0x20), kind = w >> 2 & 7;
            const uint64_t q = rot(r[t], sh);
            if (kind == 0) r[a] = q & mask64(m6, 63);
            else if (kind == 1) r[a] = q & mask64(0, m6);
            else if (kind == 2) r[a] = q & mask64(m6, 63 - sh);
            else if (kind == 3) { const uint64_t m = mask64(m6, 63 - sh); r[a] = (q & m) | (r[a] & ~m); }
            else ok = false;
            rc(r[a]);
            break;
        }
        case 31:
            switch (x) {
            case 0: { const unsigned bf = w >> 23 & 7; const bool l = w >> 21 & 1; const int64_t p = l ? (int64_t)r[a] : (int32_t)r[a], q = l ? (int64_t)r[b] : (int32_t)r[b]; set_cr(bf, p < q ? -1 : p > q); break; }
            case 32: { const unsigned bf = w >> 23 & 7; const bool l = w >> 21 & 1; const uint64_t p = l ? r[a] : (uint32_t)r[a], q = l ? r[b] : (uint32_t)r[b]; set_cr(bf, p < q ? -1 : p > q); break; }
            case 266: r[t] = r[a] + r[b]; rc(r[t]); break;
            case 40: r[t] = r[b] - r[a]; rc((uint64_t)(int64_t)(int32_t)r[t]); break;
            case 104: r[t] = 0 - r[a]; rc(r[t]); break;
            case 235: r[t] = (uint64_t)((int64_t)(int32_t)r[a] * (int32_t)r[b]); rc(r[t]); break;
            case 233: r[t] = r[a] * r[b]; rc(r[t]); break;
            case 28: r[a] = r[t] & r[b]; rc((uint64_t)(int64_t)(int32_t)r[a]); break;
            case 60: r[a] = r[t] & ~r[b]; rc((uint64_t)(int64_t)(int32_t)r[a]); break;
            case 444: r[a] = r[t] | r[b]; rc((uint64_t)(int64_t)(int32_t)r[a]); break;
            case 412: r[a] = r[t] | ~r[b]; rc(r[a]); break;
            case 124: r[a] = ~(r[t] | r[b]); rc(r[a]); break;
            case 316: r[a] = r[t] ^ r[b]; rc((uint64_t)(int64_t)(int32_t)r[a]); break;
            case 24: { const unsigned s = r[b] & 63; r[a] = s > 31 ? 0 : (uint32_t)r[t] << s; rc(r[a]); break; }
            case 536: { const unsigned s = r[b] & 63; r[a] = s > 31 ? 0 : (uint32_t)r[t] >> s; rc(r[a]); break; }
            case 824: { const int32_t v = (int32_t)r[t]; c_ca = v < 0 && b && ((uint32_t)v & ((1u << b) - 1u)); r[a] = (uint64_t)(int64_t)(v >> b); rc(r[a]); break; }
            case 826: case 827: r[a] = (uint64_t)((int64_t)r[t] >> (b | (w & 2) << 4)); rc(r[a]); break;
            case 986: r[a] = (uint64_t)(int64_t)(int32_t)r[t]; rc(r[a]); break;
            case 922: r[a] = (uint64_t)(int64_t)(int16_t)r[t]; rc(r[a]); break;
            case 954: r[a] = (uint64_t)(int64_t)(int8_t)r[t]; rc(r[a]); break;
            case 339: r[t] = b == 0 ? (a == 8 ? c->lr : a == 9 ? c->ctr : 0) : 0; break;
            case 467: if (a == 8) c->lr = r[t]; else if (a == 9) c->ctr = r[t]; break;
            case 23: r[t] = rd(ix); break;
            case 87: r[t] = vm_base[ix]; break;
            case 21: r[t] = r64(ix); break;
            case 151: wr(ix, (uint32_t)r[t]); break;
            case 149: w64(ix, r[t]); break;
            case 535: f[t] = rf(ix); break;
            case 663: wf(ix, f[t]); break;
            case 983: wr(ix, (uint32_t)raw(f[t])); break;
            case 26: r[a] = (uint32_t)r[t] ? (uint64_t)__builtin_clz((uint32_t)r[t]) : 32; rc(r[a]); break;
            case 58: r[a] = r[t] ? (uint64_t)__builtin_clzll(r[t]) : 64; rc(r[a]); break;
            case 459: case 491: { const int64_t p = (int32_t)r[a], q = (int32_t)r[b]; r[t] = q ? x == 459 ? (uint64_t)((uint32_t)p / (uint32_t)q) : (uint64_t)(p / q) : 0; break; }
            case 457: case 489: r[t] = r[b] ? x == 457 ? r[a] / r[b] : (uint64_t)((int64_t)r[a] / (int64_t)r[b]) : 0; break;
            case 11: r[t] = (uint64_t)(uint32_t)r[a] * (uint32_t)r[b] >> 32; break;
            case 75: r[t] = (uint64_t)((int64_t)(int32_t)r[a] * (int32_t)r[b] >> 32); rc(r[t]); break;
            case 27: { const unsigned s = r[b] & 127; r[a] = s > 63 ? 0 : r[t] << s; rc(r[a]); break; }
            case 539: { const unsigned s = r[b] & 127; r[a] = s > 63 ? 0 : r[t] >> s; rc(r[a]); break; }
            case 792: { const unsigned s = r[b] & 63; r[a] = (uint64_t)(int64_t)((int32_t)r[t] >> (s > 31 ? 31 : s)); rc(r[a]); break; }
            case 202: case 234: case 138: case 200: case 232: case 136: case 10: case 8: {    // the ones with a carry: p + q + carry
                const uint64_t p = x == 200 || x == 232 || x == 136 || x == 8 ? ~r[a] : r[a];
                const uint64_t q = x == 202 || x == 200 ? 0 : x == 234 || x == 232 ? ~0ull : r[b];
                const unsigned __int128 v = (unsigned __int128)p + q + (x == 10 ? 0 : x == 8 ? 1 : c_ca);
                r[t] = (uint64_t)v; c_ca = (uint64_t)(v >> 64); rc(r[t]); break; }
            case 279: r[t] = (uint64_t)(vm_base[ix] << 8 | vm_base[ix + 1]); break;
            case 407: vm_base[ix] = (unsigned char)(r[t] >> 8); vm_base[ix + 1] = (unsigned char)r[t]; break;
            case 215: vm_base[ix] = (unsigned char)r[t]; break;
            case 84: r[t] = r64(ix); break;
            case 214: w64(ix, r[t]); set_cr(0, 0); break;
            case 4: case 68: case 246: case 278: case 86: case 54: break;     // traps, cache hints
            case 1014: memset(vm_base + (ix & ~127u), 0, 128); break;     // dcbz
            case 20: r[t] = rd(ix); break;                          // lwarx, stwcx.: one thread
            case 150: wr(ix, (uint32_t)r[t]); set_cr(0, 0); break;
            case 598: break;                                        // sync
            case 19: r[t] = c->cr; break;                           // mfcr, mtcrf
            case 144: for (int i = 0; i < 8; i++) if (w >> (19 - i) & 1) c->cr = (c->cr & ~(0xFu << (28 - 4 * i))) | ((uint32_t)r[t] & 0xFu << (28 - 4 * i)); break;
            default: ok = false;
            }
            break;
        case 32: case 33: if (ea_ok(d)) r[t] = rd(d); if (op == 33) r[a] = d; break;
        case 34: if (ea_ok(d)) r[t] = vm_base[d]; break;
        case 36: case 37: if (ea_ok(d)) wr(d, (uint32_t)r[t]); if (op == 37) r[a] = d; break;
        case 38: if (ea_ok(d)) vm_base[d] = (unsigned char)r[t]; break;
        case 35: if (ea_ok(d)) r[t] = vm_base[d]; r[a] = d; break;
        case 39: if (ea_ok(d)) vm_base[d] = (unsigned char)r[t]; r[a] = d; break;
        case 3: case 2: break;
        case 40: if (ea_ok(d)) r[t] = (uint64_t)(vm_base[d] << 8 | vm_base[d + 1]); break;
        case 44: if (ea_ok(d)) { vm_base[d] = (unsigned char)(r[t] >> 8); vm_base[d + 1] = (unsigned char)r[t]; } break;
        case 48: case 49: if (ea_ok(d)) f[t] = rf(d); if (op == 49) r[a] = d; break;
        case 50: if (ea_ok(d)) f[t] = dbl(r64(d)); break;
        case 52: case 53: if (ea_ok(d)) wf(d, f[t]); if (op == 53) r[a] = d; break;
        case 54: if (ea_ok(d)) w64(d, raw(f[t])); break;
        case 58: if (ea_ok(ds)) r[t] = (w & 3) == 2 ? (uint64_t)(int64_t)(int32_t)rd(ds) : r64(ds); if ((w & 3) == 1) r[a] = ds; break;
        case 62: if (ea_ok(ds)) w64(ds, r[t]); if (w & 1) r[a] = ds; break;
        case 59: case 63: {
            const unsigned m = w >> 6 & 31, xo = w >> 1 & 31;
            double v = 0;
            if (xo == 18) v = f[a] / f[b];
            else if (xo == 20) v = f[a] - f[b];
            else if (xo == 21) v = f[a] + f[b];
            else if (xo == 22) v = sqrt(f[b]);
            else if (xo == 25) v = f[a] * f[m];
            else if (xo == 28) v = f[a] * f[m] - f[b];
            else if (xo == 29) v = f[a] * f[m] + f[b];
            else if (xo == 30) v = -(f[a] * f[m] - f[b]);
            else if (xo == 31) v = -(f[a] * f[m] + f[b]);
            else if (op == 63 && xo == 23) v = f[a] >= 0.0 ? f[m] : f[b];
            else if (op == 63 && (x == 0 || x == 32)) { const unsigned bf = w >> 23 & 7; if (f[a] != f[a] || f[b] != f[b]) c->cr = (c->cr & ~(0xFu << (28 - 4 * bf))) | 1u << (28 - 4 * bf); else set_cr(bf, f[a] < f[b] ? -1 : f[a] > f[b]); break; }
            else if (op == 63 && x == 12) v = (float)f[b];
            else if (op == 63 && x == 72) v = f[b];
            else if (op == 63 && x == 40) v = -f[b];
            else if (op == 63 && x == 264) v = fabs(f[b]);
            else if (op == 63 && x == 136) v = -fabs(f[b]);
            else if (op == 63 && x == 846) v = (double)(int64_t)raw(f[b]);
            else if (op == 63 && (x == 815 || x == 814)) v = dbl((uint64_t)(int64_t)f[b]);
            else if (op == 63 && x == 15) v = dbl((uint64_t)(int64_t)(int32_t)f[b]);
            else { ok = false; break; }
            f[t] = op == 59 ? (double)(float)v : v;
            break;
        }
        default: ok = false;
        }
        if (!ok) ok = ppc_vec(w, ix, c);
        if (!ok) { printf("  an instruction the interpreter doesn't know: %08X at %08X (from %08X)\n", w, pc, first); ppc_stop = true; break; }
        pc = next;
    }
    c->lr = back;
}
