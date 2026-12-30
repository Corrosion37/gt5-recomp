// GT5 Course Maker: from a Shape to the road the game stores (rows, segments, zones; Road.cs) and back.
//
// The rows are laid out as the game lays out its own: 4 m apart on straights and 2 m in bends, five points each, with
// row 0 at the start of the straight that holds the start line, a wide verge on the pits' side there, heights without
// kinks, bends leaning in and out gently. Zones follow the pattern of the game's own tracks: tiles of about 100 or 200 m
// between the section bounds, bigger scenery where bends begin, small ones in sharp bends.
using System;
using System.Collections.Generic;

namespace Gt5CourseMaker
{
    static class Builder
    {
        public const double Verge = 3, PitVerge = 17, StartVerge = 3.4;      // metres beside the road; the pits stand on the wide one
        public const double Crest = 260;                                       // a crest or dip no sharper than this radius
        const double Slide = 33;                                               // the wide verge narrows over this length

        public static double UnitEnd(Lap lap) { return Math.Min(lap.UnitEnd, lap.Length * 0.6); }

        // How far the wide verge reaches along the lap, 0..1.
        public static double Pit(Lap lap, double s)
        {
            double to = Math.Min(lap.Straight0 - Math.Max(0, lap.Of.LineAt - lap.Line), UnitEnd(lap) + Slide), L = lap.Length;
            double d = s > L / 2 ? s - L : s;
            if (d < -Slide || d > to) return 0;
            return Math.Max(0, Math.Min(1, d < 0 ? 1 + d / Slide : (to - d) / Slide));
        }

        // The road's width at s: as asked, but never less than the start needs there.
        public static double Width(Lap lap, double s)
        {
            double w = Shape.Sample(lap.Of.W, s, lap.Length, lap.Of.Closed, 13.5), L = lap.Length, end = lap.Line + Shape.AfterLine;
            double d = lap.Of.Closed && s > L / 2 ? s - L : s, near = d < 0 ? -d : d > end ? d - end : 0;
            if (w < Shape.StartWidth && near < 60) { double f = near / 60; f = f * f * (3 - 2 * f); w = Shape.StartWidth + (w - Shape.StartWidth) * f; }
            return Math.Max(Shape.MinWidth, Math.Min(Shape.MaxWidth, w));
        }

        // The heights the road gets, count of them evenly along the lap: as asked for, without slopes or crests a car would
        // jump off, and gentle at the start.
        public static double[] Heights(Lap lap, int count)
        {
            bool loop = lap.Of.Closed;
            double L = lap.Length, ds = L / (loop ? count : count - 1), end = lap.Line + Shape.AfterLine;
            var h = new double[count];
            for (int i = 0; i < count; i++) h[i] = Shape.Sample(lap.Of.H, i * ds, L, loop, 0);
            var land = lap.Of.Lies ? Land.Of(lap.Of.Place) : null; if (land != null) return Lie(lap, land, count, lap.Of.H.Length > 0 ? h : null);
            var g = new double[count];                 // the most it may rise from i to i + 1
            for (int i = 0; i < count; i++)
            {
                double s = i * ds, d = loop && s > L / 2 ? s - L : s, near = d < 0 ? -d : d > end ? d - end : 0;
                g[i] = ds * (Shape.StartGrade + (Shape.MaxGrade - Shape.StartGrade) * Math.Min(1, near / 120));
            }
            Limit(h, g, loop);
            int half = Math.Max(1, (int)Math.Round(18 / ds));
            Box(h, half, loop); Box(h, half, loop); Ease(h, ds, Crest, loop); return h;
        }
        // Crests and dips no sharper than the radius.
        static void Ease(double[] h, double ds, double radius, bool loop)
        {
            int count = h.Length; double most = ds * ds / radius;
            for (int round = 0; round < 60; round++)
            {
                double worst = 0;
                for (int i = 0; i < count; i++)
                {
                    int a = i - 1, b = i + 1;
                    if (loop) { a = (a + count) % count; b %= count; } else if (a < 0 || b >= count) continue;
                    double c = h[a] + h[b] - 2 * h[i], over = Math.Abs(c) - most;
                    if (over <= 0) continue;
                    worst = Math.Max(worst, over);
                    double m = Math.Sign(c) * over / 6 * 1.6;
                    h[i] += 2 * m; h[a] -= m * 0.5; h[b] -= m * 0.5;
                }
                if (worst < most * 0.05) break;
            }
        }

        // ---- on the scenery's own land ----------------------------------------------------------------------------------
        // The ground under the road, count places along the lap: the highest across its width, verges and lean counted in.
        static double[] Ground(Lap lap, Land land, int count)
        {
            bool loop = lap.Of.Closed; double L = lap.Length, ds = L / (loop ? count : count - 1); var h = new double[count]; var lean = Lean(lap, count);
            for (int i = 0; i < count; i++)
            {
                double s = Math.Min(L, i * ds), x, y, tx, ty, k; lap.At(loop ? s : Math.Min(s, L - 1e-6), out x, out y, out tx, out ty, out k); double w = Width(lap, s) / 2, left = w + Verge, right = w + Verge + (PitVerge - Verge) * Pit(lap, s), top = double.MinValue;
                for (int q = 0; q <= 4; q++) { double o = left - (left + right) * q / 4; top = Math.Max(top, land.At(x - ty * o, -(y + tx * o)) - Math.Max(-w - 1, Math.Min(w + 1, o)) * lean[i]); }
                h[i] = top + Land.Above;
            }
            return h;
        }
        // The smoothest line that stays just above the ground: no steeper than asked for, gentle at the start, round over crests and through
        // dips. up: what the player wants on top of that, in metres.
        public static double[] Lie(Lap lap, Land land, int count, double[] up)
        {
            bool loop = lap.Of.Closed; double L = lap.Length, ds = L / (loop ? count : count - 1), end = lap.Line + Shape.AfterLine, steep = lap.Of.Steep, start = Math.Min(steep, 0.06); var ground = Ground(lap, land, count); var h = (double[])ground.Clone(); var g = new double[count];
            for (int i = 0; i < count; i++) { double s = i * ds, d = loop && s > L / 2 ? s - L : s, near = d < 0 ? -d : d > end ? d - end : 0; g[i] = ds * (start + (steep - start) * Math.Min(1, near / 120)); }
            Settle(h, ground, g, ds, loop); if (up == null) return h; bool any = false; for (int i = 0; i < count; i++) { any |= up[i] > 0.05; h[i] += Math.Max(0, up[i]); } if (any) Settle(h, ground, g, ds, loop); return h;
        }
        static void Settle(double[] h, double[] ground, double[] g, double ds, bool loop)
        {
            int n = h.Length, half = Math.Max(1, (int)Math.Round(20 / ds));
            for (int round = 0; round < (loop ? 2 : 1); round++)
            {
                for (int i = 1; i < n + (loop ? 1 : 0); i++) { int a = i - 1, b = i % n; h[b] = Math.Max(h[b], h[a] - g[a]); }
                for (int i = n - (loop ? 1 : 2); i >= 0; i--) { int b = (i + 1) % n; h[i] = Math.Max(h[i], h[b] - g[i]); }
            }
            Box(h, half, loop); Box(h, half, loop); Ease(h, ds, 170, loop);
            // where that took a crest off, the road is lifted over it, with a long run up
            for (int go = 0; go < 8; go++)
            {
                double worst = 0; var d = new double[n]; for (int i = 0; i < n; i++) { d[i] = Math.Max(0, ground[i] - h[i]); worst = Math.Max(worst, d[i]); } if (worst < 0.03) return;
                var m = new double[n]; int reach = 2 * half; for (int i = 0; i < n; i++) if (d[i] > 0) for (int k = -reach; k <= reach; k++) { int j = i + k; if (loop) j = (j + n) % n; else if (j < 0 || j >= n) continue; m[j] = Math.Max(m[j], d[i]); }
                Box(m, half, loop); Box(m, half, loop); for (int i = 0; i < n; i++) h[i] += Math.Max(0, m[i]) * 1.02;
            }
        }

        // The nearest heights that never rise or fall faster than g: halfway between the highest and the lowest such line.
        static void Limit(double[] h, double[] g, bool loop)
        {
            int n = h.Length;
            var hi = (double[])h.Clone(); var lo = (double[])h.Clone();
            for (int round = 0; round < (loop ? 2 : 1); round++)
            {
                for (int i = 1; i < n + (loop ? 1 : 0); i++) { int a = i - 1, b = i % n; hi[b] = Math.Min(hi[b], hi[a] + g[a]); lo[b] = Math.Max(lo[b], lo[a] - g[a]); }
                for (int i = n - (loop ? 1 : 2); i >= 0; i--) { int b = (i + 1) % n; hi[i] = Math.Min(hi[i], hi[b] + g[i]); lo[i] = Math.Max(lo[i], lo[b] - g[i]); }
            }
            for (int i = 0; i < n; i++) h[i] = (hi[i] + lo[i]) / 2;
        }
        static void Box(double[] h, int half, bool loop)
        {
            int n = h.Length;
            if (n < 2 * half + 2) return;
            var sum = new double[n + 2 * half + 1];
            for (int i = 0; i < n + 2 * half; i++)
            {
                int j = i - half;
                double v = loop ? h[((j % n) + n) % n] : j < 0 ? 2 * h[0] - h[Math.Min(n - 1, -j)] : j >= n ? 2 * h[n - 1] - h[Math.Max(0, 2 * n - 2 - j)] : h[j];
                sum[i + 1] = sum[i] + v;
            }
            for (int i = 0; i < n; i++) h[i] = (sum[i + 2 * half + 1] - sum[i]) / (2 * half + 1);
        }

        // How the road leans at s, as the rise per metre to the left (a left bend leans left: below 0).
        static double[] Lean(Lap lap, int count)
        {
            bool loop = lap.Of.Closed;
            double ds = lap.Length / (loop ? count : count - 1);
            var v = new double[count];
            int part = 0;
            for (int i = 0; i < count; i++)
            {
                double s = Math.Min(lap.Length, i * ds);
                while (part < lap.Parts.Count - 1 && lap.Parts[part].S1 < s) part++;
                var p = lap.Parts[part];
                if (p.Arc) v[i] = -Math.Sign(p.Turn) * Math.Tan(p.Bank * Math.PI / 180);
            }
            int half = Math.Max(1, (int)Math.Round(9 / ds));
            Box(v, half, loop); Box(v, half, loop);
            return v;
        }

        // ---- the road --------------------------------------------------------------------------------------------------
        public static StoredRoad Road(Shape s, Lap lap, uint seed, int sections)
        {
            int count = Math.Max(32, (int)Math.Round(lap.Length / 4));
            bool loop = s.Closed;
            var h = Heights(lap, count); var lean = Lean(lap, count);
            var rows = new List<float[]>(); var segs = new List<RoadSegment>();
            for (int pi = 0; pi < lap.Parts.Count; pi++)
            {
                var p = lap.Parts[pi];
                if (p.Len < 0.02) continue;
                double step = !p.Arc ? 4 : p.R > 300 ? 3 : Math.Max(1.2, Math.Min(2, p.R * 0.05));
                int steps = Math.Max(p.Arc ? 2 : 1, (int)Math.Round(p.Len / step));
                bool first = rows.Count == 0;
                var last = segs.Count > 0 ? segs[segs.Count - 1] : null;
                if (last != null && !p.Arc && last.Radius == 0) last.Points += steps;                   // two straights in line are one
                else segs.Add(new RoadSegment { Start = Math.Max(0, rows.Count - 1), Points = steps + 1, Radius = p.Arc ? (float)(Math.Sign(p.Turn) * p.R) : 0f });
                for (int k = first ? 0 : 1; k <= steps; k++) rows.Add(Row(lap, pi, p.S0 + p.Len * k / steps, h, lean));
            }
            if (loop) rows[rows.Count - 1] = rows[0];
            var r = new StoredRoad { Edited = true, Rows = rows.ToArray(), Segments = segs, Flags = loop ? 1u : 0u, TemplateCode = s.Place };
            var cum = r.Cumulative();
            double L = cum[r.N - 1], f = L / lap.Length;                       // the hills make the road a little longer than its map
            r.Length = (float)L;
            r.StartDistance = (float)(At(cum, lap, r, lap.Line));
            double end = Ends(r);
            if (s.Bounds != null && s.Bounds.Count == sections - 1) foreach (float b in s.Bounds) r.SectionBounds.Add((float)(b * f));
            double before = First(r) + 100; bool cramped = r.SectionBounds.Count != sections - 1;
            foreach (float b in r.SectionBounds) { cramped |= b < before || b > end - 100; before = b + 200; }
            if (cramped) Spread(r, sections, end);
            r.Zones = Zones(r, s.Zones, f, Bends(lap, f), end, seed);
            FixZones(r);
            return r;
        }
        static double First(StoredRoad r) { return Math.Min(r.StartDistance / Units.Start(r.TemplateCode, r.Closed).Ratio, r.Length * 0.6); }
        // Where the start and, on a one-way road, the finish are; what is left between the units of both ends here.
        static double Ends(StoredRoad r)
        {
            if (r.Closed) { r.GoalDistance = r.StartDistance; return r.Length; }
            double a = Units.Finish(r.TemplateCode, r.Length, First(r)); r.GoalDistance = (float)(a + (r.Length - a) * Units.With(r.TemplateCode, Unit.Last).Ratio); return a;
        }
        static void Spread(StoredRoad r, int sections, double end) { double from = First(r); r.SectionBounds.Clear(); for (int k = 1; k < sections; k++) r.SectionBounds.Add((float)(from + (end - from) * k / sections)); }

        // A road in another scenery, or one whose units the game couldn't build: the rows stay, the units are chosen anew.
        public static StoredRoad Suit(StoredRoad was, ulong place, uint seed)
        {
            var r = was.Copy(); r.TemplateCode = place; r.Edited = true; int sections = r.SectionBounds.Count + 1; var u = Units.Start(place, r.Closed);
            if (!r.Closed) r.StartDistance = (float)u.Line; else if (r.StartDistance < 60) r.StartDistance = (float)Math.Min(Shape.LineMin, r.Length * 0.1);
            double end = Ends(r); Spread(r, sections, end); r.Zones = Zones(r, null, 1, Bends(r), end, seed); FixZones(r); return r;
        }

        // The length along the finished rows at the place s of the lap.
        static double At(double[] cum, Lap lap, StoredRoad r, double s)
        {
            double x, y, tx, ty, k;
            lap.At(s, out x, out y, out tx, out ty, out k);
            double best = double.MaxValue, at = 0;
            int to = Math.Min(r.N - 1, r.Segments[0].Points + 200);
            for (int i = 0; i < to; i++)
            {
                double ax = r.Rows[i][6], ay = -r.Rows[i][8], bx = r.Rows[i + 1][6] - ax, by = -r.Rows[i + 1][8] - ay, l2 = bx * bx + by * by;
                double u = l2 > 0 ? Math.Max(0, Math.Min(1, ((x - ax) * bx + (y - ay) * by) / l2)) : 0;
                double dx = ax + bx * u - x, dy = ay + by * u - y, d = dx * dx + dy * dy;
                if (d < best) { best = d; at = cum[i] + (cum[i + 1] - cum[i]) * u; }
            }
            return at;
        }

        // How far the ground may reach to one side at s (side + left): on the inside of a bend it ends well before the
        // bend's middle, and it narrows to that on the way there.
        static double Reach(Lap lap, int part, double s, double side)
        {
            double most = 1000;
            int n = lap.Parts.Count;
            for (int k = -2; k <= 2; k++)
            {
                int i = part + k; double o = 0;
                if (i < 0 || i >= n) { if (!lap.Of.Closed) continue; o = i < 0 ? -lap.Length : lap.Length; i = (i + n) % n; }
                var p = lap.Parts[i];
                if (!p.Arc || p.Turn * side < 0) continue;
                double d = s < p.S0 + o ? p.S0 + o - s : s > p.S1 + o ? s - p.S1 - o : 0;
                most = Math.Min(most, 0.8 * p.R + d * 0.7);
            }
            return most;
        }

        static float[] Row(Lap lap, int part, double s, double[] h, double[] lean)
        {
            var p = lap.Parts[part];
            double x, y, tx, ty, k, L = lap.Length;
            Lap.On(p, s, out x, out y, out tx, out ty, out k);
            bool loop = lap.Of.Closed;
            double z = Shape.Sample(h, s, L, loop, 0), t = Shape.Sample(lean, s, L, loop, 0), w = Width(lap, s) / 2, pit = Pit(lap, s);
            double left = Verge + (StartVerge - Verge) * pit, right = Verge + (PitVerge - Verge) * pit;
            left = Math.Max(1, Math.Min(left, Reach(lap, part, s, 1) - w)); right = Math.Max(1, Math.Min(right, Reach(lap, part, s, -1) - w));
            var row = new float[15];
            double[] off = { w + left, w, 0, -w, -w - right };
            for (int q = 0; q < 5; q++)
            {
                double o = off[q], lie = Math.Max(-w - 1, Math.Min(w + 1, o));      // the verge flattens out beside a leaning road
                row[3 * q] = (float)(x - ty * o); row[3 * q + 1] = (float)(z + lie * t); row[3 * q + 2] = (float)-(y + tx * o);
            }
            return row;
        }

        // ---- zones -----------------------------------------------------------------------------------------------------
        static double Dice(uint seed, int a, int b) { return Rng.Mix(Rng.Mix(seed, (uint)a * 977u + 13u), (uint)b * 131u + 7u) / 4294967296.0; }

        class Bend { public double S0, S1, R; public bool Right; public int Id; }
        static void On(List<RoadZone> z, Unit u, double s) { z.Add(new RoadZone { Kind = u.Kind, Above = true, Start = (float)s, End = (float)(s + u.Length) }); }
        static List<Bend> Bends(Lap lap, double f)
        {
            var b = new List<Bend>(); foreach (var p in lap.Parts) if (p.Arc) b.Add(new Bend { S0 = p.S0 * f, S1 = p.S1 * f, R = p.R, Right = p.Turn < 0, Id = p.Id }); return b;
        }
        static List<Bend> Bends(StoredRoad r)
        {
            var b = new List<Bend>(); var c = r.Cumulative();
            foreach (var g in r.Segments) if (g.Radius != 0) { double a = c[g.Start], e = c[Math.Min(r.N, g.Start + g.Points) - 1], q = Math.Abs(g.Radius); b.Add(new Bend { S0 = a, S1 = e, R = q, Right = g.Radius < 0, Id = b.Count + 1 }); }
            return b;
        }

        // end: where the last unit of a one-way road begins, the road's end on a loop. own: a game track's own zones, in
        // metres of the lap (times f: of the rows); they stay where they still fit.
        static List<RoadZone> Zones(StoredRoad r, List<RoadZone> own, double f, List<Bend> bends, double end, uint seed)
        {
            var z = new List<RoadZone>(); ulong place = r.TemplateCode;
            var start = Units.Start(place, r.Closed); var join = Units.With(place, Unit.Join); double at = First(r), from = at, L = r.Length;
            z.Add(new RoadZone { Kind = start.Kind, Start = 0, End = (float)at });
            for (int k = 0; k <= r.SectionBounds.Count; k++)
            {
                if (k == r.SectionBounds.Count) { Fill(z, own, f, place, at, end, seed, k); break; }
                double to = r.SectionBounds[k] - (join == null ? 0 : join.Line); Fill(z, own, f, place, at, to, seed, k); at = to;
                if (join != null) { at = to + join.Length; z.Add(new RoadZone { Kind = join.Kind, Start = (float)to, End = (float)at }); }
            }
            if (!r.Closed) z.Add(new RoadZone { Kind = Units.With(place, Unit.Last).Kind, Start = (float)end, End = (float)L });
            if (own != null)
            {
                foreach (var q in own) if (q.Above) { double s = Math.Max(from, q.Start * f), e = r.Closed ? q.End * f : Math.Min(end, q.End * f); if (e - s > 20) z.Add(new RoadZone { Kind = q.Kind, Above = true, Start = (float)s, End = (float)e }); }
                return z;
            }
            // what stands on them, layer by layer, as the game's own maker lays it (Units.cs)
            double stop = r.Closed ? L : end; int layer = 0;
            foreach (var y in Units.On(place))
            {
                layer++;
                if (y.Bends)
                {
                    double free = from;
                    foreach (var p in bends)
                    {
                        if (p.R >= y.Widest || p.S1 - p.S0 < y.Shortest || Dice(seed, p.Id, layer * 16) >= y.Chance) continue;
                        var u = (p.Right ? y.Right : y.Left).By(Dice(seed, p.Id, layer * 16 + 1)); double s = y.Early ? p.S0 : (p.S0 + p.S1 - u.Length) / 2;
                        if (s < free || s + u.Length > stop - 1) continue;
                        On(z, u, s); if (y.Alone) free = s + u.Length;
                        var w = (p.Right ? y.WithRight : y.WithLeft).By(Dice(seed, p.Id, layer * 16 + 2)); if (w != null && s + y.After + w.Length <= stop - 1) On(z, w, s + y.After);
                    }
                    continue;
                }
                int i = 0; double to = y.Whole ? L : stop;
                for (double s = y.Whole || y.Zero && !r.Closed ? 0 : from; s < to - 20 && i < 4000; i++) { var u = y.Right.By(Dice(seed, i, layer * 16 + 3)); if (u.Kind != Unit.Gap) On(z, u, s); s += u.Length; }
            }
            return z;
        }

        // From..to with the plain units that were there, new ones where theirs would be stretched or squeezed too far.
        static void Fill(List<RoadZone> z, List<RoadZone> own, double f, ulong place, double from, double to, uint seed, int run)
        {
            var had = new List<RoadZone>();
            if (own != null)
                foreach (var q in own)
                {
                    if (q.Above || Units.Role(place, q.Kind) != Unit.Plain) continue;
                    double s = Math.Max(from, q.Start * f), e = Math.Min(to, q.End * f), len = Units.Of(place)[q.Kind].Length; if (e - s > len * 0.6) had.Add(new RoadZone { Kind = q.Kind, Start = (float)s, End = (float)e });
                }
            if (had.Count == 0) { Tile(z, place, from, to, seed, run); return; }
            had[0].Start = (float)from; had[had.Count - 1].End = (float)to; for (int i = 1; i < had.Count; i++) had[i - 1].End = had[i].Start;
            for (int i = 0; i < had.Count; i++) { var q = had[i]; if (q.End - q.Start > Units.Of(place)[q.Kind].Length * 1.5) Tile(z, place, q.Start, q.End, seed, run * 64 + i + 7); else z.Add(q); }
        }

        // The scenery's plain units one after another, stretched together to fill from..to; more long ones than short ones,
        // never the same twice in a row.
        static void Tile(List<RoadZone> z, ulong place, double from, double to, uint seed, int run)
        {
            if (to - from < 1) return;
            var all = new List<Unit>(); foreach (var u in Units.Of(place)) if (u.Role == Unit.Plain && u.Length >= 60 && !u.Above && !u.Never) all.Add(u);
            double least = double.MaxValue, left = to - from, sum = 0; foreach (var u in all) least = Math.Min(least, u.Length);
            var pick = new List<Unit>(); Unit before = null;
            for (int i = 0; pick.Count == 0 || left > least * 0.5; i++)
            {
                bool big = left >= least * 1.75 && Dice(seed, run * 64 + i, 5) > 0.3;
                var may = all.FindAll(delegate(Unit u) { return u.Length > least * 1.2 == big && u != before && u.Length < left + least * 0.5; });
                if (may.Count == 0) may = all.FindAll(delegate(Unit u) { return u.Length < least * 1.2; });
                before = may[(int)(Dice(seed, run * 64 + i, 6) * may.Count)]; pick.Add(before); left -= before.Length; sum += before.Length;
            }
            double at = from, k = (to - from) / sum;
            for (int i = 0; i < pick.Count; i++) { double e = i == pick.Count - 1 ? to : at + pick[i].Length * k; z.Add(new RoadZone { Kind = pick[i].Kind, Start = (float)at, End = (float)e }); at = e; }
        }

        // The run of units covers the road from 0 to its end without gaps, those above end on it, the bounds rise.
        static void FixZones(StoredRoad r)
        {
            var run = new List<RoadZone>(); var other = new List<RoadZone>();
            foreach (var z in r.Zones) (z.Above ? other : run).Add(z);
            run.Sort(delegate(RoadZone a, RoadZone b) { return a.Start.CompareTo(b.Start); });
            if (run.Count == 0) run.Add(new RoadZone { Kind = Units.Start(r.TemplateCode, r.Closed).Kind, End = r.Length });
            run[0].Start = 0;
            for (int i = 1; i < run.Count; i++)                    // the units at the ends keep their length, those between them give way
            {
                float at = i == 1 ? run[0].End : Math.Max(run[i - 1].Start, Math.Min(r.Length, run[i].Start));
                run[i].Start = run[i - 1].End = at;
            }
            run[run.Count - 1].End = r.Length;
            run.RemoveAll(delegate(RoadZone z) { return z.End - z.Start < 0.01f; });
            other.RemoveAll(delegate(RoadZone z) { z.Start = Math.Max(0, z.Start); if (z.End > r.Length) z.End = r.Length; return z.End - z.Start < 20; });
            r.Zones = run; r.Zones.AddRange(other);
            float before = 0;
            for (int i = 0; i < r.SectionBounds.Count; i++)
            {
                float b = Math.Max(before + 1, Math.Min(r.Length - 1 - (r.SectionBounds.Count - i), r.SectionBounds[i]));
                r.SectionBounds[i] = b; before = b;
            }
        }

        // ---- from one shape to the next --------------------------------------------------------------------------------
        // Heights, widths and a game track's own zones stay with the bends they lie at when the lap changes.
        public static void Carry(Shape was, Lap wasLap, Shape now, Lap nowLap)
        {
            var a = new List<double[]>();                                 // { new place, old place } per bend both have
            foreach (var n in now.Nodes)
                if (was.IndexOf(n.Id) >= 0) a.Add(new[] { nowLap.Apex(n.Id), wasLap.Apex(n.Id) });
            a.Sort(delegate(double[] p, double[] q) { return p[0].CompareTo(q[0]); });
            double L0 = wasLap.Length, L1 = nowLap.Length;
            if (now.Closed && a.Count > 0)
            {
                double low = a[0][1];
                for (int i = 1; i < a.Count; i++) while (a[i][1] < a[i - 1][1] - 1e-6) a[i][1] += L0;
                for (int i = a.Count - 1; i > 0; i--) if (a[i][1] > low + L0 + 1e-6) a.RemoveAt(i);    // out of order: the road was turned about
                a.Add(new[] { a[0][0] + L1, a[0][1] + L0 });
            }
            else if (!now.Closed) { a.RemoveAll(delegate(double[] p) { return p[0] <= 0 || p[0] >= L1; }); a.Insert(0, new double[] { 0, 0 }); a.Add(new[] { L1, L0 }); }
            Func<double, int, double> map = delegate(double s, int from)   // from 0: new place to old; 1: old to new
            {
                double Lf = from == 0 ? L1 : L0, Lt = from == 0 ? L0 : L1;
                if (a.Count < 2) return s / Lf * Lt;
                if (now.Closed) { while (s < a[0][from]) s += Lf; while (s > a[a.Count - 1][from]) s -= Lf; }
                for (int i = 1; i < a.Count; i++)
                    if (s <= a[i][from] || i == a.Count - 1)
                    {
                        double d = a[i][from] - a[i - 1][from];
                        double v = a[i - 1][1 - from] + (d > 1e-9 ? (s - a[i - 1][from]) / d : 0) * (a[i][1 - from] - a[i - 1][1 - from]);
                        if (now.Closed) { v %= Lt; if (v < 0) v += Lt; }
                        return v;
                    }
                return 0;
            };
            int m = Samples(L1);
            var h = new double[m]; var w = new double[m];
            for (int i = 0; i < m; i++)
            {
                double s = map(now.Closed ? L1 * i / m : L1 * i / (m - 1), 0);
                h[i] = Shape.Sample(was.H, s, L0, was.Closed, 0); w[i] = Shape.Sample(was.W, s, L0, was.Closed, 13.5);
            }
            now.H = h; now.W = w;
            if (was.Zones != null && was.Place == now.Place)
            {
                var z = new List<RoadZone>();
                foreach (var q in was.Zones)                       // the ends and the joins are made anew (Zones)
                {
                    if (Units.Role(now.Place, q.Kind) != Unit.Plain) continue;
                    double s = map(q.Start, 1), e = q.End >= L0 - 0.5 ? L1 : map(q.End, 1);
                    if (e < s) e = L1;
                    if (e - s > 5) z.Add(new RoadZone { Kind = q.Kind, Above = q.Above, Start = (float)s, End = (float)e });
                }
                now.Zones = z;
            }
            if (was.Bounds != null && was.Place == now.Place)
            {
                now.Bounds = new List<float>();
                foreach (float b in was.Bounds) now.Bounds.Add((float)map(b, 1));
                now.Bounds.Sort();
            }
        }
        // The same shape in another scenery: where row 0 lies follows its start unit, and its units are its own.
        public static Shape Move(Shape s, Lap lap, ulong place)
        {
            if (s.Place == place) return s;
            var c = s.Copy(); c.Place = place; c.Seat = 0; c.Zones = null; c.Bounds = null; Carry(s, lap, c, new Lap(c)); return c;
        }
        public static int Samples(double length) { return Math.Max(40, (int)Math.Round(length / Shape.Step)); }

        // A shape's heights and widths written out at the usual spacing, so a part of them can be changed.
        public static void Spread(Shape s, Lap lap)
        {
            int m = Samples(lap.Length);
            if (s.H.Length == m && s.W.Length == m) { s.H = (double[])s.H.Clone(); s.W = (double[])s.W.Clone(); return; }
            var h = new double[m]; var w = new double[m];
            for (int i = 0; i < m; i++)
            {
                double at = s.Closed ? lap.Length * i / m : lap.Length * i / (m - 1);
                h[i] = Shape.Sample(s.H, at, lap.Length, s.Closed, 0); w[i] = Shape.Sample(s.W, at, lap.Length, s.Closed, 13.5);
            }
            s.H = h; s.W = w;
        }

        // Rolling country: a height for every place on the map, so two parts of the road near each other lie alike.
        public static double Hill(double x, double y, uint seed)
        {
            double h = 0, size = 1500, high = 0.62;
            for (int k = 0; k < 3; k++)
            {
                double a = Dice(seed, k, 20) * 6.283, px = Dice(seed, k, 21) * 6.283, py = Dice(seed, k, 22) * 6.283, c = Math.Cos(a), s = Math.Sin(a);
                h += high * Math.Sin((x * c + y * s) / size * 6.283 + px) * Math.Cos((y * c - x * s) / (size * 1.3) * 6.283 + py);
                size *= 0.47; high *= 0.42;
            }
            return h;
        }
        public static void Hills(Shape s, Lap lap, double metres, uint seed)
        {
            int m = Samples(lap.Length);
            s.H = new double[m];
            double low = 0;
            for (int i = 0; i < m; i++)
            {
                double x, y, tx, ty, k;
                lap.At(s.Closed ? lap.Length * i / m : lap.Length * i / (m - 1), out x, out y, out tx, out ty, out k);
                s.H[i] = Hill(x, y, seed) * metres; low = i == 0 ? s.H[0] : Math.Min(low, s.H[i]);
            }
            for (int i = 0; i < m; i++) s.H[i] -= low;
        }

        // ---- back: a stored road as a Shape --------------------------------------------------------------------------------
        // Null when the road isn't made of straights and bends (an old hand-pulled one): the caller fits it like a drawn line.
        public static Shape FromRoad(StoredRoad r)
        {
            var s = new Shape { Closed = r.Closed, Place = r.TemplateCode, Seat = Shape.There };
            var c = r.Cumulative();
            var lines = new List<double[]>();
            double pending = 0, bank = 0;
            for (int i = 0; i < r.Segments.Count; i++)
            {
                var g = r.Segments[i];
                int a = g.Start, b = g.Start + g.Points - 1;
                if (a < 0 || b >= r.N || b <= a) return null;
                double[] ta = Way(r, a, b, true, g.Radius), tb = Way(r, a, b, false, g.Radius);
                if (g.Radius == 0)
                {
                    double ax = r.Rows[a][6], ay = -r.Rows[a][8], bx = r.Rows[b][6], by = -r.Rows[b][8], l = Math.Sqrt((bx - ax) * (bx - ax) + (by - ay) * (by - ay));
                    if (l < 1e-3) continue;
                    for (int k = a + 1; k < b; k++)
                        if (Math.Abs((r.Rows[k][6] - ax) * (by - ay) - (-r.Rows[k][8] - ay) * (bx - ax)) / l > 0.35) return null;
                    lines.Add(new[] { (ax + bx) / 2, (ay + by) / 2, Math.Atan2(by - ay, bx - ax), pending, bank }); pending = 0; bank = 0;
                    continue;
                }
                double turn = 0;
                for (int k = a + 1; k < b; k++) turn += RoadGeometry.Angle(Head(r, k) - Head(r, k - 1));
                turn += turn / Math.Max(1, b - a - 1);                        // the half steps at both ends
                double R = Math.Abs(g.Radius), len = c[b] - c[a], lean = 0;
                if (Math.Abs(len / R - Math.Abs(turn)) > 0.12 + 0.1 * Math.Abs(turn)) return null;
                int mid = (a + b) / 2;
                double w = Math.Sqrt(Sq(r.Rows[mid][3] - r.Rows[mid][9]) + Sq(r.Rows[mid][5] - r.Rows[mid][11]));
                if (w > 1) lean = Math.Max(0, Math.Atan((r.Rows[mid][10] - r.Rows[mid][4]) / w * Math.Sign(turn)) * 180 / Math.PI);
                if (lines.Count == 0 || pending > 0) { lines.Add(new[] { ta[0], ta[1], ta[2], pending, bank }); }
                int parts = Math.Max(1, (int)Math.Ceiling(Math.Abs(turn) / 1.75));
                for (int k = 1; k < parts; k++)
                {
                    int m = a + (int)Math.Round((b - a) * (double)k / parts);
                    double[] tm = Way(r, m, b, true, g.Radius);
                    lines.Add(new[] { tm[0], tm[1], tm[2], R, lean });
                }
                pending = R; bank = lean;
            }
            if (!r.Closed)
            {
                if (pending > 0) { double[] e = Way(r, Math.Max(0, r.N - 6), r.N - 1, false, 0); lines.Add(new[] { e[0], e[1], e[2], pending, bank }); }
                s.Add(r.Rows[0][6], -r.Rows[0][8], 100);
            }
            int q = lines.Count;
            if (r.Closed && pending > 0) { lines[0][3] = pending; lines[0][4] = bank; }
            for (int i = 0; i + (r.Closed ? 0 : 1) < q; i++)
            {
                var a = lines[i]; var b = lines[(i + 1) % q];
                double t = RoadGeometry.Angle(b[2] - a[2]);
                if (Math.Abs(t) < 0.004) continue;
                double ax = Math.Cos(a[2]), ay = Math.Sin(a[2]), bx = Math.Cos(b[2]), by = Math.Sin(b[2]), den = ax * by - ay * bx;
                double u = ((b[0] - a[0]) * by - (b[1] - a[1]) * bx) / den;
                var n = s.Add(a[0] + ax * u, a[1] + ay * u, b[3] > 0 ? b[3] : 200);
                n.Bank = Math.Min(Shape.MaxBank, b[4]);
            }
            if (!r.Closed) s.Add(r.Rows[r.N - 1][6], -r.Rows[r.N - 1][8], 100);
            if (s.Nodes.Count < (r.Closed ? 3 : 2)) return null;
            // the start line's straight
            double sx, sy; Place(r, c, r.StartDistance, out sx, out sy);
            double best = double.MaxValue;
            for (int i = 0; i < s.Nodes.Count; i++)
            {
                int j = s.Next(i); if (j < 0) continue;
                var a = s.Nodes[i]; var b = s.Nodes[j];
                double dx = b.X - a.X, dy = b.Y - a.Y, l2 = dx * dx + dy * dy, u = l2 > 0 ? Math.Max(0, Math.Min(1, ((sx - a.X) * dx + (sy - a.Y) * dy) / l2)) : 0;
                double d = Sq(a.X + dx * u - sx) + Sq(a.Y + dy * u - sy);
                if (d < best) { best = d; s.StartNode = a.Id; }
            }
            if (!r.Closed) s.StartNode = s.Nodes[0].Id;
            var lap = new Lap(s);
            if (r.Closed)
            {
                var n0 = s.Find(s.StartNode);
                s.LineAt = Math.Max(Shape.LineMin, Math.Sqrt(Sq(sx - n0.X) + Sq(sy - n0.Y)) - Tangent(lap, s.StartNode));
                if (lap.Straight0 < Shape.StartRoom || Math.Abs(new Lap(s).Line - lap.Line) < 8 && Math.Abs(s.LineAt - lap.Line) < 8) s.LineAt = -1;
                lap = new Lap(s);
            }
            // heights and widths as they are, from the new row 0 on
            double off; int cnt = Samples(lap.Length);
            s.H = new double[cnt]; s.W = new double[cnt];
            int near = 0;
            for (int i = 0; i < cnt; i++)
            {
                double x, y, tx, ty, k; lap.At(r.Closed ? lap.Length * i / cnt : lap.Length * i / (cnt - 1), out x, out y, out tx, out ty, out k);
                near = i == 0 ? Close(r, x, y, 0, r.N - 1) : Close(r, x, y, near - 5, near + 25);
                var row = r.Rows[near];
                s.H[i] = row[7]; s.W[i] = Math.Sqrt(Sq(row[3] - row[9]) + Sq(row[5] - row[11]));
            }
            // the zones, when the lap still begins where it did
            double o0 = lap.Nearest(r.Rows[0][6], -r.Rows[0][8], out off);
            if (Units.Of(r.TemplateCode) != null && Units.Fit(r) && Math.Abs(off) < 3 && (o0 < 6 || o0 > lap.Length - 6 || !r.Closed))
            {
                double f = lap.Length / Math.Max(1, r.Length);
                s.Zones = new List<RoadZone>(); s.Bounds = new List<float>();
                var run = Units.Run(r); foreach (var z in r.Zones) s.Zones.Add(new RoadZone { Kind = z.Kind, Above = !run.Contains(z), Start = (float)(z.Start * f), End = (float)(z.End * f) });
                foreach (float b in r.SectionBounds) s.Bounds.Add((float)(b * f));
            }
            return s;
        }
        static double Tangent(Lap lap, int id) { return lap.Radius(id) * Math.Tan(Math.Abs(lap.Of.Turn(lap.Of.IndexOf(id))) / 2); }
        static double Sq(double v) { return v * v; }
        static double Head(StoredRoad r, int k) { return Math.Atan2(-(r.Rows[k + 1][8] - r.Rows[k][8]), r.Rows[k + 1][6] - r.Rows[k][6]); }
        static int Close(StoredRoad r, double x, double y, int from, int to)
        {
            int m = r.Closed ? r.N - 1 : r.N, bi = 0; double best = double.MaxValue;
            for (int k = from; k <= to; k++)
            {
                int i = r.Closed ? ((k % m) + m) % m : Math.Max(0, Math.Min(m - 1, k));
                double d = Sq(r.Rows[i][6] - x) + Sq(-r.Rows[i][8] - y);
                if (d < best) { best = d; bi = i; }
            }
            return bi;
        }
        static void Place(StoredRoad r, double[] c, double s, out double x, out double y)
        {
            int i = 0;
            while (i < r.N - 2 && c[i + 1] < s) i++;
            double f = c[i + 1] > c[i] ? Math.Max(0, Math.Min(1, (s - c[i]) / (c[i + 1] - c[i]))) : 0;
            x = r.Rows[i][6] + (r.Rows[i + 1][6] - r.Rows[i][6]) * f; y = -(r.Rows[i][8] + (r.Rows[i + 1][8] - r.Rows[i][8]) * f);
        }
        // The place and direction at the start (or end) of rows a..b, the direction along the bend itself, not the step's.
        static double[] Way(StoredRoad r, int a, int b, bool start, float radius)
        {
            int i = start ? a : b, j = start ? Math.Min(r.N - 1, a + 1) : b - 1;
            double dx = r.Rows[j][6] - r.Rows[i][6], dy = -(r.Rows[j][8] - r.Rows[i][8]);
            if (!start) { dx = -dx; dy = -dy; }
            double h = Math.Atan2(dy, dx), l = Math.Sqrt(dx * dx + dy * dy);
            if (radius != 0) h += (start ? -1 : 1) * l / 2 / radius;
            return new[] { r.Rows[i][6], -(double)r.Rows[i][8], h };
        }
    }
}
