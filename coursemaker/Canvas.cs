// GT5 Course Maker: the track seen from above. Mouse wheel zooms (smoothly, around the pointer), dragging the
// background moves the view, a click on the road picks its section, a double click fits the whole track.
// When the track has its own road, dragging the road reshapes it (or evens it out, with the smoothing brush).
using System;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Windows.Forms;

namespace Gt5CourseMaker
{
    enum RoadTool { Pull, Smooth }

    class TrackCanvas : Control
    {
        public TrackGeometry Geo;
        public TrackProject Project;
        public int Selected = -1;
        public double HoverS = -1;
        public bool ShowGrid = true, ShowCorners = true, ShowSections = true, ShowArrows = true, ShowChecks = true;
        public bool RoadEditable;            // the track has its own road: it can be dragged
        public RoadTool Tool = RoadTool.Pull;
        public double Reach = 250;           // metres along the road a pull reaches
        public string Badge = "", BadgeText = "";
        public Color BadgeColor = Look.Blue;
        public event Action<int> SectionClicked;
        public event Action<double> HoverChanged;
        public event EventHandler ViewChanged;
        public event Action<int, double, double, bool> RoadPull;     // row grabbed, metres moved on the map, finished
        public event Action<int, bool> RoadSmooth;                    // row under the brush, finished

        double cx, cy, scale = 0.1;          // view centre (metres) and pixels per metre
        double tScale, tcx, tcy;
        bool animFit, animZoom;
        PointF zAnchorScreen; double zAnchorX, zAnchorY;
        readonly Timer anim = new Timer { Interval = 15 };
        Point down; bool panning, pressed, roadDrag; int grabRow = -1;
        double downCx, downCy, downWx, downWy;
        public double MouseX, MouseY; public bool MouseIn;
        bool fitted;

        public TrackCanvas()
        {
            SetStyle(ControlStyles.AllPaintingInWmPaint | ControlStyles.OptimizedDoubleBuffer | ControlStyles.UserPaint |
                     ControlStyles.ResizeRedraw | ControlStyles.Selectable, true);
            TabStop = true;
            anim.Tick += delegate { Step(); };
        }

        public double FitScale
        {
            get
            {
                if (Geo == null || Geo.N == 0) return 0.1;
                double w = Math.Max(50, Geo.MaxX - Geo.MinX), h = Math.Max(50, Geo.MaxY - Geo.MinY);
                // Room left for the labels, scale bar and legend round the track; less of it in a small window, so the
                // track doesn't shrink to a dot there.
                int mx = Math.Min(140, Width / 4), my = Math.Min(150, Height / 3);
                return Math.Min((Width - mx) / w, Math.Max(40, Height - my - TopRoom) / h);
            }
        }
        public double ZoomPercent { get { return scale / Math.Max(1e-9, FitScale) * 100; } }
        // The note at the top of the map (BadgeText) takes this much room, so a fitted track and its labels stay below it.
        int TopRoom { get { return BadgeText != "" ? 20 + BadgeTextSize(Width, 4).Height : 0; } }

        public void Fit(bool animate)
        {
            if (Geo == null || Geo.N == 0 || Width < 10 || Height < 10) return;
            tScale = FitScale; tcx = (Geo.MinX + Geo.MaxX) / 2; tcy = (Geo.MinY + Geo.MaxY) / 2 - (8 - TopRoom / 2.0) / Math.Max(1e-6, tScale);
            if (!animate || !fitted) { scale = tScale; cx = tcx; cy = tcy; animFit = animZoom = false; anim.Stop(); fitted = true; Invalidate(); Changed(); return; }
            animFit = true; animZoom = false; anim.Start();
        }
        // After a change to the track: keep the view unless the track no longer fits it.
        public void TrackChanged(bool refit)
        {
            if (!fitted || refit) Fit(fitted);
            else Invalidate();
        }
        public void ZoomBy(double f) { ZoomAt(f, new PointF(Width / 2f, Height / 2f)); }
        void ZoomAt(double f, PointF at)
        {
            double fs = FitScale;
            double baseScale = animZoom ? tScale : scale;
            tScale = Math.Max(fs * 0.25, Math.Min(fs * 80, baseScale * f));
            double wx, wy; ToWorld(at.X, at.Y, out wx, out wy);
            zAnchorScreen = at; zAnchorX = wx; zAnchorY = wy;
            animZoom = true; animFit = false; anim.Start();
        }
        public void ZoomTo(double x, double y, double fitTimes)
        {
            tScale = FitScale * fitTimes; tcx = x; tcy = y; animFit = true; animZoom = false; anim.Start();
        }
        // For pictures made without a running window: jump straight to where ZoomTo would go.
        public void SnapTo(double x, double y, double fitTimes) { scale = FitScale * fitTimes; cx = x; cy = y; fitted = true; animFit = animZoom = false; anim.Stop(); Invalidate(); }
        void Step()
        {
            if (animZoom)
            {
                double k = Math.Log(tScale / scale);
                if (Math.Abs(k) < 0.003) scale = tScale; else scale *= Math.Exp(k * 0.32);
                cx = zAnchorX - (zAnchorScreen.X - Width / 2.0) / scale;
                cy = zAnchorY + (zAnchorScreen.Y - Height / 2.0) / scale;
                if (scale == tScale) { animZoom = false; }
            }
            else if (animFit)
            {
                double k = Math.Log(tScale / scale);
                scale = Math.Abs(k) < 0.003 ? tScale : scale * Math.Exp(k * 0.3);
                cx += (tcx - cx) * 0.3; cy += (tcy - cy) * 0.3;
                if (scale == tScale && Math.Abs(tcx - cx) * scale < 0.5 && Math.Abs(tcy - cy) * scale < 0.5) { cx = tcx; cy = tcy; animFit = false; }
            }
            if (!animZoom && !animFit) anim.Stop();
            Invalidate(); Changed();
        }
        void Changed() { if (ViewChanged != null) ViewChanged(this, EventArgs.Empty); }

        public PointF ToScreen(double x, double y) { return new PointF((float)((x - cx) * scale + Width / 2.0), (float)(-(y - cy) * scale + Height / 2.0)); }
        public void ToWorld(float sx, float sy, out double x, out double y) { x = (sx - Width / 2.0) / scale + cx; y = -(sy - Height / 2.0) / scale + cy; }

        protected override void OnResize(EventArgs e)
        {
            base.OnResize(e);
            if (!fitted) Fit(false);
        }

        // ---- drawing ----------------------------------------------------------------------------------------
        protected override void OnPaint(PaintEventArgs e)
        {
            Render(e.Graphics, Width, Height, true);
        }

        public void Render(Graphics g, int W, int H, bool overlays)
        {
            var sc = Scenery.Find(Project != null ? Project.Theme : "eifel");
            Color ground = Geo != null && Geo.FromRoad ? Color.FromArgb(19, 22, 26) : sc.Ground;
            using (var b = new LinearGradientBrush(new Rectangle(0, 0, W, H + 1), Look.Mix(ground, Color.White, 0.025), Look.Mix(ground, Color.Black, 0.25), 90f))
                g.FillRectangle(b, 0, 0, W, H);
            g.SmoothingMode = SmoothingMode.AntiAlias;
            if (ShowGrid) DrawGrid(g, W, H, ground);
            if (Geo == null || Geo.N < 2) { if (overlays) DrawBadge(g, W); return; }
            var pts = Screen(Geo.X, Geo.Y);
            var runs = Runs();
            double avgW = 0; for (int i = 0; i < Geo.N; i += Math.Max(1, Geo.N / 50)) avgW = Math.Max(avgW, Geo.W[i]);
            bool wide = avgW * scale >= 5;

            // Shadow, then the selected section's glow, then verges and road.
            foreach (var r in runs)
                using (var pen = RoadPen(Color.FromArgb(80, 0, 0, 0), RoadPx(r) + 7)) g.DrawLines(pen, Slice(pts, r, 2.5f, 3.5f));
            if (Selected >= 0)
                foreach (var r in runs)
                    if (r[2] == Selected)
                        using (var pen = RoadPen(Color.FromArgb(70, Look.Section(Selected)), RoadPx(r) + (wide ? 26 : 16))) g.DrawLines(pen, Slice(pts, r, 0, 0));
            if (wide)
            {
                DrawBand(g, Screen(Geo.VLX, Geo.VLY), Screen(Geo.VRX, Geo.VRY), Look.Mix(ground, Color.FromArgb(120, 128, 110), 0.35));
                DrawBand(g, Screen(Geo.LX, Geo.LY), Screen(Geo.RX, Geo.RY), Color.FromArgb(54, 58, 68));
                using (var pen = new Pen(Color.FromArgb(200, 215, 220, 230), (float)Math.Max(1, Math.Min(2.2, 0.25 * scale))) { LineJoin = LineJoin.Round })
                {
                    g.DrawLines(pen, Screen(Geo.LX, Geo.LY)); g.DrawLines(pen, Screen(Geo.RX, Geo.RY));
                }
            }
            else
            {
                foreach (var r in runs)
                    using (var pen = RoadPen(Color.FromArgb(150, 156, 170), RoadPx(r) + 2.5f)) g.DrawLines(pen, Slice(pts, r, 0, 0));
                foreach (var r in runs)
                    using (var pen = RoadPen(Color.FromArgb(54, 58, 68), RoadPx(r))) g.DrawLines(pen, Slice(pts, r, 0, 0));
            }
            if (wide) DrawKerbs(g);
            if (Geo.FromRoad && Project != null && Project.Road != null) DrawLocked(g, pts);

            // The middle line in each section's colour.
            foreach (var r in runs)
            {
                Color c = Look.Section(r[2]);
                if (Selected >= 0 && r[2] != Selected) c = Look.Mix(c, Color.FromArgb(54, 58, 68), 0.45);
                using (var pen = new Pen(c, r[2] == Selected ? 3f : 2.2f) { LineJoin = LineJoin.Round, StartCap = LineCap.Round, EndCap = LineCap.Round })
                {
                    if (wide) pen.DashPattern = new float[] { 4f, 2.5f };
                    g.DrawLines(pen, Slice(pts, r, 0, 0));
                }
            }
            if (ShowArrows) DrawArrows(g, pts);
            if (ShowSections) DrawSectionMarks(g, pts);
            DrawStart(g, pts);
            if (ShowCorners) DrawCorners(g);
            if (ShowChecks) DrawIssues(g);
            if (RoadEditable && overlays) DrawBrush(g, pts);
            if (HoverS >= 0 && overlays) DrawHover(g, W, H);
            if (overlays) { DrawBadge(g, W); DrawScale(g, H); DrawLegend(g, W, H); }
            if (overlays && Dimmed) using (var b = new SolidBrush(Color.FromArgb(125, Look.Bg))) g.FillRectangle(b, 0, 0, W, H);
        }
        public bool Dimmed;                  // the start card is over the map: the map goes darker behind it

        PointF[] Screen(double[] x, double[] y)
        {
            var p = new PointF[Geo.N];
            for (int i = 0; i < Geo.N; i++) p[i] = ToScreen(x[i], y[i]);
            return p;
        }

        // The ground between two edges: one edge forward and the other back (a loop leaves the hole in the middle).
        void DrawBand(Graphics g, PointF[] left, PointF[] right, Color c)
        {
            using (var path = new GraphicsPath(FillMode.Winding))
            {
                var all = new PointF[left.Length + right.Length];
                left.CopyTo(all, 0);
                for (int i = 0; i < right.Length; i++) all[left.Length + i] = right[right.Length - 1 - i];
                path.AddPolygon(all);
                using (var b = new SolidBrush(c)) g.FillPath(b, path);
            }
        }

        float RoadPx(int[] r)
        {
            int mid = (r[0] + r[1]) / 2;
            return (float)Math.Max(3, Geo.W[Math.Min(Geo.N - 1, mid)] * scale);
        }

        static Pen RoadPen(Color c, float w)
        {
            return new Pen(c, w) { LineJoin = LineJoin.Round, StartCap = LineCap.Round, EndCap = LineCap.Round };
        }

        // Runs of samples in one section: { first, last, section }, each sharing its last point with the next.
        List<int[]> Runs()
        {
            var l = new List<int[]>();
            int s = 0;
            for (int i = 1; i <= Geo.N; i++)
                if (i == Geo.N || Geo.Sec[i] != Geo.Sec[s]) { l.Add(new[] { s, Math.Min(i, Geo.N - 1), Geo.Sec[s] }); s = i; }
            return l;
        }
        static PointF[] Slice(PointF[] p, int[] r, float dx, float dy)
        {
            int n = Math.Max(2, r[1] - r[0] + 1);
            var o = new PointF[n];
            for (int i = 0; i < n; i++) { var q = p[Math.Min(p.Length - 1, r[0] + i)]; o[i] = new PointF(q.X + dx, q.Y + dy); }
            return o;
        }

        void DrawGrid(Graphics g, int W, int H, Color ground)
        {
            double step = Nice(70 / scale);
            double x0, y0, x1, y1;
            ToWorld(0, H, out x0, out y0); ToWorld(W, 0, out x1, out y1);
            using (var minor = new Pen(Look.Mix(ground, Color.White, 0.045)))
            using (var major = new Pen(Look.Mix(ground, Color.White, 0.09)))
            {
                long i0 = (long)Math.Floor(x0 / step), i1 = (long)Math.Ceiling(x1 / step);
                for (long i = i0; i <= i1 && i1 - i0 < 400; i++)
                {
                    float sx = ToScreen(i * step, 0).X;
                    g.DrawLine(i % 5 == 0 ? major : minor, sx, 0, sx, H);
                }
                long j0 = (long)Math.Floor(y0 / step), j1 = (long)Math.Ceiling(y1 / step);
                for (long j = j0; j <= j1 && j1 - j0 < 400; j++)
                {
                    float sy = ToScreen(0, j * step).Y;
                    g.DrawLine(j % 5 == 0 ? major : minor, 0, sy, W, sy);
                }
            }
        }

        static double Nice(double v)
        {
            double p = Math.Pow(10, Math.Floor(Math.Log10(Math.Max(1e-9, v))));
            double m = v / p;
            return (m < 1.5 ? 1 : m < 3.5 ? 2 : m < 7.5 ? 5 : 10) * p;
        }

        // Red and white kerbs along the inside edge of the tighter corners.
        void DrawKerbs(Graphics g)
        {
            float kw = (float)Math.Max(2, Math.Min(6, 1.2 * scale));
            int i = 0;
            while (i < Geo.N)
            {
                if (Math.Abs(Geo.K[i]) < 1.0 / 160) { i++; continue; }
                int sign = Math.Sign(Geo.K[i]), j = i;
                while (j + 1 < Geo.N && Math.Sign(Geo.K[j + 1]) == sign && Math.Abs(Geo.K[j + 1]) >= 1.0 / 160) j++;
                if (j > i)
                {
                    var p = new PointF[j - i + 1];
                    for (int k = i; k <= j; k++) p[k - i] = sign > 0 ? ToScreen(Geo.LX[k], Geo.LY[k]) : ToScreen(Geo.RX[k], Geo.RY[k]);
                    using (var white = new Pen(Color.FromArgb(235, 235, 235), kw))
                    using (var red = new Pen(Color.FromArgb(210, 40, 44), kw) { DashPattern = new float[] { 1.5f, 1.5f } })
                    {
                        g.DrawLines(white, p); g.DrawLines(red, p);
                    }
                }
                i = j + 1;
            }
        }

        void DrawArrows(Graphics g, PointF[] pts)
        {
            double every = Math.Max(300, 160 / scale);
            for (double s = every * 0.5; s < Geo.Length - every * 0.25; s += every)
            {
                int i = Geo.IndexAt(s), j = Math.Min(Geo.N - 1, i + 1);
                if (j == i) continue;
                float dx = pts[j].X - pts[i].X, dy = pts[j].Y - pts[i].Y, l = (float)Math.Sqrt(dx * dx + dy * dy);
                if (l < 1e-3) continue;
                dx /= l; dy /= l;
                var c = pts[i];
                float a = 5f;
                using (var pen = new Pen(Color.FromArgb(220, 255, 255, 255), 2f) { LineJoin = LineJoin.Round, StartCap = LineCap.Round, EndCap = LineCap.Round })
                    g.DrawLines(pen, new[] { new PointF(c.X - dx * a - dy * a, c.Y - dy * a + dx * a), new PointF(c.X + dx * a * 0.6f, c.Y + dy * a * 0.6f),
                                             new PointF(c.X - dx * a + dy * a, c.Y - dy * a - dx * a) });
            }
        }

        void Across(PointF[] pts, int i, out float nx, out float ny)
        {
            int a = Math.Max(0, i - 1), b = Math.Min(Geo.N - 1, i + 1);
            float dx = pts[b].X - pts[a].X, dy = pts[b].Y - pts[a].Y, l = (float)Math.Sqrt(dx * dx + dy * dy);
            if (l < 1e-4) { nx = 0; ny = 1; return; }
            nx = -dy / l; ny = dx / l;
        }

        void DrawSectionMarks(Graphics g, PointF[] pts)
        {
            if (Project == null) return;
            int n = Geo.SectionStart.Length;
            for (int k = 0; k < n; k++)
            {
                double s = Geo.SectionStart[k];
                int i = Geo.IndexAt(s);
                float nx, ny; Across(pts, i, out nx, out ny);
                float hw = (float)(Geo.W[i] * scale / 2 + 3);
                var c = pts[i];
                if (k > 0)
                    using (var pen = new Pen(Color.FromArgb(200, 255, 255, 255), 1.5f))
                        g.DrawLine(pen, c.X - nx * hw, c.Y - ny * hw, c.X + nx * hw, c.Y + ny * hw);
                // The section's number in its colour, beside the road halfway along it.
                int mid = Geo.IndexAt((Geo.SectionStart[k] + Geo.SectionEnd[k]) / 2);
                float mx, my; Across(pts, mid, out mx, out my);
                float off = (float)(Geo.W[mid] * scale / 2 + 3) + Dpi.S(16f);
                var at = new PointF(pts[mid].X - mx * off, pts[mid].Y - my * off);
                Pill(g, "S" + (k + 1), at, Look.Section(k), k == Selected);
            }
        }

        static void Pill(Graphics g, string t, PointF at, Color c, bool strong)
        {
            var f = Look.F(8f, FontStyle.Bold);
            var sz = TextRenderer.MeasureText(t, f);
            var r = new RectangleF(at.X - sz.Width / 2f - Dpi.S(5f), at.Y - Dpi.S(9f), sz.Width + Dpi.S(10f), Dpi.S(18f));
            Look.FillRound(g, strong ? c : Color.FromArgb(220, 22, 25, 33), r, Dpi.S(9f));
            Look.DrawRound(g, c, r, Dpi.S(9f), Dpi.S(1.2f));
            Look.Draw(g, t, f, Rectangle.Round(r), strong ? Color.FromArgb(14, 16, 22) : c, TextFormatFlags.HorizontalCenter | TextFormatFlags.VerticalCenter);
        }

        void DrawStart(Graphics g, PointF[] pts)
        {
            if (Geo.FromRoad && Project != null && Project.Road != null)
            {
                var r = Project.Road;
                Flag(g, pts, Geo.IndexAt(r.StartDistance), Geo.Closed ? S.Get("cv.startfinish") : S.Get("cv.start"));
                if (!Geo.Closed) Flag(g, pts, Geo.IndexAt(r.GoalDistance), S.Get("cv.finish"));
                return;
            }
            Flag(g, pts, 0, Geo.Closed ? S.Get("cv.startfinish") : S.Get("cv.start"));
            if (!Geo.Closed) Flag(g, pts, Geo.N - 1, S.Get("cv.finish"));
        }

        void Flag(Graphics g, PointF[] pts, int i, string label)
        {
            float nx, ny; Across(pts, i, out nx, out ny);
            float hw = (float)Math.Max(6, Geo.W[i] * scale / 2 + 3);
            float tx = ny, ty = -nx;            // along the road
            var c = pts[i];
            int cells = Math.Max(4, Math.Min(12, (int)(hw * 2 / 4)));
            float cw = hw * 2 / cells, th = Math.Max(3f, Math.Min(5f, cw));
            for (int row = 0; row < 2; row++)
                for (int k = 0; k < cells; k++)
                {
                    float a = -hw + k * cw, b = (row - 1) * th;
                    var q = new[]
                    {
                        new PointF(c.X + nx * a + tx * b, c.Y + ny * a + ty * b), new PointF(c.X + nx * (a + cw) + tx * b, c.Y + ny * (a + cw) + ty * b),
                        new PointF(c.X + nx * (a + cw) + tx * (b + th), c.Y + ny * (a + cw) + ty * (b + th)), new PointF(c.X + nx * a + tx * (b + th), c.Y + ny * a + ty * (b + th))
                    };
                    using (var br = new SolidBrush((k + row) % 2 == 0 ? Color.White : Color.FromArgb(20, 20, 24))) g.FillPolygon(br, q);
                }
            var f = Look.F(8f, FontStyle.Bold);
            var sz = TextRenderer.MeasureText(label, f);
            // The label just off the road on the outer side of the track, as close as its size allows.
            var mid = ToScreen((Geo.MinX + Geo.MaxX) / 2, (Geo.MinY + Geo.MaxY) / 2);
            if (nx * (c.X - mid.X) + ny * (c.Y - mid.Y) < 0) { nx = -nx; ny = -ny; }
            float ext = Math.Abs(nx) * (sz.Width / 2f + Dpi.S(7f)) + Math.Abs(ny) * Dpi.S(10f);
            var at = new PointF(c.X + nx * (hw + Dpi.S(8f) + ext), c.Y + ny * (hw + Dpi.S(8f) + ext));
            var rr = new RectangleF(at.X - sz.Width / 2f - Dpi.S(7f), at.Y - Dpi.S(10f), sz.Width + Dpi.S(14f), Dpi.S(20f));
            Look.FillRound(g, Color.FromArgb(235, 240, 242, 248), rr, Dpi.S(4f));
            Look.Draw(g, label, f, Rectangle.Round(rr), Color.FromArgb(20, 22, 28), TextFormatFlags.HorizontalCenter | TextFormatFlags.VerticalCenter);
        }

        static Color Severity(int s) { return s == 2 ? Color.FromArgb(240, 110, 92) : s == 1 ? Look.Amber : Look.Green; }

        void DrawCorners(Graphics g)
        {
            var f = Look.F(7.5f, FontStyle.Bold);
            foreach (var c in Geo.Corners)
            {
                int i = Geo.IndexAt(c.S);
                float off = (float)(Geo.W[i] * scale / 2 + (Geo.FromRoad ? 3 * scale : 0) + Dpi.S(15f));
                var p = ToScreen(c.X, c.Y);
                var at = new PointF(p.X + (float)c.OutX * off, p.Y - (float)c.OutY * off);
                var col = Severity(c.Severity);
                float cr = Dpi.S(10f);
                using (var b = new SolidBrush(Color.FromArgb(235, 20, 23, 30))) g.FillEllipse(b, at.X - cr, at.Y - cr, 2 * cr, 2 * cr);
                using (var pen = new Pen(col, Dpi.S(1.6f))) g.DrawEllipse(pen, at.X - cr, at.Y - cr, 2 * cr, 2 * cr);
                Look.Draw(g, c.Number.ToString(), f, new Rectangle((int)at.X - Dpi.S(12), (int)at.Y - Dpi.S(10), Dpi.S(24), Dpi.S(20)), col, TextFormatFlags.HorizontalCenter | TextFormatFlags.VerticalCenter);
            }
        }

        void DrawIssues(Graphics g)
        {
            foreach (var iss in Geo.Issues)
            {
                var p = ToScreen(iss.X, iss.Y);
                var col = iss.Warning ? Look.Amber : Look.BlueHot;
                float ir = Dpi.S(16f);
                using (var b = new SolidBrush(Color.FromArgb(40, col))) g.FillEllipse(b, p.X - ir, p.Y - ir, 2 * ir, 2 * ir);
                using (var pen = new Pen(col, Dpi.S(2f)) { DashPattern = new float[] { 3, 2 } }) g.DrawEllipse(pen, p.X - ir, p.Y - ir, 2 * ir, 2 * ir);
                var f = Look.F(8.5f);
                var sz = TextRenderer.MeasureText(iss.Text, f);
                var r = new RectangleF(p.X + Dpi.S(20f), p.Y - Dpi.S(11f), sz.Width + Dpi.S(14f), Dpi.S(22f));
                if (r.Right > Width - Dpi.S(8)) r.X = p.X - Dpi.S(20f) - r.Width;
                Look.FillRound(g, Color.FromArgb(235, 26, 29, 38), r, Dpi.S(5f));
                Look.DrawRound(g, Color.FromArgb(160, col), r, Dpi.S(5f), 1f);
                Look.Draw(g, iss.Text, f, Rectangle.Round(r), Look.Text, TextFormatFlags.HorizontalCenter | TextFormatFlags.VerticalCenter);
            }
        }

        // The start/finish stretch the road tools leave as it is (RoadEdit.Locked): hatched, with a label inside the loop.
        public static readonly Color LockColor = Color.FromArgb(255, 190, 70);
        void DrawLocked(Graphics g, PointF[] pts)
        {
            double a, b;
            if (!RoadEdit.Locked(Project.Road, out a, out b) || Geo.N != Project.Road.N) return;
            int i0 = -1, i1 = -1;
            for (int i = 0; i < Geo.N; i++) if (Geo.S[i] >= a && Geo.S[i] <= b) { if (i0 < 0) i0 = i; i1 = i; }
            if (i0 < 0 || i1 <= i0) return;
            var p = new PointF[i1 - i0 + 1];
            Array.Copy(pts, i0, p, 0, p.Length);
            int mid = (i0 + i1) / 2;
            float w = (float)Math.Max(12, Geo.W[mid] * scale + 12);
            using (var hb = new HatchBrush(HatchStyle.WideUpwardDiagonal, Color.FromArgb(150, LockColor), Color.FromArgb(40, LockColor)))
            using (var pen = new Pen(hb, w) { LineJoin = LineJoin.Round })
                g.DrawLines(pen, p);
            float nx, ny; Across(pts, mid, out nx, out ny);
            var centre = ToScreen((Geo.MinX + Geo.MaxX) / 2, (Geo.MinY + Geo.MaxY) / 2);
            if (nx * (pts[mid].X - centre.X) + ny * (pts[mid].Y - centre.Y) > 0) { nx = -nx; ny = -ny; }   // inside: the start's flag is outside
            string t = S.Get("cv.locked");
            var f = Look.F(8f, FontStyle.Bold);
            var sz = TextRenderer.MeasureText(t, f);
            float ext = Math.Abs(nx) * (sz.Width / 2f + Dpi.S(7f)) + Math.Abs(ny) * Dpi.S(10f);
            var at = new PointF(pts[mid].X + nx * (w / 2 + Dpi.S(8f) + ext), pts[mid].Y + ny * (w / 2 + Dpi.S(8f) + ext));
            var rr = new RectangleF(at.X - sz.Width / 2f - Dpi.S(7f), at.Y - Dpi.S(10f), sz.Width + Dpi.S(14f), Dpi.S(20f));
            Look.FillRound(g, Color.FromArgb(235, 40, 34, 22), rr, Dpi.S(4f));
            Look.DrawRound(g, LockColor, rr, Dpi.S(4f), Dpi.S(1.2f));
            Look.Draw(g, t, f, Rectangle.Round(rr), LockColor, TextFormatFlags.HorizontalCenter | TextFormatFlags.VerticalCenter);
        }

        // Where a pull would reach: the stretch of road it moves, brightest where it moves most. It stops short of the
        // start/finish stretch; on that stretch nothing moves (the ring turns amber).
        void DrawBrush(Graphics g, PointF[] pts)
        {
            int at = roadDrag ? grabRow : (HoverS >= 0 ? Geo.IndexAt(HoverS) : -1);
            if (at < 0) return;
            double s0 = Geo.S[at];
            double reach = Project != null && Project.Road != null && Project.Road.N == Geo.N ? RoadEdit.ReachAt(Project.Road, at, Reach) : Reach;
            for (int i = 0; i + 1 < Geo.N && reach > 0; i++)
            {
                double d = Math.Abs(Geo.S[i] - s0);
                if (Geo.Closed) d = Math.Min(d, Geo.Length - d);
                if (d >= reach) continue;
                double w = 0.5 * (1 + Math.Cos(Math.PI * d / reach));
                using (var pen = new Pen(Color.FromArgb((int)(40 + 150 * w), 255, 255, 255), (float)(3 + 5 * w)) { StartCap = LineCap.Round, EndCap = LineCap.Round })
                    g.DrawLine(pen, pts[i], pts[i + 1]);
            }
            var p = pts[at];
            Color c = reach <= 0 ? LockColor : Tool == RoadTool.Pull ? Look.BlueHot : Look.Green;
            float br = Dpi.S(14f);
            using (var b = new SolidBrush(Color.FromArgb(60, c))) g.FillEllipse(b, p.X - br, p.Y - br, 2 * br, 2 * br);
            using (var pen = new Pen(c, Dpi.S(2f))) g.DrawEllipse(pen, p.X - br, p.Y - br, 2 * br, 2 * br);
        }

        void DrawHover(Graphics g, int W, int H)
        {
            int i = Geo.IndexAt(HoverS);
            var p = ToScreen(Geo.X[i], Geo.Y[i]);
            int sec = Geo.Sec[i];
            var col = Look.Section(sec);
            if (!RoadEditable)
            {
                float r1 = Dpi.S(11f), r2 = Dpi.S(5f);
                using (var b = new SolidBrush(Color.FromArgb(70, col))) g.FillEllipse(b, p.X - r1, p.Y - r1, 2 * r1, 2 * r1);
                using (var b = new SolidBrush(Color.White)) g.FillEllipse(b, p.X - r2, p.Y - r2, 2 * r2, 2 * r2);
                using (var pen = new Pen(col, Dpi.S(2.5f))) g.DrawEllipse(pen, p.X - r2, p.Y - r2, 2 * r2, 2 * r2);
            }
            string t = string.Format(S.Get("cv.hover"), sec + 1, Units.Km(Geo.S[i]), Math.Round(Geo.Z[i]));
            if (Math.Abs(Geo.K[i]) > 1.0 / 2000) t += "   " + string.Format(S.Get("cv.radius"), Math.Round(1 / Math.Abs(Geo.K[i])));
            var f = Look.F(8.5f);
            var sz = TextRenderer.MeasureText(t, f);
            float x = p.X + Dpi.S(18f), y = p.Y + Dpi.S(16f);
            if (x + sz.Width + Dpi.S(16f) > W) x = p.X - sz.Width - Dpi.S(32f);
            if (y + Dpi.S(26f) > H) y = p.Y - Dpi.S(42f);
            var r = new RectangleF(x, y, sz.Width + Dpi.S(16f), Dpi.S(24f));
            Look.FillRound(g, Color.FromArgb(240, 24, 27, 36), r, Dpi.S(5f));
            Look.DrawRound(g, col, r, Dpi.S(5f), 1f);
            Look.Draw(g, t, f, Rectangle.Round(r), Look.Text, TextFormatFlags.HorizontalCenter | TextFormatFlags.VerticalCenter);
        }

        // The note's text: as many lines as it takes at this width (a narrow window or a longer language), up to four.
        Size BadgeTextSize(int W, float left)
        {
            int tw = Math.Max(Dpi.S(60), Math.Min(W - (int)left - Dpi.S(30), Dpi.S(620)));
            var sz = TextRenderer.MeasureText(BadgeText, Look.F(8.5f), new Size(tw, Dpi.S(400)), TextFormatFlags.WordBreak | TextFormatFlags.NoPadding);
            return new Size(sz.Width, Math.Min(sz.Height, Dpi.S(62)));
        }

        void DrawBadge(Graphics g, int W)
        {
            if (Badge == "" && BadgeText == "") return;
            var rb = new RectangleF(Dpi.S(4f), Dpi.S(14f), 0, Dpi.S(22f));
            if (Badge != "")
            {
                var fb = Look.F(8f, FontStyle.Bold);
                var szb = TextRenderer.MeasureText(Badge, fb);
                rb = new RectangleF(Dpi.S(14f), Dpi.S(14f), szb.Width + Dpi.S(16f), Dpi.S(22f));
                Look.FillRound(g, BadgeColor, rb, Dpi.S(4f));
                Look.Draw(g, Badge, fb, Rectangle.Round(rb), Color.White, TextFormatFlags.HorizontalCenter | TextFormatFlags.VerticalCenter);
            }
            if (BadgeText == "") return;
            var tf = Look.F(8.5f);
            int tw = Math.Min(W - (int)rb.Right - Dpi.S(30), Dpi.S(620));
            var tsz = BadgeTextSize(W, rb.Right);
            var tr = new Rectangle((int)rb.Right + Dpi.S(10), Dpi.S(16), tw, tsz.Height);
            int p6 = Dpi.S(6), p3 = Dpi.S(3);
            using (var b = new SolidBrush(Color.FromArgb(170, 14, 16, 22))) g.FillRectangle(b, tr.X - p6, tr.Y - p3, tsz.Width + 2 * p6, tr.Height + 2 * p3);
            Look.Draw(g, BadgeText, tf, tr, Look.Dim, TextFormatFlags.Top | TextFormatFlags.Left | TextFormatFlags.WordBreak | TextFormatFlags.EndEllipsis);
        }

        void DrawScale(Graphics g, int H)
        {
            double m = Nice(Dpi.S(130f) / scale);
            float px = (float)(m * scale), x = Dpi.S(18f), y = H - Dpi.S(22f), t5 = Dpi.S(5f), t1 = Dpi.S(1f);
            using (var pen = new Pen(Color.FromArgb(220, 232, 234, 240), Dpi.S(2f)))
            {
                g.DrawLine(pen, x, y, x + px, y);
                g.DrawLine(pen, x, y - t5, x, y + t1); g.DrawLine(pen, x + px, y - t5, x + px, y + t1);
                g.DrawLine(pen, x + px / 2, y - Dpi.S(3f), x + px / 2, y);
            }
            string t = m >= 1000 ? (m / 1000).ToString("0.#") + " " + S.Get("unit.km") : m.ToString("0") + " " + S.Get("unit.m");
            Look.Draw(g, t, Look.F(8.5f), new Rectangle((int)x, (int)y - Dpi.S(22), Dpi.S(120), Dpi.S(16)), Look.Text, TextFormatFlags.Left | TextFormatFlags.Bottom);
        }

        void DrawLegend(Graphics g, int W, int H)
        {
            if (!ShowCorners) return;
            string[] k = { S.Get("cv.fast"), S.Get("cv.medium"), S.Get("cv.tight") };
            var f = Look.F(8.5f);
            int x = W - Dpi.S(16);
            for (int i = 2; i >= 0; i--)
            {
                int tw = TextRenderer.MeasureText(k[i], f).Width;
                x -= tw;
                Look.Draw(g, k[i], f, new Rectangle(x, H - Dpi.S(30), tw + 2, Dpi.S(16)), Look.Dim, TextFormatFlags.Left | TextFormatFlags.VerticalCenter);
                x -= Dpi.S(14);
                using (var pen = new Pen(Severity(i), Dpi.S(1.6f))) g.DrawEllipse(pen, x, H - Dpi.S(27), Dpi.S(10), Dpi.S(10));
                x -= Dpi.S(12);
            }
        }

        // ---- mouse --------------------------------------------------------------------------------------------
        int Nearest(Point p, float maxPx)
        {
            if (Geo == null) return -1;
            int best = -1; float bd = maxPx * maxPx;
            for (int i = 0; i < Geo.N; i++)
            {
                var q = ToScreen(Geo.X[i], Geo.Y[i]);
                float dx = q.X - p.X, dy = q.Y - p.Y, d = dx * dx + dy * dy;
                if (d < bd) { bd = d; best = i; }
            }
            return best;
        }
        float GrabPx { get { return (float)Math.Max(12, Geo != null && Geo.N > 0 ? Geo.W[0] * scale / 2 + 4 : 12); } }

        protected override void OnMouseWheel(MouseEventArgs e)
        {
            base.OnMouseWheel(e);
            ZoomAt(Math.Pow(1.25, e.Delta / 120.0), e.Location);
        }
        protected override void OnMouseDown(MouseEventArgs e)
        {
            base.OnMouseDown(e);
            Focus();
            down = e.Location; downCx = cx; downCy = cy; pressed = true; panning = false; roadDrag = false;
            ToWorld(e.X, e.Y, out downWx, out downWy);
            animZoom = animFit = false; anim.Stop();
            if (e.Button == MouseButtons.Left && RoadEditable)
            {
                int i = Nearest(e.Location, GrabPx);
                if (i >= 0)
                {
                    roadDrag = true; grabRow = i; Cursor = Cursors.SizeAll;
                    if (SectionClicked != null) SectionClicked(Geo.Sec[i]);
                    if (Tool == RoadTool.Smooth && RoadSmooth != null) RoadSmooth(i, false);
                    return;
                }
            }
            if (e.Button != MouseButtons.Left) { panning = true; Cursor = Cursors.SizeAll; }
        }
        protected override void OnMouseMove(MouseEventArgs e)
        {
            base.OnMouseMove(e);
            ToWorld(e.X, e.Y, out MouseX, out MouseY); MouseIn = true;
            if (pressed && roadDrag)
            {
                if (Tool == RoadTool.Pull) { if (RoadPull != null) RoadPull(grabRow, MouseX - downWx, MouseY - downWy, false); }
                else
                {
                    int i = Nearest(e.Location, GrabPx * 2);
                    if (i >= 0) { grabRow = i; HoverS = Geo.S[i]; }
                    if (RoadSmooth != null) RoadSmooth(grabRow, false);
                }
                Changed();
                return;
            }
            if (pressed && !panning && (Math.Abs(e.X - down.X) > 4 || Math.Abs(e.Y - down.Y) > 4)) { panning = true; Cursor = Cursors.SizeAll; }
            if (panning)
            {
                cx = downCx - (e.X - down.X) / scale; cy = downCy + (e.Y - down.Y) / scale;
                Invalidate(); Changed();
                return;
            }
            int h = Nearest(e.Location, RoadEditable ? GrabPx : 14);
            double s = h >= 0 ? Geo.S[h] : -1;
            Cursor = h >= 0 ? (RoadEditable ? Cursors.SizeAll : Cursors.Hand) : Cursors.Default;
            if (s != HoverS) { HoverS = s; Invalidate(); if (HoverChanged != null) HoverChanged(s); }
            Changed();
        }
        protected override void OnMouseUp(MouseEventArgs e)
        {
            base.OnMouseUp(e);
            if (roadDrag && pressed)
            {
                double x, y; ToWorld(e.X, e.Y, out x, out y);
                if (Tool == RoadTool.Pull) { if (RoadPull != null) RoadPull(grabRow, x - downWx, y - downWy, true); }
                else if (RoadSmooth != null) RoadSmooth(grabRow, true);
            }
            else if (!panning && e.Button == MouseButtons.Left)
            {
                int i = Nearest(e.Location, 14);
                if (SectionClicked != null) SectionClicked(i >= 0 ? Geo.Sec[i] : -1);
            }
            pressed = panning = roadDrag = false; grabRow = -1;
            Cursor = Cursors.Default;
            Invalidate();
        }
        protected override void OnMouseLeave(EventArgs e)
        {
            base.OnMouseLeave(e);
            MouseIn = false;
            if (HoverS >= 0 && !pressed) { HoverS = -1; Invalidate(); if (HoverChanged != null) HoverChanged(-1); }
            Changed();
        }
        protected override void OnMouseDoubleClick(MouseEventArgs e) { base.OnMouseDoubleClick(e); if (Nearest(e.Location, 14) < 0) Fit(true); }
        protected override bool IsInputKey(Keys k)
        {
            switch (k & Keys.KeyCode) { case Keys.Left: case Keys.Right: case Keys.Up: case Keys.Down: return true; }
            return base.IsInputKey(k);
        }
        protected override void OnKeyDown(KeyEventArgs e)
        {
            base.OnKeyDown(e);
            double d = 60 / scale;
            if (e.Modifiers != Keys.None) return;
            switch (e.KeyCode)
            {
                case Keys.Left: cx -= d; break;
                case Keys.Right: cx += d; break;
                case Keys.Up: cy += d; break;
                case Keys.Down: cy -= d; break;
                default: return;
            }
            e.Handled = true; Invalidate(); Changed();
        }
    }

    static class Units
    {
        public static string Km(double m) { return (m / 1000).ToString("0.00") + " " + S.Get("unit.km"); }
        public static string Metres(double m) { return Math.Round(m).ToString("#,0") + " " + S.Get("unit.m"); }
    }
}
