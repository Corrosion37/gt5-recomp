// Mods: the livery editor. The car's own texture lies below; shapes, stripes, numbers, words and the player's pictures go on top of it.
// LiverySheet.cs has the pieces and the files; this is the window: choosing the texture, the board they are moved on, and what a piece has.
using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Threading;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Input;
using System.Windows.Media;
using System.Windows.Media.Imaging;

namespace Gt5Launcher
{
    // The texture with its pieces. The mouse moves, stretches and turns them; the wheel zooms, the other buttons and the empty place push the
    // sheet. The keyboard moves by single points. With a controller, Ok takes hold of the piece: move, size, turn, one press each.
    class LivBoard : Stop
    {
        public readonly LivDoc D;
        public event Action Chose = delegate { };    // another piece, or none
        public event Action Moved = delegate { };    // the chosen one is elsewhere, or as large as it wasn't
        public event Action Words = delegate { };    // a double click: its words are to be changed
        double z = 1; Vector off; bool own;          // own: the player zoomed; it no longer follows the window
        public int Hold;                             // 0 nothing, 1 move, 2 size, 3 turn
        readonly Paper paper; readonly Border chip; readonly TextBlock chipText;
        const double Far = 26;                       // from the frame to the knob that turns

        public LivBoard(LivDoc d)
        {
            D = d; Presses = false; Background = Ui.Card; ClipToBounds = true; CornerRadius = new CornerRadius(8); Say = T.Get("m.livery");
            paper = new Paper(this); chipText = Ui.Label("", 13, Ui.Text);
            chip = new Border { Background = Ui.Red, CornerRadius = new CornerRadius(5), Padding = new Thickness(10, 4, 10, 5), Margin = new Thickness(10), HorizontalAlignment = HorizontalAlignment.Left, VerticalAlignment = VerticalAlignment.Top, Child = chipText, Visibility = Visibility.Collapsed, IsHitTestVisible = false };
            var g = new Grid { ClipToBounds = true }; g.Children.Add(paper); g.Children.Add(chip); Child = g;
            paper.SizeChanged += delegate { if (!own) Fit(); };
        }
        public void Again() { paper.InvalidateVisual(); }
        public void Choose(LivPiece p) { if (D.Now != p) { D.Now = p; Chose(); } Again(); }
        public void Held(int h)
        {
            Hold = D.Now == null ? 0 : h; chip.Visibility = Hold > 0 ? Visibility.Visible : Visibility.Collapsed;
            if (Hold > 0) chipText.Text = T.Get(Hold == 1 ? "le.move" : Hold == 2 ? "le.size" : "le.turn");
        }

        // -- where things are --
        public void Fit()
        {
            own = false; double w = paper.ActualWidth, h = paper.ActualHeight; if (w < 10 || h < 10) return;
            z = Math.Min((w - 24) / D.Sheet.W, (h - 24) / D.Sheet.H); off = new Vector((w - D.Sheet.W * z) / 2, (h - D.Sheet.H * z) / 2); Again();
        }
        public void Zoom(double k) { Zoom(k, new Point(paper.ActualWidth / 2, paper.ActualHeight / 2)); }
        void Zoom(double k, Point at)
        {
            double n = Math.Max(0.05, Math.Min(40, z * k)); off = new Vector(at.X - (at.X - off.X) * n / z, at.Y - (at.Y - off.Y) * n / z); z = n; own = true; Again();
        }
        Point See(Point p) { return new Point(p.X * z + off.X, p.Y * z + off.Y); }
        Point On1(Point p) { return new Point((p.X - off.X) / z, (p.Y - off.Y) / z); }
        public Point Middle { get { Point p = On1(new Point(paper.ActualWidth / 2, paper.ActualHeight / 2)); return new Point(Math.Max(0, Math.Min(D.Sheet.W, p.X)), Math.Max(0, Math.Min(D.Sheet.H, p.Y))); } }
        static readonly int[] Hx = { -1, 0, 1, 1, 1, 0, -1, -1 }, Hy = { -1, -1, -1, 0, 1, 1, 1, 0 };
        Point Handle(LivPiece p, int i) { var m = new Matrix(); m.Rotate(p.Turn); m.Translate(p.X, p.Y); return See(m.Transform(new Point(Hx[i] * p.W / 2, Hy[i] * p.H / 2))); }
        Point Knob(LivPiece p) { Point a = Handle(p, 1); double r = p.Turn * Math.PI / 180; return new Point(a.X + Math.Sin(r) * Far, a.Y - Math.Cos(r) * Far); }

        // -- the mouse --
        const int Push = -3, Moves = -2, Turns = -1;      // or the handle it holds
        int does = -9; Point from; LivPiece start; bool went;
        static bool Shift { get { return (Keyboard.Modifiers & ModifierKeys.Shift) != 0; } }
        int What(Point at)
        {
            var p = D.Now; if (p == null || p.Off) return -9;
            if ((Knob(p) - at).Length < 10) return Turns;
            for (int i = 0; i < 8; i += 2) if ((Handle(p, i) - at).Length < 9) return i;
            for (int i = 1; i < 8; i += 2) if ((Handle(p, i) - at).Length < 8) return i;
            return p.Hit(On1(at), 4 / z) ? Moves : -9;
        }
        protected override void OnMouseLeftButtonDown(MouseButtonEventArgs e)
        {
            base.OnMouseLeftButtonDown(e); var s = Ui.Above<Shell>(this); if (s != null) s.Put(this, false);
            Down(e.GetPosition(paper), e.ClickCount); paper.CaptureMouse(); e.Handled = true;
        }
        public void Down(Point at, int clicks)
        {
            Held(0); from = at; went = false; does = What(at);
            if (does == -9)
            {
                LivPiece hit = null; Point on = On1(at);
                for (int i = D.Pieces.Count - 1; i >= 0 && hit == null; i--) if (!D.Pieces[i].Off && D.Pieces[i].Hit(on, 4 / z)) hit = D.Pieces[i];
                if (hit != null) { Choose(hit); does = Moves; } else does = Push;
            }
            start = D.Now == null ? null : D.Now.Copy();
            if (clicks == 2 && does == Moves && D.Now != null && D.Now.Text != "") { does = -9; Words(); }
        }
        protected override void OnMouseMove(MouseEventArgs e)
        {
            base.OnMouseMove(e); Point at = e.GetPosition(paper);
            if (paper.IsMouseCaptured) { Drag(at, Shift); return; }
            int w = What(at); paper.Cursor = w == Turns ? Cursors.Hand : w == Moves ? Cursors.SizeAll : w == -9 ? Cursors.Arrow : w == 1 || w == 5 ? Cursors.SizeNS : w == 3 || w == 7 ? Cursors.SizeWE : w == 0 || w == 4 ? Cursors.SizeNWSE : Cursors.SizeNESW;
        }
        public void Drag(Point at, bool shift)
        {
            if (does == -9 || !went && (at - from).Length < 3) return;
            if (does == Push) { went = true; off += at - from; from = at; own = true; Again(); return; }
            var p = D.Now; if (p == null || start == null) return;
            if (!went) { went = true; D.Step(""); }
            Point a = On1(from), b = On1(at);
            if (does == Moves)
            {
                double dx = b.X - a.X, dy = b.Y - a.Y; if (shift) { if (Math.Abs(dx) > Math.Abs(dy)) dy = 0; else dx = 0; }
                p.X = start.X + dx; p.Y = start.Y + dy;
            }
            else if (does == Turns)
            {
                double t = Math.Atan2(b.Y - start.Y, b.X - start.X) * 180 / Math.PI + 90; if (t > 180) t -= 360;
                double near = Math.Round(t / 90) * 90; if (shift) t = Math.Round(t / 15) * 15; else if (Math.Abs(t - near) < 2.5) t = near;
                p.Turn = t == -180 ? 180 : t;
            }
            else
            {
                // The opposite corner, or side, stays where it is. A corner keeps the shape; with Shift it doesn't.
                int hx = Hx[does], hy = Hy[does]; var m = new Matrix(); m.Rotate(start.Turn); m.Translate(start.X, start.Y); var back = m; back.Invert();
                Point l = back.Transform(b); double ax = -hx * start.W / 2, ay = -hy * start.H / 2, w = hx == 0 ? start.W : Math.Max(2, hx * (l.X - ax)), h = hy == 0 ? start.H : Math.Max(2, hy * (l.Y - ay));
                if (hx != 0 && hy != 0 && !shift) { double k = Math.Max(w / start.W, h / start.H); w = start.W * k; h = start.H * k; }
                Point c = m.Transform(new Point(hx == 0 ? 0 : ax + hx * w / 2, hy == 0 ? 0 : ay + hy * h / 2));
                p.W = w; p.H = h; p.X = c.X; p.Y = c.Y;
            }
            Again(); Moved();
        }
        protected override void OnMouseLeftButtonUp(MouseButtonEventArgs e) { base.OnMouseLeftButtonUp(e); paper.ReleaseMouseCapture(); Up(); e.Handled = true; }
        public void Up() { if (does == Push && !went) Choose(null); does = -9; }
        protected override void OnMouseDown(MouseButtonEventArgs e)
        {
            base.OnMouseDown(e); if (e.ChangedButton != MouseButton.Middle && e.ChangedButton != MouseButton.Right) return;
            from = e.GetPosition(paper); does = Push; went = true; paper.CaptureMouse(); e.Handled = true;
        }
        protected override void OnMouseUp(MouseButtonEventArgs e) { base.OnMouseUp(e); if (e.ChangedButton == MouseButton.Middle || e.ChangedButton == MouseButton.Right) { paper.ReleaseMouseCapture(); does = -9; e.Handled = true; } }
        protected override void OnMouseWheel(MouseWheelEventArgs e) { base.OnMouseWheel(e); Zoom(Math.Pow(1.2, e.Delta / 120.0), e.GetPosition(paper)); e.Handled = true; }

        // -- the keys --
        // dx, dy: to the right and down.
        void Nudge(double dx, double dy) { var p = D.Now; if (p == null) return; D.Step("move"); p.X += dx; p.Y += dy; Again(); Moved(); }
        void Grow(double k) { var p = D.Now; if (p == null) return; D.Step("size"); p.W = Math.Max(2, Math.Min(20000, p.W * k)); p.H = Math.Max(2, Math.Min(20000, p.H * k)); Again(); Moved(); }
        void Spin(double d) { var p = D.Now; if (p == null) return; D.Step("turn"); p.Turn += d; if (p.Turn > 180) p.Turn -= 360; if (p.Turn <= -180) p.Turn += 360; Again(); Moved(); }
        public bool Key(Key k, bool ctrl, bool shift)
        {
            if (D.Now == null) return false; double n = shift ? 10 : 1;
            switch (k)
            {
                case System.Windows.Input.Key.Left: if (ctrl) Spin(shift ? -15 : -1); else Nudge(-n, 0); return true;
                case System.Windows.Input.Key.Right: if (ctrl) Spin(shift ? 15 : 1); else Nudge(n, 0); return true;
                case System.Windows.Input.Key.Up: if (ctrl) Grow(shift ? 1.1 : 1.01); else Nudge(0, -n); return true;
                case System.Windows.Input.Key.Down: if (ctrl) Grow(shift ? 1 / 1.1 : 1 / 1.01); else Nudge(0, n); return true;
            }
            return false;
        }
        DateTime was; int run;
        public override bool On(NavKey k)
        {
            if (k == NavKey.Ok)
            {
                if (D.Now == null && D.Pieces.Count > 0) Choose(D.Pieces[D.Pieces.Count - 1]);
                Held(Hold % 3 + 1); return true;
            }
            if (Hold == 0 || D.Now == null || k != NavKey.Left && k != NavKey.Right && k != NavKey.Up && k != NavKey.Down) return false;
            var now = DateTime.Now; run = (now - was).TotalMilliseconds < 250 ? Math.Min(run + 1, 40) : 0; was = now; double n = 1 + run / 4;      // held down it goes faster
            int x = k == NavKey.Left ? -1 : k == NavKey.Right ? 1 : 0, y = k == NavKey.Up ? -1 : k == NavKey.Down ? 1 : 0;
            if (Hold == 1) Nudge(x * n, y * n); else if (Hold == 2) Grow(Math.Pow(1.01, (x - y) * n)); else Spin((x + y) * n);
            return true;
        }

        class Paper : FrameworkElement
        {
            readonly LivBoard b;
            static readonly Pen White = Fix(new Pen(Brushes.White, 1.5)), Black = Fix(new Pen(new SolidColorBrush(Color.FromArgb(170, 0, 0, 0)), 3.5));
            static Pen Fix(Pen p) { p.Freeze(); return p; }
            public Paper(LivBoard b) { this.b = b; RenderOptions.SetBitmapScalingMode(this, BitmapScalingMode.HighQuality); }
            protected override void OnRender(DrawingContext dc)
            {
                dc.DrawRectangle(Ui.None, null, new Rect(0, 0, ActualWidth, ActualHeight));      // (the mouse is on it where nothing is drawn, too)
                var s = b.D.Sheet; var all = new Rect(b.See(new Point()), b.See(new Point(s.W, s.H)));
                BitmapSource w = null; try { w = s.Whole(); } catch { }
                if (w != null) dc.DrawImage(w, all); else dc.DrawRectangle(Ui.Off, null, all);
                dc.PushClip(new RectangleGeometry(all)); dc.PushTransform(new MatrixTransform(b.z, 0, 0, b.z, b.off.X, b.off.Y));
                foreach (var p in b.D.Pieces) p.Draw(dc, b.D.Pic);
                dc.Pop(); dc.Pop();
                var n = b.D.Now; if (n == null || n.Off) return;
                var c = new Point[4]; for (int i = 0; i < 4; i++) c[i] = b.Handle(n, i * 2);
                Point top = b.Handle(n, 1), knob = b.Knob(n);
                foreach (var pen in new[] { Black, White }) { for (int i = 0; i < 4; i++) dc.DrawLine(pen, c[i], c[(i + 1) % 4]); dc.DrawLine(pen, top, knob); }
                for (int i = 0; i < 8; i++) { Point h = b.Handle(n, i); double r = i % 2 == 0 ? 4.5 : 3.5; dc.DrawRectangle(Brushes.White, new Pen(Brushes.Black, 1), new Rect(h.X - r, h.Y - r, 2 * r, 2 * r)); }
                dc.DrawEllipse(Ui.Red, White, knob, 5.5, 5.5);
            }
        }
    }

    // A piece as a small picture.
    class LivMini : FrameworkElement
    {
        readonly LivPiece p; readonly Func<string, BitmapSource> pic;
        public LivMini(LivPiece p, double w, double h, Func<string, BitmapSource> pic) { this.p = p; this.pic = pic; Width = w; Height = h; IsHitTestVisible = false; }
        protected override void OnRender(DrawingContext dc)
        {
            var q = p.Copy(); double k = Math.Min((Width - 2) / q.W, (Height - 2) / q.H); q.W *= k; q.H = Math.Max(3, q.H * k); q.X = Width / 2; q.Y = Height / 2; q.Turn = 0; q.Off = false; q.See = 1; q.Draw(dc, pic);
        }
    }
    // A name above, its value below: a piece has little room beside the board.
    class LivProp : Stop
    {
        public readonly Value V;
        public LivProp(string name, Value v)
        {
            Say = name; V = v; Presses = false; Padding = new Thickness(5, 3, 5, 5); Margin = new Thickness(0, 0, 0, 5); v.HorizontalAlignment = HorizontalAlignment.Left;
            var t = Ui.Label(name, 12.5, Ui.Dim); t.Margin = new Thickness(1, 0, 0, 4); var p = new StackPanel(); p.Children.Add(t); p.Children.Add(v); Child = p;
        }
        protected override void Look() { base.Look(); Background = mark ? Ui.Side : Ui.None; if (V != null) V.Mark(mark); }
        public override bool On(NavKey k) { return V.On(k) || base.On(k); }
    }
    // Small pictures beside each other, one of them chosen.
    class LivPicks : Value
    {
        readonly List<Border> cells = new List<Border>(); int at; public event Action<int> Changed = delegate { };
        public LivPicks(FrameworkElement[] pics, int chosen, double cell)
        {
            at = chosen; var p = new WrapPanel { Width = Ui.Col };
            for (int i = 0; i < pics.Length; i++)
            {
                int k = i; var c = new Border { Width = cell, Height = 32, CornerRadius = new CornerRadius(5), BorderThickness = new Thickness(1.5), Cursor = Cursors.Hand, Background = Ui.Card, Margin = new Thickness(0, 0, 3, 3), Child = pics[i] };
                c.MouseEnter += delegate { c.Background = Ui.Hot; }; c.MouseLeave += delegate { c.Background = Ui.Card; };
                c.MouseLeftButtonUp += delegate (object s, MouseButtonEventArgs e) { e.Handled = true; Pick(k); };
                cells.Add(c); p.Children.Add(c);
            }
            Child = p; Show();
        }
        void Show() { for (int i = 0; i < cells.Count; i++) cells[i].BorderBrush = i == at ? Ui.Red : Ui.None; }
        void Pick(int i) { if (i < 0 || i >= cells.Count || i == at) return; at = i; Show(); Changed(i); }
        public override bool On(NavKey k) { if (k == NavKey.Left) Pick(at - 1); else if (k == NavKey.Right) Pick(at + 1); else return false; return true; }
        public override string Says { get { return at.ToString(CultureInfo.InvariantCulture); } }
    }
    // Colours beside each other; the last place is any other colour, typed in.
    class LivColours : Value
    {
        static readonly int[] C = { 0xFFFFFF, 0xC4C9D1, 0x7C828D, 0x3D424C, 0x111318, 0xE1222B, 0x8C1119, 0xF26B1D, 0xF7A81B, 0xFFDD2E, 0xF1E4C3, 0x8A5A32,
                                    0xB5DC3A, 0x3FA84A, 0x175C33, 0x19A79C, 0x7FD0F2, 0x2B8FE3, 0x1D4FC4, 0x14245C, 0x6B3FC0, 0xB04CD0, 0xF05FA6 };
        readonly List<Border> cells = new List<Border>(); int at; Color now; public event Action<Color> Changed = delegate { };
        public LivColours(Color c)
        {
            var p = new WrapPanel { Width = Ui.Col };
            for (int i = 0; i <= C.Length; i++)
            {
                int k = i; var b = new Border { Width = 25, Height = 25, CornerRadius = new CornerRadius(5), BorderThickness = new Thickness(2), Cursor = Cursors.Hand, Margin = new Thickness(0, 0, 3, 3) };
                if (i < C.Length) b.Background = new SolidColorBrush(Ui.Rgb(C[i])); else { b.Background = Ui.Card; b.Child = Ui.Icon(Ui.Dots, Ui.Text, 2.2); }
                b.MouseLeftButtonUp += delegate (object s, MouseButtonEventArgs e) { e.Handled = true; if (k == C.Length) Other(); else Pick(k); };
                cells.Add(b); p.Children.Add(b);
            }
            Child = p; Take(c);
        }
        void Take(Color c)
        {
            now = c; at = C.Length; for (int i = 0; i < C.Length; i++) if (Ui.Rgb(C[i]) == c) at = i;
            cells[C.Length].Background = at == C.Length ? new SolidColorBrush(c) : Ui.Card; Show(at);
        }
        void Show(int on) { for (int i = 0; i < cells.Count; i++) cells[i].BorderBrush = i == on ? (i < 2 ? Ui.Red : Ui.Text) : i < C.Length && C[i] == 0x111318 ? Ui.Off : Ui.None; }
        void Pick(int i) { if (i < 0 || i >= C.Length) return; Take(Ui.Rgb(C[i])); Changed(now); }
        void Other()
        {
            var s = Ui.Above<Shell>(this); if (s == null) return;
            Sheets.Type(s, T.Get("le.colour"), LivPiece.Hex(now), "#E1222B", 7, T.Get("ok"), delegate (string t) { Color c; if (!LivPiece.Hex(t, out c)) return false; Take(c); Changed(c); return true; });
        }
        public override bool On(NavKey k)
        {
            if (k == NavKey.Ok) Other(); else if (k == NavKey.Left) Pick(at - 1); else if (k == NavKey.Right) Pick(at >= C.Length ? 0 : at + 1); else return false;
            return true;
        }
        public override string Says { get { return LivPiece.Hex(now); } }
    }
    // A line of the list of pieces.
    class LivSlot : Stop
    {
        public readonly LivPiece P; readonly Border back; readonly IconBtn eye; public Func<IList<Entry>> Menu; readonly bool on;
        const string Eye = "M1.5,8 C4,3.8 12,3.8 14.5,8 C12,12.2 4,12.2 1.5,8 Z M10,8 A2,2 0 1 1 6,8 A2,2 0 1 1 10,8", Shut = "M1.5,8 C4,3.8 12,3.8 14.5,8 C12,12.2 4,12.2 1.5,8 Z M3,13.5 L13,2.5";
        public LivSlot(LivPiece p, bool chosen, Func<string, BitmapSource> pic, Action see)
        {
            P = p; on = chosen; Height = 34; Cursor = Cursors.Hand; Padding = new Thickness(6, 0, 2, 0); Say = p.Text != "" ? p.Text : T.Get("le." + p.Kind);
            back = new Border { Width = 40, Height = 26, CornerRadius = new CornerRadius(4), Background = Ui.Off, Child = new LivMini(p, 36, 22, pic), Margin = new Thickness(0, 0, 10, 0) };
            var d = new DockPanel(); DockPanel.SetDock(back, Dock.Left); d.Children.Add(back);
            var dots = new IconBtn(Ui.Dots, T.Get("more"), 28, Open) { CanStop = false }; DockPanel.SetDock(dots, Dock.Right); d.Children.Add(dots);
            eye = new IconBtn(p.Off ? Shut : Eye, "", 28, see) { CanStop = false }; DockPanel.SetDock(eye, Dock.Right); d.Children.Add(eye);
            d.Children.Add(Ui.Label(Say, 13.5, p.Off ? Ui.Dim : Ui.Text)); Child = d; Look();
            MouseRightButtonUp += delegate (object s, MouseButtonEventArgs e) { e.Handled = true; Press(); Open(); };
        }
        void Open() { var s = Ui.Above<Shell>(this); if (s == null || Menu == null) return; Rect r = Ui.Where(this, s); s.OpenMenu(new Rect(r.Right - 200, r.Top, 200, r.Height), 200, Menu()); }
        protected override void Look() { base.Look(); Background = on ? Ui.Side : over || mark ? Ui.Card : Ui.None; }
        public override bool On(NavKey k) { if (k == NavKey.Right) { Open(); return true; } return base.On(k); }
    }

    // The editor's window.
    class LiveryEditor
    {
        public readonly LivDoc D; readonly Shell s; readonly Hub A; public LivBoard Board; public Layer L;
        StackPanel list, props; IconBtn back, forth; bool saved, open, waits; public List<CarSheet> Others; List<CarSheet> again; Thread look; Slide turn;
        public LiveryEditor(Shell s, LivDoc d, List<CarSheet> all) { this.s = s; A = s.A; D = d; Others = all ?? new List<CarSheet>(); }

        // What the card opens: the liveries there are, and a new one.
        public static void Open(Shell s) { Liveries.Open(s); }

        const string BackIcon = "M6,3.6 L2.8,6.8 L6,10 M3,6.8 L10,6.8 A3,3 0 0 1 10,12.8 L7,12.8", ForthIcon = "M10,3.6 L13.2,6.8 L10,10 M13,6.8 L6,6.8 A3,3 0 0 0 6,12.8 L9,12.8", FitIcon = "M3,6 L3,3 L6,3 M10,3 L13,3 L13,6 M13,10 L13,13 L10,13 M6,13 L3,13 L3,10";
        public void Show()
        {
            Board = new LivBoard(D); list = new StackPanel(); props = new StackPanel();
            Board.Chose += Fill; Board.Moved += delegate { if (turn != null && D.Now != null) turn.Now = Math.Round(D.Now.Turn); Arrows(); };
            Board.Words += delegate { foreach (var c in props.Children) { var p = c as LivProp; var f = p == null ? null : p.V as FieldValue; if (f == null) continue; s.Put(p, false); f.F.Box.Focus(); f.F.Box.SelectAll(); return; } };

            var g = new Grid(); g.ColumnDefinitions.Add(new ColumnDefinition()); g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(Ui.Col + 48) });
            var left = new DockPanel(); var foot = new DockPanel { Height = 38, Margin = new Thickness(0, 10, 0, 0), LastChildFill = true }; DockPanel.SetDock(foot, Dock.Bottom); left.Children.Add(foot); left.Children.Add(Board); g.Children.Add(left);
            var tools = new StackPanel { Orientation = Orientation.Horizontal }; DockPanel.SetDock(tools, Dock.Left); foot.Children.Add(tools);
            back = new IconBtn(BackIcon, T.Get("le.undo"), 34, delegate { Undo(false); }); forth = new IconBtn(ForthIcon, T.Get("le.redo"), 34, delegate { Undo(true); });
            foreach (var b in new[] { back, forth, new IconBtn(Ui.Min, T.Get("le.out"), 34, delegate { Board.Zoom(1 / 1.3); }), new IconBtn(Ui.Plus, T.Get("le.in"), 34, delegate { Board.Zoom(1.3); }), new IconBtn(FitIcon, T.Get("le.fit"), 34, delegate { Board.Fit(); }) }) { b.ToolTip = b.Say; tools.Children.Add(b); }
            var hint = Ui.Label(T.Get("le.hint"), 12.5, Ui.Dim); hint.Margin = new Thickness(12, 0, 0, 0); hint.HorizontalAlignment = HorizontalAlignment.Left; foot.Children.Add(hint);

            var right = new DockPanel { Margin = new Thickness(20, 0, 0, 0) }; Grid.SetColumn(right, 1); g.Children.Add(right);
            var add = new System.Windows.Controls.Primitives.UniformGrid { Rows = 1, Height = 58, Margin = new Thickness(0, 0, 14, 10) }; DockPanel.SetDock(add, Dock.Top); right.Children.Add(add);
            foreach (string k in new[] { "design", "shape", "stripe", "number", "text", "picture" }) { string kind = k; add.Children.Add(new Tile(T.Get("le." + k), Sample(k), delegate { Add(kind); })); }
            var save = new Btn(T.Get("b.save"), Look2.Main, Save) { Height = 38, HorizontalAlignment = HorizontalAlignment.Right, Margin = new Thickness(0, 10, 14, 0) }; DockPanel.SetDock(save, Dock.Bottom); right.Children.Add(save);
            var pieces = new Scroll(list) { MaxHeight = 146, Margin = new Thickness(0, 0, 0, 8) }; DockPanel.SetDock(pieces, Dock.Top); right.Children.Add(pieces); list.Margin = new Thickness(0, 0, 14, 0); props.Margin = new Thickness(0, 0, 14, 0);
            right.Children.Add(new Scroll(props));

            Fill(); open = true;
            var who = Liveries.Owner(A, D.Sheet.Car); L = s.Sheet2(D.Dir != null ? Path.GetFileName(D.Dir) : who != null ? who.Full : T.Get("le.new"), g, 2400, 1700, Closed);
            L.Keys = Keys; L.Back = delegate { if (Board.Hold > 0) { Board.Held(0); return true; } return false; };
            s.Put(Board, s.ByKeys); Search();
        }
        // The same texture in other sizes, looked for while the player is at it.
        void Search()
        {
            if (Others.Count == 0 || again != null) return;
            look = new Thread(delegate () { var l = D.Sheet.Again(Others); again = l; }) { IsBackground = true, Priority = ThreadPriority.BelowNormal }; look.Start();
        }

        // -- a small button with a drawing over its word --
        class Tile : Stop
        {
            public Tile(string word, LivMini m, Action a)
            {
                Say = word; Cursor = Cursors.Hand; Margin = new Thickness(0, 0, 4, 0); Background = Ui.Card; Click += a; m.VerticalAlignment = VerticalAlignment.Center;
                var t = Ui.Label(word, 11.5, Ui.Dim); t.HorizontalAlignment = HorizontalAlignment.Center; t.Margin = new Thickness(0, 4, 0, 0);
                var p = new StackPanel { VerticalAlignment = VerticalAlignment.Center }; p.Children.Add(m); p.Children.Add(t); Child = p;
            }
            protected override void Look() { base.Look(); Background = over || mark ? Ui.Hot : Ui.Card; }
        }
        static BitmapSource Landscape()
        {
            var v = new DrawingVisual();
            using (var dc = v.RenderOpen())
            {
                dc.DrawRoundedRectangle(new SolidColorBrush(Ui.Rgb(0x7FD0F2)), null, new Rect(0, 0, 60, 44), 6, 6);
                dc.DrawEllipse(new SolidColorBrush(Ui.Rgb(0xFFDD2E)), null, new Point(44, 13), 6, 6);
                dc.DrawGeometry(new SolidColorBrush(Ui.Rgb(0x3FA84A)), null, Geometry.Parse("M0,38 L20,16 L34,30 L42,23 L60,38 C60,42 58,44 54,44 L6,44 C2,44 0,42 0,38 Z"));
            }
            var b = new RenderTargetBitmap(60, 44, 96, 96, PixelFormats.Pbgra32); b.Render(v); b.Freeze(); return b;
        }
        static LivMini Sample(string k)
        {
            var p = new LivPiece { Kind = k, W = 22, H = 22 };
            if (k == "shape") { p.What = "star"; p.Colour = Ui.Rgb(0xFFDD2E); }
            else if (k == "stripe") { p.What = "three"; p.W = 34; p.H = 16; }
            else if (k == "design") { p.What = "flames"; p.W = 34; p.H = 22; p.Colour = Ui.Rgb(0xE1222B); p.Second = Ui.Rgb(0xFFDD2E); }
            else if (k == "number") { p.What = "disc"; p.Text = "7"; }
            else if (k == "text") { p.Text = "Abc"; p.W = 32; p.H = 15; p.Font = "Segoe UI"; }
            else { p.W = 30; var b = Landscape(); return new LivMini(p, 40, 24, delegate { return b; }); }
            return new LivMini(p, 40, 24, null);
        }

        // -- what a piece has --
        void Prop(string name, Value v) { props.Children.Add(new LivProp(T.Get(name), v)); }
        void Change(string what, Action a) { D.Step(what); a(); Board.Again(); Arrows(); }
        void Arrows() { back.IsEnabled = D.CanBack; back.Opacity = D.CanBack ? 1 : 0.35; forth.IsEnabled = D.CanOn; forth.Opacity = D.CanOn ? 1 : 0.35; }
        void Undo(bool on) { if (on ? D.Forth() : D.Back()) Fill(); }
        public void Fill()
        {
            var p = D.Now; Board.Held(p == null ? 0 : Board.Hold); Board.Again(); Slots(); props.Children.Clear(); turn = null; Arrows();
            if (p == null) { Begin(); return; }
            if (p.Kind == "design")
            {
                var pics = new FrameworkElement[LivDesign.All.Length]; for (int i = 0; i < pics.Length; i++) pics[i] = new LivMini(new LivPiece { Kind = "design", What = LivDesign.All[i], W = 50, H = 26, Colour = p.Colour, Second = p.Second }, 50, 26, null);
                var k = new LivPicks(pics, Array.IndexOf(LivDesign.All, p.What), 54); k.Changed += delegate (int i) { Change("", delegate { p.What = LivDesign.All[i]; }); Slots(); }; Prop("le.look", k);
                int now = -1; var two = new FrameworkElement[LivDesign.Pairs.Length];
                for (int i = 0; i < two.Length; i++) { var x = LivDesign.Pairs[i]; two[i] = Two(x); if (Ui.Rgb(x[0]) == p.Colour && Ui.Rgb(x[1]) == p.Second) now = i; }
                var c = new LivPicks(two, now, 34); c.Changed += delegate (int i) { Change("", delegate { p.Colour = Ui.Rgb(LivDesign.Pairs[i][0]); p.Second = Ui.Rgb(LivDesign.Pairs[i][1]); }); Fill(); }; Prop("le.pair", c);
            }
            if (p.Text != "" || p.Kind == "text" || p.Kind == "number")
            {
                var f = new Field(p.Text, "", p.Kind == "number" ? 4 : 60);
                f.Typed += delegate (string t) { if (t.Trim() == "") return; Change("words", delegate { D.Words(p, t, p.Font); }); Slots(); };
                Prop(p.Kind == "number" ? "le.number" : "le.text", new FieldValue(f, Ui.Col));
            }
            if (p.Kind == "number" || p.Kind == "shape" || p.Kind == "stripe")
            {
                string[] all = p.Kind == "shape" ? LivPiece.Shapes : p.Kind == "stripe" ? LivPiece.Stripes : LivPiece.Plates; var pics = new FrameworkElement[all.Length]; double w = p.Kind == "shape" ? 28 : 52;
                for (int i = 0; i < all.Length; i++) pics[i] = new LivMini(new LivPiece { Kind = p.Kind, What = all[i], Text = "7", W = p.Kind == "stripe" ? 44 : p.Kind == "number" && all[i] == "none" ? 16 : 22, H = p.Kind == "stripe" ? 18 : 22 }, w - 3, 26, null);
                var k = new LivPicks(pics, Array.IndexOf(all, p.What), w); k.Changed += delegate (int i) { Change("", delegate { double r = p.Ratio(); p.What = all[i]; if (p.Kind == "number") p.W *= p.Ratio() / r; }); Fill(); };
                Prop("le.look", k);
            }
            if (p.Kind == "text" || p.Kind == "number")
            {
                var there = new List<string>(); foreach (string f in LivPiece.Fonts) if (Has(f)) there.Add(f);
                if (p.Font != "" && !there.Contains(p.Font)) there.Add(p.Font); var names = there.ToArray();
                var d = new Drop(names, p.Font == "" ? 0 : Array.IndexOf(names, p.Font), ""); d.Changed += delegate (int i) { Change("font", delegate { D.Words(p, p.Text, names[i]); }); Slots(); };
                Prop("le.font", d);
            }
            if (p.Kind != "picture")
            {
                var c = new LivColours(p.Colour); c.Changed += delegate (Color x) { Change("colour", delegate { p.Colour = x; }); Slots(); }; Prop("le.colour", c);
                if (p.Kind == "design") { var c2 = new LivColours(p.Second); c2.Changed += delegate (Color x) { Change("second", delegate { p.Second = x; }); Slots(); }; Prop("le.second", c2); }
                else if (!(p.Kind == "stripe" && p.What == "fade"))
                {
                    var e = new Slide(0, 20, 1, p.Edge, delegate (double v) { return v.ToString("0", CultureInfo.CurrentCulture) + " %"; }); bool had = p.Edge > 0;
                    LivProp second = null; Action show = delegate { if (second != null) second.Visibility = p.Edge > 0 || p.Kind == "number" && p.What != "none" ? Visibility.Visible : Visibility.Collapsed; };
                    e.Changed += delegate (double v) { Change("edge", delegate { p.Edge = v; }); show(); Slots(); }; Prop("le.edge", e);
                    var c2 = new LivColours(p.Second); c2.Changed += delegate (Color x) { Change("second", delegate { p.Second = x; }); Slots(); };
                    second = new LivProp(T.Get("le.second"), c2); props.Children.Add(second); show();
                }
            }
            var o = new Slide(5, 100, 5, p.See * 100, delegate (double v) { return v.ToString("0", CultureInfo.CurrentCulture) + " %"; }); o.Changed += delegate (double v) { Change("see", delegate { p.See = v / 100; }); }; Prop("le.see", o);
            turn = new Slide(-180, 180, 1, Math.Round(p.Turn), delegate (double v) { return v.ToString("0", CultureInfo.CurrentCulture) + "\u00B0"; }); turn.Changed += delegate (double v) { Change("turn", delegate { p.Turn = v; }); }; Prop("le.turn", turn);
        }
        // Two colours beside each other.
        static FrameworkElement Two(int[] x)
        {
            var g = new Grid { Margin = new Thickness(3), IsHitTestVisible = false }; g.ColumnDefinitions.Add(new ColumnDefinition()); g.ColumnDefinitions.Add(new ColumnDefinition());
            for (int i = 0; i < 2; i++) { var b = new Border { Background = new SolidColorBrush(Ui.Rgb(x[i])), CornerRadius = i == 0 ? new CornerRadius(3, 0, 0, 3) : new CornerRadius(0, 3, 3, 0) }; Grid.SetColumn(b, i); g.Children.Add(b); } return g;
        }
        // Nothing chosen: designs to begin with, on this very sheet. A click puts one on; another one takes its place.
        int mix; LivPiece Under { get { return D.Pieces.Count > 0 && D.Pieces[0].Kind == "design" ? D.Pieces[0] : null; } }
        void Begin()
        {
            if (D.Pieces.Count > 0 && Under == null) { var n = Ui.Label(T.Get("le.pick"), 13.5, Ui.Dim); n.TextWrapping = TextWrapping.Wrap; n.Margin = new Thickness(6, 8, 0, 0); props.Children.Add(n); return; }
            var h = Ui.Bold(T.Get("le.ready"), 14, Ui.Text); h.Margin = new Thickness(6, 4, 0, 10); props.Children.Add(h); var w = new WrapPanel { Margin = new Thickness(5, 0, 0, 0) }; props.Children.Add(w);
            for (int i = 0; i < LivDesign.All.Length; i++) { int k = i; w.Children.Add(new Ready(D, LivDesign.All[k], LivDesign.Pairs[(k + mix) % LivDesign.Pairs.Length], delegate { Put(k); })); }
            var other = new Btn(T.Get("le.other"), Look2.Plain, delegate { mix++; if (Under != null) Put(Math.Max(0, Array.IndexOf(LivDesign.All, Under.What))); else Fill(); }) { HorizontalAlignment = HorizontalAlignment.Left, Margin = new Thickness(5, 8, 0, 0) }; props.Children.Add(other);
        }
        void Put(int k)
        {
            var c = LivDesign.Pairs[(k + mix) % LivDesign.Pairs.Length]; var u = Under;
            if (u == null) D.Ready(LivDesign.All[k], c, "7"); else { D.Step(""); u.What = LivDesign.All[k]; u.Colour = Ui.Rgb(c[0]); u.Second = Ui.Rgb(c[1]); }
            Fill();
        }
        class Ready : Stop
        {
            readonly LivDoc d; readonly LivPiece p; const double W0 = 104, H0 = 70;
            public Ready(LivDoc d, string what, int[] pair, Action a)
            {
                this.d = d; p = new LivPiece { Kind = "design", What = what, X = W0 / 2, Y = H0 / 2, W = W0, H = H0, Colour = Ui.Rgb(pair[0]), Second = Ui.Rgb(pair[1]) }; Say = T.Get("le.design"); Width = W0 + 4; Height = H0 + 4; Padding = new Thickness(0); BorderThickness = new Thickness(2); Margin = new Thickness(0, 0, 4, 4);
                Cursor = Cursors.Hand; Click += a; Child = new Pic(this);
            }
            protected override void Look() { base.Look(); BorderBrush = mark ? Ui.Text : over ? Ui.Dim : Ui.None; }
            class Pic : FrameworkElement
            {
                readonly Ready r; public Pic(Ready r) { this.r = r; IsHitTestVisible = false; }
                protected override void OnRender(DrawingContext dc)
                {
                    var all = new Rect(0, 0, W0, H0); dc.PushClip(new RectangleGeometry(all, 4, 4)); BitmapSource b = null; try { b = r.d.Sheet.Small(); } catch { }
                    if (b != null) { var i = new ImageBrush(b) { Stretch = Stretch.UniformToFill }; dc.DrawRectangle(i, null, all); } else dc.DrawRectangle(Ui.Off, null, all);
                    r.p.Draw(dc, null); dc.Pop();
                }
            }
        }
        static bool Has(string font) { foreach (var f in Fonts.SystemFontFamilies) if (f.Source.Equals(font, StringComparison.OrdinalIgnoreCase)) return true; return false; }

        // -- the list, the top one first --
        void Slots()
        {
            var cur = s.Current as LivSlot; LivPiece at = cur == null ? null : cur.P; list.Children.Clear();
            for (int i = D.Pieces.Count - 1; i >= 0; i--)
            {
                var p = D.Pieces[i];
                var r = new LivSlot(p, p == D.Now, D.Pic, delegate { Change("", delegate { p.Off = !p.Off; }); Fill(); });
                r.Click += delegate { bool keys = s.ByKeys; if (D.Now != p) { Board.Choose(p); } if (keys) { s.Put(Board, true); if (!p.Off) Board.Held(1); } };
                r.Menu = delegate { return Entries(p); }; list.Children.Add(r);
                if (p == at) { s.Settle(); s.Put(r, s.ByKeys); }
            }
        }
        IList<Entry> Entries(LivPiece p)
        {
            var l = new List<Entry>();
            l.Add(new Entry(T.Get("le.twice"), delegate { D.Twice(p); Fill(); }));
            l.Add(new Entry(T.Get("le.mirror"), delegate { D.Now = p; Change("", delegate { p.Flip = !p.Flip; p.Turn = -p.Turn; }); Fill(); }));
            if (D.Pieces.IndexOf(p) < D.Pieces.Count - 1) l.Add(new Entry(T.Get("le.up"), delegate { D.Order(p, 1); Fill(); }));
            if (D.Pieces.IndexOf(p) > 0) l.Add(new Entry(T.Get("le.down"), delegate { D.Order(p, -1); Fill(); }));
            l.Add(null); l.Add(new Entry(T.Get("b.remove"), delegate { D.Remove(p); Fill(); }));
            return l;
        }
        public void Add(string kind)
        {
            string what = "";
            if (kind == "picture")
            {
                string f = Files2.One(T.Get("op.picture") + "|*.png;*.jpg;*.jpeg;*.bmp;*.gif;*.tif;*.tiff"); if (f == null) return;
                what = D.Bring(f); if (what == null) { A.Say(T.Get("op.not")); return; }
            }
            D.Add(kind, Board.Middle, what); Fill(); s.Settle(); bool keys = s.ByKeys; s.Put(Board, keys); if (keys) Board.Held(1);
        }

        bool Keys(Key k, bool ctrl, bool shift)
        {
            if (ctrl && k == Key.Z) { Undo(shift); return true; }
            if (ctrl && k == Key.Y) { Undo(true); return true; }
            if (ctrl && k == Key.S) { Save(); return true; }
            var p = D.Now; if (p == null) return false;
            if (ctrl && k == Key.D) { D.Twice(p); Fill(); return true; }
            if (s.Current != Board && !(s.Current is LivSlot)) return false;
            if (k == Key.Delete) { D.Remove(p); Fill(); if (s.Current == null) s.Put(Board, false); return true; }
            if (k == Key.PageUp || k == Key.PageDown) { D.Order(p, k == Key.PageUp ? 1 : -1); Fill(); return true; }
            return s.Current == Board && Board.Key(k, ctrl, shift);
        }

        // -- the end --
        static string Clean(string n)
        {
            foreach (char c in Path.GetInvalidFileNameChars()) n = n.Replace(c, ' '); n = n.Trim().Trim('.').Trim();
            return System.Text.RegularExpressions.Regex.IsMatch(n, @"^(off|con|prn|aux|nul|com\d|lpt\d)(\..*)?$", System.Text.RegularExpressions.RegexOptions.IgnoreCase) ? "" : n;
        }
        public void Save()
        {
            if (D.Dir != null) { Write(); return; }
            Sheets.Type(s, T.Get("le.name"), "", T.Get("m.livery") + " 1", 40, T.Get("b.save"), delegate (string t)
            {
                string n = Clean(t); if (n == "") return false; string dir = Path.Combine(A.P.Gt5, "liveries", n);
                if (Directory.Exists(dir) || Directory.Exists(Path.Combine(A.P.Gt5, "liveries", "off", n))) { A.Say(T.Get("hdp.f.livthere")); return false; }
                D.Dir = dir; A.Later(Write); return true;
            });
        }
        public void Write()
        {
            if (A.Look && !A.Writes) return;
            if (look != null && look.IsAlive)                   // the other sizes are still being looked for: written as soon as that is done
            {
                if (waits) return; waits = true; var t = look;
                ThreadPool.QueueUserWorkItem(delegate { t.Join(); A.Later(delegate { waits = false; if (open) Write(); }); });
                return;
            }
            if (!A.Look && !A.Free()) return;                    // (the window stays, and what was painted)
            try { D.Save(again); } catch (Exception e) { A.Say(e.Message); return; }
            saved = true; s.CloseAll(); if (A.Look) return; string off = Liveries.Wear(A.P, D.Dir); if (off == null) { A.Say(T.Get("e.oops")); return; }
            A.Mods.TexPack("m.livery", delegate (bool ok) { if (ok) A.Say(Liveries.Done(off)); }, "livery-make");
        }
        void Closed()
        {
            open = false; if (saved || !D.Changed || A.Look) return;
            Layer q = null; bool stay = false;
            q = s.Ask(T.Get("le.keep"), null, T.Get("b.save"), T.Get("le.drop"), delegate { Show(); Save(); }, delegate { if (stay) Show(); });
            q.Stays = true; q.Back = delegate { stay = true; s.Close(q); return true; };       // Escape: back to it
        }
        public bool IsOpen { get { return open; } }
    }

    // The textures of the cars that were seen, as pictures: which one is painted on.
    class LiverySheets
    {
        readonly Shell s; readonly Hub A; readonly string dir; readonly StackPanel list = new StackPanel { Margin = new Thickness(0, 0, 14, 0) }; List<CarSheet> all = new List<CarSheet>(); bool open = true; Layer l;
        string only; public string Only { set { only = value; } }        // the car picked on the first page: its textures alone
        readonly Queue<Pic1> want = new Queue<Pic1>(); bool working;
        public Func<List<CarSheet>> From;            // (pictures and tests: made-up ones)
        public LiverySheets(Shell s, string dir) { this.s = s; A = s.A; this.dir = dir; }

        // A new livery, or one there is: the only texture it has opens at once.
        public void Open()
        {
            var d = new DockPanel(); var car = Liveries.Owner(A, only);
            if (car != null)
            {
                var left = new StackPanel { Width = 300, Margin = new Thickness(4, 0, 24, 0) }; left.Children.Add(CarLook.Photo(A.P, car, 300, 169)); var n = Ui.Bold(car.Full, 16, Ui.Text); n.TextWrapping = TextWrapping.Wrap; n.Margin = new Thickness(2, 14, 0, 2); left.Children.Add(n);
                left.Children.Add(Ui.Label(CarLook.Line(car), 13, Ui.Dim)); var t = Ui.Label(T.Get("le.tip"), 13.5, Ui.Dim); t.TextWrapping = TextWrapping.Wrap; t.Margin = new Thickness(2, 18, 0, 0); left.Children.Add(t); DockPanel.SetDock(left, Dock.Left); d.Children.Add(left);
            }
            d.Children.Add(new Scroll(list)); l = s.Sheet2(T.Get("le.which"), d, 1048, 640, delegate { open = false; });
            var ui = SynchronizationContext.Current; string gt5 = A.P.Gt5; var from = From ?? delegate { return CarSheet.All(gt5); };
            if (A.Look || ui == null) { all = from(); Fill(); return; }
            ThreadPool.QueueUserWorkItem(delegate { var x = from(); ui.Post(delegate { if (!open) return; all = x; Fill(); }, null); });
        }
        void Take(CarSheet c)
        {
            var doc = new LivDoc(dir, c);
            try { c.Whole(); doc.Load(); } catch (Exception e) { ProblemReport.Log(A.P, "livery: " + e.Message); A.Say(T.Get("op.not")); return; }
            s.Close(l); new LiveryEditor(s, doc, all).Show();
        }
        void Fill()
        {
            if (only != null) all = all.FindAll(delegate (CarSheet c) { return c.Car == only; });
            list.Children.Clear(); var mine = LivDoc.Of(dir); var here = all.FindAll(delegate (CarSheet c) { return mine.Contains(c.Hash); });
            if (dir != null && mine.Count == 1 && here.Count == 1) { Take(here[0]); return; }
            var cars = new List<string>(); var by = new Dictionary<string, List<CarSheet>>(); var last = new Dictionary<string, DateTime>();
            foreach (var c in all) { if (Math.Max(c.W, c.H) < 128) continue; List<CarSheet> x; if (!by.TryGetValue(c.Car, out x)) { by[c.Car] = x = new List<CarSheet>(); last[c.Car] = c.Time; cars.Add(c.Car); } x.Add(c); if (c.Time > last[c.Car]) last[c.Car] = c.Time; }
            cars.Sort(delegate (string a, string b) { return a == "" ? 1 : b == "" ? -1 : last[b].CompareTo(last[a]); });      // the car seen last first, what belongs to none at the end
            if (here.Count > 0) Group(T.Get("le.here"), here);
            foreach (string c in cars)
            {
                // Its body before what is inside it.
                var x = by[c]; var cabin = x.FindAll(Inside); if (cabin.Count == x.Count) cabin.Clear(); if (cabin.Count > 0) x = x.FindAll(delegate (CarSheet y) { return !Inside(y); });
                var who = Liveries.Owner(A, c); Group(c == "" ? T.Get("le.rest") : only != null ? T.Get("le.body") : who != null ? who.Full : string.Format(T.Get("le.car"), last[c].ToString("g", CultureInfo.CurrentCulture)), x);
                if (cabin.Count > 0 && only != null) Group(T.Get("le.cabin"), cabin);
            }
            if (all.Count == 0) { var n = new Nothing(T.Get("hdp.f.nodump"), null, "empty") { Margin = new Thickness(0, 40, 0, 0) }; list.Children.Add(n); }
            s.Settle(); var f = new List<Stop>(); Ui.Stops(list, f); if (f.Count > 0) s.Put(f[0], s.ByKeys);
        }
        static bool Inside(CarSheet c) { return c.Part == "interior" || c.Part == "meter" || c.Part == "menu"; }
        void Group(string name, List<CarSheet> of)
        {
            of.Sort(delegate (CarSheet a, CarSheet b) { int n = ((long)b.W * b.H).CompareTo((long)a.W * a.H); return n != 0 ? n : string.CompareOrdinal(a.Hash, b.Hash); });
            list.Children.Add(new TextBlock { Text = name, FontSize = 12.5, Foreground = Ui.Dim, FontWeight = FontWeights.SemiBold, Margin = new Thickness(4, list.Children.Count == 0 ? 4 : 18, 0, 8) });
            var w = new WrapPanel(); list.Children.Add(w); int at = 0; Btn more = null;
            Action next = delegate { int to = Math.Min(of.Count, at + 12); for (; at < to; at++) w.Children.Add(new Pic1(this, of[at])); if (more != null) more.Visibility = at < of.Count ? Visibility.Visible : Visibility.Collapsed; Work(); };
            if (of.Count > 12) { more = new Btn(T.Get("more"), Look2.Plain) { HorizontalAlignment = HorizontalAlignment.Left, Margin = new Thickness(3, 4, 0, 0) }; more.Click += next; list.Children.Add(more); }
            next();
        }
        // One picture after the other, beside everything else.
        void Work()
        {
            var ui = SynchronizationContext.Current;
            if (A.Look || ui == null) { while (want.Count > 0) want.Dequeue().Read(); return; }
            if (working || want.Count == 0 || !open) return; working = true; var p = want.Dequeue();
            ThreadPool.QueueUserWorkItem(delegate { BitmapSource b = null; try { b = p.C.Small(); } catch { } ui.Post(delegate { working = false; p.Show(b); Work(); }, null); });
        }
        class Pic1 : Stop
        {
            public readonly CarSheet C; readonly Image i = new Image { Stretch = Stretch.Uniform, Margin = new Thickness(6) };
            public Pic1(LiverySheets o, CarSheet c)
            {
                C = c; Say = c.W + " x " + c.H; Width = 146; Height = 142; Margin = new Thickness(3); Cursor = Cursors.Hand; Click += delegate { o.Take(c); };
                var t = Ui.Label(Say, 12, Ui.Dim); t.HorizontalAlignment = HorizontalAlignment.Center; t.Margin = new Thickness(0, 0, 0, 7); DockPanel.SetDock(t, Dock.Bottom);
                var d = new DockPanel(); d.Children.Add(t); d.Children.Add(i); Child = d; Look(); o.want.Enqueue(this);
            }
            public void Read() { try { Show(C.Small()); } catch { } }
            public void Show(BitmapSource b) { i.Source = b; }
            protected override void Look() { base.Look(); Background = over || mark ? Ui.Hot : Ui.Card; }
        }
    }
}
