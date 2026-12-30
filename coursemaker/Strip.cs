// GT5 Course Maker: the hills, seen from the side: the lap laid out flat along the bottom of the window. Pull the line up or down.
using System;
using System.Collections.Generic;
using System.Windows;
using System.Windows.Automation;
using System.Windows.Input;
using System.Windows.Media;

namespace Gt5CourseMaker
{
    class Strip : FrameworkElement
    {
        public Doc D; public double Over = -1, Ride = -1; public event Action Moved, Used; const double Left = 16, Right = 16, Top = 30, Under = 14;
        bool held; double grabS; Point from; double lo, hi, span;
        public Strip(Doc d)
        {
            D = d; Focusable = true; FocusVisualStyle = null; ClipToBounds = true; AutomationProperties.SetName(this, S.Get("strip.name")); D.Changed += delegate { InvalidateVisual(); }; D.Loaded += delegate { InvalidateVisual(); }; SizeChanged += delegate { InvalidateVisual(); };
        }
        double SAt(double x) { return Math.Max(0, Math.Min(1, (x - Left) / Math.Max(1, ActualWidth - Left - Right))) * D.L.Length; }
        double XAt(double s) { return Left + s / D.L.Length * (ActualWidth - Left - Right); }
        void Range() { Earth(); if (held) return; lo = 1e9; hi = -1e9; foreach (var r in D.R.Rows) { lo = Math.Min(lo, r[7]); hi = Math.Max(hi, r[7]); } if (earth != null) foreach (double e in earth) lo = Math.Min(lo, e); double mid = (lo + hi) / 2; span = Math.Max(24, (hi - lo) * 1.12); lo = mid - span / 2; hi = mid + span / 2; }
        // The scenery's own ground under the road's middle.
        double[] earth; int earthOf = -1;
        void Earth()
        {
            if (earthOf == D.Version) return; earthOf = D.Version; earth = null; var land = D.S != null && D.S.Lies ? Land.Of(D.R.TemplateCode) : null; if (land == null) return; var cum = D.R.Cumulative(); earth = new double[D.R.N]; for (int i = 0; i < earth.Length; i++) earth[i] = Math.Min(D.R.Rows[i][7], land.At(D.R.Rows[i][6], D.R.Rows[i][8]));
        }
        double YAt(double h) { return Top + (hi - h) / span * (ActualHeight - Top - Under); }

        protected override void OnMouseLeftButtonDown(MouseButtonEventArgs e) { if (!D.Has || D.L == null) return; Focus(); CaptureMouse(); held = true; from = e.GetPosition(this); grabS = SAt(from.X); D.Begin(); e.Handled = true; }
        protected override void OnMouseMove(MouseEventArgs e) { Move(e.GetPosition(this)); }
        internal void Hold(double part, double y) { held = true; from = new Point(0, y); grabS = D.L.Length * part; D.Begin(); }          // for the self test
        internal void Let() { held = false; D.End(); }
        internal void Move(Point p)
        {
            if (!D.Has || D.L == null) return; double was = Over;
            if (held) { if (Math.Abs(p.Y - from.Y) > 2 || D.Dragging && !ReferenceEquals(D.L, D.FromLap)) D.Raise(grabS, (from.Y - p.Y) / Math.Max(20, ActualHeight - Top - Under) * span, Math.Max(120, D.L.Length * 0.055)); Over = grabS; } else Over = SAt(p.X);
            Cursor = Cursors.SizeNS; if (Over != was || held) { InvalidateVisual(); if (Moved != null) Moved(); }
        }
        protected override void OnMouseLeftButtonUp(MouseButtonEventArgs e) { if (!held) return; held = false; ReleaseMouseCapture(); bool did = !ReferenceEquals(D.L, D.FromLap); D.End(); InvalidateVisual(); if (did && Used != null) Used(); }
        protected override void OnLostMouseCapture(MouseEventArgs e) { if (held) { held = false; D.End(); InvalidateVisual(); } }
        protected override void OnMouseLeave(MouseEventArgs e) { if (!held) { Over = -1; InvalidateVisual(); if (Moved != null) Moved(); } }
        protected override void OnKeyDown(KeyEventArgs e)
        {
            if (!D.Has || D.L == null) return; double step = D.L.Length / 60;
            if (e.Key == Key.Left || e.Key == Key.Right) { Over = D.L.Wrap((Over < 0 ? 0 : Over) + (e.Key == Key.Left ? -step : step)); InvalidateVisual(); if (Moved != null) Moved(); e.Handled = true; }
            else if ((e.Key == Key.Up || e.Key == Key.Down) && Over >= 0) { D.Raise(Over, e.Key == Key.Up ? 1 : -1, Math.Max(120, D.L.Length * 0.055)); e.Handled = true; }
        }
        static readonly Brush Fill = Ui.Fix(Color.FromArgb(255, 0xC9, 0xB9, 0x92)), Soil = Ui.Fix(Color.FromArgb(255, 0xA8, 0x93, 0x68)), Faint = Ui.Fix(Color.FromArgb(46, 0x26, 0x27, 0x2A)), Soft = Ui.Fix(Color.FromArgb(180, 0x26, 0x27, 0x2A));
        protected override void OnRender(DrawingContext g)
        {
            double W = ActualWidth, H = ActualHeight; if (W < 40 || H < 40) return; g.DrawRectangle(Ui.Paper, null, new Rect(0, 0, W, H)); if (!D.Has || D.L == null) return; Range();
            // height lines every 5, 10, 20 or 50 m
            double step = 5; foreach (double q in new[] { 5.0, 10, 20, 50, 100 }) { step = q; if (q / span * (H - Top - Under) > 15) break; } var thin = new Pen(Faint, 1); double low = 1e9, high = -1e9; foreach (var r in D.R.Rows) { low = Math.Min(low, r[7]); high = Math.Max(high, r[7]); }
            for (double h = low; h < hi; h += step) { double y = Math.Round(YAt(h)) + 0.5; g.DrawLine(thin, new Point(Left, y), new Point(W - Right, y)); }
            var cum = D.R.Cumulative(); double total = Math.Max(1, cum[cum.Length - 1]), wide = W - Left - Right; var area = new StreamGeometry(); var line = new StreamGeometry();
            using (var a = area.Open()) using (var l = line.Open())
            {
                a.BeginFigure(new Point(Left, H), true, true); double lastX = -9; bool begun = false;
                for (int i = 0; i < D.R.N; i++) { double x = Left + cum[i] / total * wide; if (x - lastX < 1.2 && i < D.R.N - 1) continue; lastX = x; var p = new Point(x, YAt(D.R.Rows[i][7])); a.LineTo(p, false, false); if (!begun) { l.BeginFigure(p, false, false); begun = true; } else l.LineTo(p, true, true); }
                a.LineTo(new Point(W - Right, H), false, false);
            }
            area.Freeze(); line.Freeze(); g.DrawGeometry(Fill, null, area);
            if (earth != null) { var soil = new StreamGeometry(); using (var a = soil.Open()) { a.BeginFigure(new Point(Left, H), true, true); double lastX = -9; for (int i = 0; i < D.R.N; i++) { double x = Left + cum[i] / total * wide; if (x - lastX < 1.2 && i < D.R.N - 1) continue; lastX = x; a.LineTo(new Point(x, YAt(earth[i])), false, false); } a.LineTo(new Point(W - Right, H), false, false); } soil.Freeze(); g.DrawGeometry(Soil, null, soil); }
            // colours as on the map
            var grad = new LinearGradientBrush { StartPoint = new Point(0, YAt(high)), EndPoint = new Point(0, YAt(low) + 0.01), MappingMode = BrushMappingMode.Absolute }; for (int i = 0; i <= 4; i++) grad.GradientStops.Add(new GradientStop(high - low < 4 ? MapView.Tone(0) : MapView.Tone(1 - i / 4.0), i / 4.0)); grad.Freeze();
            g.DrawGeometry(null, new Pen(Ui.Ink, 6) { LineJoin = PenLineJoin.Round, StartLineCap = PenLineCap.Round, EndLineCap = PenLineCap.Round }, line); g.DrawGeometry(null, new Pen(grad, 3) { LineJoin = PenLineJoin.Round, StartLineCap = PenLineCap.Round, EndLineCap = PenLineCap.Round }, line);
            int n = 0; double lastT = -20; foreach (var p in D.L.Parts) { if (!Doc.Counts(p)) continue; n++; double x = XAt((p.S0 + p.S1) / 2); if (x - lastT < 17) continue; lastT = x; var t = Ui.Write(n.ToString(), 12, Soft, true); g.DrawText(t, new Point(x - t.Width / 2, 7)); }
            foreach (double at in D.S.Closed ? new[] { D.L.Line } : new[] { D.L.Line, D.R.GoalDistance / Math.Max(1, D.R.Length) * D.L.Length }) { double x = XAt(at); for (int i = 0; i < 6; i++) for (int j = 0; j < 2; j++) g.DrawRectangle((i + j) % 2 == 0 ? Ui.White : Ui.Black, null, new Rect(x - 4 + j * 4, H - 24 + i * 4, 4, 4)); }
            Mark(g, Ride, Ui.Red, false, cum, total); if (Over >= 0) Mark(g, Over, Ui.Ink, true, cum, total);
        }
        void Mark(DrawingContext g, double s, Brush b, bool say, double[] cum, double total)
        {
            if (s < 0) return; double f = s / D.L.Length, x = Left + f * (ActualWidth - Left - Right); int i = Array.BinarySearch(cum, f * total); if (i < 0) i = ~i; i = Math.Max(0, Math.Min(D.R.N - 1, i)); double y = YAt(D.R.Rows[i][7]);
            g.DrawLine(new Pen(b, 1.5), new Point(x, Top - 6), new Point(x, ActualHeight)); g.DrawEllipse(say ? Ui.White : Ui.Red, Ui.Line2(Ui.CInk, 2), new Point(x, y), 6.5, 6.5); if (!say) return;
            double low = 1e9; foreach (var r in D.R.Rows) low = Math.Min(low, r[7]); int a = Math.Max(0, i - 6), c = Math.Min(D.R.N - 1, i + 6); double grade = cum[c] > cum[a] ? (D.R.Rows[c][7] - D.R.Rows[a][7]) / (cum[c] - cum[a]) * 100 : 0;
            var t = Ui.Write((D.R.Rows[i][7] - low).ToString("0") + " " + S.Get("unit.m") + "   " + (grade > 0.5 ? "+" : "") + grade.ToString("0") + " %", 12.5, Ui.White, false); double w = t.Width + 16, tx = Math.Max(4, Math.Min(ActualWidth - w - 4, x + 10)); g.DrawRoundedRectangle(Ui.Ink, null, new Rect(tx, 4, w, 22), 11, 11); g.DrawText(t, new Point(tx + 8, 15 - t.Height / 2));
        }
    }
}
