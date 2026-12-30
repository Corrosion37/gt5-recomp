// The livery editor's first page: the liveries there are, on the car each belongs to, and the cars whose textures the game has saved: a click on
// one begins a livery for it. A livery is a folder in GT5\liveries; one that is not worn lies in GT5\liveries\off (GT5TexPack leaves that out).
using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Threading;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Media;
using System.Windows.Media.Imaging;

namespace Gt5Launcher
{
    class Liveries
    {
        class One { public string Name, Dir, Car = ""; public bool On; public List<string> Hashes = new List<string>(); public BitmapSource Pic; public Car C; }
        readonly Shell s; readonly Hub A; readonly StackPanel p = new StackPanel { Margin = new Thickness(4, 0, 12, 20) }; Layer l; bool closed; List<CarSheet> all; List<One> mine;
        Liveries(Shell s) { this.s = s; A = s.A; }
        public static void Open(Shell s) { new Liveries(s).Go(null, null); }

        // Which car a number in owners.txt or livery.json is: its model's (car/hq/<number>).
        public static Car Owner(Hub a, string number) { return string.IsNullOrEmpty(number) ? null : a.Cars.OfModel(number); }
        static string Root(Paths p) { return Path.Combine(p.Gt5, "liveries"); }
        static List<One> Read(Paths p)
        {
            var o = new List<One>();
            foreach (bool on in new[] { true, false })
            {
                string root = on ? Root(p) : Path.Combine(Root(p), "off");
                try
                {
                    if (Directory.Exists(root)) foreach (string d in Directory.GetDirectories(root))
                    {
                        string n = Path.GetFileName(d); if (n.StartsWith(".", StringComparison.Ordinal) || on && n.Equals("off", StringComparison.OrdinalIgnoreCase)) continue;
                        var x = new One { Name = n, Dir = d, On = on, Hashes = LivDoc.Of(d) }; try { x.Car = ModTools.Str(ModTools.Json(File.ReadAllText(Path.Combine(d, "livery.json"))), "car"); } catch { }
                        o.Add(x);
                    }
                }
                catch { }
            }
            o.Sort(delegate (One a, One b) { return string.Compare(a.Name, b.Name, StringComparison.CurrentCultureIgnoreCase); }); return o;
        }
        // The livery as it lies on its largest sheet, small. null: the game hasn't saved that texture here.
        static BitmapSource Look(One x, List<CarSheet> all)
        {
            CarSheet c = null; foreach (var y in all) if (x.Hashes.Contains(y.Hash) && (c == null || (long)y.W * y.H > (long)c.W * c.H)) c = y;
            if (c == null) return null; if (x.Car == "") x.Car = c.Car; try { var d = new LivDoc(x.Dir, c); d.Load(); return Look(d); } catch { return null; }
        }
        static BitmapSource Look(LivDoc d)
        {
            const int Most = 256; double k = Math.Min(1, (double)Most / Math.Max(d.Sheet.W, d.Sheet.H)); int w = Math.Max(1, (int)(d.Sheet.W * k)), h = Math.Max(1, (int)(d.Sheet.H * k)); var v = new DrawingVisual();
            using (var dc = v.RenderOpen()) { dc.DrawImage(d.Sheet.Small(), new Rect(0, 0, w, h)); dc.DrawImage(d.Render(w, h), new Rect(0, 0, w, h)); }
            var b = new RenderTargetBitmap(w, h, 96, 96, PixelFormats.Pbgra32); b.Render(v); b.Freeze(); return b;
        }

        // A livery on the car: any other one with the same textures comes off, else the first by name would be the one to be seen.
        // The names of those ("": none), or null when a folder could not be moved.
        public static string Wear(Paths p, string dir)
        {
            string root = Root(p), off = Path.Combine(root, "off"); var me = LivDoc.Of(dir); var names = new List<string>();
            try
            {
                foreach (var x in Read(p)) if (x.On && !Same(x.Dir, dir) && x.Hashes.Exists(me.Contains)) { Move(x.Dir, off); names.Add(x.Name); }
                if (Same(Path.GetDirectoryName(dir), off)) Move(dir, root); return string.Join(", ", names.ToArray());
            }
            catch { return null; }
        }
        public static string Done(string off) { return T.Get("le.done") + (off == "" ? "" : " " + string.Format(T.Get("le.cameoff"), off)); }
        static bool Same(string a, string b) { return string.Equals(Path.GetFullPath(a).TrimEnd('\\'), Path.GetFullPath(b).TrimEnd('\\'), StringComparison.OrdinalIgnoreCase); }
        static void Move(string dir, string to) { Directory.CreateDirectory(to); string n = Path.GetFileName(dir), d = Path.Combine(to, n); int k = 2; while (Directory.Exists(d)) d = Path.Combine(to, n + " " + k++); Directory.Move(dir, d); }

        // -- the page --
        void Go(List<CarSheet> sheets, List<One> made)
        {
            A.Cars.Want(); l = s.Sheet2(T.Get("mk.liveries"), new Scroll(p), 1048, 640, delegate { closed = true; });
            if (sheets != null) { all = sheets; mine = made; Fill(); return; }
            Again();
        }
        void Again()
        {
            var ui = SynchronizationContext.Current; string gt5 = A.P.Gt5; var paths = A.P;
            if (A.Look || ui == null) { all = CarSheet.All(gt5); mine = Read(paths); foreach (var x in mine) x.Pic = Look(x, all); Fill(); return; }
            var t = new Thread(delegate () { var a = CarSheet.All(gt5); var m = Read(paths); foreach (var x in m) x.Pic = Look(x, a); ui.Post(delegate { if (closed) return; all = a; mine = m; Fill(); }, null); }) { IsBackground = true };
            t.SetApartmentState(ApartmentState.STA); t.Start();
        }
        bool Collects { get { return A.S.Get("PS3_TEX_DUMP") == "1"; } }
        void Collect(bool on) { A.S.Set("PS3_TEX_DUMP", on ? "1" : ""); A.Save(); }

        void Fill()
        {
            int mark = Kept.Of(s, p); p.Children.Clear(); var seen = new List<string>(); var last = new Dictionary<string, DateTime>(); var many = new Dictionary<string, int>(); bool rest = false;
            foreach (var c in all)
            {
                if (Math.Max(c.W, c.H) < 128) continue; if (c.Car == "") { rest = true; continue; }
                if (!last.ContainsKey(c.Car)) { last[c.Car] = c.Time; many[c.Car] = 0; seen.Add(c.Car); } many[c.Car]++; if (c.Time > last[c.Car]) last[c.Car] = c.Time;
            }
            seen.Sort(delegate (string a, string b) { return last[b].CompareTo(last[a]); });
            if (mine.Count == 0 && seen.Count == 0 && !rest) { p.Children.Add(Steps(true)); s.Settle(); s.PutFirst(p); return; }
            var top = new DockPanel { Margin = new Thickness(0, 0, 0, 14), LastChildFill = false }; var more = new Btn(T.Get("le.more"), Look2.Plain, More); DockPanel.SetDock(more, Dock.Right); top.Children.Add(more);
            top.Children.Add(CarCard.Head(T.Get(mine.Count > 0 ? "le.yours" : "le.seen"))); p.Children.Add(top);
            if (mine.Count > 0)
            {
                var w = new WrapPanel(); foreach (var x in mine) w.Children.Add(Card(x)); p.Children.Add(w);
                if (seen.Count > 0 || rest) { var h = CarCard.Head(T.Get("le.seen")); h.Margin = new Thickness(0, 12, 0, 14); p.Children.Add(h); }
            }
            var cars = new WrapPanel(); p.Children.Add(cars); int n = 0;
            foreach (string id in seen)
            {
                if (++n > 60) break; string car = id; var c = Owner(A, id); cars.Children.Add(new CarCard(A.P, new CarGrid.Item { C = c, Name = c == null ? string.Format(T.Get("le.car"), last[id].ToString("g", CultureInfo.CurrentCulture)) : c.Full, Under = c == null ? "" : CarLook.Line(c) }, delegate { New(car); }));
            }
            if (rest) p.Children.Add(new Btn(T.Get("le.rest"), Look2.Text, delegate { New(""); }) { HorizontalAlignment = HorizontalAlignment.Left });
            s.Settle(); Kept.Back(s, p, mark);
        }
        void New(string car) { s.Close(l); new LiverySheets(s, null) { Only = car, From = pose }.Open(); }
        Func<List<CarSheet>> pose;                     // (the pictures of the windows)
        // How a car comes into the list. The first thing to press turns the collecting on; from then on it says what is left to do.
        FrameworkElement Steps(bool alone)
        {
            var q = new StackPanel { Width = 520, HorizontalAlignment = HorizontalAlignment.Center, Margin = new Thickness(0, alone ? 34 : 8, 0, 8) }; bool on = Collects;
            q.Children.Add(new LivShow { Width = 520, Height = 190 });
            for (int i = 1; i <= 3; i++)
            {
                var d = new DockPanel { Margin = new Thickness(0, i == 1 ? 24 : 12, 0, 0) }; bool done = i == 1 && on; var t0 = Ui.Bold(i.ToString(), 13, Ui.Text); t0.HorizontalAlignment = HorizontalAlignment.Center;
                var n = new Border { Width = 26, Height = 26, CornerRadius = new CornerRadius(13), Background = done ? Ui.Red : Ui.Card, Child = done ? (UIElement)Ui.Icon(Ui.Tick, Ui.Text, 1.8) : t0, Margin = new Thickness(0, 0, 14, 0) };
                DockPanel.SetDock(n, Dock.Left); d.Children.Add(n); var t = Ui.Label(T.Get("le.step" + i), 14.5, done ? Ui.Dim : Ui.Text); t.TextWrapping = TextWrapping.Wrap; d.Children.Add(t); q.Children.Add(d);
            }
            var b = new Btn(T.Get(on ? "le.stop" : "le.start"), on ? Look2.Plain : Look2.Main, null) { HorizontalAlignment = HorizontalAlignment.Left, Margin = new Thickness(40, 24, 0, 0) };
            b.Click += delegate { Collect(!on); if (alone) Fill(); else { s.Close(steps); More(); } }; q.Children.Add(b);
            if (!alone && all.Count > 0) q.Children.Add(new Btn(T.Get("le.program"), Look2.Text, delegate
            {
                string name = "Livery " + DateTime.Now.ToString("yyyy-MM-dd HHmm", CultureInfo.InvariantCulture); s.CloseAll();
                A.Mods.TexPack("m.livery", delegate (bool ok) { if (ok) A.OpenFolder(Path.Combine(Root(A.P), name)); }, "livery-new", "--name", name, "--minutes", "15");
            }) { HorizontalAlignment = HorizontalAlignment.Left, Margin = new Thickness(28, 6, 0, 0) });
            return q;
        }
        Layer steps;
        void More() { steps = s.Sheet2(T.Get("le.more"), Steps(false), 640, 520, null); }

        CarCard Card(One x)
        {
            x.C = Owner(A, x.Car); var c = new CarCard(A.P, new CarGrid.Item { C = x.C, Name = x.Name, Corner = x.On ? "" : T.Get("off"), Under = x.C == null ? "" : x.C.Full }, delegate { Edit(x); });
            if (x.Pic != null)
            {
                var g = (Grid)((StackPanel)c.Child).Children[0]; bool whole = x.C == null; double h = whole ? g.Height : 66;
                var i = new Border { Width = whole ? double.NaN : 66, Height = h, CornerRadius = new CornerRadius(whole ? 8 : 6), HorizontalAlignment = whole ? HorizontalAlignment.Stretch : HorizontalAlignment.Right, VerticalAlignment = VerticalAlignment.Bottom, Margin = new Thickness(whole ? 0 : 8), IsHitTestVisible = false,
                    BorderBrush = Ui.Text, BorderThickness = new Thickness(whole ? 0 : 1.5), Background = new ImageBrush(x.Pic) { Stretch = Stretch.UniformToFill } }; g.Children.Insert(1, i);
            }
            c.Opacity = x.On ? 1 : 0.6;
            c.Menu = delegate
            {
                var m = new List<Entry> { new Entry(T.Get("b.edit"), delegate { Edit(x); }) };
                if (x.On) m.Add(new Entry(T.Get("le.takeoff"), delegate { if (!A.Free()) return; Try(delegate { Move(x.Dir, Path.Combine(Root(A.P), "off")); }, delegate { Made(""); }); })); else m.Add(new Entry(T.Get("le.puton"), delegate { if (!A.Free()) return; string off = Wear(A.P, x.Dir); if (off == null) { A.Say(T.Get("e.oops")); Again(); } else Made(off); }));
                m.Add(new Entry(T.Get("b.share"), delegate { Share(x); })); m.Add(new Entry(T.Get("b.folder"), delegate { A.OpenFolder(x.Dir); })); m.Add(null);
                m.Add(new Entry(T.Get("b.remove"), delegate { s.Ask(string.Format(T.Get("sure.remove"), x.Name), null, T.Get("b.remove"), T.Get("b.cancel"), delegate { if (!A.Free()) return; Try(delegate { string bin = Path.Combine(A.P.Gt5, "scratch", "livery_" + DateTime.Now.Ticks); Directory.CreateDirectory(Path.GetDirectoryName(bin)); Directory.Move(x.Dir, bin); try { Directory.Delete(bin, true); } catch { } }, delegate { if (x.On) Made(""); else Again(); }); }, null); }));
                return m;
            };
            return c;
        }
        void Try(Action a, Action then) { if (A.Look) return; try { a(); } catch (Exception e) { ProblemReport.Log(A.P, "livery: " + e.Message); A.Say(T.Get("e.oops")); return; } then(); }
        void Edit(One x) { s.Close(l); new LiverySheets(s, x.Dir) { From = pose }.Open(); }
        // Into the game, or out of it.
        void Made(string off) { if (A.Look) return; s.CloseAll(); A.Mods.TexPack("m.livery", delegate (bool ok) { if (ok) A.Say(Done(off)); }, "livery-make"); }
        void Share(One x)
        {
            if (!x.On) { A.Say(T.Get("le.first")); return; }        // (the tool looks for it among the worn ones)
            string z = Files2.Save("Zip|*.zip", x.Name + ".zip"); if (z == null) return; s.CloseAll(); A.Mods.TexPack("m.livery", delegate (bool ok) { if (ok) Files2.Show(z); }, "livery-zip", "--name", x.Name, "--out", z);
        }

        // For the pictures of the windows: made-up sheets of real cars.
        public static void Show(Shell s, Action<string> shot, Func<int, int, string, int, CarSheet> sheet)
        {
            var A = s.A; var none = new Liveries(s); none.Go(new List<CarSheet>(), new List<One>()); shot("livery_none"); s.CloseAll();
            var cars = new List<Car>(); foreach (string k in new[] { "r34_gtr_v2_nur_02_std", "_500_f_68", "beat_91", "supra_rz_97", "impreza_22b_98", "f40_92", "mini_cooper_s_07" }) { var c = A.Cars.Of(k); if (c != null && c.Model != "") cars.Add(c); } if (cars.Count == 0) return;
            var sheets = new List<CarSheet>(); foreach (var c in cars) { sheets.Add(sheet(1024, 1024, c.Model, 0x9FB3C8)); sheets.Add(sheet(512, 256, c.Model, 0x8C9099)); var i = sheet(256, 256, c.Model, 0x565B66); i.Part = "interior"; sheets.Add(i); }
            var of = new List<One>(); int n = 0; foreach (string name in new[] { "Night run", "Rallye 77", "Little racer" }) { if (n >= cars.Count) break; var d = new LivDoc(null, sheets[n * 3]); d.Ready(LivDesign.All[n * 2], LivDesign.Pairs[n], (n * 13 + 7).ToString()); of.Add(new One { Name = name, Dir = "", Car = cars[n].Model, On = n != 2, Pic = Look(d) }); n++; }
            var w = new Liveries(s) { pose = delegate { return sheets; } }; w.Go(sheets, of); shot("livery"); if (cars.Count > 1) { w.New(cars[1].Model); shot("livery_which"); var one = Shots.Find<Stop>(s.Over, 0); } s.CloseAll();
            var doc = new LivDoc(null, sheets[0]); var e = new LiveryEditor(s, doc, null); e.Show(); shot("livery_new"); doc.Ready("flames", LivDesign.Pairs[0], "27"); e.Board.Choose(doc.Pieces[0]); e.Fill(); shot("livery_design"); s.CloseAll();
        }
    }

    // A strip of designs, for the page that has no car yet.
    class LivShow : FrameworkElement
    {
        protected override void OnRender(DrawingContext dc)
        {
            const int Many = 4; double w = (Width - 12 * (Many - 1)) / Many;
            for (int i = 0; i < Many; i++)
            {
                var r = new Rect(i * (w + 12), 0, w, Height); int[] c = LivDesign.Pairs[new[] { 3, 1, 0, 5 }[i]]; dc.PushClip(new RectangleGeometry(r, 8, 8)); dc.DrawRectangle(new SolidColorBrush(Ui.Rgb(new[] { 0x2A2F39, 0x323845, 0x20242C, 0x2A2F39 }[i])), null, r);
                new LivPiece { Kind = "design", What = new[] { "zigzag", "twin", "flames", "shards" }[i], X = r.X + w / 2, Y = Height / 2, W = Height, H = w, Turn = 90, Colour = Ui.Rgb(c[0]), Second = Ui.Rgb(c[1]) }.Draw(dc, null);
                new LivPiece { Kind = "number", What = "disc", Text = new[] { "7", "23", "46", "90" }[i], X = r.X + w / 2, Y = Height / 2, W = 62, H = 62, Second = Ui.Rgb(0x111318) }.Draw(dc, null); dc.Pop();
            }
        }
    }
}
