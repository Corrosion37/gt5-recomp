// gt5_rec_yuv.h - [rec] a picture of red, green, blue bytes as the brightness and colour planes every video encoder wants
// (I420, HD video's BT.709 at limited range). Done here, on the recorder's thread, a picture through the pipe to FFmpeg is
// 12 bits a point and not 32: a 4K recording at 60 is 0.7 GB a second instead of 2, and FFmpeg has nothing left to convert.
// SSE2, which every x64 processor has. The stand-alone test (wip_v0102/deck1221/def/rec) holds it against plain arithmetic.
#pragma once

#include <cstddef>
#include <cstdint>
#include <emmintrin.h>

namespace gt5rec {

// 15-bit fractions: Y = 16 + .1826 R + .6142 G + .0620 B; Cb, Cr = 128 + ...
struct Yuv { int r, g, b; };
static const Yuv kY = {5983, 20127, 2032}, kU = {-3298, -11094, 14392}, kV = {14392, -13073, -1319};

// w and h even; out: w * h, then two planes of a quarter of that.
inline void to_i420(const uint8_t* src, size_t pitch, unsigned w, unsigned h, bool bgra, uint8_t* out)
{
    uint8_t* const u0 = out + (size_t)w * h;
    uint8_t* const v0 = u0 + (size_t)w * h / 4;
    const __m128i zero = _mm_setzero_si128();
    // the factors in the order of a pixel's bytes: R G B A or B G R A
    const auto pairs = [bgra](const Yuv& c) {
        const short a = (short)(bgra ? c.b : c.r), b = (short)(bgra ? c.r : c.b);
        return _mm_setr_epi16(a, (short)c.g, b, 0, a, (short)c.g, b, 0);
    };
    const __m128i cy = pairs(kY), cu = pairs(kU), cv = pairs(kV);
    const __m128i oy = _mm_set1_epi32((16 << 15) + (1 << 14)), oc = _mm_set1_epi32((128 << 15) + (1 << 14));
    // four pixels (16 bits a channel, two in each of a, b) times the three factors
    const auto dot = [](__m128i a, __m128i b, __m128i c, __m128i o) {
        const __m128i x = _mm_madd_epi16(a, c), y = _mm_madd_epi16(b, c);
        const __m128i lo = _mm_castps_si128(_mm_shuffle_ps(_mm_castsi128_ps(x), _mm_castsi128_ps(y), _MM_SHUFFLE(2, 0, 2, 0)));
        const __m128i hi = _mm_castps_si128(_mm_shuffle_ps(_mm_castsi128_ps(x), _mm_castsi128_ps(y), _MM_SHUFFLE(3, 1, 3, 1)));
        return _mm_srai_epi32(_mm_add_epi32(_mm_add_epi32(lo, hi), o), 15);
    };
    const auto one = [bgra](const uint8_t* p, const Yuv& c, int off) {
        return (uint8_t)((p[bgra ? 2 : 0] * c.r + p[1] * c.g + p[bgra ? 0 : 2] * c.b + (off << 15) + (1 << 14)) >> 15);
    };
    for (unsigned y = 0; y < h; y++) {
        const uint8_t* s = src + (size_t)y * pitch;
        uint8_t* d = out + (size_t)y * w;
        unsigned x = 0;
        for (; x + 16 <= w; x += 16) {
            __m128i r[4];
            for (int k = 0; k < 4; k++) {
                const __m128i px = _mm_loadu_si128((const __m128i*)(s + x * 4 + k * 16));
                r[k] = dot(_mm_unpacklo_epi8(px, zero), _mm_unpackhi_epi8(px, zero), cy, oy);
            }
            _mm_storeu_si128((__m128i*)(d + x), _mm_packus_epi16(_mm_packs_epi32(r[0], r[1]), _mm_packs_epi32(r[2], r[3])));
        }
        for (; x < w; x++) d[x] = one(s + x * 4, kY, 16);
    }
    for (unsigned y = 0; y < h / 2; y++) {
        const uint8_t* s = src + (size_t)y * 2 * pitch;
        const uint8_t* t = s + pitch;
        uint8_t* du = u0 + (size_t)y * (w / 2);
        uint8_t* dv = v0 + (size_t)y * (w / 2);
        unsigned x = 0;
        for (; x + 8 <= w / 2; x += 8) {
            __m128i u[2], v[2];
            for (int k = 0; k < 2; k++) {
                __m128i q[2];
                for (int j = 0; j < 2; j++) {            // four pixels of both rows: two of the small picture, 16 bits a channel
                    const uint8_t* const o = s + (x + k * 4 + j * 2) * 8;
                    const uint8_t* const e = t + (x + k * 4 + j * 2) * 8;
                    const __m128i a = _mm_loadu_si128((const __m128i*)o), b = _mm_loadu_si128((const __m128i*)e);
                    const __m128i lo = _mm_add_epi16(_mm_unpacklo_epi8(a, zero), _mm_unpacklo_epi8(b, zero));
                    const __m128i hi = _mm_add_epi16(_mm_unpackhi_epi8(a, zero), _mm_unpackhi_epi8(b, zero));
                    const __m128i sum = _mm_add_epi16(_mm_unpacklo_epi64(lo, hi), _mm_unpackhi_epi64(lo, hi));
                    q[j] = _mm_srli_epi16(_mm_add_epi16(sum, _mm_set1_epi16(2)), 2);
                }
                u[k] = dot(q[0], q[1], cu, oc);
                v[k] = dot(q[0], q[1], cv, oc);
            }
            _mm_storel_epi64((__m128i*)(du + x), _mm_packus_epi16(_mm_packs_epi32(u[0], u[1]), zero));
            _mm_storel_epi64((__m128i*)(dv + x), _mm_packus_epi16(_mm_packs_epi32(v[0], v[1]), zero));
        }
        for (; x < w / 2; x++) {
            uint8_t m[4];
            for (int c = 0; c < 4; c++) m[c] = (uint8_t)((s[x * 8 + c] + s[x * 8 + 4 + c] + t[x * 8 + c] + t[x * 8 + 4 + c] + 2) >> 2);
            du[x] = one(m, kU, 128);
            dv[x] = one(m, kV, 128);
        }
    }
}

}  // namespace gt5rec
