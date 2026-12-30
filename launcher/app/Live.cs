// What a mod does, shown on its card: a picture of a race at the left with the mod in it as it is set now, and what can be picked at the
// right. Of makes one (null: this mod has none), Fresh has it look at the settings again. Pictures and tests: nothing moves.
using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Input;
using System.Windows.Media;
using System.Windows.Media.Imaging;
using System.Windows.Threading;

namespace Gt5Launcher
{
    static class Live
    {
        // changed: called after a pick of its own, as after one in the rows below it.
        public static FrameworkElement Of(Page p, ModCard c, double width, Action changed)
        {
            LiveView v = Make(p, c.Id); if (v == null) return null;
            v.Start(p, width, changed); return v;
        }
        // Is this setting one that the view has itself? Its row says nothing new then.
        public static bool Covers(string id, string key) { string[] l; return (LiveHud.Covers.TryGetValue(id, out l) || LiveMore.Covers.TryGetValue(id, out l)) && Array.IndexOf(l, key) >= 0; }
        public static void Fresh(FrameworkElement e) { var v = e as LiveView; if (v != null) v.Fresh(); }

        static LiveView Make(Page p, string id)
        {
            switch (id)
            {
                case "colours": return new LiveLooks();
                case "menus": return new LiveMenus();
                case "radar": case "spotter": case "engineer": case "meters": case "drift": return new LiveHud(id);
                case "music": return new LiveMusic();
                case "hd": return new LiveHd();
                case "freecam": return new LiveFree();
                case "photo": return new LivePhoto();
                case "hudedit": return new LiveLayout();
                case "headtrack": return new LiveHead();
                case "telemetry": return new LiveData();
                case "weather": return new LiveRain();
                case "bumps": return new LiveBumps();
                case "autopilot": return new LiveAuto();
                case "dirt": case "glass": return new LiveCar(id);
            }
            return null;
        }

        // For the pictures (Shots.cs): some of them with something picked.
        public static void Show(Shell s, Page p, Action<string> shot)
        {
            string[] all =
            {
                "radar GT5_HUD_RADAR=1 GT5_HUD_RADAR_STYLE=cross GT5_HUD_RADAR_POS=right GT5_HUD_RADAR_SIZE=200", "spotter GT5_SPOTTER=light", "spotter GT5_SPOTTER=voice", "engineer GT5_ENGINEER=talkative GT5_ENGINEER_VOICE=both",
                "meters GT5_HUD_METER=digital GT5_HUD_INPUTS=1 GT5_HUD_DELTA=1 GT5_HUD_SECTORS=1 GT5_HUD_FUEL=1 GT5_HUD_OVERTAKE=1 GT5_HUD_NAMES=cars", "colours GT5_LOOK=golden", "menus GT5_MENU_STYLE=classic",
                "headtrack PS3_HEADTRACK=2", "telemetry GT5_TELEMETRY=gt7", "weather GT5_RAIN=rain", "bumps GT5_BUMPS=300", "autopilot GT5_AUTOPILOT_KEY=F10",
                "photo GT5_PHOTO_CROP=1:1 GT5_PHOTO_BORDER=gallery", "hudedit GT5_HUD_THEME=corner", "dirt GT5_CAR_DIRT=30 GT5_CAR_MARKS=3",
            };
            OwnPictures.Open(s); shot("live_pictures0"); s.CloseAll(); OwnPictures.Test = true; OwnPictures.Open(s); shot("live_pictures"); s.CloseAll(); OwnPictures.Test = false;
            for (LiveHd.Test = 1; LiveHd.Test < 3; LiveHd.Test++) { var c = Gallery.Of(s.A, "all", "").Find(delegate (ModCard x) { return x.Id == "hd"; }); Gallery.Show(p, c, null); shot("live_hd" + LiveHd.Test); s.CloseAll(); } LiveHd.Test = 0;
            LiveHead.Test = 1; Gallery.Show(p, Gallery.Of(s.A, "all", "").Find(delegate (ModCard x) { return x.Id == "headtrack"; }), null); shot("live_headtrack1"); s.CloseAll(); LiveHead.Test = 0;
            for (int i = 0; i < all.Length; i++)
            {
                var w = all[i].Split(' '); var was = new List<string>(); for (int k = 1; k < w.Length; k++) { var x = w[k].Split('='); was.Add(s.A.S.Get(x[0])); s.A.S.Set(x[0], x[1]); }
                var c = Gallery.Of(s.A, "all", "").Find(delegate (ModCard x) { return x.Id == w[0]; }); if (c != null) { Gallery.Show(p, c, null); shot("live_" + w[0] + (i == 2 ? "2" : "")); s.CloseAll(); }
                for (int k = 1; k < w.Length; k++) s.A.S.Set(w[k].Split('=')[0], was[k - 1]);
            }
        }
    }

    // One of them. The stage: a picture of 16:9 at the left; Side: what stands at its right.
    abstract class LiveView : Grid
    {
        public const double High = 288, Gap = 16;
        protected Page P; protected Hub A; protected Action Changed; protected double Wide;
        protected double StageW { get { return Math.Round(High * 16 / 9); } }
        protected double SideW { get { return Wide - StageW - Gap; } }
        public void Start(Page p, double width, Action changed)
        {
            P = p; A = p.A; Changed = changed ?? delegate { }; Wide = width; Width = width; HorizontalAlignment = HorizontalAlignment.Left; Margin = new Thickness(0, 0, 0, 14); SnapsToDevicePixels = true;
            Build(); Fresh();
        }
        protected abstract void Build();
        public abstract void Fresh();
        protected void Put(FrameworkElement stage, FrameworkElement side)
        {
            Height = High; stage.Width = StageW; stage.Height = High; stage.HorizontalAlignment = HorizontalAlignment.Left; stage.Clip = new RectangleGeometry(new Rect(0, 0, StageW, High), 8, 8); Children.Add(stage);
            if (side == null) return;
            if (side is WrapPanel) { var g = new StackPanel(); g.Children.Add(side); side = g; }      // its tiles reach a little past the edge
            side.Width = SideW; side.HorizontalAlignment = HorizontalAlignment.Right; Children.Add(side);
        }
        // A setting picked here.
        protected void Set(string key, string value) { peekKey = null; A.S.Set(key, value); A.Saved(key); Fresh(); Changed(); }
        // What stands under the mouse or the keys is shown before it is picked.
        string peekKey, peek; protected void Peek(string key, string value, bool on) { if (on) { peekKey = key; peek = value; } else if (peekKey == key && peek == value) peekKey = null; else return; Show(); }
        protected virtual void Show() { Fresh(); }
        protected string Set1(string key) { return A.S.Get(key).Trim(); }
        protected string Now(string key) { return key == peekKey ? peek : Set1(key); }
        // The width of one of so many tiles beside each other.
        protected double Each(int row) { return Math.Floor((SideW + 5) / row); }
        protected static string ValueName(string key, string value)
        {
            var r = Gallery.Row(key); if (r == null) return value;
            foreach (var c in r.Choices) foreach (string v in c.Value.Split('|')) if (v == value) return T.Of(c.Name);
            return value;
        }
    }

    // Something to pick: a small picture with its name below. The chosen one has a red edge.
    class Tile : Stop
    {
        readonly Border pic, frame; readonly TextBlock name; bool on;
        public Tile(string s, double w, double h, Brush b, Action a)
        {
            Say = s; Cursor = Cursors.Hand; Width = w + 7; CornerRadius = new CornerRadius(7); Padding = new Thickness(2); Click += a;
            pic = new Border { Width = w - 4, Height = h - 4, CornerRadius = new CornerRadius(3.5), Background = b };
            frame = new Border { BorderThickness = new Thickness(2), CornerRadius = new CornerRadius(5), Child = pic, HorizontalAlignment = HorizontalAlignment.Left };
            name = Ui.Label(s, 11.5, Ui.Dim); name.Margin = new Thickness(2, 1, 0, 1); name.MaxWidth = w;
            var all = new StackPanel(); all.Children.Add(frame); all.Children.Add(name); Child = all; Look();
        }
        public Action<bool> Near; bool near;        // told when the mouse or the keys come and go
        public bool On1 { get { return on; } set { on = value; Look(); } }
        protected override void Look()
        {
            base.Look(); if (frame == null) return; if (near != (over || mark)) { near = over || mark; if (Near != null) Near(near); }
            frame.BorderBrush = on ? Ui.Red : over ? Ui.Knob : Ui.None; name.Foreground = on || over || mark ? Ui.Text : Ui.Dim; name.FontWeight = on ? FontWeights.SemiBold : FontWeights.Normal;
        }
    }

    // A race as a drawing: what the mods are shown on where the player has no picture of their own. 960 x 540.
    static class Scene
    {
        public const int W = 960, H = 540;
        static readonly Dictionary<string, BitmapSource> made = new Dictionary<string, BitmapSource>();
        static Brush B(int rgb) { var b = new SolidColorBrush(Ui.Rgb(rgb)); b.Freeze(); return b; }
        static Brush B(int rgb, double a) { var c = Ui.Rgb(rgb); c.A = (byte)Math.Round(255 * a); var b = new SolidColorBrush(c); b.Freeze(); return b; }
        static Brush Down(params object[] at)       // colour, place, colour, place...
        {
            var g = new LinearGradientBrush { StartPoint = new Point(0, 0), EndPoint = new Point(0, 1) };
            for (int i = 0; i < at.Length; i += 2) g.GradientStops.Add(new GradientStop(Ui.Rgb((int)at[i]), Convert.ToDouble(at[i + 1], CultureInfo.InvariantCulture)));
            g.Freeze(); return g;
        }
        static Geometry Poly(params double[] p)
        {
            var g = new StreamGeometry(); using (var c = g.Open()) { c.BeginFigure(new Point(p[0], p[1]), true, true); for (int i = 2; i < p.Length; i += 2) c.LineTo(new Point(p[i], p[i + 1]), true, true); }
            g.Freeze(); return g;
        }

        // kind: "" a sunny race; "road" the same without the player's car; "bare" without any; "wet" with rain on the way.
        public static BitmapSource Of(string kind)
        {
            BitmapSource b; if (made.TryGetValue(kind, out b)) return b;
            var v = new DrawingVisual(); using (var dc = v.RenderOpen()) Draw(dc, kind);
            var r = new RenderTargetBitmap(W, H, 96, 96, PixelFormats.Pbgra32); r.Render(v); r.Freeze(); made[kind] = r; return r;
        }

        // A piece of it, w wide from x, y on, drawn anew that large.
        public static BitmapSource Near(string kind, double x, double y, double w, int wide)
        {
            var v = new DrawingVisual(); using (var dc = v.RenderOpen()) { double k = wide / w; dc.PushTransform(new ScaleTransform(k, k)); dc.PushTransform(new TranslateTransform(-x, -y)); Draw(dc, kind); }
            var r = new RenderTargetBitmap(wide, wide * 9 / 16, 96, 96, PixelFormats.Pbgra32); r.Render(v); r.Freeze(); return r;
        }

        // The road at a place t of its way from the horizon (0) to the picture's lower edge (1): a gentle bend to the left far away.
        static double Mid(double t) { double far = 1 - t; return 480 - 150 * far * far * far; }
        static double Half(double t) { return 6 + 700 * t * t * 0.62 + 300 * t * 0.62; }
        static double Y(double t) { return 238 + 302 * t; }
        static Geometry Band(double from, double to, double t0, double t1)       // from, to: in halves of the road's width, -1 its left edge
        {
            var g = new StreamGeometry();
            using (var c = g.Open())
            {
                const int n = 14; c.BeginFigure(new Point(Mid(t0) + Half(t0) * from, Y(t0)), true, true);
                for (int i = 1; i <= n; i++) { double t = t0 + (t1 - t0) * i / n; c.LineTo(new Point(Mid(t) + Half(t) * from, Y(t)), true, false); }
                for (int i = n; i >= 0; i--) { double t = t0 + (t1 - t0) * i / n; c.LineTo(new Point(Mid(t) + Half(t) * to, Y(t)), true, false); }
            }
            g.Freeze(); return g;
        }

        static void Draw(DrawingContext dc, string kind)
        {
            bool wet = kind == "wet"; var rnd = new Random(5);
            dc.DrawRectangle(wet ? Down(0x5E6873, 0, 0x8C959C, 0.7, 0xA9AFB1, 1) : Down(0x3F78B8, 0, 0x7FB0D6, 0.55, 0xD9E3DF, 0.86, 0xF3E3C2, 1), null, new Rect(0, 0, W, 242));
            // clouds
            for (int i = 0; i < 26; i++)
            {
                double x = rnd.NextDouble() * 1060 - 50, y = 24 + rnd.NextDouble() * 120, w = 60 + rnd.NextDouble() * 150;
                var g = new RadialGradientBrush(Color.FromArgb((byte)(wet ? 90 : 120), 255, 255, 255), Color.FromArgb(0, 255, 255, 255)); g.Freeze();
                dc.DrawEllipse(wet ? B(0x4B535B, 0.10) : g, null, new Point(x, y), w, 9 + w * 0.09);
            }
            // hills, then trees
            dc.DrawGeometry(B(wet ? 0x707B82 : 0x7E95A6), null, Poly(0, 205, 90, 178, 190, 190, 300, 160, 420, 186, 530, 168, 640, 190, 760, 158, 860, 184, 960, 170, 960, 245, 0, 245));
            dc.DrawGeometry(B(wet ? 0x5A675F : 0x6A8264), null, Poly(0, 222, 140, 200, 260, 214, 400, 198, 560, 216, 700, 200, 830, 214, 960, 196, 960, 250, 0, 250));
            int[] leaves = wet ? new[] { 0x3A4A3C, 0x43533F, 0x50583C } : new[] { 0x3F5B34, 0x54703A, 0x8A7A32, 0xA7682C, 0x4A6636 };
            for (int i = 0; i < 230; i++)
            {
                double x = 420 + rnd.NextDouble() * 560, up = Math.Max(0, (x - 560) / 400); double y = 238 - rnd.NextDouble() * (10 + 46 * up), r = 6 + rnd.NextDouble() * (6 + 12 * up);
                dc.DrawEllipse(B(leaves[rnd.Next(leaves.Length)]), null, new Point(x, y), r * 1.25, r);
            }
            // grass
            dc.DrawRectangle(wet ? Down(0x5B6B49, 0, 0x3D4C33, 1) : Down(0x8A9A52, 0, 0x5E7A37, 0.4, 0x47632C, 1), null, new Rect(0, 238, W, 302));
            // the stand at the left, with people
            dc.DrawGeometry(B(wet ? 0x565B60 : 0x70767C), null, Poly(0, 96, 250, 176, 300, 238, 0, 262));
            dc.DrawGeometry(B(wet ? 0x3D4247 : 0xC9CDD0), null, Poly(0, 66, 262, 164, 262, 174, 0, 92));
            int[] people = { 0xC64A3C, 0xE2D9C6, 0x3E68A8, 0xD8A23A, 0x2D3540, 0x8FA6B8, 0xF1F1EC, 0x7A3A34 };
            for (int row = 0; row < 11; row++)
                for (double x = 4; x < 282; x += 5.2 - x * 0.007)
                {
                    double k = x / 300, top = 108 + (180 - 108) * k, low = 258 - 20 * k, y = top + (low - top) * (row + 0.5) / 11; if (rnd.NextDouble() < 0.16) continue;
                    dc.DrawRectangle(B(people[rnd.Next(people.Length)], wet ? 0.62 : 0.9), null, new Rect(x, y, 3.4 - 1.8 * k, 5.4 - 3.2 * k));
                }
            // boards at the right, the wall at the left
            int[] boards = { 0xC8362E, 0xF0EDE4, 0x27496D, 0xE0A92E, 0x2F6B57 };
            for (int i = 0; i < 9; i++) { double t0 = 0.045 + 0.055 * i * (1 + i * 0.16), t1 = t0 + 0.055 * (1 + i * 0.3); if (t1 > 0.8) break; Board(dc, t0, t1, 1.42, B(boards[i % 5], wet ? 0.75 : 1)); }
            for (int i = 0; i < 9; i++) { double t0 = 0.045 + 0.055 * i * (1 + i * 0.16), t1 = t0 + 0.055 * (1 + i * 0.3); if (t1 > 0.8) break; Board(dc, t0, t1, -1.36, B(i % 2 == 0 ? 0xD9DAD6 : 0xBFC3C4, wet ? 0.7 : 1)); }
            // the road
            dc.DrawGeometry(wet ? Down(0x8B9196, 0, 0x4B5055, 0.5, 0x383C40, 1) : Down(0x8E8C88, 0, 0x67676A, 0.35, 0x4C4C50, 1), null, Band(-1, 1, 0, 1));
            dc.DrawGeometry(B(0x1E1E22, wet ? 0.18 : 0.20), null, Band(-0.42, -0.14, 0.02, 1)); dc.DrawGeometry(B(0x1E1E22, wet ? 0.18 : 0.20), null, Band(0.10, 0.38, 0.02, 1));
            for (int i = 0; i < 1500; i++) { double t = Math.Sqrt(rnd.NextDouble()), u = rnd.NextDouble() * 2 - 1; dc.DrawRectangle(B(rnd.Next(2) == 0 ? 0xFFFFFF : 0x000000, 0.05 + 0.05 * t), null, new Rect(Mid(t) + Half(t) * u, Y(t), 1 + 3 * t, 0.8 + 1.2 * t)); }
            if (wet) { dc.DrawGeometry(B(0xC4CBD0, 0.22), null, Band(-0.75, -0.25, 0.1, 0.72)); dc.DrawGeometry(B(0xC4CBD0, 0.18), null, Band(0.3, 0.85, 0.2, 0.9)); }
            dc.DrawGeometry(B(0xEFEFEA, wet ? 0.65 : 0.92), null, Band(-0.965, -0.93, 0.01, 1)); dc.DrawGeometry(B(0xEFEFEA, wet ? 0.65 : 0.92), null, Band(0.93, 0.965, 0.01, 1));
            for (int side = -1; side <= 1; side += 2)
                for (int i = 0; i < 34; i++)
                {
                    double a = i / 34.0, b2 = (i + 1) / 34.0, t0 = 0.03 + 0.97 * a * a, t1 = 0.03 + 0.97 * b2 * b2;
                    dc.DrawGeometry(B(i % 2 == 0 ? 0xC93A31 : 0xF1EFE8, wet ? 0.75 : 1), null, side < 0 ? Band(-1.09, -1, t0, t1) : Band(1, 1.09, t0, t1));
                }
            // the cars
            if (kind != "bare") { Car(dc, 398, 258, 0.34, 0xF0B429, wet, 0); Car(dc, 452, 274, 0.52, 0xC4342B, wet, 0); Car(dc, 660, 322, 1.12, 0x2B63B5, wet, 0); }
            if (kind != "road" && kind != "bare") Car(dc, 470, 470, 2.05, 0xE9E7E1, wet, 1);
        }
        static void Board(DrawingContext dc, double t0, double t1, double at, Brush b)
        {
            double x0 = Mid(t0) + Half(t0) * at, x1 = Mid(t1) + Half(t1) * at;
            dc.DrawGeometry(b, null, Poly(x0, Y(t0) - 6 - 66 * t0, x1, Y(t1) - 6 - 66 * t1, x1, Y(t1), x0, Y(t0)));
            dc.DrawGeometry(B(0x000000, 0.16), null, Poly(x0, Y(t0) - 2 - 14 * t0, x1, Y(t1) - 2 - 14 * t1, x1, Y(t1), x0, Y(t0)));
        }

        // A car from behind, 100 wide at k = 1, on the ground at x, y.
        public static void Car(DrawingContext dc, double x, double y, double k, int paint, bool wet, int own)
        {
            dc.PushTransform(new TranslateTransform(x, y)); dc.PushTransform(new ScaleTransform(k, k));
            var sh = new RadialGradientBrush(Color.FromArgb(190, 8, 8, 10), Color.FromArgb(0, 8, 8, 10)); sh.Freeze(); dc.DrawEllipse(sh, null, new Point(0, 0), 66, 9);
            dc.DrawRoundedRectangle(B(0x141416), null, new Rect(-47, -13, 17, 15), 3, 3); dc.DrawRoundedRectangle(B(0x141416), null, new Rect(30, -13, 17, 15), 3, 3);
            Color c = Ui.Rgb(paint); Func<double, Color> to = delegate (double f) { return Color.FromRgb((byte)Math.Min(255, c.R * f), (byte)Math.Min(255, c.G * f), (byte)Math.Min(255, c.B * f)); };
            var body = new LinearGradientBrush { StartPoint = new Point(0, 0), EndPoint = new Point(0, 1) }; foreach (var s in new[] { new[] { 1.12, 0 }, new[] { 1.0, 0.35 }, new[] { 0.72, 0.7 }, new[] { 0.5, 1 } }) body.GradientStops.Add(new GradientStop(to(s[0]), s[1])); body.Freeze();
            // the roof with its glass, then the body
            dc.DrawGeometry(body, null, Geometry.Parse("M-37,-33 C-34,-45 -29,-55 -24,-57 C-12,-60 12,-60 24,-57 C29,-55 34,-45 37,-33 Z"));
            dc.DrawGeometry(Down(0x3A4654, 0, 0x161B22, 0.6, 0x20262E, 1), null, Geometry.Parse("M-31,-34 C-29,-43 -25,-51 -21.5,-53 C-11,-55 11,-55 21.5,-53 C25,-51 29,-43 31,-34 Z"));
            dc.DrawGeometry(B(0xFFFFFF, 0.13), null, Geometry.Parse("M-26,-36 L-18,-52.5 L-6,-53.6 L-16,-35 Z"));
            dc.DrawGeometry(body, null, Geometry.Parse("M-46,-7 C-51,-12 -51,-26 -47,-31 C-43,-36 -28,-37 0,-37 C28,-37 43,-36 47,-31 C51,-26 51,-12 46,-7 Z"));
            dc.DrawRectangle(B(0xFFFFFF, 0.16), null, new Rect(-38, -36.2, 76, 1.3));
            dc.DrawRoundedRectangle(B(0x17181B), null, new Rect(-45, -13, 90, 9), 4, 4);
            foreach (int s in new[] { -1, 1 })
            {
                dc.DrawRoundedRectangle(B(0x4A0D0E), null, new Rect(s < 0 ? -46 : 27, -31, 19, 9), 4, 4);
                dc.DrawEllipse(B(0xE4342E), null, new Point(s * 40, -26.5), 4, 3.4); dc.DrawEllipse(B(0xE4342E, 0.85), null, new Point(s * 31.5, -26.5), 3, 2.8);
                dc.DrawEllipse(B(0xFFB9A8, 0.9), null, new Point(s * 40 - 0.6, -27.4), 1.4, 1);
                dc.DrawEllipse(B(0x8C8F94), null, new Point(s * 25, -5.6), 3.2, 2.3); dc.DrawEllipse(B(0x0C0C0D), null, new Point(s * 25, -5.6), 2.2, 1.5);
            }
            dc.DrawRoundedRectangle(B(0xE7E5DC), null, new Rect(-10, -23.5, 20, 7), 1, 1); if (own == 1) dc.DrawRectangle(B(0x2B2C30), null, new Rect(-7, -21.4, 14, 2.6));
            if (wet) foreach (int s in new[] { -1, 1 }) { var g = new RadialGradientBrush(Color.FromArgb(120, 214, 220, 224), Color.FromArgb(0, 214, 220, 224)); g.Freeze(); dc.DrawEllipse(g, null, new Point(s * 42, 1), 26, 15); }
            dc.Pop(); dc.Pop();
        }

        // The player's newest picture of the game (their screenshots), else null. Never in the launcher's own pictures.
        public static BitmapSource Own(Hub A)
        {
            if (A.Look) return null;
            try
            {
                string set = A.S.Get("GT5_SHOT_DIR").Trim(), dir = Path.Combine(A.P.Gt5, set == "" ? "screenshots" : set); if (!Directory.Exists(dir)) return null;
                var l = new List<FileInfo>(); foreach (var f in new DirectoryInfo(dir).GetFiles()) { string e = f.Extension.ToLowerInvariant(); if (e == ".png" || e == ".jpg") l.Add(f); }
                l.Sort(delegate (FileInfo a, FileInfo b) { return b.LastWriteTimeUtc.CompareTo(a.LastWriteTimeUtc); });
                for (int i = 0; i < l.Count && i < 4; i++)
                {
                    var p = new BitmapImage(); p.BeginInit(); p.CacheOption = BitmapCacheOption.OnLoad; p.CreateOptions = BitmapCreateOptions.IgnoreColorProfile; p.UriSource = new Uri(l[i].FullName); p.DecodePixelWidth = W; p.EndInit(); p.Freeze();
                    double r = (double)p.PixelWidth / p.PixelHeight; if (r > 1.25) return p;
                }
            }
            catch { }
            return null;
        }
        // The game's own photos, once they are read from its disc (GamePics): a car at a track. null without them.
        static readonly string[][] Views = { new[] { "new_fisco", "miura_p400_proto_67" }, new[] { "matterhorn", "gallardo_lp560_4_08" }, new[] { "trialmt", "s2000_99" } };
        public static BitmapSource Game(Hub A)
        {
            if (!GamePics.Any(A.P)) return null;
            foreach (var v in Views)
            {
                BitmapSource t = GamePics.Photo(A.P, v[0]), c = GamePics.Car(A.P, v[1]); if (t == null || c == null) continue;
                double k = Math.Max((double)W / t.PixelWidth, (double)H / t.PixelHeight), w = t.PixelWidth * k, h = t.PixelHeight * k, cw = W * 0.7, ch = cw * c.PixelHeight / c.PixelWidth; var d = new DrawingVisual(); RenderOptions.SetBitmapScalingMode(d, BitmapScalingMode.HighQuality);
                using (var dc = d.RenderOpen()) { dc.DrawImage(t, new Rect((W - w) / 2, (H - h) / 2, w, h)); dc.PushOpacityMask(RaceLook.Edge); dc.DrawImage(c, new Rect((W - cw) / 2, H - ch * 0.97, cw, ch)); dc.Pop(); }
                var r = new RenderTargetBitmap(W, H, 96, 96, PixelFormats.Pbgra32); r.Render(d); r.Freeze(); return r;
            }
            return null;
        }
        // Cut to 16:9 in the middle and made w x h, four bytes a point.
        public static byte[] Points(BitmapSource s, int w, int h)
        {
            double k = Math.Max((double)w / s.PixelWidth, (double)h / s.PixelHeight), dw = s.PixelWidth * k, dh = s.PixelHeight * k; var v = new DrawingVisual(); RenderOptions.SetBitmapScalingMode(v, BitmapScalingMode.HighQuality);
            using (var dc = v.RenderOpen()) dc.DrawImage(s, new Rect((w - dw) / 2, (h - dh) / 2, dw, dh));
            var r = new RenderTargetBitmap(w, h, 96, 96, PixelFormats.Pbgra32); r.Render(v); var b = new byte[w * h * 4]; r.CopyPixels(b, w * 4, 0); return b;
        }
        public static BitmapSource Picture(byte[] b, int w, int h) { var p = BitmapSource.Create(w, h, 96, 96, PixelFormats.Bgr32, null, b, w * 4); p.Freeze(); return p; }
    }
}
