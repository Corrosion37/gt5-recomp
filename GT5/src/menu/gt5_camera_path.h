// gt5_camera_path.h - [campath] a camera path for the free camera: points the player set, and where the camera
// is between them at any moment. Nothing of Windows or the game here (gt5_camera_path.cpp plays it; a small
// test program checks this part, wants1217\wphoto\tools).
//
// A point is a free camera position (x, y, z in the world's metres, y up), its turn (yaw, pitch and roll in
// radians) and its zoom (the field of view, degrees). Each point after the first says how many seconds the
// camera takes to get there from the one before; a point marked as a cut is jumped to instead, after the
// camera has stayed that long where it was. Between cuts the camera moves along a smooth curve through the
// points (a Hermite curve with Catmull-Rom tangents over the times, so its speed changes smoothly too), starting
// and stopping gently at the ends of each part. The turn takes the short way round, and the zoom changes
// evenly to the eye (in the logarithm of the field of view).
//
// The file is text, one point a line, so a path can be shared and edited by hand:
//     # GT5 Recomp camera path 1
//     # seconds  x  y  z  yaw  pitch  roll  fov  [cut]      (angles in degrees)
//     0      12.50  3.20  -140.00  35.0  -4.0  0.0  40.0
//     4      18.00  2.80  -120.00  60.0  -2.0  0.0  30.0
//     2.5    -40.00 6.00  300.00   180.0 -8.0  5.0  20.0  cut
#pragma once
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>

namespace gt5campath {

const double kPi = 3.14159265358979323846;

struct Point {
    double pose[7];   // x, y, z, yaw, pitch, roll (radians), fov (degrees)
    double secs;      // from the point before (ignored for the first)
    bool cut;         // jumped to, after `secs` at the point before
};

inline double clampd(double v, double lo, double hi) { return v < lo ? lo : v > hi ? hi : v; }

// The angle b moved by whole turns to within half a turn of a. [hunt] In one step: a file's angle may be up to
// 1e7 degrees (parse takes that), and a turn at a time was some 30000 steps for each point of it, every frame.
inline double near_angle(double a, double b)
{
    return a + remainder(b - a, 2.0 * kPi);
}

class Path {
public:
    std::vector<Point> pts;

    // The whole path's length in seconds.
    double length() const
    {
        double t = 0.0;
        for (size_t i = 1; i < pts.size(); i++) t += pts[i].secs;
        return t;
    }

    // Where the camera is t seconds after the start (clamped to the path). false: no points.
    bool at(double t, double out[7]) const
    {
        if (pts.empty()) return false;
        if (pts.size() == 1 || t <= 0.0) { copy(pts[0].pose, out); return true; }
        // The parts between cuts, and the times of their points.
        double start = 0.0;
        size_t a = 0;
        while (a < pts.size()) {
            size_t b = a;   // the last point of this part
            double end = start;
            while (b + 1 < pts.size() && !pts[b + 1].cut) { end += pts[b + 1].secs; b++; }
            const bool last = b + 1 >= pts.size();
            const double hold_end = last ? end : end + pts[b + 1].secs;   // a cut waits at the part's last point
            if (t < hold_end || last) {
                if (t >= end || a == b) { copy(pts[b].pose, out); return true; }
                part(a, b, start, t, out);
                return true;
            }
            start = hold_end;
            a = b + 1;
        }
        copy(pts.back().pose, out);
        return true;
    }

    // The text of the file.
    std::string text() const
    {
        std::string s = "# GT5 Recomp camera path 1\n# seconds  x  y  z  yaw  pitch  roll  fov  [cut]   (angles in degrees)\n";
        char line[256];
        for (size_t i = 0; i < pts.size(); i++) {
            const Point& p = pts[i];
            snprintf(line, sizeof line, "%.3f %.3f %.3f %.3f %.2f %.2f %.2f %.2f%s\n", i ? p.secs : 0.0, p.pose[0], p.pose[1],
                     p.pose[2], p.pose[3] * 180.0 / kPi, p.pose[4] * 180.0 / kPi, p.pose[5] * 180.0 / kPi, p.pose[6],
                     p.cut && i ? " cut" : "");
            s += line;
        }
        return s;
    }

    // Read from the text of a file. Lines it can't read are skipped (count in *bad). false: no point at all.
    bool parse(const char* text, int* bad = nullptr)
    {
        pts.clear();
        int nbad = 0;
        const char* p = text ? text : "";
        while (*p) {
            const char* e = strchr(p, '\n');
            const size_t n = e ? (size_t)(e - p) : strlen(p);
            char line[512];
            const size_t k = n < sizeof line - 1 ? n : sizeof line - 1;
            memcpy(line, p, k);
            line[k] = 0;
            p += n + (e ? 1 : 0);
            char* c = line;
            while (*c == ' ' || *c == '\t' || *c == '\r') c++;
            if (!*c || *c == '#') continue;
            Point pt = {};
            char word[32] = "";
            double v[8];
            const int got = sscanf(c, "%lf %lf %lf %lf %lf %lf %lf %lf %31s", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5], &v[6], &v[7], word);
            bool ok = got >= 8;
            for (int i = 0; ok && i < 8; i++) ok = v[i] == v[i] && fabs(v[i]) < 1e7;   // no NaN, nothing absurd
            if (!ok) { nbad++; continue; }
            pt.secs = clampd(v[0], 0.0, 3600.0);
            for (int i = 0; i < 3; i++) pt.pose[i] = v[1 + i];
            pt.pose[3] = v[4] * kPi / 180.0;
            pt.pose[4] = clampd(v[5], -89.0, 89.0) * kPi / 180.0;
            pt.pose[5] = v[6] * kPi / 180.0;
            pt.pose[6] = clampd(v[7], 5.0, 120.0);
            pt.cut = got >= 9 && (word[0] == 'c' || word[0] == 'C');
            pts.push_back(pt);
        }
        if (!pts.empty()) { pts[0].cut = false; pts[0].secs = 0.0; }
        if (bad) *bad = nbad;
        return !pts.empty();
    }

private:
    static void copy(const double* a, double* out) { for (int i = 0; i < 7; i++) out[i] = a[i]; }

    // The values of one point as the curve uses them: angles unwrapped against the point before, zoom as a log.
    void values(size_t a, size_t b, std::vector<double>* v) const
    {
        v->assign((b - a + 1) * 7, 0.0);
        for (size_t i = a; i <= b; i++) {
            double* d = &(*v)[(i - a) * 7];
            for (int c = 0; c < 7; c++) d[c] = pts[i].pose[c];
            if (i > a) {
                const double* prev = &(*v)[(i - a - 1) * 7];
                for (int c = 3; c < 6; c++) d[c] = near_angle(prev[c], d[c]);
            }
            d[6] = log(clampd(d[6], 1.0, 170.0));
        }
    }

    // Points a..b (no cut between them), the first at time t0: the camera at time t.
    void part(size_t a, size_t b, double t0, double t, double out[7]) const
    {
        std::vector<double> v;
        values(a, b, &v);
        const size_t n = b - a + 1;
        std::vector<double> tk(n);
        tk[0] = t0;
        for (size_t i = 1; i < n; i++) tk[i] = tk[i - 1] + (pts[a + i].secs > 1e-3 ? pts[a + i].secs : 1e-3);
        size_t i = 0;
        while (i + 2 < n && t >= tk[i + 1]) i++;
        const double h = tk[i + 1] - tk[i];
        const double s = clampd((t - tk[i]) / h, 0.0, 1.0);
        const double s2 = s * s, s3 = s2 * s;
        const double h00 = 2 * s3 - 3 * s2 + 1, h10 = s3 - 2 * s2 + s, h01 = -2 * s3 + 3 * s2, h11 = s3 - s2;
        for (int c = 0; c < 7; c++) {
            const double p0 = v[i * 7 + c], p1 = v[(i + 1) * 7 + c];
            // Tangents over time (units a second), none at the part's ends: it starts and stops gently.
            const double m0 = (i == 0) ? 0.0 : (v[(i + 1) * 7 + c] - v[(i - 1) * 7 + c]) / (tk[i + 1] - tk[i - 1]);
            const double m1 = (i + 2 >= n) ? 0.0 : (v[(i + 2) * 7 + c] - v[i * 7 + c]) / (tk[i + 2] - tk[i]);
            out[c] = h00 * p0 + h10 * h * m0 + h01 * p1 + h11 * h * m1;
        }
        out[6] = exp(out[6]);
        out[4] = clampd(out[4], -1.55, 1.55);
    }
};

}  // namespace gt5campath
