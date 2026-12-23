// gt5_shadowreach.cpp - [reach] PS3_SHADOW_REACH: how far the sun's shadows reach and how sharp they are close up
// (Tenzor, 25 Nov 2026: "can shadow cascade range and resolution be increased?"; JohnnyGusta). Job wlook, item 48 of
// the 17 Dec list. The numbers only: gt5_carlod.cpp's track wrapper (env_push) writes them around the per-view call
// that copies the track's shadow blocks into the view, and puts the game's back after it, as it does for
// PS3_SHADOW_DIST.
//
// A track's three shadow blocks (shadowMap, shadowMapOnBoard, shadowMapInterior; gt5_carlod.cpp kShadowRel) are
// GTRender's ShadowMap: near +0x10, far +0x14, splitCount +0x20, splitDist[3] +0x24 (detail\env\NOTES.md). The copy
// into the view (Europe 1.00 0x004C1C60) sends near and far times the view's factor, then splitDist[i] for each
// i < splitCount the same way (0x004C1DE0..0x004C1E10: lfs f1,0(r29); fmuls f1,f31,f1; bl 0x0091B6C4): the layers end at
// these distances, the last one at the far distance at most (PassShadow clamps the splits to it and lowers the count).
// The map keeps its size (1024x2048, three bands; the renderer's Shadows setting draws it at 2x or 4x), so:
//   ""      the game's.
//   sharp   "Sharper close up": every layer but the last ends at 60 % of its distance; the last one and the far
//           distance stay. The layers near the camera cover less ground with the same texels: sharper there, the last
//           layer covers what they gave up (coarser far away). Nothing changes on a track with one layer.
//   long    "Longer" (x1.5) and longer2 "Much longer" (x2): the far distance and every layer's end but the first's
//           times 1.5 / 2 (with one layer: that layer too). The layer around the camera keeps its size, so the
//           shadows near the car are as sharp as before; the farther layers stretch (coarser), and shadows reach that
//           much further before they end. Works best with Performance > Shadow quality: Ultra. More is drawn into the far layers.
// Longer is left out while the sun shadow distance is shortened (PS3_SHADOW_DIST on the Performance page, or automatic detail,
// gt5_governor.cpp, for a while): the shorter one wins. Sharper works with it.
// Every renderer; the releases where gt5_carlod.cpp finds the track's per-view call (all five, tools\static_check.py).
// Never seen in a race when written.
#include <math.h>
#include <stdio.h>
#include <string.h>

extern "C" double gt5_setting_float(const char* key, double if_unset);
extern "C" size_t gt5_setting_str(const char* key, char* buf, size_t cap);

namespace {

const float kSharp = 0.6f;
volatile int s_mode;         // 0 the game's, 1 sharp, 2 long, 3 longer2
bool s_said_one;

int mode_of(const char* v)
{
    if (!v || !*v) return 0;
    if (!strcmp(v, "sharp")) return 1;
    if (!strcmp(v, "long")) return 2;
    if (!strcmp(v, "longer2")) return 3;
    return 0;
}

bool plausible(float v) { return v == v && v > 0.0f && v < 1.0e6f; }

}  // namespace

// Reads PS3_SHADOW_REACH again; 1 when it asks for anything (gt5_carlod.cpp then wraps the track's call).
extern "C" int gt5_shadowreach_refresh(void)
{
    char v[32];
    v[0] = 0;
    gt5_setting_str("PS3_SHADOW_REACH", v, sizeof v);
    const int m = mode_of(v);
    if (m != s_mode)
        fprintf(stderr, "[reach] sun shadows: %s\n",
                m == 0 ? "as far as in the game" : m == 1 ? "sharper close up (the near layers end at 60 % of their distance)"
                : m == 2 ? "reach 1.5 times as far (the layer around the camera as in the game)"
                         : "reach twice as far (the layer around the camera as in the game)");
    s_mode = m;
    return m != 0;
}

extern "C" int gt5_shadowreach_on(void) { return s_mode != 0; }

// One shadow block: its far distance, splitDist[0..2] and its layer count (after PS3_SHADOW_CASCADES). The new values
// go to far_out / split_out (copies of the inputs where nothing changes). Returns a mask of what changed: bit 0 far,
// bit 1 + i splitDist[i]. Nothing changes for numbers that don't look like distances, or splits not in order, and
// nothing for long / longer2 while shorter is set (a shorter Sun shadow distance, the player's or automatic detail's).
extern "C" unsigned gt5_shadowreach_block(float far_in, const float split_in[3], int n, int shorter, float* far_out,
                                      float split_out[3])
{
    *far_out = far_in;
    for (int i = 0; i < 3; i++) split_out[i] = split_in[i];
    const int m = s_mode;
    if (!m || n < 1 || n > 3 || !plausible(far_in) || (m >= 2 && shorter)) return 0;
    for (int i = 0; i < n; i++) {
        if (!plausible(split_in[i])) return 0;
        if (i && split_in[i] < split_in[i - 1]) return 0;
    }
    unsigned mask = 0;
    if (m == 1) {
        if (n < 2) {
            if (!s_said_one) {
                s_said_one = true;
                fprintf(stderr, "[reach] this view has one shadow layer: \"sharper close up\" changes nothing there\n");
            }
            return 0;
        }
        for (int i = 0; i < n - 1; i++) {
            split_out[i] = split_in[i] * kSharp;
            mask |= 2u << i;
        }
        return mask;
    }
    const float f = m == 2 ? 1.5f : 2.0f;
    *far_out = far_in * f;
    mask |= 1u;
    for (int i = n > 1 ? 1 : 0; i < n; i++) {
        split_out[i] = split_in[i] * f;
        mask |= 2u << i;
    }
    return mask;
}
