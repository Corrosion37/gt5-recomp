// The launcher's look: colours, letters and the few controls every page is made of. WPF from code, no XAML.
//
// A control the keyboard and the controller can reach is a Stop. The Shell (Shell.cs) moves between them and keeps
// which one is current itself, so a page works the same in a window, in a picture (--screenshot) and in the tests.
using System;
using System.Collections.Generic;
using System.Windows;
using System.Windows.Automation;
using System.Windows.Automation.Peers;
using System.Windows.Automation.Provider;
using System.Windows.Controls;
using System.Windows.Input;
using System.Windows.Media;
using System.Windows.Media.Animation;
using System.Windows.Shapes;
using System.Windows.Threading;

namespace Gt5Launcher
{
    enum NavKey { Up, Down, Left, Right, Ok, Back, Prev, Next, Start, Undo }

    static class Ui
    {
        public static double Zoom = 1;               // a large window shows everything larger (Window.cs)
        public static double ZoomFor(double w, double h) { double small = Math.Min(w / 1080, h / 640); if (small > 0 && small < 0.995) return Math.Max(0.6, small); double z = Math.Min(w / 1360, h / 800); return z <= 1.04 ? 1 : Math.Min(2.6, Math.Round(z * 50) / 50); }
        public static bool Still;      // pictures and tests: nothing moves
        public static readonly Color CBg = Rgb(0x141311), CCard = Rgb(0x22201D), CHot = Rgb(0x302D29), CLine = Rgb(0x2A2724),
                                     CText = Rgb(0xF6F0E4), CDim = Rgb(0xA9A195), CRed = Rgb(0xD6372A), CRedHot = Rgb(0xEA4A3A);
        public static readonly Brush Bg = Fix(CBg), Card = Fix(CCard), Hot = Fix(CHot), Line = Fix(CLine), Text = Fix(CText), Dim = Fix(CDim),
                                     Red = Fix(CRed), RedHot = Fix(CRedHot), Side = Fix(Rgb(0x2C2926)), Off = Fix(Rgb(0x3C3833)), None = Brushes.Transparent,
                                     Knob = Fix(Rgb(0xB8B0A3)), Shade = Fix(Color.FromArgb(172, 8, 7, 6)), Glass = Fix(Color.FromArgb(205, 24, 22, 20)), Veil = Fix(Color.FromArgb(62, 0, 0, 0)), Veil2 = Fix(Color.FromArgb(110, 0, 0, 0)), Foot = Fix(Rgb(0x0D0C0B));
        public static readonly FontFamily Font = new FontFamily("Segoe UI Variable Text, Segoe UI, Microsoft YaHei UI");
        public static readonly FontFamily Sign = new FontFamily("Bahnschrift, Segoe UI, Microsoft YaHei UI");      // names and numbers: the letters of road signs
        public static readonly FontFamily Wide = new FontFamily("Segoe UI Variable Display, Segoe UI, Microsoft YaHei UI");

        public const double Col = 340;               // every value of a settings row: the same left and the same right edge

        public static Color Rgb(int v) { return Color.FromRgb((byte)(v >> 16), (byte)(v >> 8), (byte)v); }
        static Brush Fix(Color c) { var b = new SolidColorBrush(c); b.Freeze(); return b; }

        public static TextBlock Label(string s, double size, Brush b)
        {
            return new TextBlock { Text = s, FontSize = size, Foreground = b, VerticalAlignment = VerticalAlignment.Center, TextTrimming = TextTrimming.CharacterEllipsis };
        }
        public static TextBlock Bold(string s, double size, Brush b) { var t = Label(s, size, b); t.FontWeight = FontWeights.SemiBold; return t; }

        public static TextBlock Big(string s, double size, Brush b) { var t = Label(s, size, b); t.FontFamily = Sign; t.FontStretch = FontStretches.Condensed; t.FontWeight = FontWeights.Bold; return t; }

        // A line drawing in a box of 16 x 16.
        public static Path Icon(string data, Brush b, double thick)
        {
            return new Path { Data = Geometry.Parse(data), Stroke = b, StrokeThickness = thick, Width = 16, Height = 16, StrokeStartLineCap = PenLineCap.Round,
                              StrokeEndLineCap = PenLineCap.Round, StrokeLineJoin = PenLineJoin.Round, HorizontalAlignment = HorizontalAlignment.Center, VerticalAlignment = VerticalAlignment.Center };
        }
        public const string Down = "M4,6.2 L8,10.2 L12,6.2", Right = "M6,3.8 L10.2,8 L6,12.2", Left = "M10,3.8 L5.8,8 L10,12.2", Cross = "M3.2,3.2 L12.8,12.8 M12.8,3.2 L3.2,12.8", Min = "M3,8.5 L13,8.5",
                            Max = "M3.5,3.5 L12.5,3.5 L12.5,12.5 L3.5,12.5 Z", Tick = "M3.5,8.5 L6.8,11.6 L12.6,4.8", Find = "M11,11 L14,14 M12.2,7.2 A5,5 0 1 1 2.2,7.2 A5,5 0 1 1 12.2,7.2",
                            Dots = "M3.4,8 L3.41,8 M8,8 L8.01,8 M12.6,8 L12.61,8", Plus = "M8,3 L8,13 M3,8 L13,8",
                            Again = "M3,3.2 L3,6.6 L6.4,6.6 M3.3,6.3 A5.2,5.2 0 1 1 2.9,9.4";

        public static void Fade(UIElement e, double to, int ms)
        {
            if (Still) { e.BeginAnimation(UIElement.OpacityProperty, null); e.Opacity = to; return; }
            e.BeginAnimation(UIElement.OpacityProperty, new DoubleAnimation(to, TimeSpan.FromMilliseconds(ms)) { EasingFunction = new CubicEase { EasingMode = EasingMode.EaseOut } });
        }

        // The stops below an element, in the order they are drawn. (Not IsVisible: that says false without a window.)
        public static void Stops(DependencyObject at, List<Stop> into)
        {
            var u = at as UIElement;
            if (u != null && (u.Visibility != Visibility.Visible || !u.IsHitTestVisible || !u.IsEnabled)) return;
            var s = at as Stop;
            if (s != null && s.CanStop) { into.Add(s); if (!s.Holds) return; }
            for (int i = 0, n = VisualTreeHelper.GetChildrenCount(at); i < n; i++) Stops(VisualTreeHelper.GetChild(at, i), into);
        }
        public static T Above<T>(DependencyObject d) where T : class
        {
            while (d != null) { var t = d as T; if (t != null) return t; d = VisualTreeHelper.GetParent(d) ?? LogicalTreeHelper.GetParent(d); }
            return null;
        }
        public static Rect Where(FrameworkElement e, Visual root)
        {
            try { return e.TransformToAncestor(root).TransformBounds(new Rect(0, 0, e.ActualWidth, e.ActualHeight)); }
            catch (InvalidOperationException) { return Rect.Empty; }
        }
    }

    // ---- Something the keyboard and the controller can be on ------------------------------------------------------
    class Stop : Border
    {
        public bool CanStop = true, Holds;         // Holds: there are more stops inside
        public string Say = "";                    // its name, for screen readers and the tests
        public event Action Click;
        protected bool over, down, mark;
        protected bool Presses = true;             // a click with the mouse is a press

        public Stop()
        {
            Focusable = true; FocusVisualStyle = null; SnapsToDevicePixels = true; Background = Ui.None;
            BorderThickness = new Thickness(1.5); BorderBrush = Ui.None; CornerRadius = new CornerRadius(6);
        }
        public bool Marked { get { return mark; } }
        public void Mark(bool on) { if (mark == on) return; mark = on; Look(); }
        // Left and right change a value, Ok presses. False: not for me.
        public virtual bool On(NavKey k) { if (k != NavKey.Ok || Click == null) return false; Press(); return true; }
        public void Press() { var c = Click; if (c != null) c(); }
        protected virtual void Look() { BorderBrush = mark ? Ui.Text : Ui.None; }

        protected override void OnMouseEnter(MouseEventArgs e) { base.OnMouseEnter(e); over = true; Look(); }
        protected override void OnMouseLeave(MouseEventArgs e) { base.OnMouseLeave(e); over = false; down = false; Look(); }
        protected override void OnMouseLeftButtonDown(MouseButtonEventArgs e)
        {
            base.OnMouseLeftButtonDown(e);
            if (!Presses) return;
            down = true; e.Handled = true;
            var s = Ui.Above<Shell>(this); if (s != null) s.Put(this, false);
        }
        protected override void OnMouseLeftButtonUp(MouseButtonEventArgs e)
        {
            base.OnMouseLeftButtonUp(e);
            if (!Presses || !down) return;
            down = false; e.Handled = true; Press();
        }
        protected override AutomationPeer OnCreateAutomationPeer() { return new Peer(this); }

        class Peer : FrameworkElementAutomationPeer, IInvokeProvider
        {
            readonly Stop s;
            public Peer(Stop s) : base(s) { this.s = s; }
            protected override string GetNameCore() { return s.Say; }
            protected override string GetClassNameCore() { return s.GetType().Name; }
            protected override AutomationControlType GetAutomationControlTypeCore() { return s.Kind; }
            public override object GetPattern(PatternInterface p) { return p == PatternInterface.Invoke && s.Click != null ? this : base.GetPattern(p); }
            public void Invoke() { s.Dispatcher.BeginInvoke(DispatcherPriority.Input, new Action(s.Press)); }
        }
        protected virtual AutomationControlType Kind { get { return AutomationControlType.Button; } }
    }

    // ---- A button: a word or two -----------------------------------------------------------------------------------
    enum Look2 { Plain, Main, Text, Light, Ink }

    class Btn : Stop
    {
        readonly Look2 look;
        readonly TextBlock text;
        public Btn(string s, Look2 l)
        {
            look = l; Say = s; Cursor = Cursors.Hand;
            Height = 34; MinWidth = l == Look2.Text ? 0 : 84; Padding = new Thickness(l == Look2.Text ? 8 : 16, 0, l == Look2.Text ? 8 : 16, 1);
            text = Ui.Label(s, 14, Ui.Text); text.HorizontalAlignment = HorizontalAlignment.Center;
            if (l == Look2.Main || l == Look2.Light || l == Look2.Ink) text.FontWeight = FontWeights.SemiBold;
            if (l == Look2.Light) text.Foreground = Ui.Bg;
            Child = text;
            VerticalAlignment = VerticalAlignment.Center;
            Look();
        }
        public Btn(string s, Look2 l, Action a) : this(s, l) { Click += a; }
        public string Words { get { return text.Text; } set { text.Text = value; Say = value; } }
        public bool Active { get { return IsEnabled; } set { IsEnabled = value; Opacity = value ? 1 : 0.45; } }
        protected override void Look()
        {
            base.Look();
            bool hot = over || mark;
            Background = look == Look2.Main ? (hot ? Ui.RedHot : Ui.Red) : look == Look2.Text ? (hot ? Ui.Card : Ui.None) : look == Look2.Light ? (hot ? Brushes.White : Ui.Text) : look == Look2.Ink ? (hot ? Ui.Hot : Paper.Ink) : hot ? Ui.Hot : Ui.Card;
            if (text != null && look == Look2.Text) text.Foreground = hot ? Ui.Text : Ui.Dim;
        }
    }

    // A small round drawing that can be pressed (close, remove, more).
    class IconBtn : Stop
    {
        readonly Path icon;
        public Brush HotBack = Ui.Hot;
        Brush paper;
        public Brush Paper { set { paper = value; HotBack = Ui.Veil; Look(); } }      // it lies on coloured paper: what is written there
        public IconBtn(string data, string say, double size, Action a)
        {
            Say = say; Cursor = Cursors.Hand; Width = size; Height = size; VerticalAlignment = VerticalAlignment.Center;
            icon = Ui.Icon(data, Ui.Dim, data == Ui.Dots ? 2.4 : 1.3); Child = icon;
            if (a != null) Click += a;
        }
        protected override void Look()
        {
            base.Look();
            Background = over || mark ? HotBack : Ui.None;
            if (icon != null) { icon.Stroke = paper ?? (over || mark ? Ui.Text : Ui.Dim); icon.Opacity = paper != null && !over && !mark ? 0.8 : 1; }
        }
    }

    // ---- A tab, and an entry of the list at the left ---------------------------------------------------------------
    enum TabLook { Top, Label, Side }
    class Tab : Stop
    {
        readonly TextBlock text;
        readonly TabLook look;
        readonly Border bar;
        bool on;
        public string Id;
        public Tab(string id, string s, bool side) : this(id, s, side ? TabLook.Side : TabLook.Top) { }
        public Tab(string id, string s, TabLook l)
        {
            Id = id; Say = s; look = l; Cursor = Cursors.Hand;
            if (l == TabLook.Side) { text = Ui.Label(s, 14.5, Ui.Dim); Height = 40; Padding = new Thickness(14, 0, 10, 1); Child = text; Margin = new Thickness(0, 0, 0, 4); }
            else if (l == TabLook.Label) { text = Ui.Label(s, 14, Paper.Cream); text.FontWeight = FontWeights.SemiBold; Height = 34; CornerRadius = new CornerRadius(17); Padding = new Thickness(15, 0, 15, 1); Child = text; Margin = new Thickness(0, 0, 8, 0); }
            else
            {
                text = Ui.Big(s.ToUpper(System.Globalization.CultureInfo.CurrentCulture), 18.5, Ui.Text); Height = 40; Padding = new Thickness(13, 0, 13, 0);
                var g = new Grid();
                bar = new Border { Height = 3, Background = Ui.Text, CornerRadius = new CornerRadius(1.5), VerticalAlignment = VerticalAlignment.Bottom, Visibility = Visibility.Hidden };
                g.Children.Add(text); g.Children.Add(bar); Child = g;
            }
            Look();
        }
        public bool Selected { get { return on; } set { on = value; Look(); } }
        bool dark;
        public bool Dark { get { return dark; } set { dark = value; Padding = new Thickness(12.5, 0, 12.5, 1); Margin = new Thickness(0, 0, 6, 0); Look(); } }      // the label lies on the dark page, not on paper
        protected override void Look()
        {
            base.Look();
            if (text == null) return;
            if (look == TabLook.Top) { text.Opacity = on || over || mark ? 1 : 0.72; bar.Visibility = on ? Visibility.Visible : Visibility.Hidden; return; }
            if (look == TabLook.Label) { Background = on ? Paper.Cream : Dark ? (over || mark ? Ui.Hot : Ui.Card) : over || mark ? Ui.Veil2 : Ui.Veil; text.Foreground = on ? Paper.Ink : Paper.Cream; return; }
            text.Foreground = on || over || mark ? Ui.Text : Ui.Dim; text.FontWeight = on ? FontWeights.SemiBold : FontWeights.Normal;
            Background = on ? Ui.Side : over || mark ? Ui.Card : Ui.None;
        }
        protected override AutomationControlType Kind { get { return AutomationControlType.TabItem; } }
    }

    // ---- What stands at the right of a row -------------------------------------------------------------------------
    abstract class Value : Border
    {
        public abstract bool On(NavKey k);          // left, right, Ok
        public virtual string Says { get { return ""; } }
        public virtual void Mark(bool on) { }      // the row it stands in is the current stop
        public virtual bool Walks(NavKey k) { return false; }   // left or right goes to another place inside it
        protected Value() { VerticalAlignment = VerticalAlignment.Center; HorizontalAlignment = HorizontalAlignment.Right; }
    }

    class Switch : Value
    {
        bool on;
        readonly Border knob;
        readonly TranslateTransform at = new TranslateTransform();
        public event Action<bool> Changed;
        public Switch(bool v)
        {
            Width = 44; Height = 24; CornerRadius = new CornerRadius(12); Cursor = Cursors.Hand;
            knob = new Border { Width = 16, Height = 16, CornerRadius = new CornerRadius(8), HorizontalAlignment = HorizontalAlignment.Left, Margin = new Thickness(4, 0, 0, 0), RenderTransform = at };
            Child = knob; on = v; Show(false);
        }
        public bool Value { get { return on; } set { if (on != value) { on = value; Show(true); } } }
        void Show(bool move)
        {
            Background = on ? Ui.Red : Ui.Off; knob.Background = on ? Ui.Text : Ui.Knob;
            double x = on ? 20 : 0;
            if (Ui.Still || !move) { at.BeginAnimation(TranslateTransform.XProperty, null); at.X = x; }
            else at.BeginAnimation(TranslateTransform.XProperty, new DoubleAnimation(x, TimeSpan.FromMilliseconds(130)) { EasingFunction = new CubicEase { EasingMode = EasingMode.EaseOut } });
        }
        void Flip() { on = !on; Show(true); var c = Changed; if (c != null) c(on); }
        public override bool On(NavKey k)
        {
            if (k == NavKey.Ok || (k == NavKey.Left && on) || (k == NavKey.Right && !on)) { Flip(); return true; }
            return k == NavKey.Left || k == NavKey.Right;
        }
        public override string Says { get { return on ? "1" : "0"; } }
        protected override void OnMouseLeftButtonUp(MouseButtonEventArgs e) { base.OnMouseLeftButtonUp(e); e.Handled = true; Flip(); }
    }

    // The same as wide as every other value: the word at the left, the switch at the right.
    class OnOff : Value
    {
        public readonly Switch S;
        readonly TextBlock word; readonly string on, off;
        public OnOff(bool v, string on, string off)
        {
            this.on = on; this.off = off;
            S = new Switch(v) { IsHitTestVisible = false }; Width = Ui.Col; Height = 34; CornerRadius = new CornerRadius(6); Background = Ui.Card; Cursor = Cursors.Hand; Padding = new Thickness(12, 0, 8, 0);
            word = Ui.Label(v ? on : off, 14, v ? Ui.Text : Ui.Dim);
            var g = new Grid(); g.Children.Add(word); g.Children.Add(S); Child = g;
            S.Changed += delegate (bool now) { word.Text = now ? on : off; word.Foreground = now ? Ui.Text : Ui.Dim; };
            MouseEnter += delegate { Background = Ui.Hot; };
            MouseLeave += delegate { Background = Ui.Card; };
        }
        public override bool On(NavKey k) { return S.On(k); }
        public override string Says { get { return S.Says; } }
        protected override void OnMouseLeftButtonUp(MouseButtonEventArgs e) { base.OnMouseLeftButtonUp(e); e.Handled = true; S.On(NavKey.Ok); }
    }

    // Two to four short values beside each other, the chosen one lit.
    class Segments : Value
    {
        readonly List<Border> cells = new List<Border>();
        readonly string[] names;
        int at;
        public event Action<int> Changed;
        public Segments(string[] names, int chosen)
        {
            this.names = names; at = chosen;
            Background = Ui.Card; CornerRadius = new CornerRadius(6); Height = 34; Padding = new Thickness(3);
            var g = new Grid();
            Width = Ui.Col;
            for (int i = 0; i < names.Length; i++)
            {
                int k = i;
                g.ColumnDefinitions.Add(new ColumnDefinition());
                var c = new Border { CornerRadius = new CornerRadius(4), Cursor = Cursors.Hand, Child = Ui.Label(names[i], 13.5, Ui.Dim) };
                ((TextBlock)c.Child).HorizontalAlignment = HorizontalAlignment.Center;
                c.MouseEnter += delegate { if (k != at) ((TextBlock)c.Child).Foreground = Ui.Text; };
                c.MouseLeave += delegate { if (k != at) ((TextBlock)c.Child).Foreground = Ui.Dim; };
                c.MouseLeftButtonUp += delegate (object s, MouseButtonEventArgs e) { e.Handled = true; Pick(k); };
                Grid.SetColumn(c, i); g.Children.Add(c); cells.Add(c);
            }
            Child = g; Show();
        }
        // They have room beside each other in the width every value has.
        public static bool Fit(IList<string> names)
        {
            double w = 0;
            foreach (string n in names) { var t = Ui.Bold(n, 13.5, Ui.Text); t.Measure(new Size(double.PositiveInfinity, double.PositiveInfinity)); w = Math.Max(w, t.DesiredSize.Width); }
            return names.Count <= 5 && (w + 12) * names.Count + 6 <= Ui.Col;
        }
        // (A name with "..." asks for something, such as a file: picked again, it asks again.)
        public int Count { get { return names.Length; } }
        public string[] Names { get { return names; } }
        public int Chosen { get { return at; } set { at = value; Show(); } }
        void Show()
        {
            for (int i = 0; i < cells.Count; i++)
            {
                bool on = i == at; var t = (TextBlock)cells[i].Child;
                cells[i].Background = on ? Ui.Red : Ui.None; t.Foreground = on ? Ui.Text : Ui.Dim; t.FontWeight = on ? FontWeights.SemiBold : FontWeights.Normal;
            }
        }
        void Pick(int i) { if (i < 0 || i >= names.Length || (i == at && !names[i].EndsWith("..."))) return; at = i; Show(); var c = Changed; if (c != null) c(i); }
        public override bool On(NavKey k)
        {
            if (k == NavKey.Left) { if (at > 0) Pick(at - 1); else if (at < 0) Pick(0); return true; }
            if (k == NavKey.Right) { Pick(at + 1); return true; }
            if (k == NavKey.Ok) { Pick((at + 1) % names.Length); return true; }
            return false;
        }
        public override string Says { get { return at >= 0 && at < names.Length ? names[at] : ""; } }
    }

    // A value out of a longer list. The list opens inside the window (Shell.OpenList).
    class Drop : Value
    {
        string[] names;
        int at;
        readonly TextBlock text;
        public string Empty = "";                    // shown when none of the list is chosen
        public event Action<int> Changed;
        public Func<string[]> Fill;                  // the list, when it is only known once it opens
        public Drop(string[] names, int chosen, string empty)
        {
            this.names = names; at = chosen; Empty = empty ?? "";
            Background = Ui.Card; CornerRadius = new CornerRadius(6); Height = 34; Width = Ui.Col; Cursor = Cursors.Hand; Padding = new Thickness(12, 0, 10, 1);
            var d = new DockPanel();
            var ch = Ui.Icon(Ui.Down, Ui.Dim, 1.3); DockPanel.SetDock(ch, Dock.Right); d.Children.Add(ch);
            text = Ui.Label("", 14, Ui.Text); d.Children.Add(text);
            Child = d; Show();
            MouseEnter += delegate { Background = Ui.Hot; };
            MouseLeave += delegate { Background = Ui.Card; };
        }
        public int Chosen { get { return at; } set { at = value; Show(); } }
        public string[] Names { get { return names; } }
        public void Set(string[] n, int chosen) { names = n; at = chosen; Show(); }
        void Show() { text.Text = at >= 0 && at < names.Length ? names[at] : Empty; }
        void Pick(int i) { if (i < 0 || i >= names.Length || (i == at && !names[i].EndsWith("..."))) return; at = i; Show(); var c = Changed; if (c != null) c(i); }
        public void Open()
        {
            var s = Ui.Above<Shell>(this);
            if (s == null) return;
            if (Fill != null) names = Fill();
            s.OpenList(this, names, at, Pick);
        }
        public override bool On(NavKey k)
        {
            if (k == NavKey.Left) { Pick(at < 0 ? 0 : at - 1); return true; }
            if (k == NavKey.Right) { Pick(at + 1); return true; }
            if (k == NavKey.Ok) { Open(); return true; }
            return false;
        }
        public override string Says { get { return text.Text; } }
        protected override void OnMouseLeftButtonUp(MouseButtonEventArgs e) { base.OnMouseLeftButtonUp(e); e.Handled = true; Open(); }
    }

    // A number on a line.
    class Slide : Value
    {
        readonly double min, max, step;
        double v;
        readonly Func<double, string> say;
        readonly TextBlock text;
        readonly Grid rail;
        readonly Border fill;
        readonly Ellipse knob;
        const double W = Ui.Col - 76;
        public event Action<double> Changed;
        public Slide(double min, double max, double step, double v, Func<double, string> say)
        {
            this.min = min; this.max = max; this.step = step; this.say = say;
            Width = Ui.Col; Height = 34; Background = Ui.None; Cursor = Cursors.Hand;
            var d = new DockPanel();
            text = Ui.Label("", 14, Ui.Text); text.Width = 70; text.TextAlignment = TextAlignment.Right; DockPanel.SetDock(text, Dock.Right); d.Children.Add(text);
            rail = new Grid { Width = W, Height = 34, Background = Ui.None, HorizontalAlignment = HorizontalAlignment.Left };
            rail.Children.Add(new Border { Height = 4, CornerRadius = new CornerRadius(2), Background = Ui.Off });
            fill = new Border { Height = 4, CornerRadius = new CornerRadius(2), Background = Ui.Red, HorizontalAlignment = HorizontalAlignment.Left }; rail.Children.Add(fill);
            knob = new Ellipse { Width = 14, Height = 14, Fill = Ui.Text, HorizontalAlignment = HorizontalAlignment.Left }; rail.Children.Add(knob);
            d.Children.Add(rail); Child = d;
            this.v = Fit(v); Show();
            rail.MouseLeftButtonDown += delegate (object s, MouseButtonEventArgs e) { rail.CaptureMouse(); To(e.GetPosition(rail).X); e.Handled = true; };
            rail.MouseMove += delegate (object s, MouseEventArgs e) { if (rail.IsMouseCaptured) To(e.GetPosition(rail).X); };
            rail.MouseLeftButtonUp += delegate (object s, MouseButtonEventArgs e) { rail.ReleaseMouseCapture(); e.Handled = true; };
        }
        double Fit(double x) { return Math.Max(min, Math.Min(max, min + Math.Round((x - min) / step) * step)); }
        void To(double x) { Take(min + (max - min) * (x - 7) / (W - 14)); }
        void Take(double x) { x = Fit(x); if (Math.Abs(x - v) < step / 100) return; v = x; Show(); var c = Changed; if (c != null) c(v); }
        public double Now { get { return v; } set { v = Fit(value); Show(); } }
        void Show()
        {
            double p = max > min ? (v - min) / (max - min) : 0;
            knob.Margin = new Thickness(p * (W - 14), 0, 0, 0); fill.Width = 7 + p * (W - 14); text.Text = say(v);
        }
        public override bool On(NavKey k)
        {
            if (k == NavKey.Left) { Take(v - step); return true; }
            if (k == NavKey.Right) { Take(v + step); return true; }
            return false;
        }
        public override string Says { get { return text.Text; } }
    }

    // Words only: there is nothing to choose.
    class Fact : Value
    {
        readonly TextBlock t;
        public Fact(string s) { t = Ui.Label(s, 14, Ui.Dim); t.TextTrimming = TextTrimming.CharacterEllipsis; t.Margin = new Thickness(12, 0, 12, 0); Child = t; Height = 34; Width = Ui.Col; t.VerticalAlignment = VerticalAlignment.Center; }
        public override bool On(NavKey k) { return false; }
        public override string Says { get { return t.Text; } }
    }

    // One or more buttons at the right of a row; left and right go through them.
    class Buttons : Value
    {
        public readonly List<Btn> List = new List<Btn>();
        int at;
        public Buttons(params Btn[] b)
        {
            var p = new StackPanel { Orientation = Orientation.Horizontal };
            foreach (var x in b) { x.CanStop = false; x.Margin = new Thickness(p.Children.Count == 0 ? 0 : 8, 0, 0, 0); p.Children.Add(x); List.Add(x); }
            Child = p;
        }
        public override void Mark(bool on) { for (int i = 0; i < List.Count; i++) List[i].Mark(on && i == at && List.Count > 1); }
        public override bool On(NavKey k)
        {
            if (k == NavKey.Ok) { if (List[at].IsEnabled) List[at].Press(); return true; }
            int to = at + (k == NavKey.Left ? -1 : 1);
            if (k != NavKey.Left && k != NavKey.Right) return false;
            if (to < 0 || to >= List.Count) return true;
            List[at].Mark(false); at = to; List[at].Mark(true); return true;
        }
        public override string Says { get { return List[at].Say; } }
    }

    // ---- A row: a name at the left, a value at the right ------------------------------------------------------------
    class Row : Stop
    {
        public readonly TextBlock Name1;
        public readonly TextBlock Under;            // a second, small line: only for things (a mod, a save), never for a setting
        public readonly Value V;
        readonly Border pic;
        readonly IconBtn undo;
        public Action Undo;                         // back to how it comes: the round arrow, Delete, X or the square button
        public string Id = "";
        public Row(string name, string under, Value v)
        {
            Say = name; V = v; Presses = v is Goes; if (Presses) { Cursor = Cursors.Hand; Click += delegate { ((Goes)V).Do(); }; }
            CornerRadius = new CornerRadius(6);
            MinHeight = under == null ? 52 : 64; Padding = new Thickness(12, 0, 12, 0); Margin = new Thickness(-13.5, 0, -13.5, 0);
            var g = new Grid();
            g.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });
            g.ColumnDefinitions.Add(new ColumnDefinition());
            g.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });
            pic = new Border { Width = 92, Height = 52, CornerRadius = new CornerRadius(5), Background = Ui.Card, Margin = new Thickness(0, 6, 14, 6), Visibility = Visibility.Collapsed }; g.Children.Add(pic);
            Name1 = Ui.Label(name, 15, Ui.Text);
            var left = new StackPanel { VerticalAlignment = VerticalAlignment.Center, Margin = new Thickness(0, 0, 20, 0) };
            left.Children.Add(Name1);
            if (under != null) { Under = Ui.Label(under, 12.5, Ui.Dim); Under.Margin = new Thickness(0, 3, 0, 0); left.Children.Add(Under); }
            Grid.SetColumn(left, 1); g.Children.Add(left);
            g.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });
            undo = new IconBtn(Ui.Again, T.Get("b.undo"), 34, delegate { Back(); }) { Margin = new Thickness(0, 0, 8, 0), Visibility = Visibility.Collapsed, CanStop = false };
            Grid.SetColumn(undo, 2); g.Children.Add(undo);
            if (v != null) { Grid.SetColumn(v, 3); g.Children.Add(v); }
            Child = g;
        }
        // A small picture before the name; null: the empty place for one.
        public void Picture(ImageSource b) { pic.Visibility = Visibility.Visible; if (b != null) pic.Background = new ImageBrush(b) { Stretch = Stretch.UniformToFill }; }
        // The same for a square one; on: false: not had yet, so paler.
        public void Icon(ImageSource b, bool on) { pic.Width = pic.Height = 48; pic.Margin = new Thickness(0, 7, 14, 7); Picture(b); if (!on) { pic.Opacity = 0.35; Name1.Foreground = Ui.Dim; } }
        public bool Changed { get { return undo.Visibility == Visibility.Visible; } set { undo.Visibility = value ? Visibility.Visible : Visibility.Collapsed; } }
        public IconBtn Arrow { get { return undo; } }
        bool Back() { if (Undo == null || !Changed) return false; Undo(); return true; }
        protected override void Look()
        {
            base.Look();
            Background = mark ? Ui.Side : over && Presses ? Ui.Card : Ui.None;
            if (V != null) V.Mark(mark);
        }
        public override bool On(NavKey k)
        {
            if (k == NavKey.Undo) return Back();
            if (V != null && V.On(k)) return true;
            return base.On(k);
        }
        protected override AutomationControlType Kind { get { return AutomationControlType.ListItem; } }
    }

    // ---- A line to type in -------------------------------------------------------------------------------------------
    class Field : Stop
    {
        public readonly TextBox Box;
        readonly TextBlock hint;
        public event Action<string> Typed;           // at every letter
        public event Action<string> Done;            // Enter, or left
        public event Action Entered;                 // Enter
        string was;
        public Field(string text, string hint1, int max)
        {
            Say = hint1; Presses = false; Height = 38; Background = Ui.Card; CornerRadius = new CornerRadius(6); Padding = new Thickness(10, 0, 10, 0); Cursor = Cursors.IBeam;
            Box = new TextBox { Text = text, MaxLength = max, Background = Ui.None, BorderThickness = new Thickness(0), Foreground = Ui.Text, CaretBrush = Ui.Text, SelectionBrush = Ui.Red,
                                FontSize = 14, VerticalAlignment = VerticalAlignment.Center, FocusVisualStyle = null, Padding = new Thickness(0) };
            hint = Ui.Label(hint1, 14, Ui.Dim); hint.IsHitTestVisible = false; hint.Margin = new Thickness(3, 0, 0, 1);
            var g = new Grid(); g.Children.Add(Box); g.Children.Add(hint); Child = g;
            was = text;
            Hint();
            Box.TextChanged += delegate { Hint(); var t = Typed; if (t != null) t(Box.Text); };
            Box.GotKeyboardFocus += delegate { was = Box.Text; Look(); };
            Box.LostKeyboardFocus += delegate { Look(); End(); };
            MouseLeftButtonDown += delegate (object s, MouseButtonEventArgs e) { Box.Focus(); e.Handled = true; };
        }
        void Hint() { hint.Visibility = Box.Text == "" ? Visibility.Visible : Visibility.Collapsed; }
        void End() { if (Box.Text == was) return; was = Box.Text; var d = Done; if (d != null) d(Box.Text); }
        public void Finish() { End(); }
        public override bool On(NavKey k)
        {
            if (k != NavKey.Ok) return false;
            if (Box.IsKeyboardFocused) { End(); var e = Entered; if (e != null) e(); } else { Box.Focus(); Box.SelectAll(); }
            return true;
        }
        protected override AutomationControlType Kind { get { return AutomationControlType.Edit; } }
    }
    class FieldValue : Value
    {
        public readonly Field F;
        public FieldValue(Field f, double w) { F = f; f.CanStop = false; f.Height = 37; f.Margin = new Thickness(-1.5); Width = w; Height = 34; Child = f; }
        public override bool On(NavKey k) { return k == NavKey.Ok && F.On(k); }
        public override string Says { get { return F.Box.Text; } }
    }

    // ---- A list that moves up and down, with a thin bar ----------------------------------------------------------------
    class Scroll : Grid
    {
        public readonly ScrollViewer View; public double Above;      // what lies over its top
        readonly Border bar;
        public Scroll(UIElement content)
        {
            View = new ScrollViewer { VerticalScrollBarVisibility = ScrollBarVisibility.Hidden, HorizontalScrollBarVisibility = ScrollBarVisibility.Disabled, Content = content, Focusable = false,
                                      PanningMode = PanningMode.VerticalOnly };
            bar = new Border { Width = 4, CornerRadius = new CornerRadius(2), Background = Ui.Off, HorizontalAlignment = HorizontalAlignment.Right, VerticalAlignment = VerticalAlignment.Top, Visibility = Visibility.Collapsed };
            Children.Add(View); Children.Add(bar);
            View.ScrollChanged += delegate { Place(); };
            double from = 0, start = 0;
            bar.MouseLeftButtonDown += delegate (object s, MouseButtonEventArgs e) { bar.CaptureMouse(); from = e.GetPosition(this).Y; start = View.VerticalOffset; e.Handled = true; };
            bar.MouseMove += delegate (object s, MouseEventArgs e) { if (bar.IsMouseCaptured && View.ViewportHeight > 0) View.ScrollToVerticalOffset(start + (e.GetPosition(this).Y - from) * View.ExtentHeight / View.ViewportHeight); };
            bar.MouseLeftButtonUp += delegate { bar.ReleaseMouseCapture(); };
        }
        protected override Size ArrangeOverride(Size s) { var r = base.ArrangeOverride(s); Place(); return r; }
        void Place()
        {
            double h = View.ViewportHeight, all = View.ExtentHeight;
            bar.Visibility = all > h + 1 && h > 0 ? Visibility.Visible : Visibility.Collapsed;
            if (all <= h + 1 || h <= 0) return;
            bar.Height = Math.Max(28, h * h / all);
            bar.Margin = new Thickness(0, (h - bar.Height) * View.VerticalOffset / (all - h), 0, 0);
        }
        // The element whole in view, with a little air.
        public void Show(FrameworkElement e)
        {
            var c = View.Content as Visual;
            if (c == null) return;
            Rect r = Ui.Where(e, c);
            if (r.IsEmpty) return;
            var f = c as FrameworkElement; if (f != null) r.Y += f.Margin.Top;           // what lies above the first of it scrolls too
            if (r.Top < View.VerticalOffset + 8 + Above) View.ScrollToVerticalOffset(Math.Max(0, r.Top - 40 - Above));
            else if (r.Bottom > View.VerticalOffset + View.ViewportHeight - 8) View.ScrollToVerticalOffset(r.Bottom - View.ViewportHeight + 40);
        }
    }
}
