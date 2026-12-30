// The player's own pictures in place of the game's: what the game saved of itself while it ran (textures\\dump) as small pictures, the last
// seen first; one is picked, then the picture for it, and both are shown. The file is made by TexturePicture (ModPacks.cs).
using System;
using System.Collections.Generic;
using System.IO;
using System.Text.RegularExpressions;
using System.Threading;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Input;
using System.Windows.Media;
using System.Windows.Media.Imaging;
using System.Windows.Threading;

namespace Gt5Launcher
{
    static class OwnPictures
    {
        const string Pictures = "*.png;*.jpg;*.jpeg;*.bmp;*.gif;*.tif;*.tiff";
        public static bool Test;       // for the launcher's own pictures: some are saved
        static string Dir(Hub A) { return Path.Combine(A.P.Gt5, "textures", "replace", TexturePicture.Pack); }
        static string Dump(Hub A) { return Path.Combine(A.P.Gt5, "textures", "dump"); }

        public static void Open(Shell s)
        {
            var A = s.A; var all = new StackPanel { Margin = new Thickness(0, 0, 12, 0) }; bool open = true; Action fill = null; int turn = 0, kind = 0;
            var mine = new StackPanel(); var pick = new StackPanel(); all.Children.Add(mine); all.Children.Add(pick);
            // Which of the game's own: all, the menus' (the 32-bit ones, saved as PNG), the others.
            var which = new Segments(new[] { T.Get("hdp.only.all"), T.Get("op.menus"), T.Get("op.world") }, 0) { HorizontalAlignment = HorizontalAlignment.Right };
            var grid = new WrapPanel { Margin = new Thickness(-3, 0, -8, 0) }; var more = new Btn(T.Get("op.more"), Look2.Text, null) { Height = 36, HorizontalAlignment = HorizontalAlignment.Center, Margin = new Thickness(0, 6, 0, 0), Visibility = Visibility.Collapsed };
            Queue<FileInfo> left = null;
            Action<FileInfo> take = null, show = null;
            Action<int> next = delegate (int many)
            {
                int now = turn; var ui = Dispatcher.CurrentDispatcher; var q = left; more.Visibility = Visibility.Collapsed;
                Action work = delegate
                {
                    int got = 0; while (q.Count > 0 && got < many && open && now == turn)
                    {
                        var f = q.Dequeue(); BitmapSource b = null; try { b = Texture.Small(f.FullName, 150); } catch { } if (b == null) continue; got++;
                        ui.BeginInvoke(new Action(delegate { if (now == turn) grid.Children.Add(Tile(b, 134, 92, delegate { take(f); }, delegate (string pic) { Made(s, f, pic, fill, show); })); }));
                    }
                    ui.BeginInvoke(new Action(delegate { if (now != turn) return; more.Visibility = q.Count > 0 ? Visibility.Visible : Visibility.Collapsed; s.Settle(); }));
                };
                if (A.Look) work(); else ThreadPool.QueueUserWorkItem(delegate { work(); });
            };
            more.Click += delegate { next(60); };
            Action list = delegate
            {
                turn++; grid.Children.Clear(); more.Visibility = Visibility.Collapsed; if (Test) { for (int i = 0; i < 18; i++) grid.Children.Add(Tile(Scene.Near("road", 20 + 47 * i, 120 + 37 * (i % 5), 90 + 20 * (i % 4), 150), 134, 92, delegate { }, null)); return; }
                var l = new List<FileInfo>();
                try
                {
                    foreach (var f in new DirectoryInfo(Dump(A)).GetFiles())
                    {
                        string hash; int w, h; bool rect; if (!TexturePicture.Parse(f.Name, out hash, out w, out h, out rect) || Math.Max(w, h) < 64 || Math.Min(w, h) < 24) continue;
                        bool png = f.Extension.Equals(".png", StringComparison.OrdinalIgnoreCase); if (!png && !f.Extension.Equals(".dds", StringComparison.OrdinalIgnoreCase) || kind == 1 && !png || kind == 2 && png) continue; l.Add(f);
                    }
                }
                catch { }
                l.Sort(delegate (FileInfo a, FileInfo b) { return b.LastWriteTimeUtc.CompareTo(a.LastWriteTimeUtc); }); left = new Queue<FileInfo>(l); next(60);
            };
            which.Changed += delegate (int i) { kind = i; list(); };
            take = delegate (FileInfo f) { if (A.Look) return; string pic = Files2.One(T.Get("op.picture") + "|" + Pictures); if (pic != null) Made(s, f, pic, fill, show); };
            show = delegate (FileInfo f) { Look(s, f, fill, show); };
            fill = delegate
            {
                if (!open) return; mine.Children.Clear(); pick.Children.Clear(); var files = new List<FileInfo>();
                try { if (Directory.Exists(Dir(A))) files.AddRange(new DirectoryInfo(Dir(A)).GetFiles("*_mine.png")); } catch { }
                files.Sort(delegate (FileInfo a, FileInfo b) { return b.LastWriteTimeUtc.CompareTo(a.LastWriteTimeUtc); });
                if (files.Count > 0 || Test)
                {
                    mine.Children.Add(Head(T.Get("op.yours"), null)); var g = new WrapPanel { Margin = new Thickness(-3, 0, -8, 14) }; mine.Children.Add(g);
                    foreach (var x in files) { var f = x; BitmapSource b = null; try { b = Texture.Small(f.FullName, 220); } catch { } if (b != null) g.Children.Add(Tile(b, 200, 118, delegate { show(f); }, delegate (string pic) { Made(s, f, pic, fill, show); })); }
                    if (Test) foreach (string k in new[] { "", "wet" }) g.Children.Add(Tile(Scene.Of(k), 200, 118, delegate { }, null));
                }
                bool any = Test; try { any |= Directory.Exists(Dump(A)) && Directory.GetFiles(Dump(A), "*_*x*_*").Length > 0; } catch { }
                if (any) { pick.Children.Add(Head(T.Get("op.pick"), which)); pick.Children.Add(grid); pick.Children.Add(more); list(); }
                else
                {
                    // Nothing saved yet: how it goes.
                    var v = new StackPanel { Width = 420, HorizontalAlignment = HorizontalAlignment.Center, Margin = new Thickness(0, 40, 0, 0) }; pick.Children.Add(v);
                    v.Children.Add(LiveMore.Step(1, new Flip(T.Get("hd.collect"), delegate (bool on) { A.S.Set("PS3_TEX_DUMP", on ? "1" : ""); A.Save(); }) { On1 = A.S.Get("PS3_TEX_DUMP") == "1" }, "", true));
                    v.Children.Add(LiveMore.Step(2, Word("op.look"), "", false)); v.Children.Add(LiveMore.Step(3, Word("op.back"), "", false));
                }
                s.Settle();
            };
            fill(); s.Sheet2(T.Get("mk.pictures"), new Scroll(all), 860, 560, delegate { open = false; turn++; });
        }
        static TextBlock Word(string key) { var t = Ui.Label(T.Get(key), 14, Ui.Text); t.Margin = new Thickness(4, 8, 0, 8); t.TextWrapping = TextWrapping.Wrap; t.TextTrimming = TextTrimming.None; return t; }
        static FrameworkElement Head(string s, FrameworkElement right)
        {
            var g = new Grid { MinHeight = 38, Margin = new Thickness(0, 0, 0, 8) }; var t = Ui.Bold(s, 15, Ui.Text); t.VerticalAlignment = VerticalAlignment.Center; g.Children.Add(t);
            if (right != null) { var was = right.Parent as Grid; if (was != null) was.Children.Remove(right); g.Children.Add(right); } return g;
        }
        // drop: a picture let go over it.
        static FrameworkElement Tile(BitmapSource b, double w, double h, Action click, Action<string> drop)
        {
            var i = new Image { Source = b, Stretch = Stretch.UniformToFill, HorizontalAlignment = HorizontalAlignment.Center, VerticalAlignment = VerticalAlignment.Center }; RenderOptions.SetBitmapScalingMode(i, BitmapScalingMode.HighQuality);
            var frame = new Border { BorderThickness = new Thickness(2), BorderBrush = Ui.None, CornerRadius = new CornerRadius(5), Child = new Border { Background = Ui.Hot, Child = i, ClipToBounds = true } };
            var s = new Stop { Width = w, Height = h, Margin = new Thickness(3), CornerRadius = new CornerRadius(6), Cursor = Cursors.Hand, Child = frame, Say = T.Get("op.texture") }; s.Click += click;
            s.MouseEnter += delegate { frame.BorderBrush = Ui.Text; }; s.MouseLeave += delegate { frame.BorderBrush = Ui.None; };
            if (drop != null)
            {
                s.AllowDrop = true; DragEventHandler over = delegate (object o, DragEventArgs e) { bool ok = e.Data.GetDataPresent(DataFormats.FileDrop); e.Effects = ok ? DragDropEffects.Copy : DragDropEffects.None; frame.BorderBrush = ok ? Ui.Red : Ui.None; e.Handled = true; };
                s.DragEnter += over; s.DragOver += over; s.DragLeave += delegate { frame.BorderBrush = Ui.None; };
                s.Drop += delegate (object o, DragEventArgs e) { frame.BorderBrush = Ui.None; var f = e.Data.GetData(DataFormats.FileDrop) as string[]; e.Handled = true; if (f != null && f.Length > 0 && (";" + Pictures + ";").Contains(";*" + Path.GetExtension(f[0]).ToLowerInvariant() + ";")) drop(f[0]); };
            }
            return s;
        }
        static void Made(Shell s, FileInfo tex, string pic, Action fill, Action<FileInfo> show)
        {
            var A = s.A; string err, at; if (A.Look && !A.Writes) return; var from = Texture.Saved(Dump(A), tex.Name) ?? tex.FullName;
            if ((at = TexturePicture.Make(from, pic, Dir(A), out err)) == null) { ProblemReport.Log(A.P, "own picture: " + err); A.Say(T.Get(err == "name" ? "op.notsaved" : "op.not")); return; }
            A.Mods.Touch(); fill(); show(new FileInfo(at));
        }
        // The game's and the player's, one over the other.
        static void Look(Shell s, FileInfo f, Action fill, Action<FileInfo> show)
        {
            var A = s.A; Layer l = null; var v = new StackPanel(); var split = new Split { Width = 560, HorizontalAlignment = HorizontalAlignment.Center }; string saved = Texture.Saved(Dump(A), f.Name);
            Action look = delegate
            {
                BitmapSource now = null, was = null; try { now = Texture.Whole(f.FullName); if (saved != null) was = Texture.Whole(saved); } catch { } if (now == null) return;
                split.After = now; split.Before = was ?? now; double k = Math.Min(560.0 / now.PixelWidth, 330.0 / now.PixelHeight); split.Width = now.PixelWidth * k; split.Height = now.PixelHeight * k;
            };
            look(); v.Children.Add(split); var t = Ui.Label(T.Get("le.done"), 13, Ui.Dim); t.HorizontalAlignment = HorizontalAlignment.Center; t.Margin = new Thickness(0, 14, 0, 0); v.Children.Add(t);
            var b = new StackPanel { Orientation = Orientation.Horizontal, HorizontalAlignment = HorizontalAlignment.Center, Margin = new Thickness(0, 16, 0, 0) };
            Action<string, Look2, Action> add = delegate (string key, Look2 k, Action a) { b.Children.Add(new Btn(T.Get(key), k, a) { Height = 38, Margin = new Thickness(5, 0, 5, 0) }); };
            add("b.remove", Look2.Text, delegate
            {
                Action go = delegate { if (!A.Look || A.Writes) try { File.Delete(f.FullName); } catch { A.Say(T.Get("e.oops")); return; } A.Mods.Touch(); s.Close(l); fill(); };
                if (A.Look) go(); else s.Ask(string.Format(T.Get("sure.remove"), Path.GetFileNameWithoutExtension(f.Name)), null, T.Get("b.remove"), T.Get("b.cancel"), go, null);
            });
            add("op.flip", Look2.Plain, delegate { if (A.Look && !A.Writes) return; try { TexturePicture.Flip(f.FullName); look(); fill(); } catch { A.Say(T.Get("op.not")); } });
            add("op.other", Look2.Plain, delegate { if (A.Look) return; string pic = Files2.One(T.Get("op.picture") + "|" + Pictures); if (pic == null) return; s.Close(l); Made(s, f, pic, fill, show); });
            v.Children.Add(b); l = s.Sheet2(T.Get("mk.pictures"), v, 660, 500, null);
        }
    }

    // A texture the game saved, as a picture: PNG, or DDS with DXT1, 3 or 5.
    static class Texture
    {
        // The game's own for a file named by the same hash.
        public static string Saved(string dump, string name)
        {
            var m = Regex.Match(name, "^([0-9A-Fa-f]{16})_"); if (!m.Success) return null;
            try { foreach (string f in Directory.GetFiles(dump, m.Groups[1].Value + "_*")) { string h; int w, y; bool r; if (TexturePicture.Parse(Path.GetFileName(f), out h, out w, out y, out r)) return f; } } catch { } return null;
        }
        public static BitmapSource Whole(string f) { int w, h; var b = f.EndsWith(".dds", StringComparison.OrdinalIgnoreCase) ? Dds(File.ReadAllBytes(f), 1, out w, out h) : null; return b ?? Png(f, 0); }
        // At most about that wide; null for one there is nothing to see on (a plain one, a normal map, a mask).
        public static BitmapSource Small(string f, int side)
        {
            BitmapSource b; bool own = f.EndsWith("_mine.png", StringComparison.OrdinalIgnoreCase);
            if (f.EndsWith(".dds", StringComparison.OrdinalIgnoreCase)) { int w, h; var all = File.ReadAllBytes(f); b = Dds(all, BitConverter.ToInt32(all, 16) >= 256 ? 4 : 1, out w, out h); } else b = Png(f, side);
            if (b == null || own) return b;
            var s = new FormatConvertedBitmap(b, PixelFormats.Bgra32, null, 0); int W = s.PixelWidth, H = s.PixelHeight; var p = new byte[W * H * 4]; s.CopyPixels(p, W * 4, 0);
            var lo = new int[] { 255, 255, 255 }; var hi = new int[3]; var sum = new double[3]; int n = 0;
            for (int i = 0; i < W * H; i += 3) { if (p[i * 4 + 3] < 40) continue; n++; for (int c = 0; c < 3; c++) { int v = p[i * 4 + c]; sum[c] += v; if (v < lo[c]) lo[c] = v; if (v > hi[c]) hi[c] = v; } }
            if (n < W * H / 60) return null; int moves = 0; for (int c = 0; c < 3; c++) if (hi[c] - lo[c] > 14) moves++;
            if (moves < 2) return null; if (sum[0] / n > 190 && Math.Abs(sum[1] / n - 128) < 30 && Math.Abs(sum[2] / n - 128) < 30) return null; return b;
        }
        static BitmapSource Png(string f, int wide)
        {
            var b = new BitmapImage(); b.BeginInit(); b.CacheOption = BitmapCacheOption.OnLoad; b.CreateOptions = BitmapCreateOptions.IgnoreColorProfile | BitmapCreateOptions.IgnoreImageCache; b.StreamSource = new MemoryStream(File.ReadAllBytes(f)); if (wide > 0) b.DecodePixelWidth = wide; b.EndInit(); b.Freeze(); return b;
        }
        // step 1: every point; step 4: one for each block of 4 x 4 (its mean).
        static BitmapSource Dds(byte[] b, int step, out int w, out int h)
        {
            w = h = 0; if (b.Length < 128 || b[0] != 'D' || b[1] != 'D' || b[2] != 'S') return null; h = BitConverter.ToInt32(b, 12); w = BitConverter.ToInt32(b, 16); int kind = b[87] - '0'; if (b[84] != 'D' || kind != 1 && kind != 3 && kind != 5 || w < 4 || h < 4 || w > 8192 || h > 8192) return null;
            int size = kind == 1 ? 8 : 16, bw = (w + 3) / 4, bh = (h + 3) / 4, W = step == 4 ? bw : w, H = step == 4 ? bh : h; if (b.Length < 128 + (long)bw * bh * size) return null; var o = new byte[W * H * 4]; var c = new int[4, 3];
            for (int y = 0; y < bh; y++)
                for (int x = 0; x < bw; x++)
                {
                    int at = 128 + (y * bw + x) * size + size - 8, c0 = b[at] | b[at + 1] << 8, c1 = b[at + 2] | b[at + 3] << 8; uint bits = BitConverter.ToUInt32(b, at + 4);
                    for (int k = 0; k < 2; k++) { int v = k == 0 ? c0 : c1; c[k, 0] = (v & 31) * 255 / 31; c[k, 1] = (v >> 5 & 63) * 255 / 63; c[k, 2] = (v >> 11) * 255 / 31; }
                    bool three = kind == 1 && c0 <= c1; for (int k = 0; k < 3; k++) { c[2, k] = three ? (c[0, k] + c[1, k]) / 2 : (2 * c[0, k] + c[1, k]) / 3; c[3, k] = three ? 0 : (c[0, k] + 2 * c[1, k]) / 3; }
                    if (step == 4) { int r = 0, g = 0, d = 0; for (int i = 0; i < 16; i++) { int e = (int)(bits >> 2 * i & 3); d += c[e, 0]; g += c[e, 1]; r += c[e, 2]; } int q = (y * W + x) * 4; o[q] = (byte)(d / 16); o[q + 1] = (byte)(g / 16); o[q + 2] = (byte)(r / 16); }
                    else for (int i = 0; i < 16; i++) { int px = x * 4 + (i & 3), py = y * 4 + (i >> 2); if (px >= w || py >= h) continue; int e = (int)(bits >> 2 * i & 3), q = (py * W + px) * 4; o[q] = (byte)c[e, 0]; o[q + 1] = (byte)c[e, 1]; o[q + 2] = (byte)c[e, 2]; }
                }
            return Scene.Picture(o, W, H);
        }
    }
}
