// GT5 Course Maker: real circuits from other Gran Turismo games, as Course Maker tracks.
//
// The circuits come as small JSON files (coursemaker\circuits\<id>.json, also built into the exe): the centre
// line of the race layout from OpenStreetMap (map data (c) OpenStreetMap contributors, Open Database License),
// a road width per point, heights from a public elevation model, and the corners. No game data is in them.
//
// A circuit is built on one of the player's own Course Maker tracks (a loop): that track gives the scenery, its
// settings and the parts of the file whose meaning isn't known. The game places the objects of the track's start
// area (its kind-9 zone, the first 800 m: grid, gantry, pits, the guardrails along them) as one rigid set, not
// from the road's rows, so those rows are kept exactly as the game made them; the circuit's straightest stretch of
// that length is laid along them and the rest of the circuit is joined on at both ends. A circuit that would have
// to change by more than MaxChange metres for that isn't built. Nothing is scaled.
using System;
using System.Collections;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Globalization;
using System.IO;
using System.Text;
using System.Web.Script.Serialization;
using System.Windows.Forms;

namespace Gt5CourseMaker
{
    class RealCircuit
    {
        public string Id = "", Name = "", Layout = "", Country = "", Place = "", Elevation = "", Heights = "", WidthNote = "", Credit = "", License = "";
        public string[] InGt = new string[0];
        public double Length, HeightDiff, Steepest, LongestStraight;
        public int Corners;
        public double[] X, Y, H, W;                 // per point: metres east, north and up from the start/finish line; road width
        public List<int[]> Runs = new List<int[]>(); // corners: first step, number of steps (step i runs from point i to i + 1)
        public List<double> Radii = new List<double>();   // per corner, metres, positive = left
        public int M { get { return X.Length; } }
        public string Title { get { return Name; } }
    }

    static class RealCircuits
    {
        public const double Verge = 3.0;          // the game's own tracks have 3 m verges away from the start
        static List<RealCircuit> all;

        // Built into the exe (circuit.<id>.json), then any files next to it (coursemaker\circuits), which win.
        public static List<RealCircuit> All()
        {
            if (all != null) return all;
            var byId = new Dictionary<string, RealCircuit>();
            var asm = typeof(RealCircuits).Assembly;
            foreach (var name in asm.GetManifestResourceNames())
            {
                if (!name.StartsWith("circuit.") || !name.EndsWith(".json")) continue;
                try
                {
                    using (var st = asm.GetManifestResourceStream(name))
                    using (var r = new StreamReader(st, new UTF8Encoding(false)))
                    {
                        var c = Parse(r.ReadToEnd());
                        byId[c.Id] = c;
                    }
                }
                catch { }
            }
            foreach (var dir in Folders())
                foreach (var f in Directory.GetFiles(dir, "*.json"))
                {
                    try { var c = Parse(File.ReadAllText(f, Encoding.UTF8)); byId[c.Id] = c; } catch { }
                }
            all = new List<RealCircuit>(byId.Values);
            all.Sort(delegate(RealCircuit a, RealCircuit b) { return string.Compare(a.Title, b.Title, StringComparison.OrdinalIgnoreCase); });
            return all;
        }

        static List<string> Folders()
        {
            var l = new List<string>();
            var tries = new List<string>();
            string here = AppDomain.CurrentDomain.BaseDirectory;
            tries.Add(Path.Combine(Path.Combine(here, "coursemaker"), "circuits"));
            tries.Add(Path.Combine(here, "circuits"));
            if (GameStore.Gt5Dir != null)
            {
                string up = Path.GetDirectoryName(GameStore.Gt5Dir.TrimEnd('\\'));
                if (up != null) tries.Add(Path.Combine(Path.Combine(up, "coursemaker"), "circuits"));
            }
            foreach (var t in tries)
                try { if (Directory.Exists(t) && !l.Exists(delegate(string s) { return string.Equals(Path.GetFullPath(s), Path.GetFullPath(t), StringComparison.OrdinalIgnoreCase); })) l.Add(t); }
                catch { }
            return l;
        }

        public static RealCircuit Parse(string json)
        {
            var d = new JavaScriptSerializer { MaxJsonLength = 64 * 1024 * 1024 }.DeserializeObject(json) as Dictionary<string, object>;
            if (d == null || Str(d, "format") != "gt5-real-circuit") throw new InvalidDataException(S.Get("rc.err.file"));
            var c = new RealCircuit();
            c.Id = Str(d, "id"); c.Name = Str(d, "name"); c.Layout = Str(d, "layout"); c.Country = Str(d, "country"); c.Place = Str(d, "place");
            c.Elevation = Str(d, "elevation"); c.Heights = Str(d, "heights"); c.WidthNote = Str(d, "width");
            var src = Get(d, "source") as Dictionary<string, object>;
            if (src != null) { c.Credit = Str(src, "credit"); c.License = Str(src, "license"); }
            var gt = Get(d, "in_gt") as IList;
            if (gt != null) { var l = new List<string>(); foreach (var o in gt) l.Add(Convert.ToString(o, CultureInfo.InvariantCulture)); c.InGt = l.ToArray(); }
            c.Length = Num(d, "length"); c.HeightDiff = Num(d, "height_diff"); c.Steepest = Num(d, "steepest");
            c.LongestStraight = Num(d, "longest_straight"); c.Corners = (int)Num(d, "corners");
            if (Get(d, "closed") is bool && !(bool)Get(d, "closed")) throw new InvalidDataException(S.Get("rc.err.file"));
            var pts = Get(d, "points") as IList;
            if (pts == null || pts.Count < 50) throw new InvalidDataException(S.Get("rc.err.file"));
            int m = pts.Count;
            c.X = new double[m]; c.Y = new double[m]; c.H = new double[m]; c.W = new double[m];
            for (int i = 0; i < m; i++)
            {
                var p = pts[i] as IList;
                if (p == null || p.Count < 4) throw new InvalidDataException(S.Get("rc.err.file"));
                c.X[i] = D(p[0]); c.Y[i] = D(p[1]); c.H[i] = D(p[2]); c.W[i] = D(p[3]);
                if (double.IsNaN(c.X[i] + c.Y[i] + c.H[i] + c.W[i]) || c.W[i] < 2 || c.W[i] > 40) throw new InvalidDataException(S.Get("rc.err.file"));
            }
            var runs = Get(d, "corner_runs") as IList;
            if (runs != null)
                foreach (var o in runs)
                {
                    var r = o as IList;
                    if (r == null || r.Count < 3) continue;
                    int a = (int)D(r[0]), n = (int)D(r[1]);
                    double rad = D(r[2]);
                    if (a < 0 || a >= m || n < 1 || n >= m || rad == 0) continue;
                    c.Runs.Add(new[] { a, n }); c.Radii.Add(rad);
                }
            if (c.Id == "") c.Id = c.Name.ToLowerInvariant().Replace(' ', '_');
            return c;
        }

        static object Get(Dictionary<string, object> d, string k) { object o; return d.TryGetValue(k, out o) ? o : null; }
        static string Str(Dictionary<string, object> d, string k) { var o = Get(d, k); return o == null ? "" : Convert.ToString(o, CultureInfo.InvariantCulture); }
        static double Num(Dictionary<string, object> d, string k) { var o = Get(d, k); return o == null ? 0 : D(o); }
        static double D(object o) { try { return Convert.ToDouble(o, CultureInfo.InvariantCulture); } catch { return double.NaN; } }

        // ---- along a closed line --------------------------------------------------------------------------
        static double WrapM(double m, double L) { m %= L; return m < 0 ? m + L : m; }

        // The base road's centre (x, y, z) and all 15 numbers of its row, m metres along it.
        static float[] RowAt(StoredRoad b, double[] cum, double m)
        {
            int n = b.N;
            double L = cum[n - 1];
            m = b.Closed ? WrapM(m, L) : Math.Max(0, Math.Min(L, m));
            int lo = 0, hi = n - 1;
            while (hi - lo > 1) { int mid = (lo + hi) / 2; if (cum[mid] <= m) lo = mid; else hi = mid; }
            double f = cum[hi] > cum[lo] ? (m - cum[lo]) / (cum[hi] - cum[lo]) : 0;
            var r = new float[15];
            for (int k = 0; k < 15; k++) r[k] = (float)(b.Rows[lo][k] + f * (b.Rows[hi][k] - b.Rows[lo][k]));
            return r;
        }

        // The circuit's cumulative distance (3D) at each point; the last entry is the whole lap.
        static double[] CircuitCum(RealCircuit c)
        {
            int m = c.M;
            var cum = new double[m + 1];
            for (int i = 0; i < m; i++)
            {
                int j = (i + 1) % m;
                double dx = c.X[j] - c.X[i], dy = c.Y[j] - c.Y[i], dh = c.H[j] - c.H[i];
                cum[i + 1] = cum[i] + Math.Sqrt(dx * dx + dy * dy + dh * dh);
            }
            return cum;
        }

        static void PointAt(RealCircuit c, double[] cum, double s, out double x, out double y)
        {
            int m = c.M;
            double L = cum[m];
            s = WrapM(s, L);
            int lo = 0, hi = m;
            while (hi - lo > 1) { int mid = (lo + hi) / 2; if (cum[mid] <= s) lo = mid; else hi = mid; }
            double f = cum[hi] > cum[lo] ? (s - cum[lo]) / (cum[hi] - cum[lo]) : 0;
            int a = lo % m, b = hi % m;
            x = c.X[a] + f * (c.X[b] - c.X[a]); y = c.Y[a] + f * (c.Y[b] - c.Y[a]);
        }

        // ---- the road ----------------------------------------------------------------------------------------
        public const double Join = 300;           // metres of the circuit used to join it onto the start area, at each end
        public const double JoinH = 120;          // the same for matching the slope there
        public const double NearReal = 0.003;     // metres of change accepted per metre nearer the real start/finish line
        public const double MaxChange = 40;       // a circuit that would change by more than this (metres) is not built
        public const double CornerCost = 5;       // metres of change accepted to keep a gentle bend (the start area straightens what it covers)
        public const double KeepRadius = 150;     // corners tighter than this (metres) are never straightened away

        // How a circuit was fitted: how far its shape had to change, how far the game's start line is from the
        // real one, and the new length.
        public class Fit { public double Change, LineOff, Length; }

        static double SmoothOff(double x) { if (x >= 1) return 0; if (x <= 0) return 1; return 1 - x * x * (3 - 2 * x); }

        // The base's start area: its start/finish unit (RoadEdit.Locked: grid, gantry, pits and the guardrails along
        // them) from row 0, with the start line where the game puts it. The game places that unit's objects as one
        // rigid set, so the rows through it are kept exactly as they are. False if the track has no such area.
        public static bool StartArea(StoredRoad b, out double z1, out int k)
        {
            z1 = 0; k = 0;
            if (b == null || b.Rows == null || b.N < 3 || !b.Closed) return false;
            var cb = b.Cumulative();
            double Lb = cb[b.N - 1], from, to;
            int units = 0;
            foreach (var z in b.Zones) if (z.Kind == RoadEdit.StartUnit) units++;
            if (units != 1 || !RoadEdit.Locked(b, out from, out to) || Math.Abs(from) > 0.5 || !(to > 100 && to < 0.6 * Lb)) return false;
            if (Math.Abs(b.StartDistance - RoadEdit.StartRatio * to) > 2) return false;
            z1 = to;
            for (k = 0; k < b.N; k++) if (cb[k] >= z1 - 0.01) break;
            return k < b.N - 1;
        }

        // Fitting one circuit onto one start area.
        sealed class Fitter
        {
            readonly RealCircuit c; readonly double[] cc; readonly int m;
            public readonly double Lc, ZK, R, B, BH, Sdb;
            readonly double[] ts, bx, by; readonly double bmx, bmy;
            public readonly double[] E1, E0, D1, D0;   // the start area's ends (map x, map y, height) and directions there
            readonly double[] mids; readonly bool[] tight; // each corner's middle (metres round the circuit), and whether it is a real corner

            public Fitter(RealCircuit c, StoredRoad b, double[] cb, int K)
            {
                this.c = c; m = c.M; cc = CircuitCum(c); Lc = cc[m];
                ZK = cb[K]; R = Lc - ZK; B = Math.Min(Join, R / 3); BH = Math.Min(JoinH, R / 3); Sdb = b.StartDistance;
                int ns = Math.Max(1, (int)Math.Round(ZK / 10));
                ts = new double[ns + 1]; bx = new double[ns + 1]; by = new double[ns + 1];
                for (int j = 0; j <= ns; j++)
                {
                    ts[j] = ZK * j / ns;
                    var r = RowAt(b, cb, ts[j]);
                    bx[j] = r[6]; by[j] = -r[8]; bmx += bx[j]; bmy += by[j];
                }
                bmx /= ns + 1; bmy /= ns + 1;
                int k3 = Math.Max(0, K - 3);
                E1 = Pt(b, K); E0 = Pt(b, 0);
                var q = Pt(b, k3); D1 = Unit(E1[0] - q[0], E1[1] - q[1]);
                q = Pt(b, 3); D0 = Unit(q[0] - E0[0], q[1] - E0[1]);
                mids = new double[c.Runs.Count]; tight = new bool[c.Runs.Count];
                for (int k = 0; k < c.Runs.Count; k++)
                {
                    int a = c.Runs[k][0], e = (a + c.Runs[k][1]) % m;
                    mids[k] = WrapM(cc[a] + WrapM(cc[e] - cc[a], Lc) / 2, Lc);
                    tight[k] = Math.Abs(c.Radii[k]) < KeepRadius;
                }
            }

            public static double[] Pt(StoredRoad b, int i) { var r = b.Rows[i]; return new double[] { r[6], -r[8], r[7] }; }
            static double[] Unit(double x, double y) { double l = Math.Sqrt(x * x + y * y); return new double[] { x / l, y / l }; }

            // x, y, height, width s metres round the circuit
            public double[] At(double s)
            {
                s = WrapM(s, Lc);
                int lo = 0, hi = m;
                while (hi - lo > 1) { int mid = (lo + hi) / 2; if (cc[mid] <= s) lo = mid; else hi = mid; }
                double f = cc[hi] > cc[lo] ? (s - cc[lo]) / (cc[hi] - cc[lo]) : 0;
                int a = lo % m, b = hi % m;
                return new double[] { c.X[a] + f * (c.X[b] - c.X[a]), c.Y[a] + f * (c.Y[b] - c.Y[a]), c.H[a] + f * (c.H[b] - c.H[a]), c.W[a] + f * (c.W[b] - c.W[a]) };
            }
            public double Cum(int i) { return cc[i]; }

            public static void Turn(double[] T, double x, double y, out double ox, out double oy)
            {
                ox = T[0] * x - T[1] * y + T[2]; oy = T[1] * x + T[0] * y + T[3];
            }

            // Turn and move the circuit so its stretch from s0 lies best on the start area (least squares); the
            // largest distance left between them.
            public double Fit(double s0, out double[] T)
            {
                int n = ts.Length;
                var ax = new double[n]; var ay = new double[n];
                double amx = 0, amy = 0;
                for (int j = 0; j < n; j++) { var p = At(s0 + ts[j]); ax[j] = p[0]; ay[j] = p[1]; amx += p[0]; amy += p[1]; }
                amx /= n; amy /= n;
                double sxx = 0, sxy = 0;
                for (int j = 0; j < n; j++)
                {
                    double u = ax[j] - amx, v = ay[j] - amy, U = bx[j] - bmx, V = by[j] - bmy;
                    sxx += u * U + v * V; sxy += u * V - v * U;
                }
                double th = Math.Atan2(sxy, sxx), co = Math.Cos(th), si = Math.Sin(th);
                T = new double[] { co, si, bmx - (co * amx - si * amy), bmy - (si * amx + co * amy) };
                double res = 0;
                for (int j = 0; j < n; j++)
                {
                    double x, y; Turn(T, ax[j], ay[j], out x, out y);
                    res = Math.Max(res, Math.Sqrt((x - bx[j]) * (x - bx[j]) + (y - by[j]) * (y - by[j])));
                }
                return res;
            }

            public void Tangent(double[] T, double u, out double tx, out double ty)
            {
                var a = At(u - 2); var b = At(u + 2);
                double x0, y0, x1, y1; Turn(T, a[0], a[1], out x0, out y0); Turn(T, b[0], b[1], out x1, out y1);
                var d = Unit(x1 - x0, y1 - y0); tx = d[0]; ty = d[1];
            }

            // What the rest of the circuit needs where it meets the start area: offsets (e1, e0) and direction changes
            // (a1, a0) at its two ends, as e1x, e1y, e0x, e0y, a1x, a1y, a0x, a0y.
            public double[] Joins(double s0, double[] T)
            {
                double u1 = s0 + ZK, q1x, q1y, q0x, q0y, t1x, t1y, t0x, t0y;
                var p1 = At(u1); var p0 = At(u1 + R);
                Turn(T, p1[0], p1[1], out q1x, out q1y); Turn(T, p0[0], p0[1], out q0x, out q0y);
                Tangent(T, u1, out t1x, out t1y); Tangent(T, u1 + R, out t0x, out t0y);
                return new double[] { E1[0] - q1x, E1[1] - q1y, E0[0] - q0x, E0[1] - q0y, D1[0] - t1x, D1[1] - t1y, D0[0] - t0x, D0[1] - t0y };
            }

            public double MovedBy(double[] j)
            {
                double worst = 0;
                for (int k = 0; k <= 30; k++)
                {
                    double v = B * k / 30, g = SmoothOff(v / B);
                    double x1 = (j[0] + j[4] * v) * g, y1 = (j[1] + j[5] * v) * g, x0 = (j[2] - j[6] * v) * g, y0 = (j[3] - j[7] * v) * g;
                    worst = Math.Max(worst, Math.Max(Math.Sqrt(x1 * x1 + y1 * y1), Math.Sqrt(x0 * x0 + y0 * y0)));
                }
                return worst;
            }

            // What a start area from s0 costs: its change, plus a little for the distance from the real start line and
            // for each gentle bend it straightens. Not allowed (bad): more than MaxChange, or a real corner straightened.
            public double Score(double s0, out double change, out double off, out bool bad)
            {
                double[] T;
                double res = Fit(s0, out T);
                change = Math.Max(res, MovedBy(Joins(s0, T)));
                off = WrapM(s0 + Sdb, Lc);          // the game's start line on the circuit
                off = Math.Min(off, Lc - off);
                int inside = 0; bool real = false;
                for (int k = 0; k < mids.Length; k++)
                {
                    double d = WrapM(mids[k] - s0, Lc);
                    if (d > 0 && d < ZK) { inside++; if (tight[k]) real = true; }
                }
                bad = change > MaxChange || real;
                return change + NearReal * off + CornerCost * inside;
            }
        }

        // The circuit as a stored road on a copy of the base track (a loop). The base's start area (rows 0..K) stays
        // exactly as it is; the circuit's straightest stretch of the same length is laid along it, and the rest of the
        // circuit is joined on at both ends (position and direction blended over Join metres), its heights ramped
        // over the rest of the lap so they meet the base's at both joins. GT5\scripts\course_tracks.py circuit_road
        // does the same.
        public static StoredRoad Build(RealCircuit c, StoredRoad b) { Fit fit; return Build(c, b, out fit); }

        public static StoredRoad Build(RealCircuit c, StoredRoad b, out Fit fit)
        {
            if (b == null || b.Rows == null || b.N < 3) throw new InvalidOperationException(S.Get("rc.err.base"));
            if (!b.Closed) throw new InvalidOperationException(S.Get("rc.err.p2p"));
            double Z1; int K;
            if (!StartArea(b, out Z1, out K)) throw new InvalidOperationException(S.Get("rc.err.start"));
            var cb = b.Cumulative();
            double Lb = cb[b.N - 1];
            int m = c.M;
            var F = new Fitter(c, b, cb, K);
            if (F.R < 300) throw new InvalidOperationException(S.Get("rc.err.fit"));
            double Lc = F.Lc, ZK = F.ZK, R = F.R, B = F.B, BH = F.BH;

            // where the start area goes on the circuit: least change, and near the real start line
            double best = double.MaxValue, s0 = 0, change = 0, lineOff = 0, ch, off;
            bool bestBad = true, bad;
            for (double s = 0; s < Lc; s += 4)
            {
                double sc = F.Score(s, out ch, out off, out bad);
                if ((bestBad && !bad) || (bad == bestBad && sc < best)) { best = sc; bestBad = bad; s0 = s; change = ch; lineOff = off; }
            }
            double sBest = s0;
            foreach (double dd in new double[] { -3, -2, -1, 1, 2, 3 })
            {
                double sc = F.Score(sBest + dd, out ch, out off, out bad);
                if ((bestBad && !bad) || (bad == bestBad && sc < best)) { best = sc; bestBad = bad; s0 = sBest + dd; change = ch; lineOff = off; }
            }
            if (bestBad) throw new InvalidOperationException(S.Get("rc.err.fit"));
            s0 = WrapM(s0, Lc);
            double[] T;
            F.Fit(s0, out T);
            var J = F.Joins(s0, T);

            // heights: the rest ramped so it meets the start area at both ends, slopes matched near them
            int k3 = Math.Max(0, K - 3);
            double u1 = s0 + ZK;
            double eta1 = F.E1[2] - F.At(u1)[2], eta0 = F.E0[2] - F.At(u1 + R)[2], rho = (eta0 - eta1) / R;
            double sb1 = (F.E1[2] - Fitter.Pt(b, k3)[2]) / (cb[K] - cb[k3]), sb0 = (Fitter.Pt(b, 3)[2] - F.E0[2]) / cb[3];
            double sc1 = (F.At(u1 + 2)[2] - F.At(u1 - 2)[2]) / 4, sc0 = (F.At(u1 + R + 2)[2] - F.At(u1 + R - 2)[2]) / 4;
            double sg1 = sb1 - (sc1 + rho), sg0 = sb0 - (sc0 + rho);
            var o1 = Spread(b.Rows[K]); var o0 = Spread(b.Rows[0]);

            // the circuit's own points on the rest of the lap, in order from the end of the start area
            var vs = new List<KeyValuePair<double, int>>();
            for (int i = 0; i < m; i++)
            {
                double v = WrapM(F.Cum(i) - u1, Lc);
                if (v > 0.75 && v < R - 0.75) vs.Add(new KeyValuePair<double, int>(v, i));
            }
            vs.Sort(delegate(KeyValuePair<double, int> x, KeyValuePair<double, int> y) { return x.Key.CompareTo(y.Key); });
            int nr = vs.Count;
            var cx = new double[nr]; var cy = new double[nr]; var cz = new double[nr]; var sp = new double[nr][];
            for (int j = 0; j < nr; j++)
            {
                double v = vs[j].Key; int i = vs[j].Value;
                double qx, qy; Fitter.Turn(T, c.X[i], c.Y[i], out qx, out qy);
                double g1 = SmoothOff(v / B), g0 = SmoothOff((R - v) / B);
                cx[j] = qx + (J[0] + J[4] * v) * g1 + (J[2] + J[6] * (v - R)) * g0;
                cy[j] = qy + (J[1] + J[5] * v) * g1 + (J[3] + J[7] * (v - R)) * g0;
                cz[j] = c.H[i] + eta1 + rho * v + sg1 * v * SmoothOff(v / BH) + sg0 * (v - R) * SmoothOff((R - v) / BH);
                double w = c.W[i];
                double[] own = { w / 2 + Verge, w / 2, w / 2, w / 2 + Verge };
                double[] ob = g1 >= g0 ? o1 : o0; double g = Math.Max(g1, g0);
                sp[j] = new double[4];
                for (int q = 0; q < 4; q++) sp[j][q] = own[q] + g * (ob[q] - own[q]);   // the start area's widths near it
            }

            // the rows: the start area's own, then the rest
            int N = K + 1 + nr + 1;
            var r = new StoredRoad();
            r.Rows = new float[N][];
            for (int i = 0; i <= K; i++) r.Rows[i] = (float[])b.Rows[i].Clone();
            for (int j = 0; j < nr; j++)
            {
                double px = j > 0 ? cx[j - 1] : F.E1[0], py = j > 0 ? cy[j - 1] : F.E1[1];
                double qx = j + 1 < nr ? cx[j + 1] : F.E0[0], qy = j + 1 < nr ? cy[j + 1] : F.E0[1];
                double tx = qx - px, ty = qy - py, tl = Math.Sqrt(tx * tx + ty * ty);
                if (tl < 1e-9) { tx = 1; ty = 0; tl = 1; }
                tx /= tl; ty /= tl;
                double nx = -ty, ny = tx;           // left of the direction of travel
                double[] offs = { sp[j][0], sp[j][1], 0, -sp[j][2], -sp[j][3] };
                var row = new float[15];
                for (int q = 0; q < 5; q++)
                {
                    row[3 * q] = (float)(cx[j] + nx * offs[q]);
                    row[3 * q + 1] = (float)cz[j];
                    row[3 * q + 2] = (float)(-(cy[j] + ny * offs[q]));
                }
                r.Rows[K + 1 + j] = row;
            }
            r.Rows[N - 1] = (float[])r.Rows[0].Clone();
            r.Flags = b.Flags | 1;
            r.Length = (float)r.Cumulative()[N - 1];
            r.StartDistance = r.GoalDistance = b.StartDistance;

            // straights and corners: the start area is one straight, then runs of steps with the same corner
            var lab = new int[m];
            for (int i = 0; i < m; i++) lab[i] = -1;
            for (int k = 0; k < c.Runs.Count; k++)
                for (int t = 0; t < c.Runs[k][1]; t++) lab[(c.Runs[k][0] + t) % m] = k;
            RoadSegment cur = null; int curLab = int.MinValue;
            for (int s = 0; s < N - 1; s++)
            {
                int l = s <= K ? -1 : lab[vs[s - K - 1].Value];
                if (cur == null || l != curLab)
                {
                    cur = new RoadSegment { Start = s, Points = 1, Radius = l < 0 ? 0f : (float)c.Radii[l] };
                    r.Segments.Add(cur); curLab = l;
                }
                cur.Points++;
            }

            Zones(b, r, Lb, Z1);
            RoadEdit.Snapshot(r, r);                 // the start area's rows, so an edit later can't move them

            // what the editor doesn't know the meaning of, as the base has it
            r.TemplateCode = b.TemplateCode; r.UnknownDc = b.UnknownDc; r.DateTime = b.DateTime; r.Version = b.Version;
            r.ParamVersion = b.ParamVersion; r.HasParams = b.HasParams; r.FrameTag = b.FrameTag; r.FrameSub = b.FrameSub;
            r.FrameTail = b.FrameTail; r.Vec94 = new List<float[]>(b.Vec94);
            r.Edited = true; r.FromPreview = false; r.Circuit = c.Id;
            fit = new Fit { Change = change, LineOff = lineOff, Length = r.Length };
            return r;
        }

        // Distances from the centre to the left verge, left edge, right edge and right verge of a row.
        static double[] Spread(float[] r)
        {
            var o = new double[4]; int[] q = { 0, 1, 3, 4 };
            for (int k = 0; k < 4; k++)
            {
                double dx = r[3 * q[k]] - r[6], dy = r[3 * q[k] + 1] - r[7], dz = r[3 * q[k] + 2] - r[8];
                o[k] = Math.Sqrt(dx * dx + dy * dy + dz * dz);
            }
            return o;
        }

        // The base's zones and section bounds on the new road: the start area's as they are (its rows are the base's),
        // the rest stretched from the end of the start area, and each kind-10 zone (a section boundary unit) put back
        // to the game's 100 m (as RoadEdit.MakeZones does), centred on its boundary, also when the base was edited.
        static void Zones(StoredRoad b, StoredRoad r, double Lb, double Z1)
        {
            double Ln = r.Length;
            Func<double, double> map = delegate(double v)
            {
                if (v <= Z1) return v;
                if (v <= Lb) return Z1 + (v - Z1) * (Ln - Z1) / (Lb - Z1);
                return Ln + (v - Lb);
            };
            foreach (var z in b.Zones) r.Zones.Add(new RoadZone { Kind = z.Kind, Start = (float)map(z.Start), End = (float)map(z.End) });
            foreach (var z in r.Zones) if (z.Kind >= 2 && z.Kind <= 10 && Math.Abs(z.End - Ln) < 1.0) z.End = r.Length;
            bool ok = true; double prev = Z1;
            foreach (var v in b.SectionBounds) { double nv = map(v); if (nv <= prev || nv >= Ln) ok = false; prev = nv; r.SectionBounds.Add((float)nv); }
            if (!ok)
            {
                int n = b.SectionBounds.Count;
                r.SectionBounds.Clear();
                for (int k = 1; k <= n; k++) r.SectionBounds.Add((float)(Z1 + (Ln - Z1) * k / (n + 1)));
            }
            var run = new List<RoadZone>();
            foreach (var z in r.Zones) if (z.Kind >= 2 && z.Kind <= 10) run.Add(z);
            run.Sort(delegate(RoadZone x, RoadZone y) { return x.Start.CompareTo(y.Start); });
            for (int i = 0; i < run.Count; i++)
            {
                var z = run[i];
                if (z.Kind != 10) continue;
                const double len = 100;
                double mid = (z.Start + z.End) / 2, bnd = mid, bd = double.MaxValue;
                foreach (var q in r.SectionBounds) if (Math.Abs(q - mid) < bd) { bd = Math.Abs(q - mid); bnd = q; }
                double lo = i > 0 ? run[i - 1].Start + 1 : 0, hi = i + 1 < run.Count ? run[i + 1].End - 1 : Ln;
                z.Start = (float)Math.Max(lo, bnd - len / 2); z.End = (float)Math.Min(hi, bnd + len / 2);
                if (i > 0) run[i - 1].End = z.Start;
                if (i + 1 < run.Count) run[i + 1].Start = z.End;
            }
        }

        // A project: the base track's settings with the circuit as its road, called by the circuit's name.
        public static TrackProject BuildProject(RealCircuit c, TrackProject baseTrack, string origin)
        {
            Fit fit;
            return BuildProject(c, baseTrack, origin, out fit);
        }

        public static TrackProject BuildProject(RealCircuit c, TrackProject baseTrack, string origin, out Fit fit)
        {
            var p = baseTrack.Clone();
            p.Road = Build(c, baseTrack.Road, out fit);
            p.Title = c.Title.Length > 64 ? c.Title.Substring(0, 64) : c.Title;
            p.Origin = origin ?? "";
            return p;
        }

        // Where the base's start line is and which way it points, and the same for the built road (for checks).
        public static void StartOf(StoredRoad r, out double x, out double z, out double heading)
        {
            var cum = r.Cumulative();
            var p = RowAt(r, cum, r.StartDistance); var a = RowAt(r, cum, r.StartDistance - 10); var b = RowAt(r, cum, r.StartDistance + 10);
            x = p[6]; z = p[8]; heading = Math.Atan2(-(b[8] - a[8]), b[6] - a[6]);
        }

        // ---- self-test -----------------------------------------------------------------------------------------
        public static void SelfTest(Action<string, bool> line, Action<string> info)
        {
            var inv = CultureInfo.InvariantCulture;
            var list = All();
            line(string.Format(inv, "circuits: {0} real circuits found", list.Count), list.Count > 0);
            // bases: the game's loop tracks, and a loop made from the preview (so this runs without a game too)
            var bases = new List<KeyValuePair<string, TrackProject>>();
            foreach (var f in GameStore.Folders())
                foreach (var t in GameStore.Tracks(f))
                {
                    try { var p = PwyFormat.Read(t.Pwy); double z1; int k; if (p.Road != null && p.Road.Closed && StartArea(p.Road, out z1, out k)) bases.Add(new KeyValuePair<string, TrackProject>(f.TitleId + "/" + t.Name, p)); }
                    catch { }
                    if (bases.Count >= 2) break;
                }
            int gameBases = bases.Count;
            var pv = TrackProject.NewDefault(4321);
            pv.Road = RoadEdit.ForSave(RoadEdit.FromPreview(Generator.Build(pv), pv), pv);
            bases.Add(new KeyValuePair<string, TrackProject>("a preview loop", pv));
            {
                double z1; int k;
                var odd = WithStart(pv, 5f);
                line("circuit: a track whose start line is not where the game puts it has no start area to build on", !StartArea(odd.Road, out z1, out k));
                if (list.Count > 0)
                {
                    bool refused = false;
                    try { Build(list[0], odd.Road); } catch (InvalidOperationException) { refused = true; }
                    line("circuit: building on such a track says why instead of building", refused);
                }
            }
            if (gameBases > 0)
            {
                // a round circuit has no straight for the start area, and a hairpin can't be straightened away
                var round = new RealCircuit { Id = "test_round", Name = "Round" };
                int n = 600;
                round.X = new double[n]; round.Y = new double[n]; round.H = new double[n]; round.W = new double[n];
                for (int i = 0; i < n; i++) { double a = 2 * Math.PI * i / n; round.X[i] = 400 * Math.Sin(a); round.Y[i] = 400 - 400 * Math.Cos(a); round.W[i] = 12; }
                round.Runs.Add(new[] { 0, n - 1 }); round.Radii.Add(400);
                bool refused = false;
                try { Build(round, bases[0].Value.Road); } catch (InvalidOperationException) { refused = true; }
                line("circuit: a circuit with no straight long enough for the start area is refused", refused);
                var pin = new RealCircuit { Id = "test_hairpin", Name = "Hairpin" };
                var px = new List<double>(); var py = new List<double>();
                for (double t = 0; t < 1500; t += 4) { px.Add(t); py.Add(0); }                     // a long straight east
                for (int i = 0; i <= 30; i++) { double a = Math.PI * i / 30; px.Add(1500 + 40 * Math.Sin(a)); py.Add(40 - 40 * Math.Cos(a)); }   // a hairpin
                for (double t = 1496; t > 0; t -= 4) { px.Add(t); py.Add(80); }                    // back west
                for (int i = 0; i < 30; i++) { double a = Math.PI * i / 30; px.Add(-40 * Math.Sin(a)); py.Add(40 + 40 * Math.Cos(a)); }   // and round
                pin.X = px.ToArray(); pin.Y = py.ToArray(); pin.H = new double[px.Count]; pin.W = new double[px.Count];
                for (int i = 0; i < px.Count; i++) pin.W[i] = 12;
                int h1 = 375; pin.Runs.Add(new[] { h1, 30 }); pin.Radii.Add(40);
                pin.Runs.Add(new[] { px.Count - 30, 30 }); pin.Radii.Add(40);
                Fit pf;
                var pr = Build(pin, bases[0].Value.Road, out pf);
                int pc = 0; foreach (var sg in pr.Segments) if (sg.Radius != 0) pc++;
                line(string.Format(inv, "circuit: a long straight takes the start area, both hairpins kept ({0} corners, changed {1:0.0} m)", pc, pf.Change), pc == 2 && pf.Change < 1);
            }
            foreach (var c in list)
            {
                try
                {
                    var cc = CircuitCum(c);
                    line(string.Format(inv, "circuit {0}: {1} points, {2:0.0} m (file says {3:0.0}), {4} corners, credit \"{5}\"",
                                       c.Id, c.M, cc[c.M], c.Length, c.Runs.Count, c.Credit),
                         Math.Abs(cc[c.M] - c.Length) < 2 && c.Credit.Contains("OpenStreetMap") && c.Runs.Count == c.Corners && c.Length >= 1500 && c.Length <= 13000);
                    for (int bi = 0; bi < bases.Count; bi++)
                    {
                        var kv = bases[bi];
                        string name = c.Id + " on " + kv.Key;
                        TrackProject p; Fit fit;
                        try { p = BuildProject(c, kv.Value, "", out fit); }
                        catch (InvalidOperationException ex)
                        {
                            // the preview's start area isn't a long straight like the game's: a refusal is all right there
                            if (bi >= gameBases) { info(name + ": not built (" + ex.Message + ")"); continue; }
                            throw;
                        }
                        var road = p.Road; var b = kv.Value.Road;
                        line(string.Format(inv, "{0}: shape changed by up to {1:0.0} m to fit the start area, its start line {2:0} m from the real one", name, fit.Change, fit.LineOff), fit.Change <= MaxChange);
                        var rules = RoadEdit.Check(RoadEdit.ForSave(road, p));
                        line(name + ": the game's rules hold" + (rules.Count == 0 ? "" : " (" + string.Join(" ", rules) + ")"), rules.Count == 0);
                        double z1; int K; StartArea(b, out z1, out K);
                        bool same = road.N > K;
                        for (int i = 0; same && i <= K; i++) for (int q = 0; q < 15; q++) if (road.Rows[i][q] != b.Rows[i][q]) same = false;
                        line(string.Format(inv, "{0}: the start area (rows 0-{1}, {2:0} m) is the base's own, row for row", name, K, z1), same);
                        double lf, lt;
                        line(name + ": the editor keeps that stretch from being moved later", road.LockRows != null && road.LockFrom == 0 && road.LockRows.Length >= K && RoadEdit.Locked(road, out lf, out lt) && lt == (float)z1);
                        RoadZone n9 = null; foreach (var z in road.Zones) if (z.Kind == RoadEdit.StartUnit) n9 = z;
                        line(string.Format(inv, "{0}: start/finish unit {1:0.0}-{2:0.0} m with the start line at {3:0.0} m", name, n9 == null ? -1 : n9.Start, n9 == null ? -1 : n9.End, road.StartDistance),
                             n9 != null && n9.Start == 0 && Math.Abs(n9.End - z1) < 0.01 && Math.Abs(road.StartDistance - RoadEdit.StartRatio * n9.End) < 2 && road.GoalDistance == road.StartDistance);
                        bool tenOk = true; int tens = 0;
                        foreach (var z in road.Zones)
                            if (z.Kind == 10)
                            {
                                tens++;
                                double mid = (z.Start + z.End) / 2, bd = double.MaxValue;
                                foreach (var q in road.SectionBounds) bd = Math.Min(bd, Math.Abs(q - mid));
                                if (bd > 0.5 || Math.Abs(z.End - z.Start - 100) > 0.5) tenOk = false;
                            }
                        line(string.Format(inv, "{0}: {1} section boundary units, 100 m each, centred on the section bounds", name, tens), tenOk);
                        line(string.Format(inv, "{0}: length {1:0.0} m, the circuit's {2:0.0} m", name, road.Length, cc[c.M]), Math.Abs(road.Length - cc[c.M]) < 0.02 * cc[c.M]);
                        int corners = 0; foreach (var s in road.Segments) if (s.Radius != 0) corners++;
                        line(string.Format(inv, "{0}: {1} corners in the file, {2} in the circuit", name, corners, c.Runs.Count), corners <= c.Runs.Count && corners >= c.Runs.Count - 4);
                        double wmin = double.MaxValue, wmax = 0;
                        foreach (var row in road.Rows) { double ex = row[3] - row[9], ez = row[5] - row[11], w = Math.Sqrt(ex * ex + ez * ez); wmin = Math.Min(wmin, w); wmax = Math.Max(wmax, w); }
                        line(string.Format(inv, "{0}: road {1:0.0} to {2:0.0} m wide", name, wmin, wmax), wmin >= 9.3 && wmax <= 19.5);
                        double gap = 0;
                        for (int i = 1; i < road.N; i++) { var u = road.Rows[i - 1]; var v = road.Rows[i]; gap = Math.Max(gap, Math.Sqrt((u[6] - v[6]) * (u[6] - v[6]) + (u[8] - v[8]) * (u[8] - v[8]))); }
                        line(string.Format(inv, "{0}: rows at most {1:0.0} m apart", name, gap), gap <= 6);
                        var back = PwyFormat.Parse(PwyFormat.BuildPlain(WithSaved(p)));
                        line(name + ": written in the game's format and read back the same", back.Road.N == road.N && back.Road.Segments.Count == road.Segments.Count && back.Title == p.Title);
                        var g = Generator.Build(p);
                        int cross = 0; foreach (var iss in g.Issues) if (iss.Text == S.Get("chk.cross")) cross++;
                        line(name + ": the road doesn't cross itself", cross == 0);
                        // left stays left: the circuit isn't mirrored (the signed area keeps its sign)
                        double a0 = 0, a1 = 0;
                        for (int i = 0; i < c.M; i++) { int j = (i + 1) % c.M; a0 += c.X[i] * c.Y[j] - c.X[j] * c.Y[i]; }
                        for (int i = 0; i < road.N - 1; i++) { var u = road.Rows[i]; var v = road.Rows[i + 1]; a1 += u[6] * (-v[8]) - v[6] * (-u[8]); }
                        line(name + ": runs the same way round as the real circuit", Math.Sign(a0) == Math.Sign(a1));
                    }
                }
                catch (Exception ex) { line("circuit " + c.Id + ": " + ex.GetType().Name + " " + ex.Message, false); }
            }

            // --write-test (only on a copy): one circuit saved into the game as a new track, as Save to game does it
            if (Gt5CourseMaker.SelfTest.WriteToo && CourseHelper.Available && list.Count > 0 && bases.Count > 1)
            {
                try
                {
                    var f = GameStore.Folders()[0];
                    var c = list.Find(delegate(RealCircuit q) { return q.Id == "willow_springs"; }) ?? list[0];
                    var p = BuildProject(c, bases[0].Value, bases[0].Key);
                    var outP = GameSave.ForGame(p, Generator.Build(p), f, null);
                    string said;
                    int slot = GameSave.AddNew(outP, f, out said);
                    info("circuit write: helper said: " + said.Replace("\r", "").Replace("\n", " / "));
                    line("circuit write: " + c.Id + " added as course" + slot.ToString("0000"), slot > 0 && File.Exists(GameStore.PwyPath(f, slot)));
                    if (slot > 0)
                    {
                        var nb = PwyFormat.Read(GameStore.PwyPath(f, slot));
                        line("circuit write: it reads back the same, called " + nb.Title,
                             PwyFormat.BuildPlain(nb).Length == PwyFormat.BuildPlain(outP).Length && nb.Road.N == outP.Road.N && nb.Title == c.Title);
                        line("circuit write: both pictures written", File.Exists(GameStore.ThumbPath(f, slot, "L")) && File.Exists(GameStore.ThumbPath(f, slot, "M")));
                    }
                }
                catch (Exception ex) { line("circuit write: " + ex.GetType().Name + " " + ex.Message, false); }
            }
        }

        static TrackProject WithSaved(TrackProject p) { var q = p.Clone(); q.Road = RoadEdit.ForSave(p.Road, p); return q; }
        static TrackProject WithStart(TrackProject p, float sd) { var q = p.Clone(); q.Road = p.Road.Copy(); q.Road.StartDistance = q.Road.GoalDistance = sd; return q; }

        // The circuit's outline, fitted into a box (north up), with the start line and the direction of travel.
        public static void Draw(Graphics g, RealCircuit c, RectangleF box, Color road, Color start)
        {
            if (c == null || c.M < 2) return;
            double x0 = double.MaxValue, x1 = double.MinValue, y0 = double.MaxValue, y1 = double.MinValue;
            for (int i = 0; i < c.M; i++) { x0 = Math.Min(x0, c.X[i]); x1 = Math.Max(x1, c.X[i]); y0 = Math.Min(y0, c.Y[i]); y1 = Math.Max(y1, c.Y[i]); }
            double s = Math.Min((box.Width - 30) / Math.Max(1, x1 - x0), (box.Height - 30) / Math.Max(1, y1 - y0));
            double cx = (x0 + x1) / 2, cy = (y0 + y1) / 2;
            var pts = new PointF[c.M];
            for (int i = 0; i < c.M; i++) pts[i] = new PointF((float)(box.X + box.Width / 2 + (c.X[i] - cx) * s), (float)(box.Y + box.Height / 2 - (c.Y[i] - cy) * s));
            g.SmoothingMode = SmoothingMode.AntiAlias;
            using (var band = new Pen(Color.FromArgb(150, 0, 0, 0), 9f) { LineJoin = LineJoin.Round })
            using (var mid = new Pen(road, 3f) { LineJoin = LineJoin.Round })
            {
                g.DrawPolygon(band, pts); g.DrawPolygon(mid, pts);
            }
            // start line across the road, and an arrow the way the cars go
            int k = Math.Min(c.M - 1, 8);
            double dx = pts[k].X - pts[0].X, dy = pts[k].Y - pts[0].Y, dl = Math.Sqrt(dx * dx + dy * dy);
            if (dl < 1e-3) return;
            dx /= dl; dy /= dl;
            using (var p = new Pen(start, 3f))
            {
                g.DrawLine(p, (float)(pts[0].X - dy * 9), (float)(pts[0].Y + dx * 9), (float)(pts[0].X + dy * 9), (float)(pts[0].Y - dx * 9));
                float ex = (float)(pts[0].X + dx * 26), ey = (float)(pts[0].Y + dy * 26);
                g.DrawLine(p, pts[0].X, pts[0].Y, ex, ey);
                g.DrawLine(p, ex, ey, (float)(ex - dx * 7 - dy * 5), (float)(ey - dy * 7 + dx * 5));
                g.DrawLine(p, ex, ey, (float)(ex - dx * 7 + dy * 5), (float)(ey - dy * 7 - dx * 5));
            }
        }
    }

    // The list of circuits, one row each: the name, then the country, length and corners.
    class CircuitList : Control
    {
        public List<RealCircuit> Items = new List<RealCircuit>();
        public int Selected = -1;
        public event EventHandler SelectedChanged, Activated;
        int scroll, hot = -1;
        readonly int RowH = Dpi.S(50);

        public CircuitList()
        {
            SetStyle(ControlStyles.AllPaintingInWmPaint | ControlStyles.OptimizedDoubleBuffer | ControlStyles.UserPaint |
                     ControlStyles.ResizeRedraw | ControlStyles.Selectable, true);
            TabStop = true;
        }
        int MaxScroll { get { return Math.Max(0, Items.Count * RowH - Height); } }
        protected override void OnPaint(PaintEventArgs e)
        {
            var g = e.Graphics;
            g.Clear(Look.Field);
            for (int i = 0; i < Items.Count; i++)
            {
                var r = new Rectangle(0, i * RowH - scroll, Width, RowH);
                if (r.Bottom < 0 || r.Y > Height) continue;
                var c = Items[i];
                if (i == Selected) using (var b = new SolidBrush(Look.Hot)) g.FillRectangle(b, r);
                else if (i == hot) using (var b = new SolidBrush(Look.PanelHi)) g.FillRectangle(b, r);
                if (i == Selected) using (var b = new SolidBrush(Look.Blue)) g.FillRectangle(b, r.X, r.Y, Dpi.S(3), r.Height);
                int x14 = Dpi.S(14), w24 = Dpi.S(24);
                Look.Draw(g, c.Title, Look.F(9.5f, FontStyle.Bold), new Rectangle(x14, r.Y + Dpi.S(7), Width - w24, Dpi.S(18)), Look.Text,
                          TextFormatFlags.Left | TextFormatFlags.EndEllipsis | TextFormatFlags.NoPrefix);
                Look.Draw(g, c.Country + "  ·  " + Units.Km(c.Length) + "  ·  " + string.Format(S.Get(c.Corners == 1 ? "sec.corner1" : "sec.cornerN"), c.Corners),
                          Look.F(8.5f), new Rectangle(x14, r.Y + Dpi.S(27), Width - w24, Dpi.S(16)), Look.Dim, TextFormatFlags.Left | TextFormatFlags.EndEllipsis | TextFormatFlags.NoPrefix);
                using (var pen = new Pen(Look.Line)) g.DrawLine(pen, 0, r.Bottom - 1, Width, r.Bottom - 1);
            }
            Look.ScrollMark(g, Width, Height, Items.Count * RowH, scroll);
        }
        void Pick(int i)
        {
            i = Math.Max(0, Math.Min(Items.Count - 1, i));
            if (i == Selected) return;
            Selected = i;
            if (i * RowH < scroll) scroll = i * RowH;
            if ((i + 1) * RowH > scroll + Height) scroll = Math.Min(MaxScroll, (i + 1) * RowH - Height);
            Invalidate();
            if (SelectedChanged != null) SelectedChanged(this, EventArgs.Empty);
        }
        int At(Point p) { int i = (p.Y + scroll) / RowH; return p.Y >= 0 && i >= 0 && i < Items.Count ? i : -1; }
        protected override void OnMouseWheel(MouseEventArgs e) { base.OnMouseWheel(e); scroll = Math.Max(0, Math.Min(MaxScroll, scroll - e.Delta / 3)); Invalidate(); }
        protected override void OnMouseMove(MouseEventArgs e) { base.OnMouseMove(e); int h = At(e.Location); if (h != hot) { hot = h; Invalidate(); } }
        protected override void OnMouseLeave(EventArgs e) { base.OnMouseLeave(e); hot = -1; Invalidate(); }
        protected override void OnMouseDown(MouseEventArgs e) { base.OnMouseDown(e); Focus(); int i = At(e.Location); if (i >= 0) Pick(i); }
        protected override void OnMouseDoubleClick(MouseEventArgs e) { base.OnMouseDoubleClick(e); if (At(e.Location) >= 0 && Activated != null) Activated(this, EventArgs.Empty); }
        protected override bool IsInputKey(Keys k) { var c = k & Keys.KeyCode; return c == Keys.Up || c == Keys.Down || base.IsInputKey(k); }
        protected override void OnKeyDown(KeyEventArgs e)
        {
            base.OnKeyDown(e);
            if (e.KeyCode == Keys.Up) { Pick(Selected - 1); e.Handled = true; }
            else if (e.KeyCode == Keys.Down) { Pick(Selected + 1); e.Handled = true; }
            else if (e.KeyCode == Keys.Enter && Activated != null) { Activated(this, EventArgs.Empty); e.Handled = true; }
        }
    }

    // File > New from a real circuit: pick the circuit and the player's own track to build it on.
    class CircuitDialog : DarkDialog
    {
        public RealCircuit Circuit;
        public TrackProject BaseTrack;
        public string BaseOrigin;
        readonly CircuitList list;
        readonly Control picture;
        readonly Label info, baseNote;
        readonly ChoiceBox baseBox;
        readonly FlatButton build;
        readonly List<KeyValuePair<string, TrackProject>> bases = new List<KeyValuePair<string, TrackProject>>();

        public CircuitDialog(string origin) : base(S.Get("rc.title"), 900, 640)
        {
            Controls.Add(new Label { Text = S.Get("rc.heading"), Font = Look.F(13f, FontStyle.Bold), AutoSize = true, Location = new Point(22, 18) });
            var intro = new Label { Text = S.Get("rc.intro"), ForeColor = Look.Dim, AutoSize = false, Location = new Point(22, 50), Size = new Size(ClientSize.Width - 44, 40) };
            Controls.Add(intro);
            list = new CircuitList { Location = new Point(22, 98), Size = new Size(300, 384) };
            list.Items = RealCircuits.All();
            Controls.Add(list);
            int x = list.Right + 18, w = ClientSize.Width - x - 22;
            picture = new Control { Location = new Point(x, 98), Size = new Size(w, 250) };
            picture.Paint += delegate(object s, PaintEventArgs e)
            {
                var gr = e.Graphics;
                gr.Clear(Look.Canvas);
                if (Circuit != null) RealCircuits.Draw(gr, Circuit, new RectangleF(0, 0, picture.Width, picture.Height), Color.FromArgb(230, 255, 220, 36), Look.Accent);
            };
            Controls.Add(picture);
            info = new Label { ForeColor = Look.Text, AutoSize = false, Location = new Point(x, picture.Bottom + 10), Size = new Size(w, 124), UseMnemonic = false };
            Controls.Add(info);
            Controls.Add(new Caption(S.Get("rc.base")) { Location = new Point(22, 496), Size = new Size(110, 28) });
            baseBox = new ChoiceBox { Location = new Point(140, 496), Size = new Size(ClientSize.Width - 162, 28) };
            Controls.Add(baseBox);
            baseNote = new Label { ForeColor = Look.Dim, Font = Look.F(8.5f), AutoSize = false, Location = new Point(140, 528), Size = new Size(ClientSize.Width - 162, 44), UseMnemonic = false };
            Controls.Add(baseNote);

            var cancel = BarButton(S.Get("btn.cancel"), false, 22);
            build = BarButton(S.Get("rc.build"), true, 22 + cancel.Width + 10);
            cancel.Click += delegate { DialogResult = DialogResult.Cancel; Close(); };
            build.Click += delegate { Choose(); };
            AcceptButton = build;
            var credit = new Label { Text = S.Get("rc.credit"), ForeColor = Look.Dim, Font = Look.F(8.5f), AutoSize = false,
                                     Location = new Point(22, 8), Size = new Size(ClientSize.Width - build.Width - cancel.Width - 70, 44), TextAlign = ContentAlignment.MiddleLeft };
            Bar.Controls.Add(credit);
            list.SelectedChanged += delegate { Show2(); };
            list.Activated += delegate { Choose(); };
            baseBox.SelectedChanged += delegate { Show2(); };

            // the player's own loop tracks, the one open in the editor first
            int pick = 0;
            var folders = GameStore.Folders();
            foreach (var f in folders)
                foreach (var t in GameStore.Tracks(f))
                {
                    TrackProject p = null;
                    try { p = PwyFormat.Read(t.Pwy); } catch { }
                    if (p == null || p.Road == null || !p.Road.Closed) continue;
                    string id = f.TitleId + "/" + t.Name;
                    if (id == origin) pick = bases.Count;
                    bases.Add(new KeyValuePair<string, TrackProject>(id, p));
                    baseBox.Items.Add((folders.Count > 1 ? f.Label + "  ·  " : "") + t.Name + "   " + t.Title + "   " + Units.Km(p.Road.Length));
                }
            if (bases.Count > 0) baseBox.Selected = pick;
            baseBox.Enabled = bases.Count > 0;
            if (list.Items.Count > 0) { list.Selected = 0; }
            Show2();
            // the introduction takes three lines in some languages: everything under it moves down to make room
            int ih = TextHeight(intro.Text, intro.Font, intro.Width);
            if (ih > intro.Height) { Grow(intro.Bottom, ih - intro.Height); intro.Height = ih; }
        }

        void Show2()
        {
            Circuit = list.Selected >= 0 && list.Selected < list.Items.Count ? list.Items[list.Selected] : null;
            if (Circuit == null) info.Text = S.Get("rc.none");
            else
            {
                var c = Circuit;
                double wl = 99, wh = 0;
                foreach (var v in c.W) { wl = Math.Min(wl, v); wh = Math.Max(wh, v); }
                string width = Math.Round(wh - wl) < 1 ? string.Format(CultureInfo.InvariantCulture, "{0:0} {1}", wl, S.Get("unit.m"))
                                                       : string.Format(CultureInfo.InvariantCulture, "{0:0}-{1:0} {2}", wl, wh, S.Get("unit.m"));
                info.Text = string.Format(S.Get("rc.info"), c.Title, c.Place != "" ? c.Place + ", " + c.Country : c.Country,
                                          Units.Km(c.Length), c.Corners, Math.Round(c.HeightDiff), Math.Round(c.LongestStraight),
                                          string.Join(", ", c.InGt), width)
                            + "\n" + (c.Heights != "" ? string.Format(S.Get("rc.data"), c.Heights) : S.Get("rc.data.flat"));
            }
            picture.Invalidate();
            if (GameStore.Gt5Dir == null) baseNote.Text = S.Get("og.nogame");
            else if (bases.Count == 0) baseNote.Text = S.Get("rc.base.none");
            else baseNote.Text = S.Get("rc.base.note");
            build.Enabled = Circuit != null && bases.Count > 0;
        }

        void Choose()
        {
            if (Circuit == null || bases.Count == 0) return;
            var kv = bases[Math.Max(0, Math.Min(bases.Count - 1, baseBox.Selected))];
            BaseTrack = kv.Value; BaseOrigin = kv.Key;
            DialogResult = DialogResult.OK; Close();
        }
    }

    partial class MainForm
    {
        protected override bool ShowWithoutActivation { get { return Program.Screenshot; } }   // --screenshot: off screen, never takes the focus

        // File > New from a real circuit: the circuit built on one of the player's tracks, opened as a new track.
        void NewFromCircuit()
        {
            if (!AskSave()) return;
            using (var d = new CircuitDialog(project != null ? project.Origin : null))
            {
                if (d.ShowDialog(this) != DialogResult.OK || d.Circuit == null || d.BaseTrack == null) return;
                try
                {
                    RealCircuits.Fit fit;
                    var p = RealCircuits.BuildProject(d.Circuit, d.BaseTrack, d.BaseOrigin, out fit);
                    LoadProject(p, null);
                    savedRoad = null;                      // not saved anywhere yet
                    UpdateTitle();
                    stMsg.Text = string.Format(S.Get("rc.done"), d.Circuit.Title, d.BaseTrack.Title) + " " + string.Format(S.Get("rc.start"), Math.Round(fit.LineOff));
                }
                catch (Exception ex) { CalmBox.Problem(this, string.Format(S.Get("rc.err"), d.Circuit.Title, Plain(ex))); }
            }
        }

        // For --screenshot: the circuit window, and a circuit built on the first game track.
        void CircuitShots(string dir)
        {
            ShotOf(new CircuitDialog(null), dir, "coursemaker_11_real_circuit");
            var list = RealCircuits.All();
            if (list.Count == 0) return;
            foreach (var f in GameStore.Folders())
                foreach (var t in GameStore.Tracks(f))
                {
                    TrackProject b;
                    try { b = PwyFormat.Read(t.Pwy); } catch { continue; }
                    if (b.Road == null || !b.Road.Closed) continue;
                    var c = list.Find(delegate(RealCircuit q) { return q.Id == "silverstone"; }) ?? list[0];
                    RealCircuits.Fit fit;
                    try { LoadProject(RealCircuits.BuildProject(c, b, f.TitleId + "/" + t.Name, out fit), null); }
                    catch (InvalidOperationException) { continue; }
                    stMsg.Text = string.Format(S.Get("rc.done"), c.Title, b.Title) + " " + string.Format(S.Get("rc.start"), Math.Round(fit.LineOff));
                    Shot(dir, "coursemaker_12_circuit_built");
                    ShotOf(new SaveToGameDialog(project, geo), dir, "coursemaker_13_circuit_save");
                    return;
                }
        }
    }
}
