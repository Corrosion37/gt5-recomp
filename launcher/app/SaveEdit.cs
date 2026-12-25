// The window "Edit save": its parts at the left, each read from the save when it opens. What is only a number or a name (credits, licences,
// drivers) is written together when the part is left; everything else at once. Each writing makes one backup.
using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Input;
using System.Windows.Media;
using System.Windows.Media.Imaging;
using System.Windows.Shapes;

namespace Gt5Launcher
{
    class SaveEdit
    {
        public readonly Shell S; public readonly Side Side; public bool IsOpen = true;
        readonly Dictionary<string, SavePart> parts = new Dictionary<string, SavePart>(); SavePart now;
        public SavePart Now { get { return now; } }

        public static SaveEdit Open(Shell s, string part) { return new SaveEdit(s, part ?? "money"); }
        SaveEdit(Shell s, string part)
        {
            S = s; Side = new Side(196, new Thickness(-14, 0, 28, 0), new Thickness(0, -4, 0, 0));
            Add("money", new MoneyPart()); Add("cars", new CarsPart()); Add("licences", new LicencePart()); Add("drivers", new DriverPart()); Add("trophies", new TrophyPart());
            Add("laps", new LapsPart()); Add("ghosts", new GhostsPart()); Add("pictures", new PicturesPart());
            Side.Whole = delegate (string id) { Leave(); now = parts[id]; return now.Open(); };
            var box = new Grid(); box.Children.Add(Side);
            s.Sheet2(T.Get("sv.edit"), box, 1048, 640, delegate { Leave(); IsOpen = false; }).Back = delegate { return now != null && now.Back(); };
            Side.Open(part); s.Put(Side.Tab, s.ByKeys);
        }
        void Add(string id, SavePart p) { p.W = this; parts[id] = p; Side.Part(id, T.Get("sv.p." + id)); }
        void Leave() { if (now == null) return; var p = now; now = null; p.Leave(); }
    }

    abstract class SavePart
    {
        public SaveEdit W;
        public Shell S { get { return W.S; } }
        public Hub A { get { return W.S.A; } }
        protected readonly Grid Place = new Grid(); int turn;
        public FrameworkElement Open() { var old = Place.Parent as Panel; if (old != null) old.Children.Remove(Place); Put(new Nothing("...", null)); Read(); return Place; }
        protected bool Here { get { return W.IsOpen && W.Now == this; } }
        // Reads what it shows and shows it.
        protected abstract void Read();
        public virtual void Leave() { }
        public virtual bool Back() { return false; }                    // the part's own way back, before the window closes
        protected void Put(FrameworkElement e) { Place.Children.Clear(); Place.Children.Add(e); S.Settle(); }
        protected void Ask(string script, string[] args, Action<Answer> got) { Ask(script, args, got, null); }
        protected void Ask(string script, string[] args, Action<Answer> got, Action<Answer> not)
        {
            int mine = ++turn;
            A.Saves.Ask(script, args, delegate (Answer a)
            {
                if (mine != turn || !Here) return;
                if (a.Ok) got(a); else if (not != null) not(a); else Put(new Nothing(a.Why == "look" ? "" : SaveWork.Line(a), null));
            });
        }
        // Writes, and shows the part again as it is then.
        protected void Change(string script, IList<string> args, Action<Answer> ok) { A.Saves.Change(script, args, delegate (Answer a) { if (ok != null) ok(a); if (Here) Read(); }, delegate { if (Here) Read(); }); }
        // A change that is written later: said at once when it can't be.
        protected bool May() { if (A.Look || A.Free()) return true; Read(); return false; }
        protected static string Text(Dictionary<string, object> d, string k) { return ModTools.Str(d, k); }
    }

    // Credits, levels.
    class MoneyPart : SavePart
    {
        const int Most = 20000000;
        static readonly string[] Keys = { "credits", "aspec_level", "bspec_level" };
        readonly int[] was = new int[3], now = new int[3]; bool there;
        protected override void Read()
        {
            there = false;
            Ask("save_edit.py", new[] { "show" }, delegate (Answer a)
            {
                for (int i = 0; i < 3; i++) was[i] = now[i] = Js.Int(a.R, Keys[i], 0);
                there = true; Show();
            });
        }
        void Show()
        {
            var p = new RowList();
            p.Add(T.Get("sv.credits"), null, RowList.Typed(now[0].ToString("N0", CultureInfo.CurrentCulture), "", 14, delegate (string s)
            {
                string d = ""; foreach (char c in s) if (char.IsDigit(c)) d += c;
                long v; if (!May() || d == "" || !long.TryParse(d, out v)) return false;
                now[0] = (int)Math.Min(Most, v); A.Later(Show); return true;
            }));
            for (int i = 1; i < 3; i++)
            {
                int k = i; var sl = new Slide(0, 40, 1, now[i], delegate (double v) { return v.ToString("0", CultureInfo.CurrentCulture); });
                sl.Changed += delegate (double v) { if (May()) now[k] = (int)v; };
                p.Add(T.Get(i == 1 ? "sv.aspec" : "sv.bspec"), null, sl);
            }
            Put(new Scroll(p));
        }
        public override void Leave()
        {
            if (!there) return;
            var l = new List<string> { "set" }; string[] names = { "--credits", "--aspec-level", "--bspec-level" };
            for (int i = 0; i < 3; i++) if (now[i] != was[i]) { l.Add(names[i]); l.Add(now[i].ToString(CultureInfo.InvariantCulture)); }
            there = false;
            if (l.Count > 1) A.Saves.Change("save_edit.py", l, null, null);
        }
    }

    // The licence tests: ten medals a licence.
    class LicencePart : SavePart
    {
        public static readonly string[] Results = { "none", "bronze", "silver", "gold" };
        readonly Dictionary<string, int[]> was = new Dictionary<string, int[]>(), now = new Dictionary<string, int[]>();
        protected override void Read()
        {
            was.Clear(); now.Clear();
            Ask("save_edit.py", new[] { "licences" }, delegate (Answer a)
            {
                foreach (var l in ModTools.Rows(a.R, "licences"))
                {
                    var r = new int[10];
                    foreach (var t in ModTools.Rows(l, "tests")) { int n = Js.Int(t, "n", 0); if (n >= 1 && n <= 10) r[n - 1] = Math.Max(0, Array.IndexOf(Results, Text(t, "result"))); }
                    was[Text(l, "name")] = r; now[Text(l, "name")] = (int[])r.Clone();
                }
                Show();
            });
        }
        void Show()
        {
            var p = new RowList();
            foreach (var k in now)
            {
                var m = new Medals(k.Value, May); string name = k.Key;
                var all = new List<Entry>();
                for (int i = 3; i >= 0; i--) { int r = i; all.Add(new Entry(T.Get("sv.all." + Results[i]), delegate { if (!May()) return; m.All(r); })); }
                p.Add(string.Format(T.Get("sv.licence"), name), null, new WithMenu(m, delegate { return all; }));
            }
            Put(new Scroll(p));
        }
        public override void Leave()
        {
            var l = new List<string> { "set-licences" };
            foreach (var k in now) for (int i = 0; i < 10; i++) if (k.Value[i] != was[k.Key][i]) { l.Add("--set"); l.Add(k.Key + "-" + (i + 1) + "=" + Results[k.Value[i]]); }
            was.Clear(); now.Clear();
            if (l.Count > 1) A.Saves.Change("save_edit.py", l, null, null);
        }
    }
    // Ten medals beside each other: a press makes one the next better one, after gold none.
    class Medals : Value
    {
        public static readonly Brush[] Colours = { Ui.Off, Brush1(176, 110, 62), Brush1(184, 190, 198), Brush1(226, 178, 62) };
        static Brush Brush1(byte r, byte g, byte b) { var x = new SolidColorBrush(Color.FromRgb(r, g, b)); x.Freeze(); return x; }
        readonly int[] v; readonly Func<bool> may; readonly List<Border> rings = new List<Border>(); int at; bool on;
        public Medals(int[] v, Func<bool> may)
        {
            this.v = v; this.may = may;
            var p = new StackPanel { Orientation = Orientation.Horizontal };
            for (int i = 0; i < v.Length; i++)
            {
                int k = i;
                var b = new Border { Width = 34, Height = 34, CornerRadius = new CornerRadius(17), BorderThickness = new Thickness(1.5), BorderBrush = Ui.None, Background = Ui.None, Cursor = Cursors.Hand, Margin = new Thickness(1, 0, 1, 0), Child = new Ellipse { Width = 20, Height = 20 } };
                b.MouseLeftButtonUp += delegate (object s, MouseButtonEventArgs e) { e.Handled = true; at = k; Next(); };
                rings.Add(b); p.Children.Add(b);
            }
            Child = p; Show();
        }
        void Next() { if (!may()) return; v[at] = (v[at] + 1) % 4; Show(); }
        public void All(int r) { for (int i = 0; i < v.Length; i++) v[i] = r; Show(); }
        void Show() { for (int i = 0; i < v.Length; i++) { ((Ellipse)rings[i].Child).Fill = Colours[v[i]]; rings[i].BorderBrush = on && i == at ? Ui.Text : Ui.None; } }
        public override void Mark(bool m) { on = m; Show(); }
        public override bool Walks(NavKey k) { return k == NavKey.Left ? at > 0 : k == NavKey.Right && at < v.Length - 1; }
        public override bool On(NavKey k)
        {
            if (k == NavKey.Ok) { Next(); return true; }
            if (!Walks(k)) return k == NavKey.Right;
            at += k == NavKey.Left ? -1 : 1; Show(); return true;
        }
        public override string Says { get { string s = ""; foreach (int i in v) s += i; return s; } }
    }

    // The B-Spec drivers' names.
    class DriverPart : SavePart
    {
        readonly Dictionary<int, string> was = new Dictionary<int, string>(), now = new Dictionary<int, string>();
        protected override void Read()
        {
            was.Clear(); now.Clear();
            Ask("save_edit.py", new[] { "drivers" }, delegate (Answer a)
            {
                var p = new RowList(); int most = Js.Int(a.R, "letters", 24);
                foreach (var d in ModTools.Rows(a.R, "drivers"))
                {
                    int n = Js.Int(d, "n", 0); was[n] = now[n] = Text(d, "name");
                    p.Add(string.Format(T.Get("sv.driver"), n), null, RowList.Typed(now[n], "", most, delegate (string s) { s = s.Trim(); if (s == "" || !May()) return false; now[n] = s; return true; }));
                }
                Put(was.Count == 0 ? (FrameworkElement)new Nothing(T.Get("sv.nodrivers"), null) : new Scroll(p));
            });
        }
        public override void Leave()
        {
            var l = new List<string> { "name-drivers" };
            foreach (var k in now) if (k.Value != was[k.Key]) { l.Add("--name"); l.Add(k.Key + "=" + k.Value); }
            was.Clear(); now.Clear();
            if (l.Count > 1) A.Saves.Change("save_edit.py", l, null, null);
        }
    }

    // The trophies, with what is left for each; and the medals of every series.
    class TrophyPart : SavePart
    {
        int page;
        protected override void Read()
        {
            Ask("save_tracker.py", new[] { "progress" }, delegate (Answer a) { Show(a.R); }, delegate (Answer a) { if (TrophySet.Files(A.P).Count > 0 || a.Why == "look") Show(null); else Put(new Nothing(SaveWork.Line(a), null)); });
        }
        void Show(Dictionary<string, object> r)
        {
            var seg = new Segments(new[] { T.Get("sv.trophies"), T.Get("sv.medals") }, page) { HorizontalAlignment = HorizontalAlignment.Left, Margin = new Thickness(0, 4, 0, 10) };
            seg.Changed += delegate (int i) { page = i; Show(r); };
            var d = new DockPanel();
            if (r != null) { var bar = new Bar(seg); DockPanel.SetDock(bar, Dock.Top); d.Children.Add(bar); }
            d.Children.Add(new Scroll(page == 1 && r != null ? Series(r) : Trophies(r)));
            Put(d);
        }
        FrameworkElement Trophies(Dictionary<string, object> r)
        {
            TrophySet set = null; try { set = TrophySet.Load(A.P, T.Lang, true); } catch { }
            var says = new Dictionary<int, Dictionary<string, object>>(); if (r != null) foreach (var t in ModTools.Rows(r, "trophies")) says[Js.Int(t, "id", -1)] = t;
            var p = new RowList(); if (set == null) { p.Children.Add(new Nothing(T.Get("trk.nodata"), null) { Margin = new Thickness(0, 120, 0, 0) }); return p; }
            var l = new List<Trophy>(set.List);
            l.Sort(delegate (Trophy a, Trophy b) { return a.Earned != b.Earned ? (a.Earned ? -1 : 1) : a.Earned && a.When != b.When ? b.When.CompareTo(a.When) : a.Id.CompareTo(b.Id); });
            foreach (var t in l)
            {
                bool secret = t.Hidden && !t.Earned; Dictionary<string, object> s; says.TryGetValue(t.Id, out s);
                string left = secret || t.Earned ? "" : Left(s);
                var row = p.Add(secret ? T.Get("sv.hidden") : t.Name, secret ? null : t.Detail, new Word(t.Earned ? (t.When == DateTime.MinValue ? "" : t.When.ToString("d", CultureInfo.CurrentCulture)) : left));
                row.Icon(secret ? null : Png(t.Png), t.Earned);
            }
            return p;
        }
        static ImageSource Png(byte[] b)
        {
            if (b == null) return null;
            try { var i = new BitmapImage(); i.BeginInit(); i.CacheOption = BitmapCacheOption.OnLoad; i.DecodePixelWidth = 112; i.StreamSource = new MemoryStream(b); i.EndInit(); i.Freeze(); return i; } catch { return null; }
        }
        // What is left for one, where the save says it.
        static string Left(Dictionary<string, object> s)
        {
            if (s == null) return "";
            Func<string, string, string> f = delegate (string text, string k) { return string.Format(T.Get("sv.l." + text), Js.Int(s, k, 0)); };
            switch (Text(s, "kind"))
            {
                case "gold": int n = Js.Int(s, "races", 0) + Js.Int(s, "bspec", 0) + Js.Int(s, "tests", 0) + Js.Int(s, "special", 0); return n > 0 ? string.Format(T.Get("sv.l.gold"), n) : "";
                case "series": int a = Js.Int(s, "aspec", 999), b = Js.Int(s, "bspec", 999); return Math.Min(a, b) < 999 ? string.Format(T.Get("sv.l.races"), Math.Min(a, b)) : "";
                case "level": return f("level", "level");
                case "licence": return f("tests", "left");
                case "special": return f("races", "left");
                case "win": return f("wins", "wins");
                case "garage": return f("cars", "cars");
                case "decades": var l = Js.Strings(s, "missing"); return l.Count == 0 ? "" : l.Count > 3 ? string.Join(", ", l.GetRange(0, 3).ToArray()) + ", ..." : string.Join(", ", l.ToArray());
            }
            return "";
        }
        FrameworkElement Series(Dictionary<string, object> r)
        {
            var p = new RowList();
            foreach (var l in ModTools.Rows(r, "licences")) p.Add(string.Format(T.Get("sv.licence"), Text(l, "name")), null, new MedalCount(l));
            foreach (var l in ModTools.Rows(r, "series")) p.Add((Text(l, "side") == "aspec" ? "A-Spec  " : "B-Spec  ") + T.Get("col.cat" + Js.Int(l, "cat", 0)), null, new MedalCount(l));
            foreach (var l in ModTools.Rows(r, "specials")) p.Add(T.Get("col.sp" + Js.Int(l, "event", 0)), null, new MedalCount(l));
            return p;
        }
    }
    // Gold, silver, bronze, and what is still to do.
    class MedalCount : Value
    {
        public MedalCount(Dictionary<string, object> m)
        {
            var p = new StackPanel { Orientation = Orientation.Horizontal }; string[] k = { "gold", "silver", "bronze", "none" };
            for (int i = 0; i < 4; i++)
            {
                p.Children.Add(new Ellipse { Width = 12, Height = 12, Fill = Medals.Colours[3 - i], Margin = new Thickness(22, 0, 8, 0), VerticalAlignment = VerticalAlignment.Center });
                var t = Ui.Label(Js.Int(m, k[i], 0).ToString(CultureInfo.CurrentCulture), 14, i == 3 ? Ui.Dim : Ui.Text); t.Width = 26; p.Children.Add(t);
            }
            Child = p;
        }
        public override bool On(NavKey k) { return false; }
    }
    // A choice that stands above a list, as a stop of its own.
    class Bar : Stop
    {
        readonly Value v;
        public Bar(Value v) { this.v = v; Presses = false; Child = v; HorizontalAlignment = HorizontalAlignment.Left; Margin = new Thickness(0, 0, 0, 10); v.HorizontalAlignment = HorizontalAlignment.Left; v.Margin = new Thickness(0); }
        public override bool On(NavKey k) { if (k != NavKey.Left && k != NavKey.Right && k != NavKey.Ok) return false; return v.On(k); }
    }
}
