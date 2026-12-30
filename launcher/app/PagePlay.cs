// Play: the game's own picture of the last race, PLAY, the version, and an update when there is one. One line with one button only when the game
// can't start, or when the last run ended by itself. Before the game's first start: the five settings everyone looks for then.
using System;
using System.Collections.Generic;
using System.IO;
using System.Threading;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Input;
using System.Windows.Media;
using System.Windows.Media.Animation;
using System.Windows.Media.Imaging;

namespace Gt5Launcher
{
    class PagePlay : Page
    {
        TextBlock version, line, big, doing;
        Btn update, fix;
        Border now, nowFill; TextBlock nowText;
        IconBtn away;
        Border bar;
        string offer = "", shown = "";
        Grid back;
        RowList basics;                          // null: the game was started here before
        Border card;
        Driver driver; StackPanel pins; Grid low; Image scene; readonly TranslateTransform drift = new TranslateTransform();

        public override void Shown()
        {
            if (back == null) Make();
            Shell.Backdrop.Children.Add(back);
            Picture();
            Basics();
            Refresh();
            driver.Fresh(); Pins();
        }
        // The game writes this file at every start (play.bat).
        public static bool? Started;             // tests and pictures: as if it had been started, or not
        bool First1() { return Started.HasValue ? !Started.Value : !File.Exists(Path.Combine(A.P.Logs, "play.err")) && There(A, "launcher.jpg") == ""; }
        void Basics()
        {
            card.Visibility = First1() ? Visibility.Visible : Visibility.Collapsed; basics.Children.Clear();
            if (card.Visibility != Visibility.Visible) return;
            foreach (string id in new[] { "name", "language", "units", "triggers", "symbols" })
            {
                var r = Array.Find(SettingsTable.Rows, delegate (SetRow x) { return x.Id == id; });
                // The units a language has by itself are other ones.
                if (r != null) basics.Add(T.Of(r.Name), null, A.Rows.Make(r, delegate { if (r.Id == "language") A.Later(Basics); })).Id = r.Id;
            }
            basics.Children.RemoveAt(basics.Children.Count - 1);       // no line under the last one
        }
        public override void Hidden() { }
        public override Stop First() { return Shell.Foot.Play; }

        void Make()
        {
            back = new Grid();
            low = new Grid { VerticalAlignment = VerticalAlignment.Bottom, Margin = new Thickness(40, 0, Foot.Right, Foot.Low1) };
            // At the left who drives, then a few of the well-liked mods; above PLAY the version, or the button for a newer one.
            var row = new StackPanel { Orientation = Orientation.Horizontal, HorizontalAlignment = HorizontalAlignment.Left, VerticalAlignment = VerticalAlignment.Bottom, Margin = new Thickness(0, 0, 0, -6) };
            driver = new Driver(Shell) { VerticalAlignment = VerticalAlignment.Bottom, Margin = new Thickness(2, 0, 26, 8) }; pins = new StackPanel { Orientation = Orientation.Horizontal, VerticalAlignment = VerticalAlignment.Bottom };
            driver.Came = Pins; row.Children.Add(driver); row.Children.Add(pins); low.Children.Add(row);
            var left = new StackPanel { VerticalAlignment = VerticalAlignment.Bottom, HorizontalAlignment = HorizontalAlignment.Right, Margin = new Thickness(0, 0, 0, Foot.Tall1 + 12) };
            version = Ui.Label("", 13.5, Ui.Text); version.HorizontalAlignment = HorizontalAlignment.Right; version.Opacity = 0.8; left.Children.Add(version);
            update = new Btn("", Look2.Light) { Height = 44, HorizontalAlignment = HorizontalAlignment.Right, Margin = new Thickness(0, 10, -1.5, 0) };
            update.Click += delegate { string x; if (A.Up.Offer(out x) != "") A.Up.Run(x); };
            left.Children.Add(update);
            // While it updates: how far, in the button's place and of its size.
            nowText = Ui.Label("", 15, Ui.Text); nowText.FontWeight = FontWeights.SemiBold; nowText.Margin = new Thickness(22, 0, 22, 1); nowText.HorizontalAlignment = HorizontalAlignment.Center;
            nowFill = new Border { Height = 3, Background = Ui.Red, HorizontalAlignment = HorizontalAlignment.Left, VerticalAlignment = VerticalAlignment.Bottom, Width = 0 };
            var ng = new Grid(); ng.Children.Add(nowText); ng.Children.Add(nowFill);
            now = new Border { Height = 41, MinWidth = 180, Background = Ui.Glass, CornerRadius = new CornerRadius(6), HorizontalAlignment = HorizontalAlignment.Right, Margin = new Thickness(0, 11.5, 0, 1.5), Child = ng, ClipToBounds = true };
            left.Children.Add(now);

            // Above PLAY: what is being done, what stands in the way, or what was just finished.
            big = Ui.Label("", 15, Ui.Text); doing = Ui.Label("", 15, Ui.Dim); doing.Margin = new Thickness(12, 0, 0, 0);
            var over = new StackPanel { Orientation = Orientation.Horizontal, HorizontalAlignment = HorizontalAlignment.Right, Margin = new Thickness(0, 0, 0, 8) };
            over.Children.Add(big); over.Children.Add(doing); left.Children.Insert(0, over); low.Children.Add(left);
            Children.Add(low);

            basics = new RowList();
            card = new Border { Background = Ui.Bg, CornerRadius = new CornerRadius(10), Padding = new Thickness(14, 10, 14, 10), Width = 700, HorizontalAlignment = HorizontalAlignment.Center, VerticalAlignment = VerticalAlignment.Center,
                                Margin = new Thickness(0, 0, 0, 120), Child = basics };
            Children.Add(card);

            // The last run ended by itself: a line at the top, one button, a cross.
            bar = new Border { Background = Ui.Glass, CornerRadius = new CornerRadius(8), Padding = new Thickness(18, 6, 8, 6), HorizontalAlignment = HorizontalAlignment.Left, VerticalAlignment = VerticalAlignment.Top,
                               Margin = new Thickness(44, 20, 28, 0) };
            var d = new StackPanel { Orientation = Orientation.Horizontal };
            line = Ui.Label("", 14, Ui.Text); line.Margin = new Thickness(0, 0, 16, 0); d.Children.Add(line);
            fix = new Btn("", Look2.Plain); fix.Click += delegate { var t = A.Game.Now(); if (t != null && t.Do != null) t.Do(); }; d.Children.Add(fix);
            away = new IconBtn(Ui.Cross, T.Get("w.close"), 34, delegate { var t = A.Game.Now(); if (t != null && t.Away != null) t.Away(); }) { Margin = new Thickness(4, 0, 0, 0) }; d.Children.Add(away);
            bar.Child = d; Children.Add(bar);

            SizeChanged += delegate { Pins(); }; MouseMove += Drift; Background = Ui.None;
            A.Game.Changed += Again; A.Up.Changed += Again; A.Work.Changed += Again;
        }
        // As many of the liked ones as have room; another four every day.
        void Pins()
        {
            if (pins == null || ActualWidth < 100) return; bool first = card.Visibility == Visibility.Visible; low.Children[0].Visibility = first ? Visibility.Collapsed : Visibility.Visible;
            double room = ActualWidth - 40 - Foot.Right - Foot.Wide1 - 30 - (driver.Visibility == Visibility.Visible ? 366 : 0); int n = Math.Max(0, Math.Min(4, (int)(room / 164)));
            if (first) n = 0; if (pins.Children.Count == n) return; pins.Children.Clear(); var all = Gallery.Liked(A); double[] turn = { -2.5, 1.8, -1.4, 2.6 };
            int day = Ui.Still ? 0 : DateTime.Now.DayOfYear; for (int i = 0; i < n && i < all.Count; i++) pins.Children.Add(new Pinned(this, all[(day * 4 + i) % all.Count], 148, turn[i]) { Margin = new Thickness(4, 0, 4, 0) });
        }
        // The picture goes a little with the mouse.
        void Drift(object s, MouseEventArgs e)
        {
            if (Ui.Still || scene == null) return; Point p = e.GetPosition(this); var d = TimeSpan.FromMilliseconds(420); var ease = new QuadraticEase { EasingMode = EasingMode.EaseOut };
            drift.BeginAnimation(TranslateTransform.XProperty, new DoubleAnimation((0.5 - p.X / Math.Max(1, ActualWidth)) * 22, d) { EasingFunction = ease }); drift.BeginAnimation(TranslateTransform.YProperty, new DoubleAnimation((0.5 - p.Y / Math.Max(1, ActualHeight)) * 10, d) { EasingFunction = ease });
        }
        void Again() { if (Shell.At == "play" && Shell.PageOf("play") == this) Refresh(); }

        // How far an update is, 0 to 1, and as a word.
        static double UpdatePart(Hub a) { return Updates >= 0 ? Updates : a.Up.Part; }
        public static string UpdateNow(Hub a) { return string.Format(T.Get("u.now"), Math.Floor(UpdatePart(a) * 100)); }

        public override void Refresh()
        {
            if (back == null) return;
            if (A.Game.State == GameState.Running) card.Visibility = Visibility.Collapsed; Pins();
            version.Text = Updater.Say(A.Up.Busy ? A.Up.From : A.P.InstalledVersion());
            bool updates = A.Up.Busy || Updates >= 0;
            offer = A.Game.State == GameState.Idle && !A.Busy && !updates && !Updater.Pending(A.P) ? A.Up.Offer() : "";     // an unfinished one is finished first
            now.Visibility = updates ? Visibility.Visible : Visibility.Collapsed;
            if (updates)
            {
                nowText.Text = UpdateNow(A);
                now.Measure(new Size(400, 60)); nowFill.Width = now.DesiredSize.Width * UpdatePart(A);
            }
            update.Visibility = offer == "" ? Visibility.Collapsed : Visibility.Visible;
            if (offer != "") update.Words = string.Format(T.Get("u.to"), Updater.Say(offer));

            var t = A.Game.Now();
            bool stops = t != null && t.Stops, busy = A.Work.Busy;
            big.Text = busy ? A.Work.Title : stops ? t.Text : A.Work.Ready;
            big.Visibility = big.Text == "" ? Visibility.Collapsed : Visibility.Visible;
            doing.Text = busy ? A.Work.Doing : ""; doing.Visibility = doing.Text == "" ? Visibility.Collapsed : Visibility.Visible;
            bar.Visibility = t != null && !stops ? Visibility.Visible : Visibility.Collapsed;
            if (t != null && !stops) { line.Text = t.Text; fix.Words = t.Button ?? ""; fix.Visibility = t.Button == null ? Visibility.Collapsed : Visibility.Visible; away.Visibility = t.Away == null ? Visibility.Collapsed : Visibility.Visible; }
        }

        public static double Updates = -1;      // pictures: as if it were that far

        // -- the picture --
        // The one the game writes of the last race, without its display, unless the player chose another or none (All > PC). A player's
        // screenshots can have the display in them: never used by itself.
        const string OwnFile = "launcher_own.jpg";
        static string There(Hub a, string name)
        {
            try { string f = Path.Combine(a.P.Gt5, "scratch", name); return File.Exists(f) && new FileInfo(f).Length > (name == OwnFile ? 100 : 10000) ? f : ""; } catch { return ""; }
        }
        public static string Which(Hub a)
        {
            string how = a.S.Get("GT5_LAUNCHER_PICTURE").Trim().ToLowerInvariant();
            if (how == "none") return "";
            string own = how == "own" ? There(a, OwnFile) : "";
            return own != "" ? own : There(a, "launcher.jpg");
        }
        // The player's own: asked for, and a copy kept in the install, upright and no larger than any screen needs it. false: none was taken.
        public static bool TakeOwn(Hub a)
        {
            string from = Files2.One(T.Get("op.picture") + "|*.png;*.jpg;*.jpeg;*.bmp;*.gif;*.tif;*.tiff;*.webp");
            if (from == null) return false;
            try
            {
                BitmapSource b; object held = null;
                using (var st = new FileStream(from, FileMode.Open, FileAccess.Read, FileShare.ReadWrite | FileShare.Delete))
                {
                    var f = BitmapFrame.Create(st, BitmapCreateOptions.IgnoreColorProfile, BitmapCacheOption.OnLoad);
                    try { var m = f.Metadata as BitmapMetadata; if (m != null) held = m.GetQuery("System.Photo.Orientation"); } catch { }
                    b = f;
                }
                int way = held is ushort ? (ushort)held : 1;                 // how the camera was held
                int turn = way == 3 ? 180 : way == 6 ? 90 : way == 8 ? 270 : 0;
                double small = Math.Min(1, 3840.0 / (turn % 180 == 0 ? b.PixelWidth : b.PixelHeight));
                var how = new TransformGroup(); how.Children.Add(new ScaleTransform(small, small)); how.Children.Add(new RotateTransform(turn));
                if (small < 1 || turn != 0) b = new TransformedBitmap(b, how);
                var e = new JpegBitmapEncoder { QualityLevel = 92 }; e.Frames.Add(BitmapFrame.Create(b, null, null, null));      // (nothing of what the camera wrote about the place and time)
                string to = Path.Combine(a.P.Gt5, "scratch", OwnFile), half = to + ".new";
                Directory.CreateDirectory(Path.GetDirectoryName(to));
                using (var st = File.Create(half)) e.Save(st);
                if (File.Exists(to)) File.Delete(to);
                File.Move(half, to);
                return true;
            }
            catch (Exception e) { ProblemReport.Log(a.P, "Play page picture: " + e.Message); a.Say(T.Get("sv.f.file")); return false; }
        }
        static BitmapSource Load(string f, int wide)
        {
            try
            {
                // Into memory first: the game puts a new one in its place whenever it likes.
                byte[] all; using (var s = new FileStream(f, FileMode.Open, FileAccess.Read, FileShare.ReadWrite | FileShare.Delete)) { all = new byte[s.Length]; int n = 0, k; while (n < all.Length && (k = s.Read(all, n, all.Length - n)) > 0) n += k; }
                using (var st = new MemoryStream(all))
                {
                    var b = new BitmapImage();
                    b.BeginInit(); b.CacheOption = BitmapCacheOption.OnLoad; b.CreateOptions = BitmapCreateOptions.IgnoreColorProfile; b.DecodePixelWidth = wide; b.StreamSource = st; b.EndInit(); b.Freeze();
                    return b;
                }
            }
            catch { return null; }
        }
        static Brush Down1(params object[] at)
        {
            var g = new LinearGradientBrush { StartPoint = new Point(0, 0), EndPoint = new Point(0, 1) };
            for (int i = 0; i + 1 < at.Length; i += 2) g.GradientStops.Add(new GradientStop(Color.FromArgb(Convert.ToByte(at[i + 1]), 0x0B, 0x0C, 0x0F), Convert.ToDouble(at[i])));
            g.Freeze(); return g;
        }
        void Picture()
        {
            string f = Which(A), sig = f;
            try { if (f != "") sig += File.GetLastWriteTimeUtc(f).Ticks; } catch { }
            if (f == "") sig = Hour();
            if (sig == shown && back.Children.Count > 0) return;
            shown = sig;
            back.Children.Clear();
            var plain = new LinearGradientBrush(Ui.Rgb(0x1B1F28), Ui.Rgb(0x0B0C0F), new Point(0.2, 0), new Point(0.8, 1)); plain.Freeze();
            back.Children.Add(new Border { Background = plain });
            if (f == "") { Put(Art.Picture("home" + sig), true); return; }
            if (Ui.Still) { Put(Load(f, 1680)); return; }
            var ui = Dispatcher;
            var th = new Thread(delegate ()
            {
                var b = Load(f, 1920);
                ui.BeginInvoke(new Action(delegate { if (shown == sig) Put(b); }));
            });
            th.IsBackground = true; th.Start();
        }
        // Without a picture of the player's: a drawn road, at the time of day it is.
        public static int Clock = -1;
        static string Hour() { int h = Clock >= 0 ? Clock : DateTime.Now.Hour; return h < 5 || h >= 21 ? "night" : h < 10 ? "morning" : h < 17 ? "day" : "evening"; }
        void Put(BitmapSource b) { Put(b, false); }
        void Put(BitmapSource b, bool drawn)
        {
            if (b == null) return;
            var im = new Image { Source = b, Stretch = Stretch.UniformToFill, HorizontalAlignment = HorizontalAlignment.Center, VerticalAlignment = drawn ? VerticalAlignment.Bottom : VerticalAlignment.Center, RenderTransformOrigin = new Point(0.5, 1) };
            var big1 = new ScaleTransform(1.03, 1.03); var moves = new TransformGroup(); moves.Children.Add(big1); moves.Children.Add(drift); im.RenderTransform = moves; scene = im;
            RenderOptions.SetBitmapScalingMode(im, BitmapScalingMode.HighQuality);
            var all = new Grid();
            all.Children.Add(im);
            all.Children.Add(new Border { Background = drawn ? Down1(0.0, 0, 0.7, 0, 1.0, 120) : Down1(0.0, 0, 0.55, 0, 0.8, 150, 1.0, 225) });
            back.Children.Add(all);
            if (Ui.Still) return;
            all.Opacity = 0; Ui.Fade(all, 1, 320); var come = new DoubleAnimation(1.09, 1.03, TimeSpan.FromMilliseconds(1100)) { EasingFunction = new CubicEase { EasingMode = EasingMode.EaseOut } };
            big1.BeginAnimation(ScaleTransform.ScaleXProperty, come); big1.BeginAnimation(ScaleTransform.ScaleYProperty, come);
        }
    }
}
