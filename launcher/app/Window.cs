// The window around the Shell: no frame of Windows' own, but moved, sized, snapped and maximised as any other; the keys and the controller.
using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Runtime.InteropServices;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Input;
using System.Windows.Interop;
using System.Windows.Media;
using System.Windows.Media.Imaging;
using System.Windows.Shell;
using System.Windows.Threading;

namespace Gt5Launcher
{
    class MainWindow : Window
    {
        public const double W = 1280, H = 760;
        readonly Hub A;
        readonly Shell shell;
        readonly Pad pad;
        readonly DispatcherTimer padTimer;
        bool closeNow;
        readonly string first;

        [DllImport("dwmapi.dll")] static extern int DwmSetWindowAttribute(IntPtr h, int attr, ref int v, int size);
        [DllImport("user32.dll")] static extern bool SetForegroundWindow(IntPtr h);

        public MainWindow(Hub a, string page)
        {
            A = a; first = page; shell = new Shell(a); a.Shell = shell; pad = new Pad(a.Devices);
            Title = "Gran Turismo 5"; WindowStyle = WindowStyle.None; ResizeMode = ResizeMode.CanResize; Background = Ui.Bg;
            Width = W; Height = H; MinWidth = Math.Min(1080, SystemParameters.WorkArea.Width); MinHeight = Math.Min(640, SystemParameters.WorkArea.Height);      /* (125 % on a small laptop, 200 % on Full HD: everything smaller then, nothing cut off: Ui.ZoomFor) */ WindowStartupLocation = WindowStartupLocation.CenterScreen; UseLayoutRounding = true;
            Width = Math.Max(MinWidth, Math.Min(W, SystemParameters.WorkArea.Width - 20)); Height = Math.Max(MinHeight, Math.Min(H, SystemParameters.WorkArea.Height - 20));      // a small laptop's screen
            try { Icon = Picture(); } catch { }
            WindowChrome.SetWindowChrome(this, new WindowChrome { CaptionHeight = 60, ResizeBorderThickness = new Thickness(6), GlassFrameThickness = new Thickness(0, 0, 0, 1), CornerRadius = new CornerRadius(0), UseAeroCaptionButtons = false });
            shell.Build();
            WindowChrome.SetIsHitTestVisibleInChrome(shell.Tabs, true); WindowChrome.SetIsHitTestVisibleInChrome(shell.Ends, true);
            WindowChrome.SetIsHitTestVisibleInChrome(shell.Over, true);
            shell.Quit = Close; shell.Small = delegate { WindowState = WindowState.Minimized; };
            a.Close = delegate { closeNow = true; Close(); };
            a.Down = delegate { WindowState = WindowState.Minimized; };
            a.Front = ToFront;
            a.IsSmall = delegate { return WindowState == WindowState.Minimized; };
            Content = shell; SizeChanged += delegate { Zoom(); };
            Place();
            // Maximised, a window without a frame reaches past the screen's edges by the frame it would have had.
            StateChanged += delegate { shell.Margin = WindowState == WindowState.Maximized ? Edge() : new Thickness(0); };
            PreviewKeyDown += Key;
            PreviewKeyUp += delegate (object o, KeyEventArgs e) { var k = e.Key == System.Windows.Input.Key.System ? e.SystemKey : e.Key; if (k == last) e.Handled = true; last = System.Windows.Input.Key.None; };      // (Alt let go would open the window's menu)
            PreviewMouseMove += Mouse1; PreviewMouseDown += delegate (object o, MouseButtonEventArgs e) { shell.MouseTakesOver(); if (shell.Taker != null && (e.ChangedButton == MouseButton.XButton1 || e.ChangedButton == MouseButton.XButton2)) { shell.TakeMouse(e.ChangedButton == MouseButton.XButton1 ? "Mouse4" : "Mouse5"); e.Handled = true; } };
            Activated += delegate { pad.Fresh(); A.Devices.Again(); A.Reload(); };
            padTimer = new DispatcherTimer(DispatcherPriority.Input) { Interval = TimeSpan.FromMilliseconds(16) };
            padTimer.Tick += delegate { if (IsActive && A.Game.State != GameState.Running) foreach (var k in pad.Poll()) shell.Do(k); else pad.Fresh(); };
            ContentRendered += delegate { padTimer.Start(); };
        }

        // The larger the window, the larger everything in it: on a big screen it isn't a small page in a corner.
        void Zoom()
        {
            double z = Ui.ZoomFor(ActualWidth, ActualHeight); if (Math.Abs(z - Ui.Zoom) < 0.001 && shell.LayoutTransform != Transform.Identity) return;
            Ui.Zoom = z; shell.LayoutTransform = new ScaleTransform(z, z); var c = WindowChrome.GetWindowChrome(this); if (c != null) c.CaptionHeight = 60 * z;
        }
        static Thickness Edge()
        {
            double x = SystemParameters.WindowResizeBorderThickness.Left + 4;
            return new Thickness(x);
        }
        static ImageSource Picture()
        {
            using (var i = System.Drawing.Icon.ExtractAssociatedIcon(Hub.Me)) return Imaging.CreateBitmapSourceFromHIcon(i.Handle, Int32Rect.Empty, BitmapSizeOptions.FromEmptyOptions());
        }
        protected override void OnSourceInitialized(EventArgs e)
        {
            base.OnSourceInitialized(e);
            IntPtr h = new WindowInteropHelper(this).Handle;
            int on = 1, round = 2, line = 0x31281F;    // dark, round corners and a quiet edge (Windows 11; older ones don't know them)
            try { DwmSetWindowAttribute(h, 20, ref on, 4); DwmSetWindowAttribute(h, 33, ref round, 4); DwmSetWindowAttribute(h, 34, ref line, 4); } catch { }
            shell.Go(first);
        }
        void ToFront()
        {
            if (WindowState == WindowState.Minimized) WindowState = WindowState.Normal;
            Show(); Activate();
            try { SetForegroundWindow(new WindowInteropHelper(this).Handle); } catch { }
            pad.Fresh();
        }

        // -- keys --
        Point was;
        System.Windows.Input.Key last;
        void Mouse1(object s, MouseEventArgs e)
        {
            Point p = e.GetPosition(this);
            if (Math.Abs(p.X - was.X) + Math.Abs(p.Y - was.Y) > 3 && was != new Point()) shell.MouseTakesOver();
            was = p;
        }
        void Key(object s, KeyEventArgs e)
        {
            var k = e.Key == System.Windows.Input.Key.System ? e.SystemKey : e.Key;
            e.Handled = shell.Held(k, e.IsRepeat) || shell.Press(k, Keyboard.Modifiers, Keyboard.FocusedElement as TextBox);
            if (e.Handled) last = k;
        }

        // -- where the window was --
        string PlaceFile { get { return Path.Combine(Path.GetDirectoryName(A.P.VersionFile), "launcher-window.txt"); } }
        void Place()
        {
            try
            {
                if (!File.Exists(PlaceFile)) return;
                string[] f = File.ReadAllText(PlaceFile).Trim().Split(' ');
                if (f.Length < 5 || f[0] != "3") return;         // "3": this window's sizes, not an older launcher's
                double x = double.Parse(f[1], CultureInfo.InvariantCulture), y = double.Parse(f[2], CultureInfo.InvariantCulture), w = double.Parse(f[3], CultureInfo.InvariantCulture), h = double.Parse(f[4], CultureInfo.InvariantCulture);
                // Only where a screen still is.
                if (x + w < SystemParameters.VirtualScreenLeft + 100 || x > SystemParameters.VirtualScreenLeft + SystemParameters.VirtualScreenWidth - 100 ||
                    y < SystemParameters.VirtualScreenTop - 10 || y > SystemParameters.VirtualScreenTop + SystemParameters.VirtualScreenHeight - 100) return;
                WindowStartupLocation = WindowStartupLocation.Manual; Left = x; Top = y; Width = Math.Max(MinWidth, w); Height = Math.Max(MinHeight, h);
                if (f.Length > 5 && f[5] == "max") WindowState = WindowState.Maximized;
            }
            catch { }
        }
        void KeepPlace()
        {
            try
            {
                Rect r = WindowState == WindowState.Normal ? new Rect(Left, Top, ActualWidth, ActualHeight) : RestoreBounds;
                if (r.IsEmpty) return;
                Directory.CreateDirectory(Path.GetDirectoryName(PlaceFile));
                File.WriteAllText(PlaceFile, string.Format(CultureInfo.InvariantCulture, "3 {0:0} {1:0} {2:0} {3:0}{4}\r\n", r.X, r.Y, r.Width, r.Height, WindowState == WindowState.Maximized ? " max" : ""));
            }
            catch { }
        }

        // The window closes while something is being installed: it would go on with no window at all. Asked first; when Windows itself
        // closes, what runs is ended with it.
        protected override void OnClosing(System.ComponentModel.CancelEventArgs e)
        {
            base.OnClosing(e);
            // What was typed in a window counts, and a save is written to its end.
            if (!closeNow) shell.CloseAll();
            if (A.Saves.Busy) { e.Cancel = true; A.Saves.Then(Close); return; }
            if (A.Busy && !closeNow)
            {
                e.Cancel = true;
                if (A.Work.Busy && !A.Work.CanStop) { A.Say(T.Get("e.busy")); return; }
                shell.Ask(T.Get("w.stop"), null, T.Get("b.stop"), T.Get("b.cancel"), delegate { closeNow = true; Close(); }, null);
                return;
            }
            A.Work.Kill(); A.Up.Kill(); A.Cars.Pass.Stop();
            KeepPlace();
        }
    }
}
