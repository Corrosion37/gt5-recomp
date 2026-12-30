// GT5 Course Maker: real circuits, as tracks to drive and to change.
//
// The circuits come as small JSON files (coursemaker\circuits\<id>.json, also built into the exe): the centre
// line of the race layout from OpenStreetMap (map data (c) OpenStreetMap contributors, Open Database License),
// a road width per point, heights from a public elevation model, and the corners. No game data is in them.
// ToShape makes corner points of them, so a real circuit can be edited like a drawn one.
using System;
using System.Collections;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Text;
using System.Web.Script.Serialization;

namespace Gt5CourseMaker
{
    class RealCircuit
    {
        public string Id = "", Name = "", Layout = "", Country = "", Place = "", Elevation = "", Heights = "", WidthNote = "", Credit = "", License = "";
        public string[] InGt = new string[0];
        public double Length, HeightDiff, Steepest, LongestStraight;
        public int Corners;
        public double[] X, Y, H, W;                 // per point: metres east, north and up from the start/finish line; road width
        public int M { get { return X.Length; } }
        public string Title { get { return Name; } }
    }

    static class RealCircuits
    {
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
            if (c.Id == "") c.Id = c.Name.ToLowerInvariant().Replace(' ', '_');
            return c;
        }

        static object Get(Dictionary<string, object> d, string k) { object o; return d.TryGetValue(k, out o) ? o : null; }
        static string Str(Dictionary<string, object> d, string k) { var o = Get(d, k); return o == null ? "" : Convert.ToString(o, CultureInfo.InvariantCulture); }
        static double Num(Dictionary<string, object> d, string k) { var o = Get(d, k); return o == null ? 0 : D(o); }
        static double D(object o) { try { return Convert.ToDouble(o, CultureInfo.InvariantCulture); } catch { return double.NaN; } }

        // ---- as corner points -------------------------------------------------------------------------------------
        // The centre line is followed like a drawn one, as closely as straights and bends can (about a metre on
        // average). off: how far the finished road strays from the real one, at most.
        public static Shape ToShape(RealCircuit c, out double off)
        {
            var line = new List<double[]>(); for (int i = 0; i < c.M; i++) line.Add(new[] { c.X[i], c.Y[i] });
            Shape best = null; off = double.MaxValue;
            foreach (double detail in new[] { 0.25, 0.5, 1.0 })
            {
                var s = Stroke.Road(line, true, 12, detail); if (s == null) continue;
                var lap = new Lap(s); double worst = 0, o; for (int i = 0; i < c.M; i += 2) { lap.Nearest(c.X[i], c.Y[i], out o); worst = Math.Max(worst, Math.Abs(o)); }
                if (worst < off) { off = worst; best = s; Drape(c, s, lap); }
                if (off < 5) break;
            }
            return best;
        }
        // The real heights and widths, at the nearest real point.
        static void Drape(RealCircuit c, Shape s, Lap lap)
        {
            int n = Builder.Samples(lap.Length), near = -1; s.H = new double[n]; s.W = new double[n]; s.Real = true;
            for (int i = 0; i < n; i++)
            {
                double x, y, tx, ty, k, best = double.MaxValue; lap.At(lap.Length * i / n, out x, out y, out tx, out ty, out k); int pick = 0;
                for (int j = 0; j < c.M; j++)
                {
                    int q = Math.Abs(j - near); q = Math.Min(q, c.M - q); double dx = c.X[j] - x, dy = c.Y[j] - y, d = dx * dx + dy * dy + (near >= 0 && q > c.M / 8 ? 1e4 : 0);
                    if (d < best) { best = d; pick = j; }
                }
                near = pick; s.H[i] = c.H[pick]; s.W[i] = Math.Max(Shape.MinWidth, Math.Min(Shape.MaxWidth, c.W[pick]));
            }
        }
    }
}
