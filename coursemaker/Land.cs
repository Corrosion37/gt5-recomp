// GT5 Course Maker: the game's own country. A scenery is one piece of land with fixed hills, and the game bends it only a little to
// meet a road: a road well above it stands on a bank, one below it is buried or walled in. So a road made here lies on it. Its
// heights are read out of the player's own game (GT5\coursemaker\land\<scenery>.land; the game's program writes them, LandPass
// below starts it). Without those files the hills are invented.
//
// The file is the game's: "SDEF", then the names and kinds of its fields, then the values.
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Text;
using System.Threading;
using System.Windows;
using System.Windows.Media;
using System.Windows.Media.Imaging;

namespace Gt5CourseMaker
{
    class Land
    {
        public const double Above = 0.35;                       // metres the road lies over the highest ground across its width
        const double Margin = 25, HighestReal = 12;             // room to the area's edge; how far a real circuit's own hills may stand out of the land

        public readonly string Code; public double X0, Z0, X1, Z1, Low = 1e9, High = -1e9, Rim;        // the grid, in the game's metres; Rim: how high its edge lies on average
        int nx, nz; float[] h; double sx, sz; double[] corners; int[] triangles; readonly Dictionary<int, int> outline = new Dictionary<int, int>(); double ax0 = 1e9, ax1 = -1e9, az0 = 1e9, az1 = -1e9;

        // ---- where they are -------------------------------------------------------------------------------------------------
        static readonly Dictionary<string, Land> known = new Dictionary<string, Land>(); static readonly object gate = new object();
        public static string Folder { get { return GameStore.Gt5Dir == null ? null : Path.Combine(GameStore.Gt5Dir, "coursemaker", "land"); } }
        static readonly string[] codes = { "0F1", "100", "101", "102", "103", "105", "106" };
        public static bool All { get { string d = Folder; if (d == null) return false; foreach (string c in codes) if (!File.Exists(Path.Combine(d, c + ".land"))) return false; foreach (string c in codes) if (Of(c) == null) return false; return true; } }
        public static void Forget() { lock (gate) known.Clear(); }
        // The land of a scenery; null: not known here.
        public static Land Of(ulong place)
        {
            string c = ((uint)place & 0xFFF).ToString("X3"); return Array.IndexOf(codes, c) < 0 ? null : Of(c);
        }
        static Land Of(string c)
        {
            lock (gate)
            {
                Land l; if (known.TryGetValue(c, out l)) return l;
                string f = Folder == null ? null : Path.Combine(Folder, c + ".land"); if (f == null || !File.Exists(f)) return null;
                try { l = new Land(c, File.ReadAllBytes(f)); }
                catch (IOException) { return null; } catch (UnauthorizedAccessException) { return null; }
                catch (Exception e) { l = null; Trace.WriteLine("land " + c + ": " + e.Message); try { File.Delete(f); } catch { } }          // damaged: it is read from the game again
                known[c] = l; return l;
            }
        }

        // ---- the file ---------------------------------------------------------------------------------------------------------
        class Kind { public int K, N; public Kind Of; }              // K 2: N (0: as many as the file says) of a kind; from 65536 on: one of the file's own
        class Reader
        {
            readonly byte[] b; int o = 12; readonly List<KeyValuePair<string, Kind>[]> own = new List<KeyValuePair<string, Kind>[]>();
            public Reader(byte[] d) { b = d; if (d.Length < 64 || Encoding.ASCII.GetString(d, 0, 4) != "SDEF") throw new InvalidDataException("not a scenery's land"); }
            int Int() { int v = BitConverter.ToInt32(b, o); o += 4; return v; }
            int Many(int each) { int n = Int(); if (n < 0 || (long)n * each > b.Length - o) throw new InvalidDataException("a count of " + n); return n; }
            string Name() { int n = Many(1); string s = Encoding.ASCII.GetString(b, o, Math.Max(0, n - 1)); o += n; return s; }
            Kind What() { int k = Int(); if (k != 2) return new Kind { K = k }; var of = What(); return new Kind { K = 2, Of = of, N = Int() }; }
            object Value(Kind k)
            {
                if (k.K == 12) { float v = BitConverter.ToSingle(b, o); o += 4; return v; }
                if (k.K == 10 || k.K == 11) return Int();
                if (k.K == 3) return Name();
                if (k.K == 2)
                {
                    int n = k.N > 0 ? k.N : Many(k.Of.K < 65536 ? 4 : 0);
                    if (k.Of.K == 12) { if ((long)n * 4 > b.Length - o) throw new InvalidDataException("cut short"); var f = new float[n]; Buffer.BlockCopy(b, o, f, 0, n * 4); o += n * 4; return f; }
                    if (k.Of.K == 10) { if ((long)n * 4 > b.Length - o) throw new InvalidDataException("cut short"); var i = new int[n]; Buffer.BlockCopy(b, o, i, 0, n * 4); o += n * 4; return i; }
                    var l = new List<object>(); for (int i = 0; i < n; i++) l.Add(Value(k.Of)); return l;
                }
                if (k.K < 65536 || k.K - 65536 >= own.Count) throw new InvalidDataException("a kind of " + k.K);
                var d = new Dictionary<string, object>(); foreach (var f in own[k.K - 65536]) d[f.Key] = Value(f.Value); return d;
            }
            public Dictionary<string, object> Read()
            {
                int n = Many(8); for (int i = 0; i < n; i++) { Name(); var f = new KeyValuePair<string, Kind>[Many(8)]; for (int j = 0; j < f.Length; j++) { string s = Name(); f[j] = new KeyValuePair<string, Kind>(s, What()); } own.Add(f); }
                return (Dictionary<string, object>)Value(new Kind { K = Int() });
            }
        }
        internal Land(string code, byte[] file)
        {
            Code = code; var d = new Reader(file).Read(); var g = (Dictionary<string, object>)d["heightSurface"]; var size = (int[])g["size"]; var lo = (float[])g["min"]; var hi = (float[])g["max"]; h = (float[])g["heights"];
            nx = size[0]; nz = size[1]; X0 = lo[0]; Z0 = lo[1]; X1 = hi[0]; Z1 = hi[1]; if (nx < 2 || nz < 2 || h.Length != nx * nz || !(X1 > X0) || !(Z1 > Z0)) throw new InvalidDataException("no heights");
            foreach (float v in h) { if (float.IsNaN(v) || Math.Abs(v) > 9000) throw new InvalidDataException("no heights"); Low = Math.Min(Low, v); High = Math.Max(High, v); }
            for (int i = 0; i < nx; i++) Rim += h[i * nz] + h[i * nz + nz - 1]; for (int j = 0; j < nz; j++) Rim += h[j] + h[(nx - 1) * nz + j]; Rim /= 2 * (nx + nz);
            sx = (X1 - X0) / (nx - 1); sz = (Z1 - Z0) / (nz - 1);
            var a = (List<object>)d["courseArea"]; triangles = (int[])d["courseAreaTriangles"]; corners = new double[a.Count * 2];
            for (int i = 0; i < a.Count; i++) { var p = (float[])((Dictionary<string, object>)a[i])["position"]; corners[2 * i] = p[0]; corners[2 * i + 1] = p[1]; ax0 = Math.Min(ax0, p[0]); ax1 = Math.Max(ax1, p[0]); az0 = Math.Min(az0, p[1]); az1 = Math.Max(az1, p[1]); }
            if (triangles.Length < 3 || triangles.Length % 3 != 0) throw new InvalidDataException("no area"); foreach (int t in triangles) if (t < 0 || t >= a.Count) throw new InvalidDataException("no area");
            // the area's outline: the triangles' sides that only one of them has
            var own = new HashSet<long>(); for (int t = 0; t < triangles.Length; t += 3) { bool turn = Side(2 * triangles[t], 2 * triangles[t + 1], corners[2 * triangles[t + 2]], corners[2 * triangles[t + 2] + 1]) < 0; for (int k = 0; k < 3; k++) { long p = triangles[t + k], q = triangles[t + (k + 1) % 3]; if (turn) { long r = p; p = q; q = r; } if (!own.Remove(q << 32 | p)) own.Add(p << 32 | q); } }
            foreach (long e in own) outline[(int)(e >> 32)] = (int)(e & 0xFFFFFFFF);
        }

        // ---- heights --------------------------------------------------------------------------------------------------------------
        // As the game takes them, straight from one point of the grid to the next. Outside of it: the edge's.
        public double At(double x, double z)
        {
            double u = Math.Max(0, Math.Min(nx - 1, (x - X0) / sx)), v = Math.Max(0, Math.Min(nz - 1, (z - Z0) / sz)); int i = Math.Min(nx - 2, (int)u), j = Math.Min(nz - 2, (int)v), k = i * nz + j; u -= i; v -= j;
            return (h[k] * (1 - u) + h[k + nz] * u) * (1 - v) + (h[k + 1] * (1 - u) + h[k + nz + 1] * u) * v;
        }
        // Rounded, for the eye.
        public double Soft(double x, double z)
        {
            double u = Math.Max(0, Math.Min(nx - 1, (x - X0) / sx)), v = Math.Max(0, Math.Min(nz - 1, (z - Z0) / sz)); int i = Math.Min(nx - 2, (int)u), j = Math.Min(nz - 2, (int)v); u -= i; v -= j;
            double a = Row(i - 1, j, v), b = Row(i, j, v), c = Row(i + 1, j, v), d = Row(i + 2, j, v); return Curve(a, b, c, d, u);
        }
        double Row(int i, int j, double v) { i = Math.Max(0, Math.Min(nx - 1, i)) * nz; return Curve(h[i + Math.Max(0, j - 1)], h[i + j], h[i + Math.Min(nz - 1, j + 1)], h[i + Math.Min(nz - 1, j + 2)], v); }
        static double Curve(double a, double b, double c, double d, double t) { return b + 0.5 * t * (c - a + t * (2 * a - 5 * b + 4 * c - d + t * (3 * (b - c) + d - a))); }

        // ---- where a road may be ----------------------------------------------------------------------------------------------------
        public double MidX { get { return (ax0 + ax1) / 2; } }
        public double MidZ { get { return (az0 + az1) / 2; } }
        public double Across { get { return Math.Min(ax1 - ax0, az1 - az0); } }
        public bool In(double x, double z)
        {
            for (int t = 0; t < triangles.Length; t += 3)
            {
                int a = 2 * triangles[t], b = 2 * triangles[t + 1], c = 2 * triangles[t + 2]; double p = Side(a, b, x, z), q = Side(b, c, x, z), r = Side(c, a, x, z);
                if (p >= 0 && q >= 0 && r >= 0 || p <= 0 && q <= 0 && r <= 0) return true;
            }
            return false;
        }
        double Side(int a, int b, double x, double z) { return (corners[b] - corners[a]) * (z - corners[a + 1]) - (corners[b + 1] - corners[a + 1]) * (x - corners[a]); }
        // Metres to the area's edge; below 0 outside of it.
        double Edgeward(double x, double z)
        {
            double best = 1e18; foreach (var s in outline) { double ax = corners[2 * s.Key], az = corners[2 * s.Key + 1], dx = corners[2 * s.Value] - ax, dz = corners[2 * s.Value + 1] - az, t = Math.Max(0, Math.Min(1, ((x - ax) * dx + (z - az) * dz) / Math.Max(1e-9, dx * dx + dz * dz))), ex = ax + t * dx - x, ez = az + t * dz - z; best = Math.Min(best, ex * ex + ez * ez); }
            best = Math.Sqrt(best); return In(x, z) ? best : -best;
        }
        bool Room(double x, double z) { return x > ax0 && x < ax1 && z > az0 && z < az1 && Edgeward(x, z) >= Margin + 3; }
        static double[] Places(Lap l, int n) { var p = new double[2 * n]; double x, y, a, b, k; for (int i = 0; i < n; i++) { l.At(l.Length * i / (l.Of.Closed ? n : n - 1), out x, out y, out a, out b, out k); p[2 * i] = x; p[2 * i + 1] = -y; } return p; }
        bool Holds(double[] p, double dx, double dz) { for (int i = 0; i < p.Length; i += 2) if (!Room(p[i] + dx, p[i + 1] + dz)) return false; return true; }
        static int Many(Lap l) { return Math.Max(64, (int)(l.Length / 40)); }
        // How far a road goes beyond where it may be, at its worst place.
        public double Beyond(Lap l) { double worst = 0; var p = Places(l, Math.Max(64, (int)(l.Length / 12))); for (int i = 0; i < p.Length; i += 2) worst = Math.Max(worst, Margin - Edgeward(p[i], p[i + 1])); return worst; }
        public bool Holds(Lap l) { return Beyond(l) <= 1; }
        // A changed road may stay as far out as it was, no farther.
        public bool Takes(Lap l, Lap was) { double b = Beyond(l); return b <= 1 || b <= Beyond(was) + (b < Margin - 5 ? 4 : 0.5); }

        // How much of a stored road (0..1) the game would bury, or stand on a tower: roads from before the land was known.
        public double Wrong(StoredRoad r) { int under = 0, high = 0; foreach (var q in r.Rows) { double d = q[7] - At(q[6], q[8]); if (d < -3) under++; if (d > 60) high++; } return (under + (high > r.N / 2 ? high : 0)) / (double)Math.Max(1, r.N); }      // (a part built up high is the player's wish)

        // The shape as it lies on this land: moved to a good place, or only into the area when it was drawn here; heights from then on are
        // metres above what the land asks for (Builder.Heights).
        public Shape Put(Shape s, Lap l, uint seed)
        {
            if (s.Lies && s.Seat == Shape.There) return s;
            var c = s.Copy();
            if (s.Seat != Shape.There)
            {
                if (s.Seat == 0 && c.Small < 1) { var g = c.Copy(); Scale(g, 1 / c.Small); g.Small = 1; g = g.Fit(-1); if (g != null) { c = g; l = new Lap(c); } }      // smaller only for the scenery it comes from
                for (int go = 0; go < 30 && !Find(c, l, seed); go++)            // too large for this scenery: a little smaller, and again
                {
                    Scale(c, 0.94); double small = c.Small * 0.94; var f = c.Fit(-1); if (f == null) break; var q = new Lap(f); if (q.Length < Shape.MinLength) break; f.Small = small; c = f; l = q;
                }
                if (s.Seat != 0) c.Small = 1; l = new Lap(c); if (!c.Real && !c.Lies) c.H = new double[0];
            }
            else
            {
                // a finished road: how steep it was allowed to be is what makes the land's line come closest to it
                l = new Lap(c); double best = 1e18, found = c.Steep; int n = c.H.Length; if (n > 0) for (int k = 0; k <= 13; k++)
                    {
                        c.Steep = k == 13 ? 0.18 : 0.03 * Math.Pow(10, k / 11.0); var y = Builder.Lie(l, this, n, null); double sum = 0; for (int i = 0; i < n; i++) sum += Math.Min(6, Math.Abs(y[i] - c.H[i])); if (sum < best) { best = sum; found = c.Steep; }
                    }
                c.Steep = found;
            }
            if (c.H.Length > 0 && !c.Lies)
            {
                int n = c.H.Length; var ground = Builder.Lie(l, this, n, null); var up = new double[n]; double shift = 0;
                if (c.Real) { var d = new double[n]; for (int i = 0; i < n; i++) d[i] = ground[i] - c.H[i]; Array.Sort(d); shift = d[n / 2]; }
                for (int i = 0; i < n; i++) { double q = c.H[i] + shift - ground[i]; up[i] = q < 0.8 ? 0 : q; } if (c.Real) for (int i = 0; i < n; i++) up[i] = Math.Min(HighestReal, up[i]);
                c.H = up;
            }
            c.Lies = true; c.Seat = Shape.There; c.Real = false; return c;
        }
        static void Scale(Shape c, double by) { double x = 0, y = 0; foreach (var n in c.Nodes) { x += n.X / c.Nodes.Count; y += n.Y / c.Nodes.Count; } foreach (var n in c.Nodes) { n.X = x + (n.X - x) * by; n.Y = y + (n.Y - y) * by; n.R *= by; } c.LineAt = -1; }
        // Moves the corner points; false: the road doesn't fit.
        bool Find(Shape c, Lap l, uint seed)
        {
            int n = Many(l); var p = Places(l, n); double bestX = 0, bestZ = 0, best = 1e18; bool any = false;
            double x0 = 1e9, x1 = -1e9, z0 = 1e9, z1 = -1e9; for (int i = 0; i < p.Length; i += 2) { x0 = Math.Min(x0, p[i]); x1 = Math.Max(x1, p[i]); z0 = Math.Min(z0, p[i + 1]); z1 = Math.Max(z1, p[i + 1]); }
            if (x1 - x0 > ax1 - ax0 - 2 * Margin || z1 - z0 > az1 - az0 - 2 * Margin) return false;
            if (c.Seat == Shape.Drawn)
            {
                if (Holds(p, 0, 0)) return true; double lo = 0, hi = 0; int way = 0;
                for (double r = 24; r < 4000 && !any; lo = r, r *= 1.35) for (int a = 0; a < 16 && !any; a++) { hi = r; way = a; any = Holds(p, Math.Cos(a * Math.PI / 8) * r, Math.Sin(a * Math.PI / 8) * r); }
                if (any) for (int k = 0; k < 7; k++) { double r = (lo + hi) / 2; if (Holds(p, Math.Cos(way * Math.PI / 8) * r, Math.Sin(way * Math.PI / 8) * r)) hi = r; else lo = r; }
                bestX = Math.Cos(way * Math.PI / 8) * hi; bestZ = Math.Sin(way * Math.PI / 8) * hi;
            }
            else
            {
                double step = l.Length / n, rise = step * c.Steep; var y = new double[n]; var up = new double[n]; int start = Math.Max(2, (int)Math.Ceiling((l.Line + Shape.AfterLine) / step)); double[] real = null; bool loop = c.Closed;
                if (c.Real && c.H.Length > 0) { real = new double[n]; double m = 0; for (int i = 0; i < n; i++) { real[i] = Shape.Sample(c.H, l.Length * i / (loop ? n : n - 1), l.Length, loop, 0); m += real[i] / n; } for (int i = 0; i < n; i++) real[i] -= m; }
                const int M = 25; for (int a = 0; a < M; a++) for (int b = 0; b < M; b++)
                    {
                        double dx = ax0 - x0 + (ax1 - ax0 - x1 + x0) * a / (M - 1), dz = az0 - z0 + (az1 - az0 - z1 + z0) * b / (M - 1); if (!Holds(p, dx, dz)) continue;
                        double mean = 0, lo = 1e9, hi = -1e9; for (int i = 0; i < n; i++) { y[i] = up[i] = At(p[2 * i] + dx, p[2 * i + 1] + dz); mean += y[i] / n; lo = Math.Min(lo, y[i]); hi = Math.Max(hi, y[i]); }
                        double cost = 0; if (real != null) { for (int i = 0; i < n; i++) cost += (y[i] - mean - real[i]) * (y[i] - mean - real[i]) / n; cost = Math.Sqrt(cost); }
                        else
                        {
                            for (int t = 0; t < 2; t++) { for (int i = loop ? 0 : 1; i < n; i++) up[i] = Math.Max(up[i], up[(i + n - 1) % n] - rise); for (int i = loop ? n - 1 : n - 2; i >= 0; i--) up[i] = Math.Max(up[i], up[(i + 1) % n] - rise); }
                            for (int i = 0; i < n; i++) cost += (up[i] - y[i]) / n; double flat = 0; for (int i = 1; i <= start && i < n; i++) flat = Math.Max(flat, Math.Abs(y[i] - y[i - 1]) / step); cost = (cost + 25 * flat + 2) * (1 + 0.5 * Rng.Mix(Rng.Mix(seed, (uint)a), (uint)b) / 4294967296.0) - 0.03 * Math.Min(60, hi - lo);      // some hills are welcome
                        }
                        if (cost < best) { best = cost; bestX = dx; bestZ = dz; any = true; }
                    }
            }
            if (any) foreach (var q in c.Nodes) { q.X += bestX; q.Y -= bestZ; } return any;
        }

        // ---- on paper -------------------------------------------------------------------------------------------------------------------
        // Contour lines (every fifth one stronger), light from the north-west, and what lies outside. Made once, on a thread.
        public Geometry Thin, Bold, Outside, Edge; public BitmapSource Shade; public double Every; bool asked;
        public bool Paper(Action ready)
        {
            if (Shade != null) return true; if (asked) return false; asked = true;
            Action make = delegate { try { Print(); } catch (Exception e) { Trace.WriteLine("paper: " + e.Message); return; } if (ready != null) ready(); };
            if (Program.Pictures) { make(); return Shade != null; } new Thread(delegate() { make(); }) { IsBackground = true, Priority = ThreadPriority.BelowNormal }.Start(); return false;
        }
        void Print()
        {
            double step = Math.Max(16, Math.Min(sx, sz)); while (step > 24) step /= 2; int a = Math.Max(2, (int)Math.Round((X1 - X0) / step) + 1), b = Math.Max(2, (int)Math.Round((Z1 - Z0) / step) + 1); double dx = (X1 - X0) / (a - 1), dz = (Z1 - Z0) / (b - 1); var v = new double[a, b];
            for (int i = 0; i < a; i++) for (int j = 0; j < b; j++) v[i, j] = Soft(X0 + i * dx, Z0 + j * dz);
            Every = High - Low > 150 ? 10 : High - Low > 40 ? 5 : 2; var thin = new StreamGeometry(); var bold = new StreamGeometry();
            if (High - Low > 1) using (var t = thin.Open()) using (var s = bold.Open()) for (int q = (int)Math.Ceiling(Low / Every); q * Every < High; q++) Trail(v, a, b, dx, dz, q * Every + 0.003, q % 5 == 0 ? s : t);
            thin.Freeze(); bold.Freeze();
            int w = 640, y = Math.Max(8, (int)(w * (Z1 - Z0) / (X1 - X0))); var px = new byte[w * y * 4]; double ex = (X1 - X0) / w, ez = (Z1 - Z0) / y;
            for (int i = 0; i < w; i++) for (int j = 0; j < y; j++)
                {
                    double x = X0 + (i + 0.5) * ex, z = Z0 + (j + 0.5) * ez, gx = (Soft(x + 14, z) - Soft(x - 14, z)) / 28, gz = (Soft(x, z + 14) - Soft(x, z - 14)) / 28, s = -(gx + gz) * 0.7071 * 2.6; int o = (j * w + i) * 4;       // lit from the north-west: slopes towards it are light
                    s = Math.Max(-1, Math.Min(1, s)); if (s < 0) { int k = (int)(-s * 105); px[o] = (byte)(0x2C * k / 255); px[o + 1] = (byte)(0x40 * k / 255); px[o + 2] = (byte)(0x52 * k / 255); px[o + 3] = (byte)k; } else { int k = (int)(s * 90); px[o] = px[o + 1] = px[o + 2] = px[o + 3] = (byte)k; }
                }
            var shade = BitmapSource.Create(w, y, 96, 96, PixelFormats.Pbgra32, null, px, w * 4); shade.Freeze();
            var side = new Dictionary<int, int>(outline);
            var area = new StreamGeometry(); using (var c = area.Open()) while (side.Count > 0) { int first = -1; foreach (int k in side.Keys) { first = k; break; } int now = first, to; c.BeginFigure(new Point(corners[2 * now], -corners[2 * now + 1]), true, true); while (side.TryGetValue(now, out to)) { side.Remove(now); now = to; if (now != first) c.LineTo(new Point(corners[2 * now], -corners[2 * now + 1]), true, false); } }
            area.Freeze(); var all = new RectangleGeometry(new Rect(X0 - 20000, -Z1 - 20000, X1 - X0 + 40000, Z1 - Z0 + 40000)); var outside = Geometry.Combine(all, area, GeometryCombineMode.Exclude, null, 0.5, ToleranceType.Absolute); outside.Freeze();
            Thin = thin; Bold = bold; Edge = area; Outside = outside; Shade = shade;
        }
        // One height's lines: the pieces in each square of the grid, joined end to end.
        void Trail(double[,] v, int a, int b, double dx, double dz, double at, StreamGeometryContext to)
        {
            var next = new Dictionary<long, List<long>>(); Action<long, long> join = delegate(long p, long q) { List<long> l; if (!next.TryGetValue(p, out l)) next[p] = l = new List<long>(2); l.Add(q); if (!next.TryGetValue(q, out l)) next[q] = l = new List<long>(2); l.Add(p); };
            for (int i = 0; i + 1 < a; i++) for (int j = 0; j + 1 < b; j++)
                {
                    double p = v[i, j], q = v[i + 1, j], r = v[i + 1, j + 1], s = v[i, j + 1]; int k = (p > at ? 1 : 0) | (q > at ? 2 : 0) | (r > at ? 4 : 0) | (s > at ? 8 : 0); if (k == 0 || k == 15) continue;
                    long e = 2L * (i * (long)b + j), low = e, right = 2L * ((i + 1) * (long)b + j) + 1, top = e + 2, left = e + 1;            // even: along x at j, odd: along z at i
                    switch (k)
                    {
                        case 1: case 14: join(left, low); break; case 2: case 13: join(low, right); break; case 4: case 11: join(right, top); break; case 8: case 7: join(top, left); break;
                        case 3: case 12: join(left, right); break; case 6: case 9: join(low, top); break; case 5: join(left, top); join(low, right); break; case 10: join(left, low); join(right, top); break;
                    }
                }
            Func<long, Point> place = delegate(long e) { long c = e / 2; int i = (int)(c / b), j = (int)(c % b); double p = v[i, j]; if ((e & 1) == 0) { double t = (at - p) / (v[i + 1, j] - p); return new Point(X0 + (i + t) * dx, -(Z0 + j * dz)); } else { double t = (at - p) / (v[i, j + 1] - p); return new Point(X0 + i * dx, -(Z0 + (j + t) * dz)); } };
            for (int pass = 0; pass < 2; pass++) foreach (long first in new List<long>(next.Keys))                                                    // the open ones from an end, then the rings
                {
                    var l = next[first]; if (l.Count == 0 || pass == 0 && l.Count != 1) continue; long was = first; to.BeginFigure(place(first), false, false); while (next[was].Count > 0) { long n = next[was][0]; next[was].RemoveAt(0); next[n].Remove(was); to.LineTo(place(n), true, true); was = n; }
                }
        }
    }

    // The game's program, without a window, writes the land out of the disc once (gt5_volread.cpp); a few seconds. It has a folder of its own
    // for what it keeps, so it may run beside a game in play and beside the launcher's reading. pass.txt in it says which process it is: the
    // launcher doesn't take that one for the game.
    static class LandPass
    {
        static bool on; static volatile int id = -1; public static int Id { get { return id; } }
        public static void Start(Prefs pref, System.Windows.Threading.Dispatcher ui, Action done)
        {
            if (on || GameStore.Gt5Dir == null || Program.Pictures) return; string g = GameStore.Gt5Dir, exe = Path.Combine(g, "build", "gt5.exe"), work = Path.Combine(g, "coursemaker", "land", "work"); if (!File.Exists(exe) || Land.All) return;
            string which = File.GetLastWriteTimeUtc(exe).Ticks.ToString(); if (pref.Get("land", "") == which) return;                 // this one was asked already and has none
            on = true; new Thread(delegate()
            {
                bool ran = false; try
                {
                    Directory.CreateDirectory(Path.Combine(work, "hdd1")); Directory.CreateDirectory(Path.Combine(work, "prep"));
                    var i = new ProcessStartInfo(exe, "--collect-shaders") { WorkingDirectory = g, UseShellExecute = false, CreateNoWindow = true, WindowStyle = ProcessWindowStyle.Hidden, RedirectStandardOutput = true, RedirectStandardError = true }; var e = i.EnvironmentVariables;
                    e["GT5_LISTS"] = "1"; e["PS3_VFS_ROOT"] = Path.Combine(g, "vfs"); e["PS3_HDD0_ROOT"] = Path.Combine(g, "hdd0"); e["PS3_HDD1_ROOT"] = Path.Combine(work, "hdd1"); e["LD_PREP_DIR"] = Path.Combine(work, "prep"); e["PS3_DEV_FLASH"] = Path.Combine(g, "dev_flash");
                    e["PS3_TITLE"] = "Gran Turismo 5"; e["PS3_VERBOSE"] = "0"; e["SPU_DMA_REPEAT_SECS"] = "100000"; e["SPURS_EXTRA_SPUS"] = "2"; e["GCM_PARK_GRACE_MS"] = "600000"; e["PS3_EDAT_STRICT"] = "1";
                    using (var p = new Process { StartInfo = i })
                    {
                        p.OutputDataReceived += delegate { }; p.ErrorDataReceived += delegate { }; p.Start(); id = p.Id; try { File.WriteAllText(Path.Combine(work, "pass.txt"), p.Id + " " + p.StartTime.ToFileTimeUtc()); p.PriorityClass = ProcessPriorityClass.BelowNormal; } catch { } p.BeginOutputReadLine(); p.BeginErrorReadLine();
                        if (p.WaitForExit(300000)) ran = p.ExitCode == 0; else try { p.Kill(); p.WaitForExit(5000); } catch { }
                    }
                }
                catch (Exception e) { Trace.WriteLine("land: " + e.Message); }
                id = -1; try { Directory.Delete(work, true); } catch { }
                ui.BeginInvoke(new Action(delegate { on = false; if (!ran) return; Land.Forget(); if (!Land.All) pref.Set("land", which); done(); }));
            }) { IsBackground = true, Name = "Land" }.Start();
        }
    }
}
