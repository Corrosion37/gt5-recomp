// What the longer pages are made of: the parts at the left with their rows at the right (Side), a long table (BigList), and the small things
// that stand at the right of a row in it (a switch with a menu, a word, an arrow that opens something).
using System;
using System.Collections.Generic;
using System.Windows;
using System.Windows.Automation.Peers;
using System.Windows.Controls;
using System.Windows.Input;
using System.Windows.Media;

namespace Gt5Launcher
{
    class Side : Grid
    {
        public readonly List<Tab> Tabs = new List<Tab>();
        public readonly Grid Right = new Grid();
        public string At = "";
        public Action<string> Fill = delegate { };                  // puts the part's rows into List
        public Func<string, FrameworkElement> Top;                  // stays above them
        public Func<string, FrameworkElement> Whole;                // instead of rows: something that fills the place
        public StackPanel List;
        public Scroll Scroll;
        readonly StackPanel left;
        public readonly Band Band;                                   // a page of its own: its name on paper, the parts below it
        readonly Border head; readonly bool page;
        readonly Dictionary<string, Row> rows = new Dictionary<string, Row>();
        string shown;

        public Side(double width, Thickness leftAt, Thickness rightAt)
        {
            ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(width) });
            ColumnDefinitions.Add(new ColumnDefinition());
            left = new StackPanel { Margin = leftAt }; Children.Add(left);
            Right.Margin = rightAt; SetColumn(Right, 1); Children.Add(Right);
        }
        // A page of a tab: the band at the top (Poster.cs) with its parts as labels on it, what they hold below.
        public Side(string id, string title)
        {
            page = true; Band = new Band(id, title);
            RowDefinitions.Add(new RowDefinition { Height = GridLength.Auto }); RowDefinitions.Add(new RowDefinition());
            left = new StackPanel { Orientation = Orientation.Horizontal, HorizontalAlignment = HorizontalAlignment.Left, VerticalAlignment = VerticalAlignment.Bottom, Margin = new Thickness(43, 0, 24, 17) };
            head = new Border { Child = Band }; Children.Add(head); Children.Add(left);
            Right.Margin = new Thickness(32, 16, 32, 0); SetRow(Right, 1); Children.Add(Right);
        }
        public static Side OfPage(string id, string title) { return new Side(id, title); }
        // The Mods page: the parts and a place for the search lie below the paper, and all of it goes up with what is scrolled until only they are left.
        Grid upper, bar; readonly TranslateTransform up = new TranslateTransform(); public Border Find;
        public FrameworkElement Paper1 { get { return head.Child as FrameworkElement; } set { if (head.Child != value) head.Child = value; } }
        public void Slides()
        {
            Children.Clear(); RowDefinitions.Clear(); SetRow(Right, 0); Right.Margin = new Thickness(0);
            bar = new Grid { Height = 62, Background = Ui.Bg }; bar.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto }); bar.ColumnDefinitions.Add(new ColumnDefinition());
            left.VerticalAlignment = VerticalAlignment.Center; left.Margin = new Thickness(43, 0, 12, 0); bar.Children.Add(left);
            Find = new Border { VerticalAlignment = VerticalAlignment.Center, MaxWidth = 250, Margin = new Thickness(0, 0, 44, 0) }; Grid.SetColumn(Find, 1); bar.Children.Add(Find); bar.SizeChanged += delegate { double w = bar.ActualWidth - left.ActualWidth - 55 - 44; Find.HorizontalAlignment = HorizontalAlignment.Right; Find.Width = Math.Max(110, Math.Min(250, w)); };
            upper = new Grid { VerticalAlignment = VerticalAlignment.Top, RenderTransform = up }; upper.RowDefinitions.Add(new RowDefinition { Height = GridLength.Auto }); upper.RowDefinitions.Add(new RowDefinition { Height = GridLength.Auto });
            SetRow(bar, 1); upper.Children.Add(head); upper.Children.Add(bar); ClipToBounds = true; Children.Add(Right); Children.Add(upper);
            foreach (var t in Tabs) t.Dark = true;
        }
        // The keys are on something above the list: what had been scrolled under it comes out again.
        public void ToTop() { if (upper != null && Scroll != null && Scroll.View.VerticalOffset > 0) Scroll.View.ScrollToVerticalOffset(0); }
        void Up() { if (upper != null && Scroll != null) up.Y = -Math.Min(Scroll.View.VerticalOffset, Math.Max(0, HeadHigh)); }
        double HeadHigh { get { var e = head.Child as FrameworkElement; return e == null || double.IsNaN(e.Height) ? 0 : e.Height; } }

        public void Part(string id, string name)
        {
            var t = new Tab(id, name, page ? TabLook.Label : TabLook.Side);
            t.Click += delegate { Open(id); };
            Tabs.Add(t); left.Children.Add(t);
        }
        public void Clear() { Tabs.Clear(); left.Children.Clear(); }
        public void AtLeft(FrameworkElement e) { left.Children.Add(e); }
        Shell Shell { get { return Ui.Above<Shell>(this); } }

        public void Open(string id)
        {
            At = id;
            foreach (var t in Tabs) t.Selected = t.Id == id;
            Right.Children.Clear(); List = null; Scroll = null; rows.Clear(); shown = null;
            FrameworkElement whole = Whole == null ? null : Whole(id);
            if (whole != null) { Right.Children.Add(whole); Settle(); return; }
            List = new StackPanel { Margin = new Thickness(12, 0, 12, 28) };
            Scroll = new Scroll(List);
            if (upper != null) { if (Top != null) Top(id); List.Margin = new Thickness(44, HeadHigh + 62 + 6, 44, 30); Scroll.Above = 66; Scroll.View.ScrollChanged += delegate { Up(); }; Up(); }
            var top = Top == null || upper != null ? null : Top(id);
            if (top == null) Right.Children.Add(Scroll);
            else { var d = new DockPanel(); DockPanel.SetDock(top, Dock.Top); d.Children.Add(top); d.Children.Add(Scroll); Right.Children.Add(d); }
            Again();
            Settle();
        }
        void Settle() { var s = Shell; if (s != null) s.Settle(); }
        // The rows once more; the focus and the place stay.
        public void Again()
        {
            if (List == null) return;
            var s = Shell; Row cur = s == null ? null : s.Current as Row; string at = cur != null && rows.ContainsValue(cur) ? cur.Id : "";
            double off = Scroll.View.VerticalOffset;
            List.Children.Clear(); rows.Clear();
            Fill(At);
            Row back;
            if (s == null) return;
            if (shown == At && off > 0) { s.Settle(); Scroll.View.ScrollToVerticalOffset(off); }
            shown = At;
            if (at != "" && rows.TryGetValue(at, out back)) { s.Settle(); s.Put(back, s.ByKeys); }
        }
        public void Head(string text)
        {
            var t = Ui.Big(text, 21, Ui.Text); t.Margin = new Thickness(0, List.Children.Count == 0 ? 2 : 26, 0, 8); List.Children.Add(t);
        }
        public Row Add(Row r)
        {
            if (r.Id != "") rows[r.Id] = r;
            List.Children.Add(r); List.Children.Add(new Border { Height = 1, Background = Ui.Line });
            return r;
        }
        public Row Add(string id, string name, string under, Value v) { return Add(new Row(name, string.IsNullOrEmpty(under) ? null : under, v) { Id = id }); }

        public Tab Tab { get { return Tabs.Find(delegate (Tab t) { return t.Id == At; }); } }
        public Stop First() { var l = new List<Stop>(); Ui.Stops(Right, l); return l.Count > 0 ? l[0] : Tab; }
        // From a row to the list at the left first.
        public bool Back()
        {
            var s = Shell; var t = Tab;
            if (s == null || t == null || s.Current == t || s.Current is Tab) return false;
            s.Put(t, true); return true;
        }
    }

    // Something with a small menu behind three dots. Left and right go from one to the other.
    class WithMenu : Value
    {
        public readonly Value Inner;
        readonly IconBtn dots;
        readonly Func<IList<Entry>> menu;
        bool there;                                  // the keys are on the dots
        public WithMenu(Value inner, Func<IList<Entry>> menu)
        {
            Inner = inner; this.menu = menu; there = inner == null;
            var p = new StackPanel { Orientation = Orientation.Horizontal };
            if (inner != null) p.Children.Add(inner);
            dots = new IconBtn(Ui.Dots, T.Get("more"), 34, Open) { CanStop = false, Margin = new Thickness(8, 0, -8, 0) };
            p.Children.Add(dots); Child = p;
        }
        public void Open()
        {
            var s = Ui.Above<Shell>(this); if (s == null) return;
            var l = menu(); if (l.Count == 0) return;
            Rect r = Ui.Where(dots, s);
            s.OpenMenu(new Rect(r.Right - 220, r.Top, 220, r.Height), 220, l);
        }
        public override void Mark(bool on) { if (!on && Inner != null) there = false; dots.Mark(on && there); if (Inner != null) Inner.Mark(on && !there); }
        public override bool On(NavKey k)
        {
            if (k == NavKey.Ok) { if (there) { Open(); return true; } return Inner.On(k); }
            if (!there && Inner.Walks(k)) return Inner.On(k);
            if (k == NavKey.Right && !there) { there = true; dots.Mark(true); Inner.Mark(false); return true; }
            if (k == NavKey.Left && there && Inner != null) { there = false; dots.Mark(false); Inner.Mark(true); return true; }
            return k == NavKey.Right;
        }
        public override string Says { get { return Inner == null ? "" : Inner.Says; } }
    }

    // A button beside a value, at its left.
    class WithBtn : Value
    {
        public readonly Value Inner; public readonly Btn B;
        bool there;                                  // the keys are on the button
        public WithBtn(Value inner, Btn b)
        {
            Inner = inner; B = b; b.CanStop = false; b.Margin = new Thickness(0, 0, 8, 0);
            var p = new StackPanel { Orientation = Orientation.Horizontal }; p.Children.Add(b); p.Children.Add(inner); Child = p;
        }
        public override void Mark(bool on) { if (!on) there = false; B.Mark(on && there); Inner.Mark(on && !there); }
        public override bool On(NavKey k)
        {
            if (k == NavKey.Ok) { if (!there) return Inner.On(k); B.Press(); return true; }
            if (k != NavKey.Left && k != NavKey.Right) return false;
            there = k == NavKey.Left; B.Mark(there); Inner.Mark(!there); return true;
        }
        public override string Says { get { return there ? B.Say : Inner.Says; } }
    }

    // A word at the right edge: there is nothing to press.
    class Word : Value
    {
        readonly TextBlock t;
        public Word(string s) { t = Ui.Label(s, 14, Ui.Dim); Child = t; }
        public override bool On(NavKey k) { return false; }
        public override string Says { get { return t.Text; } }
    }
    // A key, a button or a part of a wheel: a press waits for the new one.
    class Catch : Value
    {
        readonly TextBlock text, left;
        readonly Action press;
        readonly Border box;
        bool wait, lit;
        public Catch(string beside, double width, Action press)
        {
            this.press = press; Cursor = Cursors.Hand;
            var p = new StackPanel { Orientation = Orientation.Horizontal };
            if (beside != null) { left = Ui.Label(beside, 14, Ui.Dim); left.Margin = new Thickness(0, 0, 18, 0); p.Children.Add(left); }
            text = Ui.Label("", 14, Ui.Text); text.HorizontalAlignment = HorizontalAlignment.Center; text.TextTrimming = TextTrimming.CharacterEllipsis; text.Margin = new Thickness(10, 0, 10, 1);
            box = new Border { Width = width, Height = 34, CornerRadius = new CornerRadius(6), Background = Ui.Card, BorderThickness = new Thickness(1.5), BorderBrush = Ui.None, Child = text };
            p.Children.Add(box); Child = p;
            MouseEnter += delegate { box.Background = Ui.Hot; }; MouseLeave += delegate { box.Background = Ui.Card; };
        }
        public void Show(string s, bool waits) { text.Text = s; wait = waits; Draw(); }
        // The button is down right now.
        public bool Lit { set { if (lit != value) { lit = value; Draw(); } } }
        void Draw() { box.BorderBrush = wait ? Ui.Red : Ui.None; text.Foreground = lit ? Ui.Red : wait || text.Text != T.Get("none") ? Ui.Text : Ui.Dim; }
        public override bool On(NavKey k) { if (k != NavKey.Ok) return false; press(); return true; }
        public override string Says { get { return text.Text; } }
        protected override void OnMouseLeftButtonUp(MouseButtonEventArgs e) { base.OnMouseLeftButtonUp(e); e.Handled = true; press(); }
    }

    // An arrow: the row opens something. A press anywhere on the row does it.
    class Goes : Value
    {
        public readonly Action Do;
        public Goes(Action a) : this(a, null) { }
        public Goes(Action a, string word)
        {
            Do = a;
            var p = new StackPanel { Orientation = Orientation.Horizontal };
            if (!string.IsNullOrEmpty(word)) { var t = Ui.Label(word, 14, Ui.Dim); t.Margin = new Thickness(0, 0, 10, 0); p.Children.Add(t); }
            p.Children.Add(Ui.Icon(Ui.Right, Ui.Dim, 1.3)); Child = p;
        }
        public override bool On(NavKey k) { if (k != NavKey.Ok) return false; Do(); return true; }
    }

    // Rows below each other, for a window of the window.
    class RowList : StackPanel
    {
        public RowList() { Margin = new Thickness(12, 0, 12, 0); }
        public Row Add(string name, string under, Value v)
        {
            var r = new Row(name, string.IsNullOrEmpty(under) ? null : under, v);
            Children.Add(r); Children.Add(new Border { Height = 1, Background = Ui.Line });
            return r;
        }
        // A line to type in. take: false puts back what was there.
        public static FieldValue Typed(string text, string hint, int max, Func<string, bool> take)
        {
            var f = new Field(text, hint, max); string was = text;
            f.Done += delegate (string s) { if (take(s)) was = f.Box.Text; else f.Box.Text = was; };
            return new FieldValue(f, Ui.Col);
        }
    }
    // Where there is nothing yet: a sentence, and the button that changes it.
    class Nothing : StackPanel
    {
        public Nothing(string text, Btn b) : this(text, b, null) { }
        // art: a print above the words (Art.cs).
        public Nothing(string text, Btn b, string art)
        {
            VerticalAlignment = VerticalAlignment.Center; HorizontalAlignment = HorizontalAlignment.Center;
            if (art != null) Children.Add(new Print(332, 7, -1.6) { HorizontalAlignment = HorizontalAlignment.Center, Margin = new Thickness(0, 0, 0, 26) }.With(art));
            var t = Ui.Label(text, art == null ? 15 : 17, art == null ? Ui.Dim : Ui.Text); t.TextWrapping = TextWrapping.Wrap; t.TextTrimming = TextTrimming.None; t.TextAlignment = TextAlignment.Center; t.MaxWidth = 460; Children.Add(t);
            if (b != null) { b.Margin = new Thickness(0, 20, 0, 0); b.HorizontalAlignment = HorizontalAlignment.Center; Children.Add(b); }
        }
    }

    // One line of a long table.
    class Line
    {
        public bool Plain;                           // no menu, where others have one
        public string Id = "", Name = "", More = "", Right = "";
        public bool? Tick;                           // null: no box
        public bool Head;                            // a heading between
        public object Tag;
        public string Car;                           // a car: its photo stands before the name
        public int Colour = -1;
        public string Find;                          // what the search looks in; null: Name and More
        public bool Stays;                           // can't be selected together with others
        public int Count = 1;                        // how many things it stands for
        public string By;                            // its place by name; null: Name
        public int Came, Points;                     // its place in the order they came (higher: later), and by PP
    }
    // The lines selected in a list. By their Id: a search or another order changes nothing about them.
    class Selection
    {
        readonly HashSet<string> on = new HashSet<string>(), kept = new HashSet<string>();      // kept: those from before a stretch with Shift
        string from;                                                                            // where that stretch begins
        public bool Shown;                           // the boxes are there: a click selects
        public static bool May(Line x) { return !x.Head && !x.Stays; }
        public bool Has(Line x) { return on.Contains(x.Id); }
        void From(string id) { from = id; kept.Clear(); kept.UnionWith(on); }
        public void Flip(Line x) { if (!May(x)) return; Shown = true; if (!on.Remove(x.Id)) on.Add(x.Id); From(x.Id); }
        // Everything from where one was last to this line; the stretch before it counts no more. at: where one is when nothing was selected yet.
        public void To(List<Line> l, int at, int to)
        {
            int a = from == null ? -1 : l.FindIndex(delegate (Line x) { return x.Id == from; });
            if (a < 0) { a = Math.Max(0, Math.Min(at, l.Count - 1)); From(l[a].Id); }
            Shown = true; on.Clear(); on.UnionWith(kept);
            for (int i = Math.Min(a, to); i <= Math.Max(a, to); i++) if (May(l[i])) on.Add(l[i].Id);
        }
        public void All(List<Line> l) { Shown = true; foreach (var x in l) if (May(x)) on.Add(x.Id); From(null); }
        public void End() { Shown = false; on.Clear(); From(null); }
        public List<Line> Of(List<Line> l) { return l.FindAll(delegate (Line x) { return May(x) && Has(x); }); }
        // The things, not the lines.
        public int Count(List<Line> l) { int n = 0; foreach (var x in Of(l)) n += x.Count; return n; }
    }
    // A long table: only the lines in sight are there, so a thousand cars open at once. One stop: up and down go through it.
    class BigList : Stop
    {
        const double H = 44;
        readonly Canvas place = new Canvas { ClipToBounds = true };
        readonly Border bar;
        readonly TextBlock none = new TextBlock { FontSize = 15, Foreground = Ui.Dim, HorizontalAlignment = HorizontalAlignment.Center, Margin = new Thickness(0, 90, 0, 0), Visibility = Visibility.Collapsed };
        readonly List<Cell> cells = new List<Cell>(); bool photos;
        List<Line> all = new List<Line>(), shown = new List<Line>();
        double off; int at; string looked = "";
        public event Action<Line> Pick;              // Ok, or a click
        public Func<Line, IList<Entry>> Menu;        // right: a menu for the line
        public event Action Moved;
        public Func<IList<Entry>> Many;              // several lines can be selected: what can be done with them
        public event Action Chosen;                  // another line selected, or none any more
        public Action<Line> Not;                     // one that can't be selected was clicked
        readonly Selection sel = new Selection();
        public Selection Selected { get { return sel; } }

        public BigList()
        {
            Presses = false; Padding = new Thickness(0); Focusable = true;
            var g = new Grid(); g.Children.Add(place); g.Children.Add(none);
            bar = new Border { Width = 4, CornerRadius = new CornerRadius(2), Background = Ui.Off, HorizontalAlignment = HorizontalAlignment.Right, VerticalAlignment = VerticalAlignment.Top };
            g.Children.Add(bar); Child = g;
            double from = 0, start = 0;
            bar.MouseLeftButtonDown += delegate (object s, MouseButtonEventArgs e) { bar.CaptureMouse(); from = e.GetPosition(this).Y; start = off; e.Handled = true; };
            bar.MouseMove += delegate (object s, MouseEventArgs e) { if (bar.IsMouseCaptured && place.ActualHeight > 0) { off = start + (e.GetPosition(this).Y - from) * shown.Count * H / place.ActualHeight; Draw(); } };
            bar.MouseLeftButtonUp += delegate { bar.ReleaseMouseCapture(); };
            place.SizeChanged += delegate { Draw(); };
        }
        public List<Line> Lines { get { return all; } }
        public List<Line> Shown { get { return shown; } }
        public Line Current { get { return at >= 0 && at < shown.Count ? shown[at] : null; } }
        public void Set(List<Line> l) { string id = Current == null ? "" : Current.Id; all = l; photos = l.Exists(delegate (Line x) { return x.Car != null; }); Sift(); if (id != "") { int i = shown.FindIndex(delegate (Line x) { return x.Id == id; }); if (i >= 0) at = i; } Draw(); }
        public string Looked { get { return looked; } set { looked = value ?? ""; Sift(); at = 0; off = 0; First1(); Draw(); } }
        void Sift()
        {
            string[] w = Plain(looked).Split(new[] { ' ' }, StringSplitOptions.RemoveEmptyEntries);
            if (w.Length == 0) { shown = all; if (at >= shown.Count) at = Math.Max(0, shown.Count - 1); First1(); return; }
            shown = new List<Line>();
            foreach (var x in all)
            {
                if (x.Head) continue;
                string t = Plain(x.Find ?? x.Name + " " + x.More); bool ok = true;
                foreach (string s in w) if (t.IndexOf(s, StringComparison.Ordinal) < 0) { ok = false; break; }
                if (ok) shown.Add(x);
            }
            if (at >= shown.Count) at = Math.Max(0, shown.Count - 1);
        }
        void First1() { while (at < shown.Count - 1 && shown[at].Head) at++; }
        // Lower case, without the marks over letters.
        public static string Plain(string s)
        {
            var b = new System.Text.StringBuilder();
            foreach (char c in (s ?? "").ToLowerInvariant().Normalize(System.Text.NormalizationForm.FormD))
                if (System.Globalization.CharUnicodeInfo.GetUnicodeCategory(c) != System.Globalization.UnicodeCategory.NonSpacingMark && c != '-') b.Append(c);
            return b.ToString();
        }
        public void Again() { Draw(); }
        public void Top() { at = 0; off = 0; First1(); Draw(); }

        void Draw()
        {
            double h = place.ActualHeight, w = place.ActualWidth, sum = shown.Count * H;
            off = Math.Max(0, Math.Min(off, Math.Max(0, sum - h)));
            int first = (int)(off / H), n = h <= 0 ? 0 : (int)Math.Ceiling(h / H) + 1;
            while (cells.Count < n) { var c = new Cell(this); cells.Add(c); place.Children.Add(c); }
            for (int i = 0; i < cells.Count; i++)
            {
                int k = first + i; var c = cells[i];
                if (i >= n || k >= shown.Count) { c.Visibility = Visibility.Collapsed; continue; }
                c.Visibility = Visibility.Visible; c.Width = Math.Max(0, w - 10); c.Height = H;
                Canvas.SetTop(c, k * H - off);
                c.Show(shown[k], k, mark && k == at);
            }
            bool lost = shown.Count == 0 && looked != ""; if (lost) none.Text = T.Get("search.none"); none.Visibility = lost ? Visibility.Visible : Visibility.Collapsed;
            bar.Visibility = sum > h + 1 && h > 0 ? Visibility.Visible : Visibility.Collapsed;
            if (sum > h + 1 && h > 0) { bar.Height = Math.Max(28, h * h / sum); bar.Margin = new Thickness(0, (h - bar.Height) * off / (sum - h), 0, 0); }
        }
        protected override void Look() { BorderBrush = Ui.None; if (place != null) Draw(); }
        void To(int k)
        {
            at = k;
            double h = place.ActualHeight, y = at * H;
            if (y < off) off = y; else if (y + H > off + h) off = y + H - h;
            Draw(); var m = Moved; if (m != null) m();
        }
        public override bool On(NavKey k)
        {
            if (shown.Count == 0) return false;
            if (k == NavKey.Up || k == NavKey.Down)
            {
                int d = k == NavKey.Up ? -1 : 1, i = at + d;
                while (i >= 0 && i < shown.Count && shown[i].Head) i += d;
                if (i < 0 || i >= shown.Count) return false;
                To(i); return true;
            }
            if (k == NavKey.Ok) { Choose(at); return true; }
            if (k == NavKey.Right && Menu != null) { if (HasMenu(at)) OpenMenu(); return true; }
            return false;
        }

        // -- several at once --
        void Told() { Draw(); var c = Chosen; if (c != null) c(); }
        public void Flip(int k)
        {
            if (Many == null || k < 0 || k >= shown.Count || shown[k].Head) return;
            at = k; if (shown[k].Stays) { Draw(); if (Not != null) Not(shown[k]); return; }
            sel.Flip(shown[k]); Told();
        }
        public void Reach(int k) { if (Many == null || k < 0 || k >= shown.Count) return; int was = at; at = k; sel.To(shown, was, k); Told(); }
        public void SelectAll() { if (Many == null || shown.Count == 0) return; sel.All(shown); Told(); }
        public bool EndSelecting() { if (!sel.Shown) return false; sel.End(); Told(); return true; }
        // A click with Ctrl or Shift held.
        public void Hit(int k, bool ctrl, bool shift) { if (Many != null && shift) Reach(k); else if (Many != null && ctrl) Flip(k); else Choose(k); }
        // Ctrl+A, Ctrl+Space, Shift+Up and Shift+Down.
        public bool Press(Key k, bool ctrl, bool shift)
        {
            if (Many == null || shown.Count == 0) return false;
            if (ctrl && k == Key.A) { SelectAll(); return true; }
            if (ctrl && k == Key.Space) { Flip(at); return true; }
            if (!shift || k != Key.Up && k != Key.Down) return false;
            int d = k == Key.Up ? -1 : 1, i = at + d; while (i >= 0 && i < shown.Count && shown[i].Head) i += d;
            if (i >= 0 && i < shown.Count) { int was = at; To(i); sel.To(shown, was, i); Told(); }
            return true;
        }
        bool HasMenu(int k) { return Menu != null && !shown[k].Head && (sel.Shown || !shown[k].Plain); }

        void Choose(int k) { if (sel.Shown) { Flip(k); return; } if (k < 0 || k >= shown.Count || shown[k].Head) return; at = k; Draw(); var p = Pick; if (p != null) p(shown[k]); Draw(); }
        public void OpenMenu()
        {
            var s = Ui.Above<Shell>(this); if (s == null || Menu == null || Current == null) return;
            var l = sel.Shown ? Many() : Menu(Current); if (l == null || l.Count == 0) return;
            Rect r = Ui.Where(this, s);
            s.OpenMenu(new Rect(r.Right - 236, r.Top + at * H - off, 220, H), 220, l);
        }
        protected override void OnMouseWheel(MouseWheelEventArgs e) { base.OnMouseWheel(e); off -= e.Delta * H * 3 / 120.0; Draw(); e.Handled = true; }
        protected override AutomationControlType Kind { get { return AutomationControlType.List; } }

        class Cell : Border
        {
            readonly BigList l; int k; bool over;
            readonly TextBlock name = Ui.Label("", 14, Ui.Text), more = Ui.Label("", 13, Ui.Dim), right = Ui.Label("", 13.5, Ui.Dim);
            readonly Border box; readonly System.Windows.Shapes.Path tick;
            readonly IconBtn dots; readonly Image photo = new Image { Width = 66, Height = 37, Margin = new Thickness(-4, 0, 12, 0), VerticalAlignment = VerticalAlignment.Center };
            bool marked, head; string of = "";
            public Cell(BigList l)
            {
                this.l = l; CornerRadius = new CornerRadius(6); Padding = new Thickness(12, 0, 12, 0); BorderThickness = new Thickness(0, 0, 0, 1); BorderBrush = Ui.Line; Cursor = Cursors.Hand;
                tick = Ui.Icon(Ui.Tick, Ui.Text, 2);
                box = new Border { Width = 20, Height = 20, CornerRadius = new CornerRadius(5), Margin = new Thickness(0, 0, 12, 0), Child = tick, VerticalAlignment = VerticalAlignment.Center };
                var d = new DockPanel();
                DockPanel.SetDock(box, Dock.Left); d.Children.Add(box); DockPanel.SetDock(photo, Dock.Left); d.Children.Add(photo); RenderOptions.SetBitmapScalingMode(photo, BitmapScalingMode.HighQuality);
                dots = new IconBtn(Ui.Dots, T.Get("more"), 32, delegate { l.at = k; l.OpenMenu(); }) { CanStop = false, Margin = new Thickness(8, 0, -8, 0) };
                DockPanel.SetDock(dots, Dock.Right); d.Children.Add(dots);
                DockPanel.SetDock(right, Dock.Right); right.Margin = new Thickness(16, 0, 0, 0); d.Children.Add(right);
                DockPanel.SetDock(name, Dock.Left); d.Children.Add(name);
                more.Margin = new Thickness(12, 1, 0, 0); d.Children.Add(more);
                Child = d; Background = Ui.None;
                MouseEnter += delegate { over = true; Back(); };
                MouseLeave += delegate { over = false; Back(); };
                MouseLeftButtonDown += delegate (object s, MouseButtonEventArgs e) { e.Handled = true; var sh = Ui.Above<Shell>(l); if (sh != null) sh.Put(l, false); };
                MouseLeftButtonUp += delegate (object s, MouseButtonEventArgs e) { e.Handled = true; l.Hit(k, (Keyboard.Modifiers & ModifierKeys.Control) != 0, (Keyboard.Modifiers & ModifierKeys.Shift) != 0); };
                MouseRightButtonUp += delegate (object s, MouseButtonEventArgs e) { if (!l.HasMenu(k)) return; e.Handled = true; l.at = k; l.OpenMenu(); };
            }
            void Back() { Background = marked ? Ui.Side : over && !head ? Ui.Card : Ui.None; }
            public void Show(Line x, int k, bool mark)
            {
                this.k = k; marked = mark; head = x.Head; Back();
                name.Text = x.Name; more.Text = x.More; right.Text = x.Right;
                name.FontSize = head ? 12.5 : 14; name.Foreground = head ? Ui.Dim : Ui.Text; name.FontWeight = head ? FontWeights.SemiBold : FontWeights.Normal;
                name.Margin = new Thickness(0, head ? 14 : 0, 0, 0); Cursor = head ? Cursors.Arrow : Cursors.Hand;
                bool many = l.sel.Shown; bool? t = !many ? x.Tick : Selection.May(x) ? l.sel.Has(x) : (bool?)null;
                box.Visibility = t != null ? Visibility.Visible : many && !head ? Visibility.Hidden : Visibility.Collapsed;      // (the names stay below each other)
                if (t != null) { box.Background = t.Value ? Ui.Red : Ui.Off; tick.Visibility = t.Value ? Visibility.Visible : Visibility.Hidden; }
                var sh = l.photos && !head ? Ui.Above<Shell>(l) : null; bool any = sh != null && GamePics.Any(sh.A.P); photo.Visibility = any ? Visibility.Visible : Visibility.Collapsed;
                string car = any && x.Car != null ? x.Car + " " + x.Colour : ""; if (car != of) { of = car; photo.Source = car == "" ? null : x.Colour < 0 ? GamePics.Car(sh.A.P, x.Car) : GamePics.Car(sh.A.P, x.Car, x.Colour); }
                dots.Visibility = l.Menu != null && !many && !head && !x.Plain ? Visibility.Visible : Visibility.Collapsed;
            }
        }
    }

    // Small windows that come up in more than one place.
    static class Sheets
    {
        // One line to type in and a button. take: false leaves it open. empty: nothing typed is an answer too.
        public static void Type(Shell s, string title, string text, string hint, int max, string button, Func<string, bool> take, bool empty = false)
        {
            Layer l = null; var f = new Field(text, hint, max);
            Action go = delegate { string t = f.Box.Text.Trim(); if (t == "" && !empty) { f.Box.Focus(); return; } if (take(t)) s.Close(l); };
            f.Entered += go;
            var b = new Btn(button, Look2.Main, go) { HorizontalAlignment = HorizontalAlignment.Right, Margin = new Thickness(0, 20, 0, 0) };
            var p = new StackPanel(); p.Children.Add(f); p.Children.Add(b);
            l = s.Sheet2(title, p, 520, -300, null);
            s.A.Later(delegate { if (f.Box.Focus()) f.Box.SelectAll(); });
        }
        // A code for a friend, and a button that copies the line to send.
        public static void Code(Shell s, string title, string code, string line)
        {
            var t = Ui.Bold(code, 34, Ui.Text); t.HorizontalAlignment = HorizontalAlignment.Center; t.Margin = new Thickness(0, 6, 0, 22);
            var b = new Btn(T.Get("b.copy"), Look2.Main, delegate { s.Say(T.Get(Outside.Copy(line) ? "copied" : "e.oops")); }) { HorizontalAlignment = HorizontalAlignment.Center };
            var p = new StackPanel(); p.Children.Add(t); p.Children.Add(b);
            s.Sheet2(title, p, 460, -300, null);
        }
    }

    // A long table with a search line over it.
    class Table : DockPanel
    {
        public readonly BigList List = new BigList();
        public readonly Field Find;
        public Table(params UIElement[] beside)
        {
            Find = new Field("", T.Get("search"), 60);
            Find.Typed += delegate (string s) { List.Looked = s; };
            var top = new DockPanel { Margin = new Thickness(0, 4, 0, 12) };
            foreach (var u in beside) { SetDock(u, Dock.Right); top.Children.Add(u); }
            top.Children.Add(Find);
            SetDock(top, Dock.Top); Children.Add(top); Children.Add(List);
        }
    }
}
