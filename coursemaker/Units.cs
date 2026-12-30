// GT5 Course Maker: the building units of the game's sceneries. A track's zones say which unit stands where along the
// road, by its number in the scenery's own list. The game takes the number as it is: one the scenery doesn't have never
// finishes loading. So each scenery has its list here, as the game keeps it: role/length/line per number, in metres,
// line = from the unit's beginning to the line it belongs to. ^ = stands on the others (stands, houses, trees) instead of
// between them, ~ = the game's own maker never lays it; read from roads that maker made.
using System;
using System.Collections.Generic;
using System.Globalization;

namespace Gt5CourseMaker
{
    class Unit
    {
        public const uint Gap = 999;                                           // nothing there for that length
        public const int Plain = 0, First = 1, Last = 2, Join = 3, Loop = 4;   // First, Last: the ends of a one-way road; Loop: a loop's start; Join: between two sections
        public uint Kind; public int Role; public double Length, Line; public bool Above, Never;
        public double Ratio { get { return Line / Length; } }                  // where the line lies, whatever the length it got
    }

    // One layer of what stands on the others. A row: piece after piece, from the start unit's end on (Whole: from the road's first metre to
    // its last). Bends: one piece in the middle of a bend that isn't too wide (Early: from where it begins), another for right than for
    // left, and one that goes along with it, After metres further on. Alone: none where the one before still stands.
    class Layer
    {
        public bool Bends, Whole, Zero, Early, Alone; public double Widest, Shortest, Chance, After; public Draw Right, Left, WithRight, WithLeft;
    }
    // "15 16*3 gap/240*2": the units a layer picks from, by weight. With `part` the weights are chances and nothing may come of it.
    class Draw
    {
        readonly List<Unit> of = new List<Unit>(); readonly List<double> weight = new List<double>(); readonly double sum;
        public Draw(Unit[] units, string text, bool part)
        {
            foreach (var x in text.Split(new[] { ' ' }, StringSplitOptions.RemoveEmptyEntries))
            {
                var p = x.Split('*'); double w = p.Length > 1 ? double.Parse(p[1], CultureInfo.InvariantCulture) : 1;
                of.Add(p[0].StartsWith("gap/") ? new Unit { Kind = Unit.Gap, Length = double.Parse(p[0].Substring(4), CultureInfo.InvariantCulture) } : units[int.Parse(p[0])]);
                weight.Add(w); sum += w;
            }
            if (part) sum = 1;
        }
        public Unit By(double dice)
        {
            dice *= sum; for (int i = 0; i < of.Count; i++) { dice -= weight[i]; if (dice < 0) return of[i]; }
            return null;
        }
    }

    static class Units
    {
        const string Toscana = "1/300/165 2/500/100 0/100 0/100 0/200 0/200 0/200 0/200 0/200 4/800/299 3/100/50 0/400^ 0/200^ 0/200^ 0/200^ 0/100^ 0/100^ 0/100^";
        static readonly Dictionary<uint, string> lists = new Dictionary<uint, string>
        {
            { 0x101, Toscana },
            { 0x100, "1/240/200 2/80/40 3/80/40 4/800/501.2 0/80 0/80 0/80 0/80 0/80 0/80 0/80 0/160 0/80 0/80 0/80 0/160^ 0/160^ 0/120^ 0/120^ 0/80^ 0/80^ 0/80^ 0/100^ 0/30^" },
            { 0x103, "4/720/501.2 1/160/115 2/320/50 3/80/40 0/80 0/80 0/240 0/80^ 0/80^ 0/80^ 0/80^ 0/80^ 0/80^ 0/80^" },
            { 0x105, "1/80/40 2/80/40 3/80/40 0/80 0/80 0/80 0/80 4/240/120 0/160^ 0/160^ 0/320^" },
            { 0x106, "1/80/40 2/80/40 3/80/40 4/80/70 0/80 0/80 0/80 0/80 0/80^ 0/80^ 0/80^ 0/80^ 0/80^ 0/80^" },
            { 0x102, "1/120/20 2/600/110 4/800/501.2 3/80/40 0/80 0/80~ 0/80~ 0/80~ 0/80~ 0/80^ 0/80^ 0/80^ 0/80^ 0/80^ 0/80^ 0/80^ 0/80^" },
            { 0xF1, "1/160/115 2/640/50 3/80/40 0/80 4/720/501.2 0/80 0/80 0/160 0/160 0/160" },
            { 0xF2, "1/160/115 2/320/50 4/240/80 3/80/40 0/80 0/80 0/80 0/160 0/160 0/160 0/160 0/80" },
            { 0xF5, "0/80 1/80/40 2/80/40" },
            { 0xF6, "1/240/200 2/80/40 3/80/40 4/800/500 0/80 0/80 0/80 0/80 0/80 0/80 0/80 0/160 0/80 0/160 0/160 0/120 0/120 0/80 0/80 0/80 0/100 0/30" },
        };
        static readonly Dictionary<ulong, Unit[]> made = new Dictionary<ulong, Unit[]>();

        // What stands on the others, as the game's own maker lays it: read from 24 roads of its own in each scenery. Liege has nothing.
        // whole: from the road's first metre to its last; zero: from the first metre on a one-way road; else between the start and the finish.
        static Layer Row(uint place, bool whole, string kinds, bool zero = false) { return new Layer { Whole = whole, Zero = zero, Right = new Draw(Of(0x2900000000UL + place), kinds, false) }; }
        static Layer Bend(uint place, double widest, double chance, string right, string left, double after, string withRight, string withLeft)
        {
            var u = Of(0x2900000000UL + place);
            return new Layer { Bends = true, Widest = widest, Chance = chance, After = after, Right = new Draw(u, right, false), Left = new Draw(u, left, false), WithRight = new Draw(u, withRight, true), WithLeft = new Draw(u, withLeft, true) };
        }
        static Layer Sight(uint place, double chance, string kinds)
        {
            var u = Of(0x2900000000UL + place);
            return new Layer { Bends = true, Early = true, Alone = true, Widest = 9999, Chance = chance, Right = new Draw(u, kinds, false), Left = new Draw(u, kinds, false), WithRight = new Draw(u, "", true), WithLeft = new Draw(u, "", true) };
        }
        static readonly Dictionary<ulong, Layer[]> layers = new Dictionary<ulong, Layer[]>
        {
            { 0x2900000101, new[] { Sight(0x101, 0.95, "11 12 13 14"), Bend(0x101, 9999, 0.86, "15", "16", 0, "17*0.37", "17*0.37") } },
            { 0x2900000100, new[] { Bend(0x100, 290, 0.55, "15", "16", 20, "17*0.55", "18*0.97"), Row(0x100, true, "19 20 21 22 23") } },
            { 0x2900000102, new[] { Bend(0x102, 100, 0.85, "9", "9", 0, "", ""), Row(0x102, false, "10 11*3"), Row(0x102, false, "12 13*3"), Row(0x102, false, "14*2 15*3 16*7") } },
            { 0x2900000103, new[] { Row(0x103, false, "7 8 9 10 11 12 13 gap/240*2.6", true) } },
            { 0x2900000105, new[] { Bend(0x105, 290, 0.36, "8", "9", 0, "", ""), Row(0x105, false, "10", true) } },
            { 0x2900000106, new[] { Bend(0x106, 9999, 0.65, "8", "9", 0, "13*0.35 10*0.18", "12*0.37 11*0.24") } },
        };
        public static Layer[] On(ulong place) { Layer[] l; return layers.TryGetValue(place, out l) ? l : new Layer[0]; }

        // The scenery's units; null for one whose list isn't known.
        public static Unit[] Of(ulong place)
        {
            lock (made)
            {
                Unit[] u; string text;
                if (made.TryGetValue(place, out u)) return u;
                if (place >> 32 == 0x29 && lists.TryGetValue((uint)place, out text)) u = Read(text);
                return made[place] = u;
            }
        }
        static Unit[] Read(string text)
        {
            var t = text.Split(' '); var u = new Unit[t.Length];
            for (int i = 0; i < u.Length; i++)
            {
                bool above = t[i].EndsWith("^"), never = t[i].EndsWith("~"); var p = t[i].TrimEnd('^', '~').Split('/');
                u[i] = new Unit { Kind = (uint)i, Role = int.Parse(p[0]), Length = double.Parse(p[1], CultureInfo.InvariantCulture), Line = p.Length > 2 ? double.Parse(p[2], CultureInfo.InvariantCulture) : 0, Above = above, Never = never };
            }
            return u;
        }
        static readonly Unit[] plain = Read(Toscana);

        public static Unit With(ulong place, int role) { foreach (var u in Of(place) ?? plain) if (u.Role == role) return u; return null; }
        public static bool Can(ulong place, bool loop) { return Of(place) != null && (loop ? With(place, Unit.Loop) != null : With(place, Unit.First) != null && With(place, Unit.Last) != null); }
        // The unit the start line belongs to.
        public static Unit Start(ulong place, bool loop) { return With(place, loop ? Unit.Loop : Unit.First) ?? With(0x2900000101, loop ? Unit.Loop : Unit.First); }
        public static int Role(ulong place, uint kind) { var u = Of(place) ?? plain; return kind < u.Length ? u[kind].Role : Unit.Plain; }

        // Units that stand on top of the others instead of between them.
        public static bool Above(ulong place, uint kind) { var u = Of(place); return u != null && kind < u.Length && u[kind].Above; }
        static bool Marked(ulong place) { return Array.Exists(Of(place) ?? new Unit[0], delegate(Unit u) { return u.Above; }); }     // whether it is known which stand on others
        // Where the last unit of a one-way road of that length begins; from: the end of its first. On a short road
        // it gets shorter, so most of the road lies before the finish.
        public static double Finish(ulong place, double length, double from)
        {
            var u = With(place, Unit.Last) ?? With(0x2900000101, Unit.Last); return length - Math.Min(u.Length, (length - from) * 0.25);
        }

        // Which zones follow one another from the road's beginning to its end, the others lie on them. The game writes the first kind first.
        public static List<RoadZone> Run(StoredRoad r)
        {
            var run = new List<RoadZone>();
            if (Marked(r.TemplateCode)) { foreach (var z in r.Zones) if (!Above(r.TemplateCode, z.Kind)) run.Add(z); run.Sort(delegate(RoadZone a, RoadZone b) { return a.Start.CompareTo(b.Start); }); return run; }
            double at = 0;
            foreach (var z in r.Zones) { if (Math.Abs(z.Start - at) > 0.5 || at >= r.Length - 1) break; run.Add(z); at = z.End; }
            return run;
        }
        // Whether the game can build the road: only units the scenery has, and those a start needs, each once and at its end.
        public static bool Fit(StoredRoad r)
        {
            var u = Of(r.TemplateCode); if (u == null) return !r.Edited;                  // a track of the game's own in a scenery that isn't known here
            int first = 0, last = 0, loop = 0;
            foreach (var z in r.Zones)
            {
                if (z.Kind >= u.Length) return false; int k = u[z.Kind].Role;
                if (k == Unit.Last) { last++; if (Math.Abs(z.End - r.Length) > 1) return false; } else if (k == Unit.First || k == Unit.Loop) { if (k == Unit.First) first++; else loop++; if (Math.Abs(z.Start) > 1) return false; }
            }
            return r.Closed ? loop == 1 && first + last == 0 : first == 1 && last == 1 && loop == 0;
        }
    }
}
