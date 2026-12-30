// GT5 Course Maker: the country around a road, as triangles for the 3D view (View3D.cs draws them).
//
// The road is taken from the very rows the game gets, so what is seen here is what is driven there. The land follows the
// road: level beside it, on to hills of its own further off. Along the road stand what the game puts there: rails, the start
// gantry, pits, bales or tyres outside sharp bends, boards, trees.
//
// World metres are the game's: x, y up, z.
using System;
using System.Collections.Generic;

namespace Gt5CourseMaker
{
    // Triangles: 10 numbers a corner (place 3, normal 3, four for the material), 14 for the ground.
    class Mesh
    {
        public readonly List<float> V = new List<float>(); public readonly List<int> I = new List<int>(); public int Stride = 10;
        public int Count { get { return V.Count / Stride; } }
        public int Add(double x, double y, double z, double nx, double ny, double nz, double a, double b, double c, double d)
        {
            V.Add((float)x); V.Add((float)y); V.Add((float)z); V.Add((float)nx); V.Add((float)ny); V.Add((float)nz); V.Add((float)a); V.Add((float)b); V.Add((float)c); V.Add((float)d);
            return Count - 1;
        }
        public void Tri(int a, int b, int c) { I.Add(a); I.Add(b); I.Add(c); }
        public void Quad(int a, int b, int c, int d) { I.Add(a); I.Add(b); I.Add(c); I.Add(a); I.Add(c); I.Add(d); }
    }

    struct Tree { public float X, Y, Z, Size, Turn, Tint; public int Kind; }

    class World
    {
        public Theme T; public StoredRoad R; public uint Seed;
        public Mesh Ground = new Mesh { Stride = 14 }, Solid = new Mesh();
        public List<Tree> Trees = new List<Tree>();
        public float[] Tufts = new float[0]; public List<int> TuftFrom = new List<int>(); public List<float[]> TuftAt = new List<float[]>();   // grass in stretches along the road: the first of each, and its middle
        public double[] Cum; public double Length, Line, Goal = -1000; public float[] Middle = new float[3]; public double Across;      // the track's middle and size
        public double SeaLevel = double.NegativeInfinity;
        public string Banner = "";
        double[] rx, ry, rz, tx, tz, wl, wr, vl, vr, bend;      // per row: centre, direction, half widths, verge ends, 1 / radius (+ to the left)
        int n;

        // the land's grid
        int gw, gh; double gx, gz, cell; float[] land, near;     // heights and distance to the road's edge
        double level; Land ground;                                // ground: the scenery's own land, where it is known (Land.cs)

        // all = false: while the road is being pulled; the trees are the ones of the world before, where they aren't in the way.
        public static World Build(StoredRoad road, Theme t, uint seed, string title, bool all) { return Build(road, t, seed, title, all, null); }
        public static World Build(StoredRoad road, Theme t, uint seed, string title, bool all, World before)
        {
            var w = new World { T = t, R = road, Seed = seed, Banner = title, ground = Gt5CourseMaker.Land.Of(road.TemplateCode) };
            w.Rows(); w.Ground2(all); w.RoadMesh(); w.FarLand();
            w.Start();
            w.Rails(all);
            if (all || before == null || before.T != t) { w.Bends(); w.Crowds(); w.Houses(); w.Wood(); w.Grass(); }
            else foreach (var q in before.Trees) { double d = w.Near(q.X, q.Z); if (d < 6.5) continue; var r = q; if (d < 260) r.Y = (float)(w.Height(q.X, q.Z) - 0.25); w.Trees.Add(r); }
            return w;
        }

        // ---- the road's rows --------------------------------------------------------------------------------------------
        void Rows()
        {
            n = R.N; Cum = R.Cumulative(); Length = Cum[n - 1]; Line = R.StartDistance; if (!R.Closed) Goal = R.GoalDistance;
            rx = new double[n]; ry = new double[n]; rz = new double[n]; tx = new double[n]; tz = new double[n]; wl = new double[n]; wr = new double[n]; vl = new double[n]; vr = new double[n]; bend = new double[n];
            double x0 = 1e9, x1 = -1e9, z0 = 1e9, z1 = -1e9, sum = 0;
            for (int i = 0; i < n; i++)
            {
                var q = R.Rows[i];
                rx[i] = q[6]; ry[i] = q[7]; rz[i] = q[8]; sum += q[7];
                wl[i] = Hyp(q[3] - q[6], q[5] - q[8]); wr[i] = Hyp(q[9] - q[6], q[11] - q[8]);
                vl[i] = Hyp(q[0] - q[6], q[2] - q[8]); vr[i] = Hyp(q[12] - q[6], q[14] - q[8]);
                x0 = Math.Min(x0, q[6]); x1 = Math.Max(x1, q[6]); z0 = Math.Min(z0, q[8]); z1 = Math.Max(z1, q[8]);
            }
            level = sum / n;
            for (int i = 0; i < n; i++)
            {
                int a = Before(i), b = After(i);
                double dx = rx[b] - rx[a], dz = rz[b] - rz[a], l = Math.Max(1e-6, Hyp(dx, dz));
                tx[i] = dx / l; tz[i] = dz / l;
            }
            foreach (var s in R.Segments)
                if (s.Radius != 0) for (int i = s.Start; i < s.Start + s.Points && i < n; i++) bend[i] = 1 / s.Radius;
            Middle = new[] { (float)((x0 + x1) / 2), (float)level, (float)((z0 + z1) / 2) };
            Across = Math.Max(300, Math.Max(x1 - x0, z1 - z0));
            bx0 = x0; bx1 = x1; bz0 = z0; bz1 = z1;
        }
        double bx0, bx1, bz0, bz1;
        static double Hyp(double a, double b) { return Math.Sqrt(a * a + b * b); }
        int Before(int i) { return i > 0 ? i - 1 : R.Closed ? n - 2 : 0; }
        int After(int i) { return i < n - 1 ? i + 1 : R.Closed ? 1 : n - 1; }
        // A place beside the road at row i: o metres to the left of the centre (right: below 0), on the road's own slope.
        void Side(int i, double o, out double x, out double y, out double z)
        {
            var q = R.Rows[i];
            // the left of the way is (tz, -tx) on the ground
            x = rx[i] + tz[i] * o; z = rz[i] - tx[i] * o;
            double lean = (q[4] - q[10]) / Math.Max(1, wl[i] + wr[i]);
            y = ry[i] + lean * Math.Max(-wr[i], Math.Min(wl[i], o));
        }
        public int RowAt(double s) { int lo = 0, hi = n - 1; while (hi - lo > 1) { int m = (lo + hi) / 2; if (Cum[m] <= s) lo = m; else hi = m; } return lo; }
        bool Off(double s) { return !R.Closed && (s < 0 || s > Length); }   // a one-way road has nothing before its start and past its end
        public double Wrap(double s) { if (!R.Closed) return Math.Max(0, Math.Min(Length, s)); s %= Length; return s < 0 ? s + Length : s; }

        // A place on the road for the camera or a car: metres along, metres to the left.
        public void On(double s, double o, out double x, out double y, out double z, out double dx, out double dy, out double dz, out double k)
        {
            s = Wrap(s); int i = RowAt(s), j = Math.Min(n - 1, i + 1);
            double f = Cum[j] > Cum[i] ? (s - Cum[i]) / (Cum[j] - Cum[i]) : 0, x1, y1, z1, x2, y2, z2;
            Side(i, o, out x1, out y1, out z1); Side(j, o, out x2, out y2, out z2);
            x = x1 + (x2 - x1) * f; y = y1 + (y2 - y1) * f; z = z1 + (z2 - z1) * f;
            dx = tx[i] + (tx[j] - tx[i]) * f; dz = tz[i] + (tz[j] - tz[i]) * f;
            dy = Cum[j] > Cum[i] ? (ry[j] - ry[i]) / (Cum[j] - Cum[i]) : 0; k = bend[i] + (bend[j] - bend[i]) * f;
        }
        public double HalfWidth(double s) { int i = RowAt(Wrap(s)); return Math.Min(wl[i], wr[i]); }

        // ---- the land ------------------------------------------------------------------------------------------------------
        public static double Noise(double x, double y, uint seed)
        {
            double fx = Math.Floor(x), fy = Math.Floor(y), u = x - fx, v = y - fy; int ix = (int)fx, iy = (int)fy;
            u = u * u * (3 - 2 * u); v = v * v * (3 - 2 * v);
            double a = Hash(ix, iy, seed), b = Hash(ix + 1, iy, seed), c = Hash(ix, iy + 1, seed), d = Hash(ix + 1, iy + 1, seed);
            return a + (b - a) * u + (c - a) * v + (a - b - c + d) * u * v;
        }
        public static double Hash(int x, int y, uint s)
        {
            uint h = (uint)x * 0x9E3779B1u ^ (uint)y * 0x85EBCA77u ^ s * 0xC2B2AE3Du; h ^= h >> 15; h *= 0x2C1B3C6Du; h ^= h >> 12; h *= 0x297A2D39u; h ^= h >> 15;
            return h / 4294967296.0;
        }
        double Own(double x, double z)                    // the hills the country has without a road
        {
            if (ground != null)
            {
                double ox = Math.Max(0, Math.Max(ground.X0 - x, x - ground.X1)), oz = Math.Max(0, Math.Max(ground.Z0 - z, z - ground.Z1)), off = Math.Sqrt(ox * ox + oz * oz); if (off <= 0) return ground.Soft(x, z);
                double r = 1 - Math.Abs(Noise(x / T.Ridge + 7, z / T.Ridge + 3, Seed + 4) * 2 - 1), f = Noise(x / 420, z / 420, Seed + 5); return ground.Rim + (ground.Soft(x, z) - ground.Rim) * (1 - Smooth(0, 700, off)) + Smooth(0, 2600, off) * T.Mountains * (0.15 + 1.1 * r * r + 0.3 * f * r) + Smooth(0, 500, off) * (f - 0.5) * T.Hills;
            }
            double s = T.HillSize, h = (Noise(x / s, z / s, Seed + 1) - 0.5) * 2 + (Noise(x / s * 2.3, z / s * 2.3, Seed + 2) - 0.5) * 0.8 + (Noise(x / s * 5.1, z / s * 5.1, Seed + 3) - 0.5) * 0.3;
            double dx = Math.Max(0, Math.Max(bx0 - x, x - bx1)), dz = Math.Max(0, Math.Max(bz0 - z, z - bz1)), far = Math.Sqrt(dx * dx + dz * dz);
            double m = Smooth(500, 3800, far), ridge = 1 - Math.Abs(Noise(x / T.Ridge + 7, z / T.Ridge + 3, Seed + 4) * 2 - 1), fine = Noise(x / 420, z / 420, Seed + 5);
            return level + h * T.Hills + m * T.Mountains * (0.25 + 1.2 * ridge * ridge + 0.35 * fine * ridge) + Smooth(300, 1500, far) * T.Hills * 0.5;
        }
        static double Smooth(double a, double b, double v) { v = Math.Max(0, Math.Min(1, (v - a) / (b - a))); return v * v * (3 - 2 * v); }

        const double Shoulder = 11;                        // the road's own strip of ground reaches this far past its verge

        void Ground2(bool all)
        {
            double margin = 620, w = bx1 - bx0 + 2 * margin, h = bz1 - bz0 + 2 * margin;
            cell = Math.Max(9, Math.Sqrt(w * h / (all ? 110000 : 60000)));
            gx = bx0 - margin; gz = bz0 - margin; gw = (int)Math.Ceiling(w / cell) + 1; gh = (int)Math.Ceiling(h / cell) + 1;
            land = new float[gw * gh]; near = new float[gw * gh];
            var hs = new float[gw * gh]; var ws = new float[gw * gh]; var low = new float[gw * gh];
            for (int i = 0; i < near.Length; i++) { near[i] = 1e6f; low[i] = 1e6f; }
            double reach = 230, last = -100;
            int cr = (int)Math.Ceiling(reach / cell);
            for (int i = 0; i < n; i++)
            {
                if (Cum[i] - last < 7 && i < n - 1) continue;
                last = Cum[i];
                int cx = (int)((rx[i] - gx) / cell), cz = (int)((rz[i] - gz) / cell);
                for (int a = Math.Max(0, cx - cr); a <= Math.Min(gw - 1, cx + cr + 1); a++)
                    for (int b = Math.Max(0, cz - cr); b <= Math.Min(gh - 1, cz + cr + 1); b++)
                    {
                        double dx = gx + a * cell - rx[i], dz = gz + b * cell - rz[i], d2 = dx * dx + dz * dz;
                        if (d2 > reach * reach) continue;
                        double d = Math.Sqrt(d2), along = Math.Abs(dx * tx[i] + dz * tz[i]), left = dx * tz[i] - dz * tx[i];
                        double edge = left > 0 ? vl[i] : vr[i];
                        int k = a * gh + b;
                        float wt = (float)(1 / ((d2 + 90) * (d2 + 90))); hs[k] += wt * (float)ry[i]; ws[k] += wt;
                        float off = (float)(along < 9 ? Math.Abs(left) - edge : d - edge);
                        if (off < near[k]) { near[k] = off; }
                        if (off < Shoulder) low[k] = Math.Min(low[k], (float)ry[i]);
                    }
            }
            for (int a = 0; a < gw; a++)
                for (int b = 0; b < gh; b++)
                {
                    int k = a * gh + b; double x = gx + a * cell, z = gz + b * cell, own = Own(x, z);
                    double v = own;
                    if (ws[k] > 0)
                    {
                        double road = hs[k] / ws[k], bump = (Noise(x / 34, z / 34, Seed + 9) - 0.5) * (ground != null ? 1.2 : 2.4) * Smooth(14, 60, near[k]);
                        v = road + (own - road) * (ground != null ? Smooth(3, 14 + 2.6 * Math.Min(70, Math.Abs(own - road)) + 14, near[k]) : Smooth(8, 215, near[k])) + bump * Math.Min(1, T.Hills / 10);
                        if (near[k] < Shoulder - 2) v = Math.Min(v, low[k]) - 1.6 - 0.05 * cell;       // under the road's own strip
                    }
                    if (T.Sea) { double e = SeaSide(x, z); v = v * (1 - e) + (level - 9) * e; }
                    land[k] = (float)v;
                }
            if (T.Sea) SeaLevel = level - 3.2;
            // the triangles
            for (int a = 0; a < gw; a++)
                for (int b = 0; b < gh; b++)
                {
                    int k = a * gh + b;
                    double hx = land[Math.Min(gw - 1, a + 1) * gh + b] - land[Math.Max(0, a - 1) * gh + b], hz = land[a * gh + Math.Min(gh - 1, b + 1)] - land[a * gh + Math.Max(0, b - 1)];
                    double nx = -hx, ny = 2 * cell, nz = -hz, l = Math.Sqrt(nx * nx + ny * ny + nz * nz);
                    double x = gx + a * cell, z = gz + b * cell;
                    Ground.Add(x, land[k], z, nx / l, ny / l, nz / l, Math.Min(500, near[k]), Woods(x, z), 0, 0);
                    Ground.V.Add(0); Ground.V.Add(0); Ground.V.Add(0); Ground.V.Add(0);
                }
            for (int a = 0; a + 1 < gw; a++)
                for (int b = 0; b + 1 < gh; b++)
                {
                    int k = a * gh + b;
                    if (near[k] < -2 && near[k + 1] < -2 && near[k + gh] < -2 && near[k + gh + 1] < -2) continue;
                    if (((a + b) & 1) == 0) { Ground.Tri(k, k + 1, k + gh + 1); Ground.Tri(k, k + gh + 1, k + gh); } else { Ground.Tri(k, k + 1, k + gh); Ground.Tri(k + 1, k + gh + 1, k + gh); }
                }
        }
        double Shore { get { return Math.Max(2000, Math.Sqrt((bx1 - bx0) * (bx1 - bx0) + (bz1 - bz0) * (bz1 - bz0)) / 2 + 900); } }          // where the city across the water begins
        double SeaSide(double x, double z) { double hx = (bx1 - bx0) / 2, hz = (bz1 - bz0) / 2, r = Math.Min(260, Math.Min(hx, hz) * 0.9), ax = Math.Max(0, Math.Abs(x - bx0 - hx) - hx + r), az = Math.Max(0, Math.Abs(z - bz0 - hz) - hz + r), d = Math.Sqrt(ax * ax + az * az) - r; return Smooth(150, 230, d + 30 * Noise(x / 90, z / 90, Seed)); }

        public double Height(double x, double z)
        {
            double u = (x - gx) / cell, v = (z - gz) / cell;
            if (u < 0 || v < 0 || u >= gw - 1 || v >= gh - 1) return Own(x, z);
            int a = (int)u, b = (int)v; u -= a; v -= b; int k = a * gh + b;
            return (land[k] * (1 - u) + land[k + gh] * u) * (1 - v) + (land[k + 1] * (1 - u) + land[k + gh + 1] * u) * v;
        }
        double Near(double x, double z)
        {
            double u = (x - gx) / cell, v = (z - gz) / cell;
            if (u < 0 || v < 0 || u >= gw - 1 || v >= gh - 1) return 1000;
            int a = (int)u, b = (int)v; u -= a; v -= b; int k = a * gh + b;
            return (near[k] * (1 - u) + near[k + gh] * u) * (1 - v) + (near[k + 1] * (1 - u) + near[k + gh + 1] * u) * v;
        }
        double Woods(double x, double z) { double v = Woods(T, Seed, x, z); return v <= 0 ? 0 : v * Smooth(T.Clear, T.Clear * 1.5 + 10, Near(x, z)); }
        public static double Woods(Theme t, uint seed, double x, double z)                     // how much of a wood a place is, 0..1
        {
            if (t.Forest <= 0) return 0; double v = Noise(x / 260, z / 260, seed + 11) * 0.65 + Noise(x / 95, z / 95, seed + 12) * 0.35;
            return Smooth(-0.07, 0.07, v - (1 - t.Forest) * 0.62 - 0.16);
        }

        // The hills on the horizon.
        void FarLand()
        {
            double c = 150, half = 7200; int m = (int)(2 * half / c) + 1, first = Ground.Count;
            double x0 = gx, x1 = gx + (gw - 1) * cell, z0 = gz, z1 = gz + (gh - 1) * cell;
            double[] X = Lines(Middle[0] - half, c, m, x0, x1), Z = Lines(Middle[2] - half, c, m, z0, z1);       // the nearest lines lie on the fine land's border
            var h = new double[m, m];
            for (int a = 0; a < m; a++) for (int b = 0; b < m; b++)
                {
                    double x = X[a], z = Z[b]; h[a, b] = Own(x, z);
                    if (T.Sea) { double q = Math.Sqrt((x - Middle[0]) * (x - Middle[0]) + (z - Middle[2]) * (z - Middle[2])) - Shore + 160 * Noise(x / 700, z / 700, Seed + 5); h[a, b] = q > 0 ? level + 1 : level - 9; }
                }
            for (int a = 0; a < m; a++) for (int b = 0; b < m; b++)
                {
                    int a0 = Math.Max(0, a - 1), a1 = Math.Min(m - 1, a + 1), b0 = Math.Max(0, b - 1), b1 = Math.Min(m - 1, b + 1);
                    double nx = -(h[a1, b] - h[a0, b]) / (X[a1] - X[a0]), nz = -(h[a, b1] - h[a, b0]) / (Z[b1] - Z[b0]), l = Math.Sqrt(nx * nx + 1 + nz * nz);
                    Ground.Add(X[a], h[a, b], Z[b], nx / l, 1 / l, nz / l, 1000, Woods(X[a], Z[b]), 0, 0);
                    Ground.V.Add(0); Ground.V.Add(0); Ground.V.Add(0); Ground.V.Add(0);
                }
            for (int a = 0; a + 1 < m; a++) for (int b = 0; b + 1 < m; b++)
                {
                    if (X[a] > x0 - 1 && X[a + 1] < x1 + 1 && Z[b] > z0 - 1 && Z[b + 1] < z1 + 1) continue;
                    int k = first + a * m + b; Ground.Tri(k, k + 1, k + m + 1); Ground.Tri(k, k + m + 1, k + m);
                }
            // the fine land's border hangs down a little, so no gap opens between the two
            for (int side = 0; side < 4; side++)
            {
                int count = side < 2 ? gh : gw, was = -1;
                for (int i = 0; i < count; i++)
                {
                    int a = side == 0 ? 0 : side == 1 ? gw - 1 : i, b = side == 2 ? 0 : side == 3 ? gh - 1 : i, k = a * gh + b, at = Ground.Count; double x = gx + a * cell, z = gz + b * cell, y = land[k];
                    double nx = Own(x - 20, z) - Own(x + 20, z), nz = Own(x, z - 20) - Own(x, z + 20), l = Math.Sqrt(nx * nx + 1600 + nz * nz);
                    for (int e = 0; e < 2; e++) { Ground.Add(x, y - 30 * e, z, nx / l, 40 / l, nz / l, 500, Woods(x, z), 0, 0); Ground.V.Add(0); Ground.V.Add(0); Ground.V.Add(0); Ground.V.Add(0); }
                    if (was >= 0) { Ground.Tri(was, was + 1, at + 1); Ground.Tri(was, at + 1, at); } was = at;
                }
            }
        }
        static double[] Lines(double from, double step, int count, double a, double b)
        {
            var l = new double[count]; for (int i = 0; i < count; i++) l[i] = from + i * step;
            foreach (double v in new[] { a, b }) { int i = (int)Math.Round((v - from) / step); if (i > 0 && i < count - 1) l[i] = v; }
            return l;
        }

        // ---- the road's own strip: apron, verge, road, verge, apron ----------------------------------------------------------
        void RoadMesh()
        {
            int first = Ground.Count; const int C = 11;
            var kl = new double[n]; var kr = new double[n]; var way = DrivenLine();
            if (T.Kerbs) KerbSides(kl, kr);
            for (int i = 0; i < n; i++)
            {
                double inL = bend[i] > 0 ? 0.92 / bend[i] : 1e9, inR = bend[i] < 0 ? -0.92 / bend[i] : 1e9;
                double[] o = { Math.Min(inL, vl[i] + Shoulder + 5), Math.Min(inL, vl[i] + Shoulder - 1), Math.Min(inL, vl[i] + 3), vl[i], wl[i], 0, -wr[i], -vr[i], -Math.Min(inR, vr[i] + 3), -Math.Min(inR, vr[i] + Shoulder - 1), -Math.Min(inR, vr[i] + Shoulder + 5) };
                var px = new double[C]; var py = new double[C]; var pz = new double[C];
                for (int k = 0; k < C; k++)
                {
                    Side(i, o[k], out px[k], out py[k], out pz[k]);
                    if (k == 3 || k == 7) py[k] = R.Rows[i][k == 3 ? 1 : 13] - 0.05;
                    if (k == 2 || k == 8) py[k] = Mix(R.Rows[i][k == 2 ? 1 : 13] - 0.22, Height(px[k], pz[k]), 0.0);
                    if (k == 1 || k == 9) { double g = Height(px[k], pz[k]), at = py[k]; py[k] = Math.Max(at - 4.5, Math.Min(at + 4.5, g + 0.05)); if (Near(px[k], pz[k]) < Shoulder - 4) py[k] = Math.Min(at, g + 1.4); }
                    if (k == 0 || k == 10) py[k] = Math.Min(py[k], Height(px[k], pz[k])) - 1.2;
                }
                for (int k = 0; k < C; k++)
                {
                    // the normal: along the road and across it
                    int a = Math.Max(0, k - 1), b = Math.Min(C - 1, k + 1);
                    if (k == 4) a = 4; if (k == 6) b = 6;
                    double ax = px[a] - px[b], ay = py[a] - py[b], az = pz[a] - pz[b];
                    int e = Before(i), f = After(i);
                    double lx = tx[i], lz = tz[i], ly = (ry[f] - ry[e]) / Math.Max(0.1, Math.Abs(f > e ? Cum[f] - Cum[e] : 8));
                    double nx = ly * az - lz * ay, ny = lz * ax - lx * az, nz = lx * ay - ly * ax, l = Math.Sqrt(nx * nx + ny * ny + nz * nz);
                    if (l < 1e-9) { nx = 0; ny = 1; nz = 0; l = 1; }
                    if (ny < 0) { nx = -nx; ny = -ny; nz = -nz; }
                    double half = o[k] >= 0 ? wl[i] : wr[i];
                    Ground.Add(px[k], py[k], pz[k], nx / l, ny / l, nz / l, o[k], Cum[i], half, Math.Abs(o[k]) < (o[k] >= 0 ? vl[i] : vr[i]) + 2 ? 1 : 1 + Woods(px[k], pz[k]) * (k == 2 || k == 8 ? 0.4 : 1));
                    Ground.V.Add((float)way[i]); Ground.V.Add((float)kl[i]); Ground.V.Add((float)kr[i]); Ground.V.Add((float)Math.Max(0, Math.Abs(o[k]) - (o[k] >= 0 ? vl[i] : vr[i])));
                }
                if (i == 0) continue;
                for (int k = 0; k + 1 < C; k++) { int p = first + (i - 1) * C + k, q = first + i * C + k; Ground.Quad(p, p + 1, q + 1, q); }
            }
        }
        static double Mix(double a, double b, double f) { return a + (b - a) * f; }

        // Where most drive, -1 (right edge) .. 1 (left edge): wide before and after a bend, inside in its middle.
        double[] DrivenLine()
        {
            var o = new double[n]; var v = new double[n];
            for (int i = 0; i < n; i++) v[i] = Math.Max(-1, Math.Min(1, bend[i] * 90));
            foreach (double w in new[] { 26.0, 26.0 })
            {
                int a = 0, b = 0; double sum = 0; int m = R.Closed ? n - 1 : n;
                var c = new double[3 * m + 1]; for (int k = 0; k < 3 * m; k++) { int j = k % m; c[k + 1] = c[k] + v[j]; }
                for (int i = 0; i < m; i++)
                {
                    a = i; b = i; while (i - a < m - 1 && Dist(i, a - 1, m) < w) a--; while (b - i < m - 1 && Dist(b + 1, i, m) < w) b++;
                    if (!R.Closed) { a = Math.Max(0, a); b = Math.Min(m - 1, b); }
                    sum = c[b + 1 + m] - c[a + m]; o[i] = sum / (b - a + 1);
                }
                if (R.Closed) o[n - 1] = o[0];
                Array.Copy(o, v, n);
            }
            for (int i = 0; i < n; i++) { double wide = 0; foreach (double d in new[] { -70.0, -45.0, 45.0, 70.0 }) { double q = v[RowAt(Wrap(Cum[i] + d))]; if (Math.Abs(q) > Math.Abs(wide)) wide = q; } o[i] = Math.Max(-0.6, Math.Min(0.6, v[i] * 0.9 - 0.45 * wide * (1 - Math.Min(1, Math.Abs(v[i]) * 2)))); }
            return o;
        }
        double Dist(int late, int early, int m) { double a = Cum[((late % m) + m) % m] + (late >= m ? Length : late < 0 ? -Length : 0), b = Cum[((early % m) + m) % m] + (early < 0 ? -Length : early >= m ? Length : 0); return a - b; }

        // Kerbs: inside each bend from a little before to a little after, outside where it opens.
        void KerbSides(double[] l, double[] r)
        {
            foreach (var s in R.Segments)
            {
                if (s.Radius == 0 || Math.Abs(s.Radius) > 260) continue;
                double a = Cum[s.Start], b = Cum[Math.Min(n - 1, s.Start + s.Points - 1)], len = b - a, strong = Math.Min(1, 2.2 - Math.Abs(s.Radius) / 160);
                if (len < 12) continue;
                for (int i = 0; i < n; i++)
                {
                    double v = Cum[i];
                    if (v > a - 5 && v < b + 5) { if (s.Radius > 0) l[i] = Math.Max(l[i], strong); else r[i] = Math.Max(r[i], strong); }
                    if ((v > b - 6 && v < b + 26) || (v > a - 26 && v < a + 4)) { if (s.Radius > 0) r[i] = Math.Max(r[i], strong); else l[i] = Math.Max(l[i], strong); }
                }
            }
        }

        // ---- solid things -------------------------------------------------------------------------------------------------------
        // Colours come with their material: 0 dull, 1 metal, 2 shines by itself, 3 a board (a: which, u and v on it).
        static readonly float[] White = Theme.Rgb(0xE9E7E0), Steel = Theme.Rgb(0xA9AEB2), Dark = Theme.Rgb(0x2A2C30), Red = Theme.Rgb(0xC2202A), Concrete = Theme.Rgb(0xB4B1AA), Straw = Theme.Rgb(0xB89A66), Blue = Theme.Rgb(0x274B8C);

        void Face(double[] a, double[] b, double[] c, double[] d, float[] col, double mat)
        {
            double ux = b[0] - a[0], uy = b[1] - a[1], uz = b[2] - a[2], vx = d[0] - a[0], vy = d[1] - a[1], vz = d[2] - a[2];
            double nx = uy * vz - uz * vy, ny = uz * vx - ux * vz, nz = ux * vy - uy * vx, l = Math.Sqrt(nx * nx + ny * ny + nz * nz);
            if (l < 1e-12) return;
            nx /= l; ny /= l; nz /= l;
            int i = Solid.Add(a[0], a[1], a[2], nx, ny, nz, col[0], col[1], col[2], mat);
            Solid.Add(b[0], b[1], b[2], nx, ny, nz, col[0], col[1], col[2], mat); Solid.Add(c[0], c[1], c[2], nx, ny, nz, col[0], col[1], col[2], mat); Solid.Add(d[0], d[1], d[2], nx, ny, nz, col[0], col[1], col[2], mat);
            Solid.Quad(i, i + 1, i + 2, i + 3);
        }
        void Board(double[] a, double[] b, double[] c, double[] d, int which, double u1)     // a lower left ... d upper left, as read from the front
        {
            double ux = b[0] - a[0], uy = b[1] - a[1], uz = b[2] - a[2], vx = d[0] - a[0], vy = d[1] - a[1], vz = d[2] - a[2];
            double nx = uy * vz - uz * vy, ny = uz * vx - ux * vz, nz = ux * vy - uy * vx, l = Math.Sqrt(nx * nx + ny * ny + nz * nz); nx /= l; ny /= l; nz /= l;
            int i = Solid.Add(a[0], a[1], a[2], nx, ny, nz, 0, 1, which, 3);
            Solid.Add(b[0], b[1], b[2], nx, ny, nz, u1, 1, which, 3); Solid.Add(c[0], c[1], c[2], nx, ny, nz, u1, 0, which, 3); Solid.Add(d[0], d[1], d[2], nx, ny, nz, 0, 0, which, 3);
            Solid.Quad(i, i + 1, i + 2, i + 3);
        }
        // A box: middle of its foot, half sizes along (ax, az) and across, its height.
        void Box(double x, double y, double z, double ax, double az, double hl, double hw, double h, float[] col, double mat)
        {
            double px = -az, pz = ax;
            Func<double, double, double, double[]> p = delegate(double l, double w, double u) { return new[] { x + ax * l + px * w, y + u, z + az * l + pz * w }; };
            double[] a = p(-hl, -hw, 0), b = p(hl, -hw, 0), c = p(hl, hw, 0), d = p(-hl, hw, 0), e = p(-hl, -hw, h), f = p(hl, -hw, h), g = p(hl, hw, h), i = p(-hl, hw, h);
            Face(e, i, g, f, col, mat); Face(a, e, f, b, col, mat); Face(c, g, i, d, col, mat); Face(b, f, g, c, col, mat); Face(d, i, e, a, col, mat);
        }
        void Beam(double[] a, double[] b, double r, float[] col, double mat)                    // a square bar from a to b
        {
            double dx = b[0] - a[0], dy = b[1] - a[1], dz = b[2] - a[2], l = Math.Sqrt(dx * dx + dy * dy + dz * dz); if (l < 1e-6) return;
            dx /= l; dy /= l; dz /= l;
            double ux = Math.Abs(dy) > 0.9 ? 1 : 0, uy = Math.Abs(dy) > 0.9 ? 0 : 1, vx = dy * 0 - dz * uy, vy = dz * ux - dx * 0, vz = dx * uy - dy * ux, vl2 = Math.Sqrt(vx * vx + vy * vy + vz * vz);
            vx = vx / vl2 * r; vy = vy / vl2 * r; vz = vz / vl2 * r;
            double wx = dy * vz - dz * vy, wy = dz * vx - dx * vz, wz = dx * vy - dy * vx;
            Func<double[], int, int, double[]> p = delegate(double[] q, int s, int t) { return new[] { q[0] + vx * s + wx * t, q[1] + vy * s + wy * t, q[2] + vz * s + wz * t }; };
            Face(p(a, -1, -1), p(b, -1, -1), p(b, 1, -1), p(a, 1, -1), col, mat); Face(p(a, 1, -1), p(b, 1, -1), p(b, 1, 1), p(a, 1, 1), col, mat);
            Face(p(a, 1, 1), p(b, 1, 1), p(b, -1, 1), p(a, -1, 1), col, mat); Face(p(a, -1, 1), p(b, -1, 1), p(b, -1, -1), p(a, -1, -1), col, mat);
        }

        // The start: gantry over the line, pits on the right, a stand on the left, a low wall between road and pits.
        void Start()
        {
            int i = RowAt(Line); Gantry(i, true); if (Goal > 0) Gantry(RowAt(Goal), false);
            Lamps();
            if (T.Station) { Station(); return; }
            if (T.Tents) { Tents(); return; }
            Pits(i);
        }
        void Gantry(int i, bool lights)
        {
            double ax = tx[i], az = tz[i];
            double hl = wl[i] + 1.6, hr = wr[i] + 1.6, up = 6.2, top = 7.7;
            double[] fl = At(i, hl), fr = At(i, -hr); double foot = Math.Min(fl[1], fr[1]);
            for (int s = 0; s < 2; s++)
            {
                double[] f = s == 0 ? fl : fr;
                for (int q = 0; q < 4; q++)
                {
                    double ox = (q % 2 == 0 ? -0.45 : 0.45), oz = q < 2 ? -0.45 : 0.45, cx = f[0] + ax * ox - az * oz, cz = f[2] + az * ox + ax * oz;
                    Beam(new[] { cx, foot - 0.3, cz }, new[] { cx, foot + top, cz }, 0.06, Steel, 1);
                }
                for (int k = 0; k < 6; k++)
                {
                    double y0 = foot + k * top / 6, y1 = foot + (k + 1) * top / 6, d = k % 2 == 0 ? 0.45 : -0.45;
                    Beam(new[] { f[0] - ax * d - az * 0.45, y0, f[2] - az * d + ax * 0.45 }, new[] { f[0] + ax * d - az * 0.45, y1, f[2] + az * d + ax * 0.45 }, 0.035, Steel, 1);
                    Beam(new[] { f[0] - ax * d + az * 0.45, y0, f[2] - az * d - ax * 0.45 }, new[] { f[0] + ax * d + az * 0.45, y1, f[2] + az * d - ax * 0.45 }, 0.035, Steel, 1);
                }
                Box(f[0], foot - 0.4, f[2], ax, az, 0.8, 0.8, 0.6, Concrete, 0);
            }
            foreach (double d in new[] { -0.45, 0.45 }) foreach (double h in new[] { up, top })
                    Beam(new[] { fl[0] + ax * d, foot + h, fl[2] + az * d }, new[] { fr[0] + ax * d, foot + h, fr[2] + az * d }, 0.06, Steel, 1);
            // the banner, read by those who come towards it (and from behind)
            double w = hl + hr; double[] A = { fl[0] - ax * 0.55, foot + up - 0.1, fl[2] - az * 0.55 }, B = { fr[0] - ax * 0.55, foot + up - 0.1, fr[2] - az * 0.55 };
            Board(A, B, Up(B, 1.7), Up(A, 1.7), 0, 1);
            double[] A2 = { fr[0] + ax * 0.55, foot + up - 0.1, fr[2] + az * 0.55 }, B2 = { fl[0] + ax * 0.55, foot + up - 0.1, fl[2] + az * 0.55 };
            Board(A2, B2, Up(B2, 1.7), Up(A2, 1.7), 0, 1);
            for (int k = 0; lights && k < 5; k++)                         // the start lights
            {
                double[] p = { fl[0] + (fr[0] - fl[0]) * (0.38 + 0.06 * k) - ax * 0.6, foot + up - 0.62, fl[2] + (fr[2] - fl[2]) * (0.38 + 0.06 * k) - az * 0.6 };
                Box(p[0], p[1], p[2], az, -ax, 0.24, 0.1, 0.46, Dark, 0); Box(p[0] - ax * 0.1, p[1] + 0.1, p[2] - az * 0.1, az, -ax, 0.13, 0.04, 0.26, Red, 2);
            }
        }
        void Pits(int i)
        {
            // pits on the right, where the verge is wide
            double from = Line - 96, to = Line + 74;
            for (double s = from; s < to; s += 4)
            {
                int a = RowAt(Wrap(s)), b = RowAt(Wrap(s + 4)); if (b <= a) continue;
                if (vr[a] - wr[a] < 12 || vr[b] - wr[b] < 12) continue;
                Wall(a, b, -(wr[a] + 3.0), -(wr[b] + 3.0), 0.95, 0.25, (int)Math.Round((s - from) / 4) % 6 < 3 ? White : Red);
            }
            double off = wr[i] + Builder.PitVerge + 6.5;
            for (int g = 0; g < 9; g++)
            {
                double s = Line - 84 + g * 16; if (Off(s)) continue; int r = RowAt(Wrap(s));
                if (vr[r] - wr[r] < 12) continue;
                var p = At(r, -off); double bx = tx[r], bz = tz[r], ground = Math.Min(p[1], R.Rows[r][13]) - 0.3;
                Box(p[0], ground, p[2], bx, bz, 8.05, 5.5, 5.2, White, 0);
                Box(p[0], ground + 5.2, p[2], bx, bz, 8.05, 6.4, 0.45, g % 3 == 0 ? Blue : g % 3 == 1 ? White : Red, 0);
                for (int d = -1; d <= 1; d++)                             // the garage doors
                {
                    double ix = p[0] + bx * d * 5.1 + bz * 5.56, iz = p[2] + bz * d * 5.1 - bx * 5.56;
                    Box(ix, ground + 0.1, iz, bx, bz, 2.1, 0.06, 3.5, Dark, 0); Box(ix, ground + 3.7, iz, bx, bz, 2.1, 0.07, 0.5, g % 2 == 0 ? Red : Blue, 0);
                }
                for (int d = -1; d <= 1; d += 2) { double cx = p[0] + bx * d * 7.6 + bz * 9.4, cz = p[2] + bz * d * 7.6 - bx * 9.4; Beam(new[] { cx, ground, cz }, new[] { cx, ground + 5.0, cz }, 0.09, Steel, 1); }
                Box(p[0] + bz * 7.6, ground + 5.0, p[2] - bx * 7.6, bx, bz, 8.05, 2.2, 0.16, White, 0);
                if (g == 4) { Box(p[0], ground + 5.6, p[2], bx, bz, 7.5, 4.6, 3.4, Theme.Rgb(0xD9D6CE), 0); Box(p[0] + bz * 4.65, ground + 6.5, p[2] - bx * 4.65, bx, bz, 7.0, 0.06, 1.7, Theme.Rgb(0x26343E), 1); Box(p[0], ground + 9, p[2], bx, bz, 8, 5.4, 0.35, Red, 0); }
            }
            // the stand on the left with people on it
            for (int g = 0; g < 5; g++)
            {
                double s = Line - 52 + g * 19; if (Off(s)) continue; int r = RowAt(Wrap(s)); if (Math.Abs(bend[r]) > 1e-6) continue;
                var p = At(r, vl[r] + 8); if (Near2(p[0], p[2], r) < 9) continue;
                double bx = tx[r], bz = tz[r], ground = Math.Min(p[1], Height(p[0], p[2]) + 1) - 0.4;
                for (int st = 0; st < 7; st++)
                {
                    double o = st * 0.9; double cx = p[0] + bz * o, cz = p[2] - bx * o;
                    Box(cx, ground, cz, bx, bz, 8.6, 0.45, 0.9 + st * 0.5, st % 2 == 0 ? Concrete : Theme.Rgb(0xA3A19A), 0);
                    for (int q = 0; q < 17; q++)
                    {
                        double h0 = Hash(q + st * 40, g, Seed + 31); if (h0 > 0.72) continue;
                        Person(cx + bx * (q - 8) * 1.0 + bx * (h0 - 0.4) * 0.5, ground + 0.9 + st * 0.5, cz + bz * (q - 8) * 1.0 + bz * (h0 - 0.4) * 0.5, -bz, bx, (int)(h0 * 5000) + q, 0.62);
                    }
                }
                double back = 7 * 0.9; for (int d = -1; d <= 1; d += 2) { double cx = p[0] + bz * back + bx * d * 8, cz = p[2] - bx * back + bz * d * 8; Beam(new[] { cx, ground, cz }, new[] { cx, ground + 8.2, cz }, 0.12, Steel, 1); }
                Box(p[0] + bz * (back / 2 + 0.6), ground + 8, p[2] - bx * (back / 2 + 0.6), bx, bz, 8.9, 4.2, 0.22, g % 2 == 0 ? Red : White, 0);
            }
        }
        // Mount Aso and Alaska: no pits, but a wall of printed cloth along the road, and tents behind it.
        void Tents()
        {
            float[] cloth = Theme.Rgb(0xE4E1D8), stripe = Theme.Rgb(0x3E5C96), red = Theme.Rgb(0xC4443E), blue = Theme.Rgb(0x3C72B4);
            for (double s = Line - 130; s < Line + 110; s += 3)
            {
                int a = RowAt(Wrap(s)), b = RowAt(Wrap(s + 3)); if (b <= a || vr[a] - wr[a] < 12 || vr[b] - wr[b] < 12) continue; int k = (int)Math.Round((s - Line + 130) / 3) % 7; Wall(a, b, -(wr[a] + 3.0), -(wr[b] + 3.0), 1.05, 0.12, k == 2 || k == 4 ? stripe : cloth);
            }
            if (T.Snow > 0) return;
            for (int g = 0; g < 9; g++)
            {
                double s = Line - 70 + g * 13 + (g > 4 ? 14 : 0); if (Off(s)) continue; int r = RowAt(Wrap(s)); if (vr[r] - wr[r] < 12) continue; var p = At(r, -(wr[r] + 9.5)); double y = p[1] - 0.15, ax = tx[r], az = tz[r], h = 3.1; var col = g % 3 == 1 ? blue : red; var q = new double[4][]; var up = new double[4][]; int[] sx = { -1, 1, 1, -1 }, sz = { -1, -1, 1, 1 };
                for (int k = 0; k < 4; k++) { double lx = sx[k] * h, lz = sz[k] * h; q[k] = new[] { p[0] + ax * lx - az * lz, y, p[2] + az * lx + ax * lz }; up[k] = Up(q[k], 2.5); Beam(q[k], up[k], 0.045, White, 1); }
                var top = new[] { p[0], y + 4.1, p[2] }; for (int k = 0; k < 4; k++) { var a = up[k]; var b = up[(k + 1) % 4]; Face(b, a, top, top, col, 1); double fx = b[0] - top[0], fy = b[1] - top[1], fz = b[2] - top[2]; Face(Up(b, -0.32), Up(a, -0.32), a, b, col, 1); }
                Box(p[0], y, p[2], ax, az, 1.6, 0.4, 0.8, White, 0);
            }
        }
        // Groups of spectators behind the fence, a wall of printed cloth in front of some of them.
        void Crowds()
        {
            if (T.Crowd <= 0) return; float[] cloth = Theme.Rgb(0xE4E1D8), blue = Theme.Rgb(0x35548E), red = Theme.Rgb(0xA8322E);
            for (double s = 0; s < Length - 40; s += 40)
                for (int side = -1; side <= 1; side += 2)
                {
                    int k = (int)(s / 40); if (Noise(k / 3.0, side * 3.7, Seed + 35) * 0.6 + 0.4 * Hash(k, side, Seed + 34) < 1 - T.Crowd * 0.9 - 0.2) continue; double d = Math.Abs(s + 20 - Line); if (d < 190 || R.Closed && Length - d < 190) continue;
                    int m = RowAt(s + 20); if (bend[m] * side > 1.0 / 45) continue; var c = At(m, side * ((side > 0 ? vl[m] : vr[m]) + 4)); if (Near2(c[0], c[2], m) < 8) continue;
                    bool banner = Hash(k, side, Seed + 36) < 0.55; var col = k % 3 == 0 ? cloth : k % 3 == 1 ? blue : red;
                    for (double q = s + 2; banner && q < s + 38; q += 4) { int a = RowAt(q), b = RowAt(q + 4); if (b > a) { double ea = side > 0 ? vl[a] : vr[a], eb = side > 0 ? vl[b] : vr[b]; if (side > 0) Wall(b, a, eb + 0.6, ea + 0.6, 0.95, 0.06, (int)((q - s) / 8) % 2 == 0 ? col : cloth); else Wall(a, b, -ea - 0.6, -eb - 0.6, 0.95, 0.06, (int)((q - s) / 8) % 2 == 0 ? col : cloth); } }
                    for (int p = 0; p < 13; p++)
                    {
                        double q = s + 2 + 36 * Hash(p, k, Seed + 37); int i = RowAt(q); double o = side * ((side > 0 ? vl[i] : vr[i]) + 1.2 + 1.7 * Hash(p, k, Seed + 38)); var g = At(i, o); if (Near2(g[0], g[2], i) < 4) continue;
                        Person(g[0], g[1] - 0.16, g[2], -side * tz[i], side * tx[i], p * 7 + k * 13 + (int)(90 * Hash(p, k, Seed + 39)), 0);
                    }
                }
        }
        // Tall lamps on both sides of the start, and people behind the rail.
        void Lamps()
        {
            for (double s = Line - 150; s < Line + 150 && !T.Tents; s += 37)
                for (int side = -1; side <= 1; side += 2)
                {
                    if (Off(s + side * 9)) continue; int r = RowAt(Wrap(s + side * 9)); double o = side * ((side > 0 ? vl[r] : Math.Min(vr[r], wr[r] + 9)) + 1.3); var p = At(r, o); if (Near2(p[0], p[2], r) < 4) continue;
                    double hx = -side * tz[r], hz = side * tx[r]; var top = new[] { p[0], p[1] + 9.2, p[2] }; var arm = new[] { p[0] + hx * 2.1, p[1] + 9.7, p[2] + hz * 2.1 };
                    Beam(new[] { p[0], p[1] - 0.6, p[2] }, top, 0.075, Steel, 1); Beam(top, arm, 0.05, Steel, 1); Box(arm[0] + hx * 0.4, arm[1] - 0.06, arm[2] + hz * 0.4, hx, hz, 0.5, 0.17, 0.16, Dark, 0); Box(arm[0] + hx * 0.4, arm[1] - 0.09, arm[2] + hz * 0.4, hx, hz, 0.36, 0.12, 0.03, Theme.Rgb(0xFFF2D0), 2);
                }
            for (int k = 0; k < 70; k++)
            {
                double s = Line - 120 + 240 * Hash(k, 1, Seed + 33); if (Off(s)) continue; int r = RowAt(Wrap(s)), side = T.Station && k % 3 == 0 ? -1 : 1; double o = side > 0 ? vl[r] + 1.1 + 1.6 * Hash(k, 2, Seed + 33) : -(wr[r] + 12 + 9 * Hash(k, 2, Seed + 33)); if (side < 0 && vr[r] - wr[r] < 12) continue;
                var p = At(r, o); Person(p[0], p[1] - 0.15, p[2], -side * tz[r], side * tx[r], k * 7 + (int)(100 * Hash(k, 3, Seed + 33)), 0);
            }
        }

        // The filling station beside Toscana's start: a striped roof on pillars, pumps, a stone house behind it.
        void Station()
        {
            int r = RowAt(Wrap(Line + 26)); if (vr[r] - wr[r] < 12) return;
            double ax = tx[r], az = tz[r], px = -az, pz = ax; var c = At(r, -(wr[r] + 19)); double g = c[1] - 0.12;          // px, pz: away from the road
            Func<double, double, double, double[]> p = delegate(double along, double away, double up) { return new[] { c[0] + ax * along + px * away, g + up, c[2] + az * along + pz * away }; };
            Action<double, double, double, double, double, double, float[], double> box = delegate(double along, double away, double up, double hl, double hw, double h, float[] col, double m) { var q = p(along, away, up); Box(q[0], q[1], q[2], ax, az, hl, hw, h, col, m); };
            box(0, 0, -0.5, 17, 7.6, 0.62, Theme.Rgb(0xA8A49A), 0);
            foreach (double x in new[] { -10.0, 0.0, 10.0 }) { box(x, 0, 0, 0.35, 0.35, 5.4, Theme.Rgb(0x8E9094), 0); box(x - 2.6, 0, 0.12, 0.45, 0.32, 1.7, x == 0 ? Red : Blue, 0); box(x - 2.6, 0, 1.0, 0.36, 0.34, 0.5, White, 1); box(x, 0, 0.1, 4.2, 0.9, 0.16, Concrete, 0); }
            float[] deep = Theme.Rgb(0x27489A), pale = Theme.Rgb(0xE9E7E0);
            box(0, 0, 5.3, 15.5, 6.6, 0.5, pale, 0); box(0, 0, 5.8, 15.7, 6.8, 0.22, Red, 0); box(0, 0, 6.02, 15.7, 6.8, 0.2, pale, 0); box(0, 0, 6.22, 15.7, 6.8, 1.0, deep, 0); box(0, 0, 6.6, 15.76, 6.86, 0.12, Theme.Rgb(0x5B82C8), 0);
            box(0, 0, 5.24, 13, 0.18, 0.06, Theme.Rgb(0xFFF6E0), 2);
            // a sign on a post by the road
            box(-19, -4, 0, 0.16, 0.16, 7.4, Steel, 1); box(-19, -4, 5.6, 1.2, 0.16, 2.0, deep, 0); box(-19, -4, 5.0, 1.2, 0.17, 0.55, Red, 0);
            House(p(6, 17, 0)[0], p(6, 17, 0)[2], ax, az, 11, 5.2, 6.4, Theme.Rgb(0xB89A72), Theme.Rgb(0x9C5A3E)); House(p(-14, 18, 0)[0], p(-14, 18, 0)[2], -az, ax, 6, 4.4, 3.6, Theme.Rgb(0xC2A680), Theme.Rgb(0xA0583C));
            int cy = Array.IndexOf(T.Trees, Plant.Cypress);
            if (cy >= 0) foreach (double x in new[] { -31.0, -26.0, 21.0, 27.0, 33.0, 39.0, 60.0, 72.0 }) { var q = p(x, x < 0 ? 6 : 9, 0); if (Near(q[0], q[2]) < 3) continue; Trees.Add(new Tree { X = (float)q[0], Y = (float)(Math.Min(g, Height(q[0], q[2]) + 1.2) - 0.2), Z = (float)q[2], Size = (float)(11 + 5 * Hash((int)x, 1, Seed)), Turn = (float)x, Tint = 0.4f, Kind = cy }); lots.Add(new[] { q[0], q[2], 4.0 }); }
        }

        double[] At(int i, double o) { double x, y, z; Side(i, o, out x, out y, out z); if (o > wl[i] || o < -wr[i]) { double v = o > 0 ? R.Rows[i][1] : R.Rows[i][13], e = o > 0 ? wl[i] : wr[i], q = o > 0 ? vl[i] : vr[i]; y = Mix(y, v, Math.Min(1, (Math.Abs(o) - e) / Math.Max(0.5, q - e))); } return new[] { x, y, z }; }
        static double[] Up(double[] a, double h) { return new[] { a[0], a[1] + h, a[2] }; }
        // How near another part of the road is, metres to its centre.
        double Near2(double x, double z, int not)
        {
            double best = 1e9;
            for (int i = 0; i < n; i += 2) { double along = Math.Abs(Cum[i] - Cum[not]); if (R.Closed) along = Math.Min(along, Length - along); if (along < 70) continue; best = Math.Min(best, Hyp(rx[i] - x, rz[i] - z) - Math.Max(vl[i], vr[i])); }
            return best;
        }
        void Wall(int a, int b, double oa, double ob, double h, double thick, float[] col)
        {
            double[] p = At(a, oa), q = At(b, ob), p2 = At(a, oa - thick), q2 = At(b, ob - thick); p[1] -= 0.3; q[1] -= 0.3; p2[1] -= 0.3; q2[1] -= 0.3; h += 0.3;
            Face(p, Up(p, h), Up(q, h), q, col, 0); Face(Up(p, h), Up(p2, h), Up(q2, h), Up(q, h), White, 0); Face(q2, Up(q2, h), Up(p2, h), p2, col, 0);
        }
        void Person(double x, double y, double z, double fx, double fz, int seed, double sitting)
        {
            uint[] shirts = { 0xC83A32, 0x2F5FA0, 0xE8E4DA, 0xE0B23C, 0x3F7A4A, 0x26282C, 0x8C4A86, 0xD87A34, 0x9AB8C8 };
            var shirt = Theme.Rgb(shirts[seed % shirts.Length]); var legs = Theme.Rgb(seed % 3 == 0 ? 0x2C3A54u : seed % 3 == 1 ? 0x3A3A3Cu : 0x8A7A60u);
            var skin = Theme.Rgb(seed % 4 == 0 ? 0x8A5A3Cu : 0xD8A888u); var hair = Theme.Rgb(seed % 5 == 0 ? 0xB08A50u : 0x2C2420u);
            double h = sitting > 0 ? 0.42 : 0.84, sx = -fz, sz = fx, tall = 0.94 + 0.12 * ((seed * 37 % 100) / 100.0); h *= tall;
            if (sitting > 0) { Box(x, y, z, fx, fz, 0.22, 0.17, h, legs, 0); }
            else for (int q = -1; q <= 1; q += 2) Box(x + sx * 0.09 * q, y, z + sz * 0.09 * q, fx, fz, 0.075, 0.065, h, legs, 0);
            Box(x, y + h, z, fx, fz, 0.1, 0.16, 0.52 * tall, shirt, 0);
            if (sitting > 0) { Box(x, y + h + 0.6, z, fx, fz, 0.09, 0.085, 0.24, seed % 3 == 0 ? hair : skin, 0); return; }
            for (int q = -1; q <= 1; q += 2) { double ox = x + sx * 0.215 * q, oz = z + sz * 0.215 * q; bool up = (seed + q) % 7 == 0; Box(ox + (up ? fx * 0.2 : 0), y + h - (up ? -0.22 : 0.1), oz + (up ? fz * 0.2 : 0), fx, fz, up ? 0.22 : 0.05, 0.045, up ? 0.1 : 0.58, (seed + q) % 2 == 0 ? shirt : skin, 0); }
            Box(x, y + h + 0.52 * tall, z, fx, fz, 0.045, 0.045, 0.08, skin, 0); Box(x, y + h + 0.58 * tall, z, fx, fz, 0.085, 0.072, 0.2, skin, 0); Box(x - fx * 0.02, y + h + 0.58 * tall + 0.13, z - fz * 0.02, fx, fz, 0.095, 0.085, 0.1, seed % 6 == 1 ? shirt : hair, 0);
        }

        // What stands along the road: a steel rail outside bends, along the start and on stretches in between (Toscana, Liege); a wooden fence
        // (Mount Aso); a net on thin posts (Alaska); a high barrier with a fence of wire behind it in places (the Eifel, Tokyo).
        void Rails(bool all)
        {
            for (int side = 1; side >= -1; side -= 2)
            {
                bool was = false; double post = -100, wire = -100; int from = -1; double[] last = null, wired = null;
                for (int i = 0; i < n; i++)
                {
                    double s = Cum[i], d = Math.Abs(s - Line); if (R.Closed) d = Math.Min(d, Length - d);
                    double edge = side > 0 ? vl[i] : vr[i], w = side > 0 ? wl[i] : wr[i];
                    bool wide = edge - w > 6;
                    bool on = d < 170 ? !(wide && side < 0) : T.Rails >= 1 || Need(i, side) || Hash((int)(s / 70), side, Seed + 21) < T.Rails * 0.75;
                    if (bend[i] * side > (T.Rails >= 1 ? 1.0 / 26 : 1.0 / 60)) on = on && Need(i, side);
                    if (wide && side < 0) on = false;
                    if (T.Rails >= 1 && on) { var c = At(i, side * edge); if (Near2(c[0], c[2], i) < 0.5) on = false; }          // the road comes back here
                    if (on)
                    {
                        bool join = was && from >= 0;
                        if (T.Fence == Theme.Steel || T.Fence == Theme.High)
                        {
                            bool high = T.Fence == Theme.High; if (join) for (int k = 0; k < (high ? 3 : 1); k++) Rail(from, i, side, k * 0.34, high ? side > 0 ? Worn : Tan : Steel);
                            if (s - post >= 3.9 && all) { post = s; var p = At(i, side * (edge + 0.42)); Box(p[0], p[1] - 0.5, p[2], tx[i], tz[i], 0.05, 0.08, high ? 1.92 : 1.18, high ? Worn : Steel, high ? 0 : 1); }
                            if (high && all && (Need(i, side) || Hash((int)(s / 150), side, Seed + 22) < 0.4))
                            {
                                if (s - wire >= 5.6) { var f = At(i, side * (edge + 1.5)); double lx = side * tz[i], lz = -side * tx[i]; var a = new[] { f[0], f[1] - 0.4, f[2] }; var b = Up(f, 2.9); var c = new[] { f[0] + lx * 0.75, f[1] + 3.45, f[2] + lz * 0.75 }; Beam(a, b, 0.055, Pole, 1); Beam(b, c, 0.045, Pole, 1); if (wired != null && s - wire < 14) foreach (double h in new[] { 1.5, 2.2, 2.9 }) Beam(Up(wired, h), Up(f, h), 0.009, Pole, 1); wired = f; wire = s; }
                            }
                        }
                        else
                        {
                            double gap = T.Fence == Theme.Wood ? 2.3 : 5.5;
                            if (s - post >= gap)
                            {
                                var p = At(i, side * (edge + 0.25)); bool next = join && last != null && s - post < gap + 8;
                                if (T.Fence == Theme.Wood)
                                {
                                    int parts = next ? Math.Max(1, (int)Math.Round((s - post) / 2.4)) : 1; if (all) for (int k = next ? 1 : parts; k <= parts; k++) { double f = k / (double)parts; var q = next ? new[] { last[0] + (p[0] - last[0]) * f, last[1] + (p[1] - last[1]) * f, last[2] + (p[2] - last[2]) * f } : p; Box(q[0], q[1] - 0.4, q[2], tx[i], tz[i], 0.055, 0.055, 1.52 + 0.08 * Hash(i, k, Seed + 23), Bark, 0); }
                                    if (next) { Beam(Up(last, 0.52), Up(p, 0.52), 0.036, Bark, 0); Beam(Up(last, 0.93), Up(p, 0.93), 0.036, Bark, 0); }
                                }
                                else
                                {
                                    Beam(new[] { p[0], p[1] - 0.4, p[2] }, Up(p, 1.45), 0.028, Dark, 0); if ((int)(s / 5.5) % 4 == 0) Box(p[0], p[1] + 1.45, p[2], tx[i], tz[i], 0.05, 0.05, 0.1, Theme.Rgb(0xFFE9A8), 2);
                                    if (next) { Face(Up(last, 0.98), Up(p, 0.98), Up(p, 1.12), Up(last, 1.12), Orange, 1); if (all) for (int k = 1; k < 5; k++) Beam(Up(last, k * 0.21), Up(p, k * 0.21), 0.007, Orange, 0); }
                                }
                                last = p; post = s;
                            }
                        }
                        if (!was || s - Cum[from] > 0.1) from = i;
                    }
                    else { last = null; wired = null; }
                    was = on;
                }
            }
        }
        static readonly float[] Bark = Theme.Rgb(0x3E342A), Orange = Theme.Rgb(0xC87A22), Pole = Theme.Rgb(0x55595E), Worn = Theme.Rgb(0x5C5D5E), Tan = Theme.Rgb(0x857356);
        bool Need(int i, int side)                     // the outside of a bend, some way before and after too
        {
            double s = Cum[i];
            for (int k = -12; k <= 12; k += 4) { double b = bend[RowAt(Wrap(s + k * 2.0))]; if (b * side < -1.0 / 240) return true; }
            return false;
        }
        static readonly double[] beamH = { 0.42, 0.50, 0.57, 0.64, 0.72 }, beamO = { 0.30, 0.38, 0.31, 0.38, 0.30 };
        void Rail(int a, int b, int side, double up, float[] col)
        {
            double ea = side > 0 ? vl[a] : vr[a], eb = side > 0 ? vl[b] : vr[b]; int first = Solid.Count;
            var pa = At(a, side * ea); var pb = At(b, side * eb);
            for (int q = 0; q < 2; q++)
            {
                int i = q == 0 ? a : b; double e = q == 0 ? ea : eb; double y0 = q == 0 ? pa[1] : pb[1];
                for (int k = 0; k < 5; k++)
                {
                    double x, y, z; Side(i, side * (e + beamO[k]), out x, out y, out z);
                    double u = k == 0 ? beamO[1] - beamO[0] : k == 4 ? beamO[4] - beamO[3] : beamO[k + 1] - beamO[k - 1], v = k == 0 || k == 4 ? 0.08 : 0.15, l = Math.Sqrt(u * u + v * v);
                    // towards the road, tilted by the profile
                    double ox = -side * tz[i] * v / l, oz = side * tx[i] * v / l;
                    Solid.Add(x, y0 + beamH[k] + up, z, ox, u / l, oz, col[0], col[1], col[2], 1);
                }
            }
            for (int k = 0; k < 4; k++) if (side > 0) Solid.Quad(first + k, first + k + 5, first + k + 6, first + k + 1); else Solid.Quad(first + k, first + k + 1, first + k + 6, first + k + 5);
        }

        // Sharp bends: bales or tyres outside, arrows, boards counting down to them. And boards along the straights.
        void Bends()
        {
            double freeBoard = 0;
            foreach (var sg in R.Segments)
            {
                int a = sg.Start, b = Math.Min(n - 1, sg.Start + sg.Points - 1); double len = Cum[b] - Cum[a], r = Math.Abs(sg.Radius);
                if (sg.Radius == 0)
                {
                    if (len < 140 || Cum[a] < freeBoard) continue;
                    int side = Hash(a, 3, Seed) < 0.5 ? 1 : -1;
                    for (double s = Cum[a] + 60; s < Cum[b] - 40; s += 34)
                    {
                        double d = Math.Abs(s - Line); if (d < 190 || R.Closed && Length - d < 190) continue;
                        if (Hash((int)s, 4, Seed) > 0.34) continue;
                        int i = RowAt(s); var p = At(i, side * ((side > 0 ? vl[i] : vr[i]) + 1.3)); p[1] -= 0.1;
                        double hx = tx[i], hz = tz[i]; int w = 1 + (int)(Hash((int)s, 5, Seed) * 6);
                        double[] l = { p[0] - hx * 3 * side, p[1] + 0.1, p[2] - hz * 3 * side }, q = { p[0] + hx * 3 * side, p[1] + 0.1, p[2] + hz * 3 * side };
                        // read from the road: on the left side it runs with the way, on the right against it
                        Board(l, q, Up(q, 1.0), Up(l, 1.0), w, 1); Board(q, l, Up(l, 1.0), Up(q, 1.0), 7, 1);
                    }
                    continue;
                }
                double turn = len / r;
                if (r > 110 || turn < 0.6) continue;
                int o = sg.Radius > 0 ? -1 : 1;              // the outside
                if (T.Bales || T.Kerbs)
                    for (double s = Cum[a] + 2; s < Cum[b] + 14; s += T.Bales ? 1.35 : 0.72)
                    {
                        int i = RowAt(Wrap(s)); double e = o > 0 ? vl[i] : vr[i]; double x, y, z, dx, dy, dz, k; On(s, o * (e - 0.35), out x, out y, out z, out dx, out dy, out dz, out k);
                        if (bend[i] * sg.Radius < 0) continue;
                        y = At(i, o * (e - 0.35))[1];
                        double j = Hash((int)(s * 3), 6, Seed);
                        if (T.Bales) { Box(x, y - 0.1, z, dx, dz, 0.62, 0.28, 0.58 + j * 0.05, new[] { Straw[0] * (float)(0.85 + 0.3 * j), Straw[1] * (float)(0.85 + 0.3 * j), Straw[2] * (float)(0.8 + 0.3 * j) }, 0); if (j < 0.55) Box(x, y + 0.5, z, dx, dz, 0.62, 0.27, 0.5, Straw, 0); }
                        else for (int h = 0; h < 3; h++) Box(x, y - 0.05 + h * 0.3, z, dx, dz, 0.33, 0.33, 0.27, (int)(s / 4.4) % 2 == 0 ? (h == 1 ? White : Dark) : (h == 1 ? Red : Dark), 0);
                    }
                // arrows facing those who arrive
                for (int k = 0; k < 3; k++)
                {
                    double s = Cum[a] + len * (0.28 + 0.2 * k); int i = RowAt(Wrap(s)); double e = (o > 0 ? vl[i] : vr[i]) + 1.5; var p = At(i, o * e);
                    double fx = tx[RowAt(Cum[a])], fz = tz[RowAt(Cum[a])]; double lx = fz, lz = -fx;                        // left of the way in
                    double[] l = { p[0] + lx * 0.95, p[1] + 0.7, p[2] + lz * 0.95 }, q = { p[0] - lx * 0.95, p[1] + 0.7, p[2] - lz * 0.95 };
                    Board(l, q, Up(q, 1.0), Up(l, 1.0), sg.Radius > 0 ? 8 : 9, 1); Board(q, l, Up(l, 1.0), Up(q, 1.0), 7, 1);
                    for (int d = -1; d <= 1; d += 2) Beam(new[] { p[0] + lx * 0.7 * d, p[1] - 0.4, p[2] + lz * 0.7 * d }, new[] { p[0] + lx * 0.7 * d, p[1] + 0.8, p[2] + lz * 0.7 * d }, 0.04, Steel, 1);
                }
                // 150, 100, 50 before it, when the road before it is straight for long enough
                for (int k = 0; k < 3; k++)
                {
                    double s = Cum[a] - 50 * (k + 1); if (s < 0) continue; int i = RowAt(s); if (bend[i] != 0 || Math.Abs(s - Line) < 60) break;
                    double e = (o > 0 ? vl[i] : vr[i]) - 0.6; if (e - (o > 0 ? wl[i] : wr[i]) > 8) continue; var p = At(i, o * e); double lx = tz[i], lz = -tx[i];
                    double[] l = { p[0] + lx * 0.45, p[1] + 0.7, p[2] + lz * 0.45 }, q = { p[0] - lx * 0.45, p[1] + 0.7, p[2] - lz * 0.45 };
                    Board(l, q, Up(q, 0.9), Up(l, 0.9), 10 + k, 1); Board(q, l, Up(l, 0.9), Up(q, 0.9), 7, 1);
                    Beam(new[] { p[0], p[1] - 0.3, p[2] }, new[] { p[0], p[1] + 0.75, p[2] }, 0.04, Steel, 1);
                }
                freeBoard = Cum[b] + 30;
            }
        }

        void Houses()
        {
            var stone = new[] { 0xC2B49Au, 0xB8A488u, 0xD6CCB8u, 0xCFC0A0u }; var roof = T.Snow > 0 ? new[] { 0xE8EEF4u, 0xDCE4EAu } : T.Code == "toscana" ? new[] { 0xA0583Cu, 0x8E5038u, 0xB06A48u } : new[] { 0x5A4A44u, 0x7A4438u, 0x4A4C54u };
            // a place of its own in every square of the land, so houses stay where they are when the road moves
            for (int ha = (int)Math.Floor(bx0 / 210) - 1; ha <= bx1 / 210 + 1; ha++) for (int hb = (int)Math.Floor(bz0 / 210) - 1; hb <= bz1 / 210 + 1; hb++)
            {
                int k = (int)(Hash(ha, hb, Seed + 40) * 1e6); if (k % 100 > T.Houses * 4) continue;
                double x = (ha + Hash(k, 1, Seed + 41)) * 210, z = (hb + Hash(k, 2, Seed + 41)) * 210, d = Near(x, z);
                if (d < 24 || d > 260) continue;
                double a = Hash(k, 3, Seed + 41) * 6.283, ax = Math.Cos(a), az = Math.Sin(a), l = 6 + 5 * Hash(k, 4, Seed + 41), w = 4 + 1.6 * Hash(k, 5, Seed + 41), h = 3.4 + 2.8 * Hash(k, 6, Seed + 41);
                House(x, z, ax, az, l, w, h, Theme.Rgb(stone[k % stone.Length]), Theme.Rgb(roof[k % roof.Length]));
                if (Hash(k, 7, Seed + 41) < 0.6) House(x + ax * (l * 0.4) - az * (w + 7), z + az * (l * 0.4) + ax * (w + 7), -az, ax, 5, 3.4, 3, Theme.Rgb(stone[(k + 1) % stone.Length]), Theme.Rgb(roof[k % roof.Length]));
            }
            if (!T.Sea) return;
            // the city across the water
            for (int k = 0; k < 520; k++)
            {
                double a = k / 520.0 * 6.283, r = Shore + 230 + 1300 * Hash(k, 8, Seed), h = 40 + 190 * Math.Pow(Hash(k, 9, Seed), 2.4), w = 16 + 26 * Hash(k, 10, Seed); double g = 0.42 + 0.3 * Hash(k, 11, Seed);
                Box(Middle[0] + r * Math.Cos(a), level - 8, Middle[2] + r * Math.Sin(a), Math.Cos(a), Math.Sin(a), w * 0.7, w, h, new[] { (float)(g * 0.55), (float)(g * 0.6), (float)(g * 0.68) }, 0);
            }
        }
        void House(double x, double z, double ax, double az, double l, double w, double h, float[] wall, float[] roof)
        {
            lots.Add(new[] { x, z, l + 5 });
            double y = Math.Min(Math.Min(Height(x + ax * l, z + az * l), Height(x - ax * l, z - az * l)), Height(x, z)) - 0.4; h += 0.6;
            Box(x, y, z, ax, az, l, w, h, wall, 0);
            double px = -az, pz = ax, up = w * 0.62, eave = 0.5;
            Func<double, double, double, double[]> p = delegate(double a, double b, double u) { return new[] { x + ax * a + px * b, y + u, z + az * a + pz * b }; };
            double e = l + eave, f = w + eave, low = h - eave * 0.62;
            Face(p(-e, f, low), p(e, f, low), p(e, 0, h + up), p(-e, 0, h + up), roof, 0); Face(p(e, -f, low), p(-e, -f, low), p(-e, 0, h + up), p(e, 0, h + up), roof, 0);
            Face(p(l, -w, h), p(l, 0, h + up - 0.1), p(l, w, h), p(l, 0, h), wall, 0); Face(p(-l, w, h), p(-l, 0, h + up - 0.1), p(-l, -w, h), p(-l, 0, h), wall, 0);
            var dark = Theme.Rgb(0x2C3034); var shutter = Theme.Rgb(0x5A6A48);
            for (int s = -1; s <= 1; s += 2)
                for (double a = -l + 1.6; a < l - 1; a += 2.6)
                    for (double u = 1.4; u < h - 1.4; u += 2.7)
                    {
                        double cx = x + ax * a + px * s * (w + 0.03), cz = z + az * a + pz * s * (w + 0.03);
                        Box(cx, y + u, cz, ax, az, 0.42, 0.04, 1.15, dark, 1); Box(cx + ax * 0.62, y + u, cz + az * 0.62, ax, az, 0.17, 0.06, 1.15, shutter, 0); Box(cx - ax * 0.62, y + u, cz - az * 0.62, ax, az, 0.17, 0.06, 1.15, shutter, 0);
                    }
            Box(x + ax * l * 0.5 + px * w * 0.3, y + h, z + az * l * 0.5 + pz * w * 0.3, ax, az, 0.4, 0.4, up + 0.5, wall, 0);
        }

        // ---- trees and grass ------------------------------------------------------------------------------------------------------
        void Wood()
        {
            double reach = 520, step = 7.5, wish = Math.Sqrt((bx1 - bx0 + 2 * reach) * (bz1 - bz0 + 2 * reach) / 90000); while (step < wish) step *= 1.35;
            int a0 = (int)Math.Floor((bx0 - reach) / step), b0 = (int)Math.Floor((bz0 - reach) / step), a1 = (int)((bx1 + reach) / step), b1 = (int)((bz1 + reach) / step);
            for (int a = a0; a < a1; a++)
                for (int b = b0; b < b1; b++)
                {
                    double x = (a + Hash(a, b, Seed + 51)) * step, z = (b + Hash(a, b, Seed + 52)) * step, d = Near(x, z), dice = Hash(a, b, Seed + 53);
                    if (d < 6.5) continue;
                    double wood = Woods(x, z), want = wood * (d < 120 ? 0.92 : 0.8) + T.Lone * (1 + 1.6 * Smooth(90, 12, d));
                    want *= 1 - 0.55 * Smooth(180, 520, d);
                    if (dice >= want) continue;
                    // which: patches of the same kind; lone trees and bushes near the road
                    double pick = Hash(a, b, Seed + 54) * 0.55 + Noise(x / 120, z / 120, Seed + 55) * 0.45, sum = 0; int kind = 0;
                    pick = Math.Max(0, Math.Min(0.999, (pick - 0.5) * 1.5 + 0.5));
                    for (int k = 0; k < T.Share.Length; k++) { sum += T.Share[k]; if (pick <= sum) { kind = k; break; } kind = k; }
                    var p = T.Trees[kind];
                    if (d < 6 + p.Width * 0.3) continue;
                    double y = Height(x, z);
                    if (T.Sea && y < SeaLevel + 1) continue;
                    double h0 = Height(x + 4, z), h1 = Height(x, z + 4); if (Math.Abs(h0 - y) + Math.Abs(h1 - y) > 5) continue;
                    if (Built(x, z)) continue;
                    Trees.Add(new Tree { X = (float)x, Y = (float)(y - 0.25), Z = (float)z, Size = (float)(p.Height * (0.68 + 0.6 * Hash(a, b, Seed + 56))), Turn = (float)(Hash(a, b, Seed + 57) * 6.283), Tint = (float)Hash(a, b, Seed + 58), Kind = kind });
                }
            // rows of cypresses along a field's edge
            int cy = Array.IndexOf(T.Trees, Plant.Cypress);
            if (cy >= 0) for (int ca = (int)Math.Floor(bx0 / 320); ca <= bx1 / 320; ca++) for (int cb = (int)Math.Floor(bz0 / 320); cb <= bz1 / 320; cb++)
                {
                    int k = (int)(Hash(ca, cb, Seed + 60) * 1e6); if (k % 3 == 0) continue;
                    double x = (ca + Hash(k, 1, Seed + 61)) * 320, z = (cb + Hash(k, 2, Seed + 61)) * 320, a = Hash(k, 3, Seed + 61) * 6.283; if (Woods(x, z) > 0.3) continue;
                    for (int q = 0; q < 9; q++) { double tx0 = x + Math.Cos(a) * q * 7, tz0 = z + Math.Sin(a) * q * 7; if (Near(tx0, tz0) < 9) continue; Trees.Add(new Tree { X = (float)tx0, Y = (float)(Height(tx0, tz0) - 0.2), Z = (float)tz0, Size = (float)(12 + 5 * Hash(k, q, Seed + 62)), Turn = q, Tint = (float)Hash(k, q, Seed + 63), Kind = cy }); }
                }
        }
        readonly List<double[]> lots = new List<double[]>();                 // where houses stand: no trees there
        bool Built(double x, double z) { foreach (var q in lots) if (Hyp(q[0] - x, q[1] - z) < q[2]) return true; return false; }

        void Grass()
        {
            if (T.Tufts <= 0) return;
            var l = new List<float>();
            for (double s = 0; s < Length; s += 24)
            {
                TuftFrom.Add(l.Count / 8); int m = RowAt(s + 12 < Length ? s + 12 : s); TuftAt.Add(new[] { (float)rx[m], (float)ry[m], (float)rz[m] });
                int count = (int)(620 * T.Tufts);
                for (int k = 0; k < count; k++)
                {
                    double q = s + 24 * Hash(k, (int)s, Seed + 71); if (q >= Length) continue;
                    int i = RowAt(q), side = (k & 1) == 0 ? 1 : -1; double e = (side > 0 ? vl[i] : vr[i]), w = side > 0 ? wl[i] : wr[i], u = Hash(k, (int)s, Seed + 72);
                    double o = Math.Min(e - w, 3) * -0.25 + 15 * Math.Pow(u, 1.7); if (o < 0 && Hash(k, 1, Seed) < 0.6) continue;
                    if (bend[i] * side > 0 && e + o > 0.9 / Math.Abs(bend[i])) continue;
                    double x, y, z; Side(i, side * (e + o), out x, out y, out z); double on = q - Cum[i]; x += tx[i] * on; z += tz[i] * on;
                    double g = Height(x, z), v = o < 0 ? R.Rows[i][side > 0 ? 1 : 13] : o < 3 ? Mix(R.Rows[i][side > 0 ? 1 : 13], R.Rows[i][side > 0 ? 1 : 13] - 0.22, o / 3) : 0;
                    if (o >= 3) { double a0 = R.Rows[i][side > 0 ? 1 : 13] - 0.22, g1; double x1, y1, z1; Side(i, side * (e + Shoulder - 1), out x1, out y1, out z1); g1 = Near(x1, z1) < Shoulder - 4 ? Math.Min(y1, Height(x1, z1) + 1.4) : Math.Max(y1 - 4.5, Math.Min(y1 + 4.5, Height(x1, z1) + 0.05)); v = o < Shoulder - 1 ? Mix(a0, g1, (o - 3) / (Shoulder - 4)) : Math.Max(g, g1 - 0.4); }
                    l.Add((float)x); l.Add((float)(v - 0.03)); l.Add((float)z); l.Add((float)((0.2 + 0.42 * Hash(k, (int)s, Seed + 73)) * (o < 1 ? 0.5 : 1) * T.Long));
                    l.Add((float)(Hash(k, (int)s, Seed + 74) * 6.283)); l.Add((float)Hash(k, (int)s, Seed + 75)); l.Add((float)Noise(x / 9, z / 9, Seed + 76)); l.Add(0);
                }
            }
            TuftFrom.Add(l.Count / 8);
            Tufts = l.ToArray();
        }
    }
}
