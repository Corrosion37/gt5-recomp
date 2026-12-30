// ppc_vec.h - vectors for ppc_run.h's interpreter: define PPC_VECTORS before ppc_run.h. The instructions the game's replay reader uses
// (test_replay_read.cpp), no more. The estimates (vrefp, vrsqrtefp) are worked out exactly here: the game's own refining steps come
// to the same numbers from either.
#pragma once
static uint8_t ppc_v[32][16];               // as in memory: the first byte is the leftmost
static uint32_t v_u(int r, int i) { uint32_t u; memcpy(&u, ppc_v[r] + 4 * i, 4); return __builtin_bswap32(u); }
static void v_su(int r, int i, uint32_t u) { u = __builtin_bswap32(u); memcpy(ppc_v[r] + 4 * i, &u, 4); }
static float v_f(int r, int i) { const uint32_t u = v_u(r, i); float f; memcpy(&f, &u, 4); return f; }
static void v_sf(int r, int i, float f) { uint32_t u; memcpy(&u, &f, 4); v_su(r, i, u); }

static bool ppc_vec(uint32_t w, uint32_t ix, ppu_context* c)
{
    const unsigned op = w >> 26, t = w >> 21 & 31, a = w >> 16 & 31, b = w >> 11 & 31, m = w >> 6 & 31;
    if (op == 41) { const uint32_t d = (uint32_t)(c->gpr[a] + (uint64_t)(int64_t)(int16_t)w); c->gpr[t] = (uint64_t)(vm_base[d] << 8 | vm_base[d + 1]); c->gpr[a] = d; return true; }     // lhzu
    if (op == 63 && (w >> 1 & 0x3FF) == 583) { c->fpr[t] = 0.0; return true; }      // mffs, mtfsf: the rounding stays as it is
    if (op == 63 && (w >> 1 & 0x3FF) == 711) return true;
    if (op == 31) {
        const uint32_t at = ix & ~15u;
        switch (w >> 1 & 0x3FF) {
        case 103: case 359: memcpy(ppc_v[t], vm_base + at, 16); return true;                       // lvx
        case 231: case 487: memcpy(vm_base + at, ppc_v[t], 16); return true;                       // stvx
        case 71: memcpy(ppc_v[t] + (ix & 12), vm_base + (ix & ~3u), 4); return true;               // lvewx, stvewx
        case 199: memcpy(vm_base + (ix & ~3u), ppc_v[t] + (ix & 12), 4); return true;
        case 519: case 775: { const unsigned n = 16 - (ix & 15); memset(ppc_v[t], 0, 16); memcpy(ppc_v[t], vm_base + ix, n); return true; }      // lvlx
        case 551: case 807: { const unsigned n = ix & 15; memset(ppc_v[t], 0, 16); memcpy(ppc_v[t] + 16 - n, vm_base + at, n); return true; }    // lvrx
        }
        return false;
    }
    if (op != 4) return false;
    uint8_t o[16];
    float f[4];
    uint32_t u[4];
    int kind = 0;                                                                                  // 1 bytes, 2 numbers, 3 words
    const unsigned x6 = w & 63, x = w & 0x7FF;
    if (x6 == 43) { kind = 1; for (int i = 0; i < 16; i++) { const unsigned k = ppc_v[m][i] & 31; o[i] = k < 16 ? ppc_v[a][k] : ppc_v[b][k - 16]; } }      // vperm
    else if (x6 == 44) { kind = 1; for (unsigned i = 0; i < 16; i++) { const unsigned k = i + (m & 15); o[i] = k < 16 ? ppc_v[a][k] : ppc_v[b][k - 16]; } }   // vsldoi
    else if (x6 == 46) { kind = 2; for (int i = 0; i < 4; i++) f[i] = fmaf(v_f(a, i), v_f(m, i), v_f(b, i)); }       // vmaddfp
    else if (x6 == 47) { kind = 2; for (int i = 0; i < 4; i++) f[i] = -fmaf(v_f(a, i), v_f(m, i), -v_f(b, i)); }     // vnmsubfp
    else if (x == 10) { kind = 2; for (int i = 0; i < 4; i++) f[i] = v_f(a, i) + v_f(b, i); }
    else if (x == 74) { kind = 2; for (int i = 0; i < 4; i++) f[i] = v_f(a, i) - v_f(b, i); }
    else if (x == 266) { kind = 2; for (int i = 0; i < 4; i++) f[i] = 1.0f / v_f(b, i); }
    else if (x == 330) { kind = 2; for (int i = 0; i < 4; i++) f[i] = 1.0f / sqrtf(v_f(b, i)); }
    else if (x == 394) { kind = 2; for (int i = 0; i < 4; i++) f[i] = exp2f(v_f(b, i)); }
    else if (x == 842) { kind = 2; for (int i = 0; i < 4; i++) f[i] = (float)(int32_t)v_u(b, i) / (float)(1u << a); }                    // vcfsx
    else if (x == 970) { kind = 3; for (int i = 0; i < 4; i++) { const double d = (double)v_f(b, i) * (double)(1u << a); u[i] = d != d ? 0u : d >= 2147483647.0 ? 0x7FFFFFFFu : d <= -2147483648.0 ? 0x80000000u : (uint32_t)(int32_t)d; } }
    else if (x == 652) { kind = 3; for (int i = 0; i < 4; i++) u[i] = v_u(b, a & 3); }                                                 // vspltw
    else if (x == 908) { kind = 3; for (int i = 0; i < 4; i++) u[i] = (uint32_t)(a & 16 ? (int)a - 32 : (int)a); }                         // vspltisw
    else if (x == 388) { kind = 3; for (int i = 0; i < 4; i++) u[i] = v_u(a, i) << (v_u(b, i) & 31); }
    else if (x == 1220) { kind = 3; for (int i = 0; i < 4; i++) u[i] = v_u(a, i) ^ v_u(b, i); }
    else if (x == 1156) { kind = 3; for (int i = 0; i < 4; i++) u[i] = v_u(a, i) | v_u(b, i); }
    else if (x == 1028) { kind = 3; for (int i = 0; i < 4; i++) u[i] = v_u(a, i) & v_u(b, i); }
    else if (x == 1092) { kind = 3; for (int i = 0; i < 4; i++) u[i] = v_u(a, i) & ~v_u(b, i); }
    else if (x == 140) { kind = 3; u[0] = v_u(a, 0); u[1] = v_u(b, 0); u[2] = v_u(a, 1); u[3] = v_u(b, 1); }                             // vmrghw
    else if (x == 396) { kind = 3; u[0] = v_u(a, 2); u[1] = v_u(b, 2); u[2] = v_u(a, 3); u[3] = v_u(b, 3); }
    if (kind == 1) memcpy(ppc_v[t], o, 16);
    else for (int i = 0; i < 4; i++) { if (kind == 2) v_sf((int)t, i, f[i]); else if (kind == 3) v_su((int)t, i, u[i]); }
    return kind != 0;
}
