// GT5 Course Maker: ready pieces to drop on the road. Each changes the corner points (or the heights) at that place of the lap;
// Shape.Fit makes the rest keep the rules.
using System;
using System.Collections.Generic;

namespace Gt5CourseMaker
{
    class Piece
    {
        public string Code, Look; public bool Tunes;               // Look: its road, drawn on 100 x 60; Tunes: heights only, the line stays
        Func<Shape, Lap, double, bool, int> put;                     // the corner that stays where it was put, or -1; -2: doesn't fit here
        public string Name { get { return S.Get("piece." + Code); } }
        public bool Put(Shape c, Lap l, double s, bool left, out int held) { held = put(c, l, s, left); if (held == -2) { held = -1; return false; } return true; }

        // Corner points on the straight at s: pairs of metres along and to the side, with radius and lean.
        static int Points(Shape c, Lap l, double s, bool left, params double[] p)
        {
            var part = l.Parts[l.PartAt(s)]; double x, y, tx, ty, k; if (part.Arc) { double a = part.S0 - 1, b = part.S1 + 1; s = s - part.S0 < part.S1 - s ? a : b; s = l.Wrap(s); part = l.Parts[l.PartAt(s)]; if (part.Arc) return -2; }
            double reach = 0; for (int i = 0; i < p.Length; i += 4) reach = Math.Max(reach, Math.Abs(p[i])); reach += 12; if (part.Len > 2 * reach) s = Math.Max(part.S0 + reach, Math.Min(part.S1 - reach, s)); else s = (part.S0 + part.S1) / 2;
            l.At(s, out x, out y, out tx, out ty, out k); int at = c.IndexOf(part.Id); if (at < 0) return -2; int held = -1; double g = left ? 1 : -1;
            for (int i = 0; i < p.Length; i += 4) { var n = c.Insert(at + 1 + i / 4, x + tx * p[i] - ty * p[i + 1] * g, y + ty * p[i] + tx * p[i + 1] * g, p[i + 2]); n.Bank = p[i + 3]; if (i / 4 == p.Length / 8) held = n.Id; }
            return held;
        }
        static Node Bend(Shape c, Lap l, double s) { var p = l.Parts[l.PartAt(s)]; return p.Arc ? c.Find(p.Id) : null; }
        static int Lift(Shape c, Lap l, double s, double metres, double reach) { if (c.Lies && metres < 0) return Hollow(c, l, s, -metres, reach); var h = (double[])c.H.Clone(); for (int i = 0; i < h.Length; i++) h[i] += metres * Doc.Bump(l.Length * i / (c.Closed ? h.Length : h.Length - 1), s, reach, l.Length, c.Closed); c.H = h; return -1; }

        // The road can't go down into the land: it rises before the dip and after it.
        static int Hollow(Shape c, Lap l, double s, double metres, double reach) { var h = (double[])c.H.Clone(); for (int i = 0; i < h.Length; i++) { double at = l.Length * i / (c.Closed ? h.Length : h.Length - 1); h[i] += metres * 1.5 * (Doc.Bump(at, s, reach * 2.1, l.Length, c.Closed) - Doc.Bump(at, s, reach * 0.9, l.Length, c.Closed)); } c.H = h; return -1; }

        public static readonly Piece[] All =
        {
            new Piece { Code = "hairpin", Look = "M6,46 H58 A17,17 0 0 0 58,12 H30", put = delegate(Shape c, Lap l, double s, bool left)
                {
                    var n = Bend(c, l, s); if (n == null) return Points(c, l, s, left, -27, 0, 24, 0, -27, 150, 26, 2, 27, 150, 26, 2, 27, 0, 24, 0);
                    int i = c.IndexOf(n.Id); var a = c.Nodes[c.Prev(i)]; var b = c.Nodes[c.Next(i)]; double mx = (a.X + b.X) / 2, my = (a.Y + b.Y) / 2, d = Math.Sqrt((n.X - mx) * (n.X - mx) + (n.Y - my) * (n.Y - my)); if (d < 5) return -2;
                    n.X += (n.X - mx) / d * 110; n.Y += (n.Y - my) / d * 110; n.R = 22; return n.Id;
                } },
            new Piece { Code = "chicane", Look = "M4,40 H30 L42,20 H60 L72,40 H96", put = delegate(Shape c, Lap l, double s, bool left) { return Points(c, l, s, left, -52, 0, 32, 0, -22, 24, 32, 0, 22, 24, 32, 0, 52, 0, 32, 0); } },
            new Piece { Code = "esses", Look = "M4,30 C16,8 26,8 34,30 S52,52 62,30 S82,8 96,30", put = delegate(Shape c, Lap l, double s, bool left) { return Points(c, l, s, left, -170, 0, 60, 1, -105, 26, 55, 2, -35, -22, 55, 2, 35, 22, 55, 2, 105, -26, 55, 2, 170, 0, 60, 1); } },
            new Piece { Code = "banked", Look = "M10,54 A40,40 0 0 1 90,54", put = delegate(Shape c, Lap l, double s, bool left)
                {
                    var n = Bend(c, l, s); if (n == null) return Points(c, l, s, left, 0, 110, 170, 10);
                    n.Bank = 10; n.R = Math.Max(n.R * 1.25, 70); return n.Id;
                } },
            new Piece { Code = "straight", Look = "M4,30 H96", put = delegate(Shape c, Lap l, double s, bool left)
                {
                    var n = Bend(c, l, s); if (n != null) { if (c.Nodes.Count <= 4) return -2; if (c.StartNode == n.Id) { c.StartNode = -1; c.LineAt = -1; } c.Nodes.Remove(n); return -1; }
                    double x, y, tx, ty, k; l.At(s, out x, out y, out tx, out ty, out k); foreach (var q in c.Nodes) { double g = (q.X - x) * tx + (q.Y - y) * ty > 0 ? 70 : -70; q.X += tx * g; q.Y += ty * g; } return -1;
                } },
            new Piece { Code = "crest", Look = "M4,46 C30,46 34,16 50,16 S70,46 96,46", Tunes = true, put = delegate(Shape c, Lap l, double s, bool left) { return Lift(c, l, s, 9, 170); } },
            new Piece { Code = "dip", Look = "M4,16 C30,16 34,46 50,46 S70,16 96,16", Tunes = true, put = delegate(Shape c, Lap l, double s, bool left) { return Lift(c, l, s, -9, 170); } },
        };
    }
}
