// gt5_photo_math.h - [photo] the arithmetic of Photo Mode's lens and of the camera path, with nothing of
// Windows, the game or the GPU in it, so a small test program can check it.
//
// The lens. GT5's own Photo Mode draws the scene some fifty times from points spread over the lens's opening
// and averages the pictures: what lies at the focus distance stays where it is, everything nearer or farther
// moves a little from one picture to the next and comes out blurred, as through a real lens. The free camera
// does the same: for picture k the eye moves by an offset (ox, oy) in the camera's own right and up directions,
// a point of the opening, and the projection is shifted so that the plane at the focus distance F lands where
// it did. A point there, seen from the moved eye, is at (x - ox, y - oy, -F); on the screen that is
// P00 (x - ox) / F, so the picture is shifted back by P00 ox / F (and P11 oy / F upwards). Each picture also
// moves by a fraction of a pixel, which smooths the edges as the pictures add up.
//
// The opening's size comes from the f-number, as on a camera: the lens's focal length for the field of view
// on a 35 mm frame (24 mm high), divided by the f-number, is the opening's width.
#pragma once
#include <math.h>

namespace gt5photomath {

const double kPi = 3.14159265358979323846;

// The radical inverse of i in a base: the Halton sequence's numbers, spread evenly over 0..1 however many are
// taken (the first pictures already cover the whole opening, so the preview looks right early).
inline double halton(unsigned i, unsigned base)
{
    double f = 1.0, r = 0.0;
    while (i > 0) {
        f /= (double)base;
        r += f * (double)(i % base);
        i /= base;
    }
    return r;
}

// A point of the unit square to a point of the unit disc, keeping the even spread (Shirley and Chiu's
// concentric map): x, y in 0..1, out in -1..1 with dx*dx + dy*dy <= 1.
inline void square_to_disc(double x, double y, double* dx, double* dy)
{
    const double a = 2.0 * x - 1.0, b = 2.0 * y - 1.0;
    if (a == 0.0 && b == 0.0) { *dx = 0.0; *dy = 0.0; return; }
    double r, phi;
    if (fabs(a) > fabs(b)) { r = a; phi = (kPi / 4.0) * (b / a); }
    else { r = b; phi = (kPi / 2.0) - (kPi / 4.0) * (a / b); }
    *dx = r * cos(phi);
    *dy = r * sin(phi);
}

// The focal length in metres of a lens with this field of view (degrees, top to bottom) on a 35 mm frame.
inline double focal_m(double fov_deg)
{
    if (!(fov_deg > 0.1)) fov_deg = 0.1;
    if (fov_deg > 179.0) fov_deg = 179.0;
    return 0.012 / tan(fov_deg * kPi / 360.0);
}

// The opening's radius in metres for an f-number (0 or less: a pinhole, no blur).
inline double aperture_radius_m(double fov_deg, double fnum)
{
    return fnum > 0.0 ? focal_m(fov_deg) / (2.0 * fnum) : 0.0;
}

// Picture k of a photo: where on the opening the eye is (metres along the camera's right and up), and the
// fraction of a pixel the picture moves (-0.5..0.5 each). Picture 0 is the middle of the opening and no
// move: the picture the free camera shows anyway.
inline void lens_sample(unsigned k, double radius_m, double* ox, double* oy, double* px, double* py)
{
    if (k == 0) { *ox = *oy = *px = *py = 0.0; return; }
    double dx, dy;
    square_to_disc(halton(k, 2), halton(k, 3), &dx, &dy);
    *ox = dx * radius_m;
    *oy = dy * radius_m;
    *px = halton(k, 5) - 0.5;
    *py = halton(k, 7) - 0.5;
}

// Which way a projection matrix (16 floats, m[row * 4 + column]) carries w: 1 when its w is the last column
// (row vectors, v * M, as the free camera's views are), 0 when it is the last row (column vectors, M * v).
// The w entry of a perspective projection is exactly 1 or -1; the depth entry beside it is a near-plane term.
inline int projection_rows(const float m[16])
{
    const double a = fabs(fabs((double)m[11]) - 1.0), b = fabs(fabs((double)m[14]) - 1.0);
    return a <= b ? 1 : 0;
}

// The picture moved by (sx, sy) in the screen's -1..1 units: x' = x + sx w, y' = y + sy w.
inline void shift_projection(float m[16], double sx, double sy, int rows)
{
    if (rows) {
        for (int i = 0; i < 4; i++) {
            m[i * 4 + 0] = (float)(m[i * 4 + 0] + sx * m[i * 4 + 3]);
            m[i * 4 + 1] = (float)(m[i * 4 + 1] + sy * m[i * 4 + 3]);
        }
    } else {
        for (int j = 0; j < 4; j++) {
            m[0 * 4 + j] = (float)(m[0 * 4 + j] + sx * m[3 * 4 + j]);
            m[1 * 4 + j] = (float)(m[1 * 4 + j] + sy * m[3 * 4 + j]);
        }
    }
}

// The shift that keeps the focus plane in place for an eye moved by (ox, oy) metres, plus the pixel move
// (px, py in pixels, w x h the picture), for a projection whose scales are p00 and p11.
inline void lens_shift(double p00, double p11, double ox, double oy, double focus_m, double px, double py,
                       double w, double h, double* sx, double* sy)
{
    const double f = focus_m > 0.05 ? focus_m : 0.05;
    *sx = p00 * ox / f + (w > 0.0 ? 2.0 * px / w : 0.0);
    *sy = p11 * oy / f + (h > 0.0 ? 2.0 * py / h : 0.0);
}

// The screen's colour curve (sRGB) and back: the pictures are added up in light, not in screen values, so a
// blurred bright light comes out as bright as through a lens.
inline double srgb_to_linear(double c)
{
    return c <= 0.04045 ? c / 12.92 : pow((c + 0.055) / 1.055, 2.4);
}
inline double linear_to_srgb(double c)
{
    if (c <= 0.0) return 0.0;
    if (c >= 1.0) return 1.0;
    return c <= 0.0031308 ? c * 12.92 : 1.055 * pow(c, 1.0 / 2.4) - 0.055;
}

}  // namespace gt5photomath
