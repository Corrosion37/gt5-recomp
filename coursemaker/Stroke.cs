// GT5 Course Maker: a line drawn by hand (or traced from a picture) becomes a Shape.
//
// The line is evened out, joined to a lap, freed of crossings and smoothed. Its direction along the way is then split
// into stretches that turn evenly (straights and bends) with as few of them as describe it well; where two straights
// meet lies a corner point. Shape.Fit makes the result buildable. When that fails the line is smoothed further and tried
// again, so every line that is long enough becomes a road.
using System;
using System.Collections.Generic;

namespace Gt5CourseMaker
{
    static class Stroke
    {
        // detail: 1 = as drawn; more = simpler, rounder. Null only for a line too short to mean anything.
        public static Shape Road(IList<double[]> drawn, bool closed, double width, double detail)
        {
            double[] x, y;
            if (!Even(drawn, out x, out y)) return null;
            if (closed) Grow(x, y);
            for (int attempt = 0; attempt < 22; attempt++)
            {
                double more = Math.Pow(1.45, attempt % 11), size = attempt < 11 ? 1 : 1.6;
                double[] px = (double[])x.Clone(), py = (double[])y.Clone();
                if (size > 1) for (int i = 0; i < px.Length; i++) { px[i] *= size; py[i] *= size; }
                bool loop = closed;
                if (loop) Join(ref px, ref py);
                Resample(ref px, ref py, loop, 0);
                Uncross(ref px, ref py, loop);
                double len = Length(px, py, loop), ds = len / (loop ? px.Length : px.Length - 1);
                Smooth(px, py, loop, Math.Max(10, len * 0.0035) * detail * more / ds);
                if (Shape.Crosses(px, py, loop) >= 0) Uncross(ref px, ref py, loop);
                Resample(ref px, ref py, loop, px.Length);
                if (loop) { Flatten(px, py); Resample(ref px, ref py, loop, px.Length); }
                var s = Corners(px, py, loop, 0.5 * detail * more);
                if (s == null) continue;
                for (int k = 0; k < 4 && Gather(s); k++) { }
                if (s.Nodes.Count < (loop ? 3 : 2)) continue;
                s.W = new[] { width };
                StartHere(s);
                var f = s.Fit(-1);
                if (f != null) return f;
            }
            return null;
        }

        static bool Even(IList<double[]> d, out double[] x, out double[] y)
        {
            var lx = new List<double>(); var ly = new List<double>();
            foreach (var p in d)
            {
                if (double.IsNaN(p[0] + p[1]) || double.IsInfinity(p[0] + p[1])) continue;
                int n = lx.Count;
                if (n > 0 && Math.Abs(lx[n - 1] - p[0]) + Math.Abs(ly[n - 1] - p[1]) < 0.01) continue;
                lx.Add(p[0]); ly.Add(p[1]);
            }
            x = lx.ToArray(); y = ly.ToArray();
            return x.Length >= 3 && Length(x, y, false) > 60;
        }

        public static double Length(double[] x, double[] y, bool closed)
        {
            double l = 0;
            for (int i = 1; i < x.Length; i++) l += Math.Sqrt((x[i] - x[i - 1]) * (x[i] - x[i - 1]) + (y[i] - y[i - 1]) * (y[i] - y[i - 1]));
            if (closed) { int e = x.Length - 1; l += Math.Sqrt((x[0] - x[e]) * (x[0] - x[e]) + (y[0] - y[e]) * (y[0] - y[e])); }
            return l;
        }

        // Evenly spaced points. count 0: about one every 8 m, 160 to 900.
        public static void Resample(ref double[] x, ref double[] y, bool closed, int count)
        {
            double len = Length(x, y, closed);
            int n = count > 0 ? count : (int)Math.Max(160, Math.Min(900, len / 8)), m = x.Length, e = closed ? m : m - 1;
            var ox = new double[n]; var oy = new double[n];
            double step = len / (closed ? n : n - 1), at = 0;
            int k = 0;
            for (int i = 0; i < e && k < n; i++)
            {
                int j = (i + 1) % m;
                double l = Math.Sqrt((x[j] - x[i]) * (x[j] - x[i]) + (y[j] - y[i]) * (y[j] - y[i]));
                while (k < n && k * step <= at + l + 1e-9)
                {
                    double f = l > 1e-12 ? Math.Min(1, Math.Max(0, (k * step - at) / l)) : 0;
                    ox[k] = x[i] + (x[j] - x[i]) * f; oy[k] = y[i] + (y[j] - y[i]) * f; k++;
                }
                at += l;
            }
            while (k < n) { ox[k] = closed ? x[0] : x[m - 1]; oy[k] = closed ? y[0] : y[m - 1]; k++; }
            x = ox; y = oy;
        }

        // Most hands draw past the start or stop short of it: the lap is cut where its two ends come closest.
        static void Join(ref double[] x, ref double[] y)
        {
            Resample(ref x, ref y, false, 400);
            int n = x.Length, bi = 0, bj = n - 1;
            double len = Length(x, y, false), best = double.MaxValue;
            for (int i = 0; i < n / 7; i++)
                for (int j = n - 1; j > n - n / 7; j--)
                {
                    double d = Math.Sqrt((x[i] - x[j]) * (x[i] - x[j]) + (y[i] - y[j]) * (y[i] - y[j])) + (i + (n - 1 - j)) * len / n * 0.35;
                    if (d < best) { best = d; bi = i; bj = j; }
                }
            var ox = new double[bj - bi + 1]; var oy = new double[bj - bi + 1];
            Array.Copy(x, bi, ox, 0, ox.Length); Array.Copy(y, bi, oy, 0, oy.Length);
            x = ox; y = oy;
            // both ends lean over to each other when they nearly meet, so no step is left between them
            int m = x.Length, h = Math.Max(3, m / 12);
            double gx = x[0] - x[m - 1], gy = y[0] - y[m - 1];
            if (Math.Sqrt(gx * gx + gy * gy) > len * 0.05) return;
            int far = Math.Max(2, m / 30);
            if (Math.Abs(RoadGeometry.Angle(Math.Atan2(y[far] - y[0], x[far] - x[0]) - Math.Atan2(y[m - 1] - y[m - 1 - far], x[m - 1] - x[m - 1 - far]))) > 1) return;     // a corner was meant
            for (int i = 0; i < h; i++)
            {
                double f = 1 - (double)i / h; f = 0.5 * f * f * (3 - 2 * f);
                x[i] -= gx * f; y[i] -= gy * f; x[m - 1 - i] += gx * f; y[m - 1 - i] += gy * f;
            }
            Array.Resize(ref x, m - 1); Array.Resize(ref y, m - 1);
        }

        // Where the line crosses itself the way between the two crossing points is driven the other way round: the same
        // line, touching there instead of crossing. Each one makes the line shorter, so this ends.
        static void Uncross(ref double[] x, ref double[] y, bool closed)
        {
            int n = x.Length;
            for (int round = 0; round < 4000; round++)
            {
                int b, a = Shape.Crosses(x, y, closed, out b);
                if (a < 0) return;
                if (a > b) { int t = a; a = b; b = t; }
                int inside = b - a, outside = closed ? n - inside : n;
                if (Math.Min(inside, outside) < n * 0.035)
                {
                    // a little curl nobody meant to draw: cut off
                    var kx = new List<double>(); var ky = new List<double>();
                    for (int i = 0; i < n; i++) if (inside <= outside ? i <= a || i > b : i > a && i <= b) { kx.Add(x[i]); ky.Add(y[i]); }
                    x = kx.ToArray(); y = ky.ToArray(); n = x.Length;
                    continue;
                }
                // steps a..a+1 and b..b+1 cross: turn a+1..b round
                for (int i = a + 1, j = b; i < j; i++, j--)
                {
                    double t = x[i]; x[i] = x[j]; x[j] = t;
                    t = y[i]; y[i] = y[j]; y[j] = t;
                }
            }
        }

        public static void Smooth(double[] x, double[] y, bool closed, double sigma)
        {
            int n = x.Length, h = Math.Min(n / 3, (int)Math.Ceiling(sigma * 3));
            if (h < 1) return;
            var k = new double[h + 1];
            double sum = 0;
            for (int i = 0; i <= h; i++) { k[i] = Math.Exp(-0.5 * i * i / (sigma * sigma)); sum += i == 0 ? k[i] : 2 * k[i]; }
            var ox = new double[n]; var oy = new double[n];
            for (int i = 0; i < n; i++)
            {
                double sx = 0, sy = 0;
                for (int d = -h; d <= h; d++)
                {
                    int j = i + d; double qx, qy;
                    if (closed) { j = ((j % n) + n) % n; qx = x[j]; qy = y[j]; }
                    else if (j < 0) { int m = Math.Min(n - 1, -j); qx = 2 * x[0] - x[m]; qy = 2 * y[0] - y[m]; }              // an open road keeps its ends
                    else if (j >= n) { int m = Math.Max(0, 2 * n - 2 - j); qx = 2 * x[n - 1] - x[m]; qy = 2 * y[n - 1] - y[m]; }
                    else { qx = x[j]; qy = y[j]; }
                    double w = k[Math.Abs(d)];
                    sx += qx * w; sy += qy * w;
                }
                ox[i] = sx / sum; oy[i] = sy / sum;
            }
            Array.Copy(ox, x, n); Array.Copy(oy, y, n);
        }

        // A small drawing has no room for the start straight without losing its shape: it is made bigger, about its middle.
        static void Grow(double[] x, double[] y)
        {
            double[] px = (double[])x.Clone(), py = (double[])y.Clone();
            Join(ref px, ref py); Resample(ref px, ref py, true, 240); Uncross(ref px, ref py, true); Smooth(px, py, true, 2.5);
            double len = Length(px, py, true), cx = 0, cy = 0, f = 1;
            for (int i = 0; i < px.Length; i++) { cx += px[i] / px.Length; cy += py[i] / py.Length; }
            if (len < 1) return;
            if (len < 1800) f = 1800 / len;
            for (int k = 0; k < 7 && len * f < 5200; k++, f *= 1.13)
            {
                int i; double lift;
                if (Flattest(px, py, (Shape.StartRoom + 75) / f, out i, out lift) < 0.009 * len) break;
            }
            if (f <= 1) return;
            for (int i = 0; i < x.Length; i++) { x[i] = cx + (x[i] - cx) * f; y[i] = cy + (y[i] - cy) * f; }
        }

        // Where the lap is nearest to a straight of that length: how far off it is, where it begins, and the way to its middle line.
        static double Flattest(double[] x, double[] y, double want, out int at, out double lift)
        {
            int n = x.Length, w = Math.Max(2, (int)Math.Round(want / (Length(x, y, true) / n)));
            double best = double.MaxValue; at = 0; lift = 0;
            if (w > n * 0.45) return best;
            for (int i = 0; i < n; i++)
            {
                int j = (i + w) % n;
                double dx = x[j] - x[i], dy = y[j] - y[i], l = Math.Sqrt(dx * dx + dy * dy), lo = 0, hi = 0;
                if (l < 1) continue;
                for (int k = 1; k < w; k++) { int q = (i + k) % n; double o = (dx * (y[q] - y[i]) - dy * (x[q] - x[i])) / l; lo = Math.Min(lo, o); hi = Math.Max(hi, o); }
                double score = hi - lo + Math.Max(0, want * 0.96 - l) * 2;
                // not from the middle of a bend: the way there and on should already point along it
                int back = (i - 2 + n) % n, on = (j + 2) % n; double way = Math.Atan2(dy, dx);
                double a = Math.Abs(RoadGeometry.Angle(Math.Atan2(y[i] - y[back], x[i] - x[back]) - way)), b = Math.Abs(RoadGeometry.Angle(Math.Atan2(y[on] - y[j], x[on] - x[j]) - way));
                score += (a + b) * 12 + (Math.Max(0, a - 0.45) + Math.Max(0, b - 0.45)) * 90;
                if (score < best) { best = score; at = i; lift = (lo + hi) / 2; }
            }
            return best;
        }

        // The start and pits need a long straight: the stretch of the lap that is nearly one already becomes one.
        static void Flatten(double[] x, double[] y)
        {
            int n = x.Length;
            double ds = Length(x, y, true) / n, want = Shape.StartRoom + 75;
            int w = (int)Math.Round(want / ds);
            if (w > n * 0.4) return;                                  // a small lap: Fit makes the room
            double lift; int bi;
            double best = Flattest(x, y, want, out bi, out lift);
            if (best < 3) return;
            int bj = (bi + w) % n;
            double ax = x[bi], ay = y[bi], ux = x[bj] - ax, uy = y[bj] - ay, ul = Math.Sqrt(ux * ux + uy * uy);
            ux /= ul; uy /= ul;
            int soft = Math.Max(4, (int)Math.Round(Math.Min(best * 9 + 60, 400) / ds));
            soft = Math.Min(soft, (n - w) / 2 - 1);
            var ox = (double[])x.Clone(); var oy = (double[])y.Clone();
            for (int k = -soft; k <= w + soft; k++)
            {
                int q = ((bi + k) % n + n) % n;
                double at = (ox[q] - ax) * ux + (oy[q] - ay) * uy, off = -(ox[q] - ax) * uy + (oy[q] - ay) * ux;
                double f = k < 0 ? 1 + (double)k / soft : k > w ? 1 - (double)(k - w) / soft : 1;
                f = f * f * (3 - 2 * f);
                // inside: onto the line; beside it the way there fades out
                double move = k >= 0 && k <= w ? lift - off : lift * f;
                x[q] = ox[q] - uy * move; y[q] = oy[q] + ux * move;
            }
        }

        // Corner points closer together than the tightest bends allow are one bend that was drawn too small: a single
        // corner takes their place, or the two of a hairpin.
        static bool Gather(Shape s)
        {
            int n = s.Nodes.Count;
            if (n < 5) return false;
            var tight = new bool[n];
            int free = -1;
            for (int i = 0; i < n; i++)
            {
                int j = s.Next(i);
                if (j < 0) continue;
                double ti = s.Turn(i), tj = s.Turn(j);
                double need = Shape.Tightest(ti) * Math.Tan(Math.Abs(ti) / 2) + Shape.Tightest(tj) * Math.Tan(Math.Abs(tj) / 2) + Shape.Between;
                tight[i] = Shape.Dist(s.Nodes[i], s.Nodes[j]) < Math.Min(90, need);
                if (!tight[i]) free = i;
            }
            if (free < 0) return false;
            var o = new List<Node>(); bool any = false;
            for (int k = 1; k <= n; )
            {
                int i = (free + k) % n, c = 1;
                if (!s.Closed) { i = k - 1; }
                while (c < 5 && k + c <= n && tight[(i + c - 1) % n]) c++;
                bool ends = !s.Closed && (i == 0 || i + c - 1 >= n - 1);
                if (c == 1 || ends || n - c < 3) { for (int q = 0; q < c; q++) o.Add(s.Nodes[(i + q) % n]); k += c; continue; }
                k += c; any = true;
                var a = s.Nodes[i]; var b = s.Nodes[(i + c - 1) % n]; var p = s.Nodes[s.Prev(i)]; var e = s.Nodes[s.Next((i + c - 1) % n)];
                double sum = 0, mx = 0, my = 0;
                for (int q = 0; q < c; q++) { sum += s.Turn((i + q) % n); mx += s.Nodes[(i + q) % n].X / c; my += s.Nodes[(i + q) % n].Y / c; }
                double h0 = Math.Atan2(a.Y - p.Y, a.X - p.X), h1 = h0 + sum;
                if (Math.Abs(sum) < 1.9)
                {
                    double den = Math.Sin(h1 - h0), x = mx, y = my;
                    if (Math.Abs(den) > 0.25)
                    {
                        double u = ((b.X - a.X) * Math.Sin(h1) - (b.Y - a.Y) * Math.Cos(h1)) / den, ix = a.X + Math.Cos(h0) * u, iy = a.Y + Math.Sin(h0) * u;
                        if ((ix - mx) * (ix - mx) + (iy - my) * (iy - my) < 3600) { x = ix; y = iy; }
                    }
                    a.X = x; a.Y = y; a.R = Math.Max(a.R, Shape.MinRadius); o.Add(a);
                    continue;
                }
                // a hairpin: two corners side by side, square to the way in and out, at the tip
                double mid = Math.Atan2((a.Y - p.Y) / Shape.Dist(a, p) - (e.Y - b.Y) / Shape.Dist(e, b), (a.X - p.X) / Shape.Dist(a, p) - (e.X - b.X) / Shape.Dist(e, b));   // out of the tip
                double tip = double.MinValue;
                for (int q = 0; q < c; q++) { var w = s.Nodes[(i + q) % n]; tip = Math.Max(tip, (w.X - mx) * Math.Cos(mid) + (w.Y - my) * Math.Sin(mid)); }
                double side = sum > 0 ? 1 : -1, half = (Shape.MinRadius + 2) * Math.Tan(Math.Min(Math.PI, Math.Abs(sum)) / 4) + Shape.Between / 2 + 1;
                double tx = mx + Math.Cos(mid) * tip, ty = my + Math.Sin(mid) * tip, vx = -Math.Sin(mid) * side, vy = Math.Cos(mid) * side;
                a.X = tx - vx * half; a.Y = ty - vy * half; b.X = tx + vx * half; b.Y = ty + vy * half;
                a.R = b.R = Shape.MinRadius + 2;
                o.Add(a); o.Add(b);
            }
            s.Nodes = o;
            return any;
        }

        struct Run { public int A, B; public double Head0, Slope; }   // samples A..B; the direction at A and how it changes per metre

        // The line in stretches of even turning, and from them the corner points. price: what one more stretch must save.
        static Shape Corners(double[] x, double[] y, bool closed, double price)
        {
            int n = x.Length;
            double ds = Length(x, y, closed) / (closed ? n : n - 1);
            int e = closed ? n : n - 1;                                   // steps between samples
            // begin in the middle of the straightest part, so no bend is cut in two
            if (closed)
            {
                int w = Math.Max(3, n / 24), bi = 0; double best = double.MaxValue;
                for (int i = 0; i < n; i++)
                {
                    double t = 0;
                    for (int k = -w; k < w; k++) t += Math.Abs(Bend(x, y, i + k, n));
                    if (t < best) { best = t; bi = i; }
                }
                Turn(ref x, bi); Turn(ref y, bi);
            }
            var th = new double[e];
            for (int i = 0; i < e; i++)
            {
                int j = (i + 1) % n;
                double a = Math.Atan2(y[j] - y[i], x[j] - x[i]);
                th[i] = i == 0 ? a : th[i - 1] + RoadGeometry.Angle(a - th[i - 1]);
            }
            // sums for a straight-line fit of th over any run
            var s1 = new double[e + 1]; var su = new double[e + 1]; var suu = new double[e + 1]; var st = new double[e + 1]; var stt = new double[e + 1]; var sut = new double[e + 1];
            for (int i = 0; i < e; i++)
            {
                double u = i, t = th[i];
                s1[i + 1] = s1[i] + 1; su[i + 1] = su[i] + u; suu[i + 1] = suu[i] + u * u; st[i + 1] = st[i] + t; stt[i + 1] = stt[i] + t * t; sut[i + 1] = sut[i] + u * t;
            }
            var cost = new double[e + 1]; var from = new int[e + 1];
            int least = Math.Max(2, (int)Math.Round(12 / ds)), longest = e;
            for (int b = 1; b <= e; b++)
            {
                cost[b] = double.MaxValue; from[b] = 0;
                for (int a = Math.Max(0, b - longest); a <= b - 1; a++)
                {
                    if (b - a < least && a != 0 || cost[a] == double.MaxValue) continue;
                    double g, h, err = Line(a, b, s1, su, suu, st, stt, sut, out g, out h) * ds;
                    double c = cost[a] + err + price;
                    if (c < cost[b]) { cost[b] = c; from[b] = a; }
                }
            }
            var runs = new List<Run>();
            for (int b = e; b > 0; b = from[b])
            {
                double g, h; Line(from[b], b, s1, su, suu, st, stt, sut, out g, out h);
                runs.Insert(0, new Run { A = from[b], B = b, Head0 = h + g * from[b], Slope = g / ds });
            }
            // the straight lines the road follows, in order: the straights themselves, and the direction where two bends meet
            var lines = new List<double[]>();          // x, y, direction, radius of the bend that leads to it (0: none known)
            double pending = 0;
            for (int i = 0; i < runs.Count; i++)
            {
                var r = runs[i];
                double len = (r.B - r.A) * ds, turn = r.Slope * len;
                if (Math.Abs(turn) < 0.07 || Math.Abs(r.Slope) < 1.0 / 1400)
                {
                    double mx = 0, my = 0; int c = 0;
                    for (int k = r.A; k <= r.B; k++) { mx += x[k % n]; my += y[k % n]; c++; }
                    lines.Add(new[] { mx / c, my / c, r.Head0 + r.Slope * len / 2, pending });
                    pending = 0;
                    continue;
                }
                // a bend; long ones in parts of 100 degrees or less
                int parts = Math.Max(1, (int)Math.Ceiling(Math.Abs(turn) / 1.75));
                double radius = 1 / Math.Abs(r.Slope);
                bool afterStraight = pending == 0 && lines.Count > 0 && i > 0 && IsStraight(runs[i - 1], ds);
                if (!afterStraight) { lines.Add(At(x, y, r.A, r.Head0, pending)); }
                for (int k = 1; k < parts; k++)
                {
                    int m = r.A + (int)Math.Round((r.B - r.A) * (double)k / parts);
                    lines.Add(At(x, y, m, r.Head0 + r.Slope * (m - r.A) * ds, radius));
                }
                pending = radius;
            }
            if (!closed && pending > 0) { var l = runs[runs.Count - 1]; lines.Add(At(x, y, l.B, l.Head0 + l.Slope * (l.B - l.A) * ds, pending)); pending = 0; }
            var s = new Shape { Closed = closed };
            int q = lines.Count;
            if (closed)
            {
                if (q < 3) return null;
                if (pending > 0 && lines[0][3] == 0) lines[0][3] = pending;
                for (int i = 0; i < q; i++) Meet(s, lines[i], lines[(i + 1) % q]);
                if (s.Nodes.Count < 3) return null;
            }
            else
            {
                s.Add(x[0], y[0], 100);
                for (int i = 0; i + 1 < q; i++) Meet(s, lines[i], lines[i + 1]);
                s.Add(x[n - 1], y[n - 1], 100);
            }
            Settle(s, x, y);
            return s;
        }
        static bool IsStraight(Run r, double ds) { double turn = r.Slope * (r.B - r.A) * ds; return Math.Abs(turn) < 0.07 || Math.Abs(r.Slope) < 1.0 / 1400; }
        static double[] At(double[] x, double[] y, int i, double head, double r) { return new[] { x[i % x.Length], y[i % x.Length], head, r }; }

        // The corner point where two of the lines meet. Lines that hardly differ make none.
        static void Meet(Shape s, double[] a, double[] b)
        {
            double t = RoadGeometry.Angle(b[2] - a[2]);
            if (Math.Abs(t) < 0.035) return;
            double ax = Math.Cos(a[2]), ay = Math.Sin(a[2]), bx = Math.Cos(b[2]), by = Math.Sin(b[2]), den = ax * by - ay * bx;
            double dx = b[0] - a[0], dy = b[1] - a[1], d = Math.Sqrt(dx * dx + dy * dy);
            double x = (a[0] + b[0]) / 2, y = (a[1] + b[1]) / 2;
            if (Math.Abs(den) > 0.03)
            {
                double u = (dx * by - dy * bx) / den;
                double ix = a[0] + ax * u, iy = a[1] + ay * u, far = Math.Sqrt((ix - x) * (ix - x) + (iy - y) * (iy - y));
                if (far > d * 1.6 + 30) { double k = (d * 1.6 + 30) / far; ix = x + (ix - x) * k; iy = y + (iy - y) * k; }
                x = ix; y = iy;
            }
            s.Add(x, y, b[3] > 0 ? b[3] : Math.Min(400, 40 / Math.Abs(t)));
        }

        static double Line(int a, int b, double[] s1, double[] su, double[] suu, double[] st, double[] stt, double[] sut, out double g, out double h)
        {
            double n = b - a, u = su[b] - su[a], uu = suu[b] - suu[a], t = st[b] - st[a], tt = stt[b] - stt[a], ut = sut[b] - sut[a];
            double den = n * uu - u * u;
            if (n < 2 || den < 1e-9) { g = 0; h = n > 0 ? t / n : 0; return 0; }
            g = (n * ut - u * t) / den; h = (t - g * u) / n;
            return Math.Max(0, tt - h * t - g * ut);
        }
        static double Bend(double[] x, double[] y, int i, int n)
        {
            i = ((i % n) + n) % n; int p = (i - 1 + n) % n, q = (i + 1) % n;
            return RoadGeometry.Angle(Math.Atan2(y[q] - y[i], x[q] - x[i]) - Math.Atan2(y[i] - y[p], x[i] - x[p]));
        }
        static void Turn(ref double[] v, int by) { int n = v.Length; var o = new double[n]; for (int i = 0; i < n; i++) o[i] = v[(i + by) % n]; v = o; }

        // The corner points move until the road lies on the line as well as it can.
        static void Settle(Shape s, double[] x, double[] y)
        {
            int n = s.Nodes.Count;
            for (int round = 0; round < 10; round++)
            {
                var lap = new Lap(s, false);
                int m = Math.Min(400, x.Length * 2);
                double ds = lap.Length / (s.Closed ? m : m - 1);
                var px = new double[m]; var py = new double[m]; var a = new int[m]; var f = new double[m];
                lap.Weights(m, ds, px, py, a, f);
                var mx = new double[n]; var my = new double[n]; var w = new double[n];
                for (int i = 0; i < m; i++)
                {
                    double bd = double.MaxValue; int bj = 0;
                    // near the same place along the line, so a hairpin's two sides aren't mixed up
                    for (int k = 0; k < x.Length; k++)
                    {
                        double d = (x[k] - px[i]) * (x[k] - px[i]) + (y[k] - py[i]) * (y[k] - py[i]);
                        if (d < bd) { bd = d; bj = k; }
                    }
                    int b = s.Next(a[i]); if (b < 0) b = a[i];
                    double ex = x[bj] - px[i], ey = y[bj] - py[i], g0 = 1 - f[i], g1 = f[i];
                    mx[a[i]] += ex * g0; my[a[i]] += ey * g0; w[a[i]] += g0 * g0; mx[b] += ex * g1; my[b] += ey * g1; w[b] += g1 * g1;
                }
                for (int i = 0; i < n; i++)
                {
                    if (w[i] < 1e-6 || (!s.Closed && (i == 0 || i == n - 1))) continue;
                    double vx = mx[i] / w[i] * 0.45, vy = my[i] / w[i] * 0.45, l = Math.Sqrt(vx * vx + vy * vy), most = 20;
                    if (l > most) { vx *= most / l; vy *= most / l; }
                    s.Nodes[i].X += vx; s.Nodes[i].Y += vy;
                }
            }
        }

        // The start wants the longest straight there is. When none is long enough, the corners along the flattest way go.
        public static void StartHere(Shape s)
        {
            if (!s.Closed) { s.StartNode = s.Nodes[0].Id; return; }
            int n = s.Nodes.Count;
            double best = double.MaxValue; int bi = 0, bc = 0;
            double want = Shape.LineGood + Shape.AfterLine + 60;
            for (int i = 0; i < n; i++)
                for (int c = 0; c <= 3 && c <= n - 4; c++)
                {
                    var a = s.Nodes[i]; var b = s.Nodes[(i + c + 1) % n];
                    double dx = b.X - a.X, dy = b.Y - a.Y, l = Math.Sqrt(dx * dx + dy * dy), dev = 0;
                    if (l < 1) continue;
                    for (int k = 1; k <= c; k++) { var q = s.Nodes[(i + k) % n]; dev = Math.Max(dev, Math.Abs((q.X - a.X) * dy - (q.Y - a.Y) * dx) / l); }
                    double score = dev * 3 + Math.Max(0, want - l) - Math.Min(200, Math.Max(0, l - want)) * 0.1 + c * 4;
                    if (score < best) { best = score; bi = i; bc = c; }
                }
            int id = s.Nodes[bi].Id;
            var drop = new List<int>();
            for (int k = 1; k <= bc; k++) drop.Add(s.Nodes[(bi + k) % n].Id);
            foreach (int d in drop) s.Nodes.RemoveAt(s.IndexOf(d));
            s.StartNode = id;
        }
    }
}
