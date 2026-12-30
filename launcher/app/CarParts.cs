// What the windows about cars are made of: a car's photo on its card, the book of all cars (photos, makers at the left, a search, an order),
// an engine's curves before and after, and figures that say what changed.
using System;
using System.Collections.Generic;
using System.Globalization;
using System.Windows;
using System.Windows.Automation.Peers;
using System.Windows.Controls;
using System.Windows.Input;
using System.Windows.Media;
using System.Windows.Media.Imaging;
using System.Windows.Shapes;


namespace Gt5Launcher
{
    static class CarLook
    {
        static Brush floor;
        // What a car stands on: a studio, a little lighter where the car is.
        public static Brush Floor
        {
            get
            {
                if (floor != null) return floor;
                var b = new RadialGradientBrush { GradientOrigin = new Point(0.5, 0.62), Center = new Point(0.5, 0.62), RadiusX = 0.75, RadiusY = 0.85 };
                b.GradientStops.Add(new GradientStop(Ui.Rgb(0x3A4150), 0)); b.GradientStops.Add(new GradientStop(Ui.Rgb(0x232833), 0.55)); b.GradientStops.Add(new GradientStop(Ui.Rgb(0x171A21), 1));
                b.Freeze(); return floor = b;
            }
        }
        // A car in its studio. Without its picture: the first letters of its name, large and quiet.
        public static Border Photo(Paths p, Car c, double w, double h) { return Photo(p, c, w, h, 8); }
        public static Border Photo(Paths p, Car c, double w, double h, double round)
        {
            var b = new Border { Width = w, Height = h, CornerRadius = new CornerRadius(round), Background = Floor, ClipToBounds = true, SnapsToDevicePixels = true };
            Put(b, p, c, w, h); return b;
        }
        // Several cars beside each other, for what is about all of them.
        public static Border Row(Paths p, IList<Car> cars, double w, double h)
        {
            var b = new Border { Width = w, Height = h, CornerRadius = new CornerRadius(8), Background = Floor, ClipToBounds = true }; var c = new Canvas { ClipToBounds = true }; double one = Math.Min(w * 0.62, h * 1.12);
            for (int i = 0; i < cars.Count; i++)
            {
                var pic = cars[i] == null ? null : GamePics.Car(p, cars[i].Label); if (pic == null) continue;
                var m = new Image { Source = pic, Width = one, Height = one * 108 / 192 }; RenderOptions.SetBitmapScalingMode(m, BitmapScalingMode.HighQuality);
                Canvas.SetLeft(m, cars.Count < 2 ? (w - one) / 2 : (w - one) * i / (cars.Count - 1)); Canvas.SetTop(m, h * (i % 2 == 0 ? 0.30 : 0.10)); Panel.SetZIndex(m, i % 2 == 0 ? 1 : 0); c.Children.Add(m);
            }
            b.Child = c; return b;
        }
        public static void Put(Border b, Paths p, Car c, double w, double h, int colour = -1)
        {
            var pic = c == null ? null : colour >= 0 ? GamePics.Car(p, c.Label, colour) : GamePics.Car(p, c.Label);
            if (pic != null)
            {
                var i = new Image { Source = pic, Stretch = Stretch.Uniform, Margin = new Thickness(w * 0.02, 0, w * 0.02, 0) }; RenderOptions.SetBitmapScalingMode(i, BitmapScalingMode.HighQuality); b.Child = i;
            }
            else { var t = Ui.Bold(c == null ? "?" : Short(c), h * 0.24, Ui.Off); t.HorizontalAlignment = HorizontalAlignment.Center; b.Child = t; }
        }
        static string Short(Car c) { string s = c.Name.Split(' ')[0]; return s.Length > 7 ? s.Substring(0, 7) : s; }
        public static string Num(double v) { return v.ToString("#,0", CultureInfo.CurrentCulture); }
        // "280 PS · 1,540 kg · FR"
        public static string Line(Car c)
        {
            var l = new List<string>();
            if (c.Ps > 0) l.Add(Num(c.Ps) + " PS"); if (c.Kg > 0) l.Add(Num(c.Kg) + " kg"); if (c.Drive != "") l.Add(c.Drive);
            return string.Join("  ·  ", l.ToArray());
        }
        // A figure with its name under it: "280 PS" / "Power".
        public static FrameworkElement Figure(string value, string unit, string name)
        {
            var v = new TextBlock { FontSize = 22, Foreground = Ui.Text, FontWeight = FontWeights.SemiBold, TextTrimming = TextTrimming.CharacterEllipsis };
            v.Inlines.Add(new System.Windows.Documents.Run(value)); if (unit != "") v.Inlines.Add(new System.Windows.Documents.Run(" " + unit) { FontSize = 13, Foreground = Ui.Dim, FontWeight = FontWeights.Normal });
            var p = new StackPanel { Margin = new Thickness(0, 0, 26, 0) }; p.Children.Add(v); p.Children.Add(Ui.Label(name, 12.5, Ui.Dim)); return p;
        }
        // "103 → 500 PS", and by how much under it.
        public static FrameworkElement Change(double was, double now, string unit, string name, bool lessIsMore)
        {
            var v = new TextBlock { FontSize = 22, FontWeight = FontWeights.SemiBold, Foreground = Ui.Text };
            bool same = Math.Abs(was - now) < 0.5;
            if (!same) v.Inlines.Add(new System.Windows.Documents.Run(Num(was) + " → ") { FontSize = 14, Foreground = Ui.Dim, FontWeight = FontWeights.Normal });
            v.Inlines.Add(new System.Windows.Documents.Run(Num(now))); v.Inlines.Add(new System.Windows.Documents.Run(" " + unit) { FontSize = 13, Foreground = Ui.Dim, FontWeight = FontWeights.Normal });
            string by = same || was <= 0 ? "" : "  " + (now > was ? "+" : "−") + Math.Abs((now - was) / was * 100).ToString("0", CultureInfo.CurrentCulture) + "%";
            var n = new TextBlock { FontSize = 12.5, Foreground = Ui.Dim }; n.Inlines.Add(new System.Windows.Documents.Run(name));
            if (by != "") n.Inlines.Add(new System.Windows.Documents.Run(by) { Foreground = now > was != lessIsMore ? Ui.Text : Ui.Dim, FontWeight = FontWeights.SemiBold });
            var p = new StackPanel { Margin = new Thickness(0, 0, 30, 0) }; p.Children.Add(v); p.Children.Add(n); return p;
        }
    }

    // The engine's figures over its revs, one line for the car as it is (grey), one for what it gets (red). Under the mouse: what each gives there.
    class Curve : FrameworkElement
    {
        readonly bool power; readonly double[][] at = new double[2][], y = new double[2][]; readonly string[] names = new string[2];
        double mouse = -1;
        static readonly Brush was = Ui.Dim, now = Ui.Red;
        public Curve(bool power) { this.power = power; Height = 190; ClipToBounds = true; }
        // The curve of the database is torque; power is made of it (PS = kgfm × rpm / 716.2), and both are drawn to the figure the game shows.
        public void Set(int i, string name, double[] rpm, double[] torque, double factor)
        {
            names[i] = name ?? ""; at[i] = rpm; y[i] = null;
            if (rpm == null || torque == null || rpm.Length < 2) { at[i] = null; InvalidateVisual(); return; }
            y[i] = new double[rpm.Length]; for (int k = 0; k < rpm.Length; k++) y[i][k] = (power ? torque[k] * rpm[k] / 716.2 : torque[k]) * factor;
            InvalidateVisual();
        }
        static double Of(double[] x, double[] v, double r)
        {
            if (r <= x[0]) return v[0];
            for (int i = 1; i < x.Length; i++) if (r <= x[i]) return v[i - 1] + (v[i] - v[i - 1]) * (r - x[i - 1]) / Math.Max(1, x[i] - x[i - 1]);
            return 0;
        }
        static FormattedText Text(string s, double size, Brush b, bool bold)
        {
#pragma warning disable 618
            return new FormattedText(s, CultureInfo.CurrentCulture, FlowDirection.LeftToRight, new Typeface(Ui.Font, FontStyles.Normal, bold ? FontWeights.SemiBold : FontWeights.Normal, FontStretches.Normal), size, b);
#pragma warning restore 618
        }
        static double Step(double top) { foreach (double s in new double[] { 1, 2, 5, 10, 20, 50, 100, 200, 500, 1000, 2000 }) if (top / s <= 5) return s; return 5000; }
        protected override HitTestResult HitTestCore(PointHitTestParameters p) { return new PointHitTestResult(this, p.HitPoint); }
        protected override void OnMouseMove(MouseEventArgs e) { base.OnMouseMove(e); mouse = e.GetPosition(this).X; InvalidateVisual(); }
        protected override void OnMouseLeave(MouseEventArgs e) { base.OnMouseLeave(e); mouse = -1; InvalidateVisual(); }
        protected override void OnRender(DrawingContext d)
        {
            double w = ActualWidth, h = ActualHeight; if (w < 60 || h < 60) return;
            double top = 0, end = 0, begin = double.MaxValue;
            for (int i = 0; i < 2; i++) if (y[i] != null) { foreach (double v in y[i]) top = Math.Max(top, v); end = Math.Max(end, at[i][at[i].Length - 1]); begin = Math.Min(begin, at[i][0]); }
            if (top <= 0 || end <= begin) return;
            top *= 1.16; const double l = 38, r = 8, t = 24, b = 22; double pw = w - l - r, ph = h - t - b;
            Func<double, double> X = delegate (double v) { return l + pw * (v - begin) / (end - begin); }, Y = delegate (double v) { return t + ph * (1 - v / top); };
            d.DrawText(Text(power ? T.Get("cs.power") : T.Get("cs.torque"), 12.5, Ui.Dim, false), new Point(0, 0));
            var thin = new Pen(Ui.Line, 1); double step = Step(top);
            for (double v = 0; v <= top; v += step)
            {
                double q = Math.Round(Y(v)) + 0.5; d.DrawLine(thin, new Point(l, q), new Point(w - r, q));
                var n = Text(CarLook.Num(v), 11, Ui.Dim, false); d.DrawText(n, new Point(l - 8 - n.Width, q - n.Height / 2));
            }
            for (double v = Math.Ceiling(begin / 2000) * 2000; v <= end; v += end > 11000 ? 4000 : 2000) { var n = Text(CarLook.Num(v), 11, Ui.Dim, false); double q = Math.Min(X(v) - n.Width / 2, w - n.Width); d.DrawText(n, new Point(Math.Max(l - 6, q), h - b + 5)); }
            for (int i = 0; i < 2; i++)
            {
                if (y[i] == null) continue;
                var g = new StreamGeometry(); using (var c = g.Open()) { c.BeginFigure(new Point(X(at[i][0]), Y(y[i][0])), false, false); for (int k = 1; k < y[i].Length; k++) c.LineTo(new Point(X(at[i][k]), Y(y[i][k])), true, true); }
                g.Freeze(); d.DrawGeometry(null, new Pen(i == 0 ? was : now, 2) { LineJoin = PenLineJoin.Round, StartLineCap = PenLineCap.Round, EndLineCap = PenLineCap.Round }, g);
            }
            if (mouse >= l && mouse <= w - r)
            {
                double rpm = begin + (mouse - l) / pw * (end - begin); d.DrawLine(new Pen(Ui.Off, 1), new Point(mouse, t), new Point(mouse, h - b));
                string s = CarLook.Num(Math.Round(rpm / 100) * 100) + " rpm"; var parts = new List<FormattedText> { Text(s, 12, Ui.Text, true) }; var dots = new List<Brush> { null };
                for (int i = 0; i < 2; i++) if (y[i] != null && rpm <= at[i][at[i].Length - 1]) { double v = Of(at[i], y[i], rpm); d.DrawEllipse(i == 0 ? was : now, new Pen(Ui.Bg, 2), new Point(mouse, Y(v)), 5, 5); parts.Add(Text(v.ToString(power ? "0" : "0.0", CultureInfo.CurrentCulture) + (power ? " PS" : " kgfm"), 12, Ui.Text, false)); dots.Add(i == 0 ? was : now); }
                double wide = 0; foreach (var q in parts) wide = Math.Max(wide, q.Width); wide += 32; double left = mouse + 12 + wide > w ? mouse - 12 - wide : mouse + 12, high = parts.Count * 18 + 10;
                d.DrawRoundedRectangle(Ui.Hot, null, new Rect(left, t, wide, high), 6, 6);
                for (int i = 0; i < parts.Count; i++) { if (dots[i] != null) d.DrawRectangle(dots[i], null, new Rect(left + 10, t + 5 + i * 18 + 8, 8, 2)); d.DrawText(parts[i], new Point(left + (dots[i] == null ? 10 : 23), t + 5 + i * 18)); }
                return;
            }
            // each line by its name, at its highest point
            Rect taken = Rect.Empty;
            for (int i = 1; i >= 0; i--)
            {
                if (y[i] == null) continue; int m = 0; for (int k = 1; k < y[i].Length; k++) if (y[i][k] > y[i][m]) m = k;
                double px = X(at[i][m]), py = Y(y[i][m]); d.DrawEllipse(i == 0 ? was : now, new Pen(Ui.Bg, 2), new Point(px, py), 5, 5);
                var n = Text(y[i][m].ToString(power ? "0" : "0.0", CultureInfo.CurrentCulture) + (names[i] != "" ? "  " + names[i] : ""), 12, i == 0 ? Ui.Dim : Ui.Text, i == 1); n.MaxTextWidth = Math.Max(60, pw * 0.7); n.MaxLineCount = 1; n.Trimming = TextTrimming.CharacterEllipsis;
                double nx = Math.Max(l, Math.Min(px - n.Width / 2, w - r - n.Width)); var at1 = new Rect(nx, py - 21, n.Width, n.Height);
                if (!taken.IsEmpty && taken.IntersectsWith(at1)) at1.Y = taken.Y > py - 21 ? py - 38 : py + 9;
                d.DrawText(n, at1.TopLeft); taken = at1;
            }
        }
    }

    // The photos of a list of cars, as many as fit beside each other; only those in sight are there. One stop: the arrows go through it.
    class CarGrid : Stop
    {
        public class Item { public Car C; public Car[] Row; public string Track; public int Colour = -1; public string Name, Under, Corner; public bool? Tick; public object Tag; }
        const double Gap = 12; readonly double least, foot; double tw, th; int wide = 1;
        readonly Paths p; readonly Canvas place = new Canvas { ClipToBounds = true }; readonly Border bar; readonly TextBlock none; readonly List<Tile> tiles = new List<Tile>();
        List<Item> all = new List<Item>(); double off; int at;
        public event Action<Item> Pick;
        public CarGrid(Paths p) : this(p, 188) { }
        public CarGrid(Paths p, double least)
        {
            this.p = p; this.least = least; foot = 52; Presses = false; Padding = new Thickness(0); Focusable = true;
            none = new TextBlock { Text = T.Get("search.none"), FontSize = 15, Foreground = Ui.Dim, HorizontalAlignment = HorizontalAlignment.Center, Margin = new Thickness(0, 90, 0, 0), Visibility = Visibility.Collapsed };
            bar = new Border { Width = 4, CornerRadius = new CornerRadius(2), Background = Ui.Off, HorizontalAlignment = HorizontalAlignment.Right, VerticalAlignment = VerticalAlignment.Top };
            var g = new Grid(); g.Children.Add(place); g.Children.Add(none); g.Children.Add(bar); Child = g; double from = 0, start = 0;
            bar.MouseLeftButtonDown += delegate (object s, MouseButtonEventArgs e) { bar.CaptureMouse(); from = e.GetPosition(this).Y; start = off; e.Handled = true; };
            bar.MouseMove += delegate (object s, MouseEventArgs e) { if (bar.IsMouseCaptured && place.ActualHeight > 0) { off = start + (e.GetPosition(this).Y - from) * High / place.ActualHeight; Draw(); } };
            bar.MouseLeftButtonUp += delegate { bar.ReleaseMouseCapture(); };
            place.SizeChanged += delegate { Draw(); };
        }
        public List<Item> Items { get { return all; } }
        public Item Current { get { return at >= 0 && at < all.Count ? all[at] : null; } }
        public void Set(List<Item> l, bool top) { var was = Current; all = l; if (top) { at = 0; off = 0; } else if (was != null) at = Math.Max(0, l.FindIndex(delegate (Item x) { return x.C == was.C && x.Tag == was.Tag; })); Draw(); }
        public void Again() { Draw(); }
        public void Remake(Func<Item, Item> f) { for (int i = 0; i < all.Count; i++) all[i] = f(all[i]); Draw(); }
        double High { get { return (all.Count + wide - 1) / wide * (th + Gap) - Gap + 6; } }
        void Draw()
        {
            double w = place.ActualWidth - 12, h = place.ActualHeight; if (w < 40 || h < 40) return;
            wide = Math.Max(1, (int)((w + Gap) / (least + Gap))); tw = Math.Floor((w - (wide - 1) * Gap) / wide); th = Math.Round(tw * 108 / 192) + foot;
            double high = High; off = Math.Max(0, Math.Min(off, Math.Max(0, high - h)));
            int first = (int)(off / (th + Gap)) * wide, n = ((int)Math.Ceiling(h / (th + Gap)) + 1) * wide;
            while (tiles.Count < n) { var t = new Tile(this); tiles.Add(t); place.Children.Add(t); }
            for (int i = 0; i < tiles.Count; i++)
            {
                int k = first + i; var t = tiles[i];
                if (i >= n || k >= all.Count) { t.Visibility = Visibility.Collapsed; continue; }
                t.Visibility = Visibility.Visible; Canvas.SetLeft(t, k % wide * (tw + Gap) + 1); Canvas.SetTop(t, k / wide * (th + Gap) - off + 2);
                t.Show(all[k], k, mark && k == at, tw, th - foot);
            }
            none.Visibility = all.Count == 0 ? Visibility.Visible : Visibility.Collapsed;
            bar.Visibility = high > h + 1 ? Visibility.Visible : Visibility.Collapsed;
            if (high > h + 1) { bar.Height = Math.Max(28, h * h / high); bar.Margin = new Thickness(0, (h - bar.Height) * off / (high - h), 0, 0); }
        }
        protected override void Look() { BorderBrush = Ui.None; if (place != null) Draw(); }
        public override bool On(NavKey k)
        {
            if (all.Count == 0) return false;
            if (k == NavKey.Ok) { Choose(at); return true; }
            int to = k == NavKey.Up ? at - wide : k == NavKey.Down ? (at + wide < all.Count || at / wide == (all.Count - 1) / wide ? at + wide : all.Count - 1) : k == NavKey.Left ? (at % wide == 0 ? -1 : at - 1) : k == NavKey.Right ? (at % wide == wide - 1 ? all.Count : at + 1) : -1;
            if (k == NavKey.Right && to >= all.Count) return true;
            if (to < 0 || to >= all.Count) return false;
            at = to; double y = at / wide * (th + Gap), h = place.ActualHeight; if (y < off) off = y; else if (y + th + 4 > off + h) off = y + th + 4 - h;
            Draw(); return true;
        }
        void Choose(int k) { if (k < 0 || k >= all.Count) return; at = k; var c = Pick; if (c != null) c(all[k]); Draw(); }
        protected override void OnMouseWheel(MouseWheelEventArgs e) { base.OnMouseWheel(e); off -= e.Delta * (th + Gap) / 120.0; Draw(); e.Handled = true; }
        protected override AutomationControlType Kind { get { return AutomationControlType.List; } }

        class Tile : Border
        {
            readonly CarGrid g; int k; bool over, marked; string shown = null;
            readonly Border photo = new Border { CornerRadius = new CornerRadius(8), Background = CarLook.Floor }, tick, ring = new Border { CornerRadius = new CornerRadius(8), BorderThickness = new Thickness(2), IsHitTestVisible = false };
            readonly TextBlock name = Ui.Label("", 13.5, Ui.Text), under = Ui.Label("", 12, Ui.Dim), corner = Ui.Label("", 12, Ui.Text); readonly System.Windows.Shapes.Path yes = Ui.Icon(Ui.Tick, Ui.Text, 2);
            public Tile(CarGrid g)
            {
                this.g = g; Cursor = Cursors.Hand; Background = Ui.None;
                tick = new Border { Width = 22, Height = 22, CornerRadius = new CornerRadius(6), HorizontalAlignment = HorizontalAlignment.Right, VerticalAlignment = VerticalAlignment.Top, Margin = new Thickness(0, 8, 8, 0), Child = yes };
                corner.VerticalAlignment = VerticalAlignment.Top; corner.HorizontalAlignment = HorizontalAlignment.Left; corner.Margin = new Thickness(10, 8, 0, 0); corner.FontWeight = FontWeights.SemiBold;
                var pic = new Grid(); pic.Children.Add(photo); pic.Children.Add(corner); pic.Children.Add(tick); pic.Children.Add(ring);
                var p = new StackPanel(); p.Children.Add(pic); name.Margin = new Thickness(2, 7, 2, 0); under.Margin = new Thickness(2, 1, 2, 0); p.Children.Add(name); p.Children.Add(under); Child = p;
                MouseEnter += delegate { over = true; Back(); }; MouseLeave += delegate { over = false; Back(); };
                MouseLeftButtonDown += delegate (object s, MouseButtonEventArgs e) { e.Handled = true; var sh = Ui.Above<Shell>(g); if (sh != null) sh.Put(g, false); };
                MouseLeftButtonUp += delegate (object s, MouseButtonEventArgs e) { e.Handled = true; g.Choose(k); };
            }
            void Back() { ring.BorderBrush = marked ? Ui.Text : over ? Ui.Dim : Ui.None; }
            public void Show(Item x, int k, bool mark, double w, double h)
            {
                this.k = k; marked = mark; Back(); Width = w; photo.Width = w; photo.Height = h; ring.Height = h; ring.Width = w;
                string is1 = x.Track != null ? "t/" + x.Track : x.C == null ? "?" : x.C.Label; is1 += "|" + w + "|" + x.Colour; if (is1 != shown) { shown = is1; if (x.Track != null) photo.Child = RaceLook.Scene(g.p, x.Track, null, w, h); else CarLook.Put(photo, g.p, x.C, w, h, x.Colour); }
                name.Text = x.Name ?? (x.C == null ? "" : x.C.Full); under.Text = x.Under ?? (x.C == null ? "" : CarLook.Line(x.C)); corner.Text = x.Corner ?? ""; name.ToolTip = name.Text; under.ToolTip = under.Text == "" ? null : under.Text;
                tick.Visibility = x.Tick == null ? Visibility.Collapsed : Visibility.Visible; if (x.Tick != null) { tick.Background = x.Tick.Value ? Ui.Red : Ui.None; tick.BorderBrush = Ui.Dim; tick.BorderThickness = new Thickness(x.Tick.Value ? 0 : 1.5); yes.Visibility = x.Tick.Value ? Visibility.Visible : Visibility.Hidden; }
            }
        }
    }

    // One car's card, where there are only a few: photo, a word in its corner, its name and a line. A menu where it has one.
    class CarCard : Stop
    {
        readonly Border ring; readonly IconBtn dots; public const double W = 230; public Func<IList<Entry>> Menu { set { menu = value; dots.Visibility = Visibility.Visible; } } Func<IList<Entry>> menu;
        public CarCard(Paths p, CarGrid.Item x, Action a) : this(p, x, a, W) { }
        public CarCard(Paths p, CarGrid.Item x, Action a, double w)
        {
            Say = x.Name ?? (x.C == null ? "" : x.C.Full); Cursor = Cursors.Hand; Width = w; BorderThickness = new Thickness(0); Padding = new Thickness(0); Margin = new Thickness(0, 0, 12, 16); if (a != null) Click += a;
            double h = Math.Round(w * 108 / 192); var g = new Grid { Height = h }; g.Children.Add(x.Row != null ? CarLook.Row(p, x.Row, w, h) : x.Track != null ? RaceLook.Scene(p, x.Track, x.C, w, h) : CarLook.Photo(p, x.C, w, h));
            Corner(g, x.Corner);
            dots = new IconBtn(Ui.Dots, T.Get("more"), 32, OpenMenu) { CanStop = false, HorizontalAlignment = HorizontalAlignment.Right, VerticalAlignment = VerticalAlignment.Top, Margin = new Thickness(0, 5, 5, 0), Visibility = Visibility.Collapsed }; g.Children.Add(dots);
            ring = new Border { CornerRadius = new CornerRadius(8), BorderThickness = new Thickness(2), IsHitTestVisible = false }; g.Children.Add(ring);
            var s = new StackPanel(); s.Children.Add(g); var n = Ui.Label(Say, 14, Ui.Text); n.Margin = new Thickness(2, 8, 2, 0); n.ToolTip = Say; s.Children.Add(n); var u = Ui.Label(x.Under ?? (x.C == null ? "" : CarLook.Line(x.C)), 12.5, Ui.Dim); u.ToolTip = u.Text == "" ? null : u.Text; u.Margin = new Thickness(2, 2, 2, 0); s.Children.Add(u); Child = s; Look();
        }
        protected override void Look() { if (ring != null) ring.BorderBrush = mark ? Ui.Text : over ? Ui.Dim : Ui.None; }
        void OpenMenu() { var s = Ui.Above<Shell>(this); if (s == null || menu == null) return; Rect r = Ui.Where(dots, s); s.OpenMenu(new Rect(r.Right - 220, r.Top, 220, r.Height), 220, menu()); }
        protected override void OnMouseRightButtonUp(MouseButtonEventArgs e) { base.OnMouseRightButtonUp(e); if (menu == null) return; e.Handled = true; OpenMenu(); }
        // A few words in a picture's corner.
        public static void Corner(Grid g, string text) { if (string.IsNullOrEmpty(text)) return; g.Children.Add(new Border { Child = Ui.Bold(text, 12.5, Ui.Text), Background = new SolidColorBrush(Color.FromArgb(0xB4, 0x0D, 0x0C, 0x0B)), CornerRadius = new CornerRadius(4), Padding = new Thickness(7, 2, 7, 3), Margin = new Thickness(8, 8, 0, 0), HorizontalAlignment = HorizontalAlignment.Left, VerticalAlignment = VerticalAlignment.Top, IsHitTestVisible = false }); }
        public static TextBlock Head(string text) { return Ui.Bold(text ?? "", 15.5, Ui.Text); }
    }

    // All the cars there are: the makers at the left, the photos at the right, a search and an order above them.
    class CarBook : DockPanel
    {
        public readonly CarGrid Grid; public readonly Field Find; readonly BigList makers = new BigList(); readonly Drop order; readonly Held held;
        readonly Hub A; readonly Func<Car, bool> may; string maker = "", looked = "";
        public Func<Car, CarGrid.Item> Made = delegate (Car c) { return new CarGrid.Item { C = c }; };
        public Predicate<Car> First;                                // these stand before the others as the window opens (the chosen ones)
        public void Mark() { Grid.Remake(delegate (CarGrid.Item x) { return Made(x.C); }); }       // the same cars in the same places, ticked anew
        static int by;                                              // the order picked last stays for the next window
        public CarBook(Hub a, Func<Car, bool> may, params UIElement[] beside)
        {
            A = a; this.may = may; Grid = new CarGrid(a.P);
            Find = new Field("", T.Get("search"), 60); Find.Typed += delegate (string s) { looked = s; Fill(true); };
            order = new Drop(new[] { T.Get("cb.name"), T.Get("cb.fast"), T.Get("cb.power"), T.Get("cb.light"), T.Get("cb.new"), T.Get("cb.old") }, by, null) { Width = 210 }; held = new Held(order) { Margin = new Thickness(12, 0, 0, 0) };
            order.Changed += delegate (int i) { by = i; Fill(true); };
            var top = new DockPanel { Margin = new Thickness(0, 0, 12, 14) }; foreach (var u in beside) { SetDock(u, Dock.Right); top.Children.Add(u); }
            SetDock(held, Dock.Right); top.Children.Add(held); top.Children.Add(Find);
            makers.Width = 238; makers.Margin = new Thickness(0, 0, 20, 0); SetDock(makers, Dock.Left); Children.Add(makers);
            SetDock(top, Dock.Top); Children.Add(top); Children.Add(Grid);
            Action<Line> go = delegate (Line x) { if (x == null || maker == x.Id) return; maker = x.Id; Fill(true); };
            makers.Pick += go; makers.Moved += delegate { go(makers.Current); };
            Makers(); Fill(true); Action come = delegate { Makers(); Fill(false); };
            Loaded += delegate { A.Cars.Changed -= come; A.Cars.Changed += come; }; Unloaded += delegate { A.Cars.Changed -= come; };
        }
        // Two tuners who built a car together ("Amuse/Opera Performance"): it stands with the first.
        static string By(Car c) { int i = c.Maker.IndexOf('/'); return i > 0 ? c.Maker.Substring(0, i) : c.Maker; }
        void Makers()
        {
            var n = new SortedDictionary<string, int>(StringComparer.CurrentCultureIgnoreCase); int sum = 0;
            foreach (var c in A.Cars.List()) if (may == null || may(c)) { sum++; if (c.Maker == "") continue; int v; n.TryGetValue(By(c), out v); n[By(c)] = v + 1; }
            var l = new List<Line> { new Line { Name = T.Get("cb.all"), Right = CarLook.Num(sum) } }; foreach (var k in n) l.Add(new Line { Id = k.Key, Name = k.Key, Right = k.Value.ToString() });
            makers.Set(l);
        }
        public void Fill(bool top)
        {
            string[] w = BigList.Plain(looked).Split(new[] { ' ' }, StringSplitOptions.RemoveEmptyEntries); var cars = new List<Car>();
            foreach (var c in A.Cars.List())
            {
                if (may != null && !may(c) || maker != "" && By(c) != maker) continue;
                string t = BigList.Plain(c.Full + " " + c.Maker + " " + c.Label.Replace('_', ' ') + " " + c.Drive + " " + c.Engine + " " + c.Year); bool ok = true; foreach (string s in w) if (t.IndexOf(s, StringComparison.Ordinal) < 0) { ok = false; break; }
                if (ok) cars.Add(c);
            }
            Func<Car, double> v = by == 1 ? delegate (Car c) { return -c.Strength; } : by == 2 ? delegate (Car c) { return -c.Ps; } : by == 3 ? delegate (Car c) { return c.Kg > 0 ? c.Kg : 1e6; } : by == 4 ? delegate (Car c) { return -c.Year; } : by == 5 ? (Func<Car, double>)delegate (Car c) { return c.Year > 0 ? c.Year : 1e6; } : null;
            cars.Sort(delegate (Car a, Car b) { int n = v == null ? 0 : v(a).CompareTo(v(b)); return n != 0 ? n : Cars.ByName(a, b); });
            if (First != null && looked == "" && maker == "") { var l = cars.FindAll(First); l.AddRange(cars.FindAll(delegate (Car c) { return !First(c); })); cars = l; }
            Grid.Set(cars.ConvertAll(delegate (Car c) { return Made(c); }), top);
        }
        // One car out of all of them, in a window of its own.
        public static void Open(Shell s, string title, Func<Car, bool> may, Action<Car> pick) { Open(s, title, may, pick, null); }
        public static void Open(Shell s, string title, Func<Car, bool> may, Action<Car> pick, Func<Car, CarGrid.Item> made)
        {
            if (s.A.Cars.List().Count == 0) { Layer n = null; n = s.Sheet2(title, s.A.Cars.None(s, delegate { s.Close(n); Open(s, title, may, pick, made); }), 1048, 640, null); return; }
            s.A.Cars.Want(); Layer l = null; var b = new CarBook(s.A, may); if (made != null) { b.Made = made; b.Fill(true); }
            b.Grid.Pick += delegate (CarGrid.Item x) { s.Close(l); pick(x.C); };
            l = s.Sheet2(title, b, 1048, 640, null); s.Put(b.Grid, s.ByKeys);
        }
    }

    // A value that stands alone, not in a row: a stop of its own.
    class Held : Stop
    {
        public readonly Value V;
        public Held(Value v) { V = v; Presses = false; Child = v; v.HorizontalAlignment = HorizontalAlignment.Stretch; Padding = new Thickness(0); VerticalAlignment = VerticalAlignment.Center; }
        public override bool On(NavKey k) { return V.On(k); }
        protected override void Look() { base.Look(); if (V != null) V.Mark(mark); }
    }

    // The cars are being read from the disc: how far it is. The window opens by itself when they are there.
    class CarsComing : StackPanel
    {
        public CarsComing(Cars cars, Shell s, Action again)
        {
            VerticalAlignment = VerticalAlignment.Center; HorizontalAlignment = HorizontalAlignment.Center; Width = 380;
            var t = Ui.Label(T.Get("car.coming"), 15, Ui.Text); t.HorizontalAlignment = HorizontalAlignment.Center; Children.Add(t);
            var full = new Border { Height = 4, CornerRadius = new CornerRadius(2), Background = Ui.Off, Margin = new Thickness(0, 18, 0, 14) }; var part = new Border { Background = Ui.Red, CornerRadius = new CornerRadius(2), HorizontalAlignment = HorizontalAlignment.Left }; full.Child = part; Children.Add(full);
            var n = Ui.Label(T.Get("car.once"), 13, Ui.Dim); n.HorizontalAlignment = HorizontalAlignment.Center; Children.Add(n);
            Action show = delegate { part.Width = 380 * Math.Max(0.02, cars.Pass.Pose >= 0 ? cars.Pass.Pose : Math.Max(0, cars.Pass.Part)); }; show();
            Action over = null; over = delegate
            {
                if (cars.Pass.On) return; cars.Pass.Moved -= show; cars.Changed -= over;
                if (again != null) s.A.Later(again); else if (cars.List().Count == 0) { Children.Clear(); Children.Add(cars.None(s)); }      // it couldn't be done: a start of the game does it
            };
            cars.Pass.Moved += show; cars.Changed += over; Unloaded += delegate { cars.Pass.Moved -= show; cars.Changed -= over; };
        }
    }
}
