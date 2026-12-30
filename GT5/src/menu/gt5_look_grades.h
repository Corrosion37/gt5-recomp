// gt5_look_grades.h - the named looks (GT5_LOOK) as numbers: a colour table like a .cube file's is made of one when it is chosen.
// The launcher shows them on a picture of the player's own with the same numbers (share_docs/launcher/app/LiveLooks.cs; the two are
// compared by wip_v0102/deck1221/audit2/grade_test.py).
#pragma once
#include <vector>

namespace gt5look {

struct Grade {
    const char* name;
    float curve;           // an S curve: dark darker, light lighter (negative: flatter)
    float black, white;    // where black and white end up
    float lo[3], hi[3];    // added to the dark parts, to the light parts: red, green, blue
    float sat;             // colour: 0 none, 1 as it is; above 1 mostly what has little of it
    float corners, grain;  // darker corners and grain (0..1, as GT5_LOOK_VIGNETTE and GT5_LOOK_GRAIN in hundreds)
    int rows;              // so many lines of large pixels (0: none)
};
const Grade k_grades[] = {
    //  name       curve  black  white  dark parts                 light parts                sat    corners grain rows
    {"vivid",     0.26f, 0.00f, 1.00f, {0.000f, 0.000f, 0.000f}, {0.000f, 0.000f, 0.000f}, 1.55f, 0.00f, 0.00f, 0},
    {"warm",      0.06f, 0.00f, 1.00f, {0.016f, 0.000f, -0.018f}, {0.055f, 0.014f, -0.075f}, 1.06f, 0.00f, 0.00f, 0},
    {"cool",      0.06f, 0.00f, 1.00f, {-0.030f, 0.000f, 0.045f}, {-0.050f, 0.000f, 0.035f}, 0.95f, 0.00f, 0.00f, 0},
    {"soft",      -0.18f, 0.04f, 0.98f, {0.000f, 0.000f, 0.000f}, {0.010f, 0.004f, 0.000f}, 0.82f, 0.00f, 0.00f, 0},
    {"mono",      0.32f, 0.00f, 1.00f, {0.000f, 0.000f, 0.000f}, {0.000f, 0.000f, 0.000f}, 0.00f, 0.12f, 0.12f, 0},
    {"film",      0.36f, 0.03f, 0.97f, {-0.020f, 0.008f, 0.045f}, {0.050f, 0.015f, -0.065f}, 0.90f, 0.18f, 0.18f, 0},
    {"dramatic",  0.62f, 0.00f, 1.00f, {0.000f, 0.000f, 0.020f}, {0.012f, 0.004f, -0.020f}, 1.12f, 0.32f, 0.00f, 0},
    {"faded",     0.00f, 0.11f, 0.95f, {0.000f, 0.010f, 0.030f}, {0.014f, 0.004f, -0.012f}, 0.70f, 0.00f, 0.00f, 0},
    {"vintage",   0.18f, 0.06f, 0.94f, {0.038f, 0.008f, -0.020f}, {0.038f, 0.015f, -0.090f}, 0.60f, 0.32f, 0.28f, 0},
    {"bleach",    0.62f, 0.00f, 1.00f, {0.000f, 0.004f, 0.012f}, {0.000f, 0.000f, 0.000f}, 0.38f, 0.12f, 0.18f, 0},
    {"golden",    0.16f, 0.01f, 1.00f, {0.040f, -0.004f, 0.026f}, {0.095f, 0.028f, -0.140f}, 1.12f, 0.12f, 0.00f, 0},
    {"night",     0.25f, 0.00f, 0.72f, {-0.022f, -0.004f, 0.062f}, {-0.115f, -0.040f, 0.055f}, 0.58f, 0.36f, 0.00f, 0},
    {"teal",      0.36f, 0.01f, 1.00f, {-0.055f, 0.014f, 0.052f}, {0.060f, 0.008f, -0.075f}, 1.08f, 0.16f, 0.00f, 0},
    {"console",   0.10f, 0.00f, 1.00f, {0.000f, 0.000f, 0.000f}, {0.000f, 0.000f, 0.000f}, 1.20f, 0.00f, 0.00f, 360},
};
const int k_grade_count = (int)(sizeof k_grades / sizeof k_grades[0]);

// The look of that name, or null.
const Grade* grade_of(const char* name);
// One colour (0..1 each) with it.
void grade_colour(const Grade& g, const float in[3], float out[3]);
// The whole table, 33 a side, red fastest.
void grade_table(const Grade& g, std::vector<float>* rgb, unsigned* n);

}  // namespace gt5look
