// gt5_menustyle.cpp - [menustyle] other colours for the game's menus. GT5_MENU_STYLE: bright, night, classic; empty = the
// game's own.
//
// The menus are pictures: the panels, buttons and backdrops are dark drawings, with white or black text in between that the
// scripts place. A widget's colour alone changes little of that, and another backdrop would leave text on it that can't be
// read. So the style works on the finished picture: a shade of grey becomes the style's shade for that lightness, and what
// a colour has beyond grey is laid on top. The shades only ever get lighter from black to white, so whatever could be told
// apart still can, on every page and in every release. Strong colours (a car, a photo, a warning) are left mostly alone.
//
// The pass is the colour look's: the style is a table like a .cube file's (gt5_look_files.cpp puts it there).
#include "gt5_menustyle.h"

#include "gt5_look_dx12.h"

#include <ctype.h>
#include <string.h>

namespace gt5look {
namespace {

struct Shade { float at, r, g, b; };      // a grey of this lightness -> this colour
struct Style {
    const char* name;
    Shade ramp[6];
    float keep[3];                        // how much of a colour's distance from grey is kept, red, green, blue
    float strong;                         // how much of the game's own colour comes back where it is a strong one
};
const Style k_styles[] = {
    {"bright", {{0.0f, 0.20f, 0.22f, 0.25f}, {0.08f, 0.30f, 0.325f, 0.36f}, {0.20f, 0.395f, 0.42f, 0.455f}, {0.45f, 0.61f, 0.63f, 0.66f},
               {0.75f, 0.86f, 0.87f, 0.89f}, {1.0f, 1.0f, 1.0f, 1.0f}}, {0.95f, 0.95f, 0.95f}, 0.75f},
    {"night", {{0.0f, 0.0f, 0.0f, 0.0f}, {0.12f, 0.050f, 0.045f, 0.052f}, {0.35f, 0.235f, 0.195f, 0.175f}, {0.65f, 0.53f, 0.44f, 0.35f},
               {0.85f, 0.75f, 0.64f, 0.50f}, {1.0f, 0.93f, 0.80f, 0.62f}}, {0.80f, 0.76f, 0.68f}, 0.0f},
    {"classic", {{0.0f, 0.012f, 0.025f, 0.075f}, {0.10f, 0.040f, 0.090f, 0.205f}, {0.30f, 0.140f, 0.255f, 0.445f}, {0.60f, 0.45f, 0.60f, 0.78f},
                 {0.80f, 0.73f, 0.81f, 0.90f}, {1.0f, 0.98f, 0.99f, 1.0f}}, {0.92f, 0.92f, 0.92f}, 0.80f},
};
const int k_count = (int)(sizeof k_styles / sizeof k_styles[0]);

float unit(float v) { return v < 0.0f ? 0.0f : v > 1.0f ? 1.0f : v; }

}  // namespace

int style_of(const char* name)
{
    for (int i = 0; name && i < k_count; i++) {
        const char* a = name;
        const char* b = k_styles[i].name;
        while (*b && tolower((unsigned char)*a) == *b) a++, b++;
        if (!*a && !*b) return i + 1;
    }
    return 0;
}

void style_colour(int style, const float in[3], float out[3])
{
    if (style < 1 || style > k_count) { for (int i = 0; i < 3; i++) out[i] = in[i]; return; }
    const Style& s = k_styles[style - 1];
    const float c[3] = {unit(in[0]), unit(in[1]), unit(in[2])};
    const float l = c[0] * 0.2126f + c[1] * 0.7152f + c[2] * 0.0722f;
    int i = 0;
    while (i < 4 && l > s.ramp[i + 1].at) i++;
    const Shade &a = s.ramp[i], &b = s.ramp[i + 1];
    const float t = unit((l - a.at) / (b.at - a.at));
    const float grey[3] = {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t};
    // How strong the colour is: the distance between its largest and its smallest part.
    const float hi = c[0] > c[1] ? (c[0] > c[2] ? c[0] : c[2]) : (c[1] > c[2] ? c[1] : c[2]);
    const float lo = c[0] < c[1] ? (c[0] < c[2] ? c[0] : c[2]) : (c[1] < c[2] ? c[1] : c[2]);
    const float x = unit((hi - lo - 0.25f) / 0.45f), own = s.strong * x * x * (3.0f - 2.0f * x);
    for (int k = 0; k < 3; k++) {
        const float v = unit(grey[k] + (c[k] - l) * s.keep[k]);
        out[k] = v + (c[k] - v) * own;
    }
}

void style_table(int style, const float* own, unsigned own_n, float own_mix, std::vector<float>* rgb, unsigned* n)
{
    const unsigned size = 33;
    rgb->resize(3 * (size_t)size * size * size);
    float* p = rgb->data();
    for (unsigned b = 0; b < size; b++)
        for (unsigned g = 0; g < size; g++)
            for (unsigned r = 0; r < size; r++, p += 3) {
                const float in[3] = {(float)r / (size - 1), (float)g / (size - 1), (float)b / (size - 1)};
                float c[3];
                lut_model(own, own_n, own_mix, in, c);
                style_colour(style, c, p);
            }
    *n = size;
}

bool style_menus(long long view_age_ms) { return view_age_ms < 0 || view_age_ms > 400; }

}  // namespace gt5look
