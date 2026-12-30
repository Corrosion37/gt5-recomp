// The colour looks and the menus' styles on a picture: the player's newest one of the game, or the drawn race.
using System;
using System.Collections.Generic;
using System.Globalization;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Input;
using System.Windows.Media;
using System.Windows.Media.Imaging;
using System.Windows.Shapes;

namespace Gt5Launcher
{
    // The named looks as the game has them (GT5/src/menu/gt5_look_grades.h: the same numbers, compared by grade_test.py).
    class Grade
    {
        public string Name; public float Curve, Black, White, Sat, Corners, Grain; public float[] Lo, Hi; public int Rows;
        static Grade G(string n, float curve, float black, float white, float l0, float l1, float l2, float h0, float h1, float h2, float sat, float corners, float grain, int rows)
        { return new Grade { Name = n, Curve = curve, Black = black, White = white, Lo = new[] { l0, l1, l2 }, Hi = new[] { h0, h1, h2 }, Sat = sat, Corners = corners, Grain = grain, Rows = rows }; }
        public static readonly Grade[] All =
        {
            G("vivid",    0.26f, 0.00f, 1.00f, 0.000f, 0.000f, 0.000f, 0.000f, 0.000f, 0.000f, 1.55f, 0.00f, 0.00f, 0),
            G("warm",     0.06f, 0.00f, 1.00f, 0.016f, 0.000f, -0.018f, 0.055f, 0.014f, -0.075f, 1.06f, 0.00f, 0.00f, 0),
            G("cool",     0.06f, 0.00f, 1.00f, -0.030f, 0.000f, 0.045f, -0.050f, 0.000f, 0.035f, 0.95f, 0.00f, 0.00f, 0),
            G("soft",     -0.18f, 0.04f, 0.98f, 0.000f, 0.000f, 0.000f, 0.010f, 0.004f, 0.000f, 0.82f, 0.00f, 0.00f, 0),
            G("mono",     0.32f, 0.00f, 1.00f, 0.000f, 0.000f, 0.000f, 0.000f, 0.000f, 0.000f, 0.00f, 0.12f, 0.12f, 0),
            G("film",     0.36f, 0.03f, 0.97f, -0.020f, 0.008f, 0.045f, 0.050f, 0.015f, -0.065f, 0.90f, 0.18f, 0.18f, 0),
            G("dramatic", 0.62f, 0.00f, 1.00f, 0.000f, 0.000f, 0.020f, 0.012f, 0.004f, -0.020f, 1.12f, 0.32f, 0.00f, 0),
            G("faded",    0.00f, 0.11f, 0.95f, 0.000f, 0.010f, 0.030f, 0.014f, 0.004f, -0.012f, 0.70f, 0.00f, 0.00f, 0),
            G("vintage",  0.18f, 0.06f, 0.94f, 0.038f, 0.008f, -0.020f, 0.038f, 0.015f, -0.090f, 0.60f, 0.32f, 0.28f, 0),
            G("bleach",   0.62f, 0.00f, 1.00f, 0.000f, 0.004f, 0.012f, 0.000f, 0.000f, 0.000f, 0.38f, 0.12f, 0.18f, 0),
            G("golden",   0.16f, 0.01f, 1.00f, 0.040f, -0.004f, 0.026f, 0.095f, 0.028f, -0.140f, 1.12f, 0.12f, 0.00f, 0),
            G("night",    0.25f, 0.00f, 0.72f, -0.022f, -0.004f, 0.062f, -0.115f, -0.040f, 0.055f, 0.58f, 0.36f, 0.00f, 0),
            G("teal",     0.36f, 0.01f, 1.00f, -0.055f, 0.014f, 0.052f, 0.060f, 0.008f, -0.075f, 1.08f, 0.16f, 0.00f, 0),
            G("console",  0.10f, 0.00f, 1.00f, 0.000f, 0.000f, 0.000f, 0.000f, 0.000f, 0.000f, 1.20f, 0.00f, 0.00f, 360),
        };
        public static Grade Of(string name) { return Array.Find(All, delegate (Grade g) { return g.Name.Equals(name, StringComparison.OrdinalIgnoreCase); }); }
        static float Unit(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
        public void Colour(float r, float g, float b, float[] o)
        {
            r = Unit(r); g = Unit(g); b = Unit(b);
            r += Curve * (r * r * (3 - 2 * r) - r); g += Curve * (g * g * (3 - 2 * g) - g); b += Curve * (b * b * (3 - 2 * b) - b);
            float l = r * 0.2126f + g * 0.7152f + b * 0.0722f, k = Sat; if (k > 1) k = 1 + (k - 1) * (1 - (Math.Max(r, Math.Max(g, b)) - Math.Min(r, Math.Min(g, b))));
            float lo = (1 - l) * (1 - l), hi = l * l;
            o[0] = Unit(Black + Unit(l + (r - l) * k + Lo[0] * lo + Hi[0] * hi) * (White - Black));
            o[1] = Unit(Black + Unit(l + (g - l) * k + Lo[1] * lo + Hi[1] * hi) * (White - Black));
            o[2] = Unit(Black + Unit(l + (b - l) * k + Lo[2] * lo + Hi[2] * hi) * (White - Black));
        }
    }

    // The four sliders below the looks, as the game's picture takes them (gt5_look.cpp: from_settings, model).
    class Sliders
    {
        public float Sat = 1, Con = 1, Bri; public readonly float[] Gain = { 1, 1, 1 };
        public static Sliders Of(Settings s)
        {
            Func<string, double, double, double, float> at = delegate (string k, double none, double min, double max) { double v; return (float)Math.Max(min, Math.Min(max, double.TryParse(s.Get(k), NumberStyles.Float, CultureInfo.InvariantCulture, out v) ? v : none)); };
            float w = at("GT5_LOOK_WARM", 0, -20, 20) / 100; var o = new Sliders { Sat = at("GT5_LOOK_COLOUR", 100, 0, 200) / 100, Con = at("GT5_LOOK_CONTRAST", 100, 50, 150) / 100, Bri = at("GT5_LOOK_BRIGHT", 0, -20, 20) / 100 };
            o.Gain[0] = 1 + w; o.Gain[2] = 1 - w; return o;
        }
        public void Do(ref float r, ref float g, ref float b)
        {
            r *= Gain[0]; g *= Gain[1]; b *= Gain[2]; float l = r * 0.2126f + g * 0.7152f + b * 0.0722f; r = One(r, l); g = One(g, l); b = One(b, l);
        }
        float One(float c, float l) { float v = (l + (c - l) * Sat - 0.5f) * Con + 0.5f + Bri; return v < 0 ? 0 : v > 1 ? 1 : v; }
    }

    class LiveLooks : LiveView
    {
        const int PW = 768, PH = 432, TW = 120, TH = 68;
        byte[] big, small; readonly List<Tile> tiles = new List<Tile>(); readonly List<string> values = new List<string>();
        readonly Split split = new Split();
        protected override void Build()
        {
            var from = Scene.Own(A) ?? Scene.Game(A) ?? Scene.Of(""); big = Scene.Points(from, PW, PH); small = Scene.Points(from, TW, TH);
            var grid = new WrapPanel { Margin = new Thickness(0, -3, -5, 0), ItemWidth = Each(3) };
            values.Add(""); foreach (var g in Grade.All) values.Add(g.Name);
            double w = Each(3) - 9; const double h = 31;
            foreach (string v in values)
            {
                string at = v; var g = Grade.Of(v);
                var t = new Tile(ValueName("GT5_LOOK", v), w, h, new ImageBrush(Scene.Picture(Do(small, TW, TH, g, null), TW, TH)) { Stretch = Stretch.UniformToFill }, delegate { Set("GT5_LOOK", at); }) { Near = delegate (bool on) { Peek("GT5_LOOK", at, on); } };
                tiles.Add(t); grid.Children.Add(t);
            }
            split.Before = Scene.Picture(big, PW, PH); Put(split, grid);
        }
        public override void Fresh()
        {
            string now = Now("GT5_LOOK").ToLowerInvariant(); if (now == "off" || now == "0") now = "";
            string set = Set1("GT5_LOOK").ToLowerInvariant(); if (set == "off" || set == "0") set = ""; for (int i = 0; i < tiles.Count; i++) tiles[i].On1 = values[i] == set;
            split.After = Scene.Picture(Do(big, PW, PH, Grade.Of(now), Sliders.Of(A.S)), PW, PH);
        }
        // Four bytes a point, blue first.
        public static byte[] Do(byte[] from, int w, int h, Grade g, Sliders s)
        {
            var to = new byte[from.Length]; var o = new float[3]; int block = g != null && g.Rows > 0 ? Math.Max(1, (int)Math.Round((double)h / g.Rows)) : 0; var rnd = new Random(1);
            for (int y = 0; y < h; y++)
                for (int x = 0; x < w; x++)
                {
                    int i = (y * w + x) * 4, f = block > 1 ? (Math.Min(h - 1, y / block * block + block / 2) * w + Math.Min(w - 1, x / block * block + block / 2)) * 4 : i;
                    float b = from[f] / 255f, gr = from[f + 1] / 255f, r = from[f + 2] / 255f;
                    if (s != null) s.Do(ref r, ref gr, ref b);
                    if (g != null) { g.Colour(r, gr, b, o); r = o[0]; gr = o[1]; b = o[2]; }
                    if (g != null && g.Corners > 0) { float dx = (2f * x + 1) / w - 1, dy = (2f * y + 1) / h - 1, d = (dx * dx + dy * dy) / 2, k = 1 - g.Corners * 0.7f * d * d; r *= k; gr *= k; b *= k; }
                    if (g != null && g.Grain > 0) { float n = ((float)rnd.NextDouble() - 0.5f) * g.Grain * 0.10f; r += n; gr += n; b += n; }
                    to[i] = B(b); to[i + 1] = B(gr); to[i + 2] = B(r); to[i + 3] = 255;
                }
            return to;
        }
        static byte B(float v) { return (byte)(v <= 0 ? 0 : v >= 1 ? 255 : v * 255 + 0.5f); }
    }

    // The menus' styles (GT5/src/menu/gt5_menustyle.cpp: the same numbers) on a page drawn here.
    class MenuShades
    {
        public string Name; public float[] At, R, G, B, Keep; public float Strong;
        public static readonly MenuShades[] All =
        {
            new MenuShades { Name = "bright", At = new[] { 0, 0.08f, 0.20f, 0.45f, 0.75f, 1 }, R = new[] { 0.20f, 0.30f, 0.395f, 0.61f, 0.86f, 1 }, G = new[] { 0.22f, 0.325f, 0.42f, 0.63f, 0.87f, 1 }, B = new[] { 0.25f, 0.36f, 0.455f, 0.66f, 0.89f, 1 }, Keep = new[] { 0.95f, 0.95f, 0.95f }, Strong = 0.75f },
            new MenuShades { Name = "night", At = new[] { 0, 0.12f, 0.35f, 0.65f, 0.85f, 1 }, R = new[] { 0, 0.050f, 0.235f, 0.53f, 0.75f, 0.93f }, G = new[] { 0, 0.045f, 0.195f, 0.44f, 0.64f, 0.80f }, B = new[] { 0, 0.052f, 0.175f, 0.35f, 0.50f, 0.62f }, Keep = new[] { 0.80f, 0.76f, 0.68f }, Strong = 0 },
            new MenuShades { Name = "classic", At = new[] { 0, 0.10f, 0.30f, 0.60f, 0.80f, 1 }, R = new[] { 0.012f, 0.040f, 0.140f, 0.45f, 0.73f, 0.98f }, G = new[] { 0.025f, 0.090f, 0.255f, 0.60f, 0.81f, 0.99f }, B = new[] { 0.075f, 0.205f, 0.445f, 0.78f, 0.90f, 1 }, Keep = new[] { 0.92f, 0.92f, 0.92f }, Strong = 0.80f },
        };
        static float Unit(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
        public static byte[] Do(byte[] from, string name)
        {
            var s = Array.Find(All, delegate (MenuShades x) { return x.Name == name; }); if (s == null) return from; var to = new byte[from.Length];
            for (int i = 0; i < from.Length; i += 4)
            {
                float b = from[i] / 255f, g = from[i + 1] / 255f, r = from[i + 2] / 255f, l = r * 0.2126f + g * 0.7152f + b * 0.0722f; int k = 0; while (k < 4 && l > s.At[k + 1]) k++;
                float t = Unit((l - s.At[k]) / (s.At[k + 1] - s.At[k])), d = Unit((Math.Max(r, Math.Max(g, b)) - Math.Min(r, Math.Min(g, b)) - 0.25f) / 0.45f), own = s.Strong * d * d * (3 - 2 * d);
                float vr = Unit(s.R[k] + (s.R[k + 1] - s.R[k]) * t + (r - l) * s.Keep[0]), vg = Unit(s.G[k] + (s.G[k + 1] - s.G[k]) * t + (g - l) * s.Keep[1]), vb = Unit(s.B[k] + (s.B[k + 1] - s.B[k]) * t + (b - l) * s.Keep[2]);
                to[i] = (byte)(255 * (vb + (b - vb) * own) + 0.5f); to[i + 1] = (byte)(255 * (vg + (g - vg) * own) + 0.5f); to[i + 2] = (byte)(255 * (vr + (r - vr) * own) + 0.5f); to[i + 3] = 255;
            }
            return to;
        }
    }
    class LiveMenus : LiveView
    {
        const int PW = 768, PH = 432;
        static readonly string[] Values = { "", "bright", "night", "classic" };
        byte[] page; readonly List<Tile> tiles = new List<Tile>(); readonly Image big = new Image { Stretch = Stretch.Fill };
        protected override void Build()
        {
            page = Scene.Points(Page1(), PW, PH); var small = Scene.Points(Page1(), 256, 144); var grid = new WrapPanel { Margin = new Thickness(0, -3, -5, 0), ItemWidth = Each(2) }; double w = Each(2) - 9;
            foreach (string v in Values) { string at = v; var t = new Tile(ValueName("GT5_MENU_STYLE", v), w, w * 9 / 16, new ImageBrush(Scene.Picture(MenuShades.Do(small, v), 256, 144)) { Stretch = Stretch.UniformToFill }, delegate { Set("GT5_MENU_STYLE", at); }) { Near = delegate (bool on) { Peek("GT5_MENU_STYLE", at, on); } }; t.Margin = new Thickness(0, 0, 0, 10); tiles.Add(t); grid.Children.Add(t); }
            Put(big, grid);
        }
        public override void Fresh() { string now = Now("GT5_MENU_STYLE").ToLowerInvariant(); for (int i = 0; i < tiles.Count; i++) tiles[i].On1 = Values[i] == Set1("GT5_MENU_STYLE").ToLowerInvariant(); big.Source = Scene.Picture(MenuShades.Do(page, now), PW, PH); }

        // A menu page as the game has them: dark, panels in rows, white and black text, one lit, a photo.
        static BitmapSource Page1()
        {
            Func<int, Brush> b = delegate (int c) { var x = new SolidColorBrush(Ui.Rgb(c)); x.Freeze(); return x; }; var v = new DrawingVisual();
            using (var dc = v.RenderOpen())
            {
                dc.DrawRectangle(new LinearGradientBrush(Ui.Rgb(0x2A2D33), Ui.Rgb(0x0A0B0E), 90), null, new Rect(0, 0, 960, 540));
                for (int i = 0; i < 7; i++) dc.DrawLine(new Pen(b(0x1F2228), 46), new Point(-40 + i * 190, 560), new Point(160 + i * 190, -20));
                dc.DrawRectangle(b(0x08090B), null, new Rect(0, 0, 960, 58)); dc.DrawRectangle(b(0x08090B), null, new Rect(0, 486, 960, 54)); dc.DrawRectangle(b(0xB51F27), null, new Rect(0, 56, 960, 2));
                Action<string, double, double, double, Brush, FontWeight> say = delegate (string s, double x, double y, double size, Brush c, FontWeight w) { dc.DrawText(new FormattedText(s, CultureInfo.InvariantCulture, FlowDirection.LeftToRight, new Typeface(Ui.Font, FontStyles.Normal, w, FontStretches.Normal), size, c), new Point(x, y)); };
                say("GT Mode", 34, 15, 22, b(0xF2F2F2), FontWeights.SemiBold); say("Lv. 14", 640, 17, 18, b(0xC9CCD2), FontWeights.Normal); say("Cr. 1,284,500", 760, 17, 18, b(0xF2F2F2), FontWeights.SemiBold);
                string[] names = { "A-Spec", "Garage", "Dealerships", "Used cars", "GT Auto", "Licences", "Special events", "Practice" };
                for (int i = 0; i < 8; i++)
                {
                    double x = 34 + i % 4 * 148, y = 92 + i / 4 * 128; bool lit = i == 1; dc.DrawRoundedRectangle(lit ? (Brush)new LinearGradientBrush(Ui.Rgb(0xFAFAFA), Ui.Rgb(0xBEC3CB), 90) : new LinearGradientBrush(Ui.Rgb(0x4A505A), Ui.Rgb(0x23262C), 90), new Pen(b(lit ? 0xFFFFFF : 0x5C626D), 1.5), new Rect(x, y, 136, 114), 6, 6);
                    dc.DrawEllipse(null, new Pen(b(lit ? 0x2A2D33 : 0xAEB4BE), 4), new Point(x + 68, y + 45), 19, 19); dc.DrawLine(new Pen(b(lit ? 0xB51F27 : 0xD6DAE0), 4), new Point(x + 68, y + 45), new Point(x + 68 + 13 * Math.Cos(i), y + 45 + 13 * Math.Sin(i)));
                    say(names[i], x + 10, y + 84, 15, b(lit ? 0x101114 : 0xEDEEF0), FontWeights.SemiBold);
                }
                dc.DrawRoundedRectangle(b(0x15171B), new Pen(b(0x5C626D), 1.5), new Rect(640, 92, 286, 242), 6, 6); dc.PushClip(new RectangleGeometry(new Rect(648, 100, 270, 152))); dc.DrawImage(Scene.Of(""), new Rect(648, 100, 270, 152)); dc.Pop();
                say("Sunday Cup", 654, 262, 19, b(0xF2F2F2), FontWeights.SemiBold); say("3 of 5 races won", 654, 292, 15, b(0xA5ABB5), FontWeights.Normal);
                for (int i = 0; i < 5; i++) dc.DrawEllipse(b(i < 3 ? 0xE2B33A : 0x3A3F48), null, new Point(824 + i * 20, 303), 7, 7);
                dc.DrawRoundedRectangle(b(0x1B1E23), null, new Rect(34, 358, 892, 104), 6, 6); say("Next event", 54, 370, 15, b(0xA5ABB5), FontWeights.Normal); say("Compact Car Race, 4 laps", 54, 394, 24, b(0xF2F2F2), FontWeights.SemiBold);
                dc.DrawRectangle(b(0x343942), null, new Rect(54, 438, 560, 8)); dc.DrawRectangle(b(0x2E7FD0), null, new Rect(54, 438, 342, 8)); say("Level 15", 634, 429, 15, b(0xC9CCD2), FontWeights.Normal);
            }
            var r = new RenderTargetBitmap(960, 540, 96, 96, PixelFormats.Pbgra32); r.Render(v); r.Freeze(); return r;
        }
    }

    // Two pictures, one over the other, with a line between them that the mouse or left and right move: as it was, as it is now.
    class Split : Stop
    {
        readonly Image was = new Image { Stretch = Stretch.Fill }, now = new Image { Stretch = Stretch.Fill };
        readonly Border line, l1, l2; double at = 0.5; bool held;
        public Split()
        {
            Presses = false; Cursor = Cursors.SizeWE; CornerRadius = new CornerRadius(8); Say = T.Get("li.before") + " / " + T.Get("li.after");
            foreach (var i in new[] { was, now }) RenderOptions.SetBitmapScalingMode(i, BitmapScalingMode.HighQuality);
            var g = new Grid(); g.Children.Add(was); g.Children.Add(now);
            var knob = new Border { Width = 30, Height = 30, CornerRadius = new CornerRadius(15), Background = Ui.Text, HorizontalAlignment = HorizontalAlignment.Center, VerticalAlignment = VerticalAlignment.Center, Margin = new Thickness(-15, 0, -15, 0) };
            var arrows = Ui.Icon("M6,4.4 L2.6,8 L6,11.6 M10,4.4 L13.4,8 L10,11.6", Ui.Bg, 1.6); knob.Child = arrows;
            line = new Border { Width = 2, Background = Ui.Text, HorizontalAlignment = HorizontalAlignment.Left, IsHitTestVisible = false }; g.Children.Add(line);
            var k = new Canvas { HorizontalAlignment = HorizontalAlignment.Left, VerticalAlignment = VerticalAlignment.Center, IsHitTestVisible = false }; Canvas.SetLeft(knob, 1); Canvas.SetTop(knob, -15); k.Children.Add(knob); line.Tag = k; g.Children.Add(k);
            l1 = Word(T.Get("li.before"), HorizontalAlignment.Left); l2 = Word(T.Get("li.after"), HorizontalAlignment.Right); g.Children.Add(l1); g.Children.Add(l2);
            Child = g; SizeChanged += delegate { Place(); };
            MouseLeftButtonDown += delegate (object s, MouseButtonEventArgs e) { held = CaptureMouse(); To(e.GetPosition(this).X); e.Handled = true; };
            MouseMove += delegate (object s, MouseEventArgs e) { if (held) To(e.GetPosition(this).X); };
            MouseLeftButtonUp += delegate (object s, MouseButtonEventArgs e) { held = false; ReleaseMouseCapture(); e.Handled = true; };
        }
        static Border Word(string s, HorizontalAlignment side) { return new Border { Background = Ui.Shade, CornerRadius = new CornerRadius(4), Padding = new Thickness(8, 2, 8, 3), Margin = new Thickness(10), HorizontalAlignment = side, VerticalAlignment = VerticalAlignment.Bottom, IsHitTestVisible = false, Child = Ui.Label(s, 12, Ui.Text) }; }
        public ImageSource Before { set { was.Source = value; } }
        public ImageSource After { set { now.Source = value; } }
        void To(double x) { at = Math.Max(0, Math.Min(1, x / Math.Max(1, ActualWidth))); Place(); }
        void Place()
        {
            double w = ActualWidth, h = ActualHeight; if (w <= 0) return; double x = Math.Round(w * at);
            now.Clip = new RectangleGeometry(new Rect(x, 0, Math.Max(0, w - x), h)); line.Margin = new Thickness(x - 1, 0, 0, 0); ((Canvas)line.Tag).Margin = new Thickness(x - 1, 0, 0, 0);
            l1.Opacity = at > 0.16 ? 1 : 0; l2.Opacity = at < 0.84 ? 1 : 0;
        }
        public override bool On(NavKey k)
        {
            if (k != NavKey.Left && k != NavKey.Right) return base.On(k);
            if ((k == NavKey.Left && at <= 0) || (k == NavKey.Right && at >= 1)) return false;
            at = Math.Max(0, Math.Min(1, at + (k == NavKey.Left ? -0.125 : 0.125))); Place(); return true;
        }
    }
}
