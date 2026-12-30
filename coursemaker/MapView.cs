// GT5 Course Maker: the map, a sheet of paper. A line drawn on it becomes the road; after that the road can be taken
// hold of anywhere and pulled. What can't be built stays at the last place that can.
using System;
using System.Collections.Generic;
using System.Windows;
using System.Windows.Automation;
using System.Windows.Input;
using System.Windows.Media;
using System.Windows.Media.Imaging;

namespace Gt5CourseMaker
{
    enum Tool { Draw, Shape, Width, Hills, Piece }

    class MapView : FrameworkElement
    {
        public Doc D; Tool tool = Tool.Draw; public bool OneWay; public Piece Carried;
        public double X, Y, Zoom = 0.42;                       // the place in the middle, dots per metre
        public int Selected = -1; public double Over = -1;      // the corner taken; the place of the road under the mouse
        public double Ride = -1; public double[] Car;            // the ride's place; the car in the game: x, y, heading
        public event Action Picked, Moved, Used; public event Action<string> Say;
        public bool Mini;                                       // the small one in a corner of the 3D view: only the road and the car

        enum Doing { Nothing, Pan, Stroke, Corner, Pull, Radius, Start, Width, Hill }
        Doing doing; Point from, last; double fromX, fromY, grabS, grabV; int grabId; bool moved, space;
        readonly List<double[]> line = new List<double[]>(); Shape ghost; Lap ghostLap;
        int drawn = -1; StreamGeometry mid, edge, verge; readonly List<double[]> trees = new List<double[]>(); double meanW = 13; static ImageBrush grain; BitmapSource under; double underScale;

        public MapView(Doc d)
        {
            D = d; ClipToBounds = true; Focusable = true; FocusVisualStyle = null; AutomationProperties.SetName(this, S.Get("map.name"));
            D.Changed += delegate { var c = D.Country; if (Mini || c != country) fresh = true; if (under != null && c != country) { X += Middle(c).X - Middle(country).X; Y += Middle(c).Y - Middle(country).Y; } if (fresh && !Mini && under == null && ActualWidth > 20) Fit(); country = c; if (fresh && Mini) Fit(); InvalidateVisual(); }; D.Loaded += delegate { country = D.Country; under = null; Selected = -1; Over = -1; ghost = null; if (Picked != null) Picked(); fresh = true; if (ActualWidth > 20) Fit(); InvalidateVisual(); };
            rest.Tick += delegate { rest.Stop(); if (doing == Doing.Pan) { rest.Start(); return; } if (sheetOf != null && D.Country == sheetOf) { Sheet(sheetOf, ActualWidth, ActualHeight); InvalidateVisual(); } };
            SizeChanged += delegate(object s, SizeChangedEventArgs e) { if (fresh || e.PreviousSize.Width < 10) Fit(); InvalidateVisual(); };
        }
        bool fresh = true; Land country;
        public Tool Tool { get { return tool; } set { if (tool == value) return; tool = value; ghost = null; if (value != Tool.Shape) Take(-1); Over = -1; InvalidateVisual(); } }

        // A picture to draw over: so many metres a dot.
        public void Lay(BitmapSource b, double metres) { under = b; underScale = metres; X = Middle(D.Country).X; Y = Middle(D.Country).Y; if (ActualWidth > 20) Zoom = Math.Min((ActualWidth - 40) / (b.PixelWidth * metres), (ActualHeight - 40) / (b.PixelHeight * metres)); fresh = false; InvalidateVisual(); }
        public bool Laid { get { return under != null; } }
        static Point Middle(Land c) { return c == null ? new Point() : new Point(c.MidX, -c.MidZ); }
        // ---- places -------------------------------------------------------------------------------------------------------
        Point At(double x, double y) { return new Point(ActualWidth / 2 + (x - X) * Zoom, ActualHeight / 2 - (y - Y) * Zoom); }
        double[] Of(Point p) { return new[] { X + (p.X - ActualWidth / 2) / Zoom, Y - (p.Y - ActualHeight / 2) / Zoom }; }
        public void Fit()
        {
            if (ActualWidth < 20) return; fresh = false; double edge = Mini ? 34 : 130;
            if (!D.Has) { var c = D.Country; X = c == null ? 0 : c.MidX; Y = c == null ? 0 : -c.MidZ; Zoom = Math.Max(0.2, Math.Min(ActualWidth, ActualHeight) / (c == null ? 1500 : Math.Min(1900, c.Across * 1.06))); InvalidateVisual(); return; }
            double x0 = 1e9, x1 = -1e9, y0 = 1e9, y1 = -1e9; foreach (var r in D.R.Rows) { x0 = Math.Min(x0, r[6]); x1 = Math.Max(x1, r[6]); y0 = Math.Min(y0, -r[8]); y1 = Math.Max(y1, -r[8]); }
            X = (x0 + x1) / 2; Y = (y0 + y1) / 2; Zoom = Math.Min((ActualWidth - edge) / Math.Max(50, x1 - x0), (ActualHeight - edge - (Mini ? 0 : 44)) / Math.Max(50, y1 - y0)); Zoom = Math.Max(0.03, Math.Min(2, Zoom)); if (!Mini) Y += 24 / Zoom; InvalidateVisual();
        }
        public void Closer(double f, Point at) { var w = Of(at); Zoom = Math.Max(0.03, Math.Min(6, Zoom * f)); var n = Of(at); X += w[0] - n[0]; Y += w[1] - n[1]; InvalidateVisual(); }
        internal void Choose(int id) { Take(id); }
        // For pictures: a line half drawn; a piece held over the road.
        internal void Demo(List<double[]> l) { line.Clear(); doing = l == null ? Doing.Nothing : Doing.Stroke; if (l != null) { line.AddRange(l); last = At(l[l.Count - 1][0], l[l.Count - 1][1]); } InvalidateVisual(); }
        internal void DemoPiece(double part) { if (part < 0) { ghost = null; return; } double x, y, a, b, k; D.L.At(D.L.Length * part, out x, out y, out a, out b, out k); var p = At(x - b * 2, y + a * 2); Try(p, D.L.Length * part); InvalidateVisual(); }
        void Take(int id) { if (Selected == id) return; Selected = id; InvalidateVisual(); if (Picked != null) Picked(); }

        // ---- the mouse ------------------------------------------------------------------------------------------------------
        double Near(Point p, out double off) { var w = Of(p); off = 1e9; if (D.L == null) return -1; double s = D.L.Nearest(w[0], w[1], out off); return s; }
        double Band { get { return Math.Max(13, meanW * Zoom / 2 + 7); } }
        // What lies under the mouse for the Shape tool.
        Doing What(Point p, out int id, out double s)
        {
            id = -1; s = -1; if (!D.Has || D.L == null) return Doing.Nothing;
            if (Selected >= 0) { Point h; if (Handle(out h) && (h - p).Length < 14) { id = Selected; return Doing.Radius; } }
            if (D.S.Closed) { var f = Flag(); if ((f - p).Length < 17) return Doing.Start; }
            double best = 17; foreach (var q in D.L.Parts) if (q.Arc) { double x, y, a, b, c; D.L.At((q.S0 + q.S1) / 2, out x, out y, out a, out b, out c); double d = (At(x, y) - p).Length; if (d < best) { best = d; id = q.Id; } }
            if (id >= 0) return Doing.Corner;
            double off; s = Near(p, out off); if (Math.Abs(off) * Zoom < Band) { var part = D.L.Parts[D.L.PartAt(s)]; if (part.Arc) { id = part.Id; return Doing.Corner; } return Doing.Pull; }
            s = -1; return Doing.Nothing;
        }
        Point Flag() { double x, y, tx, ty, k; D.L.At(D.L.Line, out x, out y, out tx, out ty, out k); double o = Math.Max(meanW / 2 * Zoom, 6) + 17; var p = At(x, y); return new Point(p.X - ty * o, p.Y - tx * o); }
        // The handle that makes the chosen corner tighter or wider: inside the bend.
        bool Handle(out Point h)
        {
            h = new Point(); var b = D.L == null ? null : D.L.Bend(Selected); if (b == null) return false; double x, y, tx, ty, k; D.L.At((b.S0 + b.S1) / 2, out x, out y, out tx, out ty, out k); double g = b.Turn > 0 ? 1 : -1, o = Math.Max(meanW / 2 * Zoom, 6) + 26; var p = At(x, y); h = new Point(p.X - ty * g * o, p.Y - tx * g * o); return true;
        }

        protected override void OnMouseLeftButtonDown(MouseButtonEventArgs e)
        {
            Focus(); CaptureMouse(); from = last = e.GetPosition(this); moved = false; fromX = X; fromY = Y; e.Handled = true;
            if (space) { doing = Doing.Pan; return; }
            if (tool == Tool.Draw) { doing = Doing.Stroke; line.Clear(); line.Add(Of(from)); Over = -1; InvalidateVisual(); return; }
            if (tool == Tool.Piece) { DropAt(from); return; }
            int id; double s, off;
            if (tool == Tool.Shape)
            {
                doing = What(from, out id, out s); grabId = id; grabS = s;
                if (doing == Doing.Corner) { Take(id); double x, y, a, b, c; var q = D.L.Bend(id); D.L.At((q.S0 + q.S1) / 2, out x, out y, out a, out b, out c); fromX = x; fromY = y; }
                else if (doing == Doing.Radius) { var n = D.S.Find(id); grabV = n == null ? 60 : D.L.Radius(id); }
                else if (doing == Doing.Nothing) { doing = Doing.Pan; Take(-1); }
                else Take(-1);
            }
            else
            {
                s = Near(from, out off); if (D.L == null || Math.Abs(off) * Zoom > Band + 26) { doing = Doing.Pan; return; }
                grabS = s; grabV = Math.Abs(off); doing = tool == Tool.Width ? Doing.Width : Doing.Hill;
            }
            if (doing != Doing.Pan) D.Begin();
        }
        protected override void OnMouseRightButtonDown(MouseButtonEventArgs e) { if (doing != Doing.Nothing) return; Focus(); CaptureMouse(); from = last = e.GetPosition(this); fromX = X; fromY = Y; doing = Doing.Pan; e.Handled = true; }
        protected override void OnMouseDown(MouseButtonEventArgs e) { if (e.ChangedButton == MouseButton.Middle && doing == Doing.Nothing) { CaptureMouse(); from = last = e.GetPosition(this); fromX = X; fromY = Y; doing = Doing.Pan; } base.OnMouseDown(e); }
        protected override void OnMouseUp(MouseButtonEventArgs e) { if (doing != Doing.Nothing && (e.ChangedButton != MouseButton.Left || doing == Doing.Pan)) Finish(); base.OnMouseUp(e); }
        protected override void OnMouseLeftButtonUp(MouseButtonEventArgs e) { if (doing != Doing.Nothing && doing != Doing.Pan) Finish(); }
        protected override void OnLostMouseCapture(MouseEventArgs e) { if (doing != Doing.Nothing) Finish(); }
        protected override void OnMouseLeave(MouseEventArgs e) { if (doing == Doing.Nothing) { Over = -1; ghost = null; InvalidateVisual(); if (Moved != null) Moved(); } }
        protected override void OnMouseWheel(MouseWheelEventArgs e) { Closer(Math.Pow(1.0016, e.Delta), e.GetPosition(this)); e.Handled = true; }

        protected override void OnMouseMove(MouseEventArgs e) { Move(e.GetPosition(this)); }
        internal void Move(Point p)
        {
            double dx = (p.X - from.X) / Zoom, dy = -(p.Y - from.Y) / Zoom; last = p; if ((p - from).Length > 3) moved = true;
            switch (doing)
            {
                case Doing.Nothing: Hover(p); return;
                case Doing.Pan: X = fromX - dx; Y = fromY - dy; InvalidateVisual(); return;
                case Doing.Stroke: { var w = Of(p); var q = line[line.Count - 1]; if (Math.Abs(w[0] - q[0]) + Math.Abs(w[1] - q[1]) > 2 / Zoom) line.Add(w); InvalidateVisual(); return; }
            }
            if (!moved) return;
            if (doing == Doing.Corner) Pull(grabId, fromX + dx, fromY + dy);
            else if (doing == Doing.Pull) New(grabS, dx, dy);
            else if (doing == Doing.Radius)
            {
                var b = D.FromLap.Bend(grabId); if (b == null) return; double x, y, tx, ty, k; D.FromLap.At((b.S0 + b.S1) / 2, out x, out y, out tx, out ty, out k); double g = b.Turn > 0 ? 1 : -1, d = ((p.X - from.X) * -ty * g + (p.Y - from.Y) * -tx * g); double r = grabV * Math.Exp(d / 75);
                D.Reshape(delegate(Shape c) { var n = c.Find(grabId); if (n != null) n.R = r; }, grabId, true, null);
            }
            else if (doing == Doing.Start) { double off; var w = Of(p); double s = D.FromLap.Nearest(w[0], w[1], out off); D.StartAt(s); }
            else if (doing == Doing.Width) { double off; Shape b = D.From; var w = Of(p); D.FromLap.Nearest(w[0], w[1], out off); double was = Builder.Width(D.FromLap, grabS); D.Widen(grabS, was + 2 * (Math.Abs(off) - grabV) * (Zoom < 0.6 ? 0.6 : 1), 150); Over = grabS; }
            else if (doing == Doing.Hill) { D.Raise(grabS, (from.Y - p.Y) * 0.16, 260); Over = grabS; }
            if (Moved != null) Moved();
        }
        // The bend follows the mouse: its middle, not its corner point.
        void Pull(int id, double x, double y)
        {
            double ax = x, ay = y; var b = D.From.Find(id); if (b == null) return; double x0, y0, tx, ty, k; var bend = D.FromLap.Bend(id); if (bend == null) return; D.FromLap.At((bend.S0 + bend.S1) / 2, out x0, out y0, out tx, out ty, out k);
            double nx = b.X + x - x0, ny = b.Y + y - y0;
            for (int go = 0; go < 3; go++)
            {
                double mx = nx, my = ny; if (!D.Reshape(delegate(Shape c) { var n = c.Find(id); n.X = mx; n.Y = my; }, id, true, null)) return;
                var now = D.L.Bend(id); if (now == null) return; D.L.At((now.S0 + now.S1) / 2, out x0, out y0, out tx, out ty, out k); double ex = ax - x0, ey = ay - y0; if (Math.Sqrt(ex * ex + ey * ey) * Zoom < 3 || Math.Sqrt(ex * ex + ey * ey) > 60) return; nx += ex * 0.8; ny += ey * 0.8;
            }
        }
        void New(double s, double dx, double dy)
        {
            double x, y, tx, ty, k; D.FromLap.At(s, out x, out y, out tx, out ty, out k); double across = Math.Abs(-ty * dx + tx * dy); if (across * Zoom < 5) return;
            var part = D.FromLap.Parts[D.FromLap.PartAt(s)]; int id = D.From.NextId; grabId = id;
            if (D.Reshape(delegate(Shape c) { int i = c.IndexOf(part.Id); if (i < 0) return; double r = Math.Max(45, Math.Min(260, Math.Min(s - part.S0, part.S1 - s) * 0.5)); c.Insert(i + 1, x + dx, y + dy, r); }, id, true, null) && Selected != id) Take(id);
        }
        // The same from the 3D view: the corner, or the place of a straight, moved by so much.
        internal void Drag3(ref int id, double s, double dx, double dy)
        {
            if (id < 0) { grabId = -1; New(s, dx, dy); return; }
            var b = D.FromLap.Bend(id); if (b == null) return; double x, y, tx, ty, k; D.FromLap.At((b.S0 + b.S1) / 2, out x, out y, out tx, out ty, out k); if (Selected != id) Take(id); Pull(id, x + dx, y + dy);
        }
        void Finish()
        {
            var was = doing; doing = Doing.Nothing; if (IsMouseCaptured) ReleaseMouseCapture();
            if (was == Doing.Stroke) { Stroked(); return; }
            if (was != Doing.Pan) { D.End(); if (moved && Used != null) Used(); if (Selected >= 0 && D.S.Find(Selected) == null) Take(-1); }
            Hover(last);
        }
        public void Hover(Point p)
        {
            double was = Over; int id; double s = -1, off; Cursor c = Cursors.Arrow;
            if (tool == Tool.Draw) c = Cursors.Pen;
            else if (tool == Tool.Shape) { var w = What(p, out id, out s); hot = w; hotId = id; c = w == Doing.Nothing ? Cursors.Arrow : w == Doing.Radius ? Cursors.SizeAll : Cursors.Hand; if (id >= 0 && D.L.Bend(id) != null) s = D.L.Apex(id); }
            else { s = Near(p, out off); if (s >= 0 && Math.Abs(off) * Zoom > Band + 26) s = -1; if (s >= 0) c = tool == Tool.Hills ? Cursors.SizeNS : tool == Tool.Width ? Cursors.SizeWE : Cursors.Hand; if (tool == Tool.Piece) Try(p, s); }
            Cursor = space ? Cursors.SizeAll : c; Over = s; if (Over != was || tool == Tool.Piece || tool == Tool.Shape) InvalidateVisual(); if (Over != was && Moved != null) Moved();
        }
        Doing hot; int hotId = -1;
        void Try(Point p, double s)
        {
            ghost = null; ghostLap = null; if (Carried == null || Carried.Tunes || s < 0 || D.S == null) return; var w = Of(p); double off; D.L.Nearest(w[0], w[1], out off); var c = D.S.Copy(); int held; if (!Carried.Put(c, D.L, s, off >= 0, out held)) return; var f = c.Fit(held); if (f == null) return; ghost = f; ghostLap = new Lap(f);
        }
        void DropAt(Point p)
        {
            ReleaseMouseCapture(); if (Carried == null || D.S == null) return; double off, s = Near(p, out off); if (s < 0 || Math.Abs(off) * Zoom > Band + 26) return; bool left = off >= 0; int held = -1; bool ok = false;
            var piece = Carried; if (piece.Tunes) ok = D.Tune(delegate(Shape c, Lap l) { int h; piece.Put(c, l, s, left, out h); }, null); else ok = D.Reshape(delegate(Shape c) { piece.Put(c, D.L, s, left, out held); }, held, true, null);
            ghost = null; if (!ok) { if (Say != null) Say(S.Get("say.noroom")); return; } if (Used != null) Used(); InvalidateVisual();
        }

        // A finished line: the road, or a new piece of it when it starts and ends on it.
        void Stroked()
        {
            double len = 0; for (int i = 1; i < line.Count; i++) len += Math.Sqrt((line[i][0] - line[i - 1][0]) * (line[i][0] - line[i - 1][0]) + (line[i][1] - line[i - 1][1]) * (line[i][1] - line[i - 1][1]));
            var l = new List<double[]>(line); line.Clear(); InvalidateVisual(); if (len * Zoom < 60 || l.Count < 5) return;
            if (D.Has && D.L != null)
            {
                double o1, o2, close = Math.Max(30, 26 / Zoom); D.L.Nearest(l[0][0], l[0][1], out o1); D.L.Nearest(l[l.Count - 1][0], l[l.Count - 1][1], out o2);
                if (Math.Abs(o1) < close && Math.Abs(o2) < close) { var p = Lines.Patch(D.S, D.L, D.R, l); bool room = p == null || Inside(p); if (p != null && room && D.Replace(p, null)) { if (Used != null) Used(); return; } if (!room) { if (Say != null) Say(S.Get("say.noroom")); return; } }
            }
            Line(l, !OneWay);
        }
        bool Inside(Shape s) { var land = Land.Of(s.Place); return land == null || land.Takes(new Lap(s), D.L); }
        public bool Line(List<double[]> l, bool closed)
        {
            bool had = D.Has; var s = Stroke.Road(l, closed, 13.5, 1.7); if (s == null) { if (Say != null) Say(S.Get("say.small")); return false; }
            s.Place = D.T.Template; s.Seat = Shape.Drawn; var lap = new Lap(s); Builder.Hills(s, lap, D.T.Rolling, D.P.Seed); if (!D.Replace(s, null)) { if (Say != null) Say(S.Get("say.small")); return false; }
            if (had && Say != null) Say("undo:" + S.Get("say.newroad")); if (Used != null) Used(); Settle(); return true;
        }
        // The road may be larger than the line was: all of it stays in sight.
        void Settle() { double x0 = 1e9, x1 = -1e9, y0 = 1e9, y1 = -1e9; foreach (var r in D.R.Rows) { var p = At(r[6], -r[8]); x0 = Math.Min(x0, p.X); x1 = Math.Max(x1, p.X); y0 = Math.Min(y0, p.Y); y1 = Math.Max(y1, p.Y); } if (x0 < 20 || y0 < 20 || x1 > ActualWidth - 20 || y1 > ActualHeight - 20) Fit(); }

        // ---- the keyboard ------------------------------------------------------------------------------------------------------
        protected override void OnKeyDown(KeyEventArgs e)
        {
            if (e.Key == Key.Space) { space = true; Cursor = Cursors.SizeAll; e.Handled = true; return; }
            if (e.Key == Key.Escape) { if (doing == Doing.Stroke) { line.Clear(); doing = Doing.Nothing; ReleaseMouseCapture(); InvalidateVisual(); e.Handled = true; } else if (D.Dragging) { D.Cancel(); doing = Doing.Nothing; ReleaseMouseCapture(); e.Handled = true; } else if (Selected >= 0) { Take(-1); e.Handled = true; } return; }
            if (D.S == null) return; bool arrows = e.Key == Key.Left || e.Key == Key.Right || e.Key == Key.Up || e.Key == Key.Down;
            if (Selected >= 0 && arrows) { Nudge(e.Key == Key.Left ? -1 : e.Key == Key.Right ? 1 : 0, e.Key == Key.Up ? 1 : e.Key == Key.Down ? -1 : 0); e.Handled = true; }
            else if (arrows) { X += (e.Key == Key.Left ? -60 : e.Key == Key.Right ? 60 : 0) / Zoom; Y += (e.Key == Key.Up ? 60 : e.Key == Key.Down ? -60 : 0) / Zoom; InvalidateVisual(); e.Handled = true; }
            else if (e.Key == Key.Delete || e.Key == Key.Back) { Remove(); e.Handled = true; }
            else if (e.Key == Key.OemPeriod || e.Key == Key.OemComma) { if (Along != null) Along(e.Key == Key.OemPeriod ? 1 : -1); e.Handled = true; }
        }
        public event Action<int> Along;
        // The chosen corner, a few dots further.
        public void Nudge(double x, double y) { double m = 6 / Zoom; int id = Selected; if (id >= 0) D.Reshape(delegate(Shape c) { var n = c.Find(id); if (n != null) { n.X += x * m; n.Y += y * m; } }, id, true, "nudge" + id); }
        // The corner after the chosen one, or before it.
        public void Next(int d) { var l = D.L.Parts.FindAll(delegate(Part p) { return p.Arc; }); if (l.Count == 0) return; int i = l.FindIndex(delegate(Part p) { return p.Id == Selected; }); i = i < 0 ? (d > 0 ? 0 : l.Count - 1) : (i + d + l.Count) % l.Count; Take(l[i].Id); See(D.L.Apex(l[i].Id)); }
        // That place of the lap stays inside the map.
        public void See(double s) { if (ActualWidth < 40) return; double x, y, a, b, k; D.L.At(s, out x, out y, out a, out b, out k); var p = At(x, y); if (p.X < 60 || p.Y < 60 || p.X > ActualWidth - 60 || p.Y > ActualHeight - 60) { X = x; Y = y; InvalidateVisual(); } }
        public void Stick(double x, double y, double zoom, double dt) { if (x == 0 && y == 0 && zoom == 0) return; X += x * 900 * dt / Zoom; Y += y * 900 * dt / Zoom; Zoom = Math.Max(0.03, Math.Min(6, Zoom * Math.Exp(zoom * 1.5 * dt))); InvalidateVisual(); }
        public void DropHere(double s) { double x, y, a, b, k; D.L.At(s, out x, out y, out a, out b, out k); DropAt(At(x - b * 2, y + a * 2)); }
        protected override void OnKeyUp(KeyEventArgs e) { if (e.Key == Key.Space) { space = false; Hover(last); e.Handled = true; } }
        public void Remove() { int id = Selected; if (id < 0) return; if (D.S.Nodes.Count <= 3) { if (Say != null) Say(S.Get("say.few")); return; } if (D.Reshape(delegate(Shape c) { int i = c.IndexOf(id); if (i >= 0) { if (c.StartNode == id) { c.StartNode = c.Nodes[c.Prev(i) < 0 ? 0 : c.Prev(i)].Id; c.LineAt = -1; } c.Nodes.RemoveAt(i); } }, -1, true, null)) { Take(-1); if (Used != null) Used(); } else if (Say != null) Say(S.Get("say.noroom")); }

        // ---- drawing ------------------------------------------------------------------------------------------------------------
        void Rebuild()
        {
            if (drawn == D.Version && mid != null) return; drawn = D.Version; mid = edge = verge = null; trees.Clear(); if (!D.Has) return; var r = D.R; int n = r.N; double sum = 0;
            mid = new StreamGeometry(); using (var g = mid.Open()) { g.BeginFigure(new Point(r.Rows[0][6], -r.Rows[0][8]), false, r.Closed); for (int i = 1; i < n; i += 2) g.LineTo(new Point(r.Rows[i][6], -r.Rows[i][8]), true, true); g.LineTo(new Point(r.Rows[n - 1][6], -r.Rows[n - 1][8]), true, true); } mid.Freeze();
            for (int i = 0; i < n; i++) { double ex = r.Rows[i][3] - r.Rows[i][9], ez = r.Rows[i][5] - r.Rows[i][11]; sum += Math.Sqrt(ex * ex + ez * ez); } meanW = sum / n;
            edge = Ribbon(r, 3, 9); verge = Ribbon(r, 0, 12);
            // a few trees where the woods are, for the look of it
            var t = D.T; double x0 = 1e9, x1 = -1e9, y0 = 1e9, y1 = -1e9; for (int i = 0; i < n; i += 4) { x0 = Math.Min(x0, r.Rows[i][6]); x1 = Math.Max(x1, r.Rows[i][6]); y0 = Math.Min(y0, r.Rows[i][8]); y1 = Math.Max(y1, r.Rows[i][8]); }
            if (t.Forest <= 0) return; double c = Math.Max(95, Math.Max(x1 - x0, y1 - y0) / 22);
            for (int a = (int)Math.Floor(x0 / c) - 3; a <= x1 / c + 3; a++) for (int b = (int)Math.Floor(y0 / c) - 3; b <= y1 / c + 3; b++)
                {
                    double x = (a + 0.2 + 0.6 * World.Hash(a, b, 91)) * c, z = (b + 0.2 + 0.6 * World.Hash(a, b, 92)) * c; if (World.Woods(t, D.P.Seed, x, z) < 0.55 && World.Hash(a, b, 93) > 0.06) continue;
                    double best = 1e9; for (int i = 0; i < n; i += 5) { double dx = r.Rows[i][6] - x, dz = r.Rows[i][8] - z; best = Math.Min(best, dx * dx + dz * dz); } if (best < 48 * 48 || best > 900 * 900) continue; trees.Add(new[] { x, -z, 0.8 + 0.4 * World.Hash(a, b, 94) });
                }
            trees.Sort(delegate(double[] p, double[] q) { return q[1].CompareTo(p[1]); });
        }
        static StreamGeometry Ribbon(StoredRoad r, int a, int b)
        {
            var s = new StreamGeometry { FillRule = FillRule.Nonzero }; int n = r.N; using (var g = s.Open())
            {
                g.BeginFigure(new Point(r.Rows[0][a], -r.Rows[0][a + 2]), true, true); for (int i = 1; i < n; i++) g.LineTo(new Point(r.Rows[i][a], -r.Rows[i][a + 2]), false, true); for (int i = n - 1; i >= 0; i--) g.LineTo(new Point(r.Rows[i][b], -r.Rows[i][b + 2]), false, true);
            }
            s.Freeze(); return s;
        }
        internal static ImageBrush Grain()
        {
            if (grain != null) return grain; const int N = 192; var px = new byte[N * N * 4]; var r = new Rng(77);
            for (int i = 0; i < N * N; i++) { double v = r.Next(), x = i % N, y = i / N; double fibre = World.Noise(x / 24.0 * 2, y / 3.0, 5) - 0.5; int a = (int)(v * v * v * 34 + Math.Max(0, fibre) * 14); px[i * 4 + 3] = (byte)a; px[i * 4] = (byte)(0x30 * a / 255); px[i * 4 + 1] = (byte)(0x48 * a / 255); px[i * 4 + 2] = (byte)(0x60 * a / 255); }
            grain = new ImageBrush(BitmapSource.Create(N, N, 96, 96, PixelFormats.Pbgra32, null, px, N * 4)) { TileMode = TileMode.Tile, Viewport = new Rect(0, 0, N, N), ViewportUnits = BrushMappingMode.Absolute }; grain.Freeze(); return grain;
        }
        static readonly Brush Green = Ui.Fix(Ui.Rgb(0x55805A)), Olive = Ui.Fix(Ui.Rgb(0x7E8A4A)), Ice = Ui.Fix(Ui.Rgb(0x8FB3B8)), Soft = Ui.Fix(Color.FromArgb(38, 0x26, 0x27, 0x2A)), RedSoft = Ui.Fix(Color.FromArgb(150, 0xD8, 0x2B, 0x26)), VergeB = Ui.Fix(Color.FromArgb(70, 0x6E, 0x8A, 0x50));

        protected override void OnRender(DrawingContext g)
        {
            double W = ActualWidth, H = ActualHeight; if (W < 4 || H < 4) return; Rebuild();
            g.DrawRectangle(Ui.Paper, null, new Rect(0, 0, W, H)); g.DrawRectangle(Grain(), null, new Rect(0, 0, W, H));
            if (under != null && tool == Tool.Draw) { var mid0 = Middle(D.Country); var a = At(mid0.X - under.PixelWidth * underScale / 2, mid0.Y + under.PixelHeight * underScale / 2); g.PushOpacity(0.55); g.DrawImage(under, new Rect(a.X, a.Y, under.PixelWidth * underScale * Zoom, under.PixelHeight * underScale * Zoom)); g.Pop(); }
            var ground = D.Country; if (ground != null && !Mini && ground.Paper(delegate { Dispatcher.BeginInvoke(new Action(InvalidateVisual)); })) Hills(g, ground, W, H);
            // folds and a frame, as on a printed map
            var fold = new Pen(Ui.Fix(Color.FromArgb(26, 0x6A, 0x4E, 0x28)), 1.4); g.DrawLine(fold, new Point(W / 3, 0), new Point(W / 3 + 3, H)); g.DrawLine(fold, new Point(W * 2 / 3, 0), new Point(W * 2 / 3 - 2, H)); g.DrawLine(fold, new Point(0, H / 2), new Point(W, H / 2 + 3));
            var m = new MatrixTransform(Zoom, 0, 0, -Zoom, W / 2 - X * Zoom, H / 2 + Y * Zoom);
            if (D.Has)
            {
                if (!Mini) Trees(g);
                bool thin = meanW * Zoom < 10; double dim = doing == Doing.Stroke ? 0.3 : 1; g.PushOpacity(dim); g.PushTransform(m);
                if (!thin) g.DrawGeometry(VergeB, null, verge);
                if (tool == Tool.Hills) Heights(g, Math.Max(10, meanW * Zoom) / Zoom);
                else
                {
                    if (thin) g.DrawGeometry(null, new Pen(Ui.Ink, 11 / Zoom) { LineJoin = PenLineJoin.Round }, mid); else g.DrawGeometry(Ui.Ink, new Pen(Ui.Ink, 1.5 / Zoom) { LineJoin = PenLineJoin.Round }, edge);
                    if (tool == Tool.Width && !thin) g.DrawGeometry(null, new Pen(Ui.Fix(Ui.CRed), 2.4 / Zoom) { LineJoin = PenLineJoin.Round }, edge);
                }
                g.DrawGeometry(null, new Pen(Ui.Paper, 1.7 / Zoom) { DashStyle = new DashStyle(new[] { 5.0, 4.0 }, 0) }, mid); g.Pop();
                if (Mini) { g.Pop(); if (Ride >= 0) Dot(g, Ride); if (Car != null) CarAt(g, Car[0], Car[1], Car[2]); return; }
                Start(g); g.Pop(); if (ghost != null) Ghost(g, m); else if (doing != Doing.Stroke) { if (tool == Tool.Shape) Corners(g); else if (Over >= 0) Spot(g); }
                if (Ride >= 0) Dot(g, Ride); if (Car != null) CarAt(g, Car[0], Car[1], Car[2]);
            }
            else if (doing != Doing.Stroke && under == null) Empty(g);
            if (doing == Doing.Stroke && line.Count > 1) Pencil(g);
            Scale(g);
        }
        // The scenery's own hills, printed: light and shade, contour lines, and what lies outside of it.
        static readonly Brush Off = Ui.Fix(Color.FromArgb(54, 0x5A, 0x48, 0x30)); static readonly Color Brown = Color.FromArgb(120, 0x9A, 0x6A, 0x3A);
        void Hills(DrawingContext g, Land c, double W, double H)
        {
            var a = At(c.X0, -c.Z0); g.DrawImage(c.Shade, new Rect(a.X, a.Y, (c.X1 - c.X0) * Zoom, (c.Z1 - c.Z0) * Zoom));
            // the lines are thousands of strokes: drawn once into a sheet, which goes along until the map stands still again
            if (sheetOf != c || sheetW != W || sheetH != H || Program.Pictures) Sheet(c, W, H); else if (sheetX != X || sheetY != Y || sheetZ != Zoom) { rest.Stop(); rest.Start(); }
            var o = At(sheetX, sheetY); double k = Zoom / sheetZ; g.PushClip(new RectangleGeometry(new Rect(0, 0, W, H))); g.DrawImage(sheet, new Rect(o.X - W / 2 * k, o.Y - H / 2 * k, W * k, H * k)); g.Pop();
            g.PushTransform(Metres(W, H)); g.DrawGeometry(Off, null, c.Outside); g.DrawGeometry(null, new Pen(Ui.Fix(Color.FromArgb(130, 0x5A, 0x48, 0x30)), 1.4 / Zoom) { DashStyle = new DashStyle(new[] { 6.0, 4.0 }, 0) }, c.Edge); g.Pop();
        }
        MatrixTransform Metres(double W, double H) { return new MatrixTransform(Zoom, 0, 0, -Zoom, W / 2 - X * Zoom, H / 2 + Y * Zoom); }
        RenderTargetBitmap sheet; Land sheetOf; double sheetW, sheetH, sheetX, sheetY, sheetZ = 1; readonly System.Windows.Threading.DispatcherTimer rest = new System.Windows.Threading.DispatcherTimer { Interval = TimeSpan.FromMilliseconds(110) };
        void Sheet(Land c, double W, double H)
        {
            rest.Stop(); var v = new DrawingVisual(); using (var g = v.RenderOpen())
            {
                g.PushTransform(Metres(W, H)); var thin = Ui.Fix(Color.FromArgb((byte)(Math.Max(0, Math.Min(1, (Zoom - 0.05) / 0.2)) * 105), Brown.R, Brown.G, Brown.B)); if (Zoom > 0.055) g.DrawGeometry(null, new Pen(thin, 0.9 / Zoom), c.Thin); g.DrawGeometry(null, new Pen(Ui.Fix(Brown), 1.5 / Zoom), c.Bold); g.Pop();
            }
            var from = PresentationSource.FromVisual(this); double k = from == null || from.CompositionTarget == null ? 1 : from.CompositionTarget.TransformToDevice.M11; int w = Math.Max(1, (int)Math.Ceiling(W * k)), h = Math.Max(1, (int)Math.Ceiling(H * k));
            if (sheet == null || sheet.PixelWidth != w || sheet.PixelHeight != h) sheet = new RenderTargetBitmap(w, h, 96 * k, 96 * k, PixelFormats.Pbgra32); else sheet.Clear(); sheet.Render(v); sheetOf = c; sheetW = W; sheetH = H; sheetX = X; sheetY = Y; sheetZ = Zoom;
        }
        void Trees(DrawingContext g)
        {
            var b = D.T.Snow > 0 ? Ice : D.T.Code == "toscana" ? Olive : Green; var pen = Ui.Line2(Ui.CInk, 1.3); double k = Math.Max(0.55, Math.Min(1.7, Zoom / 0.3)) * 1.0; bool fir = D.T.Code == "eifel" || D.T.Code == "alaska" || D.T.Code == "aso" || D.T.Code == "liege" || D.T.Code == "eifel_kart";
            foreach (var t in trees)
            {
                var p = At(t[0], t[1]); if (p.X < -20 || p.Y < -20 || p.X > ActualWidth + 20 || p.Y > ActualHeight + 20) continue; double s = 9 * k * t[2]; g.DrawLine(pen, new Point(p.X, p.Y), new Point(p.X, p.Y + s * 0.55));
                if (fir) { var f = new StreamGeometry(); using (var c = f.Open()) { c.BeginFigure(new Point(p.X, p.Y - s * 1.6), true, true); c.LineTo(new Point(p.X + s * 0.72, p.Y), true, true); c.LineTo(new Point(p.X - s * 0.72, p.Y), true, true); } f.Freeze(); g.DrawGeometry(b, pen, f); } else g.DrawEllipse(b, pen, new Point(p.X, p.Y - s * 0.6), s * 0.75, s * 0.68);
            }
        }
        static Color Mix(Color a, Color b, double f) { return Color.FromRgb((byte)(a.R + (b.R - a.R) * f), (byte)(a.G + (b.G - a.G) * f), (byte)(a.B + (b.B - a.B) * f)); }
        public static Color Tone(double f) { Color lo = Ui.Rgb(0x2F6B7A), mid = Ui.Rgb(0xD49A2C), hi = Ui.Rgb(0xC1372B); return f < 0.5 ? Mix(lo, mid, f * 2) : Mix(mid, hi, f * 2 - 1); }
        void Heights(DrawingContext g, double w)
        {
            double lo = 1e9, hi = -1e9; foreach (var r in D.R.Rows) { lo = Math.Min(lo, r[7]); hi = Math.Max(hi, r[7]); } g.DrawGeometry(null, new Pen(Ui.Ink, w + 3 / Zoom) { LineJoin = PenLineJoin.Round }, mid); int step = 6, n = D.R.N;
            for (int i = 0; i + 1 < n; i += step) { int j = Math.Min(n - 1, i + step); var a = D.R.Rows[i]; var b = D.R.Rows[j]; g.DrawLine(new Pen(Ui.Fix(Tone((a[7] + b[7] - 2 * lo) / 2 / Math.Max(4, hi - lo))), w) { StartLineCap = PenLineCap.Round, EndLineCap = PenLineCap.Round }, new Point(a[6], -a[8]), new Point(b[6], -b[8])); }
        }
        void Start(DrawingContext g)
        {
            if (D.L == null) return; if (!D.S.Closed) Checks(g, D.R.GoalDistance / Math.Max(1, D.R.Length) * D.L.Length, false); Checks(g, D.L.Line, true);
            var f = Flag(); bool h = tool == Tool.Shape && (hot == Doing.Start || doing == Doing.Start); g.DrawLine(Ui.Line2(Ui.CInk, 2.4), new Point(f.X - 5, f.Y + 13), new Point(f.X - 5, f.Y - 11)); var flag = new StreamGeometry(); using (var c = flag.Open()) { c.BeginFigure(new Point(f.X - 5, f.Y - 11), true, true); c.LineTo(new Point(f.X + (h ? 15 : 12), f.Y - 5), true, true); c.LineTo(new Point(f.X - 5, f.Y + 2), true, true); } flag.Freeze(); g.DrawGeometry(h ? Ui.RedHot : Ui.Red, Ui.Line2(Ui.CInk, 1.6), flag);
        }
        void Checks(DrawingContext g, double at, bool way)
        {
            double x, y, tx, ty, k; D.L.At(at, out x, out y, out tx, out ty, out k); var p = At(x, y); double half = Math.Max(meanW / 2 * Zoom, 6.5); double ang = Math.Atan2(-ty, tx) * 180 / Math.PI; g.PushTransform(new TranslateTransform(p.X, p.Y)); g.PushTransform(new RotateTransform(ang));
            double q = half / 2.5; for (int i = 0; i < 5; i++) for (int j = 0; j < 2; j++) g.DrawRectangle((i + j) % 2 == 0 ? Ui.White : Ui.Black, null, new Rect((j - 1) * q, -half + i * q, q, q));
            if (way) { var arrow = new StreamGeometry(); using (var c = arrow.Open()) { c.BeginFigure(new Point(q + 6, -4.6), false, false); c.LineTo(new Point(q + 11.5, 0), true, true); c.LineTo(new Point(q + 6, 4.6), true, true); } arrow.Freeze(); g.DrawGeometry(null, Ui.Line2(Colors.White, 2.2), arrow); }
            g.Pop(); g.Pop();
        }
        void Corners(DrawingContext g)
        {
            int n = 0; foreach (var p in D.L.Parts)
            {
                if (!p.Arc) continue; bool counts = Doc.Counts(p); if (counts) n++; double x, y, tx, ty, k; D.L.At((p.S0 + p.S1) / 2, out x, out y, out tx, out ty, out k); var c = At(x, y); bool sel = p.Id == Selected, h = hotId == p.Id && doing == Doing.Nothing; double r = sel ? 8 : h ? 7.5 : counts ? 4.6 : 3.4; g.DrawEllipse(sel ? Ui.Red : Ui.White, Ui.Line2(Ui.CInk, 2), c, r, r);
                if (!counts) continue; double s = p.Turn > 0 ? 1 : -1, o = Math.Max(meanW / 2 * Zoom, 6) + 14; var t = Ui.Write(n.ToString(), 13, Ui.Ink, true); var tp = new Point(c.X + ty * s * o - t.Width / 2, c.Y + tx * s * o - t.Height / 2); var tg = t.BuildGeometry(tp); g.DrawGeometry(null, new Pen(Ui.Paper, 4) { LineJoin = PenLineJoin.Round }, tg); g.DrawGeometry(Ui.Ink, null, tg);
            }
            if (Over >= 0 && hot == Doing.Pull && doing == Doing.Nothing) { double x, y, tx, ty, k; D.L.At(Over, out x, out y, out tx, out ty, out k); var c = At(x, y); g.DrawEllipse(Ui.Red, Ui.Line2(Colors.White, 2), c, 7, 7); g.DrawLine(Ui.Line2(Colors.White, 1.8), new Point(c.X - 3, c.Y), new Point(c.X + 3, c.Y)); g.DrawLine(Ui.Line2(Colors.White, 1.8), new Point(c.X, c.Y - 3), new Point(c.X, c.Y + 3)); }
            Point hp; if (Selected >= 0 && Handle(out hp))
            {
                var b = D.L.Bend(Selected); double x, y, tx, ty, k; D.L.At((b.S0 + b.S1) / 2, out x, out y, out tx, out ty, out k); var c = At(x, y); g.DrawLine(new Pen(Ui.Ink, 1.6) { DashStyle = DashStyles.Dot }, c, hp); bool h = hot == Doing.Radius || doing == Doing.Radius; double ang = Math.Atan2(hp.Y - c.Y, hp.X - c.X) * 180 / Math.PI;
                g.DrawEllipse(h ? Ui.Red : Ui.Ink, null, hp, 10.5, 10.5); g.PushTransform(new TranslateTransform(hp.X, hp.Y)); g.PushTransform(new RotateTransform(ang)); var a = Ui.Line2(Colors.White, 1.7); g.DrawLine(a, new Point(-5.5, 0), new Point(5.5, 0)); g.DrawLine(a, new Point(-5.5, 0), new Point(-3, -2.6)); g.DrawLine(a, new Point(-5.5, 0), new Point(-3, 2.6)); g.DrawLine(a, new Point(5.5, 0), new Point(3, -2.6)); g.DrawLine(a, new Point(5.5, 0), new Point(3, 2.6)); g.Pop(); g.Pop();
            }
        }
        void Pill(DrawingContext g, string s, Point at) { var t = Ui.Write(s, 13, Ui.White, false); var r = new Rect(at.X - t.Width / 2 - 9, at.Y - 13, t.Width + 18, 26); r.X = Math.Max(6, Math.Min(ActualWidth - r.Width - 6, r.X)); r.Y = Math.Max(6, Math.Min(ActualHeight - 32, r.Y)); g.DrawRoundedRectangle(Ui.Ink, null, r, 13, 13); g.DrawText(t, new Point(r.X + 9, r.Y + 13 - t.Height / 2)); }
        void Spot(DrawingContext g)
        {
            double x, y, tx, ty, k; D.L.At(Over, out x, out y, out tx, out ty, out k); var c = At(x, y); double half = Math.Max(Builder.Width(D.L, Over) / 2 * Zoom, 6);
            if (tool == Tool.Width) { var a = new Point(c.X - ty * half, c.Y - tx * half); var b = new Point(c.X + ty * half, c.Y + tx * half); g.DrawLine(Ui.Line2(Ui.CRed, 3), a, b); g.DrawEllipse(Ui.White, Ui.Line2(Ui.CInk, 2), a, 6, 6); g.DrawEllipse(Ui.White, Ui.Line2(Ui.CInk, 2), b, 6, 6); Pill(g, Builder.Width(D.L, Over).ToString("0.0") + " " + S.Get("unit.m"), new Point(c.X, c.Y - half - 24)); }
            else if (tool == Tool.Hills || tool == Tool.Piece) { g.DrawEllipse(Ui.White, Ui.Line2(Ui.CInk, 2), c, 8, 8); g.DrawLine(Ui.Line2(Ui.CInk, 2), new Point(c.X, c.Y - 5), new Point(c.X, c.Y + 5)); Pill(g, (HeightAt(Over) - Lowest()).ToString("0") + " " + S.Get("unit.m"), new Point(c.X, c.Y - half - 26)); }
        }
        double HeightAt(double s) { double f = s / D.L.Length * D.R.Length; var c = D.R.Cumulative(); int i = Array.BinarySearch(c, f); if (i < 0) i = ~i; i = Math.Max(0, Math.Min(D.R.N - 1, i)); return D.R.Rows[i][7]; }
        double Lowest() { double lo = 1e9; foreach (var r in D.R.Rows) lo = Math.Min(lo, r[7]); return lo; }
        void Ghost(DrawingContext g, Transform m)
        {
            // only what would be new
            var s = new StreamGeometry(); using (var c = s.Open()) { int n = Math.Max(20, (int)(ghostLap.Length / 6)); bool on = false; Point was = new Point(); for (int i = 0; i <= n; i++) { double x, y, a, b, k, off; ghostLap.At(ghostLap.Length * i / n * 0.99999, out x, out y, out a, out b, out k); D.L.Nearest(x, y, out off); bool fresh2 = Math.Abs(off) > 1.5; if (fresh2 && !on) { c.BeginFigure(i == 0 ? new Point(x, y) : was, false, false); on = true; } if (on) c.LineTo(new Point(x, y), true, true); if (!fresh2) on = false; was = new Point(x, y); } } s.Freeze(); g.PushTransform(m); g.DrawGeometry(null, new Pen(Ui.Red, Math.Max(10, meanW * Zoom) / Zoom) { LineJoin = PenLineJoin.Round, StartLineCap = PenLineCap.Round, EndLineCap = PenLineCap.Round }, s); g.DrawGeometry(null, new Pen(Ui.White, 1.7 / Zoom) { DashStyle = new DashStyle(new[] { 5.0, 4.0 }, 0) }, s); g.Pop();
        }
        void Dot(DrawingContext g, double s) { double x, y, a, b, k; D.L.At(s / Math.Max(1, D.R.Length) * D.L.Length, out x, out y, out a, out b, out k); CarAt(g, x, y, Math.Atan2(b, a) * 180 / Math.PI); }
        void CarAt(DrawingContext g, double x, double y, double heading)
        {
            var p = At(x, y); g.PushTransform(new TranslateTransform(p.X, p.Y)); g.PushTransform(new RotateTransform(-heading)); var c = Ui.Line2(Ui.CInk, 1.8); g.DrawRoundedRectangle(Ui.Ink, null, new Rect(-8, -8.5, 5.5, 17), 1.5, 1.5); g.DrawRoundedRectangle(Ui.Ink, null, new Rect(3.5, -8.5, 5.5, 17), 1.5, 1.5); g.DrawRoundedRectangle(Ui.Red, c, new Rect(-12, -6.5, 24, 13), 5, 5); g.DrawRoundedRectangle(Ui.Ink, null, new Rect(-1, -4.4, 5, 8.8), 1.6, 1.6); g.DrawRoundedRectangle(Ui.Ink, null, new Rect(-8.6, -4, 3, 8), 1.4, 1.4); g.Pop(); g.Pop();
        }
        void Pencil(DrawingContext g)
        {
            var s = new StreamGeometry(); double len = 0; using (var c = s.Open()) { c.BeginFigure(At(line[0][0], line[0][1]), false, false); for (int i = 1; i < line.Count; i++) { c.LineTo(At(line[i][0], line[i][1]), true, true); len += Math.Sqrt((line[i][0] - line[i - 1][0]) * (line[i][0] - line[i - 1][0]) + (line[i][1] - line[i - 1][1]) * (line[i][1] - line[i - 1][1])); } } s.Freeze();
            var a = At(line[0][0], line[0][1]); bool near = len * Zoom > 200 && (a - last).Length < 60 && !OneWay; g.DrawGeometry(null, Ui.Line2(Ui.CInk, 11), s); g.DrawGeometry(null, new Pen(Ui.Paper, 1.7) { DashStyle = new DashStyle(new[] { 5.0, 4.0 }, 0) }, s); g.DrawEllipse(near ? Ui.Red : Ui.White, Ui.Line2(Ui.CInk, 2.4), a, near ? 12 : 8, near ? 12 : 8); Pill(g, Ui.Km(len), new Point(last.X, last.Y - 34));
        }
        void Empty(DrawingContext g)
        {
            double W = ActualWidth, H = ActualHeight, u = Math.Min(W, H) / 640; g.PushTransform(new TranslateTransform(W / 2, H / 2)); g.PushTransform(new ScaleTransform(u, u));
            g.DrawGeometry(null, new Pen(Ui.Fix(Color.FromArgb(60, 0x26, 0x27, 0x2A)), 5) { DashStyle = new DashStyle(new[] { 3.0, 2.6 }, 0), DashCap = PenLineCap.Round, StartLineCap = PenLineCap.Round }, Geometry.Parse("M-150,120 C-290,110 -270,-60 -170,-120 S-20,-160 30,-100 S120,-60 190,-110 S310,-20 230,70 S60,130 -150,120 Z")); g.Pop(); g.Pop();
            var t = Ui.Write(S.Get("map.empty"), Math.Max(26, 40 * u), Ui.Ink, true); g.DrawText(t, new Point(W / 2 - t.Width / 2, H / 2 - t.Height / 2 - 12 * u)); var t2 = Ui.Write(S.Get("map.empty2"), 15, Ui.Fix(Color.FromArgb(190, 0x26, 0x27, 0x2A)), false); g.DrawText(t2, new Point(W / 2 - t2.Width / 2, H / 2 + t.Height / 2 - 4 * u));
        }
        void Scale(DrawingContext g)
        {
            double m = 50; foreach (double q in new[] { 50.0, 100, 200, 500, 1000, 2000 }) { m = q; if (q * Zoom > 62) break; } double w = m * Zoom, x = 18, y = ActualHeight - 18; g.DrawRoundedRectangle(Ui.Paper, null, new Rect(x - 7, y - 23, w + 14, 60), 6, 6); var p = Ui.Line2(Ui.CInk, 2); g.DrawLine(p, new Point(x, y), new Point(x + w, y)); g.DrawLine(p, new Point(x, y - 5), new Point(x, y)); g.DrawLine(p, new Point(x + w, y - 5), new Point(x + w, y));
            var t = Ui.Write(m >= 1000 ? m / 1000 + " " + S.Get("unit.km") : m + " " + S.Get("unit.m"), 12, Ui.Ink, false); g.DrawText(t, new Point(x + w / 2 - t.Width / 2, y - 20));
        }
    }
}
