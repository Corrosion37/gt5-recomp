// GT5 Course Maker: the track on the table. Every change goes through here, so each can be undone, keeps the game's
// rules, and reaches the map, the 3D view and the running game as the same road.
//
// A track opened from the game keeps its road exactly as it is (byte for byte) until it is reshaped here.
using System;
using System.Collections.Generic;

namespace Gt5CourseMaker
{
    class Doc
    {
        class State { public TrackProject P; public Shape S; public Lap L; public StoredRoad R; public bool Kept; }

        public TrackProject P { get { return now.P; } }
        public Shape S { get { return now.S; } }
        public Lap L { get { return now.L; } }
        public StoredRoad R { get { return now.R; } }
        public bool Kept { get { return now.Kept; } }                     // the road is the stored one, not built here
        public Land Country { get { return now == null ? null : Land.Of(now.R != null ? now.R.TemplateCode : T.Template); } }       // the scenery's own land, where it is known
        public Theme T { get { return Theme.Find(now.P.Theme); } }
        public string File;                                                // the .gt5track it was saved as
        public event Action<bool> Changed;                                 // true: still being dragged
        public event Action Loaded;
        public int Version;

        State now, held, saved; readonly List<State> back = new List<State>(), forth = new List<State>(); string lastKey = ""; DateTime lastAt;

        public bool CanUndo { get { return back.Count > 0; } }
        public bool CanRedo { get { return forth.Count > 0; } }
        public bool Dirty { get { return now != null && !(ReferenceEquals(now.R, saved == null ? null : saved.R) && saved != null && now.P.Key() == saved.P.Key()); } }
        public void Saved() { saved = now; }
        public string Name { get { return P.Title != "" ? P.Title : Gt5CourseMaker.S.Get("app.untitled"); } }
        public bool Has { get { return now != null && now.R != null; } }

        static State Same(State a) { return new State { P = a.P, S = a.S, L = a.L, R = a.R, Kept = a.Kept }; }

        // ---- opening ----------------------------------------------------------------------------------------------------
        public void Blank(Theme t)
        {
            var p = TrackProject.NewDefault((uint)(Environment.TickCount & 0x7FFFFFF)); p.Theme = t.Code; Start(new State { P = p }, null); saved = now;
        }
        // The scenery the track had to leave, because the game can't be told how to build there yet; null once it was said.
        public Theme Left;
        void Leave(string was, string code) { if (was != code && Units.Of(Theme.Find(was).Template) == null) Left = Theme.Find(was); }
        public void Open(TrackProject p, string file)
        {
            Left = null; string from = p.Theme;
            var s = new State { P = p, R = p.Road, Kept = true };
            if (p.Road == null) { s.S = Lines.Old(p); if (s.S != null) { s.L = new Lap(s.S); s.Kept = false; s.R = Make(s); } }
            else
            {
                from = p.Theme = Theme.ByTemplate(p.Road.TemplateCode).Code; s.S = Builder.FromRoad(p.Road); if (s.S != null) s.S = s.S.Fit(-1);
                if (s.S == null) s.S = Lines.Follow(p.Road);
                if (s.S != null) s.L = new Lap(s.S);
            }
            if (s.R != null && !Units.Fit(s.R)) { ulong at = s.R.TemplateCode; p.Circuit = s.R.Closed; Place(p, ref at); s.R = Builder.Suit(s.R, at, p.Seed); if (s.S != null) { s.S.Zones = null; s.S.Bounds = null; if (s.S.Place != s.R.TemplateCode) { s.S = Builder.Move(s.S, s.L, s.R.TemplateCode); s.L = new Lap(s.S); } } }
            if (s.R == null) throw new InvalidOperationException(Gt5CourseMaker.S.Get("err.notproject"));
            p.Road = s.R; Leave(from, p.Theme); var first = Same(s); first.P = Own(p); Laid = Ground(s); Start(s, file); saved = now; if (!Laid) return;
            saved = first; back.Add(first); laidAt = Version; if (Changed != null) Changed(false);
        }
        int laidAt = -1;
        public bool OnlyLaid { get { return laidAt == Version; } }          // opened and laid down anew, and nothing else since: its file stays as it is
        // The road stands where the scenery's own land is (Land.cs). True: it lay under it or far over it, and was laid down anew.
        public bool Laid;
        static bool Ground(State s)
        {
            if (s.R == null || s.S == null || s.S.Lies) return false; var land = Land.Of(s.R.TemplateCode); if (land == null) return false;
            if (s.S.Seat == Shape.There && land.Wrong(s.R) < 0.04) { s.S = land.Put(s.S, s.L, s.P.Seed); s.L = new Lap(s.S); return false; }
            var was = Same(s); var c = s.S.Copy(); if (!c.Real) c.H = new double[0]; c.Seat = Shape.Drawn; s.S = c; s.L = new Lap(c); s.P = Own(s.P); s.Kept = false; s.R = Make(s); s.P.Road = s.R; if (RoadEdit.Check(s.R).Count == 0) return true;
            s.P = was.P; s.S = was.S; s.L = was.L; s.R = was.R; s.Kept = was.Kept; return false;
        }
        // The land was read while a track was open.
        public void Landed() { if (held != null || now == null) return; bool looked = !CanUndo && !CanRedo && (now.Kept || File != null); var b = now; var s = Same(b); if (Ground(s)) { Laid = true; Version++; if (looked) laidAt = Version + 1; Put(b, s, null); return; } now = s; Version++; if (Changed != null) Changed(false); }
        // The road as it would be in another scenery.
        public StoredRoad In(Theme t) { var b = now; if (b == null || b.R == null || b.P.Theme == t.Code) return R; if (b.S == null) return null; var s = Same(b); s.P = Own(b.P); s.P.Theme = t.Code; s.P.Road = null; s.Kept = false; return Make(s); }
        public void Use(Shape shape, Theme t, string title, uint seed) { Use(shape, t, title, seed, null); }
        public void Use(Shape shape, Theme t, string title, uint seed, string circuit)      // a new track from a ready shape; circuit: the real one it was made from
        {
            var p = TrackProject.NewDefault(seed); p.Theme = t.Code; p.Title = title ?? ""; var s = new State { P = p, S = shape, L = new Lap(shape) }; s.R = Make(s); s.R.Circuit = circuit; p.Road = s.R; Start(s, null); saved = null;
        }
        void Start(State s, string file) { now = s; File = file; held = null; back.Clear(); forth.Clear(); lastKey = ""; Version++; if (Loaded != null) Loaded(); }

        static int Sections(double length) { return (int)Math.Max(Limits.MinSections, Math.Min(Limits.MaxSections, Math.Round(length / 850))); }
        // The scenery the road is built in: the project's, and where the game couldn't build this road there, the nearest it can.
        static void Place(TrackProject p, ref ulong place)
        {
            if (Units.Can(place, p.Circuit)) return; place = Theme.ByTemplate(place).Template; if (Units.Can(place, p.Circuit)) return; place = Theme.All[0].Template; p.Theme = Theme.All[0].Code;
        }
        static StoredRoad Make(State s)
        {
            var p = s.P; int n = Sections(s.L.Length);
            if (p.Sections.Count != n) { p.Sections = new List<SectionParam>(p.Sections); while (p.Sections.Count > n) p.Sections.RemoveAt(p.Sections.Count - 1); while (p.Sections.Count < n) p.Sections.Add(p.Sections.Count > 0 ? p.Sections[p.Sections.Count - 1].Clone() : new SectionParam()); }
            p.Circuit = s.S.Closed; ulong place = p.Road != null && Theme.Find(p.Theme) == Theme.ByTemplate(p.Road.TemplateCode) ? p.Road.TemplateCode : Theme.Find(p.Theme).Template; Place(p, ref place);
            if (s.S.Place != place) { s.S = Builder.Move(s.S, s.L, place); s.L = new Lap(s.S); }
            var land = Land.Of(place); if (land != null) { var q = land.Put(s.S, s.L, p.Seed); if (!ReferenceEquals(q, s.S)) { s.S = q; s.L = new Lap(q); } } else if (s.S.Seat == 0) { s.S = s.S.Copy(); s.S.Seat = Shape.Drawn; s.L = new Lap(s.S); }
            var r = Builder.Road(s.S, s.L, p.Seed, n);
            if (p.Road != null) { r.Circuit = p.Road.Circuit; r.DateTime = p.Road.DateTime; }
            return r;
        }

        // ---- changing ----------------------------------------------------------------------------------------------------
        // Begin, then Drag as often as the mouse moves (each time from where it began), then End. Without a Begin a change stands alone;
        // key: changes of the same kind right after each other are undone together.
        public void Begin() { held = now; }
        public bool Dragging { get { return held != null; } }
        public Shape From { get { return (held ?? now).S; } }
        public Lap FromLap { get { return (held ?? now).L; } }

        // The road's shape: change gets a copy to work on. fixedId: the corner that stays under the mouse. False: no road can be made of that.
        public bool Reshape(Action<Shape> change, int fixedId, bool carry, string key)
        {
            var b = held ?? now; if (b.S == null) return false; var c = b.S.Copy(); change(c); return Take(b, c, fixedId, carry, key);
        }
        bool Take(State b, Shape c, int fixedId, bool carry, string key)
        {
            var f = c.Fit(fixedId); if (f == null) return false; var s = new State { P = Own(b.P), S = f, L = new Lap(f) };
            if (carry) Builder.Carry(b.S, b.L, f, s.L);
            if (f.Lies && f.Seat == Shape.There) { var land = Land.Of(f.Place); if (land != null && !land.Takes(s.L, b.L)) return false; }      // off the scenery's edge
            s.R = Make(s); s.P.Road = s.R; if (RoadEdit.Check(s.R).Count > 0) return false;
            Put(b, s, key); return true;
        }
        public bool Replace(Shape f, string key) { var b = held ?? now; var s = new State { P = Own(b.P), S = f, L = new Lap(f) }; s.R = Make(s); s.P.Road = s.R; if (RoadEdit.Check(s.R).Count > 0) return false; Put(b, s, key); return true; }
        // Heights and widths only: the corners stay.
        public bool Tune(Action<Shape, Lap> change, string key)
        {
            var b = held ?? now; if (b.S == null) return false; var c = b.S.Copy(); Builder.Spread(c, b.L); change(c, b.L); var s = new State { P = Own(b.P), S = c, L = new Lap(c) }; s.R = Make(s); s.P.Road = s.R; if (RoadEdit.Check(s.R).Count > 0) return false; Put(b, s, key); return true;
        }
        // Everything that isn't the road: the name, the place, the hour.
        public void Set(Action<TrackProject> change, string key)
        {
            var b = held ?? now; var s = Same(b); s.P = Own(b.P); string was = s.P.Key(), theme = s.P.Theme; change(s.P); if (s.P.Key() == was) return;
            if (s.P.Theme != theme && s.R != null) { if (s.S == null || s.Kept && Land.Of(Theme.Find(s.P.Theme).Template) == null) { ulong place = Theme.Find(s.P.Theme).Template; Place(s.P, ref place); s.R = Builder.Suit(s.R, place, s.P.Seed); if (s.S != null) { var q = Builder.FromRoad(s.R); if (q != null) q = q.Fit(-1); s.S = q ?? Builder.Move(s.S, s.L, s.R.TemplateCode); s.L = new Lap(s.S); } } else { s.P.Road = null; s.Kept = false; s.R = Make(s); } s.P.Road = s.R; }
            Put(b, s, key);
        }
        static TrackProject Own(TrackProject p) { return p.Clone(); }
        void Put(State before, State s, string key)
        {
            bool run = held == null && key != null && key == lastKey && (DateTime.Now - lastAt).TotalSeconds < 1.5; lastKey = key ?? ""; lastAt = DateTime.Now;
            if (held == null && !run) { back.Add(before); if (back.Count > 300) back.RemoveAt(0); }
            if (held == null) forth.Clear();
            if (key != "place") Leave(now.P.Theme, s.P.Theme);
            now = s; Version++; if (Changed != null) Changed(held != null);
        }
        public void End()
        {
            if (held == null) return; var b = held; held = null; if (ReferenceEquals(b, now)) return;
            back.Add(b); forth.Clear(); lastKey = ""; if (Changed != null) Changed(false);
        }
        public void Cancel() { if (held == null) return; Left = null; now = held; held = null; Version++; if (Changed != null) Changed(false); }
        public void Undo() { if (held != null) { Cancel(); return; } if (back.Count == 0) return; forth.Add(now); now = back[back.Count - 1]; back.RemoveAt(back.Count - 1); lastKey = ""; Version++; if (Changed != null) Changed(false); }
        public void Redo() { if (held != null || forth.Count == 0) return; back.Add(now); now = forth[forth.Count - 1]; forth.RemoveAt(forth.Count - 1); lastKey = ""; Version++; if (Changed != null) Changed(false); }

        // ---- the changes themselves -------------------------------------------------------------------------------------------
        // A bump of the size of 1 at the place, gone at reach metres.
        public static double Bump(double s, double at, double reach, double length, bool closed) { double d = Math.Abs(s - at); if (closed) d = Math.Min(d, length - d); if (d >= reach) return 0; double c = Math.Cos(d / reach * Math.PI / 2); return c * c; }
        public bool Raise(double at, double metres, double reach)
        {
            return Tune(delegate(Shape c, Lap l) { var h = (double[])c.H.Clone(); for (int i = 0; i < h.Length; i++) { h[i] += metres * Bump(l.Length * i / (c.Closed ? h.Length : h.Length - 1), at, reach, l.Length, c.Closed); if (c.Lies) h[i] = Math.Max(0, h[i]); } c.H = h; }, "raise");
        }
        public bool Widen(double at, double width, double reach)
        {
            return Tune(delegate(Shape c, Lap l) { var w = (double[])c.W.Clone(); double was = Shape.Sample(c.W, at, l.Length, c.Closed, 13); for (int i = 0; i < w.Length; i++) w[i] = Math.Max(Shape.MinWidth, Math.Min(Shape.MaxWidth, w[i] + (width - was) * Bump(l.Length * i / (c.Closed ? w.Length : w.Length - 1), at, reach, l.Length, c.Closed))); c.W = w; }, "widen");
        }
        public bool WidthAll(double width) { return Tune(delegate(Shape c, Lap l) { c.W = new[] { width }; }, "widthall"); }
        // 0..1: how hilly all of it is. On the scenery's own land: how closely the road follows that.
        public double Hilly { get { return S != null && S.Lies ? Math.Max(0, Math.Min(1, Math.Log10(S.Steep / 0.03))) : Math.Sqrt(Highest() / 130); } }
        public bool Roll(double v) { return Tune(delegate(Shape c, Lap l) { if (c.Lies) { c.H = new double[0]; c.Steep = 0.03 * Math.Pow(10, v); } else Builder.Hills(c, l, v * v * 130, P.Seed); }, "rolling"); }
        public bool Resize(double length)
        {
            double f = length / (held ?? now).L.Length;
            return Reshape(delegate(Shape c) { double x = 0, y = 0; foreach (var n in c.Nodes) { x += n.X; y += n.Y; } x /= c.Nodes.Count; y /= c.Nodes.Count; foreach (var n in c.Nodes) { n.X = x + (n.X - x) * f; n.Y = y + (n.Y - y) * f; n.R *= f; } if (c.LineAt > 0) c.LineAt = -1; if (c.Lies) c.Seat = Shape.Drawn; }, -1, true, "size");
        }
        // The other way round.
        public bool Turn()
        {
            if (S == null) return false; var c = S.Copy(); int i = c.IndexOf(c.StartNode), n = i < 0 ? -1 : c.Next(i); int id = n < 0 ? -1 : c.Nodes[n].Id; c.Nodes.Reverse(); c.StartNode = id; c.LineAt = -1; c.Zones = null; c.Bounds = null;
            var f = c.Fit(-1); if (f == null) return false; Lines.Drape(f, new Lap(f), R); return Replace(f, null);
        }
        // The start line, to the straight nearest to that place of the lap.
        public bool StartAt(double s)
        {
            var b = held ?? now; if (b.S == null || !b.S.Closed) return false; Part best = null; double least = double.MaxValue;
            foreach (var p in b.L.Parts) { if (p.Arc) continue; double d = s >= p.S0 && s <= p.S1 ? 0 : Math.Min(Math.Abs(s - p.S0), Math.Abs(s - p.S1)); if (d < least) { least = d; best = p; } }
            if (best == null) return false; double at = Math.Max(0, s - best.S0) + (best.Id == b.S.StartNode && best.S0 < 1 ? b.L.Before : 0); var q = best; return Reshape(delegate(Shape c) { c.StartNode = q.Id; c.LineAt = at; }, -1, true, "start");
        }
        public double Highest() { double a = 0, b = 0; if (R != null) { a = double.MinValue; b = double.MaxValue; foreach (var r in R.Rows) { a = Math.Max(a, r[7]); b = Math.Min(b, r[7]); } } return a - b; }
        // Corners a driver would count: slight bends have no number.
        public static bool Counts(Part p) { return p.Arc && Math.Abs(p.Turn) > 0.21; }
        public int Corners() { int n = 0; if (L != null) foreach (var p in L.Parts) if (Counts(p)) n++; return n; }
        public int Number(int id) { int n = 0; foreach (var p in L.Parts) if (Counts(p)) { n++; if (p.Id == id) return n; } return 0; }
    }

    // Lines that aren't drawn by hand: a stored road's, an old project's, the dice's.
    static class Lines
    {
        // Heights and widths of the new lap from the nearest place of rows that were there before.
        public static void Drape(Shape s, Lap l, StoredRoad r)
        {
            int n = Builder.Samples(l.Length), near = -1; s.H = new double[n]; s.W = new double[n]; int m = r.Closed ? r.N - 1 : r.N; s.Lies = false; s.Seat = Shape.There;
            for (int i = 0; i < n; i++)
            {
                double x, y, tx, ty, k, best = double.MaxValue; l.At(l.Length * i / (s.Closed ? n : n - 1), out x, out y, out tx, out ty, out k); int pick = 0;
                for (int j = 0; j < m; j++)
                {
                    var q = r.Rows[j]; double dx = q[6] - x, dy = -q[8] - y, d = dx * dx + dy * dy; if (near >= 0) { int a = Math.Abs(j - near); if (r.Closed) a = Math.Min(a, m - a); if (a > m / 8) d += 2e4; }
                    if (d < best) { best = d; pick = j; }
                }
                near = pick; var w = r.Rows[pick]; double ex = w[3] - w[9], ez = w[5] - w[11]; s.H[i] = w[7]; s.W[i] = Math.Max(Shape.MinWidth, Math.Min(Shape.MaxWidth, Math.Sqrt(ex * ex + ez * ez)));
            }
        }
        public static Shape Follow(StoredRoad r)
        {
            var line = new List<double[]>(); for (int i = 0; i < r.N; i++) line.Add(new double[] { r.Rows[i][6], -r.Rows[i][8] });
            foreach (double d in new[] { 0.25, 0.5, 1.0, 2.0 }) { var s = Stroke.Road(line, r.Closed, 13, d); if (s != null) { s.Place = r.TemplateCode; Drape(s, new Lap(s), r); return s; } }
            return null;
        }
        // A project from before the editor drew roads by hand: only its settings were kept, the line follows from them.
        public static Shape Old(TrackProject p)
        {
            var g = Generator.Build(p); var line = new List<double[]>(); for (int i = 0; i < g.N; i += 4) line.Add(new[] { g.X[i], g.Y[i] }); var s = Stroke.Road(line, p.Circuit, 13.5, 1); if (s == null) return null;
            int n = Builder.Samples(new Lap(s).Length); s.H = new double[n]; for (int i = 0; i < n; i++) s.H[i] = g.Z[(int)Math.Min(g.N - 1, (long)i * g.N / n)]; return s;
        }
        // The dice: a circuit from a number. km: about how long; curvy: 0..1.
        public static Shape Dice(uint seed, double km, double curvy)
        {
            for (uint k = 0; k < 40; k++)
            {
                var r = new Rng(Rng.Mix(seed, k)); var p = Outline(r, curvy); if (p == null) continue;
                double len = 0; int n = p.Count; for (int i = 0; i < n; i++) len += Far(p[i], p[(i + 1) % n]);
                double z = km * 1000 / (len * 0.93), a = r.Range(0, 6.283), ca = Math.Cos(a) * z, sa = Math.Sin(a) * z; var s = new Shape(); s.W = new[] { 12.5 + 3 * r.Next() };
                for (int i = 0; i < n; i++)
                {
                    double t = Math.Abs(Bend(p[(i + n - 1) % n], p[i], p[(i + 1) % n])), room = Math.Min(Far(p[(i + n - 1) % n], p[i]), Far(p[i], p[(i + 1) % n])) * z * 0.47 / Math.Max(0.05, Math.Tan(Math.Min(2.8, t) / 2));
                    double want = t > 1.9 ? r.Range(18, 42) : t > 1.0 ? r.Range(28, 105) : t > 0.5 ? r.Range(60, 200) : r.Range(120, 380); if (r.Next() < 0.18) want *= 2.4; want *= Math.Max(0.85, Math.Min(1.8, Math.Sqrt(km / 3.2)));
                    s.Add(p[i][0] * ca - p[i][1] * sa, p[i][0] * sa + p[i][1] * ca, Math.Max(Shape.Tightest(t), Math.Min(room, want))).Bank = r.Next() < 0.35 ? Math.Round(r.Range(2, 7)) : 0;
                }
                Stroke.StartHere(s); var f = s.Fit(-1); if (f == null) continue; var l = new Lap(f); if (Math.Abs(l.Length / 1000 - km) > km * 0.25 && k < 28) continue; if (f.Clear(l) < 34 && k < 34) continue;
                return f;
            }
            return null;
        }
        static double Far(double[] a, double[] b) { return Math.Sqrt((a[0] - b[0]) * (a[0] - b[0]) + (a[1] - b[1]) * (a[1] - b[1])); }
        static double Bend(double[] a, double[] b, double[] c) { return RoadGeometry.Angle(Math.Atan2(c[1] - b[1], c[0] - b[0]) - Math.Atan2(b[1] - a[1], b[0] - a[0])); }
        // How near two lines that don't meet come.
        static double Gap(double[] a, double[] b, double[] c, double[] d)
        {
            double r1 = Side(a, b, c), r2 = Side(a, b, d), r3 = Side(c, d, a), r4 = Side(c, d, b); if (r1 * r2 < 0 && r3 * r4 < 0) return 0;
            return Math.Min(Math.Min(To(a, c, d), To(b, c, d)), Math.Min(To(c, a, b), To(d, a, b)));
        }
        static double Side(double[] a, double[] b, double[] p) { return (b[0] - a[0]) * (p[1] - a[1]) - (b[1] - a[1]) * (p[0] - a[0]); }
        static double To(double[] p, double[] a, double[] b) { double dx = b[0] - a[0], dy = b[1] - a[1], u = Math.Max(0, Math.Min(1, ((p[0] - a[0]) * dx + (p[1] - a[1]) * dy) / Math.Max(1e-9, dx * dx + dy * dy))); return Far(p, new[] { a[0] + dx * u, a[1] + dy * u }); }
        static bool Good(List<double[]> p)
        {
            int n = p.Count; for (int i = 0; i < n; i++)
            {
                if (Far(p[i], p[(i + 1) % n]) < 0.085 || Math.Abs(Bend(p[(i + n - 1) % n], p[i], p[(i + 1) % n])) > 2.62) return false;
                for (int j = i + 2; j < n; j++) if ((j + 1) % n != i && Gap(p[i], p[(i + 1) % n], p[j], p[(j + 1) % n]) < 0.085) return false;
            }
            return true;
        }
        // The straights of a circuit: an outer loop, then stretches of it led inwards: a dent, a finger with two hairpins or a
        // square corner, a kink, a chicane.
        static List<double[]> Outline(Rng r, double curvy)
        {
            double flat = r.Range(0.5, 0.95); var c = new List<double[]>(); for (int i = 0; i < 8; i++) c.Add(new[] { r.Range(-1, 1), r.Range(-1, 1) * flat });
            c.Sort(delegate(double[] a, double[] b) { int q = a[0].CompareTo(b[0]); return q != 0 ? q : a[1].CompareTo(b[1]); });
            var h = new List<double[]>(); for (int pass = 0; pass < 2; pass++) { int low = h.Count; foreach (var q in c) { while (h.Count >= low + 2 && Side(h[h.Count - 2], h[h.Count - 1], q) <= 0) h.RemoveAt(h.Count - 1); h.Add(q); } h.RemoveAt(h.Count - 1); c.Reverse(); }
            for (int i = 0; i < h.Count && h.Count > 3; i++) if (Far(h[i], h[(i + 1) % h.Count]) < 0.34) { h.RemoveAt(i); i = -1; }
            if (h.Count < 3 || !Good(h)) return null;
            int want = (int)Math.Round(1 + 5 * curvy + r.Range(-0.5, 0.9)), done = 0;
            for (int go = 0; go < 60 && done < want; go++)
            {
                int n = h.Count, i = (int)(r.Next() * n) % n; for (int j = 0; j < n; j++) if (Far(h[j], h[(j + 1) % n]) > Far(h[i], h[(i + 1) % n]) * 1.25 && r.Next() < 0.5) i = j;
                double[] a = h[i], b = h[(i + 1) % n]; double l = Far(a, b); if (l < 0.36) continue; double ux = (b[0] - a[0]) / l, uy = (b[1] - a[1]) / l;
                Func<double, double, double[]> at = delegate(double u, double v) { return new[] { a[0] + ux * l * u - uy * v, a[1] + uy * l * u + ux * v }; };   // v: inwards
                var add = new List<double[]>(); double kind = r.Next(), m = r.Range(0.38, 0.62), sgn = r.Next() < 0.72 ? 1 : -1;
                if (kind < 0.36) add.Add(at(m, sgn * l * r.Range(0.18, 0.5)));
                else if (kind < 0.66) { double w = Math.Min(0.3, r.Range(0.11, 0.24) / l * 1.0), d = r.Range(0.22, 0.62); double lean = r.Range(-0.2, 0.2); add.Add(at(m - w, 0)); add.Add(at(m - w * 0.8 + lean, d)); add.Add(at(m + w * 0.8 + lean, d * r.Range(0.75, 1.2))); add.Add(at(m + w, r.Range(-0.02, 0.1))); }
                else if (kind < 0.84) { double w = r.Range(0.12, 0.2) / l, d = r.Range(0.1, 0.24); add.Add(at(m - w, 0)); add.Add(at(m + w, d)); if (r.Next() < 0.5) add.Add(at(Math.Min(0.86, m + w * 2.6), d * 0.9)); }
                else add.Add(at(m, sgn * r.Range(0.03, 0.08)));
                var t = new List<double[]>(h); t.InsertRange(i + 1, add); if (Good(t)) { h = t; done++; }
            }
            return h;
        }
        // A piece of the lap drawn anew: the line from one place of the road to another takes the place of what lies between.
        public static Shape Patch(Shape s, Lap l, StoredRoad was, IList<double[]> drawn)
        {
            double o1, o2, a = l.Nearest(drawn[0][0], drawn[0][1], out o1), b = l.Nearest(drawn[drawn.Count - 1][0], drawn[drawn.Count - 1][1], out o2); if (Math.Abs(o1) > 400 || Math.Abs(o2) > 400) return null;
            double fwd = l.Wrap(b - a); if (!s.Closed) fwd = b - a; bool with = s.Closed ? fwd <= l.Length / 2 : fwd >= 0; if (Math.Abs(s.Closed ? Math.Min(fwd, l.Length - fwd) : fwd) < 30) return null;
            var mid = new List<double[]>(drawn); if (!with) mid.Reverse(); double from = with ? b : a, to = with ? a : b;                      // the part that stays: from..to
            var line = new List<double[]>(); double x, y, tx, ty, k;
            if (s.Closed) { double keep = l.Wrap(to - from); for (double q = 12; q < keep - 12; q += 8) { l.At(l.Wrap(from + q), out x, out y, out tx, out ty, out k); line.Add(new[] { x, y }); } line.AddRange(mid); }
            else { double lo = Math.Min(a, b), hi = Math.Max(a, b); for (double q = 0; q < lo - 12; q += 8) { l.At(q, out x, out y, out tx, out ty, out k); line.Add(new[] { x, y }); } line.AddRange(mid); for (double q = hi + 12; q <= l.Length; q += 8) { l.At(q, out x, out y, out tx, out ty, out k); line.Add(new[] { x, y }); } }
            var n = Stroke.Road(line, s.Closed, 13, 0.5); if (n == null) return null; n.Place = s.Place; n.Steep = s.Steep; Drape(n, new Lap(n), was); return n;
        }
    }
}
