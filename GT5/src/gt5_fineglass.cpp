// gt5_fineglass.cpp -- the water on a car's windows, drawn finer.
//
// GT5 keeps the water on a window as a grid of heights, 256x48 to 512x128 cells for a windscreen, moves it once a picture and
// colours it cell by cell: one texel a cell (the job "windowRender", native_w01603480.c). On a screen of today a cell is 4 to 6
// pixels wide, so a drop of two cells is two squares.
//
// The heights stay the game's: where a drop is, how it runs, what the wiper takes away. The colouring is done again here for a
// picture two to four times as fine in both directions, by the game's own rules (slope of the water, the window's shape, the
// mirrored view looked up in the surroundings' little picture, thickness as opacity) from heights read off a smooth surface
// through the grid (cubic B-spline) instead of from cell to cell, and with the surroundings' picture read smoothly.
// The renderers take
// that picture in place of the game's (runtime libs/video/rsx_finetex.h); the game's own is still written, so nothing it reads
// changes.
//
//   GT5_FINE_GLASS=1   on (off unless set; follows the menu)
//
// Runs on the thread of the job, before the job colours its first rows; a dry window costs a look over its heights.
// Needs AVX2 (as native_w01603480.c, which calls it, does): a build for an older processor never comes here.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// The job's own function is in this build (GT5/CMakeLists.txt, where native_w01603480.c is added): else nothing calls what is here.
extern "C" int gt5_fineglass_found(void)
{
#ifdef GT5_FINE_GLASS_JOB
    return 1;
#else
    return 0;
#endif
}

#if defined(__x86_64__) || defined(_M_X64)
#include <immintrin.h>

#include "rsx_finetex.h"

extern "C" uint8_t* vm_base;
extern "C" volatile unsigned g_gt5_settings_gen;
extern "C" int gt5_setting_int(const char* key, int def);

#define FG_FN __attribute__((target("avx2,fma"), noinline))
#define FG_IN __attribute__((target("avx2,fma"), always_inline)) static inline

namespace {

constexpr uint32_t kLs = 0x40000, kMaxW = 1024, kMaxH = 512;
constexpr int kPad = 16;                      // columns kept on either side of a row

inline uint32_t be32(const uint8_t* p) { uint32_t v; memcpy(&v, p, 4); return __builtin_bswap32(v); }
inline float bef(const uint8_t* p) { const uint32_t v = be32(p); float f; memcpy(&f, &v, 4); return f; }

struct Work {                                 // one a thread, grown as needed
    int16_t* h = nullptr;                     // the heights with a rim of two rows and kPad columns that repeats the edge
    uint8_t* wet = nullptr;                   // a block of 8 columns of a row: water in it or beside it
    float* col = nullptr;                     // the columns' weights [4][w], then a row's basis [2][12][w], then rows made of heights
    uint32_t* off = nullptr;                  // the columns' matrix offsets [w][4]
    size_t room = 0;
    ~Work() { free(h); free(wet); free(col); free(off); }
    bool take(uint32_t w, uint32_t hh)
    {
        const size_t need = (size_t)(w + 2 * kPad) * (hh + 4);
        if (need <= room) return true;
        free(h); free(wet); free(col); free(off);
        h = (int16_t*)malloc(need * 2);
        wet = (uint8_t*)malloc(need);
        col = (float*)malloc((size_t)(kMaxW + 2 * kPad) * 40 * sizeof(float));
        off = (uint32_t*)malloc((size_t)(kMaxW + 2 * kPad) * 4 * sizeof(uint32_t));
        room = h && wet && col && off ? need : 0;
        return room != 0;
    }
};
thread_local Work t_w;

struct Job {
    const uint8_t* ls;
    uint32_t w, h, col, row, base;            // the grid; the columns' and rows' records, the matrices
    const uint8_t* table;                     // 65 x 65 colours: the game's 64 x 64, the last column and row twice
    float eye[3], view[3][3], sx, sy, light;
};

// The matrix of a unit quaternion as the game makes it (native_w01603480.c, 0x5FC0).
void turn(const float q[4], float m[3][3])
{
    const float x2 = q[0] * 2.0f, y2 = q[1] * 2.0f, z2 = q[2] * 2.0f;
    const float xx = q[0] * x2, xy = q[1] * x2, xz = q[2] * x2, yy = q[1] * y2, yz = q[2] * y2, zz = q[2] * z2;
    const float wx = q[3] * x2, wy = q[3] * y2, wz = q[3] * z2;
    m[0][0] = 1.0f - yy - zz; m[0][1] = xy + wz; m[0][2] = xz - wy;
    m[1][0] = xy - wz; m[1][1] = 1.0f - xx - zz; m[1][2] = yz + wx;
    m[2][0] = xz + wy; m[2][1] = yz - wx; m[2][2] = 1.0f - xx - yy;
}

// One row's window shape: for each column the three directions and the place, each the mix of four matrices. out[12][stride].
FG_FN bool basis(const Job& j, uint32_t y, const float* cw, const uint32_t* off, float* out, uint32_t stride)
{
    const uint8_t* const e = j.ls + j.row + 32u * y;
    uint32_t eo[4]; float ew[4];
    for (int k = 0; k < 4; k++) { eo[k] = be32(e + 4 * k) + j.base; ew[k] = bef(e + 16 + 4 * k); }
    for (uint32_t x = 0; x < j.w;) {
        const uint32_t* const o = off + 4 * x;
        uint32_t n = x + 1;
        while (n < j.w && !memcmp(off + 4 * n, o, 16)) n++;                 // columns with the same four matrices
        float m[4][12];
        for (int k = 0; k < 4; k++) {
            const uint32_t a = o[k] + eo[k];
            if ((a & 15u) || a > kLs - 64u) return false;
            for (int r = 0; r < 4; r++) for (int c = 0; c < 3; c++) m[k][3 * r + c] = bef(j.ls + a + 16 * r + 4 * c) * ew[k];
        }
        for (int c = 0; c < 12; c++) {
            const __m256 m0 = _mm256_set1_ps(m[0][c]), m1 = _mm256_set1_ps(m[1][c]), m2 = _mm256_set1_ps(m[2][c]), m3 = _mm256_set1_ps(m[3][c]);
            float* const d = out + (size_t)c * stride + kPad;
            uint32_t i = x;
            for (; i + 8 <= n; i += 8)
                _mm256_storeu_ps(d + i, _mm256_fmadd_ps(m3, _mm256_loadu_ps(cw + 3 * stride + i), _mm256_fmadd_ps(m2, _mm256_loadu_ps(cw + 2 * stride + i),
                    _mm256_fmadd_ps(m1, _mm256_loadu_ps(cw + stride + i), _mm256_mul_ps(m0, _mm256_loadu_ps(cw + i))))));
            for (; i < n; i++) d[i] = m[0][c] * cw[i] + m[1][c] * cw[stride + i] + m[2][c] * cw[2 * stride + i] + m[3][c] * cw[3 * stride + i];
        }
        x = n;
    }
    for (int c = 0; c < 12; c++) {                                          // past both ends: the last column again
        float* const d = out + (size_t)c * stride + kPad;
        for (int i = 1; i <= kPad; i++) { d[-i] = d[0]; d[j.w - 1 + i] = d[j.w - 1]; }
    }
    return true;
}

void spline(float t, float v[4], float d[4])  // cubic B-spline: the value's and the slope's weights
{
    const float u = 1.0f - t;
    v[0] = u * u * u / 6.0f; v[1] = (3.0f * t * t * t - 6.0f * t * t + 4.0f) / 6.0f; v[2] = (3.0f * u * u * u - 6.0f * u * u + 4.0f) / 6.0f; v[3] = t * t * t / 6.0f;
    d[0] = -0.5f * u * u; d[1] = (3.0f * t * t - 4.0f * t) * 0.5f; d[2] = (-3.0f * t * t + 2.0f * t + 1.0f) * 0.5f; d[3] = 0.5f * t * t;
}

FG_IN __m256 inv_len(__m256 s) { return _mm256_rsqrt_ps(s); }   // 1 / sqrt to 12 bits: a sixtieth of a texel of the table below

// The colours of eight points: thickness (h4: four heights' sum), slopes, the window's directions there (B) and the way to the eye (V).
FG_IN __m256i eight(const Job& j, __m256 h4, __m256 nx, __m256 ny, const __m256* B, const __m256* V)
{
    const __m256 one = _mm256_set1_ps(1.0f), zero = _mm256_setzero_ps();
    __m256 o = _mm256_mul_ps(_mm256_max_ps(h4, zero), _mm256_set1_ps(j.light));
    o = _mm256_min_ps(_mm256_mul_ps(o, o), one);
    if (!_mm256_movemask_ps(_mm256_cmp_ps(o, _mm256_set1_ps(1.0f / 512.0f), _CMP_GT_OQ))) return _mm256_setzero_si256();
    const __m256 f = inv_len(_mm256_fmadd_ps(nx, nx, _mm256_fmadd_ps(ny, ny, one)));
    const __m256 n0 = _mm256_mul_ps(nx, f), n1 = _mm256_mul_ps(ny, f);
    __m256 N[3], R[3], T[3];
    for (int c = 0; c < 3; c++) N[c] = _mm256_fmadd_ps(B[6 + c], f, _mm256_fmadd_ps(B[3 + c], n1, _mm256_mul_ps(B[c], n0)));
    const __m256 d = _mm256_fmadd_ps(V[2], N[2], _mm256_fmadd_ps(V[1], N[1], _mm256_mul_ps(V[0], N[0])));
    for (int c = 0; c < 3; c++) R[c] = _mm256_fnmsub_ps(d, N[c], V[c]);
    __m256 l = _mm256_fmadd_ps(R[2], R[2], _mm256_fmadd_ps(R[1], R[1], _mm256_mul_ps(R[0], R[0])));
    l = inv_len(_mm256_max_ps(l, _mm256_set1_ps(1e-12f)));
    for (int c = 0; c < 3; c++)
        T[c] = _mm256_mul_ps(l, _mm256_fmadd_ps(_mm256_set1_ps(j.view[2][c]), R[2], _mm256_fmadd_ps(_mm256_set1_ps(j.view[1][c]), R[1],
                                                _mm256_mul_ps(_mm256_set1_ps(j.view[0][c]), R[0]))));
    const __m256 up = _mm256_add_ps(T[1], one);
    const __m256 g = inv_len(_mm256_max_ps(_mm256_fmadd_ps(T[0], T[0], _mm256_fmadd_ps(up, up, _mm256_mul_ps(T[2], T[2]))), _mm256_set1_ps(1e-12f)));
    // A texel's middle is half a texel in, and from there to the next one it is a straight line between the two: in 64ths of a texel.
    const __m256 k32 = _mm256_set1_ps(32.0f * 64.0f), top = _mm256_set1_ps(63.0f * 64.0f), half = _mm256_set1_ps(32.0f);
    const __m256i u = _mm256_cvtps_epi32(_mm256_min_ps(_mm256_max_ps(_mm256_sub_ps(_mm256_fmadd_ps(_mm256_mul_ps(T[0], g), k32, k32), half), zero), top));
    const __m256i v = _mm256_cvtps_epi32(_mm256_min_ps(_mm256_max_ps(_mm256_sub_ps(_mm256_fnmadd_ps(_mm256_mul_ps(T[2], g), k32, k32), half), zero), top));
    const __m256i iu = _mm256_srli_epi32(u, 6), iv = _mm256_srli_epi32(v, 6), m63 = _mm256_set1_epi32(63);
    const __m256i at = _mm256_add_epi32(iu, _mm256_mullo_epi32(iv, _mm256_set1_epi32(65)));       // j.table: 65 x 65, the last ones twice
    const long long* const tab = (const long long*)j.table;                                       // two neighbours at a time
    const __m256i lo = _mm256_i32gather_epi64((const long long*)tab, _mm256_castsi256_si128(at), 4), hi = _mm256_i32gather_epi64((const long long*)tab, _mm256_extracti128_si256(at, 1), 4);
    const long long* const tab1 = (const long long*)((const uint8_t*)tab + 65 * 4);
    const __m256i lo1 = _mm256_i32gather_epi64(tab1, _mm256_castsi256_si128(at), 4), hi1 = _mm256_i32gather_epi64(tab1, _mm256_extracti128_si256(at, 1), 4);
    const __m256i tu = _mm256_and_si256(u, m63), tv = _mm256_and_si256(v, m63);
    const __m256i wu = _mm256_mullo_epi32(_mm256_or_si256(_mm256_sub_epi32(_mm256_set1_epi32(64), tu), _mm256_slli_epi32(tu, 8)), _mm256_set1_epi32(0x00010001));
    const __m256i pair = _mm256_setr_epi8(0, 4, 1, 5, 2, 6, 3, 7, 8, 12, 9, 13, 10, 14, 11, 15, 0, 4, 1, 5, 2, 6, 3, 7, 8, 12, 9, 13, 10, 14, 11, 15);
    const __m256i op = _mm256_cvtps_epi32(_mm256_mul_ps(o, _mm256_set1_ps(32767.0f)));
    __m256i r[2];
    for (int s = 0; s < 2; s++) {
        const __m256i w32 = _mm256_cvtepu32_epi64(s ? _mm256_extracti128_si256(wu, 1) : _mm256_castsi256_si128(wu)), w64 = _mm256_or_si256(w32, _mm256_slli_epi64(w32, 32));
        const __m256i t32 = _mm256_cvtepu32_epi64(s ? _mm256_extracti128_si256(tv, 1) : _mm256_castsi256_si128(tv));
        const __m256i t64 = _mm256_shuffle_epi8(_mm256_slli_epi16(t32, 9), _mm256_setr_epi8(0, 1, 0, 1, 0, 1, 0, 1, 8, 9, 8, 9, 8, 9, 8, 9, 0, 1, 0, 1, 0, 1, 0, 1, 8, 9, 8, 9, 8, 9, 8, 9));
        const __m256i o32 = _mm256_cvtepu32_epi64(s ? _mm256_extracti128_si256(op, 1) : _mm256_castsi256_si128(op));
        const __m256i o64 = _mm256_shuffle_epi8(o32, _mm256_setr_epi8(0, 1, 0, 1, 0, 1, 0, 1, 8, 9, 8, 9, 8, 9, 8, 9, 0, 1, 0, 1, 0, 1, 0, 1, 8, 9, 8, 9, 8, 9, 8, 9));
        const __m256i x0 = _mm256_maddubs_epi16(_mm256_shuffle_epi8(s ? hi : lo, pair), w64), x1 = _mm256_maddubs_epi16(_mm256_shuffle_epi8(s ? hi1 : lo1, pair), w64);
        const __m256i c = _mm256_add_epi16(x0, _mm256_mulhrs_epi16(_mm256_sub_epi16(x1, x0), t64));
        r[s] = _mm256_srli_epi16(_mm256_add_epi16(_mm256_mulhrs_epi16(c, o64), _mm256_set1_epi16(32)), 6);
    }
    return _mm256_permute4x64_epi64(_mm256_packus_epi16(r[0], r[1]), 0xD8);
}

// The picture k times as fine in both directions. False: something isn't as expected, there is none.
FG_FN bool draw(const Job& j, Work& W, uint32_t k, uint8_t* out)
{
    const uint32_t w = j.w, stride = w + 2 * kPad, blocks = (w + 7) / 8;
    float* const cw = W.col;                                                // [4][stride]
    float* const bs = cw + 4 * (size_t)stride;                              // this row's shape, [12][stride]
    float* const hv = cw + 16 * (size_t)stride + kPad;                      // a fine row's heights and slopes down, at the cells
    float* const hd = hv + stride;
    for (uint32_t x = 0; x < w; x++) {
        const uint8_t* const r = j.ls + j.col + 32u * x;
        for (int q = 0; q < 4; q++) { W.off[4 * x + q] = be32(r + 4 * q); cw[(size_t)q * stride + x] = bef(r + 16 + 4 * q); }
    }
    struct Phase { int at; float v[4], d[4]; } ph[4];
    for (uint32_t p = 0; p < k; p++) {
        // Where the fine point lies between the cells' middles; the game colours a cell with the water a quarter of a cell on.
        const float s = (p + 0.5f) / k - 0.25f, fs = s < 0 ? -1.0f : 0.0f;
        ph[p].at = (int)fs; spline(s - fs, ph[p].v, ph[p].d);
    }
    const auto row_of = [&](int y) { return W.h + (size_t)(y + 2) * stride + kPad; };
    const __m256 sx = _mm256_set1_ps(-j.sx), sy = _mm256_set1_ps(j.sy);     // the game's slopes: this cell less the next across, the next less this one down
    for (uint32_t y = 0; y < j.h; y++) {
        const uint8_t* const wet = W.wet + (size_t)y * blocks;
        bool any = false;
        for (uint32_t b = 0; b < blocks; b++) any |= wet[b] != 0;
        if (!any) { memset(out + (size_t)y * k * w * k * 4, 0, (size_t)k * w * k * 4); continue; }
        // The window bends so little from one cell to the next that all the fine points of a cell share its shape.
        if (!basis(j, y, cw, W.off, bs, stride)) return false;
        for (uint32_t q = 0; q < k; q++) {
            const Phase& v = ph[q];
            uint32_t* const line = (uint32_t*)(out + ((size_t)y * k + q) * w * k * 4);
            const int y0 = (int)y + v.at;
            const int16_t* const r[4] = { row_of(y0 - 1), row_of(y0), row_of(y0 + 1), row_of(y0 + 2) };
            int upto = -8;                                                  // hv and hd are filled this far
            for (uint32_t b = 0; b < blocks; b++) {
                if (!wet[b]) {
                    const uint32_t x1 = (b + 1) * 8 < w ? (b + 1) * 8 : w;
                    memset(line + (size_t)b * 8 * k, 0, (size_t)(x1 - b * 8) * k * 4);
                    continue;
                }
                const int x = (int)b * 8;
                for (int i = upto > x - 8 ? upto : x - 8; i < x + 16; i += 8) {
                    __m256 a = _mm256_setzero_ps(), d = a;
                    for (int n = 0; n < 4; n++) {
                        const __m256 c = _mm256_cvtepi32_ps(_mm256_cvtepi16_epi32(_mm_loadu_si128((const __m128i*)(r[n] + i))));
                        a = _mm256_fmadd_ps(c, _mm256_set1_ps(v.v[n]), a); d = _mm256_fmadd_ps(c, _mm256_set1_ps(v.d[n]), d);
                    }
                    _mm256_storeu_ps(hv + i, a); _mm256_storeu_ps(hd + i, d);
                }
                upto = x + 16;
                __m256 B[9], V[3];
                for (int n = 0; n < 9; n++) B[n] = _mm256_loadu_ps(bs + (size_t)n * stride + kPad + x);
                for (int n = 0; n < 3; n++) V[n] = _mm256_sub_ps(_mm256_set1_ps(j.eye[n]), _mm256_loadu_ps(bs + (size_t)(9 + n) * stride + kPad + x));
                alignas(32) uint32_t got[4][8];
                for (uint32_t p = 0; p < k; p++) {
                    const Phase& c = ph[p];
                    __m256 h = _mm256_setzero_ps(), dx = h, dy = h;
                    for (int n = 0; n < 4; n++) {
                        const __m256 a = _mm256_loadu_ps(hv + x + c.at - 1 + n);
                        h = _mm256_fmadd_ps(a, _mm256_set1_ps(c.v[n]), h); dx = _mm256_fmadd_ps(a, _mm256_set1_ps(c.d[n]), dx);
                        dy = _mm256_fmadd_ps(_mm256_loadu_ps(hd + x + c.at - 1 + n), _mm256_set1_ps(c.v[n]), dy);
                    }
                    _mm256_store_si256((__m256i*)got[p], eight(j, _mm256_mul_ps(h, _mm256_set1_ps(4.0f)), _mm256_mul_ps(dx, sx), _mm256_mul_ps(dy, sy), B, V));
                }
                const uint32_t n = w - (uint32_t)x < 8u ? w - (uint32_t)x : 8u;
                uint32_t* o = line + (size_t)x * k;
                for (uint32_t i = 0; i < n; i++) for (uint32_t p = 0; p < k; p++) *o++ = got[p][i];
            }
        }
    }
    return true;
}

// The heights, with their rim; which blocks have water in reach. False: dry.
FG_FN bool heights(const uint8_t* s, uint32_t w, uint32_t h, Work& W)
{
    const uint32_t stride = w + 2 * kPad, blocks = (w + 7) / 8;
    __m256i all = _mm256_setzero_si256();
    const size_t cells = (size_t)w * h;
    size_t i = 0;
    for (; i + 4 <= cells; i += 4) all = _mm256_or_si256(all, _mm256_loadu_si256((const __m256i*)(s + 8 * i)));
    uint32_t rest = 0;
    for (; i < cells; i++) rest |= (uint32_t)s[8 * i] << 8 | s[8 * i + 1];
    if (!rest && _mm256_testz_si256(all, _mm256_set1_epi64x(0xFFFF))) return false;
    uint8_t* const wet = W.wet;
    memset(wet, 0, (size_t)blocks * h);
    for (uint32_t y = 0; y < h; y++) {
        int16_t* const d = W.h + (size_t)(y + 2) * stride + kPad;
        const uint8_t* const r = s + (size_t)y * w * 8;
        for (uint32_t x = 0; x < w; x++) {
            const int16_t v = (int16_t)((uint16_t)r[8 * x] << 8 | r[8 * x + 1]);
            d[x] = v;
            if (v > 0) {
                const uint32_t b0 = x >= 2 ? (x - 2) / 8 : 0, b1 = x + 2 < w ? (x + 2) / 8 : (w - 1) / 8;
                const uint32_t y0 = y >= 2 ? y - 2 : 0, y1 = y + 2 < h ? y + 2 : h - 1;
                for (uint32_t yy = y0; yy <= y1; yy++) { wet[(size_t)yy * blocks + b0] = 1; wet[(size_t)yy * blocks + b1] = 1; }
            }
        }
        for (int q = 1; q <= kPad; q++) { d[-q] = d[0]; d[w - 1 + q] = d[w - 1]; }
    }
    for (int q = 0; q < 2; q++) {
        memcpy(W.h + (size_t)q * stride, W.h + 2 * (size_t)stride, stride * 2u);
        memcpy(W.h + (size_t)(h + 2 + q) * stride, W.h + (size_t)(h + 1) * stride, stride * 2u);
    }
    return true;
}

volatile int s_on;                            // what the setting says
unsigned s_gen = ~0u;
bool s_said, s_odd;

}  // namespace

// Asked by native_w01603480.c at every call; the job threads may all ask at once, and the worst is that two of them read the setting.
extern "C" int gt5_fineglass_on(void)
{
    if (g_gt5_settings_gen != s_gen) {
        s_gen = g_gt5_settings_gen;
        s_on = gt5_setting_int("GT5_FINE_GLASS", 0) > 0;
    }
    return s_on;
}

// The job is about to colour some rows (native_w01603480.c, 0x6378): r = the words the function gets in r3 to r12. At the first rows of
// a window everything it needs is in its local store, and all of the window's heights are in memory.
extern "C" void gt5_fineglass_rows(const uint8_t* ls, const uint32_t* r)
{
    const uint32_t list = r[1], w = r[2] & 0xFFFFu, scl = r[4], base = r[5], col = r[6], row = r[7], tab = r[8], view = r[9];
    if (w < 8 || w > kMaxW || (list | scl | tab | view | col | row) >= kLs || tab > kLs - 0x4000u || (tab & 3) || view > kLs - 0x40u || scl > kLs - 0x30u) return;
    // The job's own record of the window: +0xC its heights in memory, +0x470 the columns' records, +0x474 the rows', +0x480 the table,
    // +0x488 columns and rows, +0x490 its picture in memory. The list of rows is one of four in it, from +72, 264 bytes apart.
    uint32_t s = 0;
    for (uint32_t i = 0; i < 4 && !s; i++) {
        const uint32_t a = list - 72u - 264u * i;
        if (a < kLs - 0x4A0u && !(a & 3) && be32(ls + a + 0x488) >> 16 == w && be32(ls + a + 0x470) == col && be32(ls + a + 0x480) == tab) s = a;
    }
    if (!s) {
        if (!s_odd) { s_odd = true; fprintf(stderr, "[fine-glass] the windows' job looks different in this copy of the game: its own picture stays\n"); }
        return;
    }
    if (row != be32(ls + s + 0x474)) return;                                // not the first rows: done already
    Job j;
    j.ls = ls; j.w = w; j.h = be32(ls + s + 0x488) & 0xFFFFu; j.col = col; j.row = row; j.base = base;
    const uint32_t state = be32(ls + s + 0xC), picture = be32(ls + s + 0x490), cam = be32(ls + view) & ~15u;
    if (j.h < 8 || j.h > kMaxH || !vm_base || state < 0x10000u || state > 0xCFFFFFFFu - w * j.h * 8u || picture < 0x10000u ||
        col > kLs - 32u * w || row > kLs - 32u * j.h || cam > kLs - 0x330u) return;
    const uint32_t k = w > 384 ? 2 : w > 256 ? 3 : 4;   // about 1024 texels across a windscreen
    Work& W = t_w;
    if (!W.take(w, j.h)) return;
    if (!heights(vm_base + state, w, j.h, W)) {                             // dry: nothing to give, and an older picture no longer counts
        if (g_rsx_finetex && rsx_finetex_begin(picture, w, j.h, k)) rsx_finetex_end(picture, 0);
        return;
    }
    float q[4];
    for (int c = 0; c < 4; c++) q[c] = bef(ls + cam + 0x320 + 4 * c);
    turn(q, j.view);
    for (int c = 0; c < 3; c++) j.eye[c] = bef(ls + view + 0x30 + 4 * c);
    // the game's slopes and thickness are a height x 2^-24 x these
    j.sx = bef(ls + scl + 0x10) * 0x1p-24f; j.sy = bef(ls + scl + 0x14) * 0x1p-24f; j.light = bef(ls + scl + 0x20) * 0x1p-24f;
    alignas(32) uint32_t table[65 * 65 + 1];
    for (uint32_t y = 0; y < 65; y++) {
        memcpy(table + 65 * y, ls + tab + 256u * (y < 64 ? y : 63), 256);
        table[65 * y + 64] = table[65 * y + 63];
    }
    table[65 * 65] = 0;
    j.table = (const uint8_t*)table;
    uint8_t* const out = rsx_finetex_begin(picture, w, j.h, k);
    if (!out) return;
    const bool ok = draw(j, W, k, out);
    rsx_finetex_end(picture, ok);
    if (ok && !s_said) {
        s_said = true;
        fprintf(stderr, "[fine-glass] the water on the car's windows is drawn at %ux%u instead of %ux%u\n", w * k, j.h * k, w, j.h);
    }
}
#endif
