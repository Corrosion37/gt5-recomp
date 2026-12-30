// GT5 Course Maker: a controller, and moving from control to control with it or with the arrow keys.
using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Threading;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Media;

namespace Gt5CourseMaker
{
    interface ITap { void Tap(); }                     // whatever does something when it is pressed

    // The controls of a page, and which of them comes next in a direction.
    static class Stops
    {
        public static List<FrameworkElement> Of(FrameworkElement root) { var l = new List<FrameworkElement>(); Look(root, l); return l; }
        static void Look(DependencyObject e, List<FrameworkElement> l)
        {
            var u = e as UIElement; if (u != null && (u.Visibility != Visibility.Visible || !u.IsEnabled || !u.IsHitTestVisible)) return; var f = e as FrameworkElement; var m = f as MapView;
            if (f != null && f.Focusable && f.ActualWidth > 0 && (f is ITap || f is Slide || f is Stage || m != null && !m.Mini)) { l.Add(f); return; }
            int n = VisualTreeHelper.GetChildrenCount(e); for (int i = 0; i < n; i++) Look(VisualTreeHelper.GetChild(e, i), l);
        }
        // Where to begin: the button that matters, else the first that isn't the small one in the corner.
        public static FrameworkElement First(FrameworkElement root)
        {
            var l = Of(root); foreach (var f in l) if (f is MapView) return f; foreach (var f in l) { var b = f as Btn; if (b != null && b.Main) return f; } foreach (var f in l) { var b = f as Btn; if (b == null || !b.Plain) return f; } return l.Count > 0 ? l[0] : null;
        }
        static Rect Place(FrameworkElement f, FrameworkElement root) { return f.TransformToAncestor(root).TransformBounds(new Rect(0, 0, f.ActualWidth, f.ActualHeight)); }
        public static FrameworkElement Next(FrameworkElement root, FrameworkElement from, int dx, int dy)
        {
            var a = Place(from, root); double ax = a.X + a.Width / 2, ay = a.Y + a.Height / 2, best = double.MaxValue; FrameworkElement to = null;
            foreach (var f in Of(root))
            {
                if (f == from) continue; var b = Place(f, root); double bx = b.X + b.Width / 2, by = b.Y + b.Height / 2, on, side;
                // from edge to edge along the way; sideways only what the two don't share
                if (dx != 0) { if ((bx - ax) * dx <= 1) continue; on = dx > 0 ? b.Left - a.Right : a.Left - b.Right; side = Math.Max(0, Math.Max(b.Top - a.Bottom, a.Top - b.Bottom)) * 3 + Math.Abs(by - ay) * 0.12; }
                else { if ((by - ay) * dy >= -1) continue; on = dy < 0 ? b.Top - a.Bottom : a.Top - b.Bottom; side = Math.Max(0, Math.Max(b.Left - a.Right, a.Left - b.Right)) * 3 + Math.Abs(bx - ax) * 0.12; }
                double c = Math.Max(0, on) + side + (on < -4 ? 40 : 0); if (c < best) { best = c; to = f; }
            }
            return to;
        }
    }

    // What a controller says. Sticks -1..1, up and right are more; triggers 0..1.
    struct PadState
    {
        public const int A = 1, B = 2, X = 4, Y = 8, L = 16, R = 32, View = 64, Menu = 128, Up = 256, Down = 512, Left = 1024, Right = 2048, R3 = 4096;
        public bool On; public double LX, LY, RX, RY, Zoom; public int Keys;
    }

    // Reads the first controller: XInput (Xbox and all that act like one), else a PlayStation one as Windows' joystick.
    class PadReader
    {
        [StructLayout(LayoutKind.Sequential)] struct XState { public uint Packet; public ushort Buttons; public byte LT, RT; public short LX, LY, RX, RY; }
        [DllImport("xinput1_4.dll", EntryPoint = "XInputGetState")] static extern int Get14(int i, out XState s);
        [DllImport("xinput9_1_0.dll", EntryPoint = "XInputGetState")] static extern int Get91(int i, out XState s);
        [StructLayout(LayoutKind.Sequential)] struct JoyInfo { public int Size, Flags, X, Y, Z, R, U, V, Buttons, Number, Pov, R1, R2; }
        [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)] struct JoyCaps { public ushort Maker, Product; [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 32)] public string Name; [MarshalAs(UnmanagedType.ByValArray, SizeConst = 19)] public int[] N; [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 32)] public string Key; [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 260)] public string Oem; }
        [DllImport("winmm.dll")] static extern int joyGetPosEx(int i, ref JoyInfo s);
        [DllImport("winmm.dll", CharSet = CharSet.Unicode, EntryPoint = "joyGetDevCapsW")] static extern int joyGetDevCaps(IntPtr i, ref JoyCaps c, int size);
        [DllImport("winmm.dll")] static extern int joyGetNumDevs();

        readonly object gate = new object(); PadState now; volatile bool stop; public volatile bool Awake; int at = -1, joy = -1; bool old;
        public PadState Now { get { lock (gate) return now; } }
        public void Start() { new Thread(Go) { IsBackground = true, Name = "controller" }.Start(); }
        public void Stop() { stop = true; }
        void Go()
        {
            DateTime looked = DateTime.MinValue; while (!stop)
            {
                if (!Awake) { Thread.Sleep(120); continue; } PadState s = new PadState(); bool ok = false;
                try
                {
                    if (at >= 0) { ok = Xbox(at, out s); if (!ok) at = -1; } else if (joy >= 0) { ok = Sony(joy, out s); if (!ok) joy = -1; }
                    // asking for controllers that aren't there takes time: only now and then
                    if (at < 0 && (DateTime.UtcNow - looked).TotalSeconds > 2) { looked = DateTime.UtcNow; for (int i = 0; i < 4 && at < 0; i++) if (Xbox(i, out s)) { at = i; joy = -1; ok = true; } if (at < 0 && joy < 0) for (int i = 0, n = Math.Min(16, joyGetNumDevs()); i < n; i++) { var c = new JoyCaps(); if (joyGetDevCaps(new IntPtr(i), ref c, Marshal.SizeOf(typeof(JoyCaps))) == 0 && c.Maker == 0x54C && Sony(i, out s)) { joy = i; ok = true; break; } } }
                }
                catch { return; }                      // no such part in this Windows
                s.On = ok; lock (gate) now = s; Thread.Sleep(ok ? 8 : 100);
            }
        }
        bool Xbox(int i, out PadState s)
        {
            s = new PadState(); XState x; int r; if (!old) { try { r = Get14(i, out x); } catch (DllNotFoundException) { old = true; r = Get91(i, out x); } } else r = Get91(i, out x); if (r != 0) return false;
            int[] from = { 0x1000, 0x2000, 0x4000, 0x8000, 0x100, 0x200, 0x20, 0x10, 1, 2, 4, 8, 0x80 }; for (int k = 0; k < from.Length; k++) if ((x.Buttons & from[k]) != 0) s.Keys |= 1 << k;
            Stick(x.LX / 32767.0, x.LY / 32767.0, out s.LX, out s.LY); Stick(x.RX / 32767.0, x.RY / 32767.0, out s.RX, out s.RY); s.Zoom = (Math.Max(0, x.RT - 20) - Math.Max(0, x.LT - 20)) / 235.0; return true;
        }
        static bool Sony(int i, out PadState s)
        {
            s = new PadState(); var j = new JoyInfo { Size = 52, Flags = 0xFF }; if (joyGetPosEx(i, ref j) != 0) return false; Stick(j.X / 32767.5 - 1, 1 - j.Y / 32767.5, out s.LX, out s.LY); Stick(j.Z / 32767.5 - 1, 1 - j.R / 32767.5, out s.RX, out s.RY);
            int[] bit = { 1, 2, 0, 3, 4, 5, 8, 9, -1, -1, -1, -1, 11 }; for (int k = 0; k < bit.Length; k++) if (bit[k] >= 0 && (j.Buttons & 1 << bit[k]) != 0) s.Keys |= 1 << k; s.Zoom = ((j.Buttons & 128) != 0 ? 1 : 0) - ((j.Buttons & 64) != 0 ? 1 : 0);
            if (j.Pov >= 0 && j.Pov < 36000) { double a = j.Pov / 100.0; if (a > 292 || a < 68) s.Keys |= PadState.Up; if (a > 22 && a < 158) s.Keys |= PadState.Right; if (a > 112 && a < 248) s.Keys |= PadState.Down; if (a > 202 && a < 338) s.Keys |= PadState.Left; } return true;
        }
        // Nothing near the middle, gentle after it.
        internal static void Stick(double x, double y, out double ox, out double oy) { double l = Math.Sqrt(x * x + y * y); if (l < 0.22) { ox = oy = 0; return; } double k = Math.Min(1, (l - 0.22) / 0.74); k = k * k / l; ox = x * k; oy = y * k; }
    }

    // What the controller does on the page that is shown.
    class Pilot
    {
        readonly Shell sh; PadState was; bool seen; int dirX, dirY; double wait;
        public Pilot(Shell s) { sh = s; }
        public void Rest() { seen = false; }
        public void Step(PadState s, double dt)
        {
            if (!s.On) { seen = false; return; } if (!seen) { seen = true; was = s; return; } int hit = s.Keys & ~was.Keys; was = s; bool page = !sh.Editing || sh.Asking || sh.Listed; var ed = sh.Ed;
            // the cross repeats while it is held; outside the editor the left stick is a cross as well
            int x = ((s.Keys & PadState.Right) != 0 ? 1 : 0) - ((s.Keys & PadState.Left) != 0 ? 1 : 0), y = ((s.Keys & PadState.Up) != 0 ? 1 : 0) - ((s.Keys & PadState.Down) != 0 ? 1 : 0); if (page && x == 0 && y == 0) { if (Math.Abs(s.LX) > 0.3 && Math.Abs(s.LX) > Math.Abs(s.LY)) x = Math.Sign(s.LX); else if (Math.Abs(s.LY) > 0.3) y = Math.Sign(s.LY); }
            bool go = false; if (x == 0 && y == 0) wait = 0; else if (x != dirX || y != dirY) { go = true; wait = 0.38; } else { wait -= dt; if (wait <= 0) { go = true; wait = page || !ed.Placed ? 0.12 : 0.05; } } dirX = x; dirY = y; if (hit != 0 || go) Btn.Keys = true;
            if (page) { if (go && !sh.Slid(x)) sh.Step(x, y); if ((hit & PadState.A) != 0) sh.Tap(); if ((hit & PadState.B) != 0) sh.Back(); return; }

            var v = ed.View; if (v.Riding) { v.Look(s.RX, s.RY); if ((hit & (PadState.A | PadState.Menu)) != 0) v.Hold2(); if ((hit & (PadState.B | PadState.Y)) != 0) v.StopRide(); return; }
            if (sh.D.Has && ed.Shown > 0) v.Stick(s.LX, s.LY, s.RX, s.RY, s.Zoom, dt); else ed.Map.Stick(s.LX, s.LY, s.Zoom, dt);
            if (go) { if (ed.Placed) ed.Nudge(x, y); else if (!sh.Slid(x)) sh.Step(x, y); }
            if ((hit & PadState.B) != 0) { sh.Back(); return; } if ((hit & PadState.X) != 0) sh.D.Undo(); if ((hit & PadState.R3) != 0) sh.D.Redo(); if ((hit & PadState.A) != 0 && !ed.PutDown()) sh.Tap(); if (!sh.D.Has) return;
            if ((hit & PadState.L) != 0) ed.Along(-1); if ((hit & PadState.R) != 0) ed.Along(1); if ((hit & PadState.Y) != 0) v.Ride(); if ((hit & PadState.View) != 0) ed.Show((ed.Shown + 1) % 3); if ((hit & PadState.Menu) != 0) sh.Live.Press();
        }
    }
}
