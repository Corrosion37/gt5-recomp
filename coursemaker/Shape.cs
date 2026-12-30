// GT5 Course Maker: the track as it is edited. A Shape is a chain of corner points, each with the radius its bend
// should have, plus the heights and the road's width along the lap. The road itself follows from it: straights
// between the points, an arc at each point, which is also how the game stores the roads it makes.
//
// Fit() moves whatever can't be built to the nearest thing that can: bends no tighter than MinRadius, a straight long
// enough for the start and pits, parts of the road that don't touch or cross. A Shape is never changed once it is
// shown: each edit works on a copy, so Undo can keep the old ones.
//
// Map metres: X to the east, Y to the north (the game's z is -Y). s runs along the lap from row 0, where the scenery's
// start unit begins (Units.cs).
using System;
using System.Collections.Generic;

namespace Gt5CourseMaker
{
    class Node
    {
        public int Id;
        public double X, Y, R, Bank;             // R: the radius asked for; Bank: how far the bend leans in, in degrees
        public Node Copy() { return (Node)MemberwiseClone(); }
    }

    // One straight or one bend of the built lap.
    class Part
    {
        public bool Arc;
        public int Id;                            // a bend's corner point
        public double S0, S1, R, Turn, Bank;      // Turn: radians, + to the left
        public double Ax, Ay, Bx, By, Cx, Cy, A0; // from A to B; a bend's centre C and its angle at A
        public double Len { get { return S1 - S0; } }
    }

    class Shape
    {
        public const double MinRadius = 20, MaxRadius = 1500, Between = 8;            // metres; Between: straight left between two bends
        public const double LineMin = 250, LineGood = 299, AfterLine = 155;   // straight before and after the start line
        public const double StartRoom = LineMin + AfterLine;
        public const double MinLength = 1500, MaxLength = 12000;
        public const double MinWidth = 9, MaxWidth = 20, StartWidth = 15.3;
        public const double MaxGrade = 0.12, StartGrade = 0.03, MaxBank = 12;
        public const double Apart = 14;           // grass between two parts of the road, verges included
        public const double Step = 10;            // the heights and widths are kept about this far apart

        public List<Node> Nodes = new List<Node>();
        public bool Closed = true;
        public int StartNode = -1;                // the straight behind this corner holds the start line
        public double LineAt = -1;                // the line's place on that straight; -1: as early as it can be
        public double[] H = new double[0], W = new double[0];   // along the lap, evenly spaced, from row 0
        public int NextId = 1;
        public ulong Place = 0x2900000101;        // the scenery: its start unit says how far before the line row 0 lies
        public List<RoadZone> Zones;              // a game track's own scenery zones, taken along; null: made new
        public List<float> Bounds;
        // On the scenery's own land (Land.cs): H is metres above what the land asks for, Steep the steepest the road may get there.
        public bool Lies, Real; public double Steep = 0.18, Small = 1; public int Seat;      // Real: the heights are a real circuit's; Small: made that much smaller to fit the scenery
        public const int Drawn = 1, There = 2;                                                  // Seat: 0 anywhere, where it was drawn, or where it is

        public Shape Copy()
        {
            var c = (Shape)MemberwiseClone();
            c.Nodes = new List<Node>(Nodes.Count);
            foreach (var n in Nodes) c.Nodes.Add(n.Copy());
            return c;
        }

        public Node Add(double x, double y, double r) { var n = new Node { Id = NextId++, X = x, Y = y, R = r }; Nodes.Add(n); return n; }
        public Node Insert(int at, double x, double y, double r) { var n = new Node { Id = NextId++, X = x, Y = y, R = r }; Nodes.Insert(at, n); return n; }
        public int IndexOf(int id) { for (int i = 0; i < Nodes.Count; i++) if (Nodes[i].Id == id) return i; return -1; }
        public Node Find(int id) { int i = IndexOf(id); return i < 0 ? null : Nodes[i]; }
        public int Next(int i) { return i + 1 < Nodes.Count ? i + 1 : Closed ? 0 : -1; }
        public int Prev(int i) { return i > 0 ? i - 1 : Closed ? Nodes.Count - 1 : -1; }

        // The turn at corner i: + to the left; 0 at an open road's ends.
        public double Turn(int i)
        {
            int p = Prev(i), n = Next(i);
            if (p < 0 || n < 0) return 0;
            double ax = Nodes[i].X - Nodes[p].X, ay = Nodes[i].Y - Nodes[p].Y, bx = Nodes[n].X - Nodes[i].X, by = Nodes[n].Y - Nodes[i].Y;
            return Math.Atan2(ax * by - ay * bx, ax * bx + ay * by);
        }
        // The tightest a bend may be: MinRadius, and never so short that it is no bend at all.
        public static double Tightest(double turn) { turn = Math.Abs(turn); return turn > 0.3 ? MinRadius : Math.Min(400, 6 / Math.Max(1e-3, turn)); }
        public static double Dist(Node a, Node b) { return Math.Sqrt((a.X - b.X) * (a.X - b.X) + (a.Y - b.Y) * (a.Y - b.Y)); }

        public static double Sample(double[] v, double s, double length, bool closed, double none)
        {
            int n = v.Length;
            if (n == 0) return none;
            if (n == 1) return v[0];
            double u = closed ? s / length * n : s / length * (n - 1);
            if (closed) { u %= n; if (u < 0) u += n; } else u = Math.Max(0, Math.Min(n - 1, u));
            int i = (int)Math.Floor(u), j = i + 1;
            double f = u - i;
            if (closed) { i %= n; j %= n; } else j = Math.Min(n - 1, j);
            return v[i] + (v[j] - v[i]) * f;
        }

        // ---- making it buildable -----------------------------------------------------------------------------------
        // held: the corner under the mouse stays where it is. Null when no road can be made of it.
        public Shape Fit(int held)
        {
            var s = Copy();
            if (s.Nodes.Count < (Closed ? 3 : 2)) return null;
            foreach (var n in s.Nodes) { if (double.IsNaN(n.X + n.Y + n.R)) return null; n.R = Math.Max(MinRadius, Math.Min(MaxRadius, n.R)); n.Bank = Math.Max(0, Math.Min(MaxBank, n.Bank)); }
            if (!s.Closed || s.IndexOf(s.StartNode) < 0) s.PickStart();
            Lap lap = null;
            for (int round = 0; round < 90; round++)
            {
                bool changed = s.Tidy(held);
                double moved = s.Room(held);
                if (changed || moved > 0.05) { if (s.Nodes.Count < (Closed ? 3 : 2)) return null; continue; }
                lap = new Lap(s);
                if (round % 2 == 0 && s.Closed && lap.Length < MinLength - 1) { double f = Math.Min(1.2, (MinLength + 20) / Math.Max(1, lap.Length)); s.ScaleBy(f); continue; }
                if (lap.Length > MaxLength + 1) { s.ScaleBy((MaxLength - 20) / lap.Length); continue; }
                double pushed = s.Spread(lap, held, round > 45 ? 1.35 : 1.0);
                if (pushed < 0) return null;
                if (pushed <= 0.05) break;
                lap = null;
            }
            if (lap == null) lap = new Lap(s);
            return s.Good(lap) ? s : null;
        }

        void ScaleBy(double f)
        {
            double cx = 0, cy = 0;
            foreach (var n in Nodes) { cx += n.X; cy += n.Y; }
            cx /= Nodes.Count; cy /= Nodes.Count;
            foreach (var n in Nodes) { n.X = cx + (n.X - cx) * f; n.Y = cy + (n.Y - cy) * f; n.R = Math.Max(MinRadius, Math.Min(MaxRadius, n.R * f)); }
        }

        // The longest straight takes the start.
        public void PickStart()
        {
            double best = -1;
            if (!Closed) { StartNode = Nodes[0].Id; return; }
            StartNode = Nodes[0].Id;
            var lap = new Lap(this, false);
            foreach (var p in lap.Parts)
                if (!p.Arc && p.Len > best) { best = p.Len; StartNode = p.Id; }
        }

        // Corners that hardly turn go; a corner that turns back on itself becomes two.
        bool Tidy(int held)
        {
            bool any = false;
            for (int i = 0; i < Nodes.Count; i++)
            {
                int p = Prev(i), n = Next(i);
                if (n >= 0 && Nodes.Count > 3 && Dist(Nodes[i], Nodes[n]) < 1)
                {
                    int drop = Nodes[n].Id == held ? i : n;
                    if (!Closed && (drop == 0 || drop == Nodes.Count - 1)) drop = drop == 0 ? 1 : drop - 1;
                    Remove(drop); any = true; i--; continue;
                }
                if (p < 0 || n < 0) continue;
                double t = Math.Abs(Turn(i));
                if (t < 0.02 && Nodes.Count > 3 && Nodes[i].Id != held) { Remove(i); any = true; i--; continue; }
                if (t > 2.2)
                {
                    // two corners side by side at the tip, a bend's width apart
                    var c = Nodes[i];
                    double ax = c.X - Nodes[p].X, ay = c.Y - Nodes[p].Y, bx = Nodes[n].X - c.X, by = Nodes[n].Y - c.Y;
                    double al = Math.Sqrt(ax * ax + ay * ay), bl = Math.Sqrt(bx * bx + by * by);
                    if (al < 1e-6 || bl < 1e-6) continue;
                    ax /= al; ay /= al; bx /= bl; by /= bl;
                    double r = Math.Max(MinRadius + 2, Math.Min(c.R, 60));
                    double qx = bx - ax, qy = by - ay, ql = Math.Sqrt(qx * qx + qy * qy);     // from the tip to the inside; its left and right are the way across
                    if (ql < 1e-6) { qx = -ay; qy = ax; ql = 1; }
                    double sx = ax + bx, sy = ay + by, sl = Math.Sqrt(sx * sx + sy * sy);       // the way the tip is passed
                    if (sl < 1e-6) { double side = Turn(i) > 0 ? 1 : -1; sx = -ay * side; sy = ax * side; sl = 1; }
                    double half = r * Math.Tan(t / 4) + Between / 2;
                    double x = c.X, y = c.Y;
                    c.X = x - sx / sl * half; c.Y = y - sy / sl * half; c.R = r;
                    var e = Insert(i + 1, x + sx / sl * half, y + sy / sl * half, r);
                    e.Bank = c.Bank;
                    if (StartNode == c.Id) StartNode = e.Id;
                    any = true; i++;
                }
            }
            return any;
        }

        void Remove(int i)
        {
            if (Nodes[i].Id == StartNode) { int p = Prev(i); if (p < 0) p = Next(i); StartNode = Nodes[p].Id; }
            Nodes.RemoveAt(i);
        }

        // Neighbouring corners too close for their tightest bends (or for the start straight) move apart along the straight.
        double Room(int held)
        {
            double most = 0;
            int n = Nodes.Count, edges = Closed ? n : n - 1;
            for (int pass = 0; pass < 6; pass++)
            {
                double worst = 0;
                for (int i = 0; i < edges; i++)
                {
                    int j = (i + 1) % n;
                    var a = Nodes[i]; var b = Nodes[j];
                    double d = Dist(a, b), need = Tightest(Turn(i)) * Math.Tan(Math.Abs(Turn(i)) / 2) + Tightest(Turn(j)) * Math.Tan(Math.Abs(Turn(j)) / 2) + (a.Id == StartNode ? StartRoom : Between) + 0.5;
                    if (d >= need || d < 1e-6) continue;
                    double m = Math.Min(need - d + 0.05, 60), ux = (b.X - a.X) / d, uy = (b.Y - a.Y) / d;
                    double fa = a.Id == held ? 0 : b.Id == held ? 1 : 0.5;
                    a.X -= ux * m * fa; a.Y -= uy * m * fa; b.X += ux * m * (1 - fa); b.Y += uy * m * (1 - fa);
                    worst = Math.Max(worst, m);
                }
                most = Math.Max(most, worst);
                if (worst <= 0.05) break;
            }
            return most;
        }

        // Parts of the road that come too close push each other away. -1: they cross.
        double Spread(Lap lap, int held, double gain)
        {
            int m = Math.Max(24, (int)Math.Round(lap.Length / 9));
            double ds = lap.Length / (Closed ? m : m - 1);
            var x = new double[m]; var y = new double[m]; var a = new int[m]; var f = new double[m]; var w = new double[m];
            lap.Weights(m, ds, x, y, a, f);
            var pit = new double[m];
            for (int i = 0; i < m; i++) { w[i] = Builder.Width(lap, i * ds); pit[i] = Builder.Pit(lap, i * ds) * (Builder.PitVerge - Builder.Verge); }
            if (Crosses(x, y, Closed) >= 0) return -1;
            double cell = 48;
            var grid = new Dictionary<long, List<int>>();
            for (int i = 0; i < m; i++)
            {
                long k = Key(x[i], y[i], cell);
                List<int> l;
                if (!grid.TryGetValue(k, out l)) { l = new List<int>(); grid[k] = l; }
                l.Add(i);
            }
            var px = new double[Nodes.Count]; var py = new double[Nodes.Count];
            double most = 0;
            for (int i = 0; i < m; i++)
                for (int gx = -1; gx <= 1; gx++)
                    for (int gy = -1; gy <= 1; gy++)
                    {
                        List<int> l;
                        if (!grid.TryGetValue(Key(x[i] + gx * cell, y[i] + gy * cell, cell), out l)) continue;
                        foreach (int j in l)
                        {
                            if (j <= i) continue;
                            double need = (w[i] + w[j]) / 2 + Apart, along = (j - i) * ds;
                            if (Closed) along = Math.Min(along, lap.Length - along);
                            need += Right(x, y, pit, i, j) + Right(x, y, pit, j, i);
                            if (along < need * 1.75) continue;
                            double dx = x[i] - x[j], dy = y[i] - y[j], d = Math.Sqrt(dx * dx + dy * dy);
                            if (d >= need) continue;
                            if (d < 1e-6) { dx = 1; dy = 0; d = 1; }
                            double push = (need - d) * 0.55 * gain + 0.1;
                            most = Math.Max(most, need - d);
                            Share(px, py, a[i], f[i], dx / d * push, dy / d * push);
                            Share(px, py, a[j], f[j], -dx / d * push, -dy / d * push);
                        }
                    }
            if (most <= 0.05) return 0;
            for (int i = 0; i < Nodes.Count; i++)
            {
                if (Nodes[i].Id == held) continue;
                double l = Math.Sqrt(px[i] * px[i] + py[i] * py[i]);
                double k = l > 25 ? 25 / l : 1;
                Nodes[i].X += px[i] * k; Nodes[i].Y += py[i] * k;
            }
            return most;
        }
        // The room the pits need when j lies to the right of the road at i.
        static double Right(double[] x, double[] y, double[] pit, int i, int j)
        {
            if (pit[i] <= 0) return 0;
            int a = Math.Max(0, i - 1), b = Math.Min(x.Length - 1, i + 1);
            double tx = x[b] - x[a], ty = y[b] - y[a], l = Math.Sqrt(tx * tx + ty * ty);
            return l > 0 && (tx * (y[j] - y[i]) - ty * (x[j] - x[i])) / l < -8 ? pit[i] : 0;
        }
        // The strongest push at each corner counts, not the sum of all of them.
        void Share(double[] px, double[] py, int a, double f, double x, double y)
        {
            int b = Next(a); if (b < 0) b = a;
            Strong(px, py, a, x * (1 - f), y * (1 - f)); Strong(px, py, b, x * f, y * f);
        }
        static void Strong(double[] px, double[] py, int i, double x, double y)
        {
            if (Math.Abs(x) > Math.Abs(px[i]) || x * px[i] < 0) px[i] = x * px[i] < 0 ? px[i] + x : x;
            if (Math.Abs(y) > Math.Abs(py[i]) || y * py[i] < 0) py[i] = y * py[i] < 0 ? py[i] + y : y;
        }
        static long Key(double x, double y, double cell) { return ((long)Math.Floor(x / cell) << 32) ^ (long)(uint)(int)Math.Floor(y / cell); }

        // The first step of a line that crosses another one, or -1. other: the one it crosses.
        public static int Crosses(double[] x, double[] y, bool closed) { int o; return Crosses(x, y, closed, out o); }
        public static int Crosses(double[] x, double[] y, bool closed, out int other)
        {
            int n = x.Length, e = closed ? n : n - 1;
            other = -1;
            double cell = 1;
            for (int i = 0; i < e; i++) { int j = (i + 1) % n; cell = Math.Max(cell, Math.Max(Math.Abs(x[j] - x[i]), Math.Abs(y[j] - y[i])) + 0.01); }
            var grid = new Dictionary<long, List<int>>();
            for (int i = 0; i < e; i++)
            {
                List<int> l;
                for (int gx = -1; gx <= 1; gx++)
                    for (int gy = -1; gy <= 1; gy++)
                    {
                        if (!grid.TryGetValue(Key(x[i] + gx * cell, y[i] + gy * cell, cell), out l)) continue;
                        foreach (int j in l)
                        {
                            if (Math.Abs(i - j) < 2 || (closed && Math.Abs(i - j) > n - 2)) continue;
                            int i2 = (i + 1) % n, j2 = (j + 1) % n;
                            if (Cut(x[i], y[i], x[i2], y[i2], x[j], y[j], x[j2], y[j2])) { other = i; return j; }
                        }
                    }
                long k = Key(x[i], y[i], cell);
                if (!grid.TryGetValue(k, out l)) { l = new List<int>(); grid[k] = l; }
                l.Add(i);
            }
            return -1;
        }
        static bool Cut(double ax, double ay, double bx, double by, double cx, double cy, double dx, double dy)
        {
            double rx = bx - ax, ry = by - ay, sx = dx - cx, sy = dy - cy, den = rx * sy - ry * sx;
            if (Math.Abs(den) < 1e-12) return false;
            double t = ((cx - ax) * sy - (cy - ay) * sx) / den, u = ((cx - ax) * ry - (cy - ay) * rx) / den;
            return t >= 0 && t <= 1 && u >= 0 && u <= 1;
        }

        bool Good(Lap lap)
        {
            if (lap.Length < MinLength - 5 || lap.Length > MaxLength + 5) return false;
            if (lap.Straight0 < StartRoom - 0.6) return false;
            foreach (var p in lap.Parts) { if (p.Arc && p.R < MinRadius - 0.3) return false; if (!p.Arc && p.Len < Between - 1 && !(Closed && p == lap.Parts[lap.Parts.Count - 1])) return false; }
            return Clear(lap) > -1.0;
        }

        // How much more room than needed the closest two parts of the road have (below 0: too close; -1000: they cross).
        public double Clear(Lap lap)
        {
            int m = Math.Max(24, (int)Math.Round(lap.Length / 6));
            double ds = lap.Length / (Closed ? m : m - 1), least = 1000;
            var x = new double[m]; var y = new double[m]; var a = new int[m]; var f = new double[m];
            lap.Weights(m, ds, x, y, a, f);
            if (Crosses(x, y, Closed) >= 0) return -1000;
            var w = new double[m]; var pit = new double[m];
            for (int i = 0; i < m; i++) { w[i] = Builder.Width(lap, i * ds); pit[i] = Builder.Pit(lap, i * ds) * (Builder.PitVerge - Builder.Verge); }
            double cell = 48;
            var grid = new Dictionary<long, List<int>>();
            for (int i = 0; i < m; i++)
            {
                List<int> l;
                for (int gx = -1; gx <= 1; gx++)
                    for (int gy = -1; gy <= 1; gy++)
                        if (grid.TryGetValue(Key(x[i] + gx * cell, y[i] + gy * cell, cell), out l))
                            foreach (int j in l)
                            {
                                double need = (w[i] + w[j]) / 2 + Apart, along = (i - j) * ds;
                                if (Closed) along = Math.Min(along, lap.Length - along);
                                need += Right(x, y, pit, i, j) + Right(x, y, pit, j, i);
                                if (along < need * 1.75) continue;
                                least = Math.Min(least, Math.Sqrt((x[i] - x[j]) * (x[i] - x[j]) + (y[i] - y[j]) * (y[i] - y[j])) - need);
                            }
                long k = Key(x[i], y[i], cell);
                if (!grid.TryGetValue(k, out l)) { l = new List<int>(); grid[k] = l; }
                l.Add(i);
            }
            return least;
        }
    }

    // The lap a Shape makes: its straights and bends in order from row 0, and where everything is along it.
    class Lap
    {
        public readonly Shape Of;
        public readonly List<Part> Parts = new List<Part>();
        public double Before;                     // how much of the start straight lies before row 0
        public double Length, Line, Straight0;    // the start line, metres from row 0; the length of the straight it is on
        public double UnitEnd;                    // where the start unit ends
        readonly double[] apex;                   // per corner: where its middle is along the lap
        readonly double[] real;                   // per corner: the radius it got

        public Lap(Shape s) : this(s, true) { }

        // start: false = only the parts, from corner 0 on (used to choose the start straight).
        public Lap(Shape s, bool start)
        {
            Of = s;
            int n = s.Nodes.Count, edges = s.Closed ? n : n - 1;
            var tn = new double[n]; var turn = new double[n]; real = new double[n]; apex = new double[n];
            for (int i = 0; i < n; i++) { turn[i] = s.Turn(i); if (Math.Abs(turn[i]) < 0.015) turn[i] = 0; tn[i] = Math.Tan(Math.Abs(turn[i]) / 2); real[i] = Math.Max(Shape.Tightest(turn[i]), s.Nodes[i].R); if (turn[i] == 0) real[i] = 0; }
            var len = new double[edges];
            for (int i = 0; i < edges; i++) len[i] = Shape.Dist(s.Nodes[i], s.Nodes[(i + 1) % n]);
            // Bends that don't fit between their neighbours get tighter, both ends of the straight alike.
            for (int k = 0; k < 40; k++)
            {
                bool all = true;
                for (int i = 0; i < edges; i++)
                {
                    int j = (i + 1) % n;
                    double room = Math.Max(0.5, len[i] - (start && s.Nodes[i].Id == s.StartNode ? Shape.StartRoom : Shape.Between));
                    double ti = real[i] * tn[i], tj = real[j] * tn[j];
                    if (ti + tj <= room + 1e-6) continue;
                    // both keep what the tightest bend needs; of the rest the smaller bend has first call
                    double mi = Shape.Tightest(turn[i]) * tn[i], mj = Shape.Tightest(turn[j]) * tn[j], rest = Math.Max(0, room - mi - mj), half = rest / 2;
                    ti = Math.Max(0, ti - mi); tj = Math.Max(0, tj - mj);
                    if (ti <= half) tj = rest - ti; else if (tj <= half) ti = rest - tj; else ti = tj = half;
                    ti += mi; tj += mj;
                    if (tn[i] > 1e-9) real[i] = Math.Min(real[i], ti / tn[i]);
                    if (tn[j] > 1e-9) real[j] = Math.Min(real[j], tj / tn[j]);
                    all = false;
                }
                if (all) break;
            }
            int first = start ? Math.Max(0, s.IndexOf(s.StartNode)) : 0;
            if (!s.Closed) first = 0;
            // The start straight, and row 0 on it.
            int fn = (first + 1) % n;
            Straight0 = len[first] - real[first] * tn[first] - real[fn] * tn[fn];
            var unit = Units.Start(s.Place, s.Closed); double best = Math.Max(Shape.LineMin, unit.Line);
            double line = s.LineAt < 0 ? best : s.LineAt;
            line = Math.Max(Shape.LineMin, Math.Min(Straight0 - Shape.AfterLine, line));
            double before = line < best + 6 ? line : best;     // row 0 this far before the line
            Line = before;
            double skip = start && s.Closed ? Math.Max(0, line - before) : 0;
            if (!s.Closed) { skip = 0; Line = unit.Line; }
            UnitEnd = Line / unit.Ratio;
            Before = skip; double at = 0;
            for (int k = 0; k < edges; k++)
            {
                int i = (first + k) % n, j = (i + 1) % n;
                var a = s.Nodes[i]; var b = s.Nodes[j];
                double ux = (b.X - a.X) / len[i], uy = (b.Y - a.Y) / len[i], ti = real[i] * tn[i], tj = real[j] * tn[j];
                double from = ti + (k == 0 ? skip : 0), l = len[i] - tj - from;
                Parts.Add(new Part { Id = a.Id, Ax = a.X + ux * from, Ay = a.Y + uy * from, Bx = b.X - ux * tj, By = b.Y - uy * tj, S0 = at, S1 = at + Math.Max(0, l) });
                at += Math.Max(0, l);
                if (turn[j] == 0 || real[j] <= 0) { apex[j] = at; continue; }
                double sgn = turn[j] > 0 ? 1 : -1;
                int j2 = s.Next(j);
                var c = s.Nodes[j2];
                double vl = Shape.Dist(b, c), vx = (c.X - b.X) / vl, vy = (c.Y - b.Y) / vl;
                var arc = new Part { Arc = true, Id = b.Id, R = real[j], Turn = turn[j], Bank = b.Bank, Ax = b.X - ux * tj, Ay = b.Y - uy * tj, Bx = b.X + vx * tj, By = b.Y + vy * tj, S0 = at, S1 = at + real[j] * Math.Abs(turn[j]) };
                arc.Cx = arc.Ax - uy * arc.R * sgn; arc.Cy = arc.Ay + ux * arc.R * sgn;
                arc.A0 = Math.Atan2(arc.Ay - arc.Cy, arc.Ax - arc.Cx);
                Parts.Add(arc);
                apex[j] = (arc.S0 + arc.S1) / 2;
                at = arc.S1;
            }
            if (skip > 0.01)
            {
                var a = s.Nodes[first]; var b = s.Nodes[fn];
                double ux = (b.X - a.X) / len[first], uy = (b.Y - a.Y) / len[first], ti = real[first] * tn[first];
                Parts.Add(new Part { Id = a.Id, Ax = a.X + ux * ti, Ay = a.Y + uy * ti, Bx = a.X + ux * (ti + skip), By = a.Y + uy * (ti + skip), S0 = at, S1 = at + skip });
                at += skip;
            }
            Length = Math.Max(1e-6, at);
        }

        public double Radius(int id) { int i = Of.IndexOf(id); return i < 0 ? 0 : real[i]; }
        public double Apex(int id) { int i = Of.IndexOf(id); return i < 0 ? 0 : apex[i]; }
        public double Wrap(double s) { if (!Of.Closed) return Math.Max(0, Math.Min(Length, s)); s %= Length; return s < 0 ? s + Length : s; }

        public int PartAt(double s)
        {
            s = Wrap(s);
            int lo = 0, hi = Parts.Count - 1;
            while (lo < hi) { int m = (lo + hi) / 2; if (Parts[m].S1 < s) lo = m + 1; else hi = m; }
            return lo;
        }

        // The place s metres along: x, y, the direction there, and the bend (1 / radius, + to the left).
        public void At(double s, out double x, out double y, out double tx, out double ty, out double k)
        {
            s = Wrap(s);
            On(Parts[PartAt(s)], s, out x, out y, out tx, out ty, out k);
        }
        public static void On(Part p, double s, out double x, out double y, out double tx, out double ty, out double k)
        {
            double u = p.Len > 1e-9 ? Math.Max(0, Math.Min(1, (s - p.S0) / p.Len)) : 0;
            if (p.Arc)
            {
                double a = p.A0 + p.Turn * u, sg = Math.Sign(p.Turn);
                x = p.Cx + p.R * Math.Cos(a); y = p.Cy + p.R * Math.Sin(a); tx = -Math.Sin(a) * sg; ty = Math.Cos(a) * sg; k = sg / p.R;
                return;
            }
            double dx = p.Bx - p.Ax, dy = p.By - p.Ay, l = Math.Sqrt(dx * dx + dy * dy);
            if (l < 1e-9) { dx = 1; dy = 0; l = 1; }
            x = p.Ax + (p.Bx - p.Ax) * u; y = p.Ay + (p.By - p.Ay) * u; tx = dx / l; ty = dy / l; k = 0;
        }

        // Samples along the lap with the two corners each lies between and how near it is to the second.
        public void Weights(int m, double ds, double[] x, double[] y, int[] a, double[] f)
        {
            int n = Of.Nodes.Count;
            // corners in the order of their middles
            var order = new List<int>();
            for (int i = 0; i < n; i++) order.Add(i);
            if (!Of.Closed) { apex[0] = 0; apex[n - 1] = Length; }
            order.Sort(delegate(int p, int q) { return apex[p].CompareTo(apex[q]); });
            int at = 0, part = 0;
            for (int i = 0; i < m; i++)
            {
                double s = Math.Min(Length, i * ds), tx, ty, k;
                while (part < Parts.Count - 1 && Parts[part].S1 < s) part++;
                On(Parts[part], s, out x[i], out y[i], out tx, out ty, out k);
                while (at < n && apex[order[at]] <= s) at++;
                int p0 = order[(at - 1 + n) % n], p1 = order[at % n];
                double s0 = apex[p0], s1 = apex[p1];
                if (at == 0) s0 -= Length; if (at == n) s1 += Length;
                a[i] = p0; f[i] = s1 > s0 ? Math.Max(0, Math.Min(1, (s - s0) / (s1 - s0))) : 0;
                if (Of.Next(p0) != p1) f[i] = 0;
            }
        }

        // The place on the lap nearest to a point: metres along, and how far off (+ to the left).
        public double Nearest(double px, double py, out double off)
        {
            double best = double.MaxValue, bs = 0; off = 0;
            foreach (var p in Parts)
            {
                double s, x, y, tx, ty, k;
                if (p.Arc)
                {
                    double a = Math.Atan2(py - p.Cy, px - p.Cx) - p.A0;
                    double sg = Math.Sign(p.Turn); a *= sg;
                    while (a < -0.5 * (2 * Math.PI - Math.Abs(p.Turn))) a += 2 * Math.PI;
                    while (a > Math.Abs(p.Turn) + 0.5 * (2 * Math.PI - Math.Abs(p.Turn))) a -= 2 * Math.PI;
                    s = p.S0 + Math.Max(0, Math.Min(1, a / Math.Abs(p.Turn))) * p.Len;
                }
                else
                {
                    double dx = p.Bx - p.Ax, dy = p.By - p.Ay, l2 = dx * dx + dy * dy;
                    s = p.S0 + (l2 > 1e-12 ? Math.Max(0, Math.Min(1, ((px - p.Ax) * dx + (py - p.Ay) * dy) / l2)) : 0) * p.Len;
                }
                On(p, s, out x, out y, out tx, out ty, out k);
                double ox = px - x, oy = py - y, d = ox * ox + oy * oy;
                if (d < best) { best = d; bs = s; off = Math.Sqrt(d) * (tx * oy - ty * ox >= 0 ? 1 : -1); }
            }
            return bs;
        }
        public Part Bend(int id) { foreach (var p in Parts) if (p.Arc && p.Id == id) return p; return null; }
    }
}
