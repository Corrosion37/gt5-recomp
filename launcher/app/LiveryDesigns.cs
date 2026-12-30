// The livery editor's ready designs: two shapes in two colours that lie over each other, drawn into a box of 100 x 100 and stretched over the sheet.
// All of them are made here from numbers; none is a picture.
using System;
using System.Collections.Generic;
using System.Globalization;
using System.Windows;
using System.Windows.Media;

namespace Gt5Launcher
{
    static class LivDesign
    {
        public static readonly string[] All = { "twin", "band", "flames", "wave", "shards", "dots", "chevron", "rays", "checks", "zigzag", "camo", "sweep" };
        // Colours that go together: the design's first, its second.
        public static readonly int[][] Pairs = {
            new[] { 0xE1222B, 0xFFFFFF }, new[] { 0x1D4FC4, 0xFFFFFF }, new[] { 0xF26B1D, 0x14245C }, new[] { 0xFFDD2E, 0x111318 }, new[] { 0x175C33, 0xF1E4C3 }, new[] { 0x19A79C, 0xF05FA6 },
            new[] { 0x7FD0F2, 0xF7A81B }, new[] { 0x6B3FC0, 0xB5DC3A }, new[] { 0x111318, 0xC4C9D1 }, new[] { 0x8C1119, 0xF7A81B }, new[] { 0xFFFFFF, 0xE1222B }, new[] { 0x3D424C, 0xF26B1D } };

        static readonly Dictionary<string, Geometry[]> made = new Dictionary<string, Geometry[]>();
        public static Geometry[] Of(string s) { lock (made) { Geometry[] g; if (made.TryGetValue(s, out g)) return g; g = Make(s); foreach (var x in g) x.Freeze(); return made[s] = g; } }

        static Geometry P(string d) { return Geometry.Parse(d); }
        static string N(double v) { return v.ToString("0.###", CultureInfo.InvariantCulture); }
        static string At(double x, double y) { return N(x) + "," + N(y) + " "; }
        // A band that follows a line: y(x) is its middle, half(x) how far it reaches to either side.
        static string Band(Func<double, double> y, Func<double, double> half)
        {
            string d = "M"; for (int x = 0; x <= 100; x += 4) d += At(x, y(x) - half(x)) + (x == 0 ? "L" : ""); for (int x = 100; x >= 0; x -= 4) d += At(x, y(x) + half(x)); return d + "Z ";
        }
        // A blob: a closed soft line through points around a middle.
        static string Blob(Random r, double x, double y, double w, double h)
        {
            const int Many = 7; var p = new Point[Many]; for (int i = 0; i < Many; i++) { double a = i * 2 * Math.PI / Many, k = 0.55 + 0.45 * r.NextDouble(); p[i] = new Point(x + Math.Cos(a) * w * k, y + Math.Sin(a) * h * k); }
            string d = ""; for (int i = 0; i < Many; i++) { Point a = p[i], b = p[(i + 1) % Many], m = new Point((a.X + b.X) / 2, (a.Y + b.Y) / 2); if (i == 0) { Point z = p[Many - 1]; d = "M" + At((z.X + a.X) / 2, (z.Y + a.Y) / 2); } d += "Q" + At(a.X, a.Y) + At(m.X, m.Y); }
            return d + "Z ";
        }
        static Geometry[] Make(string s)
        {
            string a = "F1 ", b = "F1 "; var r = new Random(11);
            switch (s)
            {
                case "twin": a = "M0,30 L100,30 L100,46 L0,46 Z M0,54 L100,54 L100,70 L0,70 Z"; b = "M0,23 L100,23 L100,26 L0,26 Z M0,74 L100,74 L100,77 L0,77 Z"; break;
                case "band": a = "M0,0 L42,0 L22,100 L0,100 Z"; b = "M46,0 L54,0 L34,100 L26,100 Z M58,0 L62,0 L42,100 L38,100 Z M66,0 L68,0 L48,100 L46,100 Z"; break;
                case "flames":
                    a = "M0,6 C22,2 34,20 58,8 C48,22 62,30 88,24 C70,34 62,42 100,48 C70,54 62,60 86,74 C60,68 48,76 56,94 C36,80 20,98 0,94 Z";
                    b = "M0,22 C16,20 26,32 42,26 C36,36 46,40 62,37 C52,43 48,47 74,50 C50,53 46,57 60,64 C44,61 36,66 40,77 C26,68 14,80 0,78 Z"; break;
                case "wave":
                    a = Band(delegate (double x) { return 66 + 14 * Math.Sin(x / 100 * 2 * Math.PI); }, delegate (double x) { return 14 - x / 14; });
                    b = Band(delegate (double x) { return 42 + 14 * Math.Sin(x / 100 * 2 * Math.PI); }, delegate { return 4; }) + Band(delegate (double x) { return 31 + 14 * Math.Sin(x / 100 * 2 * Math.PI); }, delegate { return 1.6; }); break;
                case "shards":
                    for (int y = 0; y < 5; y++) for (int x = 0; x < 10; x++)
                    {
                        double keep = 1.15 - x / 9.0; if (r.NextDouble() > keep) continue; double x0 = x * 10, y0 = y * 20, x1 = x0 + 10, y1 = y0 + 20; bool up = (x + y & 1) == 0;
                        string t = "M" + At(x0, up ? y0 : y1) + "L" + At(x1, y0 + 10 * r.NextDouble()) + At(x0 + 10 * r.NextDouble(), up ? y1 : y0) + "Z "; if (r.NextDouble() < 0.62) a += t; else b += t;
                    }
                    break;
                case "dots":
                    var ga = new GeometryGroup { FillRule = FillRule.Nonzero }; var gb = new GeometryGroup { FillRule = FillRule.Nonzero };
                    for (int y = 0; y < 8; y++) for (int x = 0; x < 16; x++) { double k = 1 - x / 16.0; ((x & 3) == 3 ? gb : ga).Children.Add(new EllipseGeometry(new Point(x * 6.25 + 3.1, (y + ((x & 1) == 0 ? 0.25 : 0.75)) * 12.5), 3.3 * k, 6.6 * k)); }
                    return new[] { Cut(ga), Cut(gb) };
                case "chevron": a = "M0,0 L26,0 L56,50 L26,100 L0,100 L30,50 Z"; b = "M36,0 L48,0 L78,50 L48,100 L36,100 L66,50 Z M56,0 L60,0 L90,50 L60,100 L56,100 L86,50 Z"; break;
                case "rays":
                    for (int i = 0; i < 14; i++) { double u = i * Math.PI / 2 / 14, v = u + Math.PI / 2 / 28; string t = "M0,100 L" + At(Math.Cos(u) * 150, 100 - Math.Sin(u) * 150) + At(Math.Cos(v) * 150, 100 - Math.Sin(v) * 150) + "Z "; if (i % 2 == 0) a += t; else b += t; }
                    return new[] { Cut(P(a)), Cut(P(b)) };
                case "checks":
                    for (int y = 0; y < 6; y++) for (int x = 0; x < 12; x++) { double k = Math.Min(1, 1.25 - x / 11.0), w = 8.34 * k, h = 16.7 * k, x0 = (x + 0.5) * 8.33 - w / 2, y0 = (y + 0.5) * 16.67 - h / 2; string t = "M" + At(x0, y0) + "L" + At(x0 + w, y0) + At(x0 + w, y0 + h) + At(x0, y0 + h) + "Z "; if ((x + y & 1) == 0) a += t; else b += t; }
                    break;
                case "zigzag": a = "M0,62 L22,30 L34,58 L58,22 L70,52 L100,12 L100,40 L70,82 L58,52 L34,88 L22,60 L0,92 Z"; b = "M0,48 L22,16 L34,44 L58,8 L70,38 L100,0 L100,5 L70,45 L58,15 L34,51 L22,23 L0,55 Z"; break;
                case "camo": for (int i = 0; i < 26; i++) { string t = Blob(r, 100 * r.NextDouble(), 100 * r.NextDouble(), 7 + 9 * r.NextDouble(), 12 + 14 * r.NextDouble()); if (i % 2 == 0) a += t; else b += t; } return new[] { Cut(P(a)), Cut(P(b)) };
                default: a = "M0,100 L0,72 C34,70 66,54 100,18 L100,58 C70,84 36,98 0,100 Z"; b = "M0,64 C34,62 66,46 100,8 L100,13 C66,51 34,67 0,69 Z M0,58 C34,56 66,40 100,1 L100,3 C66,43 34,59 0,60.5 Z"; break;     // sweep
            }
            return new[] { P(a), P(b) };
        }
        // Nothing beyond the box.
        static Geometry Cut(Geometry g) { return new CombinedGeometry(GeometryCombineMode.Intersect, g, new RectangleGeometry(new Rect(0, 0, 100, 100))); }
    }
}
