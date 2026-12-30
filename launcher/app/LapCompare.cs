// Lap comparison: two laps of a track over each other. The game keeps them (GT5_LAP_LINES, GT5\src\gt5_lapline.cpp), GT5\scripts\lap_lines.py
// says which there are. They are set against each other place by place: where was the other lap when it came by here?
using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Input;
using System.Windows.Media;

namespace Gt5Launcher
{
    // A lap's file: a point every five metres, the last one at the line.
    class LapFile
    {
        public int Ms, N; public bool Places, Pedals; public double Metres;
        public double[] T, D, X, Y, V, Brake; public int[] Gear;         // seconds, metres, metres, metres a second, 0..1
        public LapFile(int n) { N = n; T = new double[n]; D = new double[n]; X = new double[n]; Y = new double[n]; V = new double[n]; Brake = new double[n]; Gear = new int[n]; }
        public static LapFile Read(string file)
        {
            try
            {
                byte[] b = File.ReadAllBytes(file);
                if (b.Length < 52 || System.Text.Encoding.ASCII.GetString(b, 0, 8) != "GT5LAP1\n") return null;
                long n = BitConverter.ToUInt32(b, 44); if (n < 20 || b.Length != 52 + n * 20) return null;
                int flags = BitConverter.ToInt32(b, 12);
                var l = new LapFile((int)n) { Ms = BitConverter.ToInt32(b, 8), Metres = BitConverter.ToSingle(b, 40), Places = (flags & 4) == 0, Pedals = (flags & 8) == 0 };
                for (int i = 0, a = 48; i < n; i++, a += 20)
                {
                    l.T[i] = BitConverter.ToUInt32(b, a) / 1000.0; l.D[i] = i == n - 1 ? l.Metres : i * 5.0; l.X[i] = BitConverter.ToSingle(b, a + 4); l.Y[i] = BitConverter.ToSingle(b, a + 8);
                    l.V[i] = BitConverter.ToUInt16(b, a + 12) / 100.0; l.Brake[i] = b[a + 15] / 255.0; l.Gear[i] = b[a + 16];
                    if (double.IsNaN(l.X[i] + l.Y[i]) || Math.Abs(l.X[i]) > 1e6 || Math.Abs(l.Y[i]) > 1e6) return null;
                }
                return l;
            }
            catch (Exception) { return null; }
        }
    }

    // What the first lap has on the second, at every point of the first.
    class LapPair
    {
        public LapFile A, B; public bool Same = true;                    // Same: it is one track
        public double[] At;                                              // the place in B's points where A's point is
        public double[] Gap, Gain;                                       // seconds behind (+) or ahead (-) there; and how fast that changes, seconds a kilometre
        public static double Of(double[] v, double at) { int i = Math.Max(0, Math.Min(v.Length - 2, (int)at)); return v[i] + (v[i + 1] - v[i]) * Math.Max(0, Math.Min(1, at - i)); }
        public LapPair(LapFile a, LapFile b)
        {
            A = a; B = b; int n = a.N; At = new double[n]; Gap = new double[n]; Gain = new double[n];
            bool places = a.Places && b.Places; double far = 0, last = 0;
            for (int i = 0; i < n; i++)
            {
                double at = a.D[i] / a.Metres * b.Metres / 5;              // as far round as this one
                if (places && i > 0 && i < n - 1)
                {
                    // The nearest place of B's line, from a little before the last one on to 100 metres after it.
                    // Only where it goes the same way: the other side of a hairpin can be nearer than its own.
                    double near = double.MaxValue, best = double.MaxValue, hx = a.X[i + 1] - a.X[i - 1], hy = a.Y[i + 1] - a.Y[i - 1];
                    for (int j = Math.Max(0, (int)last - 2), end = Math.Min(b.N - 2, (int)last + 20); j <= end; j++)
                    {
                        double dx = b.X[j + 1] - b.X[j], dy = b.Y[j + 1] - b.Y[j], w = dx * dx + dy * dy;
                        double f = w > 0 ? Math.Max(0, Math.Min(1, ((a.X[i] - b.X[j]) * dx + (a.Y[i] - b.Y[j]) * dy) / w)) : 0;
                        double x = a.X[i] - b.X[j] - dx * f, y = a.Y[i] - b.Y[j] - dy * f, r = x * x + y * y;
                        if (dx * hx + dy * hy < 0) continue;
                        double cost = r + Math.Pow(j + f - last - 1, 2) * 0.5;          // and rather one step on than ten
                        if (cost < best) { best = cost; near = r; at = j + f; }
                    }
                    if (best == double.MaxValue) { at = last + 1; near = 900; }
                    far += Math.Sqrt(near);
                    at = Math.Max(at, last);
                }
                if (i == 0) at = 0; else if (i == n - 1) at = b.N - 1;
                At[i] = last = Math.Min(at, b.N - 1);
                Gap[i] = a.T[i] - Of(b.T, At[i]);
            }
            Gap[n - 1] = (a.Ms - b.Ms) / 1000.0;
            Same = places ? far / n < 25 : Math.Abs(a.Metres - b.Metres) < 0.1 * a.Metres;
            for (int i = 0; i < n; i++) { int p = Math.Max(0, i - 8), q = Math.Min(n - 1, i + 8); Gain[i] = (Gap[q] - Gap[p]) / Math.Max(1, a.D[q] - a.D[p]) * 1000; }
        }
    }

    // The drawing: the track at the left, speed, brakes and time at the right. The mouse, or left and right, go along the lap.
    class LapView : Stop
    {
        public LapPair P; public bool Miles; public string Speed = "", Brakes = "", Time = "", Km = "km";
        static readonly Color Win = Ui.Rgb(0x2CC5A6), Lose = Ui.CRed, Even = Ui.Rgb(0x565C68);
        public static readonly Brush One = Ui.Text, Two = Fixed(Ui.Rgb(0x5AA9FF));
        double at = -1;                                                   // metres; -1: nowhere
        public LapView() { Presses = false; Cursor = Cursors.Cross; ClipToBounds = true; }
        static Brush Fixed(Color c) { var b = new SolidColorBrush(c); b.Freeze(); return b; }
        public double At { get { return at; } set { at = value; InvalidateVisual(); } }
        public override bool On(NavKey k)
        {
            if (P == null || (k != NavKey.Left && k != NavKey.Right)) return false;
            double step = P.A.Metres / 100; At = at < 0 ? P.A.Metres / 2 : Math.Max(0, Math.Min(P.A.Metres, at + (k == NavKey.Right ? step : -step)));
            return true;
        }
        protected override void Look() { base.Look(); if (mark && at < 0 && P != null) At = P.A.Metres / 2; }
        protected override void OnMouseMove(MouseEventArgs e)
        {
            base.OnMouseMove(e); if (P == null) return;
            Point m = e.GetPosition(this); Rect c = chart, t = map;
            if (m.X >= c.Left - 6 && m.X <= c.Right + 6) At = Math.Max(0, Math.Min(1, (m.X - c.Left) / c.Width)) * P.A.Metres;
            else if (P.A.Places && t.Contains(m))
            {
                int near = 0; double low = double.MaxValue;
                for (int i = 0; i < P.A.N; i++) { Point q = place(P.A.X[i], P.A.Y[i]); double r = (q - m).LengthSquared; if (r < low) { low = r; near = i; } }
                if (low < 1600) At = P.A.D[near];
            }
        }
        protected override void OnMouseLeave(MouseEventArgs e) { base.OnMouseLeave(e); if (!mark) At = -1; }

        Rect chart, map; Func<double, double, Point> place;
        static FormattedText Words(string s, double size, Brush b, bool bold)
        {
#pragma warning disable 618
            return new FormattedText(s, CultureInfo.CurrentCulture, FlowDirection.LeftToRight, new Typeface(Ui.Font, FontStyles.Normal, bold ? FontWeights.SemiBold : FontWeights.Normal, FontStretches.Normal), size, b);
#pragma warning restore 618
        }
        // x: the left edge (0), the middle (0.5) or the right one (1) of the words.
        static double Put(DrawingContext g, string s, double size, Brush b, double x, double y, double where, bool bold = false) { var t = Words(s, size, b, bold); g.DrawText(t, new Point(x - t.WidthIncludingTrailingWhitespace * where, y)); return t.WidthIncludingTrailingWhitespace; }
        static Pen Of(Brush b, double w) { var p = new Pen(b, w) { LineJoin = PenLineJoin.Round, StartLineCap = PenLineCap.Round, EndLineCap = PenLineCap.Round }; p.Freeze(); return p; }
        static Geometry Curve(int n, Func<int, Point> at)
        {
            var g = new StreamGeometry(); using (var c = g.Open()) { c.BeginFigure(at(0), false, false); for (int i = 1; i < n; i++) c.LineTo(at(i), true, true); } g.Freeze(); return g;
        }
        public static string Sign(double s) { return (s < 0 ? "\u2212" : "+") + Math.Abs(s).ToString("0.000", CultureInfo.CurrentCulture); }
        static Brush Of(double gain) { return gain < 0 ? new SolidColorBrush(Win) : new SolidColorBrush(Lose); }

        protected override void OnRender(DrawingContext g)
        {
            base.OnRender(g);
            double w = ActualWidth, h = ActualHeight; if (P == null || w < 300 || h < 200) return;
            var a = P.A; var b = P.B; int n = a.N;
            double left = a.Places ? Math.Round(w * 0.36) : 0;
            map = new Rect(16, 14, Math.Max(1, left - 32), h - 28);
            double x0 = left + 46, x1 = w - 18, top = 50, low = h - 26, room = low - top;
            var speed = new Rect(x0, top, x1 - x0, Math.Round(room * 0.52)); chart = speed;
            var brake = new Rect(x0, speed.Bottom + 30, speed.Width, 34); var time = new Rect(x0, brake.Bottom + 30, speed.Width, low - brake.Bottom - 30);
            Func<double, double> X = delegate (double d) { return speed.Left + d / a.Metres * speed.Width; };

            if (a.Places)
            {
                double lx = double.MaxValue, hx = double.MinValue, ly = lx, hy = hx;
                for (int i = 0; i < n; i++) { lx = Math.Min(lx, a.X[i]); hx = Math.Max(hx, a.X[i]); ly = Math.Min(ly, a.Y[i]); hy = Math.Max(hy, a.Y[i]); }
                double k = Math.Min(map.Width / Math.Max(1, hx - lx), map.Height / Math.Max(1, hy - ly)), mx = map.Left + map.Width / 2, my = map.Top + map.Height / 2;
                place = delegate (double x, double y) { return new Point(mx + (x - (lx + hx) / 2) * k, my - (y - (ly + hy) / 2) * k); };      // seen from above
                g.DrawGeometry(null, Of(Ui.Card, 13), Curve(n, delegate (int i) { return place(a.X[i], a.Y[i]); }));
                // Strongest where most is won or lost: nine tenths of the lap are weaker than that.
                var s = new double[n]; for (int i = 0; i < n; i++) s[i] = Math.Abs(P.Gain[i]); Array.Sort(s); double full = Math.Max(0.2, s[(int)(n * 0.9)]);
                Color was = Even; int from = 0;
                for (int i = 0; i <= n - 1; i++)
                {
                    double q = Math.Round(Math.Min(1, Math.Abs(P.Gain[i]) / full) * 6) / 6; Color to = P.Gain[i] < 0 ? Win : Lose;
                    Color c = Color.FromRgb((byte)(Even.R + (to.R - Even.R) * q), (byte)(Even.G + (to.G - Even.G) * q), (byte)(Even.B + (to.B - Even.B) * q));
                    if (i == 0) was = c; if (c == was && i < n - 1) continue;
                    int first = from; g.DrawGeometry(null, Of(new SolidColorBrush(was), 5.5), Curve(i - first + 1, delegate (int j) { return place(a.X[first + j], a.Y[first + j]); }));
                    was = c; from = i;
                }
                Point p0 = place(a.X[0], a.Y[0]), p1 = place(a.X[2], a.Y[2]); Vector d = p1 - p0; if (d.Length > 0) { d.Normalize(); d *= 11; g.DrawLine(Of(Ui.Text, 2.5), new Point(p0.X - d.Y, p0.Y + d.X), new Point(p0.X + d.Y, p0.Y - d.X)); }
            }

            // Kilometres (or miles) below, speeds at the left.
            var thin = new Pen(Ui.Line, 1); double unit = Miles ? 1609.344 : 1000, every = unit * (a.Metres / unit > 12 ? 2 : a.Metres / unit > 4 ? 1 : 0.5);
            for (double m = every; m < a.Metres - every * 0.2; m += every)
            {
                double x = Math.Round(X(m)) + 0.5; g.DrawLine(thin, new Point(x, speed.Top), new Point(x, time.Bottom));
                Put(g, (m / unit).ToString("0.#", CultureInfo.CurrentCulture), 11.5, Ui.Dim, x, time.Bottom + 6, 0.5);
            }
            Put(g, Km, 11.5, Ui.Dim, x1, time.Bottom + 6, 1);
            double vs = Miles ? 2.2369363 : 3.6, most = 0; foreach (double v in a.V) most = Math.Max(most, v * vs); foreach (double v in b.V) most = Math.Max(most, v * vs);
            most = Math.Max(50, most * 1.04); double line = most > 220 ? 100 : 50;
            Func<double, double> Y = delegate (double v) { return speed.Bottom - v * vs / most * speed.Height; };
            for (double v = 0; v < most; v += line) { double y = Math.Round(Y(v / vs)) + 0.5; g.DrawLine(thin, new Point(x0, y), new Point(x1, y)); Put(g, v.ToString("0"), 11.5, Ui.Dim, x0 - 8, y - 8, 1); }
            Put(g, Speed, 12.5, Ui.Dim, x0, 26, 0);
            g.DrawGeometry(null, Of(Two, 1.8), Curve(n, delegate (int i) { return new Point(X(a.D[i]), Y(LapPair.Of(b.V, P.At[i]))); }));
            g.DrawGeometry(null, Of(One, 1.8), Curve(n, delegate (int i) { return new Point(X(a.D[i]), Y(a.V[i])); }));

            // The brakes: this lap's above the line, the other one's below it.
            Put(g, Brakes, 12.5, Ui.Dim, x0, brake.Top - 20, 0);
            double mid = brake.Top + brake.Height / 2; g.DrawLine(thin, new Point(x0, mid + 0.5), new Point(x1, mid + 0.5));
            if (a.Pedals) g.DrawGeometry(One, null, Area(n, X, delegate (int i) { return mid - a.Brake[i] * brake.Height / 2; }, mid));
            if (b.Pedals) g.DrawGeometry(Two, null, Area(n, X, delegate (int i) { return mid + 1 + LapPair.Of(b.Brake, P.At[i]) * brake.Height / 2; }, mid + 1));

            // The time: what is above the line is behind.
            double span = 0.1; foreach (double t in P.Gap) span = Math.Max(span, Math.Abs(t)); span *= 1.12;
            double zero = Math.Round(time.Top + time.Height / 2) + 0.5; Func<double, double> Z = delegate (double t) { return zero - t / span * time.Height / 2; };
            Put(g, Time, 12.5, Ui.Dim, x0, time.Top - 20, 0);
            g.DrawGeometry(new SolidColorBrush(Lose) { Opacity = 0.55 }, null, Area(n, X, delegate (int i) { return Z(Math.Max(0, P.Gap[i])); }, zero));
            g.DrawGeometry(new SolidColorBrush(Win) { Opacity = 0.55 }, null, Area(n, X, delegate (int i) { return Z(Math.Min(0, P.Gap[i])); }, zero));
            g.DrawLine(new Pen(Ui.Off, 1), new Point(x0, zero), new Point(x1, zero));
            g.DrawGeometry(null, Of(One, 1.6), Curve(n, delegate (int i) { return new Point(X(a.D[i]), Z(P.Gap[i])); }));
            double tick = span > 4 ? 2 : span > 1.6 ? 1 : span > 0.7 ? 0.5 : span > 0.3 ? 0.2 : 0.1;
            foreach (double t in new[] { tick, -tick }) Put(g, (t > 0 ? "+" : "\u2212") + tick.ToString("0.0", CultureInfo.CurrentCulture), 11.5, Ui.Dim, x0 - 8, Z(t) - 8, 1);

            // Where one is: both speeds, both gears, the time.
            double end = x1, dist = at < 0 ? a.Metres : at, gap = at < 0 ? P.Gap[n - 1] : LapPair.Of(P.Gap, PointAt(at));
            end -= Put(g, Sign(gap) + " s", 15, Of(gap), end, 22, 1, true) + 22;
            if (at < 0) return;
            double i0 = PointAt(at), j0 = LapPair.Of(P.At, i0); double px = X(at);
            g.DrawLine(new Pen(Ui.Dim, 1), new Point(px, speed.Top), new Point(px, time.Bottom));
            g.DrawEllipse(Two, null, new Point(px, Y(LapPair.Of(b.V, j0))), 4, 4); g.DrawEllipse(One, null, new Point(px, Y(LapPair.Of(a.V, i0))), 4, 4);
            g.DrawEllipse(One, null, new Point(px, Z(gap)), 4, 4);
            end -= Put(g, Now(b, j0, vs), 14, Two, end, 23, 1, true) + 16; end -= Put(g, Now(a, i0, vs), 14, One, end, 23, 1, true) + 22;
            Put(g, (dist / unit).ToString("0.00", CultureInfo.CurrentCulture) + " " + Km, 14, Ui.Dim, end, 23, 1);
            if (a.Places)
            {
                Point m = place(LapPair.Of(a.X, i0), LapPair.Of(a.Y, i0)); g.DrawEllipse(Ui.Bg, Of(One, 2.5), m, 7, 7);
                if (b.Places)
                {
                    // Where the other lap was at the same time.
                    double t = LapPair.Of(a.T, i0); int k = Array.BinarySearch(b.T, t); if (k < 0) k = Math.Max(0, ~k - 1);
                    if (k < b.N - 1) { double u = k + (b.T[k + 1] > b.T[k] ? (t - b.T[k]) / (b.T[k + 1] - b.T[k]) : 0); g.DrawEllipse(Ui.Bg, Of(Two, 2.5), place(LapPair.Of(b.X, u), LapPair.Of(b.Y, u)), 6, 6); }
                }
            }
        }
        double PointAt(double metres) { int n = P.A.N; double last = (n - 2) * 5.0; return metres <= last ? metres / 5 : n - 2 + (metres - last) / Math.Max(0.01, P.A.Metres - last); }
        static string Now(LapFile l, double at, double vs) { int gear = l.Gear[Math.Max(0, Math.Min(l.N - 1, (int)Math.Round(at)))]; return (LapPair.Of(l.V, at) * vs).ToString("0") + (l.Pedals ? "  /  " + (gear == 0 ? "R" : gear.ToString()) : ""); }
        Geometry Area(int n, Func<double, double> X, Func<int, double> y, double zero)
        {
            var g = new StreamGeometry(); var a = P.A;
            using (var c = g.Open()) { c.BeginFigure(new Point(X(0), zero), true, true); for (int i = 0; i < n; i++) c.LineTo(new Point(X(a.D[i]), y(i)), false, false); c.LineTo(new Point(X(a.Metres), zero), false, false); }
            g.Freeze(); return g;
        }
    }

    // A list of the window's that is a place of its own for the keys: Ok opens it, left and right go on to the next one.
    class DropStop : Stop
    {
        readonly Drop d;
        public DropStop(Drop d, string say) { this.d = d; Say = say; Presses = false; Child = d; d.Width = double.NaN; d.HorizontalAlignment = HorizontalAlignment.Stretch; CornerRadius = new CornerRadius(7); }
        public override bool On(NavKey k) { if (k != NavKey.Ok) return false; d.Open(); return true; }
    }

    static class LapCompare
    {
        const string Py = "lap_lines.py", Key = "GT5_LAP_LINES", Files = "GT5 lap|*.lap";
        static Shell S; static Border place;
        static List<Dictionary<string, object>> tracks = new List<Dictionary<string, object>>(); static int track; static int[] lap = new int[2];
        static Func<string, LapFile> read = LapFile.Read;

        public static void Open(Shell s)
        {
            S = s; place = new Border(); read = LapFile.Read; tracks.Clear();
            s.Sheet2(T.Get("lc"), place, 1180, 760, delegate { place = null; });
            List("");
        }
        static bool On { get { return S.A.S.Get(Key) == "1"; } set { S.A.S.Set(Key, value ? "1" : ""); S.A.Saved(Key); } }
        // show: the track to begin with (its number), "": the one driven last.
        static void List(string show)
        {
            S.A.Saves.Ask(Py, new[] { "list" }, delegate (Answer a) { if (a.Ok) Stand(ModTools.Rows(a.R, "tracks"), show); else if (a.Why != "look") { S.A.Say(Line(a)); Stand(new List<Dictionary<string, object>>(), ""); } });
        }
        static string Line(Answer a) { return T.Has("lc.f." + a.Why) ? T.Get("lc.f." + a.Why) : SaveWork.Line(a); }
        static List<Dictionary<string, object>> Laps { get { return ModTools.Rows(tracks[track], "laps"); } }

        static void Stand(List<Dictionary<string, object>> l, string show)
        {
            if (place == null) return;
            tracks = l; track = Math.Max(0, l.FindIndex(delegate (Dictionary<string, object> x) { return ModTools.Str(x, "id") == show; }));
            First(); Fill(0);
        }
        // The lap driven last against the best of the others.
        static void First()
        {
            lap[0] = lap[1] = 0; if (tracks.Count == 0) return;
            var l = Laps; double late = -1;
            for (int i = 0; i < l.Count; i++) { double w = Num(l[i], "when"); if (!ModTools.True(l[i], "ghost") && !ModTools.True(l[i], "friend") && w > late) { late = w; lap[0] = i; } }
            lap[1] = lap[0] == 0 && l.Count > 1 ? 1 : 0;
        }
        static double Num(Dictionary<string, object> d, string k) { double v; return double.TryParse(ModTools.Str(d, k), NumberStyles.Float, CultureInfo.InvariantCulture, out v) ? v : 0; }
        static string Time(double ms) { return string.Format(CultureInfo.InvariantCulture, "{0}:{1:00.000}", (int)(ms / 60000), ms % 60000 / 1000); }
        static string Name(Dictionary<string, object> x)
        {
            string s = Time(Num(x, "ms")), car = ModTools.Str(x, "car"); if (car != "") s += "   " + car;
            if (ModTools.True(x, "changed")) s += "   " + T.Get("lc.mods");
            if (ModTools.True(x, "ghost")) return s + "   " + T.Get("lc.ghost");
            if (ModTools.True(x, "friend")) return s + "   " + T.Get("lc.friend");
            try { return s + "   " + new DateTime(1970, 1, 1, 0, 0, 0, DateTimeKind.Utc).AddSeconds(Num(x, "when")).ToLocalTime().ToString("d", CultureInfo.CurrentCulture); } catch (Exception) { return s; }
        }

        // stop: which place the keys are on afterwards.
        static void Fill(int stop)
        {
            if (place == null) return;
            bool keys = S.ByKeys; FrameworkElement all;
            if (tracks.Count == 0)
            {
                var none = new Nothing(T.Get(On ? "lc.none" : "lc.off"), On ? new Btn(T.Get("lc.add"), Look2.Plain, Add) : new Btn(T.Get("lc.on"), Look2.Main, delegate { On = true; Fill(0); }));
                all = none;
            }
            else
            {
                var d = new DockPanel(); var top = new Grid { Margin = new Thickness(0, 0, 0, 12) }; DockPanel.SetDock(top, Dock.Top); d.Children.Add(top);
                foreach (double w in new[] { 0.8, 1.0, 1.0, 0.0 }) top.ColumnDefinitions.Add(new ColumnDefinition { Width = w == 0 ? GridLength.Auto : new GridLength(w, GridUnitType.Star) });
                var names = new List<string>(); foreach (var x in tracks) names.Add(ModTools.Str(x, "name") == "" ? "?" : ModTools.Str(x, "name"));
                var laps = new List<string>(); foreach (var x in Laps) laps.Add(Name(x));
                Head(top, 0, T.Get("lc.track"), null, names, track, delegate (int i) { track = i; First(); Fill(0); });
                Head(top, 1, T.Get("lc.one"), LapView.One, laps, lap[0], delegate (int i) { lap[0] = i; Fill(1); });
                Head(top, 2, T.Get("lc.two"), LapView.Two, laps, lap[1], delegate (int i) { lap[1] = i; Fill(2); });
                IconBtn more = null; more = new IconBtn(Ui.Dots, T.Get("more"), 36, delegate { var r = Ui.Where(more, S); S.OpenMenu(new Rect(r.Right - 260, r.Top, 260, r.Height), 260, More()); }) { VerticalAlignment = VerticalAlignment.Bottom, Margin = new Thickness(6, 0, 0, 1) };
                Grid.SetColumn(more, 3); top.Children.Add(more);
                LapFile a = read(ModTools.Str(Laps[lap[0]], "file")), b = lap[0] == lap[1] ? a : read(ModTools.Str(Laps[lap[1]], "file"));
                var pair = a != null && b != null ? new LapPair(a, b) : null;
                if (pair == null || !pair.Same) d.Children.Add(new Nothing(T.Get(pair == null ? "lc.f.notlap" : "lc.other"), null));
                else
                {
                    string g = S.A.S.Get("GT5_UNIT_SPEED"), lang = S.A.S.Get("PS3_LANG").Trim(); if (lang == "") lang = T.WindowsGame();
                    bool miles = g == "mph" || (g == "" && Array.IndexOf(new[] { "en", "en-gb", "fi", "sv", "da", "no", "tr" }, lang) >= 0);         // as the game itself
                    d.Children.Add(new LapView { P = pair, Miles = miles, Say = T.Get("lc"), Background = Ui.None, Speed = T.Get("lc.speed") + "  " + T.Get(miles ? "lc.mph" : "lc.kmh"), Brakes = T.Get("lc.brakes"), Time = T.Get("lc.time"), Km = T.Get(miles ? "lc.mi" : "lc.km") });
                }
                all = d;
            }
            place.Child = all; S.Settle();
            var stops = new List<Stop>(); Ui.Stops(all, stops);
            if (S.Layers <= 1 && stops.Count > 0) S.Put(stops[Math.Min(stop, stops.Count - 1)], keys);
        }
        static void Head(Grid top, int column, string word, Brush dot, List<string> names, int at, Action<int> pick)
        {
            var p = new StackPanel { Margin = new Thickness(column == 0 ? 0 : 10, 0, 0, 0) }; Grid.SetColumn(p, column); top.Children.Add(p);
            var h = new StackPanel { Orientation = Orientation.Horizontal, Margin = new Thickness(2, 0, 0, 5) };
            if (dot != null) h.Children.Add(new Border { Width = 9, Height = 9, CornerRadius = new CornerRadius(4.5), Background = dot, Margin = new Thickness(0, 1, 7, 0), VerticalAlignment = VerticalAlignment.Center });
            h.Children.Add(Ui.Label(word, 12.5, Ui.Dim)); p.Children.Add(h);
            var d = new Drop(names.ToArray(), at, ""); d.Changed += pick; p.Children.Add(new DropStop(d, word));
        }
        static List<Entry> More()
        {
            return new List<Entry> { new Entry(T.Get("lc.on"), delegate { On = !On; }, delegate { return T.Get(On ? "on" : "off"); }), new Entry(T.Get("lc.add"), Add), new Entry(T.Get("lc.share"), Share) };
        }
        static void Add()
        {
            string f = Files2.One(Files); if (f == null) return;
            S.A.Saves.Ask(Py, new[] { "add", f }, delegate (Answer a) { if (a.Ok) List(ModTools.Str(a.R, "id")); else if (a.Why != "look") S.A.Say(Line(a)); });
        }
        static void Share()
        {
            var x = Laps[lap[0]]; string to = Files2.Save(Files, ModTools.Str(tracks[track], "name") + " " + Time(Num(x, "ms")).Replace(':', '.') + ".lap"); if (to == null) return;
            try { File.Copy(ModTools.Str(x, "file"), to, true); Files2.Show(to); } catch (Exception e) { ProblemReport.Log(S.A.P, "a lap couldn't be copied: " + e.Message); S.A.Say(T.Get("lc.f.lapio")); }
        }

        // For the pictures: two laps nobody drove, on a track there isn't.
        public static LapFile Made(double corners, double off, int brakes)
        {
            const int n = 901; var l = new LapFile(n) { Places = true, Pedals = true }; double t = 0;
            for (int i = 0; i < n; i++)
            {
                double u = 2 * Math.PI * i / (n - 1), s = 0.5 + 0.5 * Math.Sin(5 * u + 0.7) * Math.Cos(2 * u + 0.4), x, y;
                x = 620 * Math.Cos(u) + 150 * Math.Cos(2 * u + 0.6) + 34 * Math.Sin(5 * u); y = 400 * Math.Sin(u) + 95 * Math.Sin(3 * u + 0.5) + 30 * Math.Cos(5 * u); double lr = off * Math.Sin(7 * u);
                l.X[i] = x + lr; l.Y[i] = y - lr; l.V[i] = 24 + 48 * s * (1 + corners * Math.Sin(3 * u + 1)) + corners * 40 * Math.Cos(4 * u); l.D[i] = i * 5; l.Gear[i] = 2 + (int)(l.V[i] / 17);
                double slow = Math.Cos(5 * u + 0.7 + brakes * 0.01); l.Brake[i] = slow < -0.55 && s > 0.2 ? Math.Min(1, (-slow - 0.55) * 4) : 0;
                l.T[i] = t; t += 5 / l.V[i];
            }
            l.Metres = l.D[n - 1]; l.Ms = (int)(l.T[n - 1] * 1000); return l;
        }
        public static void Show(Shell s, Action<string> shot)
        {
            string was = s.A.S.Get(Key); LapFile a = Made(0.07, 2, 0), b = Made(-0.06, -2, 14);
            Func<string, List<Dictionary<string, object>>> rows = delegate (string j) { return ModTools.Rows(ModTools.Json("{\"t\":" + j + "}"), "t"); };
            string laps = "[{\"id\":\"1\",\"name\":\"Deep Forest\",\"laps\":[{\"ms\":" + b.Ms + ",\"car\":\"Mazda RX-7 '02\",\"friend\":true,\"when\":1798390000,\"file\":\"b\"},{\"ms\":" + a.Ms + ",\"car\":\"Honda S2000 '06\",\"when\":1798394400,\"file\":\"a\"}]}]";
            foreach (string on in new[] { "", "1" }) { s.A.S.Set(Key, on); Open(s); Stand(new List<Dictionary<string, object>>(), ""); shot(on == "" ? "laps_off" : "laps_none"); s.CloseAll(); }
            Open(s); read = delegate (string f) { return f == "a" ? a : b; }; Stand(rows(laps), ""); shot("laps");
            var v = new List<Stop>(); Ui.Stops(place, v); var view = v.Find(delegate (Stop x) { return x is LapView; }) as LapView;
            if (view != null) { s.Put(view, true); view.At = 1510; shot("laps_at"); }
            s.OpenMenu(new Rect(700, 120, 260, 36), 260, More()); shot("laps_menu"); s.CloseAll();
            Open(s); read = delegate (string f) { return f == "a" ? a : b; }; a.Places = false; Stand(rows(laps), ""); shot("laps_noplaces"); s.CloseAll();
            s.A.S.Set(Key, was); read = LapFile.Read;
        }
    }
}
