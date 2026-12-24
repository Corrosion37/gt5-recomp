// Play: the game's own picture of the last race, PLAY, the version, and an update when there is one. One line with one button only when the game
// can't start, or when the last run ended by itself.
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
        PlayBtn play;
        TextBlock version, line, big;
        Btn update, fix;
        Border now, nowFill; TextBlock nowText;
        IconBtn away;
        Border bar;
        string offer = "", shown = "";
        Grid back;

        public override void Shown()
        {
            if (play == null) Make();
            Shell.Backdrop.Children.Add(back);
            Picture();
            Refresh();
        }
        public override void Hidden() { }
        public override Stop First() { return play; }

        void Make()
        {
            back = new Grid();
            var low = new Grid { VerticalAlignment = VerticalAlignment.Bottom, Margin = new Thickness(40, 0, 40, 36) };
            var left = new StackPanel { VerticalAlignment = VerticalAlignment.Bottom, HorizontalAlignment = HorizontalAlignment.Left };
            version = Ui.Label("", 14, Ui.Text); version.HorizontalAlignment = HorizontalAlignment.Left; left.Children.Add(version);
            update = new Btn("", Look2.Light) { Height = 44, HorizontalAlignment = HorizontalAlignment.Left, Margin = new Thickness(-1.5, 12, 0, 0) };
            update.Click += delegate { string x; if (A.Up.Offer(out x) != "") A.Up.Run(x); };
            left.Children.Add(update);
            // While it updates: how far, in the button's place and of its size.
            nowText = Ui.Label("", 15, Ui.Text); nowText.FontWeight = FontWeights.SemiBold; nowText.Margin = new Thickness(22, 0, 22, 1); nowText.HorizontalAlignment = HorizontalAlignment.Center;
            nowFill = new Border { Height = 3, Background = Ui.Red, HorizontalAlignment = HorizontalAlignment.Left, VerticalAlignment = VerticalAlignment.Bottom, Width = 0 };
            var ng = new Grid(); ng.Children.Add(nowText); ng.Children.Add(nowFill);
            now = new Border { Height = 41, MinWidth = 180, Background = Ui.Glass, CornerRadius = new CornerRadius(6), HorizontalAlignment = HorizontalAlignment.Left, Margin = new Thickness(0, 13.5, 0, 1.5), Child = ng, ClipToBounds = true };
            left.Children.Add(now);
            low.Children.Add(left);

            var right = new StackPanel { VerticalAlignment = VerticalAlignment.Bottom, HorizontalAlignment = HorizontalAlignment.Right };
            big = Ui.Label("", 15, Ui.Text); big.HorizontalAlignment = HorizontalAlignment.Right; big.Margin = new Thickness(0, 0, 0, 14); right.Children.Add(big);
            play = new PlayBtn { HorizontalAlignment = HorizontalAlignment.Right };
            play.Click += Press;
            right.Children.Add(play); low.Children.Add(right);
            Children.Add(low);

            // The last run ended by itself: a line at the top, one button, a cross.
            bar = new Border { Background = Ui.Glass, CornerRadius = new CornerRadius(8), Padding = new Thickness(18, 6, 8, 6), HorizontalAlignment = HorizontalAlignment.Left, VerticalAlignment = VerticalAlignment.Top,
                               Margin = new Thickness(28, 8, 28, 0) };
            var d = new StackPanel { Orientation = Orientation.Horizontal };
            line = Ui.Label("", 14, Ui.Text); line.Margin = new Thickness(0, 0, 16, 0); d.Children.Add(line);
            fix = new Btn("", Look2.Plain); fix.Click += delegate { var t = A.Game.Now(); if (t != null && t.Do != null) t.Do(); }; d.Children.Add(fix);
            away = new IconBtn(Ui.Cross, T.Get("w.close"), 34, delegate { var t = A.Game.Now(); if (t != null && t.Away != null) t.Away(); }) { Margin = new Thickness(4, 0, 0, 0) }; d.Children.Add(away);
            bar.Child = d; Children.Add(bar);

            A.Game.Changed += Again; A.Up.Changed += Again; A.Work.Changed += Again;
        }
        void Again() { if (Shell.At == "play" && Shell.PageOf("play") == this) Refresh(); }

        void Press()
        {
            if (A.Busy) return;
            var t = A.Game.State == GameState.Idle ? A.Game.Stopper() : null;
            if (t != null && t.Do != null) t.Do(); else A.Game.Play();
        }

        public override void Refresh()
        {
            if (play == null) return;
            version.Text = Updater.Say(A.Up.Busy ? A.Up.From : A.P.InstalledVersion());
            bool updates = A.Up.Busy || Updates >= 0;
            offer = A.Game.State == GameState.Idle && !A.Busy && !updates && !Updater.Pending(A.P) ? A.Up.Offer() : "";     // an unfinished one is finished first
            now.Visibility = updates ? Visibility.Visible : Visibility.Collapsed;
            if (updates)
            {
                double p = Updates >= 0 ? Updates : A.Up.Part;
                nowText.Text = string.Format(T.Get("u.now"), Math.Floor(p * 100));
                now.Measure(new Size(400, 60)); nowFill.Width = now.DesiredSize.Width * p;
            }
            update.Visibility = offer == "" ? Visibility.Collapsed : Visibility.Visible;
            if (offer != "") update.Words = string.Format(T.Get("u.to"), Updater.Say(offer));

            var t = A.Game.Now();
            bool stops = t != null && t.Stops, busy = A.Work.Busy;
            big.Text = busy ? A.Work.Title : stops ? t.Text : "";
            big.Visibility = big.Text == "" ? Visibility.Collapsed : Visibility.Visible;
            bar.Visibility = t != null && !stops ? Visibility.Visible : Visibility.Collapsed;
            if (t != null && !stops) { line.Text = t.Text; fix.Words = t.Button ?? ""; fix.Visibility = t.Button == null ? Visibility.Collapsed : Visibility.Visible; away.Visibility = t.Away == null ? Visibility.Collapsed : Visibility.Visible; }

            if (busy) play.Show("", A.Work.Part, true);
            else if (A.Game.State == GameState.Preparing) play.Show("", A.Game.Part, true);
            else if (A.Game.State == GameState.Running) play.Show(T.Get("play.runs"), -1, false);
            else if (stops) play.Show(t.Button == null ? T.Get("play") : t.Button.ToUpper(), -1, false);
            else play.Show(T.Get("play"), -1, false);
            play.Dead = stops && t.Do == null || updates;
        }

        public static double Updates = -1;      // pictures: as if it were that far

        // -- the picture --
        // The one the game writes of the last race, without its display. A player's screenshots can have the display in them: never used.
        string Own()
        {
            try { string f = Path.Combine(A.P.Gt5, "scratch", "launcher.jpg"); return File.Exists(f) && new FileInfo(f).Length > 10000 ? f : ""; } catch { return ""; }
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
            string f = Own(), sig = f;
            try { if (f != "") sig += File.GetLastWriteTimeUtc(f).Ticks; } catch { }
            if (sig == shown && back.Children.Count > 0) return;
            shown = sig;
            back.Children.Clear();
            var plain = new LinearGradientBrush(Ui.Rgb(0x1B1F28), Ui.Rgb(0x0B0C0F), new Point(0.2, 0), new Point(0.8, 1)); plain.Freeze();
            back.Children.Add(new Border { Background = plain });
            if (f == "") return;
            if (Ui.Still) { Put(Load(f, 1680)); return; }
            var ui = Dispatcher;
            var th = new Thread(delegate ()
            {
                var b = Load(f, 1920);
                ui.BeginInvoke(new Action(delegate { if (shown == sig) Put(b); }));
            });
            th.IsBackground = true; th.Start();
        }
        void Put(BitmapSource b)
        {
            if (b == null) return;
            var im = new Image { Source = b, Stretch = Stretch.UniformToFill, HorizontalAlignment = HorizontalAlignment.Center, VerticalAlignment = VerticalAlignment.Center };
            RenderOptions.SetBitmapScalingMode(im, BitmapScalingMode.HighQuality);
            var all = new Grid();
            all.Children.Add(im);
            all.Children.Add(new Border { Background = Down1(0.0, 0, 0.55, 0, 0.8, 170, 1.0, 240) });
            // The tabs' text never lies on something bright, whatever the picture and however tall the window.
            all.Children.Add(new Border { Height = 132, VerticalAlignment = VerticalAlignment.Top, Background = Down1(0.0, 246, 0.42, 238, 0.56, 190, 0.78, 70, 1.0, 0) });
            back.Children.Add(all);
            if (!Ui.Still) { all.Opacity = 0; Ui.Fade(all, 1, 260); }
        }
    }

    // The big button. While something is being prepared it is its own progress: the red runs through it from the left.
    class PlayBtn : Stop
    {
        readonly TextBlock text;
        readonly Border fill;
        readonly Grid g;
        double part = -1; bool works, dead;
        public PlayBtn()
        {
            Width = 260; Height = 68; CornerRadius = new CornerRadius(8); Cursor = Cursors.Hand; BorderThickness = new Thickness(2); ClipToBounds = true;
            text = Ui.Label("", 22, Ui.Text); text.FontWeight = FontWeights.Bold; text.FontFamily = Ui.Wide; text.HorizontalAlignment = HorizontalAlignment.Center;
            fill = new Border { Background = Ui.Red, HorizontalAlignment = HorizontalAlignment.Left, Width = 0, CornerRadius = new CornerRadius(6) };
            g = new Grid(); g.Children.Add(fill); g.Children.Add(text); Child = g;
            Look();
        }
        public bool Dead { set { dead = value; Look(); } }
        public void Show(string word, double p, bool working)
        {
            part = p; works = working;
            text.Text = !working ? word : p >= 0 ? Math.Floor(p * 100) + " %" : T.Get("play.prep");
            text.FontSize = text.Text.Length > 12 ? 17 : 22;
            Say = text.Text;
            Look();
        }
        protected override void Look()
        {
            base.Look();
            if (fill == null) return;
            bool hot = (over || mark) && !dead;
            Background = works || dead ? Ui.Off : hot ? Ui.RedHot : Ui.Red;
            text.Opacity = dead ? 0.5 : 1;
            fill.Visibility = works ? Visibility.Visible : Visibility.Collapsed;
            fill.Width = Math.Max(0, Math.Min(1, part)) * (Width - 4);
        }
    }
}
