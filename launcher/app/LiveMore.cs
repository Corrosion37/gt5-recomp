// More of what stands on a mod's card (Live.cs): the player's songs, the free camera and its keys, the photo's shape and border, whole
// layouts of the race display, dirt and drops. And the voice of the spotter and the engineer, to hear it before a race.
using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Reflection;
using System.Threading;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Input;
using System.Windows.Media;
using System.Windows.Media.Imaging;
using Microsoft.Win32;

namespace Gt5Launcher
{
    static class LiveMore
    {
        public static readonly Dictionary<string, string[]> Covers = new Dictionary<string, string[]>
        {
            { "colours", new[] { "GT5_LOOK" } }, { "menus", new[] { "GT5_MENU_STYLE" } }, { "dirt", new[] { "GT5_CAR_DIRT", "GT5_CAR_MARKS" } }, { "glass", new[] { "GT5_FINE_GLASS" } },
            { "telemetry", new[] { "GT5_TELEMETRY" } }, { "weather", new[] { "GT5_RAIN" } }, { "bumps", new[] { "GT5_BUMPS" } },
        };
        public static BitmapSource Render(int w, int h, Action<DrawingContext> draw) { var v = new DrawingVisual(); using (var dc = v.RenderOpen()) draw(dc); var r = new RenderTargetBitmap(w, h, 96, 96, PixelFormats.Pbgra32); r.Render(v); r.Freeze(); return r; }
        // Small and large again: soft, as out of a lens's focus.
        public static BitmapSource Blur(BitmapSource s, int by)
        {
            BitmapSource x = s; int w = s.PixelWidth, h = s.PixelHeight; for (int k = by; k > 1; k /= 2) { w = Math.Max(8, w / 2); h = Math.Max(5, h / 2); x = Scaled(x, w, h); }
            while (w < s.PixelWidth) { w = Math.Min(s.PixelWidth, w * 2); h = Math.Min(s.PixelHeight, h * 2); x = Scaled(x, w, h); } return x;
        }
        static BitmapSource Scaled(BitmapSource s, int w, int h) { var v = new DrawingVisual(); RenderOptions.SetBitmapScalingMode(v, BitmapScalingMode.HighQuality); using (var dc = v.RenderOpen()) dc.DrawImage(s, new Rect(0, 0, w, h)); var r = new RenderTargetBitmap(w, h, 96, 96, PixelFormats.Pbgra32); r.Render(v); r.Freeze(); return r; }
        // A key's cap; Ok-coloured while it is held.
        public static double Cap(DrawingContext dc, string s, double x, double y, double size, bool lit)
        {
            var f = Moving.Words(s, size, lit ? Ui.Bg : Ui.Text, true, 0); double w = Math.Max(size * 1.75, f.WidthIncludingTrailingWhitespace + size * 0.9), h = size * 1.7;
            dc.DrawRoundedRectangle(lit ? Ui.Text : Moving.Ink(0x14161A, 0.8), new Pen(Moving.Ink(0xFFFFFF, 0.45), 1), new Rect(x, y, w, h), size * 0.32, size * 0.32); dc.DrawText(f, new Point(x + (w - f.WidthIncludingTrailingWhitespace) / 2, y + (h - f.Height) / 2)); return w;
        }
        public static FrameworkElement Keys(string s)
        {
            var p = new StackPanel { Orientation = Orientation.Horizontal, VerticalAlignment = VerticalAlignment.Center };
            foreach (string k in s.Split(' ')) p.Children.Add(new Border { MinWidth = 23, Height = 22, CornerRadius = new CornerRadius(4), Background = Ui.Hot, Padding = new Thickness(6, 0, 6, 1), Margin = new Thickness(0, 0, 3, 0), Child = Centre(Ui.Bold(k.Replace('_', ' '), 12, Ui.Text)) });
            return p;
        }
        // The step's number (red: this one now), what does it, a word below.
        public static FrameworkElement Step(int n, FrameworkElement what, string below, bool next)
        {
            var g = new Grid { Margin = new Thickness(0, n == 1 ? 0 : 16, 0, 0) }; g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(38) }); g.ColumnDefinitions.Add(new ColumnDefinition());
            var num = Ui.Bold(n.ToString(CultureInfo.InvariantCulture), 13, Ui.Text); num.HorizontalAlignment = HorizontalAlignment.Center; num.VerticalAlignment = VerticalAlignment.Center;
            g.Children.Add(new Border { Width = 26, Height = 26, CornerRadius = new CornerRadius(13), Background = next ? Ui.Red : Ui.Hot, Child = num, HorizontalAlignment = HorizontalAlignment.Left, VerticalAlignment = VerticalAlignment.Top, Margin = new Thickness(0, 5, 0, 0) });
            var p = new StackPanel(); p.Children.Add(what); if (below != "") { var t = Ui.Label(below, 12.5, Ui.Dim); t.Margin = new Thickness(0, 5, 0, 0); t.TextWrapping = TextWrapping.Wrap; t.TextTrimming = TextTrimming.None; p.Children.Add(t); }
            Grid.SetColumn(p, 1); g.Children.Add(p); return g;
        }
        static TextBlock Centre(TextBlock t) { t.HorizontalAlignment = HorizontalAlignment.Center; t.VerticalAlignment = VerticalAlignment.Center; return t; }
    }

    // ---- the player's songs ----
    class LiveMusic : LiveView
    {
        // What the game plays (runtime/libs/codec/music_host.c: is_audio_name).
        const string Kinds = "*.mp3;*.m4a;*.flac;*.ogg;*.opus;*.wav;*.wma;*.aac;*.mp2;*.mpa;*.m4b;*.oga;*.aif;*.aiff;*.ape;*.wv;*.mka;*.ac3;*.caf;*.mpc;*.tta";
        readonly Border stage = new Border { Background = Ui.Card }; readonly StackPanel side = new StackPanel(); int turn; List<string> songs; string shown = "";
        string Base { get { return MusicLayout.Base(A.P.Gt5, A.S.Get("GT5_MUSIC_DIR")); } }
        protected override void Build()
        {
            stage.AllowDrop = true; stage.DragEnter += Over; stage.DragOver += Over; stage.DragLeave += delegate { stage.Background = Ui.Card; };
            stage.Drop += delegate (object s, DragEventArgs e) { stage.Background = Ui.Card; Add(e.Data.GetData(DataFormats.FileDrop) as string[]); e.Handled = true; };
            Put(stage, side); Look();
        }
        void Over(object s, DragEventArgs e) { bool ok = e.Data.GetDataPresent(DataFormats.FileDrop); e.Effects = ok ? DragDropEffects.Copy : DragDropEffects.None; if (ok) stage.Background = Ui.Hot; e.Handled = true; }
        public override void Fresh() { string now = Base; if (songs != null && now != shown) Look(); else if (songs != null) Fill(); }
        static bool Song(string f) { string e = Path.GetExtension(f).ToLowerInvariant(); return e != "" && (";" + Kinds + ";").Contains(";*" + e + ";"); }
        static void Find(string dir, int deep, List<string> into)
        {
            try { foreach (string f in Directory.GetFiles(dir)) if (into.Count < 20000 && Song(f)) into.Add(f); if (deep < 8) foreach (var d in new DirectoryInfo(dir).GetDirectories()) if ((d.Attributes & (FileAttributes.Hidden | FileAttributes.System)) == 0) Find(d.FullName, deep + 1, into); } catch { }
        }
        // A folder can be large or far away: looked through on the side.
        void Look()
        {
            shown = Base; int mine = ++turn; string dir = shown;
            if (A.Look) { songs = new List<string>(); foreach (string s in new[] { "Night Drive", "Coast Road", "Second Gear", "Rain On Glass", "Last Corner", "Neon Tunnel", "Early Morning", "Pit Lane" }) songs.Add(Path.Combine(dir, s + ".mp3")); Fill(); return; }
            songs = null; Fill(); ThreadPool.QueueUserWorkItem(delegate { var l = new List<string>(); Find(dir, 0, l); l.Sort(StringComparer.CurrentCultureIgnoreCase); Dispatcher.BeginInvoke(new Action(delegate { if (mine != turn) return; songs = l; Fill(); })); });
        }
        void Fill()
        {
            bool none = songs != null && songs.Count == 0; var p = new Grid { Margin = new Thickness(22, 18, 22, 16) }; stage.Child = p;
            var note = Ui.Icon("M5.5,12.5 L5.5,3.5 L13,2 L13,11 M5.5,12.5 A1.9,1.6 0 1 1 1.7,12.5 A1.9,1.6 0 1 1 5.5,12.5 M13,11 A1.9,1.6 0 1 1 9.2,11 A1.9,1.6 0 1 1 13,11", none ? Ui.Dim : Ui.Off, 1.3);
            if (none)
            {
                var v = new StackPanel { VerticalAlignment = VerticalAlignment.Center, HorizontalAlignment = HorizontalAlignment.Center }; note.LayoutTransform = new ScaleTransform(3.2, 3.2); note.HorizontalAlignment = HorizontalAlignment.Center; v.Children.Add(note);
                var t = Ui.Bold(T.Get("li.drop"), 18, Ui.Text); t.HorizontalAlignment = HorizontalAlignment.Center; t.Margin = new Thickness(0, 16, 0, 0); v.Children.Add(t); p.Children.Add(v);
            }
            else if (songs != null)
            {
                var v = new StackPanel(); var h = Ui.Bold(songs.Count == 1 ? T.Get("li.song") : string.Format(T.Get("li.songs"), songs.Count.ToString("#,0", CultureInfo.CurrentCulture)), 24, Ui.Text); v.Children.Add(h);
                var w = Ui.Label(shown, 12.5, Ui.Dim); w.ToolTip = shown; w.Margin = new Thickness(1, 2, 0, 12); v.Children.Add(w);
                for (int i = 0; i < songs.Count && i < 7; i++) { var t = Ui.Label(i == 6 && songs.Count > 7 ? "\u2026" : Path.GetFileNameWithoutExtension(songs[i]), 14, Ui.Text); t.Margin = new Thickness(1, 0, 0, 5.5); t.MaxWidth = StageW - 130; t.HorizontalAlignment = HorizontalAlignment.Left; v.Children.Add(t); }
                p.Children.Add(v); note.LayoutTransform = new ScaleTransform(5, 5); note.HorizontalAlignment = HorizontalAlignment.Right; note.VerticalAlignment = VerticalAlignment.Bottom; note.Opacity = 0.5; p.Children.Add(note);
            }
            if (side.Children.Count > 0 && (side.Tag as string) == (none ? "0" : "1")) return; side.Tag = none ? "0" : "1"; side.Children.Clear();
            Button("li.add", none ? Look2.Main : Look2.Plain, delegate { if (A.Look) return; Add(Files2.Open(T.Get("li.audio") + "|" + Kinds, true)); });
            Button("mu.change", Look2.Plain, delegate { if (A.Look) return; string to = Files2.Folder(Base); if (to == null) return; A.S.Set("GT5_MUSIC_DIR", to.TrimEnd('\\').Equals(Path.Combine(A.P.Gt5, "music"), StringComparison.OrdinalIgnoreCase) ? "" : to); On(); });
            Button("mu.title", Look2.Plain, delegate { MusicPart.Open(A); });
            Button("b.folder", Look2.Plain, delegate { if (A.Look) return; try { Directory.CreateDirectory(Base); } catch { } A.OpenFolder(Base); });
        }
        void Button(string key, Look2 l, Action a) { side.Children.Add(new Btn(T.Get(key), l, a) { Height = 40, HorizontalAlignment = HorizontalAlignment.Stretch, Margin = new Thickness(0, 0, 0, 10) }); }
        // Songs brought here mean: play them.
        void On() { if (A.S.Get("GT5_MUSIC") != "1") A.S.Set("GT5_MUSIC", "1"); A.Saved("GT5_MUSIC_DIR"); A.Saved("GT5_MUSIC"); Look(); Changed(); }
        void Add(string[] from)
        {
            if (from == null || from.Length == 0) return; string to = Base; int mine = ++turn;
            ThreadPool.QueueUserWorkItem(delegate
            {
                var l = new List<string>(); int got = 0; string wrong = "";
                foreach (string f in from) if (Directory.Exists(f)) { var x = new List<string>(); Find(f, 0, x); l.AddRange(x); } else if (Song(f)) l.Add(f);
                string half = null; try
                {
                    Directory.CreateDirectory(to); string mine0 = to.TrimEnd('\\') + "\\"; Predicate<string> here = delegate (string f) { return f.StartsWith(mine0, StringComparison.OrdinalIgnoreCase); };
                    long need = 1L << 30; foreach (string f in l) if (!here(f)) need += new FileInfo(f).Length; long room; try { room = new DriveInfo(Path.GetPathRoot(Path.GetFullPath(to))).AvailableFreeSpace; } catch { room = long.MaxValue; } if (need > room) throw new IOException("no room: " + need + " of " + room);
                    foreach (string f in l)
                    {
                        if (here(f)) { got++; continue; }
                        string name = Path.GetFileNameWithoutExtension(f), end = Path.GetExtension(f), at = Path.Combine(to, name + end); long size = new FileInfo(f).Length;
                        for (int i = 2; File.Exists(at) && new FileInfo(at).Length != size; i++) at = Path.Combine(to, name + " (" + i + ")" + end);
                        if (!File.Exists(at)) { half = at + ".part"; File.Copy(f, half, true); File.SetAttributes(half, FileAttributes.Normal); File.Move(half, at); half = null; } got++;
                    }
                }
                catch (Exception e) { wrong = e.Message; if (half != null) try { File.Delete(half); } catch { } }
                Dispatcher.BeginInvoke(new Action(delegate
                {
                    if (wrong != "") { ProblemReport.Log(A.P, "songs couldn't be copied: " + wrong); A.Say(T.Get("e.oops")); } else if (l.Count == 0) A.Say(T.Get("li.nosong"));
                    if (got > 0) On(); else if (mine == turn) Look();
                }));
            });
        }
    }

    // ---- the free camera: it flies, the keys that make it do so light up ----
    class LiveFree : LiveView
    {
        FreeStage stage;
        static readonly string[][] Rows = { new[] { "li.k.move", "W A S D", "L" }, new[] { "li.k.up", "E Q", "R2 L2" }, new[] { "li.k.look", "li.mouse", "R" }, new[] { "li.k.ride", "F", "\u25A1" }, new[] { "li.k.fast", "Shift Ctrl", "R1 L1" }, new[] { "li.k.zoom", "+ -", "\u2191 \u2193" }, new[] { "li.k.tilt", "Z C", "\u2190 \u2192" }, new[] { "li.k.reset", "R", "R3" }, new[] { "li.k.photo", "P", "\u25B3" }, new[] { "li.k.path", "K L", "" } };
        protected override void Build()
        {
            stage = new FreeStage(); var g = new Grid { VerticalAlignment = VerticalAlignment.Top }; g.ColumnDefinitions.Add(new ColumnDefinition()); g.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto }); g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(74) });
            for (int i = 0; i < Rows.Length; i++)
            {
                g.RowDefinitions.Add(new RowDefinition { Height = new GridLength(High / Rows.Length) }); var t = Ui.Label(T.Get(Rows[i][0]), 13.5, Ui.Text); t.VerticalAlignment = VerticalAlignment.Center; Put(g, t, i, 0);
                var k = LiveMore.Keys(Rows[i][1].StartsWith("li.") ? T.Get(Rows[i][1]).Replace(' ', '_') : Rows[i][1]); Put(g, k, i, 1); if (Rows[i][2] == "") continue; var c = LiveMore.Keys(Rows[i][2]); c.Margin = new Thickness(12, 0, 0, 0); Put(g, c, i, 2);
            }
            Put(stage, g);
        }
        static void Put(Grid g, FrameworkElement e, int row, int col) { Grid.SetRow(e, row); Grid.SetColumn(e, col); g.Children.Add(e); }
        public override void Fresh() { stage.InvalidateVisual(); }
    }
    class FreeStage : Moving
    {
        BitmapSource pic; public FreeStage() { At = 1.4; Now = At; }
        protected override void Draw(DrawingContext dc, double t)
        {
            if (pic == null) { pic = LiveMore.Render(1920, 1080, delegate (DrawingContext d) { d.PushTransform(new ScaleTransform(2, 2)); d.DrawImage(Scene.Of("bare"), new Rect(0, 0, 960, 540)); Racers.Draw(d, new List<Other> { new Other(4.5, 2.7, 0xC4342B), new Other(11, -2.2, 0xF0B429), new Other(19, 1.6, 0x2B63B5) }, false); d.Pop(); }); RenderOptions.SetBitmapScalingMode(this, BitmapScalingMode.HighQuality); }
            t %= 16; Func<double, double, double> s = delegate (double a, double b) { return Soft((t - a) / (b - a)); };
            // forward and to the right, a look to the left, back out, tilted once
            double zoom = 1.12 + 1.15 * s(0, 3.5) - 0.5 * s(8, 10.5) - 0.65 * s(13, 16), x = 480 + 190 * s(0.5, 4) - 330 * s(4.5, 8) + 140 * s(12, 16), y = 300 + 60 * s(0, 3.5) - 40 * s(8.5, 11) - 20 * s(13, 16), lean = 7 * s(9.5, 11.5) - 7 * s(13, 15);
            double hw = 480 / zoom, hh = 270 / zoom; x = Math.Max(hw, Math.Min(960 - hw, x)); y = Math.Max(hh, Math.Min(540 - hh, y));
            dc.PushTransform(new TranslateTransform(480 - x * zoom, 270 - y * zoom)); dc.PushTransform(new ScaleTransform(zoom, zoom)); dc.PushTransform(new RotateTransform(lean, x, y)); dc.PushTransform(new ScaleTransform(1 + Math.Abs(lean) * 0.012, 1 + Math.Abs(lean) * 0.03, x, y)); dc.DrawImage(pic, new Rect(0, 0, 960, 540)); for (int i = 0; i < 4; i++) dc.Pop();
            bool w = t < 3.5, d1 = t > 0.5 && t < 4, a1 = t > 4.5 && t < 8, back = (t > 8 && t < 10.5) || t > 13, z = t > 9.5 && t < 11.5, c = t > 13 && t < 15;
            double kx = 34, ky = 428; LiveMore.Cap(dc, "W", kx + 46, ky, 23, w); LiveMore.Cap(dc, "A", kx, ky + 44, 23, a1); LiveMore.Cap(dc, "S", kx + 46, ky + 44, 23, back); LiveMore.Cap(dc, "D", kx + 92, ky + 44, 23, d1); LiveMore.Cap(dc, "Z", kx + 160, ky + 44, 23, z); LiveMore.Cap(dc, "C", kx + 206, ky + 44, 23, c);
            LiveMore.Cap(dc, "F6", 872, 30, 25, false);
        }
    }

    // ---- photos: shape and border, over the player's newest picture ----
    class LivePhoto : LiveView
    {
        static readonly string[] Shapes = { "", "4:5", "1:1", "3:2", "16:9", "21:9", "9:16" }, Borders = { "", "white", "black", "gallery" }; static readonly string[] Names = { "off", "li.white", "li.black", "li.wide" };
        BitmapSource pic; readonly List<Tile> shapes = new List<Tile>(), borders = new List<Tile>(); readonly Canvas stage = new Canvas { Background = Moving.Ink(0x0B0C0E, 1) };
        protected override void Build()
        {
            pic = Scene.Own(A) ?? Scene.Game(A) ?? Drawn(); var side = new StackPanel(); Make(side, "li.shape", Shapes, 4, 0.72, shapes, "GT5_PHOTO_CROP", delegate (string v) { return Pictures.Of(72, 52, delegate (DrawingContext dc) { dc.DrawRectangle(Moving.Ink(0x3A3E43, 1), null, new Rect(0, 0, 72, 52)); double r = Ratio(v, 1.78), h = Math.Min(38, 56 / r), w = h * r; dc.DrawRectangle(Ui.Text, null, new Rect(36 - w / 2, 26 - h / 2, w, h)); }); });
            Make(side, "li.border", Borders, 4, 0.72, borders, "GT5_PHOTO_BORDER", delegate (string v) { return Pictures.Of(72, 52, delegate (DrawingContext dc) { dc.DrawRectangle(Moving.Ink(0x3A3E43, 1), null, new Rect(0, 0, 72, 52)); double b = v == "" ? 0 : v == "gallery" ? 7 : 4; if (b > 0) dc.DrawRectangle(v == "black" ? Brushes.Black : Brushes.White, null, new Rect(12 - b, 11 - b, 48 + 2 * b, 27 + 2 * b + (v == "gallery" ? 5 : 0))); dc.DrawImage(Scene.Of(""), new Rect(12, 11, 48, 27)); }); });
            Put(stage, side);
        }
        void Make(Panel to, string head, string[] all, int row, double tall, List<Tile> tiles, string key, Func<string, ImageSource> of)
        {
            var t = Ui.Label(T.Get(head), 12.5, Ui.Dim); t.Margin = new Thickness(2, to.Children.Count == 0 ? 0 : 8, 0, 4); to.Children.Add(t); var g = new WrapPanel { Margin = new Thickness(0, 0, -5, 0), ItemWidth = Each(row) }; double w = g.ItemWidth - 9;
            for (int i = 0; i < all.Length; i++) { string at = all[i]; var x = new Tile(key == "GT5_PHOTO_BORDER" ? T.Get(Names[i]) : at == "" ? T.Get("original") : at, w, Math.Round(w * tall), new ImageBrush(of(at)) { Stretch = Stretch.UniformToFill }, delegate { Set(key, at); }) { Near = delegate (bool on) { Peek(key, at, on); } }; tiles.Add(x); g.Children.Add(x); }
            to.Children.Add(g);
        }
        static double Ratio(string v, double none) { var p = v.Split(':'); double a, b; return p.Length == 2 && double.TryParse(p[0], out a) && double.TryParse(p[1], out b) && a > 0 && b > 0 ? a / b : none; }
        // The race with the far end out of focus, as a photo with an open lens.
        static BitmapSource Drawn()
        {
            var back = LiveMore.Blur(LiveMore.Render(960, 540, delegate (DrawingContext d) { d.DrawImage(Scene.Of("road"), new Rect(0, 0, 960, 540)); }), 8);
            return LiveMore.Render(960, 540, delegate (DrawingContext d) { d.DrawImage(back, new Rect(0, 0, 960, 540)); Scene.Car(d, 470, 500, 3.0, 0xC4342B, false, 1); });
        }
        public override void Fresh()
        {
            string shape = Now("GT5_PHOTO_CROP"), edge = Now("GT5_PHOTO_BORDER").ToLowerInvariant(); for (int i = 0; i < shapes.Count; i++) shapes[i].On1 = Shapes[i] == Set1("GT5_PHOTO_CROP"); for (int i = 0; i < borders.Count; i++) borders[i].On1 = Borders[i] == Set1("GT5_PHOTO_BORDER").ToLowerInvariant();
            // cut from the middle of the picture; the borders as GT5/src/menu/gt5_photo_file.cpp has them
            double full = (double)pic.PixelWidth / pic.PixelHeight, r = Ratio(shape, full), pw = r < full ? pic.PixelHeight * r : pic.PixelWidth, ph = pw / r; double b = edge == "" ? 0 : edge == "gallery" ? 0.05 : 0.025, low = edge == "gallery" ? 0.15 : b;
            double longer = Math.Max(r, 1), w = r + 2 * b * longer, h = 1 + (b + low) * longer, k = Math.Min((StageW - 28) / w, (High - 28) / h);
            var cut = new CroppedBitmap(pic, new Int32Rect((int)((pic.PixelWidth - pw) / 2), (int)((pic.PixelHeight - ph) / 2), Math.Max(1, (int)pw), Math.Max(1, (int)ph)));
            stage.Children.Clear(); var frame = new Border { Width = w * k, Height = h * k, Background = edge == "" ? Ui.None : edge == "black" ? Brushes.Black : Brushes.White, BorderBrush = Ui.Off, BorderThickness = new Thickness(edge == "black" ? 1 : 0) };
            var im = new Image { Source = cut, Stretch = Stretch.Fill, Width = r * k, Height = k, HorizontalAlignment = HorizontalAlignment.Center, VerticalAlignment = VerticalAlignment.Top, Margin = new Thickness(0, b * longer * k, 0, 0) }; RenderOptions.SetBitmapScalingMode(im, BitmapScalingMode.HighQuality); frame.Child = im;
            Canvas.SetLeft(frame, (StageW - w * k) / 2); Canvas.SetTop(frame, (High - h * k) / 2); stage.Children.Add(frame);
        }
    }

    // ---- whole layouts of the race display ----
    class LiveLayout : LiveView
    {
        readonly Image big = new Image { Stretch = Stretch.Fill }; readonly List<Tile> tiles = new List<Tile>(); readonly List<string> values = new List<string>();
        protected override void Build()
        {
            values.AddRange(new[] { "", "clean", "corner", "widecentre", "photo" }); if (!A.Look) try { var f = Directory.GetFiles(Path.Combine(A.P.Gt5, "hud"), "*.txt"); Array.Sort(f, StringComparer.OrdinalIgnoreCase); foreach (string x in f) { string id = Path.GetFileNameWithoutExtension(x); if (values.Count < 9 && !values.Contains(id.ToLowerInvariant())) values.Add(id); } } catch { }
            var g = new WrapPanel { Margin = new Thickness(0, 0, -5, 0), ItemWidth = Each((values.Count > 6 ? 3 : 2)) }; double w = g.ItemWidth - 9, h = Math.Min(w * 9 / 16, values.Count > 6 ? 66 : 70);
            foreach (string v in values) { string at = v; string name = v == "corner" ? T.Get("li.corner") : v == "widecentre" ? T.Get("li.centre") : ValueName("GT5_HUD_THEME", v); var t = new Tile(name, w, h, new ImageBrush(Made(v)) { Stretch = Stretch.UniformToFill }, delegate { Set("GT5_HUD_THEME", at); }) { Near = delegate (bool on) { Peek("GT5_HUD_THEME", at, on); } }; t.Margin = new Thickness(0, 0, 0, 3); tiles.Add(t); g.Children.Add(t); }
            Put(big, g);
        }
        public override void Fresh() { string now = Now("GT5_HUD_THEME"); if (now == "gt5") now = ""; for (int i = 0; i < tiles.Count; i++) { string set = Set1("GT5_HUD_THEME"); tiles[i].On1 = values[i].Equals(set == "gt5" ? "" : set, StringComparison.OrdinalIgnoreCase); } big.Source = Made(now); }

        // GT5's own pieces where the layout puts them (1920 x 1080; GT5/src/gt5_hud_layout.cpp: k_pieces, k_builtin). A player's own one: its file.
        class Piece { public string Key; public double AX, AY, X0, Y0, X1, Y1; public double[] E = { 0, 0, 100, 100 }; public bool Gone; public Piece(string k, double ax, double ay, double x0, double y0, double x1, double y1) { Key = k; AX = ax; AY = ay; X0 = x0; Y0 = y0; X1 = x1; Y1 = y1; } }
        BitmapSource Made(string id)
        {
            var l = new List<Piece> { new Piece("position", 0, 0, 40, 40, 400, 145), new Piece("times", 1, 0, 1500, 40, 1880, 200), new Piece("drivers", 1, 0, 1490, 380, 1800, 770), new Piece("laptime", .5, 0, 760, 195, 1100, 260), new Piece("map", 0, .5, 60, 240, 420, 560), new Piece("dials", .5, 1, 590, 860, 1330, 1075), new Piece("tyres", .5, .5, 35, 945, 180, 1045), new Piece("fuel", .5, .5, 185, 945, 330, 1045), new Piece("speed", .5, .5, 0, 0, 0, 0) };
            string text = id == "clean" ? "drivers = hide\nlaptime = 0, 0, 100, 75" : id == "corner" ? "dials = 555, 5, 80, 100" : id == "photo" ? "position=hide\ntimes=hide\ndrivers=hide\nlaptime=hide\nmap=hide\ndials=hide\ntyres=hide\nfuel=hide" : id == "widecentre" ? "position = 160, 0\ntimes = -160, 0\ndrivers = -160, 0\nmap = 160, 0\ndials = 0, 0, 90\ntyres = 160, 0\nfuel = 160, 0" : "";
            if (text == "" && id != "") try { text = File.ReadAllText(Path.Combine(A.P.Gt5, "hud", id + ".txt")).Replace("\r", ""); } catch { }
            foreach (string line in text.Split('\n'))
            {
                var p = line.Split(new[] { '=', ':' }, 2); if (p.Length < 2) continue; foreach (var x in l) if (x.Key == p[0].Trim() || (p[0].Trim() == "row" && (x.Key == "tyres" || x.Key == "fuel")) || (p[0].Trim() == "times" && x.Key == "drivers" && p[1].Contains("hide")))
                { if (p[1].Contains("hide")) { x.Gone = true; continue; } var n = p[1].Split(','); for (int i = 0; i < 4 && i < n.Length; i++) { double d; if (double.TryParse(n[i].Trim(), NumberStyles.Float, CultureInfo.InvariantCulture, out d)) x.E[i] = d; } }
            }
            return LiveMore.Render(960, 540, delegate (DrawingContext dc)
            {
                dc.DrawImage(Scene.Of(""), new Rect(0, 0, 960, 540)); dc.PushTransform(new ScaleTransform(0.5, 0.5));
                foreach (var p in l)
                {
                    if (p.Gone || p.X1 <= p.X0) continue; double k = p.E[2] / 100, ax = p.X0 + p.AX * (p.X1 - p.X0), ay = p.Y0 + p.AY * (p.Y1 - p.Y0);
                    dc.PushOpacity(p.E[3] / 100); dc.PushTransform(new TranslateTransform(p.E[0], p.E[1])); dc.PushTransform(new ScaleTransform(k, k, ax, ay)); dc.PushTransform(new TranslateTransform(p.X0, p.Y0)); Draw(dc, p); dc.Pop(); dc.Pop(); dc.Pop(); dc.Pop();
                }
                dc.Pop();
            });
        }
        static void Draw(DrawingContext dc, Piece p)
        {
            Brush t = Ui.Text, back = Moving.Ink(0x101216, 0.6), hot = Moving.Ink(0xEC383E, 1); double w = p.X1 - p.X0, h = p.Y1 - p.Y0; Func<double, Pen> pen = delegate (double z) { return new Pen(t, z) { StartLineCap = PenLineCap.Round, EndLineCap = PenLineCap.Round, LineJoin = PenLineJoin.Round }; };
            switch (p.Key)
            {
                case "position": Moving.Say(dc, "3/12", 88, t, 0, -14, 0, true); Moving.Say(dc, "2/5", 88, t, w, -14, 1, true); break;
                case "times": Moving.Say(dc, "4:12.408", 62, t, w, -8, 1, true); Moving.Say(dc, "1:38.115", 48, Moving.Ink(0xC9CDD4, 1), w, 76, 1, true); break;
                case "drivers": string[] n = { "K.Ito", "M.Rossi", "A.Silva", "J.Novak", "S.Berg", "L.Costa" }; for (int i = 0; i < 6; i++) { dc.DrawRectangle(back, null, new Rect(0, i * 64, w, 54)); Moving.Say(dc, (i + 1) + "   " + n[i], 38, i == 2 ? Moving.Ink(0xF0B446, 1) : t, 16, i * 64 + 1, 0, false); } break;
                case "laptime": Moving.Say(dc, "1:12.408", 64, t, w / 2, -12, 0.5, true); break;
                case "map": dc.DrawGeometry(null, pen(15), Geometry.Parse("M40,290 C20,180 40,60 120,40 C200,20 190,120 260,110 C340,100 330,190 280,220 C200,260 250,300 170,300 Z")); dc.DrawEllipse(hot, pen(4), new Point(120, 40), 15, 15); break;
                case "dials":
                    for (int i = 0; i < 2; i++) { var c = new Point(i == 0 ? 146 : w - 146, h - 12); Moving.Arc(dc, c, 95, Math.PI, 2 * Math.PI, back, 98); Moving.Arc(dc, c, 142, Math.PI, 2 * Math.PI, t, 5); double a = Math.PI * (i == 0 ? 1.4 : 1.7); dc.DrawLine(new Pen(hot, 8), new Point(c.X + Math.Cos(a) * 50, c.Y + Math.Sin(a) * 50), new Point(c.X + Math.Cos(a) * 128, c.Y + Math.Sin(a) * 128)); }
                    Moving.Say(dc, "3", 78, t, w / 2, 40, 0.5, true); Moving.Say(dc, "128", 66, t, w / 2, 126, 0.5, true); break;
                case "tyres": dc.DrawRectangle(back, null, new Rect(0, 0, w, h)); for (int i = 0; i < 4; i++) dc.DrawRectangle(Moving.Ink(0x5AA9FF, 1), null, new Rect(38 + i % 2 * 50, 14 + i / 2 * 38, 20, 32)); break;
                case "fuel": dc.DrawRectangle(back, null, new Rect(0, 0, w, h)); dc.DrawRectangle(t, null, new Rect(18, 48, 86, 22)); dc.DrawRectangle(null, pen(4), new Rect(18, 48, 110, 22)); break;
            }
        }
    }

    // ---- dirt and scratches on the car; drops on the glass ----
    class LiveCar : LiveView
    {
        readonly string id; readonly List<Tile> tiles = new List<Tile>(); readonly List<string> keys = new List<string>(), values = new List<string>(); readonly Image big = new Image { Stretch = Stretch.Fill }; Flip flip;
        public LiveCar(string id) { this.id = id; }
        protected override void Build()
        {
            var side = new StackPanel();
            if (id == "glass")
            {
                var s = new Split { Before = Glass(false), After = Glass(true) }; flip = new Flip(T.Get("g.glass"), delegate (bool on) { Set("GT5_FINE_GLASS", on ? "1" : ""); }); side.Children.Add(flip); Put(s, side); return;
            }
            Add(side, "GT5_CAR_DIRT", new[] { "0", "", "3", "10", "30" }, 3, delegate (string v) { return Muddy(v, "0", 240); }); Add(side, "GT5_CAR_MARKS", new[] { "0", "", "2", "3" }, 4, delegate (string v) { return Muddy("0", v, 240); });
            Put(big, side);
        }
        void Add(Panel to, string key, string[] all, int row, Func<string, BitmapSource> of)
        {
            var r = Gallery.Row(key); if (r != null) { var t = Ui.Label(T.Of(r.Name), 12.5, Ui.Dim); t.Margin = new Thickness(2, to.Children.Count == 0 ? 0 : 8, 0, 4); to.Children.Add(t); }
            var g = new WrapPanel { Margin = new Thickness(0, 0, -5, 0), ItemWidth = Each(row) }; double w = g.ItemWidth - 9;
            foreach (string v in all) { string at = v; var x = new Tile(ValueName(key, v), w, Math.Round(w * 0.5625), new ImageBrush(of(v)) { Stretch = Stretch.UniformToFill }, delegate { Set(key, at); }) { Near = delegate (bool on) { Peek(key, at, on); } }; tiles.Add(x); keys.Add(key); values.Add(v); g.Children.Add(x); }
            to.Children.Add(g);
        }
        public override void Fresh()
        {
            if (flip != null) { flip.On1 = Now("GT5_FINE_GLASS") == "1"; return; }
            for (int i = 0; i < tiles.Count; i++) { string v = Set1(keys[i]); tiles[i].On1 = (v == "1" ? "" : v) == values[i]; } big.Source = Muddy(Now("GT5_CAR_DIRT"), Now("GT5_CAR_MARKS"), 960);
        }
        double Most { get { double v; return double.TryParse(Now("GT5_DIRT_LIMIT"), NumberStyles.Float, CultureInfo.InvariantCulture, out v) ? v / 100 : 1; } }
        // The car after a race of an hour or so.
        BitmapSource Muddy(string dirt, string marks, int wide)
        {
            double rate; if (dirt == "") rate = 1; else if (!double.TryParse(dirt, NumberStyles.Float, CultureInfo.InvariantCulture, out rate)) rate = 1; double much = Math.Min(Most, 1 - Math.Exp(-rate * 0.13)); int lines = marks == "0" ? 0 : marks == "2" ? 13 : marks == "3" ? 26 : 5;
            return LiveMore.Render(wide, wide * 9 / 16, delegate (DrawingContext dc)
            {
                dc.PushTransform(new ScaleTransform(wide / 960.0, wide / 960.0)); dc.DrawImage(LiveMore.Blur(Scene.Of("bare"), 4), new Rect(-160, -110, 1280, 720)); var body = Geometry.Parse("M-46,-7 C-51,-12 -51,-26 -47,-31 C-43,-36 -37,-36 -37,-36 C-34,-45 -29,-55 -24,-57 C-12,-60 12,-60 24,-57 C29,-55 34,-45 37,-36 C43,-36 47,-31 47,-31 C51,-26 51,-12 46,-7 Z");
                double k = 7.2; Scene.Car(dc, 480, 512, k, 0xE9E7E1, false, 1); dc.PushTransform(new TranslateTransform(480, 512)); dc.PushTransform(new ScaleTransform(k, k)); dc.PushClip(body); var r = new Random(4);
                if (much > 0.01)
                {
                    var g = new LinearGradientBrush { StartPoint = new Point(0, 0), EndPoint = new Point(0, 1) }; g.GradientStops.Add(new GradientStop(Color.FromArgb((byte)(150 * much * much), 0x7A, 0x5E, 0x3C), 0)); g.GradientStops.Add(new GradientStop(Color.FromArgb((byte)(200 * much), 0x6B, 0x4E, 0x2E), 0.55)); g.GradientStops.Add(new GradientStop(Color.FromArgb((byte)(245 * Math.Min(1, much * 1.25)), 0x52, 0x3A, 0x22), 1)); dc.DrawRectangle(g, null, new Rect(-52, -60, 104, 56));
                    int n = (int)(2600 * much); for (int i = 0; i < n; i++) { double u = r.NextDouble(), y = -6 - 52 * u * u, z = 0.15 + r.NextDouble() * r.NextDouble() * (1.5 - u); dc.DrawEllipse(Moving.Ink(r.Next(3) == 0 ? 0x3E2C1A : 0x6E5233, 0.35 + 0.5 * r.NextDouble()), null, new Point(-50 + 100 * r.NextDouble(), y), z, z * (0.6 + r.NextDouble() * 0.6)); }
                }
                for (int i = 0; i < lines; i++) { double x = -46 + 88 * r.NextDouble(), y = -34 + 26 * r.NextDouble(), len = 5 + 13 * r.NextDouble(), up = (r.NextDouble() - 0.5) * 3; var b = new Pen(Moving.Ink(0x2A2B2E, 0.75), 0.35 + 0.3 * r.NextDouble()) { StartLineCap = PenLineCap.Round, EndLineCap = PenLineCap.Round }; dc.DrawLine(b, new Point(x, y), new Point(x + len, y + up)); dc.DrawLine(new Pen(Moving.Ink(0xFFFFFF, 0.5), 0.25), new Point(x, y + 0.45), new Point(x + len, y + up + 0.45)); if (r.Next(3) == 0) dc.DrawEllipse(Moving.Ink(0x1E1F22, 0.20), null, new Point(x + len / 2, y), len * 0.45, 2.2); }
                dc.Pop(); dc.Pop(); dc.Pop(); dc.Pop();
            });
        }
        // Drops on a windscreen: as the game has them (a coarse picture) and drawn fine.
        static BitmapSource Glass(bool fine)
        {
            var back = LiveMore.Blur(Scene.Of("wet"), 4);
            Action<DrawingContext> drops = delegate (DrawingContext dc)
            {
                var r = new Random(11);
                for (int i = 0; i < 190; i++)
                {
                    double x = r.NextDouble() * 960, y = r.NextDouble() * 540, z = 3 + 15 * Math.Pow(r.NextDouble(), 2.6), tall = z * (1 + 0.5 * r.NextDouble());
                    var g = new LinearGradientBrush(Color.FromArgb(215, 0x2E, 0x36, 0x3E), Color.FromArgb(205, 0xD6, 0xDE, 0xE4), 90); g.Freeze(); dc.DrawEllipse(g, new Pen(Moving.Ink(0x1C2228, 0.5), 0.9), new Point(x, y), z, tall); dc.DrawEllipse(Moving.Ink(0xFFFFFF, 0.9), null, new Point(x - z * 0.32, y - tall * 0.42), z * 0.2, z * 0.16);
                    if (z > 11) dc.DrawRectangle(new LinearGradientBrush(Color.FromArgb(0, 210, 218, 224), Color.FromArgb(110, 210, 218, 224), 90), null, new Rect(x - z * 0.4, y - 90, z * 0.8, 90));
                }
            };
            var coarse = fine ? null : LiveMore.Render(137, 77, delegate (DrawingContext dc) { dc.PushTransform(new ScaleTransform(1 / 7.0, 1 / 7.0)); drops(dc); dc.Pop(); });
            var v = new DrawingVisual(); RenderOptions.SetBitmapScalingMode(v, BitmapScalingMode.Linear); using (var dc = v.RenderOpen()) { dc.DrawImage(back, new Rect(0, 0, 960, 540)); if (fine) drops(dc); else dc.DrawImage(coarse, new Rect(0, 0, 960, 540)); } var o = new RenderTargetBitmap(960, 540, 96, 96, PixelFormats.Pbgra32); o.Render(v); o.Freeze(); return o;
        }
    }

    // ---- the spotter's and the engineer's voice, as the game makes it (GT5/src/gt5_spotter.cpp): one of Windows' own, over a team's radio ----
    static class Voice
    {
        const int Rate = 22050; static int busy;
        static readonly Dictionary<string, string[]> langs = new Dictionary<string, string[]> { { "en", new[] { "409", "809", "C09", "1009" } }, { "zh", new[] { "804" } }, { "es", new[] { "C0A", "40A", "80A" } }, { "pt-br", new[] { "416", "816" } }, { "fr", new[] { "40C", "C0C" } }, { "it", new[] { "410" } }, { "de", new[] { "407", "C07" } }, { "ru", new[] { "419" } } };
        static readonly string[] Lists = { @"SOFTWARE\Microsoft\Speech_OneCore\Voices", @"SOFTWARE\Microsoft\Speech\Voices" };
        static string[] Want { get { string[] w; return langs.TryGetValue(T.Lang, out w) ? w : langs["en"]; } }
        // This PC's voices for the launcher's language, by the names Windows gives them.
        public static List<string> Names()
        {
            var l = new List<string>();
            foreach (string at in Lists) try
            {
                using (var k = Registry.LocalMachine.OpenSubKey(at + @"\Tokens")) if (k != null) foreach (string n in k.GetSubKeyNames()) using (var v = k.OpenSubKey(n)) using (var a = v.OpenSubKey("Attributes"))
                {
                    string name = v.GetValue("") as string, lang = a == null ? "" : (a.GetValue("Language") as string ?? "").Split(';')[0]; if (string.IsNullOrEmpty(name) || Array.IndexOf(Want, lang.ToUpperInvariant()) < 0) continue;
                    if (name.Contains(" Desktop") && l.Exists(delegate (string x) { return name.Replace(" Desktop", "").StartsWith(x.Split('-')[0].Trim(), StringComparison.OrdinalIgnoreCase); })) continue; if (!l.Contains(name)) l.Add(name);
                }
            } catch { }
            return l;
        }
        // "Microsoft Zira - English (United States)": Zira.
        public static string Short(string n) { int i = n.IndexOf(" - ", StringComparison.Ordinal); if (i > 0) n = n.Substring(0, i); return n.StartsWith("Microsoft ", StringComparison.Ordinal) ? n.Substring(10) : n; }
        static object Call(object o, string name, BindingFlags how, params object[] a) { return o.GetType().InvokeMember(name, how, null, o, a, CultureInfo.InvariantCulture); }
        static object New(string id) { return Activator.CreateInstance(Type.GetTypeFromProgID(id, true)); }
        static bool Quiet { get { return Ui.Still || Environment.GetEnvironmentVariable("PS3_MUTE") != null; } }

        // side: -1 from the left, 1 from the right. One at a time; nothing where a voice can't be had.
        public static void Say(string s, string own, double loud, double side)
        {
            if (Quiet || Interlocked.CompareExchange(ref busy, 1, 0) != 0) return;
            var t = new Thread(delegate () { try { var pcm = Speak(s, own); if (pcm != null) Play(Radio(pcm, loud, side)); } catch { } finally { busy = 0; } }) { IsBackground = true }; t.SetApartmentState(ApartmentState.STA); t.Start();
        }
        public static void Note(double side, double loud) { if (Quiet || Interlocked.CompareExchange(ref busy, 1, 0) != 0) return; new Thread(delegate () { try { Play(Notes(side, loud)); } catch { } finally { busy = 0; } }) { IsBackground = true }.Start(); }
        static void Play(byte[] wav) { using (var m = new MemoryStream(wav)) using (var p = new System.Media.SoundPlayer(m)) p.PlaySync(); }
        public static short[] Speak(string s, string own)
        {
            object v = New("SAPI.SpVoice"), to = New("SAPI.SpMemoryStream"); const BindingFlags call = BindingFlags.InvokeMethod, get = BindingFlags.GetProperty, set = BindingFlags.SetProperty;
            Call(Call(to, "Format", get), "Type", set, 22);                                    // 22050 Hz, 16 bits, one channel
            bool got = false; for (int turn = own == "" ? 1 : 0; turn < 2 && !got; turn++) foreach (string at in Lists) { if (got) break; object cat = New("SAPI.SpObjectTokenCategory"); try { Call(cat, "SetId", call, @"HKEY_LOCAL_MACHINE\" + at, false); } catch { continue; }
                foreach (string lang in Want) { if (got) break; object all; try { all = Call(cat, "EnumerateTokens", call, "Language=" + lang, ""); } catch { continue; } int n = Convert.ToInt32(Call(all, "Count", get)); for (int i = 0; i < n && !got; i++) { object k = Call(all, "Item", call, i); if (turn == 0 && !((string)Call(k, "GetDescription", call, 0)).Contains(own)) continue; try { Call(v, "Voice", BindingFlags.PutRefDispProperty, k); got = true; } catch { } } } }
            Call(v, "AudioOutputStream", BindingFlags.PutRefDispProperty, to); Call(v, "Rate", set, 1); Call(v, "Volume", set, 100); Call(v, "Speak", call, s, 16);
            var b = Call(to, "GetData", call) as byte[]; if (b == null || b.Length < 200) return null; var o = new short[b.Length / 2]; Buffer.BlockCopy(b, 0, o, 0, o.Length * 2); return o;
        }
        class Two
        {
            readonly double b0, b1, b2, a1, a2; double x1, x2, y1, y2;
            public Two(double hz, bool high) { double w = 2 * Math.PI * hz / Rate, c = Math.Cos(w), al = Math.Sin(w) / 1.6, a0 = 1 + al, k = high ? 1 + c : 1 - c; b0 = b2 = 0.5 * k / a0; b1 = (high ? -k : k) / a0; a1 = -2 * c / a0; a2 = (1 - al) / a0; }
            public double Run(double x) { double y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2; x2 = x1; x1 = x; y2 = y1; y1 = y; return y; }
        }
        // The same steps as the game's radio(): a narrow band, evened out, a soft click before and after.
        public static byte[] Radio(short[] s, double loud, double side)
        {
            int from = 0, to = s.Length; while (from < to && Math.Abs((int)s[from]) < 200) from++; while (to > from && Math.Abs((int)s[to - 1]) < 200) to--;
            int edge = Rate / 25, n = to - from; var v = new double[n + 2 * edge]; double env = 0, sum = 0; Two a = new Two(330, true), b = new Two(330, true), c = new Two(3200, false), d = new Two(3200, false);
            for (int i = 0; i < v.Length; i++) { double x = i >= edge && i < edge + n ? s[from + i - edge] / 32768.0 : 0, y = d.Run(c.Run(b.Run(a.Run(x)))), m = Math.Abs(y); env += (m - env) * (m > env ? 0.02 : 0.0008); v[i] = y / (0.05 + env); sum += v[i] * v[i]; }
            double rms = n > 0 ? Math.Sqrt(sum / n) : 1, gain = rms > 1e-6 ? 0.16 / rms : 0, l = side > 0 ? 1 - 0.7 * side : 1, r = side < 0 ? 1 + 0.7 * side : 1; var hiss = new Random(1); var o = new short[2 * v.Length];
            for (int i = 0; i < v.Length; i++) { double end = i < edge ? 1 - (double)i / edge : i >= edge + n ? 1 - (double)(i - edge - n) / edge : 0, x = Math.Tanh(1.3 * gain * v[i]) / 1.3 + (hiss.NextDouble() * 2 - 1) * (0.0025 + 0.03 * end * end), g = 35200 * loud * x; o[2 * i] = Cut(g * l); o[2 * i + 1] = Cut(g * r); }
            return Wav(o);
        }
        static short Cut(double v) { return (short)(v > 32000 ? 32000 : v < -32000 ? -32000 : v); }
        // Two soft notes going up: a car beside you.
        public static byte[] Notes(double side, double loud)
        {
            var o = new short[2 * (Rate * 360 / 1000)]; double l = side > 0 ? 0.12 : 1, r = side < 0 ? 0.12 : 1;
            for (int k = 0; k < 2; k++) for (int i = 0, at = Rate * 95 * k / 1000, n = Rate * 260 / 1000; i < n; i++) { double hz = k == 0 ? 440 : 587.3, t = (double)i / Rate, e = (t < 0.004 ? t / 0.004 : 1) * (t > 0.22 ? (0.26 - t) / 0.04 : 1), v = e * loud * 11000 * (Math.Sin(2 * Math.PI * hz * t) * Math.Exp(-t / 0.075) + 0.16 * Math.Sin(8 * Math.PI * hz * t) * Math.Exp(-t / 0.018)); o[2 * (at + i)] = Cut(o[2 * (at + i)] + v * l); o[2 * (at + i) + 1] = Cut(o[2 * (at + i) + 1] + v * r); }
            return Wav(o);
        }
        static byte[] Wav(short[] s)
        {
            using (var m = new MemoryStream()) using (var w = new BinaryWriter(m)) { int n = s.Length * 2; w.Write(new[] { 'R', 'I', 'F', 'F' }); w.Write(36 + n); w.Write("WAVEfmt ".ToCharArray()); w.Write(16); w.Write((short)1); w.Write((short)2); w.Write(Rate); w.Write(Rate * 4); w.Write((short)4); w.Write((short)16); w.Write("data".ToCharArray()); w.Write(n); foreach (short x in s) w.Write(x); w.Flush(); return m.ToArray(); }
        }
    }
}
