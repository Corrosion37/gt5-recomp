// GT5 Course Maker: the elevation profile under the map, and the row of numbers above it.
using System;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Windows.Forms;

namespace Gt5CourseMaker
{
    class ProfileStrip : Control
    {
        public TrackGeometry Geo;
        public int Selected = -1;
        public double HoverS = -1;
        public event Action<double> HoverChanged;
        public event Action<int> SectionClicked;
        public bool RoadEditable;                         // dragging up or down raises or lowers the road
        public double Reach = 250;
        public StoredRoad Road;                           // the road being edited: its start/finish stretch is shown and left alone
        public event Action<int, double, bool> RoadLift;  // row, metres up, finished
        readonly int L = Dpi.S(54), R = Dpi.S(16), T = Dpi.S(26), B = Dpi.S(24);   // margins, grown with the screen's scaling
        bool lifting; int liftRow; float liftY; double liftScale;

        public ProfileStrip()
        {
            SetStyle(ControlStyles.AllPaintingInWmPaint | ControlStyles.OptimizedDoubleBuffer | ControlStyles.UserPaint | ControlStyles.ResizeRedraw, true);
            Height = 140;
        }

        double zlo, zhi;
        void Range()
        {
            zlo = double.MaxValue; zhi = double.MinValue;
            for (int i = 0; i < Geo.N; i++) { zlo = Math.Min(zlo, Geo.Z[i]); zhi = Math.Max(zhi, Geo.Z[i]); }
            double span = Math.Max(20, zhi - zlo);
            double mid = (zlo + zhi) / 2;
            zlo = mid - span * 0.6; zhi = mid + span * 0.6;
        }
        float Xs(double s) { return L + (float)(s / Math.Max(1, Geo.Length)) * (Width - L - R); }
        float Ys(double z) { return T + (float)((zhi - z) / Math.Max(1e-6, zhi - zlo)) * (Height - T - B); }

        protected override void OnPaint(PaintEventArgs e)
        {
            var g = e.Graphics;
            g.Clear(Look.Panel);
            g.SmoothingMode = SmoothingMode.AntiAlias;
            Look.Draw(g, S.Get("pf.title"), Look.F(8f, FontStyle.Bold), new Rectangle(Dpi.S(14), Dpi.S(4), Dpi.S(300), Dpi.S(18)), Look.Dim, TextFormatFlags.Left | TextFormatFlags.VerticalCenter);
            if (Geo == null || Geo.N < 2) return;
            Range();
            int ph = Height - T - B;
            // Section bands.
            int n = Geo.SectionStart.Length;
            for (int k = 0; k < n; k++)
            {
                float a = Xs(Geo.SectionStart[k]), b = Xs(Geo.SectionEnd[k]);
                if (b - a < 0.5f) continue;
                if (k == Selected) using (var br = new SolidBrush(Color.FromArgb(34, Look.Section(k)))) g.FillRectangle(br, a, T, b - a, ph);
                using (var br = new SolidBrush(k == Selected ? Look.Section(k) : Color.FromArgb(150, Look.Section(k)))) g.FillRectangle(br, a, Height - B + Dpi.S(4), b - a - 1, Dpi.S(k == Selected ? 5 : 3));
            }
            // The start/finish stretch, which the road tools leave as it is.
            double la, lb;
            bool onRoad = RoadEditable && Road != null && Road.N == Geo.N;
            if (onRoad && RoadEdit.Locked(Road, out la, out lb))
                using (var hb = new HatchBrush(HatchStyle.WideUpwardDiagonal, Color.FromArgb(70, TrackCanvas.LockColor), Color.FromArgb(14, TrackCanvas.LockColor)))
                    g.FillRectangle(hb, Xs(la), T, Xs(lb) - Xs(la), ph);
            // Grid lines and heights.
            double step = Nice((zhi - zlo) / 3);
            using (var pen = new Pen(Look.Line))
                for (double z = Math.Ceiling(zlo / step) * step; z <= zhi; z += step)
                {
                    float y = Ys(z);
                    g.DrawLine(pen, L, y, Width - R, y);
                    Look.Draw(g, Math.Round(z) + " " + S.Get("unit.m"), Look.F(8f), new Rectangle(0, (int)y - Dpi.S(8), L - Dpi.S(6), Dpi.S(16)), Look.Faint, TextFormatFlags.Right | TextFormatFlags.VerticalCenter);
                }
            double kmStep = Nice(Geo.Length / 1000 / Math.Max(2, Math.Min(8, (Width - L - R) / Dpi.S(70))));   // fewer labels on a narrow window
            for (double km = 0; km <= Geo.Length / 1000 + 1e-9; km += kmStep)
            {
                float x = Xs(km * 1000);
                Look.Draw(g, km.ToString("0.#") + " " + S.Get("unit.km"), Look.F(8f), new Rectangle((int)x - Dpi.S(30), Height - B + Dpi.S(8), Dpi.S(60), Dpi.S(14)), Look.Faint, TextFormatFlags.HorizontalCenter | TextFormatFlags.Top);
            }
            // The profile.
            int cols = Math.Max(2, Width - L - R);
            var top = new PointF[cols + 1];
            for (int c = 0; c <= cols; c++)
            {
                double s = Geo.Length * c / cols;
                int i = Geo.IndexAt(s);
                top[c] = new PointF(L + c, Ys(Geo.Z[i]));
            }
            using (var path = new GraphicsPath())
            {
                path.AddLines(top);
                path.AddLine(top[cols].X, T + ph, top[0].X, T + ph);
                path.CloseFigure();
                using (var br = new LinearGradientBrush(new RectangleF(0, T - 1, 10, ph + 2), Color.FromArgb(110, Look.Blue), Color.FromArgb(10, Look.Blue), 90f))
                    g.FillPath(br, path);
            }
            using (var pen = new Pen(Look.BlueHot, Dpi.S(2f)) { LineJoin = LineJoin.Round }) g.DrawLines(pen, top);
            // Corner ticks along the top.
            foreach (var c in Geo.Corners)
            {
                float x = Xs(c.S);
                using (var pen = new Pen(Color.FromArgb(70, 232, 234, 240))) g.DrawLine(pen, x, T, x, T + Dpi.S(4));
            }
            if (RoadEditable && HoverS >= 0)
            {
                // The stretch a lift would move.
                int at = Geo.IndexAt(lifting ? Geo.S[liftRow] : HoverS);
                double s0 = Geo.S[at], reach = onRoad ? RoadEdit.ReachAt(Road, at, Reach) : Reach;
                float a = Xs(Math.Max(0, s0 - reach)), b = Xs(Math.Min(Geo.Length, s0 + reach));
                if (reach > 0) using (var br = new SolidBrush(Color.FromArgb(28, 255, 255, 255))) g.FillRectangle(br, a, T, b - a, ph);
            }
            if (HoverS >= 0)
            {
                int i = Geo.IndexAt(HoverS);
                float x = Xs(Geo.S[i]), y = Ys(Geo.Z[i]);
                using (var pen = new Pen(Color.FromArgb(160, 255, 255, 255))) g.DrawLine(pen, x, T, x, T + ph);
                using (var b = new SolidBrush(Color.White)) g.FillEllipse(b, x - Dpi.S(4f), y - Dpi.S(4f), Dpi.S(8f), Dpi.S(8f));
                int j = Math.Min(Geo.N - 1, Geo.IndexAt(Geo.S[i] + 20)), k0 = Math.Max(0, Geo.IndexAt(Geo.S[i] - 20));
                double ds = Geo.S[j] - Geo.S[k0];
                double grade = ds > 1 ? (Geo.Z[j] - Geo.Z[k0]) / ds * 100 : 0;
                string t = string.Format(S.Get("pf.hover"), Units.Km(Geo.S[i]), Math.Round(Geo.Z[i]), (grade >= 0 ? "+" : "") + grade.ToString("0.0"));
                var f = Look.F(8.5f);
                var sz = TextRenderer.MeasureText(t, f);
                float bx = x + Dpi.S(10); if (bx + sz.Width + Dpi.S(14) > Width - R) bx = x - sz.Width - Dpi.S(24);
                var r = new RectangleF(bx, Dpi.S(3), sz.Width + Dpi.S(14), Dpi.S(20));
                Look.FillRound(g, Color.FromArgb(240, 34, 38, 50), r, Dpi.S(4f));
                Look.Draw(g, t, f, Rectangle.Round(r), Look.Text, TextFormatFlags.HorizontalCenter | TextFormatFlags.VerticalCenter);
            }
            else
            {
                string t = string.Format(S.Get("pf.summary"), Math.Round(Geo.Stats.HeightDiff), Math.Round(Geo.Stats.MaxGrade * 100));
                Look.Draw(g, t, Look.F(8.5f), new Rectangle(0, Dpi.S(4), Width - R, Dpi.S(18)), Look.Faint, TextFormatFlags.Right | TextFormatFlags.VerticalCenter);
            }
            using (var pen = new Pen(Look.Line)) g.DrawLine(pen, 0, 0, Width, 0);
        }

        static double Nice(double v)
        {
            double p = Math.Pow(10, Math.Floor(Math.Log10(Math.Max(1e-9, v))));
            double m = v / p;
            return (m < 1.5 ? 1 : m < 3.5 ? 2 : m < 7.5 ? 5 : 10) * p;
        }

        double SAt(int x)
        {
            if (Geo == null || x < L || x > Width - R) return -1;
            return (x - L) / (double)Math.Max(1, Width - L - R) * Geo.Length;
        }
        protected override void OnMouseMove(MouseEventArgs e)
        {
            base.OnMouseMove(e);
            if (lifting)
            {
                if (RoadLift != null) RoadLift(liftRow, (liftY - e.Y) / liftScale, false);
                return;
            }
            Cursor = RoadEditable && SAt(e.X) >= 0 ? Cursors.SizeNS : Cursors.Default;
            double s = SAt(e.X);
            if (s != HoverS) { HoverS = s; Invalidate(); if (HoverChanged != null) HoverChanged(s); }
        }
        protected override void OnMouseLeave(EventArgs e)
        {
            base.OnMouseLeave(e);
            if (lifting) return;
            HoverS = -1; Invalidate(); if (HoverChanged != null) HoverChanged(-1);
        }
        protected override void OnMouseDown(MouseEventArgs e)
        {
            base.OnMouseDown(e);
            double s = SAt(e.X);
            if (s < 0) return;
            if (SectionClicked != null) SectionClicked(Geo.Sec[Geo.IndexAt(s)]);
            if (RoadEditable && e.Button == MouseButtons.Left)
            {
                lifting = true; liftRow = Geo.IndexAt(s); liftY = e.Y; Capture = true;
                liftScale = (Height - T - B) / Math.Max(1e-6, zhi - zlo);
            }
        }
        protected override void OnMouseUp(MouseEventArgs e)
        {
            base.OnMouseUp(e);
            if (!lifting) return;
            lifting = false; Capture = false;
            if (RoadLift != null) RoadLift(liftRow, (liftY - e.Y) / liftScale, true);
        }
    }

    // Length, corners, longest straight, height difference and the checks, in big numbers.
    class StatsBar : Control
    {
        public TrackGeometry Geo;
        public event EventHandler ChecksClicked;
        Rectangle checksBox;
        bool hotChecks;

        public StatsBar()
        {
            SetStyle(ControlStyles.AllPaintingInWmPaint | ControlStyles.OptimizedDoubleBuffer | ControlStyles.UserPaint | ControlStyles.ResizeRedraw, true);
            Height = 66;
        }

        protected override void OnPaint(PaintEventArgs e)
        {
            var g = e.Graphics;
            g.Clear(Look.Panel);
            g.SmoothingMode = SmoothingMode.AntiAlias;
            using (var pen = new Pen(Look.Line)) g.DrawLine(pen, 0, 0, Width, 0);
            if (Geo == null) return;
            var st = Geo.Stats;
            int warn = 0, note = 0;
            foreach (var i in Geo.Issues) if (i.Warning) warn++; else note++;
            string[] heads = { S.Get("st.length"), S.Get("st.corners"), S.Get("st.straight"), S.Get("st.height"), S.Get("st.checks") };
            string[] vals =
            {
                (st.Length / 1000).ToString("0.000"), st.Corners.ToString(), Math.Round(st.LongestStraight).ToString("#,0"),
                Math.Round(st.HeightDiff).ToString("#,0"),
                warn > 0 ? warn.ToString() : note > 0 ? note.ToString() : S.Get("st.ok")
            };
            string[] units = { S.Get("unit.km"), "", S.Get("unit.m"), S.Get("unit.m"), warn > 0 ? S.Get(warn == 1 ? "st.warn1" : "st.warnN") : note > 0 ? S.Get(note == 1 ? "st.note1" : "st.noteN") : "" };
            int n = heads.Length, pad = Dpi.S(12);
            float w = (Width - pad * (n + 1)) / (float)n;
            for (int k = 0; k < n; k++)
            {
                var r = new RectangleF(pad + k * (w + pad), Dpi.S(9), w, Height - Dpi.S(18));
                bool isChecks = k == n - 1;
                if (isChecks) checksBox = Rectangle.Round(r);
                Look.FillRound(g, isChecks && hotChecks ? Look.Hot : Look.PanelHi, r, Dpi.S(6f));
                Color vc = isChecks ? (warn > 0 ? Look.Amber : note > 0 ? Look.BlueHot : Look.Green) : Look.Text;
                Look.Draw(g, heads[k].ToUpperInvariant(), Look.F(7.5f, FontStyle.Bold), new Rectangle((int)r.X + Dpi.S(12), (int)r.Y + Dpi.S(5), (int)r.Width - Dpi.S(16), Dpi.S(14)), Look.Dim, TextFormatFlags.Left | TextFormatFlags.Top | TextFormatFlags.EndEllipsis);
                var vf = Look.F(w < Dpi.S(120) ? 12f : 15f, FontStyle.Bold);     // smaller numbers when the window is narrow
                var vs = TextRenderer.MeasureText(g, vals[k], vf, Size.Empty, TextFormatFlags.NoPadding);
                Look.Draw(g, vals[k], vf, new Rectangle((int)r.X + Dpi.S(11), (int)r.Y + Dpi.S(19), (int)r.Width - Dpi.S(14), Dpi.S(26)), vc, TextFormatFlags.Left | TextFormatFlags.VerticalCenter | TextFormatFlags.EndEllipsis);
                if (units[k] != "" && TextRenderer.MeasureText(units[k], Look.F(9f)).Width <= (int)r.Width - vs.Width - Dpi.S(16))   // only where it fits whole
                    Look.Draw(g, units[k], Look.F(9f), new Rectangle((int)r.X + Dpi.S(14) + vs.Width, (int)r.Y + Dpi.S(25), (int)r.Width - vs.Width - Dpi.S(18), Dpi.S(18)), Look.Dim, TextFormatFlags.Left | TextFormatFlags.VerticalCenter | TextFormatFlags.EndEllipsis);
            }
        }
        protected override void OnMouseMove(MouseEventArgs e)
        {
            base.OnMouseMove(e);
            bool h = checksBox.Contains(e.Location) && Geo != null && Geo.Issues.Count > 0;
            if (h != hotChecks) { hotChecks = h; Cursor = h ? Cursors.Hand : Cursors.Default; Invalidate(); if (ChecksHover != null) ChecksHover(h); }
        }
        public event Action<bool> ChecksHover;     // the pointer went onto the Checks box (when there is something to show) or off it
        protected override void OnMouseLeave(EventArgs e) { base.OnMouseLeave(e); if (hotChecks) { hotChecks = false; Invalidate(); if (ChecksHover != null) ChecksHover(false); } }
        protected override void OnMouseDown(MouseEventArgs e)
        {
            base.OnMouseDown(e);
            if (hotChecks && ChecksClicked != null) ChecksClicked(this, EventArgs.Empty);
        }
    }
}
