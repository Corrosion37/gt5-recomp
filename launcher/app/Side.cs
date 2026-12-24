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
        readonly Dictionary<string, Row> rows = new Dictionary<string, Row>();
        string shown;

        public Side(double width, Thickness leftAt, Thickness rightAt)
        {
            ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(width) });
            ColumnDefinitions.Add(new ColumnDefinition());
            left = new StackPanel { Margin = leftAt }; Children.Add(left);
            Right.Margin = rightAt; SetColumn(Right, 1); Children.Add(Right);
        }
        public static Side OfPage() { return new Side(232, new Thickness(14, 16, 32, 0), new Thickness(0, 12, 48, 0)); }

        public void Part(string id, string name)
        {
            var t = new Tab(id, name, true);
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
            var top = Top == null ? null : Top(id);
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
            List.Children.Add(new TextBlock { Text = text, FontSize = 12.5, Foreground = Ui.Dim, FontWeight = FontWeights.SemiBold, Margin = new Thickness(0, List.Children.Count == 0 ? 4 : 26, 0, 6) });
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
        public Nothing(string text, Btn b)
        {
            VerticalAlignment = VerticalAlignment.Center; HorizontalAlignment = HorizontalAlignment.Center;
            var t = Ui.Label(text, 15, Ui.Dim); t.TextWrapping = TextWrapping.Wrap; t.TextTrimming = TextTrimming.None; t.TextAlignment = TextAlignment.Center; t.MaxWidth = 460; Children.Add(t);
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
        public string Find;                          // what the search looks in; null: Name and More
    }
    // A long table: only the lines in sight are there, so a thousand cars open at once. One stop: up and down go through it.
    class BigList : Stop
    {
        const double H = 44;
        readonly Canvas place = new Canvas { ClipToBounds = true };
        readonly Border bar;
        readonly TextBlock none = new TextBlock { FontSize = 15, Foreground = Ui.Dim, HorizontalAlignment = HorizontalAlignment.Center, Margin = new Thickness(0, 90, 0, 0), Visibility = Visibility.Collapsed };
        readonly List<Cell> cells = new List<Cell>();
        List<Line> all = new List<Line>(), shown = new List<Line>();
        double off; int at; string looked = "";
        public event Action<Line> Pick;              // Ok, or a click
        public Func<Line, IList<Entry>> Menu;        // right: a menu for the line
        public event Action Moved;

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
        public void Set(List<Line> l) { string id = Current == null ? "" : Current.Id; all = l; Sift(); if (id != "") { int i = shown.FindIndex(delegate (Line x) { return x.Id == id; }); if (i >= 0) at = i; } Draw(); }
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
            if (k == NavKey.Right && Menu != null) { if (!shown[at].Plain) OpenMenu(); return true; }
            return false;
        }
        void Choose(int k) { if (k < 0 || k >= shown.Count || shown[k].Head) return; at = k; Draw(); var p = Pick; if (p != null) p(shown[k]); Draw(); }
        public void OpenMenu()
        {
            var s = Ui.Above<Shell>(this); if (s == null || Menu == null || Current == null) return;
            var l = Menu(Current); if (l == null || l.Count == 0) return;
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
            readonly IconBtn dots;
            bool marked, head;
            public Cell(BigList l)
            {
                this.l = l; CornerRadius = new CornerRadius(6); Padding = new Thickness(12, 0, 12, 0); BorderThickness = new Thickness(0, 0, 0, 1); BorderBrush = Ui.Line; Cursor = Cursors.Hand;
                tick = Ui.Icon(Ui.Tick, Ui.Text, 2);
                box = new Border { Width = 20, Height = 20, CornerRadius = new CornerRadius(5), Margin = new Thickness(0, 0, 12, 0), Child = tick, VerticalAlignment = VerticalAlignment.Center };
                var d = new DockPanel();
                DockPanel.SetDock(box, Dock.Left); d.Children.Add(box);
                dots = new IconBtn(Ui.Dots, T.Get("more"), 32, delegate { l.at = k; l.OpenMenu(); }) { CanStop = false, Margin = new Thickness(8, 0, -8, 0) };
                DockPanel.SetDock(dots, Dock.Right); d.Children.Add(dots);
                DockPanel.SetDock(right, Dock.Right); right.Margin = new Thickness(16, 0, 0, 0); d.Children.Add(right);
                DockPanel.SetDock(name, Dock.Left); d.Children.Add(name);
                more.Margin = new Thickness(12, 1, 0, 0); d.Children.Add(more);
                Child = d; Background = Ui.None;
                MouseEnter += delegate { over = true; Back(); };
                MouseLeave += delegate { over = false; Back(); };
                MouseLeftButtonDown += delegate (object s, MouseButtonEventArgs e) { e.Handled = true; var sh = Ui.Above<Shell>(l); if (sh != null) sh.Put(l, false); };
                MouseLeftButtonUp += delegate (object s, MouseButtonEventArgs e) { e.Handled = true; l.Choose(k); };
                MouseRightButtonUp += delegate (object s, MouseButtonEventArgs e) { if (l.Menu == null || l.shown[k].Plain) return; e.Handled = true; l.at = k; l.OpenMenu(); };
            }
            void Back() { Background = marked ? Ui.Side : over && !head ? Ui.Card : Ui.None; }
            public void Show(Line x, int k, bool mark)
            {
                this.k = k; marked = mark; head = x.Head; Back();
                name.Text = x.Name; more.Text = x.More; right.Text = x.Right;
                name.FontSize = head ? 12.5 : 14; name.Foreground = head ? Ui.Dim : Ui.Text; name.FontWeight = head ? FontWeights.SemiBold : FontWeights.Normal;
                name.Margin = new Thickness(0, head ? 14 : 0, 0, 0); Cursor = head ? Cursors.Arrow : Cursors.Hand;
                box.Visibility = x.Tick == null ? Visibility.Collapsed : Visibility.Visible;
                if (x.Tick != null) { box.Background = x.Tick.Value ? Ui.Red : Ui.Off; tick.Visibility = x.Tick.Value ? Visibility.Visible : Visibility.Hidden; }
                dots.Visibility = l.Menu != null && !head && !x.Plain ? Visibility.Visible : Visibility.Collapsed;
            }
        }
    }

    // Small windows that come up in more than one place.
    static class Sheets
    {
        // One line to type in and a button. take: false leaves it open.
        public static void Type(Shell s, string title, string text, string hint, int max, string button, Func<string, bool> take)
        {
            Layer l = null; var f = new Field(text, hint, max);
            Action go = delegate { string t = f.Box.Text.Trim(); if (t == "") { f.Box.Focus(); return; } if (take(t)) s.Close(l); };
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
