// gt5_paused_view.h - [pausedview] Field of view and Chase camera distance show at once while the F1 menu has paused the race.
//
// GT5 works the race camera out once a step of the race, so a paused race keeps the camera it had. But the paused picture is
// drawn anew each time, and asks for the camera's view and projection again (gt5_freecam.cpp: the wrappers of the race camera's
// four functions). There, and only until the race goes on, what the player just changed is put on top: the field of view into the
// projection, the camera's way back and up into the view. The next step of the race has it in the game's own numbers.
//
// A view is the inverse of the eye's matrix (row vectors, the world's metres, y up), a projection has the field of view in its
// first two diagonal entries. No game memory here: gt5_cockpit.cpp fills it in, linux/test_paused_view.cpp tests it.
#pragma once
#include <math.h>

struct gt5_paused_view {
    float eye[3] = {0, 0, 0};       // the race camera as its last step left it: where it is,
    float behind[3] = {0, 0, 1};    // which way is back from there,
    float fovy = 0;                 // its field of view, degrees top to bottom,
    float extra = 0;                // and how many of them are the player's
    bool chase = false;             // the view behind the car:
    float back = 0, up = 0;         // the car's own distance and height for it, metres
    float share_back = 1, share_up = 1;   // and the player's shares of them that are in it

    // A projection the scene got, with the player's extra degrees as they are now. false: another camera's, or nothing to change.
    bool projection(float m[16], float extra_now) const
    {
        const double y = fabs((double)m[5]);
        if (extra_now == extra || y < 1e-6 || !(fovy > 1.0f && fovy < 179.0f)) return false;
        if (fabs(2.0 * atan(1.0 / y) * kDeg - fovy) > 1.0) return false;
        const double want = fmin(fmax((double)fovy - extra + extra_now, 10.0), 140.0), k = 1.0 / (tan(want / 2.0 / kDeg) * y);
        m[0] = (float)(m[0] * k);
        m[5] = (float)(m[5] * k);
        return true;
    }
    // A view the scene got, with the shares as they are now.
    bool view(float m[16], float back_now, float up_now) const
    {
        if (!chase || (back_now == share_back && up_now == share_up)) return false;
        double off = 0.0, same = 0.0;
        for (int i = 0; i < 3; i++) {
            const double e = -((double)m[12] * m[4 * i] + (double)m[13] * m[4 * i + 1] + (double)m[14] * m[4 * i + 2]);
            off += (e - eye[i]) * (e - eye[i]);
            same += (double)m[4 * i + 2] * behind[i];
        }
        if (!(off < 1.0) || !(same > 0.95)) return false;            // a mirror's, the other player's, a camera of a replay's
        const double flat = sqrt((double)behind[0] * behind[0] + (double)behind[2] * behind[2]);
        if (flat < 0.1) return false;
        const double far_ = (double)back * (back_now - share_back) / flat;
        const double d[3] = {behind[0] * far_, (double)up * (up_now - share_up), behind[2] * far_};
        for (int j = 0; j < 3; j++) m[12 + j] = (float)(m[12 + j] - (d[0] * m[j] + d[1] * m[4 + j] + d[2] * m[8 + j]));
        return true;
    }

    static constexpr double kDeg = 57.295779513082320876;
};
