// GT5 Course Maker: the track as it will look in the game: the camera, the ride, and taking hold of the road in 3D.
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Windows;
using System.Windows.Automation;
using System.Windows.Controls;
using System.Windows.Input;
using System.Windows.Media;
using System.Windows.Media.Imaging;

namespace Gt5CourseMaker
{
    class Stage : Grid
    {
        public readonly Doc D; public readonly MapView Map; public readonly Worlds W = new Worlds(); readonly Image img = new Image { Stretch = Stretch.Fill }; readonly Border hit = new Border { Background = Ui.Clear }; WriteableBitmap bmp;
        public event Action Rode, Used; public event Action<double> Moved;             // Rode: the ride went on, began or ended
        public bool Riding, Paused; public double RideS, RideV, RideTime; public Pace Pace; public double Over = -1; public string Wrong;
        public double[] Car;                                                          // the car in the game: x, y, z, heading
        double tx, ty, tz, dist = 1500, yaw = -100, pitch = -32, gx, gy, gz, gdist = 1500, gyaw = -100, gpitch = -32; bool placed;   // where the eye turns round, now and where it is going
        readonly Stopwatch clock = Stopwatch.StartNew(); double last, anim, rideRoll, rideO; bool want = true, busy; double scale = 1, slow; int calm; Eye eye = new Eye(); byte[] store; readonly object gate = new object(); int sw, sh;
        enum Hold { Nothing, Orbit, Pan, Look, Road } Hold hold; Point from, was; double grabS, grabX, grabY, grabH, perDot, lookYaw, lookPitch; int grabId; bool moved;

        public Stage(Doc d, MapView map)
        {
            D = d; Map = map; Background = Ui.Fix(Ui.Rgb(0x1B1917)); ClipToBounds = true; Children.Add(img); Children.Add(hit); Focusable = true; FocusVisualStyle = null; AutomationProperties.SetName(this, S.Get("view.name")); RenderOptions.SetBitmapScalingMode(img, BitmapScalingMode.HighQuality);
            hit.MouseLeftButtonDown += Down; hit.MouseRightButtonDown += delegate(object s, MouseButtonEventArgs e) { Start(e, Riding ? Hold.Look : Hold.Pan); }; hit.MouseDown += delegate(object s, MouseButtonEventArgs e) { if (e.ChangedButton == MouseButton.Middle) Start(e, Hold.Pan); };
            hit.MouseMove += delegate(object s, MouseEventArgs e) { Move(e.GetPosition(hit)); }; hit.MouseUp += delegate { Up(); }; hit.LostMouseCapture += delegate { Up(); }; hit.MouseLeave += delegate { if (hold == Hold.Nothing && Over >= 0) { Over = -1; want = true; if (Moved != null) Moved(-1); } };
            hit.MouseWheel += delegate(object s, MouseWheelEventArgs e) { Zoom(Math.Pow(0.9986, e.Delta), e.GetPosition(hit)); e.Handled = true; };
            W.Ready += delegate { Dispatcher.BeginInvoke(new Action(Fresh)); }; D.Changed += delegate(bool dragging) { Rebuild(dragging); }; SizeChanged += delegate { if (!placed) Fresh(); }; D.Loaded += delegate { placed = false; StopRide(); Rebuild(false); };
            SizeChanged += delegate { want = true; }; KeyDown += Keys;
            if (!Program.Pictures) CompositionTarget.Rendering += delegate { Tick(); };
        }

        // ---- the world --------------------------------------------------------------------------------------------------------
        void Rebuild(bool dragging)
        {
            want = true; if (!D.Has) return; string n = D.P.Title; if (Program.Pictures) { W.Make(D.R, D.T, D.P.Seed, n); Fresh(); return; }
            W.Want(D.R, D.T, D.P.Seed, n, !dragging);
        }
        void Fresh()
        {
            var w = W.Now; if (w == null) return; if (!placed && ActualWidth > 0) { placed = true; Whole(true); } Pace = null; if (Riding) { Pace = new Pace(w); RideS = Math.Min(RideS, w.Length - 1); } want = true;
        }
        public bool Ready { get { return D.Has && W.Now != null; } }
        // All of the track in sight.
        public void Whole(bool now)
        {
            var w = W.Now; if (w == null) return; gx = w.Middle[0]; gy = w.Middle[1]; gz = w.Middle[2]; gdist = w.Across * 1.14 / Math.Min(1, Math.Max(0.3, ActualWidth / Math.Max(1, ActualHeight)) / 1.35); gyaw = -100; gpitch = -31; if (now) Arrive();
        }
        void Arrive() { tx = gx; ty = gy; tz = gz; dist = gdist; yaw = gyaw; pitch = gpitch; want = true; }
        // The eye goes to a place of the lap, beside the road.
        public void GoTo(double s, double away, bool now)
        {
            var w = W.Now; if (w == null) return; double x, y, z, dx, dy, dz, k; w.On(s / Math.Max(1, D.L.Length) * w.Length, 0, out x, out y, out z, out dx, out dy, out dz, out k); gx = x; gy = y; gz = z; gdist = away; gpitch = Math.Max(-34, Math.Min(-14, gpitch)); if (now) { gyaw = Math.Atan2(dz, dx) * 180 / Math.PI + 24; gpitch = -13; } InSight(w, s / Math.Max(1, D.L.Length) * w.Length); if (now) Arrive();
        }
        // From a treetop or behind a hill there is nothing to see of the road: the eye moves round and up until the road there and ahead is in sight.
        void InSight(World w, double s)
        {
            var road = new List<double[]>(); double x, y, z, dx, dy, dz, k; foreach (double q in new[] { 0, 0.18, -0.18, 0.4, -0.35, 0.7 }) { double at = s + q * gdist; if (!w.R.Closed && (at < 0 || at > w.Length - 1)) continue; w.On(w.R.Closed ? w.Wrap(at) : at, 0, out x, out y, out z, out dx, out dy, out dz, out k); road.Add(new[] { x, y + 0.6, z }); }
            var near = new List<Tree>(); double far = gdist * 1.25 + 30; foreach (var t in w.Trees) if (t.Size > 2.5 && Math.Abs(t.X - gx) < far && Math.Abs(t.Z - gz) < far) near.Add(t);
            double best = double.MaxValue, by = gyaw, bp = gpitch; foreach (double up in new[] { 0.0, -6, -12, -19, -27, -36, -46, -58 }) foreach (double turn in new[] { 0.0, 18, -18, 38, -38, 62, -62, 90, -90, 130, -130, 180 })
            {
                double p = Math.Max(-74, gpitch + up), cost = -up * 1.0 + Math.Abs(turn) * 0.16; if (cost >= best) continue; var e = new Eye { Yaw = gyaw + turn, Pitch = p }; e.Way(out x, out y, out z); double ex = gx - x * gdist, ey = gy - y * gdist, ez = gz - z * gdist; ey = Math.Max(ey, w.Height(ex, ez) + 1.6);
                foreach (var t in near) { double r = t.Size * 0.34 + 5, a = t.X - ex, b = t.Y + t.Size * 0.55 - ey, c = t.Z - ez; if (a * a + c * c < r * r && Math.Abs(b) < t.Size * 0.5 + 4) { cost += 60; break; } }
                for (int i = 0; i < road.Count && cost < best; i++) if (!Sees(w, near, ex, ey, ez, road[i])) cost += i == 0 ? 60 : 16; if (cost < best) { best = cost; by = gyaw + turn; bp = p; }
            }
            gyaw = by; gpitch = bp;
        }
        static bool Sees(World w, List<Tree> trees, double ex, double ey, double ez, double[] p)
        {
            double dx = p[0] - ex, dy = p[1] - ey, dz = p[2] - ez, l2 = dx * dx + dz * dz; foreach (var t in trees)
            {
                double u = ((t.X - ex) * dx + (t.Z - ez) * dz) / Math.Max(1, l2); if (u < 0 || u > 1) continue; double ox = ex + dx * u - t.X, oz = ez + dz * u - t.Z, r = t.Size * 0.30; if (ox * ox + oz * oz > r * r) continue; double y = ey + dy * u - t.Y; if (y < t.Size && y > t.Size * 0.18) return false;
            }
            for (int i = 1; i < 12; i++) { double u = i / 12.0; if (ey + dy * u < w.Height(ex + dx * u, ez + dz * u) + 0.2) return false; } return true;
        }
        Eye Orbit() { var e = new Eye { Yaw = yaw, Pitch = pitch, Fov = 46 }; double x, y, z; e.Way(out x, out y, out z); e.X = tx - x * dist; e.Y = ty - y * dist; e.Z = tz - z * dist; var w = W.Now; if (w != null) e.Y = Math.Max(e.Y, w.Height(e.X, e.Z) + 1.6); return e; }

        // ---- the ride -----------------------------------------------------------------------------------------------------------
        public void Ride() { if (!Ready) return; if (Riding) { StopRide(); return; } Riding = true; Paused = false; var w = W.Now; Pace = new Pace(w); RideS = w.R.Closed ? w.Wrap(w.Line - 60) : 5; RideV = 12; RideTime = 0; lookYaw = lookPitch = 0; rideRoll = 0; rideO = 0; Focus(); Tell(); }
        public void StopRide() { if (!Riding) return; Riding = false; want = true; Tell(); }
        void Tell() { if (Rode != null) Rode(); }
        double Line(double s) { var w = W.Now; double k = 0, x, y, z, dx, dy, dz, a; for (int i = -3; i <= 3; i++) { w.On(s + i * 14, 0, out x, out y, out z, out dx, out dy, out dz, out a); k += a / 7; } double half = w.HalfWidth(s) - 2.1; return Math.Max(-half, Math.Min(half, k * 420)); }   // towards the inside of the bend
        Eye Driver(double s, double v)
        {
            var w = W.Now; double x, y, z, dx, dy, dz, k, x2, y2, z2; double o = rideO; w.On(s, o, out x, out y, out z, out dx, out dy, out dz, out k); double ahead = 9 + v * 0.42; if (!w.R.Closed) ahead = Math.Min(ahead, Math.Max(3, w.Length - s - 1)); double a, b, c, q; w.On(s + ahead, Line(s + ahead), out x2, out y2, out z2, out a, out b, out c, out q);
            var e = new Eye { X = x, Y = y + 1.12, Z = z, Fov = 58 + v * 0.09 }; e.Look(x2, y2 + 1.02, z2); e.Yaw += lookYaw; e.Pitch += lookPitch; e.Roll = rideRoll; return e;
        }
        void Drive(double dt)
        {
            var w = W.Now; if (Pace == null) Pace = new Pace(w); double goal = Pace.At(RideS), was2 = RideS; RideV += Math.Max(-16 * dt, Math.Min(9 * dt, goal - RideV)); RideV = Math.Max(3, RideV); RideS += RideV * dt; RideTime += dt;
            if (w.R.Closed) { if (was2 < w.Line && RideS >= w.Line || RideS >= w.Length && w.Line < 1) RideTime = 0; if (RideS >= w.Length) RideS -= w.Length; } else if (RideS >= w.Length - 6) { StopRide(); return; }
            double x, y, z, dx, dy, dz, k; w.On(RideS, 0, out x, out y, out z, out dx, out dy, out dz, out k); double g = Math.Max(-1.3, Math.Min(1.3, k * RideV * RideV / 9.81)); rideRoll += (g * -1.9 - rideRoll) * Math.Min(1, dt * 4); rideO += (Line(RideS) - rideO) * Math.Min(1, dt * 1.6);
        }
        // For pictures: the ride at that place.
        public void RideTo(double part) { if (!Riding) Ride(); var w = W.Now; RideS = part * w.Length; RideV = Pace.At(RideS); rideO = Line(RideS); double t = 0; for (double s = w.Line; s < w.Line + w.Wrap(RideS - w.Line); s += 5) t += 5 / Pace.At(w.Wrap(s)); RideTime = t; want = true; Tell(); }

        // ---- drawing --------------------------------------------------------------------------------------------------------------
        void Tick()
        {
            double now = clock.Elapsed.TotalSeconds, dt = Math.Min(0.1, now - last); if (dt < 0.004) return; last = now; if (!IsVisible || ActualWidth < 10 || W.Now == null || !D.Has) return;
            double f = 1 - Math.Exp(-dt * 13); bool going = Math.Abs(gx - tx) + Math.Abs(gy - ty) + Math.Abs(gz - tz) > dist * 1e-4 || Math.Abs(gyaw - yaw) + Math.Abs(gpitch - pitch) > 0.02 || Math.Abs(gdist / dist - 1) > 1e-4;
            if (going) { tx += (gx - tx) * f; ty += (gy - ty) * f; tz += (gz - tz) * f; yaw += (gyaw - yaw) * f; pitch += (gpitch - pitch) * f; dist *= Math.Pow(gdist / dist, f); want = true; } Fly(dt);
            if (Riding && !Paused) { Drive(dt); want = true; Tell(); }
            if (going || Riding || hold != Hold.Nothing || D.Dragging) calm = 0; else calm++;
            if (calm == 25) { want = true; }                                              // still for a moment: once more, as sharp as it gets
            anim += dt; if (!want || busy) return; want = false; Send(Riding ? Driver(RideS, RideV) : Orbit(), calm >= 25);
        }
        void Send(Eye e, bool fine)
        {
            double dpi = 1; var src = PresentationSource.FromVisual(this); if (src != null) dpi = src.CompositionTarget.TransformToDevice.M11; int w = Math.Max(16, (int)Math.Round(ActualWidth * dpi)), h = Math.Max(16, (int)Math.Round(ActualHeight * dpi)); eye = e; busy = true;
            var f = Shot(e, w, h, fine ? Math.Max(1, slow < 9 ? 1.5 : 1) : scale); f.Done = delegate(byte[] d, int a, int b, double ms) { if (d == null) { Dispatcher.BeginInvoke(new Action(delegate { busy = false; if (++failed < 3) { want = true; return; } Wrong = View3D.Get().Why; Plain(e, w, h); })); return; } lock (gate) { int n = a * b * 4; if (store == null || store.Length < n) store = new byte[n]; Buffer.BlockCopy(d, 0, store, 0, n); sw = a; sh = b; } Dispatcher.BeginInvoke(System.Windows.Threading.DispatcherPriority.Render, new Action(delegate { Took(ms, fine); })); };
            var v = View3D.Get(); if (v.Tried && !v.Works) { busy = false; Wrong = v.Why; Plain(e, w, h); return; } v.Post(f);
        }
        Frame Shot(Eye e, int w, int h, double k)
        {
            var f = new Frame { W = w, H = h, Scale = k, Eye = e, World = W.Now, Time = anim, Minutes = D.T.Within(D.P.StartMinutes), Weather = D.P.Weather, Lamps = Riding };
            double s = Over >= 0 ? Over : Map.Over; if (s >= 0 && D.L != null && !Riding && Map.Tool != Tool.Draw) { f.MarkAt = s / D.L.Length * W.Now.Length; f.MarkReach = Map.Tool == Tool.Hills || hold == Hold.Road ? 130 : 45; f.Mark = 1; } if (Car != null) f.Extra = Marker(Car[0], Car[1], Car[2], Car[3]); return f;
        }
        int failed;                                                                   // pictures in a row that couldn't be drawn
        void Took(double ms, bool fine)
        {
            busy = false; failed = 0; lock (gate) { if (bmp == null || bmp.PixelWidth != sw || bmp.PixelHeight != sh) { bmp = new WriteableBitmap(sw, sh, 96, 96, PixelFormats.Bgr32, null); img.Source = bmp; } bmp.WritePixels(new Int32Rect(0, 0, sw, sh), store, sw * 4, 0); }
            if (fine) return; slow += (ms - slow) * 0.12; if (slow > 24 && scale > 0.5) { scale = Math.Max(0.5, scale - 0.1); slow = 16; } else if (slow < 9 && scale < 1) scale = Math.Min(1, scale + 0.05);
        }
        // Picture mode: drawn at once.
        public void Now(double k)
        {
            if (W.Now == null) return; int w = Math.Max(16, (int)Math.Round(ActualWidth * k)), h = Math.Max(16, (int)Math.Round(ActualHeight * k)); eye = Riding ? Driver(RideS, RideV) : Orbit(); var d = View3D.Get().Now(Shot(eye, w, h, 1.5)); if (d == null) { Wrong = View3D.Get().Why; Plain(eye, w, h); return; } img.Source = BitmapSource.Create(w, h, 96, 96, PixelFormats.Bgr32, null, d, w * 4);
        }
        public void Again() { want = true; }
        public BitmapSource Photo(int w, int h) { var e = Riding ? Driver(RideS, RideV) : Orbit(); var d = View3D.Get().Now(Shot(e, w, h, 2)); if (d == null || !View3D.Get().Works) throw new InvalidOperationException(S.Get("view.none")); var b = BitmapSource.Create(w, h, 96, 96, PixelFormats.Bgr32, null, d, w * 4); b.Freeze(); return b; }

        // Without a graphics driver that can do the 3D view: the road as a drawing, from the same eye.
        void Plain(Eye e, int w, int h)
        {
            var v = new DrawingVisual(); using (var g = v.RenderOpen())
            {
                double hy = h / 2.0 + Math.Tan(e.Pitch * Math.PI / 180) / Math.Tan(e.Fov * Math.PI / 360) * h / 2; g.DrawRectangle(new LinearGradientBrush(Ui.Rgb(0x6E9CC4), Ui.Rgb(0xD5DEE2), 90), null, new Rect(0, 0, w, Math.Max(1, Math.Min(h, hy)))); if (hy < h) { double y = Math.Max(0, hy); var t = D.T.Grass; g.DrawRectangle(Ui.Fix(Color.FromScRgb(1, t[0], t[1], t[2])), null, new Rect(0, y, w, h - y)); }
                var road = W.Now.R; int n = road.N; var order = new List<KeyValuePair<double, int>>(); for (int i = 0; i + 1 < n; i++) { double dx = road.Rows[i][6] - e.X, dz = road.Rows[i][8] - e.Z; order.Add(new KeyValuePair<double, int>(-(dx * dx + dz * dz), i)); } order.Sort(delegate(KeyValuePair<double, int> a, KeyValuePair<double, int> b) { return a.Key.CompareTo(b.Key); });
                var grey = Ui.Fix(Ui.Rgb(0x45474C)); var pen = new Pen(grey, 1); var white = new Pen(Ui.White, 1.6);
                foreach (var kv in order)
                {
                    var a = road.Rows[kv.Value]; var b = road.Rows[kv.Value + 1]; Point p1, p2, p3, p4; if (!P2(e, w, h, a, 3, out p1) || !P2(e, w, h, a, 9, out p2) || !P2(e, w, h, b, 9, out p3) || !P2(e, w, h, b, 3, out p4)) continue; var s = new StreamGeometry(); using (var c = s.Open()) { c.BeginFigure(p1, true, true); c.LineTo(p2, true, false); c.LineTo(p3, true, false); c.LineTo(p4, true, false); } g.DrawGeometry(grey, pen, s); g.DrawLine(white, p1, p4); g.DrawLine(white, p2, p3);
                }
            }
            var o = new RenderTargetBitmap(w, h, 96, 96, PixelFormats.Pbgra32); o.Render(v); img.Source = o;
        }
        static bool P2(Eye e, int w, int h, float[] r, int k, out Point p) { double x, y; bool ok = View3D.Place(e, w, h, r[k], r[k + 1], r[k + 2], out x, out y); p = new Point(x, y); return ok && Math.Abs(x) < 20000 && Math.Abs(y) < 20000; }

        // The car in the game: a red car under a pin that shows from far off.
        Mesh Marker(double x, double y, double z, double heading)
        {
            var m = new Mesh(); double a = heading * Math.PI / 180, dx = Math.Cos(a), dz = Math.Sin(a), far = Math.Sqrt((x - eye.X) * (x - eye.X) + (y - eye.Y) * (y - eye.Y) + (z - eye.Z) * (z - eye.Z)), k = Math.Max(1, far / 170); Color c = Ui.CRed; var red = Theme.Rgb(0xD6372A); var ink = Theme.Rgb(0x1A1C20);
            Brick(m, x, y + 0.35 * k, z, dx, dz, 2.2 * k, 0.95 * k, 0.75 * k, red); Brick(m, x - dx * 0.2 * k, y + 1.05 * k, z - dz * 0.2 * k, dx, dz, 1.1 * k, 0.8 * k, 0.5 * k, ink); if (k > 1.4) { Brick(m, x, y + 2 * k, z, dx, dz, 0.16 * k, 0.16 * k, 9 * k, red); Pin(m, x, y + 9.5 * k, z, 2.1 * k, 5.2 * k, red); } return m;
        }
        static void Pin(Mesh m, double x, double y, double z, double r, double h, float[] c)
        {
            const int N = 14; for (int i = 0; i < N; i++) { double a = i * 6.2832 / N, b = (i + 1) * 6.2832 / N, n = (a + b) / 2; double[] p = { x + Math.Cos(a) * r, y + h * 0.7, z + Math.Sin(a) * r }, q = { x + Math.Cos(b) * r, y + h * 0.7, z + Math.Sin(b) * r }; int u = m.Add(p[0], p[1], p[2], Math.Cos(n), 0.1, Math.Sin(n), c[0], c[1], c[2], 0), v = m.Add(q[0], q[1], q[2], Math.Cos(n), 0.1, Math.Sin(n), c[0], c[1], c[2], 0), t = m.Add(x, y, z, Math.Cos(n), 0.1, Math.Sin(n), c[0], c[1], c[2], 0), o = m.Add(x, y + h, z, Math.Cos(n) * 0.4, 0.9, Math.Sin(n) * 0.4, c[0], c[1], c[2], 0); m.Tri(u, v, t); m.Tri(v, u, o); }
        }
        static void Brick(Mesh m, double x, double y, double z, double dx, double dz, double l, double w, double h, float[] c)
        {
            double sx = -dz, sz = dx; double[][] p = new double[8][]; for (int i = 0; i < 8; i++) { double a = (i & 1) == 0 ? -l : l, b = (i & 2) == 0 ? -w : w, q = (i & 4) == 0 ? 0 : h; p[i] = new[] { x + dx * a + sx * b, y + q, z + dz * a + sz * b }; }
            int[][] f = { new[] { 0, 1, 5, 4 }, new[] { 2, 6, 7, 3 }, new[] { 0, 4, 6, 2 }, new[] { 1, 3, 7, 5 }, new[] { 4, 5, 7, 6 } }; double[][] n = { new[] { -sx, 0, -sz }, new[] { sx, 0, sz }, new[] { -dx, 0, -dz }, new[] { dx, 0, dz }, new[] { 0.0, 1, 0 } };
            for (int k = 0; k < 5; k++) { int[] v = new int[4]; for (int i = 0; i < 4; i++) v[i] = m.Add(p[f[k][i]][0], p[f[k][i]][1], p[f[k][i]][2], n[k][0], n[k][1], n[k][2], c[0], c[1], c[2], 0); m.Quad(v[0], v[1], v[2], v[3]); }
        }

        // ---- the mouse --------------------------------------------------------------------------------------------------------------
        // The place of the lap under the mouse, or -1. The world's metres.
        double Pick(Point p, out double depth)
        {
            depth = 0; var w = W.Now; if (w == null) return -1; double best = 1e9, at = -1, W0 = ActualWidth, H0 = ActualHeight, t = H0 / 2 / Math.Tan(eye.Fov * Math.PI / 360); var r = w.R;
            for (int i = 0; i < r.N; i += 2) { double x, y; var q = r.Rows[i]; if (!View3D.Place(eye, (int)W0, (int)H0, q[6], q[7], q[8], out x, out y)) continue; double d = Math.Sqrt((x - p.X) * (x - p.X) + (y - p.Y) * (y - p.Y)); double far = Math.Sqrt((q[6] - eye.X) * (q[6] - eye.X) + (q[7] - eye.Y) * (q[7] - eye.Y) + (q[8] - eye.Z) * (q[8] - eye.Z)), reach = Math.Min(130, w.HalfWidth(w.Cum[i]) / far * t) + 9; if (d < reach && d + far * 0.02 < best) { best = d + far * 0.02; at = w.Cum[i]; depth = far; } }
            return at;
        }
        // Where the mouse points at on a level of that height.
        bool OnLevel(Point p, double h, out double x, out double y) { double a, b, c; View3D.Ray(eye, (int)ActualWidth, (int)ActualHeight, p.X, p.Y, out a, out b, out c); x = y = 0; if (Math.Abs(b) < 0.01) return false; double t = (h - eye.Y) / b; if (t < 0 || t > 9000) return false; x = eye.X + a * t; y = -(eye.Z + c * t); return true; }
        bool Tools { get { return !Riding && D.L != null && (Map.Tool == Tool.Shape || Map.Tool == Tool.Hills || Map.Tool == Tool.Width); } }

        void Down(object s, MouseButtonEventArgs e)
        {
            if (W.Now == null) return; Focus(); var p = e.GetPosition(hit); double far; if (e.ClickCount == 2) { double q = Pick(p, out far); if (q >= 0) GoTo(q / W.Now.Length * D.L.Length, 130, false); else Whole(false); return; }
            if (Tools) { double q = Pick(p, out far); if (q >= 0) { Take(p, q, far); Start(e, Hold.Road); return; } } Start(e, Riding ? Hold.Look : Hold.Orbit);
        }
        void Start(MouseButtonEventArgs e, Hold h) { if (hold != Hold.Nothing && h != Hold.Road) return; Focus(); hold = h; from = was = e.GetPosition(hit); moved = false; hit.CaptureMouse(); e.Handled = true; }
        void Take(Point p, double q, double far)
        {
            grabS = q / W.Now.Length * D.L.Length; perDot = far * Math.Tan(eye.Fov * Math.PI / 360) * 2 / ActualHeight; double x, y, z, dx, dy, dz, k; W.Now.On(q, 0, out x, out y, out z, out dx, out dy, out dz, out k); grabH = y; if (!OnLevel(p, grabH, out grabX, out grabY)) { grabX = x; grabY = -z; } var part = D.L.Parts[D.L.PartAt(grabS)]; grabId = part.Arc ? part.Id : -1; D.Begin();
        }
        void Move(Point p)
        {
            double dx = p.X - was.X, dy = p.Y - was.Y; if ((p - from).Length > 3) moved = true; if (hold == Hold.Nothing) { double far, q = Tools ? Pick(p, out far) : -1; q = q < 0 ? -1 : q / W.Now.Length * D.L.Length; hit.Cursor = q < 0 ? Cursors.Arrow : Map.Tool == Tool.Hills ? Cursors.SizeNS : Map.Tool == Tool.Width ? Cursors.SizeWE : Cursors.Hand; if (Math.Abs(q - Over) > 1) { Over = q; want = true; if (Moved != null) Moved(q); } return; }
            was = p; want = true; if (hold == Hold.Orbit) { gyaw += dx * 0.28; gpitch = Math.Max(-88, Math.Min(12, gpitch - dy * 0.22)); yaw = gyaw; pitch = gpitch; }
            else if (hold == Hold.Look) { lookYaw = Math.Max(-120, Math.Min(120, lookYaw + dx * 0.2)); lookPitch = Math.Max(-40, Math.Min(40, lookPitch - dy * 0.16)); }
            else if (hold == Hold.Pan) { double k = dist * Math.Tan(23 * Math.PI / 180) * 2 / Math.Max(1, ActualHeight), a = yaw * Math.PI / 180, up = 1 / Math.Max(0.35, Math.Sin(-pitch * Math.PI / 180)); Go(-dx * k * -Math.Sin(a) + dy * k * up * Math.Cos(a), -dx * k * Math.Cos(a) + dy * k * up * Math.Sin(a)); tx = gx; tz = gz; ty = gy; }
            else if (moved)
            {
                double x, y; Over = grabS;
                if (Map.Tool == Tool.Hills) D.Raise(grabS, (from.Y - p.Y) * perDot, 260);
                else if (OnLevel(p, grabH, out x, out y))
                {
                    if (Map.Tool == Tool.Shape) Map.Drag3(ref grabId, grabS, x - grabX, y - grabY);
                    else { double o, o0; D.FromLap.Nearest(x, y, out o); D.FromLap.Nearest(grabX, grabY, out o0); D.Widen(grabS, Builder.Width(D.FromLap, grabS) + 2 * (Math.Abs(o) - Math.Abs(o0)), 150); }
                }
                if (Moved != null) Moved(Over);
            }
        }
        void Go(double x, double z) { gx += x; gz += z; var w = W.Now; if (w != null) { double far = w.Across * 1.2; gx = Math.Max(w.Middle[0] - far, Math.Min(w.Middle[0] + far, gx)); gz = Math.Max(w.Middle[2] - far, Math.Min(w.Middle[2] + far, gz)); gy = w.Height(gx, gz); } }
        void Up() { var h = hold; hold = Hold.Nothing; if (hit.IsMouseCaptured) hit.ReleaseMouseCapture(); if (h == Hold.Look) { lookYaw = lookPitch = 0; want = true; } if (h == Hold.Road) { D.End(); Over = -1; want = true; if (moved && Used != null) Used(); if (Moved != null) Moved(-1); } }
        void Zoom(double f, Point p)
        {
            if (Riding || W.Now == null) return; double before = gdist; gdist = Math.Max(12, Math.Min(9000, gdist * f)); double x, y; if (f < 1 && OnLevel(p, ty, out x, out y) && Math.Abs(x - tx) + Math.Abs(-y - tz) < dist * 3) { double k = 1 - gdist / before; Go((x - gx) * k, (-y - gz) * k); } want = true;
        }
        static bool Is(params Key[] k) { foreach (var q in k) if (Keyboard.IsKeyDown(q)) return true; return false; }
        void Fly(double dt)
        {
            if (Riding || !IsKeyboardFocused || (Keyboard.Modifiers & (ModifierKeys.Control | ModifierKeys.Alt)) != 0) return; double f = (Is(Key.W, Key.Up) ? 1 : 0) - (Is(Key.S, Key.Down) ? 1 : 0), s = (Is(Key.D, Key.Right) ? 1 : 0) - (Is(Key.A, Key.Left) ? 1 : 0), t = (Is(Key.E) ? 1 : 0) - (Is(Key.Q) ? 1 : 0); if (f == 0 && s == 0 && t == 0) return;
            double a = yaw * Math.PI / 180, v = dist * dt * 0.9; Go((Math.Cos(a) * f - Math.Sin(a) * s) * v, (Math.Sin(a) * f + Math.Cos(a) * s) * v); gyaw -= t * 70 * dt; want = true;
        }
        // A controller's sticks: over the land, round, closer and away; on the ride a look to the side.
        public void Stick(double x, double y, double turn, double tilt, double zoom, double dt)
        {
            if (x == 0 && y == 0 && turn == 0 && tilt == 0 && zoom == 0 || W.Now == null) return; double a = yaw * Math.PI / 180, v = dist * dt * 1.1; if (x != 0 || y != 0) Go((Math.Cos(a) * y - Math.Sin(a) * x) * v, (Math.Sin(a) * y + Math.Cos(a) * x) * v); gyaw += turn * 110 * dt; gpitch = Math.Max(-88, Math.Min(12, gpitch + tilt * 70 * dt)); gdist = Math.Max(12, Math.Min(9000, gdist * Math.Exp(-zoom * 1.6 * dt))); want = true;
        }
        public void Look(double x, double y) { if (hold == Hold.Look) return; lookYaw += (x * 100 - lookYaw) * 0.16; lookPitch += (y * 34 - lookPitch) * 0.16; }
        public void Hold2() { Paused = !Paused; Tell(); }
        public double Facing { get { return yaw; } }
        public double Away { get { return gdist; } }
        void Keys(object s, KeyEventArgs e) { if (e.Key == Key.Up || e.Key == Key.Down || e.Key == Key.Left || e.Key == Key.Right) e.Handled = true; if (e.Key == Key.Space && Riding) { Paused = !Paused; Tell(); e.Handled = true; } if (e.Key == Key.Escape && Riding) { StopRide(); e.Handled = true; } }
        public void Close() { W.Close(); }
    }
}
