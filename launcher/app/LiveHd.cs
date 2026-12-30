// The card of the HD textures (Live.cs): the player's own textures before and after, and the three steps to them - collect while driving,
// make, use. The pictures come from GT5TexPack (sample), into GT5\scratch\hd_sample; without a texture yet a drawing stands there.
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Globalization;
using System.IO;
using System.Threading;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Input;
using System.Windows.Media;
using System.Windows.Media.Imaging;
using System.Windows.Threading;

namespace Gt5Launcher
{
    class LiveHd : LiveView
    {
        public static int Test;       // for the launcher's own pictures: 1 textures are saved, 2 a pack is made, too
        class State { public int Saved, New, Made; public double Disk; public string Pack; public bool On; public int Scale = 2; }

        readonly Split split = new Split(); readonly Grid stage = new Grid(); readonly StackPanel side = new StackPanel(), dots = new StackPanel { Orientation = Orientation.Horizontal };
        readonly List<BitmapSource[]> pics = new List<BitmapSource[]>(); int at, turn; State now; string drawn = ""; DispatcherTimer watch;

        protected override void Build()
        {
            stage.Children.Add(split);
            var bar = new StackPanel { Orientation = Orientation.Horizontal, HorizontalAlignment = HorizontalAlignment.Center, VerticalAlignment = VerticalAlignment.Bottom, Margin = new Thickness(0, 0, 0, 9) };
            bar.Children.Add(Arrow("M10,3.5 L5.5,8 L10,12.5", -1)); dots.VerticalAlignment = VerticalAlignment.Center; bar.Children.Add(dots); bar.Children.Add(Arrow("M6,3.5 L10.5,8 L6,12.5", 1)); bar.Visibility = Visibility.Collapsed; stage.Children.Add(bar); dots.Tag = bar;
            Put(stage, side); Example();
            // While the game saves textures the figure grows.
            Loaded += delegate { gone = false; }; Unloaded += delegate { gone = true; };
            if (!Ui.Still) { watch = new DispatcherTimer { Interval = TimeSpan.FromSeconds(4) }; watch.Tick += delegate { if (A.S.Get("PS3_TEX_DUMP") == "1" && A.Game.Up) Count(); }; Loaded += delegate { watch.Start(); }; Unloaded += delegate { watch.Stop(); }; }
        }
        Stop Arrow(string path, int by)
        {
            var b = new Stop { Width = 26, Height = 26, CornerRadius = new CornerRadius(13), Background = Ui.Shade, Cursor = Cursors.Hand, Say = by < 0 ? "<" : ">" }; var i = Ui.Icon(path, Ui.Text, 1.7); i.HorizontalAlignment = HorizontalAlignment.Center; i.VerticalAlignment = VerticalAlignment.Center;
            b.Child = i; b.Click += delegate { if (pics.Count > 1) { at = (at + by + pics.Count) % pics.Count; Picture(); } }; return b;
        }
        void Picture()
        {
            var p = pics[at]; split.Before = p[0]; split.After = p[1]; dots.Children.Clear();
            for (int i = 0; i < pics.Count; i++) dots.Children.Add(new Border { Width = 6, Height = 6, CornerRadius = new CornerRadius(3), Margin = new Thickness(3, 0, 3, 0), Background = i == at ? Ui.Text : Ui.Knob });
            ((UIElement)dots.Tag).Visibility = pics.Count > 1 ? Visibility.Visible : Visibility.Collapsed;
        }
        // Nothing saved yet: a piece of the drawn race, small and made larger, and as sharp as it can be.
        void Example()
        {
            pics.Clear(); at = 0; var after = Scene.Near("road", 500, 206, 320, 960); var small = Scene.Near("road", 500, 206, 320, 200); pics.Add(new BitmapSource[] { LiveMore.Render(960, 540, delegate (DrawingContext dc) { dc.DrawImage(small, new Rect(0, 0, 960, 540)); }), after }); Picture();
        }

        public override void Fresh() { if (now == null) { now = new State(); Fill(); } Count(); }

        void Count()
        {
            int mine = ++turn; string gt5 = A.P.Gt5, only = A.S.Get("GT5_TEXPACK_ONLY"); var packs = A.Mods.Packs();
            if (A.Look || Ui.Still) { now = Test == 0 ? Of(gt5, only, packs) : new State { Saved = 1248, New = Test == 2 ? 86 : 0, Disk = 1.4e9, Pack = Test == 2 ? "HD pack x2" : null, On = true, Made = 1162 }; Fill(); return; }
            ThreadPool.QueueUserWorkItem(delegate { var s = Of(gt5, only, packs); Dispatcher.BeginInvoke(new Action(delegate { if (mine != turn) return; now = s; Fill(); if (s.Saved > 0 && (s.Scale != sampleScale || pics.Count < 2 && s.Saved > sampleOf + sampleOf / 4)) Samples(s); })); });
        }
        static State Of(string gt5, string only, List<KeyValuePair<string, bool>> packs)
        {
            var s = new State(); DateTime made = DateTime.MaxValue;
            foreach (var k in packs) if (k.Key.StartsWith("HD pack x", StringComparison.Ordinal) && (s.Pack == null || k.Value && !s.On)) { s.Pack = k.Key; s.On = k.Value; s.Scale = k.Key.EndsWith("4") ? 4 : 2; }
            if (s.Pack != null)
                try { string f = Path.Combine(gt5, "textures", s.On ? "replace" : "off", s.Pack, "pack.txt"); made = File.GetLastWriteTimeUtc(f); foreach (string l in File.ReadAllLines(f)) if (l.StartsWith("done ", StringComparison.Ordinal)) s.Made++; } catch { }
            var p = HdTextures.Pack.Of(gt5, only, made); s.Saved = p.Count; s.New = s.Pack == null ? 0 : p.New; s.Disk = s.Scale == 4 ? p.Disk4 : p.Disk2; return s;
        }

        void Fill()
        {
            // What had the keys' mark keeps it: only built again when something is different.
            bool collect = A.S.Get("PS3_TEX_DUMP") == "1"; string look = collect + "|" + now.Saved + "|" + now.New + "|" + now.Made + "|" + now.Pack + "|" + now.On + "|" + now.Disk; if (look == drawn) return; drawn = look; side.Children.Clear();
            Step(1, new Flip(T.Get("hd.collect"), delegate (bool on) { Set("PS3_TEX_DUMP", on ? "1" : ""); }) { On1 = collect }, now.Saved == 0 ? T.Get(collect ? "li.hd.drive" : "li.hd.first") : string.Format(T.Get("li.hd.saved"), N(now.Saved)), now.Saved == 0);
            bool any = now.Saved > 0, again = now.Pack != null;
            var make = new Btn(T.Get(again ? "li.hd.again" : "b.make"), any && (!again || now.New > 0) ? Look2.Main : Look2.Plain, Make) { Height = 38, HorizontalAlignment = HorizontalAlignment.Stretch, Active = any };
            Step(2, make, !any ? "" : again && now.New > 0 ? string.Format(T.Get("li.hd.new"), N(now.New)) : HdTextures.Size(now.Disk), any && (!again || now.New > 0));
            if (again) Step(3, new Flip(T.Get("li.hd.use"), delegate (bool on) { A.Mods.SetPack(now.Pack, on); Fresh(); }) { On1 = now.On }, now.On ? string.Format(T.Get("li.hd.sharp"), N(now.Made)) : "", false);
            else { var t = Ui.Label(T.Get("li.hd.use"), 14, Ui.Dim); t.Margin = new Thickness(0, 8, 0, 8); Step(3, t, "", false); }
        }
        static string N(int n) { return n.ToString("#,0", CultureInfo.CurrentCulture); }
        void Step(int n, FrameworkElement what, string below, bool next) { side.Children.Add(LiveMore.Step(n, what, below, next)); }

        // With what was picked in the mod's window the last time.
        void Make()
        {
            if (A.Look || Ui.Still || !A.Free()) return; string only = A.S.Get("GT5_TEXPACK_ONLY"); P.Shell.CloseAll();
            A.Mods.TexPack("m.hd", null, "make", "--scale", now.Scale.ToString(CultureInfo.InvariantCulture), "--only", only == "" ? "all" : only, "--upscaler", A.S.Get("GT5_TEXPACK_UPSCALER") == "esrgan" ? "esrgan" : "builtin");
        }

        // Before and after, made on the side; the tool does nothing when they are there already.
        bool busy, gone; int sampleOf, sampleScale;      // how many there were and how large, the last time it was tried
        void Samples(State s)
        {
            if (busy || gone || A.Game.Up) return; busy = true; sampleOf = s.Saved; sampleScale = s.Scale; string script = A.Script("texpack.ps1"), dir = Path.Combine(A.P.Gt5, "scratch", "hd_sample"); int scale = s.Scale;
            if (pics.Count < 2) Show2(dir);
            ThreadPool.QueueUserWorkItem(delegate
            {
                bool ok = false;
                try
                {
                    var i = new ProcessStartInfo("powershell.exe", "-NoProfile -NonInteractive -ExecutionPolicy Bypass -File " + HelperProcess.Quote(script) + " sample --scale " + scale + " --out " + HelperProcess.Quote(dir)) { CreateNoWindow = true, UseShellExecute = false };
                    using (var pr = Process.Start(i)) { try { pr.PriorityClass = ProcessPriorityClass.BelowNormal; } catch { } for (int n = 0; n < 480 && !gone && !pr.WaitForExit(250); n++) { } if (pr.HasExited) ok = pr.ExitCode == 0; else using (var k = Process.Start(new ProcessStartInfo("taskkill.exe", "/T /F /PID " + pr.Id) { CreateNoWindow = true, UseShellExecute = false })) k.WaitForExit(5000); }
                }
                catch { }
                Dispatcher.BeginInvoke(new Action(delegate { busy = false; if (ok) Show2(dir); }));
            });
        }
        string shown = "";
        void Show2(string dir)
        {
            try
            {
                string note = Path.Combine(dir, "sample.txt"); if (!File.Exists(note)) return; string text = File.ReadAllText(note); if (text == shown) return; var l = new List<BitmapSource[]>();
                for (int i = 1; i <= 20; i++) { string a = Path.Combine(dir, i + "a.png"), b = Path.Combine(dir, i + "b.png"); if (!File.Exists(a) || !File.Exists(b)) break; l.Add(new BitmapSource[] { Load(a), Load(b) }); }
                if (l.Count == 0) return; shown = text; pics.Clear(); pics.AddRange(l); at = 0; Picture();
            }
            catch { }
        }
        static BitmapSource Load(string f) { var p = new BitmapImage(); p.BeginInit(); p.CacheOption = BitmapCacheOption.OnLoad; p.CreateOptions = BitmapCreateOptions.IgnoreColorProfile | BitmapCreateOptions.IgnoreImageCache; p.UriSource = new Uri(f); p.EndInit(); p.Freeze(); return p; }
    }
}
