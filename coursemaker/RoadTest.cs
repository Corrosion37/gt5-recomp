// GT5 Course Maker: --selftest's part for drawn roads. Random lines, drawn the way people draw (neat, shaky, crossing
// themselves, not closed, far too tight), must all become roads that keep the game's rules, and stay so when edited.
using System;
using System.Collections.Generic;
using System.Text;

namespace Gt5CourseMaker
{
    static class RoadTest
    {
        public static List<double[]> Line(Rng r, int kind)
        {
            var p = new List<double[]>();
            double size = r.Range(250, 1500), px = r.Range(0, 6.28), a2 = r.Range(0, 0.45), a3 = r.Range(0, 0.35), a5 = r.Range(0, 0.18), p2 = r.Range(0, 6.28), p3 = r.Range(0, 6.28), p5 = r.Range(0, 6.28), flat = r.Range(0.35, 1);
            int n = 60 + (int)(r.Next() * 300);
            double turn = r.Next() < 0.5 ? 1 : -1;
            if (kind == 0 || kind == 1 || kind == 5)              // a wobbly ring; 1: with a shaky hand; 5: left open or drawn past the start
            {
                double end = kind == 5 ? r.Range(0.72, 1.1) : r.Range(0.97, 1.03), shake = kind == 1 ? size * 0.012 : size * 0.002;
                for (int i = 0; i <= n; i++)
                {
                    double t = turn * 6.283 * end * i / n, q = size * (1 + a2 * Math.Sin(2 * t + p2) + a3 * Math.Sin(3 * t + p3) + a5 * Math.Sin(5 * t + p5));
                    p.Add(new[] { q * Math.Cos(t + px) + r.Range(-shake, shake), flat * q * Math.Sin(t + px) + r.Range(-shake, shake) });
                }
            }
            else if (kind == 2 || kind == 3)                        // from place to place; 3: anywhere, so it crosses itself
            {
                int c = 5 + (int)(r.Next() * 9);
                var k = new List<double[]>();
                for (int i = 0; i < c; i++)
                    k.Add(kind == 3 ? new[] { r.Range(-size, size), r.Range(-size, size) * flat } : new[] { size * r.Range(0.35, 1.1) * Math.Cos(6.283 * i / c), size * r.Range(0.35, 1.1) * Math.Sin(6.283 * i / c) });
                for (int i = 0; i < c; i++)
                {
                    var a = k[(i + c - 1) % c]; var b = k[i]; var d = k[(i + 1) % c]; var e = k[(i + 2) % c];
                    for (int j = 0; j < 16; j++)
                    {
                        double t = j / 16.0, t2 = t * t, t3 = t2 * t;
                        p.Add(new[] { 0.5 * (2 * b[0] + (d[0] - a[0]) * t + (2 * a[0] - 5 * b[0] + 4 * d[0] - e[0]) * t2 + (3 * b[0] - a[0] - 3 * d[0] + e[0]) * t3),
                                      0.5 * (2 * b[1] + (d[1] - a[1]) * t + (2 * a[1] - 5 * b[1] + 4 * d[1] - e[1]) * t2 + (3 * b[1] - a[1] - 3 * d[1] + e[1]) * t3) });
                    }
                }
            }
            else if (kind == 4)                                     // an eight
                for (int i = 0; i <= n; i++) { double t = 6.283 * i / n; p.Add(new[] { size * Math.Sin(t), size * flat * Math.Sin(2 * t) * 0.6 + a2 * size * Math.Sin(t) }); }
            else                                                    // straight strokes with sharp points, hairpins close together
            {
                int c = 3 + (int)(r.Next() * 5);
                double w = size / c;
                for (int i = 0; i < c; i++) { p.Add(new[] { -size + 2 * w * i, -size * flat * 0.7 }); p.Add(new[] { -size + 2 * w * i + w * r.Range(0.3, 1.2), size * flat * r.Range(0.1, 0.7) }); }
                p.Add(new[] { size, -size * flat * 0.7 }); p.Add(new[] { size * 0.9, -size * flat }); p.Add(new[] { -size, -size * flat * 0.95 });
            }
            return p;
        }

        public static string Run(int count, StringBuilder log)
        {
            int failed = 0; double least = 1e9, slow = 0;
            for (int i = 0; i < count; i++)
            {
                var r = new Rng(9000u + (uint)i);
                int kind = i % 7; bool closed = i % 10 != 9; var places = Theme.Ready;
                var watch = System.Diagnostics.Stopwatch.StartNew();
                var s = Stroke.Road(Line(r, kind), closed, r.Range(9, 20), 1);
                string bad = null;
                if (s == null) bad = "no road";
                else
                {
                    s = Builder.Move(s, new Lap(s), places[i % places.Length].Template);
                    var lap = new Lap(s);
                    Builder.Hills(s, lap, r.Range(0, 90), (uint)i);
                    slow = Math.Max(slow, watch.Elapsed.TotalMilliseconds);
                    bad = Rules(s, lap, (uint)i);
                    least = Math.Min(least, s.Clear(lap));
                    // a corner pulled somewhere, a hill, a bend made tight: still a road
                    for (int k = 0; k < 6 && bad == null; k++)
                    {
                        var e = s.Copy();
                        var n = e.Nodes[(int)(r.Next() * e.Nodes.Count)];
                        if (k % 3 == 2) n.R = r.Range(5, 600); else { n.X += r.Range(-150, 150); n.Y += r.Range(-150, 150); }
                        n.Bank = r.Range(0, 12);
                        var f = e.Fit(n.Id);
                        if (f == null) continue;
                        var fl = new Lap(f);
                        Builder.Carry(s, lap, f, fl);
                        for (int q = 0; q < f.H.Length / 5; q++) f.H[q + (f.H.Length / 3)] += r.Range(-30, 30);
                        bad = Rules(f, fl, (uint)i);
                        if (bad != null) bad = "after a change: " + bad;
                        s = f; lap = fl;
                    }
                }
                if (bad != null) { failed++; if (failed <= 12) log.AppendLine("  line " + i + " (kind " + kind + "): " + bad); }
            }
            log.AppendLine("  " + count + " drawn lines, " + failed + " failed, least room to spare " + least.ToString("0.0") + " m, slowest " + slow.ToString("0") + " ms");
            return failed == 0 ? null : failed + " drawn lines failed";
        }

        // The game's rules, and what a car needs: no kink, no wall.
        public static string Rules(Shape s, Lap lap, uint seed)
        {
            var road = Builder.Road(s, lap, seed, 5);
            var bad = RoadEdit.Check(road);
            if (bad.Count > 0) return bad[0];
            var g0 = road.Segments[0];
            var c = road.Cumulative();
            if (g0.Radius != 0) return "the first piece is no straight";
            if (road.Closed && road.StartDistance < 245 || c[g0.Points - 1] < road.StartDistance + 100) return "the start line isn't well inside the first piece: " + road.StartDistance.ToString("0") + " of " + c[g0.Points - 1].ToString("0");
            for (int i = 1; i < road.N; i++)
            {
                var a = road.Rows[i - 1]; var b = road.Rows[i];
                double d = c[i] - c[i - 1];
                if (d < 0.4 || d > 6.5) return "rows " + d.ToString("0.00") + " m apart at row " + i;
                if (Math.Abs(b[7] - a[7]) / d > (s.Lies ? Math.Max(0.08, s.Steep * 1.3) : Shape.MaxGrade * 1.15)) return "a slope of " + (100 * Math.Abs(b[7] - a[7]) / d).ToString("0") + " % at row " + i;
                // no row folds over the one before: each of its five points lies ahead
                double tx = b[6] - a[6], tz = b[8] - a[8];
                for (int k = 0; k < 5; k++) if ((b[3 * k] - a[3 * k]) * tx + (b[3 * k + 2] - a[3 * k + 2]) * tz <= 0) return "the road folds at row " + i;
            }
            foreach (var g in road.Segments) if (g.Radius != 0 && Math.Abs(g.Radius) < Shape.MinRadius - 0.5) return "a bend of " + g.Radius.ToString("0.0") + " m";
            return null;
        }
    }
}
