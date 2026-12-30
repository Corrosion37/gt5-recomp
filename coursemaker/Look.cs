// GT5 Course Maker: colours, type and the few controls the window is made of. The same family as the launcher: near-black,
// white, one red, titles in condensed Bahnschrift, coloured paper where something is drawn.
using System;
using System.Collections.Generic;
using System.IO;
using System.Windows;
using System.Windows.Automation;
using System.Windows.Automation.Peers;
using System.Windows.Controls;
using System.Windows.Input;
using System.Windows.Media;
using System.Windows.Media.Animation;
using System.Windows.Media.Imaging;

namespace Gt5CourseMaker
{
    static class Ui
    {
        // Thin dark scroll bars.
        public static void Bars(FrameworkElement e)
        {
            const string X = "<Style xmlns='http://schemas.microsoft.com/winfx/2006/xaml/presentation' xmlns:x='http://schemas.microsoft.com/winfx/2006/xaml' TargetType='ScrollBar'><Setter Property='Width' Value='12'/><Setter Property='MinWidth' Value='12'/><Setter Property='Template'><Setter.Value><ControlTemplate TargetType='ScrollBar'><Grid Background='Transparent'><Track x:Name='PART_Track' IsDirectionReversed='True'><Track.DecreaseRepeatButton><RepeatButton Command='ScrollBar.PageUpCommand' Opacity='0' Focusable='False'/></Track.DecreaseRepeatButton><Track.IncreaseRepeatButton><RepeatButton Command='ScrollBar.PageDownCommand' Opacity='0' Focusable='False'/></Track.IncreaseRepeatButton><Track.Thumb><Thumb><Thumb.Template><ControlTemplate TargetType='Thumb'><Border x:Name='B' Background='#3C3833' CornerRadius='3' Margin='3,2'/><ControlTemplate.Triggers><Trigger Property='IsMouseOver' Value='True'><Setter TargetName='B' Property='Background' Value='#6A645B'/></Trigger></ControlTemplate.Triggers></ControlTemplate></Thumb.Template></Thumb></Track.Thumb></Track></Grid></ControlTemplate></Setter.Value></Setter></Style>";
            try { e.Resources[typeof(System.Windows.Controls.Primitives.ScrollBar)] = System.Windows.Markup.XamlReader.Parse(X); } catch { }
        }
        public static readonly Color CBg = Rgb(0x141311), CCard = Rgb(0x22201D), CHot = Rgb(0x302D29), CLine = Rgb(0x2A2724), CText = Rgb(0xF6F0E4), CDim = Rgb(0xA9A195), CRed = Rgb(0xD6372A), CRedHot = Rgb(0xEA4A3A);
        public static readonly Color CPaper = Rgb(0xE7DCC1), CInk = Rgb(0x26272A), CPetrol = Rgb(0x1B525B);
        public static readonly Brush Bg = Fix(CBg), Card = Fix(CCard), Hot = Fix(CHot), Line = Fix(CLine), Text = Fix(CText), Dim = Fix(CDim), Red = Fix(CRed), RedHot = Fix(CRedHot), White = Fix(CText), Black = Fix(Colors.Black),
                                     Paper = Fix(CPaper), Ink = Fix(CInk), Petrol = Fix(CPetrol), Clear = Brushes.Transparent, Glass = Fix(Color.FromArgb(212, 24, 22, 20)), Slate = Fix(Color.FromArgb(250, 0x22, 0x20, 0x1D)), GlassHot = Fix(Color.FromArgb(235, 0x3C, 0x38, 0x33)), Off = Fix(Rgb(0x3C3833)), Knob = Fix(Rgb(0xB8B0A3));
        public static readonly FontFamily Font = new FontFamily("Segoe UI Variable Text, Segoe UI, Microsoft YaHei UI");
        public static readonly FontFamily Head = new FontFamily("Bahnschrift, Segoe UI Variable Display, Segoe UI, Microsoft YaHei UI");
        public static bool Still;                      // pictures: nothing moves

        public static Color Rgb(int v) { return Color.FromRgb((byte)(v >> 16), (byte)(v >> 8), (byte)v); }
        public static Brush Fix(Color c) { var b = new SolidColorBrush(c); b.Freeze(); return b; }
        public static Pen Line2(Color c, double w) { var p = new Pen(Fix(c), w) { LineJoin = PenLineJoin.Round, StartLineCap = PenLineCap.Round, EndLineCap = PenLineCap.Round }; p.Freeze(); return p; }

        public static TextBlock Label(string s, double size, Brush b) { return new TextBlock { Text = s, FontSize = size, Foreground = b, FontFamily = Font, TextTrimming = TextTrimming.CharacterEllipsis, VerticalAlignment = VerticalAlignment.Center }; }
        public static TextBlock Bold(string s, double size, Brush b) { var t = Label(s, size, b); t.FontWeight = FontWeights.SemiBold; return t; }
        public static TextBlock Title(string s, double size, Brush b) { var t = Label(s, size, b); t.FontFamily = Head; t.FontWeight = FontWeights.Bold; t.FontStretch = FontStretches.Condensed; return t; }
        public static FormattedText Write(string s, double size, Brush b, bool head) { return new FormattedText(s, System.Globalization.CultureInfo.CurrentUICulture, FlowDirection.LeftToRight, head ? new Typeface(Head, FontStyles.Normal, FontWeights.Bold, FontStretches.Condensed) : new Typeface(Font, FontStyles.Normal, FontWeights.SemiBold, FontStretches.Normal), size, b); }

        // Drawn on a 24 x 24 grid with a pen; "f:" in front of a part: filled.
        static readonly Dictionary<string, string> Icons = new Dictionary<string, string>
        {
            { "draw", "M4,20 L5.2,15.4 L16.4,4.2 a1.6,1.6 0 0 1 2.3,0 L19.8,5.3 a1.6,1.6 0 0 1 0,2.3 L8.6,18.8 Z M14,6.6 L17.4,10" },
            { "shape", "M4,18 C4,9 9,6.5 12,10.5 S20,13 20,5|f:M12,8.4 a2.3,2.3 0 1 0 0.01,0 Z" },
            { "width", "M8,4 V20 M16,4 V20 M5.4,9.4 L2.8,12 L5.4,14.6 M18.6,9.4 L21.2,12 L18.6,14.6 M2.8,12 H8 M16,12 H21.2" },
            { "hills", "M3,18 C6.5,18 7,8 11,8 S14,14.5 17,14.5 S20,11.5 21,10.5 M3,21 H21" },
            { "pieces", "M4,4 H10.4 V10.4 H4 Z M13.6,4 H20 V10.4 H13.6 Z M4,13.6 H10.4 V20 H4 Z M16.8,13.2 V20.4 M13.2,16.8 H20.4" },
            { "place", "M3,19 L9,8 L12.6,14 L14.8,10.6 L21,19 Z M16.6,6.6 a1.9,1.9 0 1 0 0.01,0" },
            { "undo", "M8.5,5 L4.5,9 L8.5,13 M4.5,9 H14 a5.2,5.2 0 0 1 0,10.4 H9" }, { "redo", "M15.5,5 L19.5,9 L15.5,13 M19.5,9 H10 a5.2,5.2 0 0 0 0,10.4 H15" },
            { "back", "M14.5,5 L7.5,12 L14.5,19" }, { "more", "f:M5,10.4 a1.6,1.6 0 1 0 0.01,0 Z M12,10.4 a1.6,1.6 0 1 0 0.01,0 Z M19,10.4 a1.6,1.6 0 1 0 0.01,0 Z" },
            { "close", "M6,6 L18,18 M18,6 L6,18" }, { "check", "M5,12.6 L10,17.4 L19.4,7" }, { "play", "f:M8,5.4 L18.6,12 L8,18.6 Z" }, { "pause", "f:M7,5.5 H10.4 V18.5 H7 Z M13.6,5.5 H17 V18.5 H13.6 Z" },
            { "bin", "M5,7 H19 M9.6,7 V4.6 H14.4 V7 M7,7 L7.8,19.6 H16.2 L17,7 M10.4,10.4 V16.4 M13.6,10.4 V16.4" }, { "dice", "M5,5 H19 V19 H5 Z|f:M8.7,7.5 a1.2,1.2 0 1 0 0.01,0 Z M15.3,7.5 a1.2,1.2 0 1 0 0.01,0 Z M12,10.8 a1.2,1.2 0 1 0 0.01,0 Z M8.7,14.1 a1.2,1.2 0 1 0 0.01,0 Z M15.3,14.1 a1.2,1.2 0 1 0 0.01,0 Z" },
            { "sun", "M12,8 a4,4 0 1 0 0.01,0 M12,2.8 V4.6 M12,19.4 V21.2 M2.8,12 H4.6 M19.4,12 H21.2 M5.5,5.5 L6.8,6.8 M17.2,17.2 L18.5,18.5 M18.5,5.5 L17.2,6.8 M6.8,17.2 L5.5,18.5" },
            { "rain", "M7,14.5 a3.7,3.7 0 0 1 0.2,-7.3 a5,5 0 0 1 9.4,1.1 a3.2,3.2 0 0 1 0.4,6.2 Z M8.4,17.6 L7.4,20.4 M12.4,17.6 L11.4,20.4 M16.4,17.6 L15.4,20.4" },
            { "snow", "M12,3.4 V20.6 M4.6,7.7 L19.4,16.3 M19.4,7.7 L4.6,16.3 M9.8,4.8 L12,7 L14.2,4.8 M9.8,19.2 L12,17 L14.2,19.2" },
            { "moon", "M19.4,14.6 A8,8 0 1 1 9.6,4.6 A6.4,6.4 0 0 0 19.4,14.6 Z" }, { "clock", "M12,4 a8,8 0 1 0 0.01,0 M12,7.6 V12.2 L15.2,14.2" },
            { "game", "M7.5,8 H16.5 a4.5,4.5 0 0 1 4.4,5.4 L20,17 a2.3,2.3 0 0 1 -4,1 L14.4,16 H9.6 L8,18 a2.3,2.3 0 0 1 -4,-1 L3.1,13.4 A4.5,4.5 0 0 1 7.5,8 Z M8.4,10.6 V14 M6.7,12.3 H10.1|f:M15.6,11.2 a1.1,1.1 0 1 0 0.01,0 Z M17.4,13.2 a1.1,1.1 0 1 0 0.01,0 Z" },
            { "save", "M5,5 H16 L19,8 V19 H5 Z M8,5 V9.4 H14.6 V5 M8,19 V13.4 H16 V19" }, { "share", "M12,15 V4 M8,7.6 L12,3.8 L16,7.6 M5,13 V19.6 H19 V13" }, { "folder", "M3.6,6 H9.6 L11.6,8.4 H20.4 V18.6 H3.6 Z" },
            { "wheel", "M12,4 a8,8 0 1 0 0.01,0 M12,9.8 a2.2,2.2 0 1 0 0.01,0 M4.2,11 L9.8,11.6 M19.8,11 L14.2,11.6 M12,14.4 V19.8" }, { "ruler", "M3.4,15.6 L15.6,3.4 L20.6,8.4 L8.4,20.6 Z M7,12 L9,14 M10,9 L12.6,11.6 M13,6 L15,8" },
            { "camera", "M4,8 H8 L9.6,5.6 H14.4 L16,8 H20 V18.4 H4 Z M12,10 a3,3 0 1 0 0.01,0" }, { "eye", "M2.8,12 C6,6.6 18,6.6 21.2,12 C18,17.4 6,17.4 2.8,12 Z M12,9.4 a2.6,2.6 0 1 0 0.01,0" },
            { "both", "M3.6,5 H20.4 V19 H3.6 Z M12,5 V19" }, { "map", "M3.6,6.4 L9,4.4 L15,6.4 L20.4,4.4 V17.6 L15,19.6 L9,17.6 L3.6,19.6 Z M9,4.4 V17.6 M15,6.4 V19.6" }, { "cube", "M12,3.6 L19.6,7.8 V16.2 L12,20.4 L4.4,16.2 V7.8 Z M4.4,7.8 L12,12 L19.6,7.8 M12,12 V20.4" },
            { "flag", "M6,21 V4 M6,4.6 H18 L15.4,8.6 L18,12.6 H6" }, { "picture", "M4,5 H20 V19 H4 Z M4,16 L9.4,10.6 L14,15.2 L16.4,12.8 L20,16.4 M15.6,7.6 a1.4,1.4 0 1 0 0.01,0" }, { "fit", "M4,9 V4 H9 M15,4 H20 V9 M20,15 V20 H15 M9,20 H4 V15" }, { "plus", "M12,5 V19 M5,12 H19" }, { "tight", "M5,19 V11 a6,6 0 0 1 6,-6 H19" },
        };
        public static UIElement Icon(string name, Brush b, double size)
        {
            string d; if (!Icons.TryGetValue(name, out d)) return new Border { Width = size, Height = size };
            var c = new Canvas { Width = 24, Height = 24, IsHitTestVisible = false };
            foreach (var part in d.Split('|'))
            {
                bool fill = part.StartsWith("f:"); var p = new System.Windows.Shapes.Path { Data = Geometry.Parse(fill ? part.Substring(2) : part) };
                if (fill) p.Fill = b; else { p.Stroke = b; p.StrokeThickness = 1.7; p.StrokeLineJoin = PenLineJoin.Round; p.StrokeStartLineCap = PenLineCap.Round; p.StrokeEndLineCap = PenLineCap.Round; }
                c.Children.Add(p);
            }
            return new Viewbox { Width = size, Height = size, Child = c, VerticalAlignment = VerticalAlignment.Center, IsHitTestVisible = false };
        }
        public static void Paint(DependencyObject e, Brush b)           // an icon or a text in another colour
        {
            for (int i = 0; i < VisualTreeHelper.GetChildrenCount(e); i++) Paint(VisualTreeHelper.GetChild(e, i), b);
            var v = e as Viewbox; if (v != null && v.Child != null) Paint2(v.Child, b);
        }
        static void Paint2(UIElement e, Brush b) { var c = e as Canvas; if (c != null) foreach (UIElement k in c.Children) { var p = k as System.Windows.Shapes.Path; if (p == null) continue; if (p.Fill != null) p.Fill = b; if (p.Stroke != null) p.Stroke = b; } }

        public static void Fade(UIElement e, double to, int ms) { if (Still) { e.BeginAnimation(UIElement.OpacityProperty, null); e.Opacity = to; return; } e.BeginAnimation(UIElement.OpacityProperty, new DoubleAnimation(to, TimeSpan.FromMilliseconds(ms)) { EasingFunction = new QuadraticEase() }); }

        static readonly Dictionary<string, BitmapSource> art = new Dictionary<string, BitmapSource>();
        public static BitmapSource Art(string name)                      // the drawings built into the program (coursemaker\art)
        {
            BitmapSource b; if (art.TryGetValue(name, out b)) return b;
            using (var s = typeof(Ui).Assembly.GetManifestResourceStream("art." + name)) if (s != null) { var i = new BitmapImage(); i.BeginInit(); i.CacheOption = BitmapCacheOption.OnLoad; i.StreamSource = s; i.EndInit(); i.Freeze(); b = i; }
            return art[name] = b;
        }
        public static T Put<T>(Panel p, T e) where T : UIElement { p.Children.Add(e); return e; }
        public static T At<T>(T e, HorizontalAlignment h, VerticalAlignment v, double l, double t, double r, double b) where T : FrameworkElement { e.HorizontalAlignment = h; e.VerticalAlignment = v; e.Margin = new Thickness(l, t, r, b); return e; }
        public static string Km(double metres) { return (metres / 1000).ToString("0.00") + " " + S.Get("unit.km"); }
    }

    enum Kind { Quiet, White, Red, Glass, Bare }

    // A button: an icon, a word, or both.
    class Btn : Border, ITap
    {
        public event Action Click; readonly Kind kind; bool on, down; readonly TextBlock text; UIElement icon; public string Tip { set { ToolTip = value; if (AutomationProperties.GetName(this) == "") AutomationProperties.SetName(this, value ?? ""); } }
        public Btn(string iconName, string label, Kind k)
        {
            kind = k; Height = 38; CornerRadius = new CornerRadius(8); Cursor = Cursors.Hand; Focusable = true; FocusVisualStyle = null; SnapsToDevicePixels = true; BorderThickness = new Thickness(1.5); BorderBrush = Ui.Clear;
            var p = new StackPanel { Orientation = Orientation.Horizontal, HorizontalAlignment = HorizontalAlignment.Center, VerticalAlignment = VerticalAlignment.Center }; Brush f = Fore;
            if (iconName != null) p.Children.Add(icon = Ui.Icon(iconName, f, 20));
            if (label != null) { text = Ui.Bold(label, 13.5, f); if (iconName != null) text.Margin = new Thickness(8, 0, 0, 1); p.Children.Add(text); Padding = new Thickness(iconName != null ? 11 : 15, 0, 15, 0); AutomationProperties.SetName(this, label); } else Width = 38;
            Child = p; Show();
            MouseEnter += delegate { Show(); }; MouseLeave += delegate { down = false; Show(); }; GotKeyboardFocus += delegate { Show(); }; LostKeyboardFocus += delegate { Show(); }; IsEnabledChanged += delegate { Show(); };
            MouseLeftButtonDown += delegate(object s, MouseButtonEventArgs e) { down = true; e.Handled = true; Show(); }; MouseLeftButtonUp += delegate(object s, MouseButtonEventArgs e) { bool d = down; down = false; Show(); e.Handled = true; if (d) Press(); };
            KeyDown += delegate(object s, KeyEventArgs e) { if ((e.Key == Key.Enter || e.Key == Key.Space) && e.OriginalSource == this) { e.Handled = true; Press(); } };
        }
        Brush Fore { get { return kind == Kind.White ? Ui.Black : on && kind != Kind.Red ? Ui.White : Ui.Text; } }
        public void Press() { if (IsEnabled && Click != null) Click(); }
        public void Tap() { Press(); }
        public bool Main { get { return kind == Kind.Red || kind == Kind.White; } } public bool Plain { get { return kind == Kind.Bare; } }
        public void Icon(string name) { var p = (StackPanel)Child; if (icon == null) return; p.Children.Remove(icon); p.Children.Insert(0, icon = Ui.Icon(name, Fore, 20)); }
        public bool On { get { return on; } set { if (on != value) { on = value; Show(); } } }
        public string Text { get { return text == null ? "" : text.Text; } set { if (text != null) text.Text = value; } }
        void Show()
        {
            bool h = IsMouseOver; Opacity = IsEnabled ? 1 : 0.38;
            Background = kind == Kind.White ? (h ? Ui.White : Ui.Fix(Ui.Rgb(0xF6F0E4))) : kind == Kind.Red ? (h ? Ui.RedHot : Ui.Red) : on ? Ui.Red : kind == Kind.Glass ? (h ? Ui.GlassHot : Ui.Glass) : kind == Kind.Bare ? (h ? Ui.Hot : Ui.Clear) : (h ? Ui.Hot : Ui.Card);
            BorderBrush = IsKeyboardFocused && Keys ? Ui.White : Ui.Clear;
        }
        public static bool Keys;                       // the focus ring shows once the keyboard is used
        protected override AutomationPeer OnCreateAutomationPeer() { return new Peer(this); }
        class Peer : FrameworkElementAutomationPeer, System.Windows.Automation.Provider.IInvokeProvider
        {
            public Peer(Btn b) : base(b) { }
            protected override AutomationControlType GetAutomationControlTypeCore() { return AutomationControlType.Button; }
            protected override bool IsControlElementCore() { return true; }
            public override object GetPattern(PatternInterface i) { return i == PatternInterface.Invoke ? this : base.GetPattern(i); }
            public void Invoke() { var b = (Btn)Owner; b.Dispatcher.BeginInvoke(new Action(b.Press)); }
        }
    }

    // A slider, 0..1. Moved: while it is held; Done: when it is let go.
    class Slide : FrameworkElement
    {
        double v; public event Action<double> Moved; public event Action Done; public Func<double, string> Say; bool held;
        public Slide(string name) { Height = 28; Focusable = true; FocusVisualStyle = null; Cursor = Cursors.Hand; AutomationProperties.SetName(this, name); GotKeyboardFocus += delegate { InvalidateVisual(); }; LostKeyboardFocus += delegate { InvalidateVisual(); }; }
        public double Value { get { return v; } set { value = Math.Max(0, Math.Min(1, value)); if (v != value) { v = value; InvalidateVisual(); } } }
        public bool Held { get { return held; } }
        protected override void OnRender(DrawingContext d)
        {
            double w = ActualWidth, y = Math.Round(ActualHeight / 2) - 0, x = 9 + v * (w - 18); d.DrawRectangle(Ui.Clear, null, new Rect(0, 0, w, ActualHeight));
            d.DrawRoundedRectangle(Ui.Fix(Ui.Rgb(0x3C3833)), null, new Rect(2, y - 2, Math.Max(0, w - 4), 4), 2, 2); d.DrawRoundedRectangle(Ui.Red, null, new Rect(2, y - 2, Math.Max(0, x - 2), 4), 2, 2);
            d.DrawEllipse(Ui.White, IsKeyboardFocused && Btn.Keys ? new Pen(Ui.Red, 3) : null, new Point(x, y), held || IsMouseOver ? 8.5 : 7.5, held || IsMouseOver ? 8.5 : 7.5);
        }
        void Take(Point p) { double n = Math.Max(0, Math.Min(1, (p.X - 9) / Math.Max(1, ActualWidth - 18))); if (n == v) return; v = n; InvalidateVisual(); if (Moved != null) Moved(v); }
        protected override void OnMouseEnter(MouseEventArgs e) { InvalidateVisual(); }
        protected override void OnMouseLeave(MouseEventArgs e) { InvalidateVisual(); }
        protected override void OnMouseLeftButtonDown(MouseButtonEventArgs e) { held = true; CaptureMouse(); Focus(); Take(e.GetPosition(this)); e.Handled = true; }
        protected override void OnMouseMove(MouseEventArgs e) { if (held) Take(e.GetPosition(this)); }
        protected override void OnMouseLeftButtonUp(MouseButtonEventArgs e) { if (!held) return; held = false; ReleaseMouseCapture(); InvalidateVisual(); if (Done != null) Done(); e.Handled = true; }
        protected override void OnLostMouseCapture(MouseEventArgs e) { if (!held) return; held = false; InvalidateVisual(); if (Done != null) Done(); }   // another window came in front: as if it was let go
        public void Turn(int d) { double n = Math.Max(0, Math.Min(1, v + d * 0.02)); if (n == v) return; v = n; InvalidateVisual(); if (Moved != null) Moved(v); if (Done != null) Done(); }
        protected override void OnKeyDown(KeyEventArgs e)
        {
            double s = e.Key == Key.Left || e.Key == Key.Down ? -0.02 : e.Key == Key.Right || e.Key == Key.Up ? 0.02 : e.Key == Key.PageUp ? 0.1 : e.Key == Key.PageDown ? -0.1 : 0; if (s == 0) return;
            e.Handled = true; double n = Math.Max(0, Math.Min(1, v + s)); if (n == v) return; v = n; InvalidateVisual(); if (Moved != null) Moved(v); if (Done != null) Done();
        }
        protected override AutomationPeer OnCreateAutomationPeer() { return new Peer(this); }
        class Peer : FrameworkElementAutomationPeer { public Peer(Slide s) : base(s) { } protected override AutomationControlType GetAutomationControlTypeCore() { return AutomationControlType.Slider; } protected override bool IsControlElementCore() { return true; } }
    }

    // One of a few, side by side.
    class Pick : Border
    {
        readonly List<Btn> b = new List<Btn>(); int at = -1; public event Action<int> Chosen;
        public Pick(string[] icons, string[] words, Kind k)
        {
            var p = new StackPanel { Orientation = Orientation.Horizontal }; Background = k == Kind.Glass ? Ui.Glass : Ui.Card; CornerRadius = new CornerRadius(8); Child = p;
            for (int i = 0; i < Math.Max(icons == null ? 0 : icons.Length, words == null ? 0 : words.Length); i++) { int n = i; var x = new Btn(icons == null ? null : icons[i], words == null || icons != null ? null : words[i], Kind.Bare); if (icons != null && words != null) x.Tip = words[i]; x.Click += delegate { if (at != n) { At = n; if (Chosen != null) Chosen(n); } }; b.Add(x); p.Children.Add(x); }
        }
        public int At { get { return at; } set { at = value; for (int i = 0; i < b.Count; i++) b[i].On = i == at; } }
        public void Allow(int i, bool on) { b[i].Visibility = on ? Visibility.Visible : Visibility.Collapsed; }
    }

    class Card : Border
    {
        public readonly StackPanel In = new StackPanel();
        public Card(double pad) { Background = Ui.Card; CornerRadius = new CornerRadius(12); Padding = new Thickness(pad); Child = In; }
    }
}
