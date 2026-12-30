// The cards of head tracking, telemetry, rain, bumps and the autopilot (Live.cs). Two of them try things out without the game: the head
// tracker's own data turns the view here, and a made-up drive goes to the player's dashboard as the game would send it.
using System;
using System.Collections.Generic;
using System.Globalization;
using System.Net;
using System.Net.Sockets;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Input;
using System.Windows.Media;
using System.Windows.Media.Imaging;
using System.Windows.Threading;

namespace Gt5Launcher
{
    // ---- head tracking: the cockpit turns with the player's head, as soon as OpenTrack sends it ----
    class LiveHead : LiveView
    {
        public static int Test;         // for the launcher's own pictures: 1 a tracker is sending
        readonly HeadStage stage = new HeadStage(); readonly StackPanel side = new StackPanel(); UdpClient u; DispatcherTimer timer; string drawn = ""; int tries;
        int Port { get { int p; return int.TryParse(A.S.Get("PS3_HEADTRACK_PORT"), out p) && p >= 1024 && p <= 65535 ? p : 4242; } }
        protected override void Build()
        {
            Put(stage, side);
            if (Ui.Still) { stage.Signal = Test == 1; return; }
            timer = new DispatcherTimer(DispatcherPriority.Background) { Interval = TimeSpan.FromMilliseconds(16) }; timer.Tick += delegate { Listen(); };
            Loaded += delegate { timer.Start(); }; Unloaded += delegate { timer.Stop(); Close(); };
        }
        void Close() { if (u != null) { try { u.Close(); } catch { } u = null; } }
        // On this PC only (no question from the firewall), and never while the game is there: the port is its own then.
        void Listen()
        {
            if (tries++ % 60 == 0) { stage.Quiet = A.Game.Up || Set1("PS3_HEADTRACK") == "2"; bool may = !A.Game.Up && Set1("PS3_HEADTRACK") != "2"; if (!may) Close(); else if (u == null) try { u = new UdpClient(new IPEndPoint(IPAddress.Loopback, Port)); } catch { u = null; } }
            if (u != null) try
            {
                byte[] b = null; while (u.Available > 0) { var from = new IPEndPoint(IPAddress.Any, 0); b = u.Receive(ref from); }
                if (b != null && b.Length >= 48)
                {
                    var v = new double[6]; bool ok = true; for (int i = 0; i < 6; i++) { v[i] = BitConverter.ToDouble(b, 8 * i); if (double.IsNaN(v[i]) || Math.Abs(v[i]) > 1e6) ok = false; }
                    if (ok) stage.Take(v);
                }
            }
            catch { Close(); }
            bool was = stage.Signal; stage.Step(); if (was != stage.Signal) Fill();
        }
        public override void Fresh() { Fill(); }
        void Fill()
        {
            string mode = Set1("PS3_HEADTRACK"), now = mode + stage.Signal; if (now == drawn) return; drawn = now; side.Children.Clear(); bool on = mode == "1" || mode == "2";
            if (mode == "2")
            {
                stage.Quiet = true; var nets = A.Lan.Addresses(); side.Children.Add(LiveMore.Step(1, Line(T.Get("li.h.phone")), T.Get("li.h.phone2"), true));
                side.Children.Add(LiveMore.Step(2, LiveMore.Keys((nets.Count > 0 ? nets[0].Key : "?") + " " + Port), T.Get("li.h.address"), false)); return;
            }
            side.Children.Add(LiveMore.Step(1, new Btn(T.Get("li.h.get"), Look2.Plain, delegate { if (!A.Look) Hub.Open("https://github.com/opentrack/opentrack"); }) { HorizontalAlignment = HorizontalAlignment.Left }, "", !stage.Signal));
            side.Children.Add(LiveMore.Step(2, LiveMore.Keys("UDP_over_network"), "127.0.0.1 : " + Port, false));
            side.Children.Add(LiveMore.Step(3, new Flip(T.Get("g.headtrack"), delegate (bool x) { Set("PS3_HEADTRACK", x ? "1" : ""); }) { On1 = on }, "", stage.Signal && !on));
        }
        static TextBlock Line(string s) { var t = Ui.Label(s, 14, Ui.Text); t.Margin = new Thickness(0, 7, 0, 0); t.TextWrapping = TextWrapping.Wrap; t.TextTrimming = TextTrimming.None; return t; }
    }
    // The driver's view, 960 x 540: outside, and the car's inside, which moves more when the head is moved.
    class HeadStage : FrameworkElement
    {
        public bool Signal, Quiet; double[] to = new double[6], now = new double[6]; DateTime last = DateTime.MinValue; readonly DateTime start = DateTime.UtcNow; BitmapSource world;
        public HeadStage() { ClipToBounds = true; }
        public void Take(double[] v) { to = v; last = DateTime.UtcNow; }
        public void Step()
        {
            var t = DateTime.UtcNow; Signal = (t - last).TotalSeconds < 0.7; double s = (t - start).TotalSeconds; var at = Signal ? to : new double[] { 0, 0, 0, 16 * Math.Sin(s * 0.7) * Math.Abs(Math.Sin(s * 0.7)), 2 * Math.Sin(s * 0.5), 0 };
            double k = Signal ? 0.5 : 0.08, most = 0; for (int i = 0; i < 6; i++) { double by = (at[i] - now[i]) * k; most = Math.Max(most, Math.Abs(by)); now[i] += by; } if (most > 0.002) InvalidateVisual();
        }
        static double Hold(double v, double most) { return Math.Max(-most, Math.Min(most, v)); }
        protected override void OnRender(DrawingContext dc)
        {
            double k = ActualWidth / 960; if (k <= 0) return; if (world == null) world = Scene.Of("road"); if (Ui.Still) now = new double[] { 2, 0, 0, Signal ? 14 : -7, Signal ? 2 : 0, Signal ? 3 : 0 };
            dc.PushClip(new RectangleGeometry(new Rect(0, 0, ActualWidth, ActualHeight))); dc.PushTransform(new ScaleTransform(k, k));
            double yaw = Hold(now[3], 42), up = Hold(now[4], 22), tilt = Hold(now[5], 25), x = Hold(now[0], 30), y = Hold(now[1], 20), z = Hold(now[2], 30);
            dc.PushTransform(new RotateTransform(-tilt, 480, 270)); dc.PushTransform(new TranslateTransform(-yaw * 12.5, up * 12.5));
            const double w = 1300, h = 731; var at = new Rect(480 - w / 2 - 20, 270 - h * 0.5, w, h);
            for (int i = -1; i <= 1; i++) { if (i != 0) { dc.PushTransform(new ScaleTransform(-1, 1, at.X + w / 2 + i * (w / 2 - 1), 0)); dc.DrawImage(world, at); dc.Pop(); } else dc.DrawImage(world, at); }
            dc.DrawRectangle(Moving.Ink(0x7FB0D6, 1), null, new Rect(at.X - w, at.Y - 500, 3 * w, 501));
            double near = 1 - z / 110; dc.PushTransform(new TranslateTransform(-x * 6, y * 6)); dc.PushTransform(new ScaleTransform(near, near, 480, 270)); Inside(dc); dc.Pop(); dc.Pop(); dc.Pop(); dc.Pop();
            if (Quiet && !Signal) { dc.Pop(); dc.Pop(); return; } string says = T.Get(Signal ? "li.h.on" : "li.h.wait"); var f = Moving.Words(says, 25, Ui.Text, true, 0); dc.DrawRoundedRectangle(Moving.Ink(0x080A0E, 0.72), null, new Rect(24, 474, f.WidthIncludingTrailingWhitespace + 62, 46), 8, 8);
            dc.DrawEllipse(Signal ? Ui.Text : Ui.Off, null, new Point(48, 497), 7, 7); dc.DrawText(f, new Point(68, 497 - f.Height / 2)); dc.Pop(); dc.Pop();
        }
        static void Shape(DrawingContext dc, int from, int to, string path) { var b = new LinearGradientBrush(Ui.Rgb(from), Ui.Rgb(to), 90); b.Freeze(); dc.DrawGeometry(b, null, Geometry.Parse(path)); }
        // Sitting at the left: the roof, the two pillars, the doors, the dashboard with its dials, the wheel, the mirror.
        static void Inside(DrawingContext dc)
        {
            Shape(dc, 0x1B1C1F, 0x26282C, "M-900,-700 L1900,-700 L1900,60 L1240,16 C900,-22 200,-26 -60,0 L-900,60 Z");
            Shape(dc, 0x2A2C30, 0x1C1D20, "M-60,-6 L-10,-6 L70,372 L-26,392 Z"); Shape(dc, 0x2A2C30, 0x1C1D20, "M1200,6 L1252,10 L1176,392 L1096,372 Z");
            Shape(dc, 0x26282B, 0x141517, "M-900,380 L-20,372 L60,900 L-900,900 Z"); Shape(dc, 0x26282B, 0x141517, "M1900,380 L1170,372 L1090,900 L1900,900 Z");
            Shape(dc, 0x34363B, 0x131416, "M-40,388 C120,352 240,338 330,338 C430,338 520,352 640,356 C860,360 1040,364 1190,386 L1230,900 L-90,900 Z");
            Shape(dc, 0x1A1B1E, 0x0D0E10, "M150,396 C190,346 460,346 500,396 L520,470 L130,470 Z");
            foreach (double cx in new[] { 246.0, 404.0 })
            {
                dc.DrawEllipse(Moving.Ink(0x0A0B0D, 1), new Pen(Moving.Ink(0x8C9097, 1), 2.5), new Point(cx, 418), 58, 50);
                for (int i = 0; i < 11; i++) { double a = Math.PI * (0.78 + 1.44 * i / 10); var ink = new Pen(i > 8 ? Moving.Ink(0xE2453A, 1) : Moving.Ink(0xE8E6DF, 0.9), 2.4); dc.DrawLine(ink, new Point(cx + Math.Cos(a) * 45, 418 + Math.Sin(a) * 39), new Point(cx + Math.Cos(a) * 53, 418 + Math.Sin(a) * 46)); }
                double b = Math.PI * (cx < 300 ? 1.75 : 1.35); dc.DrawLine(new Pen(Moving.Ink(0xE2453A, 1), 3.2), new Point(cx, 418), new Point(cx + Math.Cos(b) * 44, 418 + Math.Sin(b) * 38)); dc.DrawEllipse(Moving.Ink(0x2A2C30, 1), null, new Point(cx, 418), 7, 6);
            }
            Shape(dc, 0x3A3D42, 0x1B1C1F, "M640,410 L800,412 L806,520 L634,520 Z"); dc.DrawRoundedRectangle(Moving.Ink(0x10222E, 1), null, new Rect(656, 424, 130, 62), 4, 4);
            foreach (double vx in new[] { 850.0, 1040.0 }) { dc.DrawEllipse(Moving.Ink(0x0C0D0F, 1), new Pen(Moving.Ink(0x595C62, 1), 3), new Point(vx, 430), 34, 24); dc.DrawLine(new Pen(Moving.Ink(0x45484D, 1), 4), new Point(vx - 28, 430), new Point(vx + 28, 430)); }
            dc.DrawEllipse(null, new Pen(Moving.Ink(0x0B0B0D, 1), 32), new Point(325, 580), 196, 172); dc.DrawEllipse(null, new Pen(Moving.Ink(0x34363B, 1), 5), new Point(325, 576), 203, 179);
            Shape(dc, 0x2C2E32, 0x141517, "M140,566 L510,566 L470,640 L390,700 L260,700 L180,640 Z"); dc.DrawEllipse(Moving.Ink(0x3C3F45, 1), null, new Point(325, 606), 38, 32);
            dc.DrawLine(new Pen(Moving.Ink(0x1B1C1F, 1), 10), new Point(664, -20), new Point(664, 40)); dc.DrawRoundedRectangle(Moving.Ink(0x17181B, 1), null, new Rect(548, 28, 232, 74), 14, 14); dc.DrawRoundedRectangle(new LinearGradientBrush(Ui.Rgb(0x9FBACB), Ui.Rgb(0x6B7565), 90), null, new Rect(558, 37, 212, 56), 9, 9);
        }
    }

    // ---- telemetry: a dashboard, and what to enter in the player's program ----
    class LiveData : LiveView
    {
        static readonly string[] Kinds = { "gt7", "dirt", "outgauge" }, For = { "SimHub", "li.t.dirt", "li.t.lfs" };
        readonly DashStage stage = new DashStage(); readonly StackPanel side = new StackPanel(); readonly List<Pick> picks = new List<Pick>(); readonly TextBlock where = Ui.Label("", 12.5, Ui.Dim); readonly Btn test; TryDrive run; DispatcherTimer timer;
        class Pick : Stop { public TextBlock Title; bool on; public bool On1 { set { on = value; Look(); } } protected override void Look() { base.Look(); if (Title == null) return; BorderBrush = on ? Ui.Red : over ? Ui.Knob : Ui.Line; Title.FontWeight = on ? FontWeights.SemiBold : FontWeights.Normal; } }
        public LiveData() { test = new Btn(T.Get("li.t.test"), Look2.Plain, Press) { Height = 38, HorizontalAlignment = HorizontalAlignment.Stretch, Margin = new Thickness(0, 12, 0, 0) }; }
        protected override void Build()
        {
            var h = Ui.Label(T.Get("li.t.what"), 12.5, Ui.Dim); h.Margin = new Thickness(2, 0, 0, 6); side.Children.Add(h);
            for (int i = 0; i < Kinds.Length; i++)
            {
                string kind = Kinds[i]; var p = new StackPanel(); var name = Ui.Label(For[i].StartsWith("li.") ? T.Get(For[i]) : For[i], 14.5, Ui.Text); p.Children.Add(name); p.Children.Add(Ui.Label(ValueName("GT5_TELEMETRY", kind), 12, Ui.Dim));
                var b = new Pick { Title = name, Child = p, Say = name.Text, Cursor = Cursors.Hand, CornerRadius = new CornerRadius(6), BorderThickness = new Thickness(1.5), Padding = new Thickness(11, 5, 11, 6), Margin = new Thickness(0, 0, 0, 6), Background = Ui.Card };
                b.Click += delegate { End(); Set("GT5_TELEMETRY", Set1("GT5_TELEMETRY") == kind ? "" : kind); }; picks.Add(b); side.Children.Add(b);
            }
            where.TextWrapping = TextWrapping.Wrap; where.TextTrimming = TextTrimming.None; where.Margin = new Thickness(2, 3, 0, 0); side.Children.Add(where); side.Children.Add(test); Put(stage, side);
            timer = new DispatcherTimer { Interval = TimeSpan.FromMilliseconds(400) }; timer.Tick += delegate { if (run == null) return; if (run.Over || A.Game.Up) End(); else stage.Says = Word(run); }; Unloaded += delegate { End(); };
        }
        string Kind { get { string k = Now("GT5_TELEMETRY").ToLowerInvariant(); return Array.IndexOf(Kinds, k) >= 0 ? k : ""; } }
        // Where it goes: what the setting says, else this PC and the format's own port.
        void Where(string kind, out string ip, out int port)
        {
            port = kind == "outgauge" ? 4444 : kind == "dirt" ? 20777 : 33739; ip = "127.0.0.1"; string s = A.S.Get("GT5_TELEMETRY_ADDR").Trim(); if (s == "" || kind == "gt7") return;
            var w = s.Split(':'); IPAddress a; int p; if (IPAddress.TryParse(w[0], out a)) ip = w[0]; if (w.Length > 1 && int.TryParse(w[1], out p) && p > 0 && p < 65536) port = p;
        }
        public override void Fresh()
        {
            string k = Kind, ip; int port; for (int i = 0; i < picks.Count; i++) picks[i].On1 = Kinds[i] == k; test.Active = k != ""; Where(k, out ip, out port);
            where.Text = k == "" ? "" : k == "gt7" ? string.Format(T.Get("li.t.gt7"), ip) : string.Format(T.Get("li.t.port"), ip, port);
        }
        void Press()
        {
            if (run != null) { End(); return; } if (A.Look || Kind == "") return; if (A.Game.Up) { stage.Says = T.Get("li.t.game"); return; }
            string ip; int port; Where(Kind, out ip, out port); try { run = new TryDrive(Kind, ip, port); } catch { run = null; stage.Says = T.Get("li.t.busy"); return; }
            stage.Now = 0; stage.Says = Word(run); test.Words = T.Get("b.stop"); timer.Start();
        }
        static string Word(TryDrive r) { return T.Get(r.Heard == 1 ? "li.t.heard" : r.Heard == 2 ? "li.t.sent" : "li.t.none"); }
        void End() { timer.Stop(); if (run != null) { run.Close(); run = null; } stage.Says = ""; test.Words = T.Get("li.t.test"); }
    }
    // A made-up drive of 15 seconds, again and again: away, up the gears, braking, a bend.
    struct Drive
    {
        public double Speed, Rpm, Gas, Brake, Steer, Lat, Lon, Way; public int Gear; public const double Red = 7500, Loop = 15;     // m/s, 1/min, 0..1, -1..1, g, m
        static readonly double[] Top = { 0, 70, 110, 150, 195, 252 };
        static double Kmh(double t) { t %= Loop; if (t < 8) return 80 + 160 * (1 - Math.Exp(-t / 5)) / (1 - Math.Exp(-1.6)); if (t < 11) { double u = (t - 8) / 3; return 240 - 150 * u * u * (3 - 2 * u); } return 90 - 10 * (t - 11) / 4; }
        public static Drive At(double t)
        {
            var d = new Drive(); double v = Kmh(t), p = t % Loop, next = p > Loop - 0.06 ? v : Kmh(t + 0.05); d.Speed = v / 3.6; int g = 1; while (g < 5 && v > Top[g] * 0.97) g++; d.Gear = g; d.Rpm = Math.Max(1200, Red * v / Top[g]); d.Lon = (next - v) / 3.6 / 0.05 / 9.81;
            double bend = p < 11 ? 0 : Math.Sin(Math.PI * (p - 11) / 4); d.Gas = p < 8 ? Math.Min(1, 0.4 + p * 2) : p < 11 ? 0 : 0.35; d.Brake = p > 8 && p < 11 ? Math.Sin(Math.PI * (p - 8) / 3) : 0; d.Steer = 0.45 * bend; d.Lat = 1.25 * bend; d.Way = 50 * t; return d;
        }
    }
    // Sends it, in the game's own formats (gt5_telemetry.cpp, gt5_gt7.h), 60 times a second for up to two minutes.
    class TryDrive
    {
        public const double Long = 120; readonly string kind; readonly UdpClient u; readonly IPEndPoint to; readonly DateTime start = DateTime.UtcNow; readonly System.Threading.Timer timer; readonly bool here; volatile bool closed; uint id; int lost, sent; DateTime beat = DateTime.MinValue; IPEndPoint asker; int size = 296; readonly object gate = new object();
        public bool Over { get { return (DateTime.UtcNow - start).TotalSeconds > Long; } }
        // 1 a program is there for sure, 2 it was sent and nothing speaks against it, 0 nobody there.
        public int Heard { get { if (kind == "gt7") return (DateTime.UtcNow - beat).TotalSeconds < 30 ? 1 : 0; return !here ? 2 : lost > 0 ? 0 : sent > 20 ? 1 : 2; } }
        public TryDrive(string kind, string ip, int port)
        {
            this.kind = kind; var a = IPAddress.Parse(ip); here = IPAddress.IsLoopback(a);
            if (kind == "gt7") u = new UdpClient(new IPEndPoint(IPAddress.Loopback, 33739)); else { to = new IPEndPoint(a, port); u = new UdpClient(); u.Connect(to); }
            timer = new System.Threading.Timer(delegate { Send(); }, null, 0, 16);
        }
        void Send()
        {
            if (closed || !System.Threading.Monitor.TryEnter(gate)) return;
            try
            {
                var d = Drive.At((DateTime.UtcNow - start).TotalSeconds); double t = (DateTime.UtcNow - start).TotalSeconds; if (t > Long) return;
                if (kind != "gt7")
                {
                    // Nobody has the port on this PC: Windows says so at the next look.
                    try { while (u.Client.Poll(0, SelectMode.SelectRead)) { var f = new IPEndPoint(IPAddress.Any, 0); u.Receive(ref f); } var b = kind == "dirt" ? Dirt(d, t) : Gauge(d, t); u.Send(b, b.Length); if (lost > 0) lost--; sent++; } catch (SocketException) { lost = 40; } return;
                }
                while (u.Available > 0) { var from = new IPEndPoint(IPAddress.Any, 0); var b = u.Receive(ref from); if (b.Length == 0) continue; asker = new IPEndPoint(from.Address, 33740); size = b[0] == 'B' ? 316 : b[0] == '~' ? 344 : 296; beat = DateTime.UtcNow; }
                if (asker != null && (DateTime.UtcNow - beat).TotalSeconds < 30) { var p = Gt7(d, size, ++id, (uint)(id * 2654435761u)); u.Send(p, p.Length, asker); }
            }
            catch { }
            finally { System.Threading.Monitor.Exit(gate); }
        }
        public void Close() { closed = true; timer.Dispose(); lock (gate) try { u.Close(); } catch { } }

        static void F(byte[] b, int at, double v) { BitConverter.GetBytes((float)v).CopyTo(b, at); }
        static void I(byte[] b, int at, uint v) { BitConverter.GetBytes(v).CopyTo(b, at); }
        static void H(byte[] b, int at, int v) { b[at] = (byte)v; b[at + 1] = (byte)(v >> 8); }
        public static byte[] Dirt(Drive d, double t)
        {
            var b = new byte[264]; Action<int, double> f = delegate (int i, double v) { F(b, 4 * i, v); }; f(0, t); f(1, t % 60); f(2, d.Way); f(3, d.Way); f(7, d.Speed); f(10, d.Speed); f(11, 1); f(16, 1); for (int i = 25; i < 29; i++) f(i, d.Speed);
            f(29, d.Gas); f(30, d.Steer); f(31, d.Brake); f(33, d.Gear); f(34, d.Lat); f(35, d.Lon); f(37, d.Rpm / 10); f(38, 1); f(39, 3); f(45, 40); f(46, 60); f(60, 5); f(63, Drive.Red / 10); f(65, 5); return b;
        }
        public static byte[] Gauge(Drive d, double t)
        {
            var b = new byte[92]; I(b, 0, (uint)(t * 1000)); b[4] = (byte)'G'; b[5] = (byte)'T'; b[6] = (byte)'5'; b[9] = 0xC0; b[10] = (byte)(d.Gear + 1); F(b, 12, d.Speed); F(b, 16, d.Rpm); F(b, 28, 0.66); F(b, 32, 4); I(b, 40, 5); I(b, 44, d.Rpm > Drive.Red * 0.93 ? 1u : 0u); F(b, 48, d.Gas); F(b, 52, d.Brake); return b;
        }
        public static byte[] Gt7(Drive d, int size, uint id, uint seed)
        {
            var b = new byte[size]; I(b, 0, 0x47375330); F(b, 0x18, d.Speed); F(b, 0x3C, d.Rpm); F(b, 0x44, 66); F(b, 0x48, 100); F(b, 0x4C, d.Speed); F(b, 0x50, 1); F(b, 0x54, 4); I(b, 0x70, id); H(b, 0x74, 1); H(b, 0x76, 5); I(b, 0x78, uint.MaxValue); I(b, 0x7C, uint.MaxValue); H(b, 0x84, -1); H(b, 0x86, -1); H(b, 0x88, 7000); H(b, 0x8A, 7000);
            H(b, 0x8E, 1 | 8 | (d.Rpm > 7000 ? 32 : 0)); b[0x90] = (byte)(d.Gear | 15 << 4); b[0x91] = (byte)(d.Gas * 255); b[0x92] = (byte)(d.Brake * 255); for (int i = 0; i < 4; i++) { F(b, 0xA4 + 4 * i, d.Speed / -0.33); F(b, 0xB4 + 4 * i, 0.33); F(b, 0xC4 + 4 * i, 0.25); }
            if (size >= 344) { b[0x13C] = b[0x91]; b[0x13D] = b[0x92]; }
            Seal(b, seed); return b;
        }
        static uint Turn(uint v, int n) { return v << n | v >> 32 - n; }
        // Salsa20, as the packet is encrypted (gt5_gt7.h, seal).
        static void Seal(byte[] p, uint seed)
        {
            var key = System.Text.Encoding.ASCII.GetBytes("Simulator Interface Packet GT7 v"); var a = new uint[16]; var c = System.Text.Encoding.ASCII.GetBytes("expand 32-byte k"); for (int i = 0; i < 4; i++) { a[5 * i] = BitConverter.ToUInt32(c, 4 * i); a[1 + i] = BitConverter.ToUInt32(key, 4 * i); a[11 + i] = BitConverter.ToUInt32(key, 16 + 4 * i); }
            a[6] = seed ^ (p.Length == 316 ? 0xDEADBEEFu : p.Length == 344 ? 0x55FABB4Fu : 0xDEADBEAFu); a[7] = seed; var x = new uint[16];
            Action<int, int, int, int> q = delegate (int i, int j, int k, int l) { x[j] ^= Turn(x[i] + x[l], 7); x[k] ^= Turn(x[j] + x[i], 9); x[l] ^= Turn(x[k] + x[j], 13); x[i] ^= Turn(x[l] + x[k], 18); };
            for (int at = 0; at < p.Length; at += 64) { a[8] = (uint)(at / 64); a.CopyTo(x, 0); for (int r = 0; r < 10; r++) { q(0, 4, 8, 12); q(5, 9, 13, 1); q(10, 14, 2, 6); q(15, 3, 7, 11); q(0, 1, 2, 3); q(5, 6, 7, 4); q(10, 11, 8, 9); q(15, 12, 13, 14); } for (int i = 0; i < 64 && at + i < p.Length; i++) p[at + i] ^= (byte)(x[i / 4] + a[i / 4] >> 8 * (i % 4)); }
            I(p, 0x40, seed);
        }
    }
    class DashStage : Moving
    {
        string says = ""; public string Says { set { if (says != value) { says = value; InvalidateVisual(); } } }
        public DashStage() { At = 6.4; Now = At; }
        protected override void Draw(DrawingContext dc, double t)
        {
            var d = Drive.At(t); dc.DrawRectangle(Ink(0x0C0D10, 1), null, new Rect(0, 0, 960, 540)); double full = d.Rpm / Drive.Red;
            for (int i = 0; i < 15; i++) { bool on = full > 0.55 + 0.03 * i; int c = i < 6 ? 0x46C06A : i < 11 ? 0xE9B53A : 0xE2453A; dc.DrawEllipse(on ? Ink(c, 1) : Ink(0x24272D, 1), null, new Point(116 + 52 * i, 62), 17, 17); }
            for (int i = 0; i < 60; i++) { bool on = i / 60.0 < full; dc.DrawRectangle(on ? Ink(i > 55 ? 0xE2453A : 0xF1EFE8, 1) : Ink(0x24272D, 1), null, new Rect(90 + 13 * i, 112, 10, 34)); }
            Say(dc, d.Gear.ToString(CultureInfo.InvariantCulture), 250, Ink(0xF1EFE8, 1), 480, 146, 0.5, true); Say(dc, Math.Round(d.Speed * 3.6).ToString(CultureInfo.InvariantCulture), 104, Ink(0xF1EFE8, 1), 330, 214, 1, true); Say(dc, "km/h", 26, Ink(0x9B9DA3, 1), 330, 334, 1, false); Say(dc, Math.Round(d.Rpm / 10) * 10 + "", 60, Ink(0xF1EFE8, 1), 630, 200, 0, true); Say(dc, "rpm", 26, Ink(0x9B9DA3, 1), 632, 270, 0, false);
            dc.DrawRectangle(Ink(0x24272D, 1), null, new Rect(90, 424, 300, 20)); dc.DrawRectangle(Ink(0x46C06A, 1), null, new Rect(90, 424, 300 * d.Gas, 20)); dc.DrawRectangle(Ink(0x24272D, 1), null, new Rect(90, 456, 300, 20)); dc.DrawRectangle(Ink(0xE2453A, 1), null, new Rect(90, 456, 300 * d.Brake, 20));
            var m = new Point(800, 398); foreach (double r in new[] { 34.0, 68.0 }) dc.DrawEllipse(null, new Pen(Ink(0x3A3E46, 1), 2), m, r, r); dc.DrawLine(new Pen(Ink(0x3A3E46, 1), 2), new Point(732, 398), new Point(868, 398)); dc.DrawLine(new Pen(Ink(0x3A3E46, 1), 2), new Point(800, 330), new Point(800, 466)); dc.DrawEllipse(Ink(0xE9B53A, 1), null, new Point(800 - 45 * Math.Max(-1.4, Math.Min(1.4, d.Lat)), 398 + 45 * Math.Max(-1.4, Math.Min(1.4, d.Lon))), 11, 11);
            if (says != "") { var f = Words(says, 25, Ui.Text, true, 0); double w = f.WidthIncludingTrailingWhitespace + 40; dc.DrawRoundedRectangle(Ink(0x2A2D33, 1), null, new Rect(480 - w / 2, 488, w, 42), 8, 8); dc.DrawText(f, new Point(500 - w / 2, 509 - f.Height / 2)); }
        }
    }

    // ---- rain on any track: a dry sky, and drops on the glass ----
    class LiveRain : LiveView
    {
        static readonly string[] All = { "", "changing", "rain" }; readonly List<Tile> tiles = new List<Tile>(); readonly RainStage stage = new RainStage();
        protected override void Build()
        {
            var side = new WrapPanel { Margin = new Thickness(0, 0, -5, 0), ItemWidth = Each(2) }; double w = side.ItemWidth - 9; foreach (string v in All) { string at = v; double much = v == "" ? 0 : v == "rain" ? 1 : 0.4; var pic = LiveMore.Render(480, 270, delegate (DrawingContext dc) { dc.PushTransform(new ScaleTransform(0.5, 0.5)); RainStage.Paint(dc, 3.1, much, 1.9); dc.Pop(); }); var t = new Tile(ValueName("GT5_RAIN", v), w, Math.Round(w * 0.5625), new ImageBrush(pic) { Stretch = Stretch.UniformToFill }, delegate { Set("GT5_RAIN", at); }) { Near = delegate (bool on) { Peek("GT5_RAIN", at, on); } }; tiles.Add(t); side.Children.Add(t); }
            Put(stage, side);
        }
        public override void Fresh() { for (int i = 0; i < All.Length; i++) tiles[i].On1 = Set1("GT5_RAIN") == All[i]; stage.Kind = Now("GT5_RAIN"); stage.InvalidateVisual(); }
    }
    class RainStage : Moving
    {
        public string Kind = "";
        public RainStage() { At = 3.1; Now = At; }
        protected override void Draw(DrawingContext dc, double t) { Paint(dc, t, Kind == "rain" ? 1 : Kind == "changing" ? Ui.Still ? 0.4 : Soft(0.5 - 1.1 * Math.Cos(t * 0.5)) : 0, 1); }
        // Each drop comes, runs down a little and goes; what is behind it stands in it upside down.
        public static void Paint(DrawingContext dc, double t, double much, double big)
        {
            dc.DrawImage(Scene.Of(""), new Rect(0, 0, 960, 540)); int n = (int)(150 * much / big);
            for (int i = 0; i < n; i++)
            {
                double life = 3 + i % 5, p = t / life + i * 0.618, round = Math.Floor(p), u = p - round; var r = new Random(i * 7919 + (int)round * 104729); double x = r.NextDouble() * 960, y = r.NextDouble() * 560 - 20, z = (4 + 13 * Math.Pow(r.NextDouble(), 2.2)) * big, a = Math.Min(1, u * 12) * Math.Min(1, (1 - u) * 5), run = z > 10 * big ? 70 * u * u : 0; y += run;
                var g = new LinearGradientBrush(Color.FromArgb((byte)(200 * a), 0x54, 0x5E, 0x58), Color.FromArgb((byte)(215 * a), 0xC4, 0xDD, 0xEC), 90); g.Freeze(); if (run > 4) dc.DrawRectangle(new LinearGradientBrush(Color.FromArgb(0, 210, 224, 232), Color.FromArgb((byte)(80 * a), 210, 224, 232), 90), null, new Rect(x - z * 0.4, y - run, z * 0.8, run));
                dc.DrawEllipse(g, new Pen(Ink(0x1C2228, 0.4 * a), 0.8 * big), new Point(x, y), z, z * 1.2); dc.DrawEllipse(Ink(0xFFFFFF, 0.9 * a), null, new Point(x - z * 0.32, y - z * 0.5), z * 0.2, z * 0.16);
            }
        }
    }

    // ---- stronger bumps: what the hands feel, along a piece of road ----
    class LiveBumps : LiveView
    {
        static readonly string[] All = { "", "150", "200", "300" }; readonly List<Tile> tiles = new List<Tile>(); readonly BumpStage stage = new BumpStage();
        protected override void Build()
        {
            var side = new WrapPanel { Margin = new Thickness(0, 0, -5, 0), ItemWidth = Each(2) }; double w = side.ItemWidth - 9;
            foreach (string v in All) { string at = v; double k = BumpStage.Of(v); var pic = LiveMore.Render(240, 135, delegate (DrawingContext dc) { dc.DrawRectangle(Moving.Ink(0x14171C, 1), null, new Rect(0, 0, 240, 135)); dc.PushTransform(new ScaleTransform(0.42, 0.42)); BumpStage.Trace(dc, 5.0, k, 0, 571, 160, 0xF1EFE8, 5); dc.Pop(); }); var t = new Tile(ValueName("GT5_BUMPS", v == "" ? "100" : v), w, Math.Round(w * 0.5625), new ImageBrush(pic) { Stretch = Stretch.UniformToFill }, delegate { Set("GT5_BUMPS", at); }) { Near = delegate (bool on) { Peek("GT5_BUMPS", at, on); } }; tiles.Add(t); side.Children.Add(t); }
            Put(stage, side);
        }
        public override void Fresh() { string s = Set1("GT5_BUMPS"); if (s == "100") s = ""; for (int i = 0; i < All.Length; i++) tiles[i].On1 = s == All[i]; stage.Strength = BumpStage.Of(Now("GT5_BUMPS")); stage.InvalidateVisual(); }
    }
    class BumpStage : Moving
    {
        public double Strength = 1;
        public BumpStage() { At = 5.0; Now = At; }
        public static double Of(string v) { double d; return double.TryParse(v, NumberStyles.Float, CultureInfo.InvariantCulture, out d) && d >= 100 ? Math.Min(3, d / 100) : 1; }
        // Every six seconds: a kerb, a gear change, a hit. How much of each there is at the time t, 0..1.
        static double Kerb(double t) { t = (t % 6 + 6) % 6; return t > 0.6 && t < 1.9 ? 0.75 + 0.25 * Math.Sin(t * 31) : 0; }
        static double Shift(double t) { t = (t % 6 + 6) % 6; return t > 3 ? Math.Exp(-(t - 3) / 0.12) : 0; }
        static double Hit(double t) { t = (t % 6 + 6) % 6; return t > 4.5 ? Math.Exp(-(t - 4.5) / 0.22) : 0; }
        // As gt5_bumps.h adds it; what the game sends itself below that.
        static double Feel(double t, double k) { return Math.Min(1, 0.10 + 0.22 * Kerb(t) + 0.10 * Shift(t) + 0.30 * Hit(t) + (k - 1) * (0.35 * Kerb(t) + 0.30 * Shift(t) + 0.45 * Hit(t)) * 0.75); }
        public static void Trace(DrawingContext dc, double t, double k, double x0, double x1, double mid, int ink, double thick)
        {
            var g = new StreamGeometry(); using (var c = g.Open()) for (double x = x0; x <= x1; x += 3) { double s = t - (x1 - x) / 190, y = mid - 118 * Feel(s, k) * Math.Sin(s * 83) * (0.8 + 0.2 * Math.Sin(s * 29)); if (x == x0) c.BeginFigure(new Point(x, y), false, false); else c.LineTo(new Point(x, y), true, true); }
            g.Freeze(); var p = new Pen(Ink(ink, 1), thick) { LineJoin = PenLineJoin.Round }; p.Freeze(); dc.DrawGeometry(null, p, g);
        }
        protected override void Draw(DrawingContext dc, double t)
        {
            dc.DrawRectangle(Ink(0x14171C, 1), null, new Rect(0, 0, 960, 540)); double f = Feel(t, Strength), sx = 13 * f * f * Math.Sin(t * 97), sy = 9 * f * f * Math.Sin(t * 121);
            dc.PushTransform(new TranslateTransform(480 + sx, 136 + sy)); var body = new LinearGradientBrush(Ui.Rgb(0x4A4E57), Ui.Rgb(0x2A2D33), 90); body.Freeze();
            dc.DrawGeometry(body, null, Geometry.Parse("M-112,-74 C-60,-86 60,-86 112,-74 C150,-66 178,40 170,84 C164,112 128,112 108,78 C96,56 80,46 56,46 L-56,46 C-80,46 -96,56 -108,78 C-128,112 -164,112 -170,84 C-178,40 -150,-66 -112,-74 Z"));
            foreach (int s in new[] { -1, 1 }) { dc.DrawEllipse(Ink(0x1A1C20, 1), new Pen(Ink(0x5D626C, 1), 3), new Point(s * 52, 24), 27, 27); dc.DrawEllipse(Ink(0x33373E, 1), null, new Point(s * 52, 24), 17, 17); }
            dc.DrawRoundedRectangle(Ink(0x1A1C20, 1), null, new Rect(-124, -34, 48, 16), 3, 3); dc.DrawRoundedRectangle(Ink(0x1A1C20, 1), null, new Rect(-108, -50, 16, 48), 3, 3); foreach (var q in new[] { new Point(100, -50), new Point(100, -2), new Point(76, -26), new Point(124, -26) }) dc.DrawEllipse(Ink(0x1A1C20, 1), null, q, 10, 10); dc.Pop();
            Trace(dc, t, Strength, 40, 920, 372, 0xD9352B, 4); if (Strength > 1) Trace(dc, t, 1, 40, 920, 372, 0x8A8E97, 3);
            // The names go along with what they stand for.
            for (int i = 0; i < 3; i++) { double at = i == 0 ? 1.25 : i == 1 ? 3 : 4.6; string s = T.Get(i == 0 ? "li.b.kerb" : i == 1 ? "li.b.gear" : "li.b.hit"); for (double n = Math.Floor(t / 6) - 1; n <= t / 6; n++) { double x = 920 - (t - (n * 6 + at)) * 190; if (x > 90 && x < 880) Say(dc, s, 25, Ink(0xC9CBD0, Unit((x - 90) / 60) * Unit((880 - x) / 30)), x, 492, 0.5, false); } }
        }
    }

    // ---- the autopilot: the car keeps to the road by itself, and the key for it ----
    class LiveAuto : LiveView
    {
        readonly AutoStage stage = new AutoStage(); readonly StackPanel side = new StackPanel(); string drawn = null;
        string Key { get { string v = Set1("GT5_AUTOPILOT_KEY"); if (v == "" || v == "0" || v.Equals("none", StringComparison.OrdinalIgnoreCase)) return ""; string c = KeyBinds.Canon(v); return c == null ? "" : KeyBinds.Pretty(c); } }
        protected override void Build() { Put(stage, side); }
        public override void Fresh()
        {
            string k = Key; stage.Key = k; stage.InvalidateVisual(); if (k == drawn) return; drawn = k; side.Children.Clear(); var h = Ui.Label(T.Get("li.a.key"), 12.5, Ui.Dim); h.Margin = new Thickness(2, 0, 0, 7); side.Children.Add(h);
            if (k != "") { var c = LiveMore.Keys(k.Replace(' ', '_')); c.HorizontalAlignment = HorizontalAlignment.Left; c.Margin = new Thickness(1, 0, 0, 12); side.Children.Add(c); }
            side.Children.Add(new Btn(T.Get(k == "" ? "li.a.pick" : "b.change"), k == "" ? Look2.Main : Look2.Plain, delegate { var p = KeysPart.Open(A); p.Side.Open("own"); }) { Height = 40, HorizontalAlignment = HorizontalAlignment.Stretch });
        }
    }
    class AutoStage : Moving
    {
        public string Key = ""; BitmapSource road;
        public AutoStage() { At = 2.0; Now = At; }
        protected override void Draw(DrawingContext dc, double t)
        {
            if (road == null) road = Scene.Of("road"); double turn = Math.Sin(t * 0.9), lane = 26 * Math.Sin(t * 0.55); dc.PushTransform(new TranslateTransform(-lane * 0.35, 0)); dc.DrawImage(road, new Rect(-30, -17, 1020, 574)); dc.Pop();
            dc.PushTransform(new RotateTransform(0.7 * turn, 470 + lane, 470)); Scene.Car(dc, 470 + lane, 470, 2.05, 0xE9E7E1, false, 1); dc.Pop();
            // its hands-off wheel
            dc.DrawRoundedRectangle(Ink(0x080A0E, 0.6), null, new Rect(780, 356, 150, 150), 12, 12); dc.PushTransform(new RotateTransform(34 * turn, 855, 431)); dc.DrawEllipse(null, new Pen(Ink(0xF1EFE8, 1), 11), new Point(855, 431), 52, 52); foreach (var q in new[] { new Point(803, 431), new Point(907, 431), new Point(855, 483) }) dc.DrawLine(new Pen(Ink(0xF1EFE8, 1), 10), new Point(855, 431), q); dc.DrawEllipse(Ink(0xF1EFE8, 1), null, new Point(855, 431), 14, 14); dc.Pop();
            string s = T.Get("li.a.on") + (Key == "" ? "" : "  \u00B7  " + Key); var f = Words(s, 24, Ink(0xF1EFE8, 1), false, 0); double w = f.WidthIncludingTrailingWhitespace + 36; dc.DrawRoundedRectangle(Ink(0x080A0E, 0.72), null, new Rect(480 - w / 2, 0, w, 42), 6, 6); dc.DrawText(f, new Point(498 - w / 2, 20 - f.Height / 2));
        }
    }
}
