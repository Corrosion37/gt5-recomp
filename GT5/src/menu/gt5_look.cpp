// gt5_look.cpp - [look] the colour look without a renderer: the settings as the shader's numbers, the colour table on its way to
// the card, and the same arithmetic on the processor, for the tests. The pass itself: gt5_look_dx12.cpp, gt5_look_vk.cpp.
#include "gt5_menu_win.h"
#include "gt5_look_dx12.h"
#include "gt5_look_grades.h"

#include <math.h>
#include <stdint.h>
#include <stdlib.h>

#include <mutex>
#include <vector>

namespace gt5look {
namespace {

// [looks2] What lut_set() was given, waiting for record() (any thread may set it).
std::mutex g_lut_mx;
std::vector<float> g_lut_rgb;
unsigned g_lut_n = 0, g_lut_gen = 0;

const float k_bayer[16] = { 0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5 };

uint32_t wang(uint32_t h)
{
    h = (h ^ 61u) ^ (h >> 16);
    h *= 9u;
    h = h ^ (h >> 4);
    h *= 0x27d4eb2du;
    return h ^ (h >> 15);
}

}  // namespace

// ---- the named looks ----
const Grade* grade_of(const char* name)
{
    for (const Grade& g : k_grades) if (name && !_stricmp(name, g.name)) return &g;
    return nullptr;
}

void grade_colour(const Grade& g, const float in[3], float out[3])
{
    const auto unit = [](float v) { return v < 0.0f ? 0.0f : v > 1.0f ? 1.0f : v; };
    float c[3];
    for (int i = 0; i < 3; i++) { const float v = unit(in[i]); c[i] = v + g.curve * (v * v * (3.0f - 2.0f * v) - v); }
    const float l = c[0] * 0.2126f + c[1] * 0.7152f + c[2] * 0.0722f;
    float k = g.sat;
    if (k > 1.0f) {                       // a colour that is strong already gets little more
        const float hi = fmaxf(c[0], fmaxf(c[1], c[2])), lo = fminf(c[0], fminf(c[1], c[2]));
        k = 1.0f + (k - 1.0f) * (1.0f - (hi - lo));
    }
    for (int i = 0; i < 3; i++) {
        const float v = unit(l + (c[i] - l) * k + g.lo[i] * (1.0f - l) * (1.0f - l) + g.hi[i] * l * l);
        out[i] = unit(g.black + v * (g.white - g.black));
    }
}

void grade_table(const Grade& g, std::vector<float>* rgb, unsigned* n)
{
    const unsigned size = 33;
    rgb->resize(3 * (size_t)size * size * size);
    float* p = rgb->data();
    for (unsigned b = 0; b < size; b++)
        for (unsigned y = 0; y < size; y++)
            for (unsigned r = 0; r < size; r++, p += 3) {
                const float in[3] = {(float)r / (size - 1), (float)y / (size - 1), (float)b / (size - 1)};
                grade_colour(g, in, p);
            }
    *n = size;
}

bool from_settings(double colour_pct, double contrast_pct, double bright, double warmth, Params* out)
{
    float sat = 1.0f, con = 1.0f, bri = 0.0f, warm = 0.0f;
    const auto clampd = [](double v, double lo, double hi) { return v < lo ? lo : v > hi ? hi : v; };
    sat *= (float)(clampd(colour_pct, 0.0, 200.0) / 100.0);
    con *= (float)(clampd(contrast_pct, 50.0, 150.0) / 100.0);
    bri += (float)(clampd(bright, -20.0, 20.0) / 100.0);
    warm += (float)(clampd(warmth, -20.0, 20.0) / 100.0);
    if (out) {
        out->bright = bri; out->contrast = con; out->sat = sat; out->gamma = 1.0f;
        out->gain[0] = 1.0f + warm; out->gain[1] = 1.0f; out->gain[2] = 1.0f - warm;
        out->rows = 0.0f;
        out->grain = 0.0f; out->vignette = 0.0f; out->sharpen = 0.0f; out->lut_mix = 0.0f;
    }
    return fabsf(sat - 1.0f) > 0.001f || fabsf(con - 1.0f) > 0.001f || fabsf(bri) > 0.001f || fabsf(warm) > 0.001f;
}

void model(const Params& p, const float in[3], float out[3])
{
    float c[3];
    for (int i = 0; i < 3; i++) c[i] = in[i] * p.gain[i];
    const float l = c[0] * 0.2126f + c[1] * 0.7152f + c[2] * 0.0722f;
    for (int i = 0; i < 3; i++) {
        float v = l + (c[i] - l) * p.sat;
        v = (v - 0.5f) * p.contrast + 0.5f + p.bright;
        v = v < 0.0f ? 0.0f : v > 1.0f ? 1.0f : v;
        out[i] = powf(v, p.gamma);
    }
}

bool pixels_from_setting(const char* rows, Params* p)
{
    const int n = rows ? atoi(rows) : 0;
    const bool on = n == 480 || n == 360 || n == 240 || n == 144;
    if (p) p->rows = on ? (float)n : 0.0f;
    return on;
}

unsigned block_size(const Params& p, unsigned height)
{
    if (!(p.rows > 0.0f)) return 0;
    const unsigned b = (unsigned)((float)height / p.rows + 0.5f);
    return b < 1 ? 1 : b;
}

void block_source(unsigned block, unsigned x, unsigned y, unsigned w, unsigned h, unsigned* sx, unsigned* sy)
{
    if (!block) { *sx = x; *sy = y; return; }
    const unsigned qx = x / block * block + block / 2, qy = y / block * block + block / 2;
    *sx = qx < w - 1 ? qx : w - 1;
    *sy = qy < h - 1 ? qy : h - 1;
}

void block_colour(unsigned block, unsigned x, unsigned y, const float c[3], float out[3])
{
    if (!block) { for (int i = 0; i < 3; i++) out[i] = c[i]; return; }
    const float d = (k_bayer[(y / block & 3) * 4 + (x / block & 3)] + 0.5f) / 16.0f - 0.5f;
    for (int i = 0; i < 3; i++) {
        const float v = floorf(c[i] * 31.0f + 0.5f + d) / 31.0f;
        out[i] = v < 0.0f ? 0.0f : v > 1.0f ? 1.0f : v;
    }
}

// ---- [looks2] ----

void lut_set(const float* rgb, unsigned n)
{
    std::lock_guard<std::mutex> lk(g_lut_mx);
    if (!rgb || n < 2 || n > 64) n = 0;
    g_lut_n = n;
    g_lut_rgb.assign(rgb && n ? rgb : nullptr, rgb && n ? rgb + 3 * (size_t)n * n * n : nullptr);
    g_lut_gen++;
}

bool lut_take(unsigned have, std::vector<float>* rgb, unsigned* n, unsigned* gen)
{
    std::lock_guard<std::mutex> lk(g_lut_mx);
    if (g_lut_gen == have) return false;
    *n = g_lut_n;
    *gen = g_lut_gen;
    if (*n) *rgb = g_lut_rgb;
    return true;
}

unsigned lut_size()
{
    std::lock_guard<std::mutex> lk(g_lut_mx);
    return g_lut_n;
}

void sharpen_model(const Params& p, const float c[3], const float nb[4][3], float out[3])
{
    for (int i = 0; i < 3; i++) {
        if (!(p.sharpen > 0.0f)) { out[i] = c[i]; continue; }
        float mn = c[i], mx = c[i], sum = 0.0f;
        for (int k = 0; k < 4; k++) {
            mn = nb[k][i] < mn ? nb[k][i] : mn;
            mx = nb[k][i] > mx ? nb[k][i] : mx;
            sum += nb[k][i];
        }
        const float v = c[i] + p.sharpen * (c[i] - sum * 0.25f);
        out[i] = v < mn ? mn : v > mx ? mx : v;
    }
}

void lut_model(const float* lut, unsigned n, float mix, const float in[3], float out[3])
{
    if (!lut || n < 2 || !(mix > 0.0f)) { for (int i = 0; i < 3; i++) out[i] = in[i]; return; }
    // The sampler's linear filter on the table, with the shader's coordinate (c * (n-1)/n + 0.5/n): texel
    // centres at c = 0 and c = 1.
    float f[3];
    unsigned i0[3], i1[3];
    for (int i = 0; i < 3; i++) {
        const float x = (in[i] < 0.0f ? 0.0f : in[i] > 1.0f ? 1.0f : in[i]) * (float)(n - 1);
        i0[i] = (unsigned)floorf(x);
        if (i0[i] > n - 2) i0[i] = n - 2;
        i1[i] = i0[i] + 1;
        f[i] = x - (float)i0[i];
    }
    float t[3] = {0, 0, 0};
    for (int corner = 0; corner < 8; corner++) {
        const unsigned r = corner & 1 ? i1[0] : i0[0], g = corner & 2 ? i1[1] : i0[1], b = corner & 4 ? i1[2] : i0[2];
        const float w = (corner & 1 ? f[0] : 1.0f - f[0]) * (corner & 2 ? f[1] : 1.0f - f[1]) * (corner & 4 ? f[2] : 1.0f - f[2]);
        const float* c = &lut[3 * ((size_t)b * n * n + (size_t)g * n + r)];
        for (int i = 0; i < 3; i++) t[i] += w * c[i];
    }
    for (int i = 0; i < 3; i++) out[i] = in[i] + (t[i] - in[i]) * mix;
}

float vignette_model(const Params& p, unsigned x, unsigned y, unsigned w, unsigned h)
{
    if (!(p.vignette > 0.0f) || !w || !h) return 1.0f;
    const float dx = (((float)x + 0.5f) / (float)w - 0.5f) * 2.0f, dy = (((float)y + 0.5f) / (float)h - 0.5f) * 2.0f;
    const float r2 = (dx * dx + dy * dy) * 0.5f;
    return 1.0f - p.vignette * r2 * r2;
}

float grain_model(const Params& p, unsigned x, unsigned y, unsigned frame)
{
    if (!(p.grain > 0.0f)) return 0.0f;
    const uint32_t s = wang(x * 1973u + y * 9277u + (frame & 0xFFFFu) * 26699u);
    return p.grain * ((float)(s >> 8) * (1.0f / 16777215.0f) - 0.5f);
}

}  // namespace gt5look
