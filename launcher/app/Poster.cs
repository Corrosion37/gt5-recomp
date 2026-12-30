// The launcher's printed side: coloured paper, framed prints of the drawn pictures (Art.cs), the band at the top of a page, the large poster on
// the Mods page, and the driver on the Play page.
using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Input;
using System.Windows.Media;
using System.Windows.Media.Animation;
using System.Windows.Media.Effects;
using System.Windows.Media.Imaging;
using System.Windows.Threading;

namespace Gt5Launcher
{
    // The papers: one colour for each page, with a little grain.
    static class Paper
    {
        static readonly Dictionary<string, int> colours = new Dictionary<string, int>
        {
            { "career", 0xB83324 }, { "cars", 0x1B525B }, { "drive", 0x22334B }, { "look", 0xD9962A }, { "online", 0x3F6640 }, { "extra", 0xCDBB8E },
            { "settings", 0x1B525B }, { "save", 0x22334B }, { "mods", 0xB83324 }, { "browse", 0x2C2926 }, { "installed", 0x2C2926 }, { "cream", 0xF3E9D1 }
        };
        public static readonly Brush Cream = Solid(0xF3E9D1), Ink = Solid(0x1C1917);
        static readonly Dictionary<string, Brush> made = new Dictionary<string, Brush>();
        static Brush Solid(int c) { var b = new SolidColorBrush(Ui.Rgb(c)); b.Freeze(); return b; }
        public static int Of(string id) { int c; return colours.TryGetValue(id, out c) ? c : 0x2C2926; }
        // What is written on it: cream, or ink where the paper is light.
        public static Brush On(string id) { return id == "look" || id == "extra" || id == "cream" ? Ink : Cream; }

        public static Brush Sheet(string id)
        {
            Brush b; if (made.TryGetValue(id, out b)) return b;
            const int N = 256; int c = Of(id); var px = new byte[N * N * 4]; var r = new Random(7); var row = new double[N];
            for (int y = 0; y < N; y++)
            {
                double run = 0;
                for (int x = 0; x < N; x++)
                {
                    run = run * 0.94 + (r.NextDouble() - 0.5) * 0.5; row[x] = row[x] * 0.35 + run * 0.65;                         // fibres, lying
                    double v = 1 + row[x] * 0.045 + (r.NextDouble() - 0.5) * 0.085 - (r.NextDouble() < 0.012 ? 0.10 : 0); int i = (y * N + x) * 4;
                    px[i] = Part(c & 255, v); px[i + 1] = Part((c >> 8) & 255, v); px[i + 2] = Part((c >> 16) & 255, v); px[i + 3] = 255;
                }
            }
            var s = BitmapSource.Create(N, N, 96, 96, PixelFormats.Bgra32, null, px, N * 4); s.Freeze();
            b = new ImageBrush(s) { TileMode = TileMode.FlipXY, ViewportUnits = BrushMappingMode.Absolute, Viewport = new Rect(0, 0, N, N), Stretch = Stretch.Fill }; b.Freeze();
            made[id] = b; return b;
        }
        static byte Part(int c, double v) { return (byte)Math.Max(0, Math.Min(255, c * v)); }
    }

    // A picture as a print: a white edge, hung a little crooked.
    class Print : Border
    {
        readonly Border pic;
        public Print(double wide, double edge, double turn)
        {
            Width = wide; Height = Math.Round((wide - 2 * edge) * 9 / 16) + 2 * edge; Background = Paper.Cream; Padding = new Thickness(edge); IsHitTestVisible = false; CornerRadius = new CornerRadius(1.5);
            pic = new Border(); Child = pic; RenderTransformOrigin = new Point(0.5, 0.5); RenderTransform = new RotateTransform(turn);
            Effect = new DropShadowEffect { BlurRadius = 22, ShadowDepth = 7, Direction = 290, Opacity = 0.42, Color = Colors.Black, RenderingBias = RenderingBias.Performance };
        }
        public Print(string id, double wide, double edge, double turn, Visual where) : this(wide, edge, turn) { Show(id, where); }
        public Print With(string id) { Loaded += delegate { Show(id, this); }; Show(id, this); return this; }
        public void Show(string id, Visual where) { pic.Background = Art.Brush(id, Width, where); }
    }

    // The top of a page: its paper, its name, its drawing at the right. The window's own line lies over it.
    class Band : Grid
    {
        public const double High = 170;
        readonly TextBlock name; readonly Image art; string at;
        public Band(string id, string title)
        {
            Height = High; ClipToBounds = true;
            art = new Image { Height = High, HorizontalAlignment = HorizontalAlignment.Right, Stretch = Stretch.Uniform, IsHitTestVisible = false };
            var fade = new LinearGradientBrush(Color.FromArgb(0, 0, 0, 0), Colors.Black, new Point(0, 0), new Point(0.22, 0)); fade.Freeze(); art.OpacityMask = fade;
            RenderOptions.SetBitmapScalingMode(art, BitmapScalingMode.HighQuality); Children.Add(art);
            name = Ui.Big(title, 52, Paper.Cream); name.Margin = new Thickness(42, 0, 0, 58); name.HorizontalAlignment = HorizontalAlignment.Left; name.VerticalAlignment = VerticalAlignment.Bottom; Children.Add(name);
            Turn(id, title);
        }
        // The Mods page's: its cards' own prints at the right, the parts are below it.
        public Band(string id, string title, List<string> prints, Visual where) : this(id, title)
        {
            name.Margin = new Thickness(42, 0, 0, 0); name.VerticalAlignment = VerticalAlignment.Center; name.FontSize = 60; if (prints.Count > 0) art.Visibility = Visibility.Collapsed;
            double[] turn = { 4, -3, 5, -2 }; for (int i = Math.Min(4, prints.Count) - 1; i >= 0; i--) Children.Add(new Print(prints[i], 214, 5, turn[i], where) { HorizontalAlignment = HorizontalAlignment.Right, VerticalAlignment = VerticalAlignment.Top, Margin = new Thickness(0, i % 2 == 0 ? 22 : 34, 40 + i * 168, 0) });
        }
        public void Turn(string id, string title)
        {
            name.Text = title; if (at == id) return; at = id;
            Background = Paper.Sheet(id); name.Foreground = Paper.On(id); art.Source = Art.Picture("top" + id);
        }
    }

    // The Mods page opens with a poster of one of the well-liked ones. It goes on by itself, or with left and right.
    class Hero : Stop
    {
        public const double High = 288;
        readonly Page page; readonly List<ModCard> list; readonly Grid stage = new Grid(); readonly StackPanel dots = new StackPanel { Orientation = Orientation.Horizontal };
        readonly DispatcherTimer next; readonly List<IconBtn> arrows = new List<IconBtn>(); int at; readonly Action opened;
        public Hero(Page p, List<ModCard> l, Action opened)
        {
            page = p; list = l; this.opened = opened; Height = High; ClipToBounds = true; BorderThickness = new Thickness(0); CornerRadius = new CornerRadius(0); Cursor = Cursors.Hand;
            var g = new Grid(); g.Children.Add(stage);
            var way = new StackPanel { Orientation = Orientation.Horizontal, HorizontalAlignment = HorizontalAlignment.Left, VerticalAlignment = VerticalAlignment.Bottom, Margin = new Thickness(44, 0, 0, 10) }; dots.VerticalAlignment = VerticalAlignment.Center; way.Children.Add(dots); g.Children.Add(way);
            foreach (int d in new[] { -1, 1 })
            {
                int k = d; var b = new IconBtn(k < 0 ? Ui.Left : Ui.Right, T.Get(k < 0 ? "b.prev" : "b.next"), 34, delegate { Go(at + k, k); }) { CanStop = false, Margin = new Thickness(k < 0 ? 12 : 2, 0, 0, 0) }; arrows.Add(b);
                way.Children.Add(b);
            }
            Child = g; Click += delegate { Gallery.Show(page, list[at], this.opened); };
            next = new DispatcherTimer { Interval = TimeSpan.FromSeconds(8) };
            next.Tick += delegate { if (IsVisible && !over && !mark && page.Shell != null && page.Shell.Layers == 0) Go(at + 1, 1); };
            if (!Ui.Still) { Loaded += delegate { next.Start(); }; Unloaded += delegate { next.Stop(); }; }
            Go(0, 0);
        }
        public void Go(int i, int way)
        {
            if (list.Count == 0) return; at = (i + list.Count) % list.Count; var c = list[at]; Say = c.Name; bool still = Ui.Still || way == 0;
            var side = Paper.On(c.Page); var one = new Grid { Background = Paper.Sheet(c.Page) };
            // The one after it looks out from behind.
            var after = new Print(list[(at + 1) % list.Count].Id, 370, 8, 5.5, page.Shell) { HorizontalAlignment = HorizontalAlignment.Right, VerticalAlignment = VerticalAlignment.Top, Margin = new Thickness(0, 40, 50, 0), Opacity = 0.96 };
            var front = new Print(c.Id, 412, 9, -2.2, page.Shell) { HorizontalAlignment = HorizontalAlignment.Right, VerticalAlignment = VerticalAlignment.Top, Margin = new Thickness(0, 24, 122, 0) };
            one.Children.Add(after); one.Children.Add(front);
            var words = new StackPanel { HorizontalAlignment = HorizontalAlignment.Left, VerticalAlignment = VerticalAlignment.Top, Margin = new Thickness(44, 30, 0, 0), MaxWidth = 600, IsHitTestVisible = false };
            var kind = Ui.Big(T.Get("g.p." + c.Page).ToUpper(CultureInfo.CurrentCulture), 15, side); kind.Opacity = 0.72; words.Children.Add(kind);
            var name = Ui.Big(c.Name, 60, side); name.TextWrapping = TextWrapping.Wrap; name.TextTrimming = TextTrimming.None; name.LineHeight = 60; name.LineStackingStrategy = LineStackingStrategy.BlockLineHeight; name.MaxHeight = 122; name.Margin = new Thickness(-2, 4, 0, 6); words.Children.Add(name);
            if (c.Name.Length > 17) name.FontSize = c.Name.Length > 26 ? 40 : 48;
            var line = Ui.Label(c.Line, 18, side); line.TextWrapping = TextWrapping.Wrap; line.TextTrimming = TextTrimming.None; words.Children.Add(line);
            words.Children.Add(new Border { Background = side, CornerRadius = new CornerRadius(7), Height = 42, Padding = new Thickness(22, 0, 22, 1), Margin = new Thickness(0, 17, 0, 0), HorizontalAlignment = HorizontalAlignment.Left,
                                            Child = Ui.Bold(T.Get(c.Word), 15, Paper.On(c.Page) == Paper.Ink ? Paper.Cream : Paper.Ink) });
            one.Children.Add(words);
            var old = stage.Children.Count > 0 ? stage.Children[stage.Children.Count - 1] as Grid : null; stage.Children.Add(one);
            dots.Children.Clear(); foreach (var b in arrows) b.Paper = side;
            for (int k = 0; k < list.Count; k++)
            {
                int to = k; var dot = new Border { Width = k == at ? 26 : 8, Height = 8, CornerRadius = new CornerRadius(4), Background = side, Opacity = k == at ? 1 : 0.38 };
                var hit = new Border { Background = Ui.None, Padding = new Thickness(0, 6, 7, 6), Child = dot, Cursor = Cursors.Hand };
                hit.MouseLeftButtonDown += delegate (object s, MouseButtonEventArgs e) { e.Handled = true; Go(to, to > at ? 1 : -1); }; dots.Children.Add(hit);
            }
            if (still || old == null) { while (stage.Children.Count > 1) stage.Children.RemoveAt(0); return; }
            var ease = new CubicEase { EasingMode = EasingMode.EaseOut }; Action<UIElement, double, int, double> slide = delegate (UIElement e, double from, int ms, double dy)
            {
                var t = new TranslateTransform(from, dy); var was = e.RenderTransform; var g2 = new TransformGroup(); if (was != null) g2.Children.Add(was); g2.Children.Add(t); e.RenderTransform = g2;
                t.BeginAnimation(TranslateTransform.XProperty, new DoubleAnimation(0, TimeSpan.FromMilliseconds(ms)) { EasingFunction = ease }); t.BeginAnimation(TranslateTransform.YProperty, new DoubleAnimation(0, TimeSpan.FromMilliseconds(ms)) { EasingFunction = ease });
            };
            one.Opacity = 0; var a = new DoubleAnimation(1, TimeSpan.FromMilliseconds(260)); a.Completed += delegate { while (stage.Children.Count > 1 && stage.Children[0] != one) stage.Children.RemoveAt(0); }; one.BeginAnimation(OpacityProperty, a);
            slide(front, 150 * way, 520, 10); slide(after, 230 * way, 620, 18); slide(words, 60 * way, 420, 0);
        }
        public override bool On(NavKey k)
        {
            if (k == NavKey.Left) { Go(at - 1, -1); return true; }
            if (k == NavKey.Right) { Go(at + 1, 1); return true; }
            return base.On(k);
        }
        protected override void Look() { BorderBrush = mark ? Ui.Text : Ui.None; BorderThickness = new Thickness(mark ? 3 : 0); }
    }

    // A small print with its name, on the Play page.
    class Pinned : Stop
    {
        readonly Print print; readonly double turn; readonly TextBlock name;
        public Pinned(Page p, ModCard c, double wide, double turn)
        {
            this.turn = turn; Say = c.Name; Cursor = Cursors.Hand; Padding = new Thickness(4, 6, 4, 4); BorderThickness = new Thickness(0); print = new Print(c.Id, wide, 5, turn, p.Shell);
            name = Ui.Big(c.Name, 17, Paper.Cream); name.HorizontalAlignment = HorizontalAlignment.Center; name.Margin = new Thickness(0, 9, 0, 0); name.MaxWidth = wide;
            var s = new StackPanel(); s.Children.Add(print); s.Children.Add(name); Child = s; Click += delegate { Gallery.Show(p, c, null); };
        }
        protected override void Look()
        {
            if (print == null) return; bool hot = over || mark; var r = (RotateTransform)print.RenderTransform; print.Background = mark ? Ui.RedHot : Paper.Cream;
            if (Ui.Still) { r.Angle = hot ? 0 : turn; return; }
            r.BeginAnimation(RotateTransform.AngleProperty, new DoubleAnimation(hot ? 0 : turn, TimeSpan.FromMilliseconds(170)) { EasingFunction = new CubicEase { EasingMode = EasingMode.EaseOut } });
            Lift.To(this, hot ? 1.05 : 1, hot ? -4 : 0);
        }
    }

    // Something under the mouse comes a little nearer.
    static class Lift
    {
        public static void To(FrameworkElement e, double size, double y)
        {
            var g = e.RenderTransform as TransformGroup;
            if (g == null || g.IsFrozen || g.Children.Count != 2) { g = new TransformGroup(); g.Children.Add(new ScaleTransform(1, 1)); g.Children.Add(new TranslateTransform()); e.RenderTransform = g; e.RenderTransformOrigin = new Point(0.5, 0.5); }
            var s = (ScaleTransform)g.Children[0]; var t = (TranslateTransform)g.Children[1];
            if (Ui.Still) { s.ScaleX = s.ScaleY = size; t.Y = y; return; }
            var ease = new CubicEase { EasingMode = EasingMode.EaseOut }; var d = TimeSpan.FromMilliseconds(150);
            s.BeginAnimation(ScaleTransform.ScaleXProperty, new DoubleAnimation(size, d) { EasingFunction = ease }); s.BeginAnimation(ScaleTransform.ScaleYProperty, new DoubleAnimation(size, d) { EasingFunction = ease });
            t.BeginAnimation(TranslateTransform.YProperty, new DoubleAnimation(y, d) { EasingFunction = ease });
        }
    }

    // Who drives, and with what: a licence out of the save (career_card.py; nothing is changed). Empty until it is read; none without a save.
    class Driver : Stop
    {
        static Dictionary<string, object> last; static string lastFor = "";
        readonly Shell shell; bool asked; public Action Came = delegate { };
        public Driver(Shell s) { shell = s; Cursor = Cursors.Hand; BorderThickness = new Thickness(0); Visibility = Visibility.Collapsed; Click += delegate { CareerCard.Open(shell); }; }
        static string Stamp(Hub A)
        {
            string id; string usr = Tracks.Usr(A, out id); if (usr == null) return "";
            try { DateTime t = DateTime.MinValue; var homes = new List<string>(); foreach (string home in new[] { Path.Combine(A.P.Gt5, "gamedata", "dev_hdd0", "home"), Path.Combine(A.P.Gt5, "hdd0", "home") }) if (Directory.Exists(home)) homes.AddRange(Directory.GetDirectories(home)); foreach (string d in homes) { string sd = Path.Combine(d, "savedata"); if (!Directory.Exists(sd)) continue; foreach (string f in Directory.GetDirectories(sd)) { var w = Directory.GetLastWriteTimeUtc(f); if (w > t) t = w; } } return usr + t.Ticks; } catch { return usr; }
        }
        public void Fresh()
        {
            var A = shell.A; string now = A.Look ? "look" : Stamp(A);
            if (last != null && now == lastFor) { Fill(last); return; }
            if (now == "" || asked || A.Game.State == GameState.Running) return; asked = true;
            A.Saves.Ask("career_card.py", new[] { "read" }, delegate (Answer a) { asked = false; if (!a.Ok) return; last = a.R; lastFor = now; bool come = Visibility != Visibility.Visible; Fill(last); if (come && !Ui.Still) { Opacity = 0; Ui.Fade(this, 1, 260); } Came(); });
        }
        void Fill(Dictionary<string, object> r)
        {
            string name = shell.A.S.Get("PS3_USER_NAME").Trim(); var car = CareerCard.Read(ModTools.Str(r, "picture")); var cars = ModTools.Rows(r, "cars");
            var g = new Grid { Width = 336, Height = 146 };
            g.Children.Add(new Border { Background = Paper.Sheet("cream"), CornerRadius = new CornerRadius(5), Effect = new DropShadowEffect { BlurRadius = 22, ShadowDepth = 7, Direction = 290, Opacity = 0.45 } });
            g.Children.Add(new Border { Height = 7, Background = Ui.Red, VerticalAlignment = VerticalAlignment.Top, CornerRadius = new CornerRadius(5, 5, 0, 0) });
            var who = Ui.Big(name == "" ? T.Get("cc.title") : name, 25, Paper.Ink); who.Margin = new Thickness(16, 17, 118, 0); who.VerticalAlignment = VerticalAlignment.Top; g.Children.Add(who);
            string of = cars.Count > 0 ? ModTools.Str(cars[0], "name") : ""; var its = Ui.Label(of, 12, Paper.Ink); its.Opacity = 0.72; its.Margin = new Thickness(17, 48, 122, 0); its.TextWrapping = TextWrapping.Wrap; its.TextTrimming = TextTrimming.CharacterEllipsis; its.LineHeight = 14.5; its.LineStackingStrategy = LineStackingStrategy.BlockLineHeight; its.MaxHeight = 30; its.VerticalAlignment = VerticalAlignment.Top; g.Children.Add(its);
            var numbers = new StackPanel { Orientation = Orientation.Horizontal, Margin = new Thickness(16, 0, 0, 11), VerticalAlignment = VerticalAlignment.Bottom, HorizontalAlignment = HorizontalAlignment.Left };
            foreach (var x in new[] { new[] { T.Get("cc.level"), Js.Int(r, "aspec", 0).ToString() }, new[] { T.Get("sv.p.cars"), Js.Int(r, "garage", 0).ToString("N0", CultureInfo.CurrentCulture) }, new[] { T.Get("cc.wins"), Js.Int(r, "wins", 0).ToString("N0", CultureInfo.CurrentCulture) } })
            {
                var one = new StackPanel { Margin = new Thickness(0, 0, 20, 0) }; one.Children.Add(Ui.Big(x[1], 28, Paper.Ink)); var w = Ui.Label(x[0], 11, Paper.Ink); w.Opacity = 0.65; w.MaxWidth = 92; one.Children.Add(w); numbers.Children.Add(one);
            }
            g.Children.Add(numbers);
            if (car != null) { var i = new Image { Source = Career.Clear(car), Stretch = Stretch.Uniform, Width = 178, HorizontalAlignment = HorizontalAlignment.Right, VerticalAlignment = VerticalAlignment.Top, Margin = new Thickness(0, 6, -20, 0), IsHitTestVisible = false }; RenderOptions.SetBitmapScalingMode(i, BitmapScalingMode.HighQuality); g.Children.Add(i); }
            Child = g; Say = who.Text; Visibility = Visibility.Visible; RenderTransformOrigin = new Point(0.5, 0.5);
        }
        protected override void Look() { if (Child == null) return; Lift.To(this, over || mark ? 1.03 : 1, over || mark ? -3 : 0); BorderThickness = new Thickness(mark ? 2 : 0); BorderBrush = mark ? Ui.Text : Ui.None; }
    }
}
