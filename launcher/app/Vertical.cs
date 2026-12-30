// Mods > Highlights and Vertical video: the clips of the last races and the videos the player recorded, as pictures. A press plays one in the
// PC's own player; its menu makes a tall one of it for phones (vertical.py, beside the others in screenshots\vertical).
using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Runtime.InteropServices;
using System.Threading;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Input;
using System.Windows.Interop;
using System.Windows.Media;
using System.Windows.Media.Imaging;
using System.Windows.Threading;
using Path = System.IO.Path;

namespace Gt5Launcher
{
    // What Windows shows of a video in its own folders: a picture out of it. Null where it has none.
    static class VideoPicture
    {
        [StructLayout(LayoutKind.Sequential)] struct Wh { public int W, H; }
        [ComImport, Guid("bcc18b79-ba16-442f-80c4-8a59c30c463b"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
        interface IFactory { [PreserveSig] int GetImage(Wh size, int flags, out IntPtr bitmap); }
        [DllImport("shell32.dll", CharSet = CharSet.Unicode)] static extern int SHCreateItemFromParsingName(string path, IntPtr pbc, ref Guid riid, [MarshalAs(UnmanagedType.Interface)] out IFactory item);
        [DllImport("gdi32.dll")] static extern bool DeleteObject(IntPtr h);

        public static BitmapSource Of(string file, int w, int h)
        {
            IFactory f = null; IntPtr b = IntPtr.Zero;
            try
            {
                var id = new Guid("bcc18b79-ba16-442f-80c4-8a59c30c463b");
                if (SHCreateItemFromParsingName(file, IntPtr.Zero, ref id, out f) != 0 || f == null) return null;
                if (f.GetImage(new Wh { W = w, H = h }, 1 | 8, out b) != 0 || b == IntPtr.Zero) return null;      // a bigger one is fine; a picture only, no icon
                var s = Imaging.CreateBitmapSourceFromHBitmap(b, IntPtr.Zero, Int32Rect.Empty, BitmapSizeOptions.FromEmptyOptions()); s.Freeze(); return s;
            }
            catch { return null; }
            finally { if (b != IntPtr.Zero) DeleteObject(b); if (f != null) Marshal.ReleaseComObject(f); }
        }
    }

    static class VerticalVideo
    {
        const int Most = 60;
        class Video { public string File, Name, Made, Course = ""; public int Place; public DateTime At; }

        static string Dir(Hub A, string key, string own) { string d = A.S.Get(key).Trim(); return Path.Combine(A.P.Gt5, d == "" ? own : d); }
        // A clip's name ends with what it shows (gt5_highlights.cpp).
        static string NameOf(string file)
        {
            string k = Path.GetFileNameWithoutExtension(file); k = k.Substring(k.LastIndexOf('_') + 1);
            return Array.IndexOf(new[] { "overtake", "fight", "contact", "corner", "finish" }, k) >= 0 ? T.Get("vv." + k) : T.Get("vv.video");
        }
        static List<Video> All(Hub A)
        {
            var l = new List<Video>(); string shots = Dir(A, "GT5_SHOT_DIR", "screenshots"), films = Dir(A, "GT5_REC_DIR", Path.Combine("screenshots", "replays")), clips = Path.Combine(shots, "clips");
            Action<string> take = delegate (string dir)
            {
                try
                {
                    if (!Directory.Exists(dir)) return;
                    foreach (string f in Directory.GetFiles(dir, "*.mp4"))
                    {
                        var i = new FileInfo(f);
                        if (i.Length > 1000) l.Add(new Video { File = f, Name = NameOf(f), At = i.LastWriteTime, Made = Path.Combine(shots, "vertical", i.Name) });
                    }
                }
                catch { }
            };
            take(clips);
            try { if (Directory.Exists(films)) foreach (string d in Directory.GetDirectories(films)) take(d); } catch { }
            l.Sort(delegate (Video a, Video b) { int c = b.At.CompareTo(a.At); return c != 0 ? c : string.CompareOrdinal(b.File, a.File); });
            if (l.Count > Most) l.RemoveRange(Most, l.Count - Most);
            // The track and the player's place, as the game wrote them down.
            try
            {
                string f = Path.Combine(clips, "clips.txt");
                if (File.Exists(f))
                    foreach (string s in File.ReadAllLines(f))
                    {
                        var c = s.Split('\t'); var x = l.Find(delegate (Video v) { return Path.GetFileName(v.File) == c[0]; }); if (x == null) continue;
                        for (int i = 1; i < c.Length; i++)
                        {
                            if (c[i].StartsWith("course=", StringComparison.Ordinal)) x.Course = c[i].Substring(7);
                            else if (c[i].StartsWith("place=", StringComparison.Ordinal)) int.TryParse(c[i].Substring(6), out x.Place);
                        }
                    }
            }
            catch { }
            return l;
        }

        // A clip: its picture, what it shows, where and when.
        class Tile : Stop
        {
            const double Wide = 262, High = 147.4;
            readonly Border pic, back; readonly TextBlock under, day; readonly IconBtn dots; readonly Func<IList<Entry>> menu;
            public readonly Video V;
            public Tile(Video v, Func<IList<Entry>> menu)
            {
                V = v; this.menu = menu; Say = v.Name; Cursor = Cursors.Hand; Width = Wide + 3; CornerRadius = new CornerRadius(9); Margin = new Thickness(0, 0, 14, 14);
                pic = new Border { Height = High, CornerRadius = new CornerRadius(7.5, 7.5, 0, 0), Background = Ui.Hot };
                var play = new System.Windows.Shapes.Path { Data = Geometry.Parse("M0,0 L13,7.5 L0,15 Z"), Fill = Ui.Text, HorizontalAlignment = HorizontalAlignment.Center, VerticalAlignment = VerticalAlignment.Center, Margin = new Thickness(4, 0, 0, 0) };
                var g = new Grid(); g.Children.Add(pic);
                g.Children.Add(new Border { Width = 44, Height = 44, CornerRadius = new CornerRadius(22), Background = Ui.Glass, HorizontalAlignment = HorizontalAlignment.Center, VerticalAlignment = VerticalAlignment.Center, Child = play });
                if (File.Exists(v.Made)) Badge(g, "9:16", HorizontalAlignment.Right, VerticalAlignment.Top);
                if (v.Place > 0) Badge(g, "P" + v.Place.ToString(CultureInfo.InvariantCulture), HorizontalAlignment.Left, VerticalAlignment.Bottom);
                under = Ui.Label("", 12.5, Ui.Dim); under.Margin = new Thickness(0, 2, 0, 0);
                var words = new StackPanel { Margin = new Thickness(12, 9, 4, 11) }; words.Children.Add(Ui.Bold(v.Name, 14.5, Ui.Text)); words.Children.Add(under);
                day = Badge(g, SaveLook.When(v.At), HorizontalAlignment.Right, VerticalAlignment.Bottom);
                dots = new IconBtn(Ui.Dots, T.Get("more"), 34, Menu) { CanStop = false, Margin = new Thickness(0, 0, 6, 0) };
                var foot = new DockPanel(); DockPanel.SetDock(dots, Dock.Right); foot.Children.Add(dots); foot.Children.Add(words);
                var all = new StackPanel(); all.Children.Add(g); all.Children.Add(foot);
                back = new Border { CornerRadius = new CornerRadius(7.5), Background = Ui.Card, Child = all }; Child = back;
                Click += delegate { Hub.Open(v.File); };
                Where("");
            }
            static TextBlock Badge(Grid g, string text, HorizontalAlignment x, VerticalAlignment y)
            {
                var t = Ui.Bold(text, 12, Ui.Text); g.Children.Add(new Border { Height = 22, CornerRadius = new CornerRadius(5), Background = Ui.Shade, Padding = new Thickness(8, 0, 8, 1), Margin = new Thickness(8), HorizontalAlignment = x, VerticalAlignment = y, Child = t }); return t;
            }
            // The track below, the day on the picture; without a track the day is below.
            public void Where(string track) { ((Border)day.Parent).Visibility = track == "" ? Visibility.Collapsed : Visibility.Visible; under.Text = track == "" ? SaveLook.When(V.At) : track; }
            public void Take(BitmapSource p)
            {
                if (p == null) return;
                var b = new ImageBrush(p) { Stretch = Stretch.UniformToFill }; RenderOptions.SetBitmapScalingMode(b, BitmapScalingMode.HighQuality); pic.Background = b;
            }
            public void Menu()
            {
                var s = Ui.Above<Shell>(this); if (s == null) return;
                Rect r = Ui.Where(dots, s); s.OpenMenu(new Rect(r.Right - 220, r.Top, 220, r.Height), 220, menu());
            }
            protected override void Look() { base.Look(); if (back != null) back.Background = over || mark ? Ui.Hot : Ui.Card; }
            // The menu without a mouse: Delete, or the button that puts a setting back.
            public override bool On(NavKey k) { if (k != NavKey.Undo) return base.On(k); Menu(); return true; }
        }

        public static void Open(Shell s)
        {
            var A = s.A; bool open = true; Action read = null; Layer l = null; var row = Gallery.Row("GT5_HIGHLIGHTS"); bool can = row != null && A.Rows.There(row.When);
            var list = new WrapPanel { Margin = new Thickness(12, 0, 0, 0) }; var none = new Grid(); var body = new Grid(); body.Children.Add(new Scroll(list)); body.Children.Add(none);
            var top = new RowList { Margin = new Thickness(12, 0, 12, 16) };
            read = delegate
            {
                list.Children.Clear(); none.Children.Clear(); var all = All(A); var tiles = new List<Tile>();
                foreach (var x in all)
                {
                    var v = x; bool made = File.Exists(v.Made);
                    var t = new Tile(v, delegate
                    {
                        var m = new List<Entry>();
                        if (made) m.Add(new Entry(T.Get("cl.openv"), delegate { Hub.Open(v.Made); }));
                        m.Add(new Entry(T.Get(made ? "vv.again" : "cl.makev"), delegate { Ask(s, v); }));
                        m.Add(new Entry(T.Get("b.folder"), delegate { Files2.Show(made ? v.Made : v.File); }));
                        m.Add(new Entry(T.Get("b.delete"), delegate { s.Ask(string.Format(T.Get("vv.delete"), v.Name), null, T.Get("b.delete"), T.Get("b.cancel"), delegate { Delete(A, v); if (open) read(); }, null); }));
                        return m;
                    });
                    tiles.Add(t); list.Children.Add(t);
                }
                bool on = can && A.Rows.IsOn(row); top.Visibility = can && (on || all.Count > 0) ? Visibility.Visible : Visibility.Collapsed;
                if (all.Count == 0) none.Children.Add(new Nothing(T.Get(on ? "cl.none.on" : can ? "vv.none" : "cl.none.key"),
                    on || !can ? null : new Btn(T.Get("cl.turn"), Look2.Main, delegate { A.Rows.Turn(row, true, null); s.Close(l); Open(s); }), "empty"));
                s.Settle();
                Pictures(tiles, delegate { return open; });
                if (all.Exists(delegate (Video v) { return v.Course != ""; }))
                    A.Saves.Ask("ghosts.py", new[] { "courses" }, delegate (Answer a) { if (a.Ok && open) foreach (var t in tiles) t.Where(ModTools.Str(Js.Sub(a.R, t.V.Course), "name")); });
            };
            if (can) top.Add(T.Get("cl.after"), null, A.Rows.Make(row, delegate { if (list.Children.Count == 0) A.Later(delegate { if (open) read(); }); }));
            read();
            var d = new DockPanel(); DockPanel.SetDock(top, Dock.Top); d.Children.Add(top); d.Children.Add(body);
            l = s.Sheet2(T.Get("cl.title"), d, 912, 620, delegate { open = false; });
        }
        // One after the other on a thread of its own: Windows makes them the first time, which takes a moment each.
        static void Pictures(List<Tile> tiles, Func<bool> open)
        {
            if (Ui.Still) { foreach (var t in tiles) t.Take(VideoPicture.Of(t.V.File, 524, 295)); return; }
            if (tiles.Count == 0) return;
            var ui = tiles[0].Dispatcher;
            var th = new Thread(delegate ()
            {
                foreach (var t in tiles)
                {
                    if (!open()) return;
                    var x = t; var p = VideoPicture.Of(x.V.File, 524, 295);
                    if (p != null) ui.BeginInvoke(DispatcherPriority.Background, new Action(delegate { x.Take(p); }));
                }
            }) { IsBackground = true, Priority = ThreadPriority.BelowNormal };
            th.SetApartmentState(ApartmentState.STA); th.Start();
        }
        static void Delete(Hub A, Video v)
        {
            if (A.Look && !A.Writes) return;
            try { File.Delete(v.File); if (File.Exists(v.Made)) File.Delete(v.Made); } catch (Exception e) { A.Say(e.Message); }
        }
        // With position and times cut out of the display over the picture: on where GT5's own display is on and stands where GT5 has it.
        static void Ask(Shell s, Video v)
        {
            var A = s.A; string theme = A.S.Get("GT5_HUD_THEME"); Layer l = null;
            var hud = new OnOff(A.S.Get("GT5_HUD_LAYOUT") == "" && A.S.Get("GT5_HUD_HIDDEN") != "1" && (theme == "" || theme == "gt5" || theme == "clean"), T.Get("on"), T.Get("off"));
            var p = new RowList(); p.Add(T.Get("vv.hud"), null, hud);
            var go = new Btn(T.Get("b.make"), Look2.Main, delegate { if (A.Free()) Make(s, v, hud.S.Value); }) { HorizontalAlignment = HorizontalAlignment.Right, Margin = new Thickness(0, 22, 10, 0) };
            var all = new StackPanel(); all.Children.Add(p); all.Children.Add(go); l = s.Sheet2(T.Get("vv.title"), all, 620, -360, null);
        }
        static void Make(Shell s, Video v, bool hud)
        {
            var A = s.A;
            var j = new HelperJob { TitleKey = "vv.title", Script = A.Script("vertical.ps1"), Log = "vertical" };
            j.Args.AddRange(new[] { "-Video", v.File, "-Hud", hud ? "on" : "off", "-Out", v.Made });
            j.Ended = delegate (bool ok) { try { if (File.Exists(v.Made + ".part.mp4")) File.Delete(v.Made + ".part.mp4"); } catch { } if (ok) Files2.Show(v.Made); };
            s.CloseAll(); A.Run(j);
        }
    }
}
