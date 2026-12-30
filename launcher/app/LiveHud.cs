// The race display's own parts on a race that goes on: the radar, the spotter's lights, the engineer's card, the extra boxes, the drift
// score. Drawn as the game draws them (GT5/src/menu: gt5_menu_ui.cpp, gt5_spotter_ui.h, gt5_drift_ui.cpp), twice as large.
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Globalization;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Input;
using System.Windows.Media;
using System.Windows.Threading;

namespace Gt5Launcher
{
    // A drawing of 960 x 540 that moves while it can be seen. At: the moment shown where nothing moves.
    abstract class Moving : FrameworkElement
    {
        public double At = 2.35; double from; readonly Stopwatch w = new Stopwatch(); readonly DispatcherTimer timer = new DispatcherTimer(DispatcherPriority.Background) { Interval = TimeSpan.FromMilliseconds(33) };
        protected Moving()
        {
            from = At; ClipToBounds = true;
            timer.Tick += delegate { var win = Window.GetWindow(this); if (win == null || !win.IsActive) { w.Stop(); return; } w.Start(); InvalidateVisual(); };
            IsVisibleChanged += delegate { if (IsVisible && !Ui.Still) timer.Start(); else { timer.Stop(); w.Stop(); } };
            Unloaded += delegate { timer.Stop(); w.Stop(); };
        }
        public double Now { get { return Ui.Still ? At : from + w.Elapsed.TotalSeconds; } set { from = value; w.Reset(); InvalidateVisual(); } }
        protected override void OnRender(DrawingContext dc)
        {
            double k = ActualWidth / Scene.W; if (k <= 0) return;
            dc.PushClip(new RectangleGeometry(new Rect(0, 0, ActualWidth, ActualHeight))); dc.PushTransform(new ScaleTransform(k, k)); Draw(dc, Now); dc.Pop(); dc.Pop();
        }
        protected abstract void Draw(DrawingContext dc, double t);

        // -- what the drawings are made of --
        public static Brush Ink(int rgb, double a) { var c = Ui.Rgb(rgb); c.A = (byte)Math.Round(255 * Math.Max(0, Math.Min(1, a))); var b = new SolidColorBrush(c); b.Freeze(); return b; }
        public static Brush Ink(Color c, double a) { c.A = (byte)Math.Round(255 * Math.Max(0, Math.Min(1, a))); var b = new SolidColorBrush(c); b.Freeze(); return b; }
        public static double Unit(double v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
        public static double Soft(double v) { v = Unit(v); return v * v * (3 - 2 * v); }
        public static Color Mix(Color a, Color b, double u) { u = Unit(u); return Color.FromRgb((byte)(a.R + (b.R - a.R) * u), (byte)(a.G + (b.G - a.G) * u), (byte)(a.B + (b.B - a.B) * u)); }
        public static FormattedText Words(string s, double size, Brush b, bool bold, double most)
        {
#pragma warning disable 618
            var f = new FormattedText(s, CultureInfo.CurrentCulture, FlowDirection.LeftToRight, new Typeface(Ui.Font, FontStyles.Normal, bold ? FontWeights.SemiBold : FontWeights.Normal, FontStretches.Normal), size, b);
#pragma warning restore 618
            if (most > 0) f.MaxTextWidth = most; return f;
        }
        // where: 0 x is the left edge, 0.5 the middle, 1 the right one. Returns the width.
        public static double Say(DrawingContext dc, string s, double size, Brush b, double x, double y, double where, bool bold) { var f = Words(s, size, b, bold, 0); dc.DrawText(f, new Point(x - f.WidthIncludingTrailingWhitespace * where, y)); return f.WidthIncludingTrailingWhitespace; }
        // Part of a ring, clockwise from the angle a to b (radians, 0 at the right).
        public static void Arc(DrawingContext dc, Point c, double r, double a, double b, Brush ink, double wide)
        {
            if (b - a < 0.001) return; var g = new StreamGeometry();
            using (var x = g.Open()) { x.BeginFigure(new Point(c.X + Math.Cos(a) * r, c.Y + Math.Sin(a) * r), false, false); x.ArcTo(new Point(c.X + Math.Cos(b) * r, c.Y + Math.Sin(b) * r), new Size(r, r), 0, b - a > Math.PI, SweepDirection.Clockwise, true, false); }
            g.Freeze(); var p = new Pen(ink, wide); p.Freeze(); dc.DrawGeometry(null, p, g);
        }
        public static void Box(DrawingContext dc, double x, double y, double w, double h, double a) { dc.DrawRoundedRectangle(Ink(0x080A0E, a), null, new Rect(x, y, w, h), 6, 6); }
    }

    struct Other { public double Ahead, Right; public int Paint; public Other(double a, double r, int p) { Ahead = a; Right = r; Paint = p; } }

    // The race all of them are shown on: one car comes from behind and goes by at the left, one falls back at the right.
    static class Racers
    {
        public const double Round = 9;
        public static List<Other> At(double t, bool few)
        {
            t %= Round; var l = new List<Other> { new Other(-14 + 6 * t, -2.75, 0xC4342B), new Other(40 - 6.2 * t, 2.85, 0x2B63B5) };
            if (!few) { double s = Math.Sin(t * 2 * Math.PI / Round); l.Add(new Other(11.5 + 1.4 * s, 0.25, 0xF0B429)); l.Add(new Other(-12 - 1.2 * s, 0.9, 0x3F8F5B)); }
            return l;
        }
        // 1: about to touch, 0 or less: not close (gt5_menu_ui.cpp: radar_close).
        public static double Close(Other o) { return 1 - Math.Max(Math.Max(Math.Abs(o.Ahead) - 4.6, 0) / 4, Math.Max(Math.Abs(o.Right) - 1.9, 0) / 1.6); }
        // The cars as the player's camera sees them, six metres behind their own.
        public static void Draw(DrawingContext dc, List<Other> cars, bool wet)
        {
            var l = new List<Other>(cars); l.Sort(delegate (Other a, Other b) { return b.Ahead.CompareTo(a.Ahead); }); bool own = false;
            foreach (var o in l)
            {
                if (!own && o.Ahead < 0) { Own(dc, wet); own = true; }
                double d = o.Ahead + 6; if (d < 1.2 || o.Ahead > 39) continue; double s = 6 / d, y = 238 + 232 * s, u = Unit((y - 238) / 302), far = 1 - u;
                double x = 480 - 150 * far * far * far - 10 * s + o.Right * 108 * s; if (o.Ahead > 32) dc.PushOpacity((39 - o.Ahead) / 7);
                Scene.Car(dc, x, y, 2.05 * s, o.Paint, wet, 0); if (o.Ahead > 32) dc.Pop();
            }
            if (!own) Own(dc, wet);
        }
        static double Unit(double v) { return Moving.Unit(v); }
        static void Own(DrawingContext dc, bool wet) { Scene.Car(dc, 470, 470, 2.05, 0xE9E7E1, wet, 1); }
    }

    static class RadarPicture
    {
        static readonly Color Calm = Color.FromRgb(199, 214, 235), Amber = Ui.Rgb(0xF0B446), Hot = Ui.Rgb(0xEC383E);
        public static Color Heat(double n) { n = Moving.Unit(n); return n < 0.35 ? Moving.Mix(Calm, Amber, n / 0.35) : n < 0.6 ? Amber : Moving.Mix(Amber, Hot, (n - 0.6) / 0.4); }
        static Brush Round(Color a, double a0, Color b, double b1, double at) { var g = new RadialGradientBrush(); a.A = (byte)(255 * a0); b.A = (byte)(255 * b1); var none = b; none.A = 0; g.GradientStops.Add(new GradientStop(a, 0)); g.GradientStops.Add(new GradientStop(b, at)); g.GradientStops.Add(new GradientStop(none, 1)); g.Freeze(); return g; }
        // cars: with how far the radar looks in metres; look: "", cross, minimal.
        public static void Draw(DrawingContext dc, Point c, double R, double range, string look, List<Other> cars)
        {
            double k = R / range, hl = Math.Max(2.3 * k, 5), hw = Math.Max(0.95 * k, 2.5); bool cross = look == "cross", plain = look == "" ; var l = new List<Other>();
            foreach (var o in cars) if (Math.Sqrt(o.Ahead * o.Ahead + o.Right * o.Right) < range) l.Add(o);
            l.Sort(delegate (Other a, Other b) { return (b.Ahead * b.Ahead + b.Right * b.Right).CompareTo(a.Ahead * a.Ahead + a.Right * a.Right); });
            if (plain)
            {
                var ink = Ui.Rgb(0x080A0E); dc.DrawEllipse(Round(ink, 0.74, ink, 0.62, 0.86), null, c, R * 1.12, R * 1.12);
                dc.DrawEllipse(null, new Pen(Moving.Ink(0xFFFFFF, 0.15), 1), c, R / 2, R / 2);
                for (int i = 0; i < 4; i++) dc.DrawEllipse(Moving.Ink(0xFFFFFF, 0.36), null, new Point(c.X + Math.Cos(i * Math.PI / 2) * R * 0.97, c.Y + Math.Sin(i * Math.PI / 2) * R * 0.97), 1.3, 1.3);
                foreach (var o in l)
                {
                    double n = Racers.Close(o); if (n <= 0) continue; double th = Math.Atan2(-o.Ahead, o.Right), half = 0.30 + 0.20 * Math.Min(n, 1);
                    Moving.Arc(dc, c, R * 0.97, th - half, th + half, Moving.Ink(Heat(n), 0.35 + 0.65 * Math.Min(n, 1)), 2.5 + 3 * Math.Min(n, 1));
                }
            }
            else
            {
                if (cross)
                {
                    dc.DrawEllipse(null, new Pen(Moving.Ink(0xFFFFFF, 0.2), 1), c, R / 2, R / 2); dc.DrawEllipse(null, new Pen(Moving.Ink(0xFFFFFF, 0.16), 1), c, R, R);
                    var g = Round(Colors.White, 0.55, Colors.White, 0.25, 0.5); dc.DrawRectangle(g, null, new Rect(c.X - R * 1.12, c.Y - 0.6, R * 2.24, 1.2)); dc.DrawRectangle(g, null, new Rect(c.X - 0.6, c.Y - R * 1.12, 1.2, R * 2.24));
                }
                foreach (var o in l)
                {
                    double n = Racers.Close(o); if (n <= 0) continue; double s = Math.Sqrt(Math.Min(n, 1)), th = Math.Atan2(-o.Ahead, o.Right), len = R * (cross ? 1 : 0.7);
                    var fan = new StreamGeometry(); using (var x = fan.Open()) { x.BeginFigure(c, true, true); x.LineTo(new Point(c.X + Math.Cos(th - 0.5) * len, c.Y + Math.Sin(th - 0.5) * len), true, false); x.ArcTo(new Point(c.X + Math.Cos(th + 0.5) * len, c.Y + Math.Sin(th + 0.5) * len), new Size(len, len), 0, false, SweepDirection.Clockwise, true, false); } fan.Freeze();
                    Color inner = Ui.Rgb(cross ? 0xFF4D1A : 0xED1414), outer = Ui.Rgb(cross ? 0xFF942E : 0xED1414); inner.A = (byte)(235 * s); outer.A = 0;
                    var b = new RadialGradientBrush(inner, outer) { MappingMode = BrushMappingMode.Absolute, Center = c, GradientOrigin = c, RadiusX = len, RadiusY = len }; b.Freeze(); dc.DrawGeometry(b, null, fan);
                }
            }
            dc.PushClip(new EllipseGeometry(c, R, R));
            foreach (var o in l)
            {
                double a = Moving.Unit((1 - Math.Sqrt(o.Ahead * o.Ahead + o.Right * o.Right) / range) * 5); dc.PushOpacity(a);
                Car(dc, c.X + o.Right * k, c.Y - o.Ahead * k, hl, hw, plain ? Heat(Racers.Close(o)) : Ui.Rgb(cross ? 0xC8CDD6 : 0xF5F6F8), plain); dc.Pop();
            }
            Car(dc, c.X, c.Y, hl, hw, plain || cross ? Colors.White : Ui.CRed, plain); dc.Pop();
        }
        static void Car(DrawingContext dc, double x, double y, double hl, double hw, Color c, bool glass)
        {
            double r = hw * 0.55; dc.DrawRoundedRectangle(Moving.Ink(0x080A0E, 0.68), null, new Rect(x - hw - 1, y - hl - 1, hw * 2 + 2, hl * 2 + 2), r + 1, r + 1); dc.DrawRoundedRectangle(Moving.Ink(c, 1), null, new Rect(x - hw, y - hl, hw * 2, hl * 2), r, r);
            if (!glass) return; var g = Moving.Ink(0x10141C, 0.8);
            dc.DrawRectangle(g, null, new Rect(x - hw * 0.68, y - hl * 0.42, hw * 1.36, hl * 0.30)); if (hl > 8) dc.DrawRectangle(g, null, new Rect(x - hw * 0.62, y + hl * 0.52, hw * 1.24, hl * 0.18));
        }
    }

    // Settings of the race display: a stage with the part in it, what can be picked beside it.
    class LiveHud : LiveView
    {
        public readonly string Id; HudStage stage; readonly List<Tile> tiles = new List<Tile>(); readonly List<string> values = new List<string>(), keys = new List<string>();
        readonly List<Flip> flips = new List<Flip>(); Border voices; string said = "";
        public LiveHud(string id) { Id = id; }
        // The rows that would only say again what the stage has beside it.
        public static readonly Dictionary<string, string[]> Covers = new Dictionary<string, string[]>
        {
            { "radar", new[] { "GT5_HUD_RADAR_STYLE", "GT5_HUD_RADAR_POS" } }, { "spotter", new[] { "GT5_SPOTTER" } }, { "engineer", new[] { "GT5_ENGINEER", "GT5_ENGINEER_VOICE" } },
            { "meters", new[] { "GT5_HUD_METER", "GT5_HUD_INPUTS", "GT5_HUD_DELTA", "GT5_HUD_SECTORS", "GT5_HUD_FUEL", "GT5_HUD_OVERTAKE", "GT5_HUD_NAMES" } },
        };
        public string Get(string key) { return Now(key).ToLowerInvariant(); }
        public int Line;                    // the engineer's sentence shown
        public double Said = -10;           // when it was picked

        protected override void Build()
        {
            stage = new HudStage(this); var side = new StackPanel();
            if (Id == "radar")
            {
                Head(side, "li.look"); Tiles(side, "GT5_HUD_RADAR_STYLE", new[] { "", "cross", "minimal" }, 3, 1, delegate (string v) { return Pictures.Of(120, 120, delegate (DrawingContext dc) { dc.DrawRectangle(Moving.Ink(0x4A4E52, 1), null, new Rect(0, 0, 120, 120)); RadarPicture.Draw(dc, new Point(60, 60), 52, 13, v, Racers.At(2.35, false)); }); });
                Head(side, "li.where"); Tiles(side, "GT5_HUD_RADAR_POS", new[] { "", "right", "bottom", "top" }, 4, 0.5625, delegate (string v) { return Pictures.Of(96, 54, delegate (DrawingContext dc)
                {
                    dc.DrawRectangle(Moving.Ink(0x3A3E43, 1), null, new Rect(0, 0, 96, 54)); dc.DrawGeometry(Moving.Ink(0x55595E, 1), null, Geometry.Parse("M44,24 L52,24 L86,54 L10,54 Z"));
                    dc.DrawEllipse(Ui.Text, null, v == "right" ? new Point(83, 31) : v == "bottom" ? new Point(48, 43) : v == "top" ? new Point(48, 16) : new Point(13, 31), 7, 7);
                }); });
            }
            if (Id == "spotter")
            {
                Tiles(side, "GT5_SPOTTER", new[] { "", "light", "beep", "voice" }, 2, 0.5, delegate (string v) { return Pictures.Of(144, 72, delegate (DrawingContext dc) { CallPicture(dc, v); }); });
                VoiceRow(side);
            }
            if (Id == "engineer")
            {
                Tiles(side, "GT5_ENGINEER", new[] { "", "important", "talkative" }, 3, 0.52, delegate (string v) { return Pictures.Of(96, 50, delegate (DrawingContext dc)
                {
                    dc.DrawRectangle(Moving.Ink(0x3A3E43, 1), null, new Rect(0, 0, 96, 50)); int n = v == "" ? 0 : v == "important" ? 1 : 3;
                    for (int i = 0; i < n; i++) { double y = n == 1 ? 18 : 6 + i * 13.5; dc.DrawRoundedRectangle(Moving.Ink(0x0D0F13, 0.9), null, new Rect(26, y, 58, 11), 2, 2); dc.DrawRectangle(Moving.Ink(i == 0 ? 0xF0B446 : 0x5AA9FF, 1), null, new Rect(26, y, 2.5, 11)); dc.DrawRectangle(Ui.Dim, null, new Rect(33, y + 4.5, 44 - i * 9, 2)); }
                    if (n == 0) dc.DrawLine(new Pen(Ui.Off, 2.5), new Point(38, 25), new Point(58, 25));
                }); });
                Tiles(side, "GT5_ENGINEER_VOICE", new[] { "", "voice", "both" }, 3, 0.42, delegate (string v) { return Pictures.Of(96, 40, delegate (DrawingContext dc)
                {
                    dc.DrawRectangle(Moving.Ink(0x3A3E43, 1), null, new Rect(0, 0, 96, 40)); double x = v == "both" ? 30 : 48;
                    if (v != "voice") { dc.DrawRoundedRectangle(Moving.Ink(0x0D0F13, 0.9), null, new Rect(x - 19, 13, 38, 14), 2, 2); dc.DrawRectangle(Moving.Ink(0x5AA9FF, 1), null, new Rect(x - 19, 13, 2.5, 14)); dc.DrawRectangle(Ui.Text, null, new Rect(x - 12, 19, 25, 2)); }
                    if (v != "") Speaker(dc, v == "both" ? 70 : 48, 20, 1, Ui.Text);
                }); });
                Head(side, "li.says"); for (int i = 0; i < 4; i++) { int at = i; side.Children.Add(new Said1(T.Get("li.e" + (i + 1)), i == 1 || i == 3, delegate { Line = at; Said = stage.Now; stage.InvalidateVisual(); if (Get("GT5_ENGINEER_VOICE") != "" && Get("GT5_ENGINEER") != "") Hear(T.Get("li.e" + (at + 1)), 0); })); }
                VoiceRow(side);
            }
            if (Id == "meters")
            {
                Tiles(side, "GT5_HUD_METER", new[] { "", "dials", "digital" }, 3, 0.42, delegate (string v) { return Pictures.Of(96, 40, delegate (DrawingContext dc)
                {
                    dc.DrawRectangle(Moving.Ink(0x3A3E43, 1), null, new Rect(0, 0, 96, 40)); var p = new Pen(Ui.Text, 2);
                    if (v != "digital") { double[] at = v == "" ? new[] { 26.0 } : new[] { 32.0, 64.0 }; foreach (double x in at) { Moving.Arc(dc, new Point(x, 25), 13, Math.PI * 0.95, Math.PI * 2.05, Ui.Text, 2.5); dc.DrawLine(p, new Point(x, 25), new Point(x + 6, 16)); } }
                    if (v != "dials") { double x = v == "" ? 48 : 16; for (int i = 0; i < (v == "" ? 2 : 4); i++) dc.DrawRoundedRectangle(i == 1 ? Ui.Text : Ui.Dim, null, new Rect(x + i * 17, 14, 13, 13), 2, 2); }
                }); });
                foreach (string k in new[] { "GT5_HUD_INPUTS", "GT5_HUD_DELTA", "GT5_HUD_SECTORS", "GT5_HUD_FUEL", "GT5_HUD_OVERTAKE", "GT5_HUD_NAMES" })
                { string key = k; var r = Gallery.Row(k); if (r == null || !A.Rows.There(r.When)) continue; var f = new Flip(T.Of(r.Name), delegate (bool on) { Set(key, on ? key == "GT5_HUD_NAMES" ? "cars" : "1" : ""); }) { Tag = key }; flips.Add(f); side.Children.Add(f); }
            }
            if (Id == "drift") { runs = new StackPanel(); Head(side, "li.best"); side.Children.Add(runs); Best(); }
            Put(stage, side);
        }
        static void Head(Panel to, string key) { var t = Ui.Label(T.Get(key), 12.5, Ui.Dim); t.Margin = new Thickness(2, to.Children.Count == 0 ? 0 : 8, 0, 4); to.Children.Add(t); }
        void Tiles(Panel to, string key, string[] all, int row, double tall, Func<string, ImageSource> pic)
        {
            var g = new WrapPanel { Margin = new Thickness(0, 0, -5, 2), ItemWidth = Each(row) }; double w = g.ItemWidth - 9;
            foreach (string v in all)
            {
                string at = v; var t = new Tile(ValueName(key, v), w, Math.Round(w * tall), new ImageBrush(pic(v)) { Stretch = Stretch.UniformToFill }, delegate { Pick(key, at); }) { Near = delegate (bool on) { Peek(key, at, on); } };
                tiles.Add(t); values.Add(v); keys.Add(key); g.Children.Add(t);
            }
            to.Children.Add(g);
        }
        // A look picked for something that is off switches it on.
        void Pick(string key, string v)
        {
            if (Id == "radar" && Set1("GT5_HUD_RADAR") == "") A.S.Set("GT5_HUD_RADAR", "1");
            if (Id == "engineer" && key == "GT5_ENGINEER_VOICE" && Set1("GT5_ENGINEER") == "") A.S.Set("GT5_ENGINEER", "talkative");
            Set(key, v);
        }
        public override void Fresh()
        {
            for (int i = 0; i < tiles.Count; i++) { string v = Set1(keys[i]).ToLowerInvariant(); tiles[i].On1 = v == values[i] || (keys[i] == "GT5_SPOTTER" && values[i] == "beep" && v == "1"); }
            foreach (var f in flips) f.On1 = Now((string)f.Tag) != "" && Now((string)f.Tag) != "0";
            if (voices != null) FillVoices();
            stage.InvalidateVisual();
        }
        // Shown before it is picked: from a moment on where there is something to see.
        protected override void Show() { if (Id == "spotter") stage.Now = 1.6; if (Id == "engineer" && stage.Now - Said > 5) { Line = Get("GT5_ENGINEER") == "important" ? 1 : Line; Said = stage.Now; } stage.InvalidateVisual(); }

        // -- the voice: which one of this PC's, and what it sounds like --
        void VoiceRow(Panel to) { voices = new Border { Margin = new Thickness(0, 8, 0, 0) }; to.Children.Add(voices); }
        void FillVoices()
        {
            string how = Set1(Id == "spotter" ? "GT5_SPOTTER" : "GT5_ENGINEER_VOICE").ToLowerInvariant(), want = Id == "spotter" ? how : how == "" || Set1("GT5_ENGINEER") == "" ? "" : "voice"; if (want == said) return; said = want;
            if (want != "voice" && want != "beep" && want != "1") { voices.Child = null; return; }
            var d = new DockPanel(); var hear = new Btn(T.Get("li.hear"), Look2.Plain, delegate { stage.Now = 1.75; if (want == "voice") Hear(T.Get(Id == "spotter" ? "li.left" : "li.e" + (Line + 1)), Id == "spotter" ? -1 : 0); else if (!A.Look) Voice.Note(-1, Loud); }); DockPanel.SetDock(hear, want == "voice" ? Dock.Right : Dock.Left); hear.HorizontalAlignment = HorizontalAlignment.Left; hear.Margin = new Thickness(want == "voice" ? 8 : 0, 0, 0, 0); d.Children.Add(hear);
            if (want == "voice")
            {
                var names = new List<string> { T.Get("li.voice1") }; names.AddRange(A.Look ? new List<string>() : Voice.Names()); string now = Now("GT5_VOICE"); int at = now == "" ? 0 : names.FindIndex(1, delegate (string n) { return n.Contains(now); });
                if (at < 0) { at = names.Count; names.Add(now); }
                var drop = new Drop(names.ConvertAll(Voice.Short).ToArray(), at, ""); drop.Changed += delegate (int i) { Set("GT5_VOICE", i == 0 ? "" : names[i]); }; d.Children.Add(new DropStop(drop, T.Get("li.voice1")));
            }
            else d.Children.Add(new Border());
            voices.Child = d;
        }
        double Loud { get { double v; return Moving.Unit((double.TryParse(Now("GT5_SPOTTER_VOLUME"), NumberStyles.Float, CultureInfo.InvariantCulture, out v) ? v : 60) / 100); } }
        void Hear(string s, double side) { if (!A.Look) Voice.Say(s, Now("GT5_VOICE"), Loud, side); }

        // -- the drift's best runs --
        StackPanel runs;
        void Best()
        {
            if (A.Look) { Runs(new[] { new[] { "Tsukuba Circuit", "12 480" }, new[] { "Eiger Nordwand Short Track", "8 915" }, new[] { "Autumn Ring", "6 240" } }); return; }
            Runs(new string[0][]);
            A.Saves.Ask("lap_lines.py", new[] { "drift" }, delegate (Answer a)
            {
                if (!a.Ok) return; var l = new List<string[]>();
                foreach (var x in ModTools.Rows(a.R, "runs")) { double p; double.TryParse(ModTools.Str(x, "points"), NumberStyles.Float, CultureInfo.InvariantCulture, out p); l.Add(new[] { ModTools.Str(x, "name"), p.ToString("#,0", CultureInfo.InvariantCulture).Replace(",", "\u00A0") }); }
                Runs(l.ToArray());
            });
        }
        void Runs(string[][] l)
        {
            runs.Children.Clear(); if (l.Length == 0) { var n = Ui.Label(T.Get("li.nobest"), 14.5, Ui.Text); n.TextWrapping = TextWrapping.Wrap; n.TextTrimming = TextTrimming.None; n.Margin = new Thickness(2, 4, 0, 0); runs.Children.Add(n); return; }
            for (int i = 0; i < l.Length && i < 7; i++)
            {
                var d = new DockPanel { Height = 34, Margin = new Thickness(2, 0, 2, 0) }; var p = Ui.Bold(l[i][1], 15, i == 0 ? (Brush)Moving.Ink(0x7AD58A, 1) : Ui.Text); p.VerticalAlignment = VerticalAlignment.Center; DockPanel.SetDock(p, Dock.Right); d.Children.Add(p);
                var t = Ui.Label(l[i][0], 14, Ui.Text); t.VerticalAlignment = VerticalAlignment.Center; t.Margin = new Thickness(0, 0, 12, 0); d.Children.Add(t); runs.Children.Add(new Border { BorderBrush = Ui.Line, BorderThickness = new Thickness(0, i == 0 ? 0 : 1, 0, 0), Child = d });
            }
        }

        // -- small drawings --
        public static void Speaker(DrawingContext dc, double x, double y, double k, Brush b)
        {
            dc.PushTransform(new TranslateTransform(x, y)); dc.PushTransform(new ScaleTransform(k, k)); dc.DrawGeometry(b, null, Geometry.Parse("M-12,-4 L-7,-4 L-1,-9 L-1,9 L-7,4 L-12,4 Z"));
            var p = new Pen(b, 2) { StartLineCap = PenLineCap.Round, EndLineCap = PenLineCap.Round }; dc.DrawGeometry(null, p, Geometry.Parse("M3,-4 C5,-2 5,2 3,4 M7,-8 C11,-4 11,4 7,8")); dc.Pop(); dc.Pop();
        }
        static void CallPicture(DrawingContext dc, string v)
        {
            dc.DrawRectangle(Moving.Ink(0x3A3E43, 1), null, new Rect(0, 0, 144, 72)); dc.DrawGeometry(Moving.Ink(0x55595E, 1), null, Geometry.Parse("M62,30 L82,30 L136,72 L8,72 Z"));
            if (v == "light") { var g = new LinearGradientBrush(Color.FromArgb(190, 0xF0, 0xB4, 0x46), Color.FromArgb(0, 0xF0, 0xB4, 0x46), 0); dc.DrawRectangle(g, null, new Rect(0, 8, 30, 56)); dc.DrawRoundedRectangle(Moving.Ink(0xF0B446, 1), null, new Rect(6, 20, 4, 34), 2, 2); }
            if (v == "beep") { foreach (var q in new[] { new Point(62, 44), new Point(80, 38) }) { dc.DrawEllipse(Ui.Text, null, q, 5, 4); dc.DrawRectangle(Ui.Text, null, new Rect(q.X + 3.4, q.Y - 24, 1.8, 24)); } dc.DrawGeometry(Ui.Text, null, Geometry.Parse("M65.4,20 L85.2,14 L85.2,19 L65.4,25 Z")); }
            if (v == "voice") Speaker(dc, 72, 36, 1.7, Ui.Text);
            if (v == "") dc.DrawLine(new Pen(Ui.Off, 3), new Point(60, 36), new Point(84, 36));
        }
    }

    // A small picture made once.
    static class Pictures
    {
        public static ImageSource Of(double w, double h, Action<DrawingContext> draw) { var g = new DrawingGroup(); using (var dc = g.Open()) { dc.PushClip(new RectangleGeometry(new Rect(0, 0, w, h))); draw(dc); dc.Pop(); } g.ClipGeometry = new RectangleGeometry(new Rect(0, 0, w, h)); g.Freeze(); var i = new DrawingImage(g); i.Freeze(); return i; }
    }

    // A line with a switch; the whole line turns it.
    class Flip : Stop
    {
        readonly TextBlock text; readonly Border back, knob; bool on;
        public Flip(string s, Action<bool> turned)
        {
            Say = s; Cursor = Cursors.Hand; CornerRadius = new CornerRadius(6); Padding = new Thickness(8, 0, 8, 0); Margin = new Thickness(-6, 0, 0, 0); Height = 33; Click += delegate { turned(!on); };
            text = Ui.Label(s, 14, Ui.Text); text.VerticalAlignment = VerticalAlignment.Center; knob = new Border { Width = 14, Height = 14, CornerRadius = new CornerRadius(7), Background = Ui.Text, HorizontalAlignment = HorizontalAlignment.Left, Margin = new Thickness(3, 0, 3, 0) };
            back = new Border { Width = 36, Height = 20, CornerRadius = new CornerRadius(10), Child = knob, VerticalAlignment = VerticalAlignment.Center }; DockPanel.SetDock(back, Dock.Right);
            var d = new DockPanel(); d.Children.Add(back); d.Children.Add(text); Child = d; Look();
        }
        public bool On1 { set { on = value; Look(); } }
        protected override void Look() { base.Look(); if (back == null) return; back.Background = on ? Ui.Red : Ui.Off; knob.HorizontalAlignment = on ? HorizontalAlignment.Right : HorizontalAlignment.Left; Background = over || mark ? Ui.Hot : Ui.None; }
    }

    // One of the engineer's sentences; a press shows it, and says it where the voice is on.
    class Said1 : Stop
    {
        readonly TextBlock t;
        public Said1(string s, bool act, Action a)
        {
            Say = s; Cursor = Cursors.Hand; CornerRadius = new CornerRadius(5); Margin = new Thickness(-6, 0, 0, 0); Padding = new Thickness(8, 0, 6, 0); Height = 25; Click += a;
            var d = new DockPanel(); d.Children.Add(new Border { Width = 3, Height = 13, Background = Moving.Ink(act ? 0xF0B446 : 0x5AA9FF, 1), Margin = new Thickness(0, 0, 8, 0), VerticalAlignment = VerticalAlignment.Center }); t = Ui.Label(s, 12.5, Ui.Dim); t.VerticalAlignment = VerticalAlignment.Center; d.Children.Add(t); Child = d; Look();
        }
        protected override void Look() { base.Look(); if (t == null) return; t.Foreground = over || mark ? Ui.Text : Ui.Dim; Background = over || mark ? Ui.Hot : Ui.None; }
    }

    class HudStage : Moving
    {
        readonly LiveHud o; readonly Random rnd = new Random(3); static readonly Brush Text = Ink(0xF2F4F7, 1), Dim = Ink(0xA9B0BB, 1), Good = Ink(0x7AD58A, 1), Next = Ink(0xF0B446, 1), Bad = Ink(0xEC383E, 1), Blue = Ink(0x5AA9FF, 1);
        public HudStage(LiveHud o) { this.o = o; if (o.Id == "drift") At = 3.4; if (o.Id == "engineer") At = 1.2; Now = At; }
        double Num(string key, double none) { double v; return double.TryParse(o.Get(key), NumberStyles.Float, CultureInfo.InvariantCulture, out v) ? v : none; }
        protected override void Draw(DrawingContext dc, double t)
        {
            dc.DrawImage(Scene.Of("bare"), new Rect(0, 0, 960, 540));
            if (o.Id == "drift") { Drift(dc, t); return; }
            bool few = o.Id == "radar" && o.Get("GT5_HUD_RADAR") == "near"; var cars = Racers.At(t, few); Racers.Draw(dc, cars, false);
            switch (o.Id) { case "radar": Radar(dc, cars); break; case "spotter": Calls(dc, cars); break; case "engineer": Card(dc, t); break; case "meters": Boxes(dc, t); break; }
        }

        void Radar(DrawingContext dc, List<Other> cars)
        {
            double size = Num("GT5_HUD_RADAR_SIZE", 100), range = Num("GT5_HUD_RADAR_RANGE", 20), R = 92 * size / 100 * (size > 250 ? 0.58 : size > 180 ? 0.72 : size > 120 ? 0.88 : 1); string pos = o.Get("GT5_HUD_RADAR_POS");
            var c = pos == "right" ? new Point(936 - R, 302) : pos == "bottom" ? new Point(480, 516 - R) : pos == "top" ? new Point(480, 24 + R) : pos == "custom" ? new Point(Math.Max(R, Math.Min(960 - R, Num("GT5_HUD_RADAR_X", 50) * 9.6)), Math.Max(R, Math.Min(540 - R, Num("GT5_HUD_RADAR_Y", 50) * 5.4))) : new Point(24 + R, 302);
            double show = 1; if (o.Get("GT5_HUD_RADAR") == "near") { double near = double.MaxValue; foreach (var x in cars) near = Math.Min(near, Math.Sqrt(x.Ahead * x.Ahead + x.Right * x.Right)); show = Soft((range - near) / 2 + 1); }
            dc.PushOpacity(show); RadarPicture.Draw(dc, c, R, range, o.Get("GT5_HUD_RADAR_STYLE"), cars); dc.Pop();
        }

        void Calls(DrawingContext dc, List<Other> cars)
        {
            string how = o.Get("GT5_SPOTTER"); if (how == "") return;
            for (int i = 0; i < 2; i++)
            {
                var c = cars[i]; double a = Soft((6.4 - Math.Abs(c.Ahead)) / 1.4), n = Unit((Racers.Close(c) - 0.45) / 0.5); if (a <= 0) continue; Color ink = Mix(Ui.Rgb(0xF0B446), Ui.Rgb(0xEC383E), n); bool left = i == 0;
                if (how == "light")
                {
                    Color on = ink, off = ink; on.A = (byte)(150 * a); off.A = 0; double wide = 84; var g = new LinearGradientBrush(left ? on : off, left ? off : on, 0); g.Freeze();
                    var fade = new LinearGradientBrush { StartPoint = new Point(0, 0), EndPoint = new Point(0, 1) }; fade.GradientStops.Add(new GradientStop(Colors.Transparent, 0)); fade.GradientStops.Add(new GradientStop(Colors.White, 0.4)); fade.GradientStops.Add(new GradientStop(Colors.White, 0.6)); fade.GradientStops.Add(new GradientStop(Colors.Transparent, 1)); fade.Freeze();
                    dc.PushOpacityMask(fade); dc.DrawRectangle(g, null, new Rect(left ? 0 : 960 - wide, 131, wide, 300)); dc.Pop();
                    double x = left ? 14 : 940; dc.DrawRoundedRectangle(Ink(0x080A0E, 0.5 * a), null, new Rect(x - 1, 206, 8, 150), 3.5, 3.5); dc.DrawRoundedRectangle(Ink(ink, a), null, new Rect(x, 207, 6, 148), 2.5, 2.5);
                    continue;
                }
                string s = how == "voice" ? T.Get(left ? "li.left" : "li.right") : ""; var f = Words(s, 24, Text, true, 0); double w = f.WidthIncludingTrailingWhitespace + (s == "" ? 50 : 66), px = left ? 26 : 934 - w;
                dc.PushOpacity(a); Box(dc, px, 262, w, 46, 0.72); LiveHud.Speaker(dc, px + 26, 285, 1.1, Text); if (s != "") dc.DrawText(f, new Point(px + 50, 268)); dc.Pop();
            }
        }

        void Card(DrawingContext dc, double t)
        {
            string how = o.Get("GT5_ENGINEER"), way = o.Get("GT5_ENGINEER_VOICE"); if (how == "" && t - o.Said > 5) return;
            double age = t - o.Said, stay = 4.2; int i = o.Line; if (age > stay + 1) { double r = t % (6 * 4); i = (int)(r / 6); age = r - i * 6; if (how == "important") i |= 1; }
            string s = T.Get("li.e" + (i + 1)); bool act = i == 1 || i == 3; double u = Unit(age / 0.28), ease = 1 - (1 - u) * (1 - u) * (1 - u), a = ease * Unit((stay - age) / 0.35); if (a <= 0) return;
            if (way == "voice") { dc.PushOpacity(a); Box(dc, 890, 378, 46, 46, 0.72); LiveHud.Speaker(dc, 914, 401, 1.1, act ? Next : Blue); dc.Pop(); return; }
            var f = Words(s, 23, Text, false, 372); var h = Words(T.Get("g.engineer"), 14, Dim, false, 0); double w = Math.Max(f.WidthIncludingTrailingWhitespace, h.WidthIncludingTrailingWhitespace + 26) + 28, high = f.Height + 40, x = 944 - w + (1 - ease) * 28, y = 370;
            dc.PushOpacity(a); Box(dc, x, y, w, high, 0.76); dc.DrawRectangle(act ? Next : Blue, null, new Rect(x, y + 8, 3.5, high - 16));
            for (int b = 0; b < 3; b++) { double up = 14 * (0.28 + 0.42 * Unit((1.6 - age) / 0.5) * Math.Abs(Math.Sin(age * (9 + 2.3 * b) + b * 1.7))); dc.DrawRectangle(act ? Next : Blue, null, new Rect(x + 14 + b * 5, y + 23 - up, 3, up)); }
            dc.DrawText(h, new Point(x + 34, y + 8)); dc.DrawText(f, new Point(x + 14, y + 27)); if (way == "both") LiveHud.Speaker(dc, x + w - 22, y + 19, 0.7, Dim); dc.Pop();
        }

        static readonly string[] Drivers = { "K.Ito", "M.Rossi", "", "A.Silva", "J.Novak" }, Cars = { "RX-7 '02", "Alfa 147 GTA", "", "Golf GTI '05", "Octavia RS" };
        void Boxes(DrawingContext dc, double t)
        {
            bool on1 = false; Func<string, bool> on = delegate (string k) { string v = o.Get(k); bool y = v != "" && v != "0"; on1 |= y; return y; };
            double turn = Math.Sin(t * 0.9), brake = Unit(Math.Sin(t * 0.7 + 1) * 3 - 1.8), gas = brake > 0 ? 0 : Unit(0.55 + 0.6 * Math.Sin(t * 0.7 - 1.4)), v0 = 128 + 34 * Math.Sin(t * 0.7 - 0.6), rpm = 0.35 + 0.6 * ((t * 0.35) % 1);
            Say(dc, "1:12.408", 27, Text, 480, 30, 0.5, true);
            if (on("GT5_HUD_DELTA")) { double d = -0.18 + 0.32 * Math.Sin(t * 0.5); var f = Words((d < 0 ? "\u2212" : "+") + Math.Abs(d).ToString("0.00", CultureInfo.InvariantCulture), 23, d < 0 ? Good : Next, false, 0); Box(dc, 480 - f.Width / 2 - 13, 66, f.Width + 26, 37, 0.66); dc.DrawText(f, new Point(480 - f.Width / 2, 69)); }
            // the running order at the right: drivers, or their cars
            bool cars = on("GT5_HUD_NAMES"); for (int i = 0; i < 5; i++) { double y = 150 + i * 27; bool me = i == 2; Say(dc, (i + 2).ToString(), 17, me ? Next : Text, 790, y, 1, true); Say(dc, me ? T.Get("li.you") : cars ? Cars[i] : Drivers[i], 17, me ? Next : Text, 800, y, 0, false); }
            if (on("GT5_HUD_OVERTAKE")) { double a = Unit(Math.Sin(t * 0.8) * 4 + 2.6); dc.PushOpacity(a); var f = Words("Mazda RX-7 '02", 19, Text, true, 0); Box(dc, 936 - f.Width - 26, 330, f.Width + 26, 56, 0.7); dc.DrawText(f, new Point(936 - f.Width - 13, 334)); Say(dc, "P5  \u2192  P4", 15, Good, 936 - f.Width - 13, 360, 0, false); dc.Pop(); }
            double by = 398; if (on("GT5_HUD_FUEL")) { var f = Words("74 %     10.7 %     6", 18, Text, false, 0); Box(dc, 24, by, f.Width + 62, 34, 0.7); dc.DrawGeometry(Next, null, Geometry.Parse("M43,406 C49,414 50,417 50,419.5 C50,423.5 47,426 43,426 C39,426 36,423.5 36,419.5 C36,417 37,414 43,406 Z")); dc.DrawText(f, new Point(64, by + 4)); by -= 42; }
            if (on("GT5_HUD_SECTORS")) { Box(dc, 24, by, 262, 34, 0.7); Say(dc, "S1 30.02", 17, Good, 36, by + 5, 0, false); Say(dc, "S2 31.44", 17, Next, 122, by + 5, 0, false); Say(dc, "S3", 17, Dim, 208, by + 5, 0, false); }
            // the meters
            string m = o.Get("GT5_HUD_METER");
            if (m != "digital")
            {
                for (int i = 0; i < 2; i++)
                {
                    var c = new Point(i == 0 ? 346 : 614, 516); double u = i == 0 ? v0 / 260 : rpm; Arc(dc, c, 82, Math.PI, 2 * Math.PI, Ink(0x101216, 0.72), 62); Arc(dc, c, 108, Math.PI, 2 * Math.PI, Text, 2);
                    for (int k = 0; k <= 8; k++) { double th = Math.PI * (1 + k / 8.0); bool red = i == 1 && k > 6; dc.DrawLine(new Pen(red ? Bad : Text, 2.5), new Point(c.X + Math.Cos(th) * 94, c.Y + Math.Sin(th) * 94), new Point(c.X + Math.Cos(th) * 106, c.Y + Math.Sin(th) * 106)); }
                    double n = Math.PI * (1 + u); dc.DrawLine(new Pen(Bad, 4) { EndLineCap = PenLineCap.Round }, new Point(c.X + Math.Cos(n) * 34, c.Y + Math.Sin(n) * 34), new Point(c.X + Math.Cos(n) * 98, c.Y + Math.Sin(n) * 98));
                }
                Say(dc, "3", 34, Text, 480, 432, 0.5, true); Say(dc, v0.ToString("0"), 32, Text, 480, 474, 0.5, true);
            }
            else
            {
                Box(dc, 250, 446, 460, 66, 0.72); Say(dc, v0.ToString("0"), 40, Text, 342, 450, 1, true); Say(dc, "3", 40, Next, 386, 450, 0.5, true);
                for (int k = 0; k < 20; k++) dc.DrawRectangle(k < rpm * 20 ? k > 16 ? Bad : k > 13 ? Next : Text : Ink(0xFFFFFF, 0.14), null, new Rect(424 + k * 13.6, 464, 9, 30));
            }
            if (on("GT5_HUD_INPUTS"))
            {
                Box(dc, 744, 440, 192, 72, 0.7); dc.DrawRoundedRectangle(Ink(0xFFFFFF, 0.13), null, new Rect(758, 456, 164, 13), 3, 3); dc.DrawRoundedRectangle(Ink(0xFFFFFF, 0.13), null, new Rect(758, 482, 164, 13), 3, 3);
                double q = 840 + turn * 78; dc.DrawRectangle(Blue, null, new Rect(Math.Min(840, q), 456, Math.Abs(q - 840), 13)); if (brake > 0) dc.DrawRectangle(Bad, null, new Rect(840 - brake * 82, 482, brake * 82, 13)); if (gas > 0) dc.DrawRectangle(Good, null, new Rect(840, 482, gas * 82, 13)); dc.DrawRectangle(Text, null, new Rect(839, 452, 2, 47));
            }
        }

        // A run of three drifts, right, left, right, then it is banked; ten seconds.
        void Drift(DrawingContext dc, double t)
        {
            t %= 10; double a = 0; Func<double, double, double, double> hump = delegate (double from, double to, double top) { double u = (t - from) / (to - from); return u <= 0 || u >= 1 ? 0 : top * Math.Sin(Math.PI * Math.Pow(u, 0.8)); };
            a = hump(0.4, 2.8, 38) + hump(2.8, 5.0, -44) + hump(5.0, 7.4, 34); double run = 0, step = 0.05; for (double x = 0; x < Math.Min(t, 7.4); x += step) { double at = t; t = x; double b = Math.Abs(hump(0.4, 2.8, 38) + hump(2.8, 5.0, -44) + hump(5.0, 7.4, 34)); t = at; if (b >= 10) run += b * 9.4 * step * (x > 5 ? 1.5 : x > 2.8 ? 1.25 : 1); }
            bool running = t < 8.2 && run > 0, fresh = t >= 8.2 && t < 9.8;
            // the smoke, then the car leaning into it
            double s = a / 44; var r = new Random(8);
            if (Math.Abs(a) > 9) for (int i = 0; i < 26; i++) { double age = (r.NextDouble() + t * 0.9) % 1, side = r.NextDouble() * 2 - 1, k = 14 + 74 * age; var g = new RadialGradientBrush(Color.FromArgb((byte)(120 * (1 - age) * Unit(Math.Abs(s))), 236, 236, 236), Color.FromArgb(0, 236, 236, 236)); g.Freeze(); dc.DrawEllipse(g, null, new Point(470 + side * 90 - s * 190 * age, 470 - 46 * age * r.NextDouble()), k, k * 0.6); }
            dc.PushTransform(new TranslateTransform(s * 62, 0)); dc.PushTransform(new SkewTransform(0, -s * 5, 470, 470)); dc.PushTransform(new ScaleTransform(1 + 0.16 * Math.Abs(s), 1, 470, 470)); Scene.Car(dc, 470, 470, 2.05, 0xE9E7E1, false, 1); dc.Pop(); dc.Pop(); dc.Pop();
            // the display
            double bx = 674, by = 26, w = 232, h = 190, xc = bx + w / 2; dc.PushOpacity(0.42 + 0.58 * (running || fresh ? 1 : 0)); Box(dc, bx, by, w, h, 0.68); var c = new Point(xc, by + 100); double ab = Math.Abs(a); Brush live = ab < 10 ? Dim : ab > 60 ? Next : Good;
            Arc(dc, c, 80, Math.PI, 2 * Math.PI, Ink(0xFFFFFF, 0.15), 9); double turn = Math.Min(ab, 90) / 90 * Math.PI / 2 * (a < 0 ? -1 : 1), up = Math.PI * 1.5; Arc(dc, c, 80, Math.Min(up, up + turn), Math.Max(up, up + turn), live, 9);
            for (int i = -3; i <= 3; i++) { double th = up + Math.PI / 6 * i, r0 = 69, r1 = 80 - (i == 0 ? 20 : 16); dc.DrawLine(new Pen(Ink(0xFFFFFF, i == 0 ? 0.66 : 0.35), 1.6), new Point(c.X + Math.Cos(th) * r0, c.Y + Math.Sin(th) * r0), new Point(c.X + Math.Cos(th) * r1, c.Y + Math.Sin(th) * r1)); }
            Say(dc, ab.ToString("0") + "\u00B0", 35, ab >= 10 ? Text : Dim, xc + 3, c.Y - 40, 0.5, false);
            if (run > 0) { var f = Words(run.ToString("#,0", CultureInfo.InvariantCulture).Replace(",", "\u00A0"), 34, fresh ? Good : Text, true, 0); dc.DrawText(f, new Point(xc - f.Width / 2, c.Y + 4)); if (running && t > 2.8) Say(dc, "\u00D7" + (t > 5 ? "1.5" : "1.25"), 18, Next, xc + f.Width / 2 + 7, c.Y + 9, 0, false); }
            if (fresh) Say(dc, T.Get("li.newbest"), 18, Good, xc, c.Y + 54, 0.5, false); dc.Pop();
        }
    }
}
