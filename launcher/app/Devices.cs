// What is plugged in to play with (Windows' list of game controllers and Raw Input), and the pad that steers the launcher itself.
using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Text;
using System.Text.RegularExpressions;

namespace Gt5Launcher
{
    class Devices
    {
        [StructLayout(LayoutKind.Sequential)] struct RawDev { public IntPtr Handle; public uint Type; }
        [StructLayout(LayoutKind.Sequential)] struct RawInfo { public uint Size, Type, Vid, Pid, Version; public ushort Page, Usage; public uint a, b; }
        [DllImport("user32.dll")] static extern uint GetRawInputDeviceList([In, Out] RawDev[] list, ref uint n, uint size);
        [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern uint GetRawInputDeviceInfo(IntPtr dev, uint cmd, StringBuilder name, ref uint n);
        [DllImport("user32.dll", EntryPoint = "GetRawInputDeviceInfoW")] static extern uint GetInfo(IntPtr dev, uint cmd, ref RawInfo i, ref uint n);
        [DllImport("kernel32.dll", CharSet = CharSet.Unicode)] static extern IntPtr CreateFile(string name, uint access, uint share, IntPtr sec, uint how, uint flags, IntPtr like);
        [DllImport("kernel32.dll")] static extern bool CloseHandle(IntPtr h);
        [DllImport("hid.dll", CharSet = CharSet.Unicode)] static extern bool HidD_GetProductString(IntPtr h, StringBuilder s, int bytes);

        class Dev { public string Path = ""; public uint Vid, Pid; public bool Stick; }        // Stick: Windows' "joystick", as wheels, pedals and shifters say of themselves

        // The makers of steering wheels: Logitech (its wheels' numbers), Thrustmaster, Fanatec, Moza, Simucube, Simagic, Cammus, Asetek.
        static readonly Regex WheelIds = new Regex(@"VID_(046D&PID_(C24F|C262|C266|C267|C268|C26E|C26D|C272|C29A|C29B|C294|C295|C298|C299)|044F&PID_B6[0-9A-F]{2}|0EB7|346E|16D0&PID_0D5[A-F0-9]|16D0&PID_0D61|0483&PID_0522|3416|2433)", RegexOptions.IgnoreCase);
        static readonly string[][] Known =
        {
            new[] { "046D:C24F", "Logitech G29" }, new[] { "046D:C262", "Logitech G920" }, new[] { "046D:C266", "Logitech G923" }, new[] { "046D:C267", "Logitech G923" },
            new[] { "046D:C26D", "Logitech G923" }, new[] { "046D:C26E", "Logitech G923" }, new[] { "046D:C268", "Logitech G PRO" }, new[] { "046D:C272", "Logitech G PRO" },
            new[] { "046D:C29A", "Logitech Driving Force GT" }, new[] { "046D:C29B", "Logitech G27" }, new[] { "046D:C299", "Logitech G25" }, new[] { "046D:C298", "Logitech Driving Force Pro" }, new[] { "046D:C294", "Logitech Driving Force" },
            new[] { "054C:0CE6", "DualSense" }, new[] { "054C:0DF2", "DualSense Edge" }, new[] { "054C:05C4", "DualShock 4" }, new[] { "054C:09CC", "DualShock 4" }, new[] { "054C:0268", "DualShock 3" },
            new[] { "057E:2009", "Switch Pro" }, new[] { "28DE:1205", "Steam Deck" }, new[] { "28DE:1142", "Steam Controller" },
        };

        List<Dev> List()
        {
            var l = new List<Dev>();
            try
            {
                uint n = 0, size = (uint)Marshal.SizeOf(typeof(RawDev));
                GetRawInputDeviceList(null, ref n, size);
                if (n == 0) return l;
                var d = new RawDev[n];
                if (GetRawInputDeviceList(d, ref n, size) == unchecked((uint)-1)) return l;
                for (int i = 0; i < d.Length && i < n; i++)
                {
                    if (d[i].Type != 2) continue;   // HID
                    var info = new RawInfo(); info.Size = (uint)Marshal.SizeOf(typeof(RawInfo)); uint len = info.Size;
                    if (GetInfo(d[i].Handle, 0x2000000b, ref info, ref len) == unchecked((uint)-1) || info.Page != 1 || (info.Usage != 4 && info.Usage != 5)) continue;
                    len = 512; var sb = new StringBuilder(512);
                    if (GetRawInputDeviceInfo(d[i].Handle, 0x20000007, sb, ref len) != unchecked((uint)-1)) l.Add(new Dev { Path = sb.ToString(), Vid = info.Vid, Pid = info.Pid, Stick = info.Usage == 4 });
                }
            }
            catch { }
            return l;
        }
        static bool IsWheel(Dev d) { return WheelIds.IsMatch(string.Format("VID_{0:X4}&PID_{1:X4}", d.Vid, d.Pid)) || d.Stick; }
        static string NameOf(Dev d)
        {
            string id = string.Format("{0:X4}:{1:X4}", d.Vid, d.Pid);
            foreach (var k in Known) if (k[0] == id) return k[1];
            if (d.Path.IndexOf("IG_", StringComparison.OrdinalIgnoreCase) >= 0) return "Xbox";
            string s = "";
            try
            {
                IntPtr h = CreateFile(d.Path, 0, 3, IntPtr.Zero, 3, 0, IntPtr.Zero);
                if (h != new IntPtr(-1)) { var b = new StringBuilder(128); if (HidD_GetProductString(h, b, 254)) s = b.ToString().Trim(); CloseHandle(h); }
            }
            catch { }
            return s != "" ? s : IsWheel(d) ? (d.Vid == 0x44F ? "Thrustmaster" : d.Vid == 0xEB7 ? "Fanatec" : d.Vid == 0x346E ? "Moza" : id) : id;
        }

        string wheel = "", pad = ""; bool sony; int read; Dev wheelIs, padIs;
        static Dev Made(string name)
        {
            foreach (var k in Known) if (k[1] == name) return new Dev { Vid = Convert.ToUInt32(k[0].Substring(0, 4), 16), Pid = Convert.ToUInt32(k[0].Substring(5), 16) };
            return null;
        }
        // Every kind of controller that is connected, wheels apart.
        public List<ControlFor> Pads()
        {
            var l = new List<ControlFor>(); var one = For(false);
            if (one != null) l.Add(one);
            if (string.IsNullOrEmpty(Environment.GetEnvironmentVariable("GT5_LAUNCHER_PAD")))
                foreach (var d in List()) { if (IsWheel(d)) continue; var c = ControlFor.One(false, (int)d.Vid, (int)d.Pid); if (l.Exists(c.Same)) continue; c.Name = NameOf(d); l.Add(c); }
            return l;
        }
        // The connected wheel or controller as a file in GT5\controls names it; null: none.
        public ControlFor For(bool aWheel)
        {
            Look(); var d = aWheel ? wheelIs : padIs; if (d == null) return null;
            var c = ControlFor.One(aWheel, (int)d.Vid, (int)d.Pid); c.Name = aWheel ? wheel : pad; return c;
        }
        // Looked up at most every two seconds: a page asks for it many times over. GT5_LAUNCHER_WHEEL / _PAD=<name> (tests, pictures; 0: none).
        void Look()
        {
            int t = Environment.TickCount;
            if (read != 0 && t - read < 2000 && t - read >= 0) return;
            read = t == 0 ? 1 : t;
            wheel = pad = ""; sony = false; wheelIs = padIs = null;
            string w = Environment.GetEnvironmentVariable("GT5_LAUNCHER_WHEEL"), p = Environment.GetEnvironmentVariable("GT5_LAUNCHER_PAD");
            if (string.IsNullOrEmpty(w) || string.IsNullOrEmpty(p))
                foreach (var d in List())
                {
                    if (d.Vid == 0x54C) sony = true;
                    if (IsWheel(d)) { if (wheel == "" || WheelIds.IsMatch(string.Format("VID_{0:X4}&PID_{1:X4}", d.Vid, d.Pid))) { wheel = NameOf(d); wheelIs = d; } }
                    else if (pad == "") { pad = NameOf(d); padIs = d; }
                }
            if (!string.IsNullOrEmpty(w)) { wheel = w == "0" ? "" : w == "1" ? "Logitech G29" : w; wheelIs = Made(wheel); }
            if (!string.IsNullOrEmpty(p)) { pad = p == "0" ? "" : p; sony = p.StartsWith("Dual"); padIs = Made(pad); }
        }
        public bool Wheel { get { Look(); return wheel != ""; } }
        public string WheelName { get { Look(); return wheel; } }
        public string PadName { get { Look(); return pad; } }
        public bool Sony { get { Look(); return sony; } }
        int xboxAt; bool xbox;
        public bool Xbox
        {
            get
            {
                string p = Environment.GetEnvironmentVariable("GT5_LAUNCHER_PAD");
                if (!string.IsNullOrEmpty(p)) return p.StartsWith("Xbox");
                int t = Environment.TickCount;
                if (xboxAt == 0 || t - xboxAt > 3000) { xbox = !Sony && Pad.Xbox(); xboxAt = t == 0 ? 1 : t; }   // (asking an empty slot costs time)
                return xbox;
            }
        }
        public void Again() { read = 0; }
    }

    // The controller moves through the launcher: an Xbox-style pad by XInput, a DualSense or DualShock 4 as Windows' own joystick. One press
    // is one step; held, it repeats. A button held down as the launcher comes to the front is not a press.
    class Pad
    {
        [StructLayout(LayoutKind.Sequential)] struct XState { public uint Packet; public ushort Buttons; public byte LT, RT; public short LX, LY, RX, RY; }
        [DllImport("xinput1_4.dll", EntryPoint = "XInputGetState")] static extern int Get14(int i, out XState s);
        [DllImport("xinput9_1_0.dll", EntryPoint = "XInputGetState")] static extern int Get9(int i, out XState s);
        [StructLayout(LayoutKind.Sequential)]
        struct JoyInfo { public int Size, Flags, X, Y, Z, R, U, V, Buttons, ButtonNumber, Pov, Res1, Res2; }
        [DllImport("winmm.dll")] static extern int joyGetPosEx(int id, ref JoyInfo i);

        static int lib;     // 0 not tried, 1 xinput1_4, 2 xinput9_1_0, 3 neither
        static bool Read(int i, out XState s)
        {
            s = new XState();
            while (true)
            {
                try { if (lib <= 1) { int r = Get14(i, out s); lib = 1; return r == 0; } if (lib == 2) return Get9(i, out s) == 0; return false; }
                catch (DllNotFoundException) { lib = lib <= 1 ? 2 : 3; }
                catch (EntryPointNotFoundException) { lib = lib <= 1 ? 2 : 3; }
            }
        }

        public static bool Xbox() { XState s; for (int i = 0; i < 4; i++) if (Read(i, out s)) return true; return false; }

        readonly Devices dev;
        readonly int[] gone = new int[4];       // when an empty slot is asked again (asking one costs time)
        int sonyNext; bool sony, fresh = true;
        uint held; int heldSince, lastRepeat;
        public Pad(Devices d) { dev = d; }
        // The launcher has just come to the front, or the game has just ended.
        public void Fresh() { fresh = true; }

        // Bits in the order of NavKey.
        static uint Bit(NavKey k) { return 1u << (int)k; }
        uint Now(int t)
        {
            uint b = 0; bool any = false;
            for (int i = 0; i < 4; i++)
            {
                if (gone[i] != 0 && t - gone[i] < 0) continue;
                XState s;
                if (!Read(i, out s)) { gone[i] = t + 2000 + i * 100; if (gone[i] == 0) gone[i] = 1; continue; }
                gone[i] = 0; any = true;
                if ((s.Buttons & 1) != 0 || s.LY > 18000) b |= Bit(NavKey.Up);
                if ((s.Buttons & 2) != 0 || s.LY < -18000) b |= Bit(NavKey.Down);
                if ((s.Buttons & 4) != 0 || s.LX < -18000) b |= Bit(NavKey.Left);
                if ((s.Buttons & 8) != 0 || s.LX > 18000) b |= Bit(NavKey.Right);
                if ((s.Buttons & 0x1000) != 0) b |= Bit(NavKey.Ok);
                if ((s.Buttons & 0x2000) != 0) b |= Bit(NavKey.Back);
                if ((s.Buttons & 0x100) != 0) b |= Bit(NavKey.Prev);
                if ((s.Buttons & 0x200) != 0) b |= Bit(NavKey.Next);
                if ((s.Buttons & 0x10) != 0) b |= Bit(NavKey.Start);
                if ((s.Buttons & 0x4000) != 0) b |= Bit(NavKey.Undo);
            }
            if (any) return b;
            if (t - sonyNext >= 0) { sonyNext = t + 3000; sony = dev.Sony; }
            if (!sony) return b;
            for (int id = 0; id < 4; id++)
            {
                var j = new JoyInfo(); j.Size = Marshal.SizeOf(typeof(JoyInfo)); j.Flags = 0xFF;
                if (joyGetPosEx(id, ref j) != 0) continue;
                // Square 1, Cross 2, Circle 3, Triangle 4, L1 5, R1 6, ... Options 10; the pad's cross is the hat (hundredths of a degree).
                if (j.Pov >= 0 && j.Pov < 36000)
                {
                    if (j.Pov > 31000 || j.Pov < 5000) b |= Bit(NavKey.Up);
                    if (j.Pov > 4000 && j.Pov < 14000) b |= Bit(NavKey.Right);
                    if (j.Pov > 13000 && j.Pov < 23000) b |= Bit(NavKey.Down);
                    if (j.Pov > 22000 && j.Pov < 32000) b |= Bit(NavKey.Left);
                }
                if (j.X < 12000) b |= Bit(NavKey.Left); else if (j.X > 53000) b |= Bit(NavKey.Right);
                if (j.Y < 12000) b |= Bit(NavKey.Up); else if (j.Y > 53000) b |= Bit(NavKey.Down);
                if ((j.Buttons & 2) != 0) b |= Bit(NavKey.Ok);
                if ((j.Buttons & 4) != 0) b |= Bit(NavKey.Back);
                if ((j.Buttons & 0x10) != 0) b |= Bit(NavKey.Prev);
                if ((j.Buttons & 0x20) != 0) b |= Bit(NavKey.Next);
                if ((j.Buttons & 0x200) != 0) b |= Bit(NavKey.Start);
                if ((j.Buttons & 1) != 0) b |= Bit(NavKey.Undo);
                break;
            }
            return b;
        }
        // The presses since the last call.
        public List<NavKey> Poll() { int t = Environment.TickCount; return Take(Now(t), t); }
        // (apart, for the tests)
        public List<NavKey> Take(uint now, int t)
        {
            var l = new List<NavKey>();
            if (fresh) { fresh = false; held = now; heldSince = lastRepeat = t; swallowed = now; return l; }
            swallowed &= now;
            uint press = now & ~held;
            for (int k = 0; k <= (int)NavKey.Undo; k++) if ((press & (1u << k)) != 0) l.Add((NavKey)k);
            if (now != held) { heldSince = lastRepeat = t; }
            else if ((now & 15 & ~swallowed) != 0 && t - heldSince >= 400 && t - lastRepeat >= 110)
            {
                lastRepeat = t;
                for (int k = 0; k < 4; k++) if ((now & ~swallowed & (1u << k)) != 0) l.Add((NavKey)k);
            }
            held = now;
            return l;
        }
        uint swallowed;
    }
}
