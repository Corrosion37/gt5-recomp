// GT5 Launcher: the "Wheel and pedals" window (Controls page) and the Play page's one-time line about it, in a file of
// their own. build-launcher.ps1 compiles it with GT5Launcher.cs (one program; C# 5, as the rest).
//
// [wheelwin] One place for a wheel: every game controller Windows sees, read live through DirectInput with the data
// format the game's wheel code uses (runtime libs\hardware\wheel_host_win.c: c_dfDIJoystick2, axes X Y Z RX RY RZ S0
// S1, 0-65535), so an axis called RZ here is the RZ the game reads. The player says "this is my steering / throttle /
// brake / clutch / shifter / handbrake" by moving it; the window writes the switches the game already reads (PS3_WHEEL,
// PS3_WHEEL_STEER, PS3_WHEEL_PEDALS, PS3_WHEEL_BUTTONS, PS3_WHEEL_*_DEVICE, PS3_WHEEL_PEDAL_DEADZONE, PS3_WHEEL_RANGE,
// PS3_WHEEL_FFB) into settings.bat at once, as every launcher row does, and shows what the game will make of them
// (WheelMath: the game's own rules, ported; tests in GT5\scripts\wheel_test.cs). Nothing new is read by the game.
// A wheel profile (GT5\controls) is read as the game reads it: its axes and buttons under the switches, its rotation
// and force feedback over them (so those two are changed in the profile when it has them).
// "Back to how it was" puts every switch and profile file back as they were when the window opened.
// Force feedback is only ever sent when the player presses Test: a gentle push one way, then the other.
// DirectInput runs in a helper process, never in the launcher ([wheelreader] below): a wheel driver that fails can't
// close the launcher (#177).
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.Globalization;
using System.IO;
using System.Runtime.InteropServices;
using System.Text;
using System.Text.RegularExpressions;
using System.Threading;
using System.Windows.Forms;

namespace Gt5Launcher
{
    // ---- DirectInput 8 (dinput.h's order; every call returns its HRESULT) --------------------------------------------
    // [rawcom] Called through the objects' own function tables, as the game's C code does, with no .NET COM wrapper round
    // them: the wrapper asks every object for interfaces of its own, which the game never does, and on WhisperST13's PC
    // the helper stopped while DirectInput listed the controllers, where the game lists and reads the same wheel (#177).
    abstract class ComObj
    {
        [UnmanagedFunctionPointer(CallingConvention.StdCall)] delegate uint ReleaseFn(IntPtr self);
        [UnmanagedFunctionPointer(CallingConvention.StdCall)] protected delegate int F0(IntPtr self);
        [UnmanagedFunctionPointer(CallingConvention.StdCall)] protected delegate int F1(IntPtr self, IntPtr a);
        [UnmanagedFunctionPointer(CallingConvention.StdCall)] protected delegate int F2(IntPtr self, IntPtr a, IntPtr b);
        [UnmanagedFunctionPointer(CallingConvention.StdCall)] protected delegate int FInt(IntPtr self, int a);
        [UnmanagedFunctionPointer(CallingConvention.StdCall)] protected delegate int FInt2(IntPtr self, int a, int b);
        [UnmanagedFunctionPointer(CallingConvention.StdCall)] protected delegate int FIntPtr(IntPtr self, int a, IntPtr b);
        [UnmanagedFunctionPointer(CallingConvention.StdCall)] protected delegate int FPtrInt(IntPtr self, IntPtr a, int b);
        [UnmanagedFunctionPointer(CallingConvention.StdCall)] protected delegate int FPtrInt2(IntPtr self, IntPtr a, int b, int c);
        readonly Dictionary<int, Delegate> fns = new Dictionary<int, Delegate>();
        protected IntPtr P;
        protected ComObj(IntPtr p) { P = p; }
        protected T Fn<T>(int slot) where T : class
        {
            if (P == IntPtr.Zero) throw new ObjectDisposedException(GetType().Name);
            Delegate d;
            if (!fns.TryGetValue(slot, out d))
            {
                d = Marshal.GetDelegateForFunctionPointer(Marshal.ReadIntPtr(Marshal.ReadIntPtr(P), slot * IntPtr.Size), typeof(T));
                fns[slot] = d;
            }
            return (T)(object)d;
        }
        public void Release()
        {
            if (P == IntPtr.Zero) return;
            Fn<ReleaseFn>(2)(P);
            P = IntPtr.Zero;
        }
    }

    class DiRoot : ComObj      // IDirectInput8W
    {
        [UnmanagedFunctionPointer(CallingConvention.StdCall)] delegate int CreateFn(IntPtr self, ref Guid rguid, out IntPtr dev, IntPtr outer);
        [UnmanagedFunctionPointer(CallingConvention.StdCall)] delegate int EnumFn(IntPtr self, int devType, DInput.EnumCb cb, IntPtr pvRef, int flags);
        public DiRoot(IntPtr p) : base(p) { }
        public int CreateDevice(ref Guid rguid, out IntPtr dev, IntPtr outer) { return Fn<CreateFn>(3)(P, ref rguid, out dev, outer); }
        public int EnumDevices(int devType, DInput.EnumCb cb, IntPtr pvRef, int flags) { return Fn<EnumFn>(4)(P, devType, cb, pvRef, flags); }
    }

    class DiDev : ComObj       // IDirectInputDevice8W
    {
        [UnmanagedFunctionPointer(CallingConvention.StdCall)] delegate int EffectFn(IntPtr self, ref Guid rguid, IntPtr effect, out IntPtr fx, IntPtr outer);
        public DiDev(IntPtr p) : base(p) { }
        public int GetCapabilities(IntPtr caps) { return Fn<F1>(3)(P, caps); }
        public int SetProperty(IntPtr prop, IntPtr header) { return Fn<F2>(6)(P, prop, header); }
        public int Acquire() { return Fn<F0>(7)(P); }
        public int Unacquire() { return Fn<F0>(8)(P); }
        public int GetDeviceState(int size, IntPtr data) { return Fn<FIntPtr>(9)(P, size, data); }
        public int SetDataFormat(IntPtr format) { return Fn<F1>(11)(P, format); }
        public int SetCooperativeLevel(IntPtr hwnd, int flags) { return Fn<FPtrInt>(13)(P, hwnd, flags); }
        public int GetObjectInfo(IntPtr info, int obj, int how) { return Fn<FPtrInt2>(14)(P, info, obj, how); }
        public int CreateEffect(ref Guid rguid, IntPtr effect, out IntPtr fx, IntPtr outer) { return Fn<EffectFn>(18)(P, ref rguid, effect, out fx, outer); }
        public int SendForceFeedbackCommand(int flags) { return Fn<FInt>(22)(P, flags); }
        public int Poll() { return Fn<F0>(25)(P); }
    }

    class DiFx : ComObj        // IDirectInputEffect
    {
        public DiFx(IntPtr p) : base(p) { }
        public int SetParameters(IntPtr effect, int flags) { return Fn<FPtrInt>(6)(P, effect, flags); }
        public int Start(int iterations, int flags) { return Fn<FInt2>(7)(P, iterations, flags); }
        public int Stop() { return Fn<F0>(8)(P); }
        public int Unload() { return Fn<F0>(11)(P); }
    }

    // One game controller as DirectInput lists it, and, while it is open, its last reading.
    class DiDevice
    {
        public Guid Inst;
        public string Name = "";
        public int Vid, Pid, Type;
        public bool FF;
        public DiDev Dev;
        public readonly bool[] Present = new bool[8];
        public readonly string[] AxisName = { "", "", "", "", "", "", "", "" };
        public int Buttons, Povs;
        public readonly int[] Axis = new int[8];
        public readonly int[] Pov = { -1, -1, -1, -1 };
        public readonly bool[] Btn = new bool[128];
        public bool Ok;              // the last read worked
        public int[] Rest;           // where the axes rest: the first reading that isn't every axis in the middle (as the game)
        public bool Made;            // made up (the screenshot, the tests): never opened
        public bool Skipped;         // [wheelreader] reading it stopped the helper, so it is listed and left alone
        public string VidPid { get { return string.Format("{0:x4}:{1:x4}", Vid, Pid); } }
        public bool Driving { get { return (Type & 0xFF) == 0x16; } }
        public bool Gamepad { get { return (Type & 0xFF) == 0x15; } }
        public override string ToString() { return Name; }
        // What a newer list says of the same controller (its readings and its rest stay).
        public void Take(DiDevice n)
        {
            Name = n.Name; Vid = n.Vid; Pid = n.Pid; Type = n.Type; FF = n.FF; Skipped = n.Skipped; Buttons = n.Buttons; Povs = n.Povs;
            Array.Copy(n.Present, Present, 8); Array.Copy(n.AxisName, AxisName, 8);
        }
    }

    static class DInput
    {
        [UnmanagedFunctionPointer(CallingConvention.StdCall)] public delegate int EnumCb(IntPtr ddi, IntPtr pvRef);
        [DllImport("dinput8.dll")] static extern int DirectInput8Create(IntPtr hinst, int version, ref Guid riid, out IntPtr di, IntPtr outer);
        [DllImport("kernel32.dll")] static extern IntPtr GetModuleHandle(IntPtr name);

        public const int StateSize = 176;   // DIJOYSTATE2 up to its buttons: 8 axes, 4 POVs, 128 buttons
        public static readonly string[] AxisNames = { "X", "Y", "Z", "RX", "RY", "RZ", "S0", "S1" };
        static DiRoot di;                    // made and used in the helper only, on its one thread ([wheelreader])
        static IntPtr format, state;
        public static string Error = "";
        public static Action<string> Step = delegate { };   // what the look for controllers is about to do (the helper's "at scan")

        static IntPtr Add(IntPtr p, int off) { return new IntPtr(p.ToInt64() + off); }
        static IntPtr Alloc(int n)
        {
            IntPtr p = Marshal.AllocHGlobal(n);
            for (int i = 0; i < n; i++) Marshal.WriteByte(p, i, 0);
            return p;
        }
        static Guid ReadGuid(IntPtr p, int off)
        {
            var b = new byte[16];
            Marshal.Copy(Add(p, off), b, 0, 16);
            return new Guid(b);
        }

        static bool Start()
        {
            if (di != null) return true;
            try
            {
                Guid iid = new Guid("BF798031-483A-4DA2-AA99-5D64ED369700");   // IID_IDirectInput8W
                IntPtr p;
                Step("starting DirectInput");
                int hr = DirectInput8Create(GetModuleHandle(IntPtr.Zero), 0x0800, ref iid, out p, IntPtr.Zero);
                if (hr < 0 || p == IntPtr.Zero) { Error = "DirectInput8Create 0x" + hr.ToString("X8"); return false; }
                di = new DiRoot(p);
                if (format == IntPtr.Zero) format = MakeFormat();
                if (state == IntPtr.Zero) state = Alloc(StateSize);
                return true;
            }
            catch (Exception e) { Error = e.Message; di = null; return false; }
        }

        // c_dfDIJoystick2's first part (the game's format): X Y Z Rx Ry Rz, two sliders, four POVs, 128 buttons, each
        // optional and of any instance, at DIJOYSTATE2's offsets. Allocated once, for the launcher's lifetime.
        static IntPtr MakeFormat()
        {
            int ps = IntPtr.Size, objSize = ps == 8 ? 24 : 16, fmtSize = ps == 8 ? 32 : 24;
            string[] g = { "A36D02E0-C9F3-11CF-BFC7-444553540000", "A36D02E1-C9F3-11CF-BFC7-444553540000", "A36D02E2-C9F3-11CF-BFC7-444553540000",
                           "A36D02F4-C9F3-11CF-BFC7-444553540000", "A36D02F5-C9F3-11CF-BFC7-444553540000", "A36D02E3-C9F3-11CF-BFC7-444553540000",
                           "A36D02E4-C9F3-11CF-BFC7-444553540000", "A36D02F2-C9F3-11CF-BFC7-444553540000" };   // X Y Z Rx Ry Rz Slider POV
            IntPtr guids = Alloc(16 * g.Length);
            for (int i = 0; i < g.Length; i++) Marshal.Copy(new Guid(g[i]).ToByteArray(), 0, Add(guids, 16 * i), 16);
            const int n = 8 + 4 + 128;
            IntPtr objs = Alloc(objSize * n);
            const uint anyOpt = 0x80FFFF00;   // DIDFT_OPTIONAL | DIDFT_ANYINSTANCE
            for (int i = 0; i < n; i++)
            {
                IntPtr o = Add(objs, objSize * i);
                IntPtr guid = IntPtr.Zero; int ofs; uint type; int flags = 0;
                if (i < 8) { guid = Add(guids, 16 * (i < 6 ? i : 6)); ofs = 4 * i; type = anyOpt | 0x03; flags = 0x100; }   // DIDFT_AXIS, DIDOI_ASPECTPOSITION
                else if (i < 12) { guid = Add(guids, 16 * 7); ofs = 32 + 4 * (i - 8); type = anyOpt | 0x10; }              // DIDFT_POV
                else { ofs = 48 + (i - 12); type = anyOpt | 0x0C; }                                                        // DIDFT_BUTTON
                Marshal.WriteIntPtr(o, 0, guid);
                Marshal.WriteInt32(o, ps, ofs);
                Marshal.WriteInt32(o, ps + 4, unchecked((int)type));
                Marshal.WriteInt32(o, ps + 8, flags);
            }
            IntPtr f = Alloc(fmtSize);
            Marshal.WriteInt32(f, 0, fmtSize);
            Marshal.WriteInt32(f, 4, objSize);
            Marshal.WriteInt32(f, 8, 1);            // DIDF_ABSAXIS
            Marshal.WriteInt32(f, 12, StateSize);
            Marshal.WriteInt32(f, 16, n);
            Marshal.WriteIntPtr(f, ps == 8 ? 24 : 20, objs);
            return f;
        }

        // Every attached game controller, in DirectInput's order (the order the game looks at them in).
        public static List<DiDevice> Enumerate()
        {
            var list = new List<DiDevice>();
            if (!Start()) return list;
            EnumCb cb = delegate(IntPtr p, IntPtr r)
            {
                try
                {
                    var d = new DiDevice();
                    d.Inst = ReadGuid(p, 4);
                    var prod = new byte[16];
                    Marshal.Copy(Add(p, 20), prod, 0, 16);
                    d.Vid = BitConverter.ToUInt16(prod, 0);    // guidProduct.Data1: LOWORD vid, HIWORD pid (as the game)
                    d.Pid = BitConverter.ToUInt16(prod, 2);
                    d.Type = Marshal.ReadInt32(p, 36);
                    d.Name = (Marshal.PtrToStringUni(Add(p, 560)) ?? "").Trim();
                    d.FF = ReadGuid(p, 1080) != Guid.Empty;
                    list.Add(d);
                    Step("after " + d.VidPid + " \"" + d.Name + "\"");
                }
                catch { }
                return 1;   // DIENUM_CONTINUE
            };
            Step("asking for the controllers");
            try { di.EnumDevices(4, cb, IntPtr.Zero, 1); } catch (Exception e) { Error = e.Message; }   // DI8DEVCLASS_GAMECTRL, attached only
            GC.KeepAlive(cb);
            return list;
        }

        static void PropDword(DiDev dev, int prop, int value)
        {
            IntPtr h = Alloc(20);
            Marshal.WriteInt32(h, 0, 20); Marshal.WriteInt32(h, 4, 16);   // DIPROPDWORD, DIPROPHEADER; DIPH_DEVICE
            Marshal.WriteInt32(h, 16, value);
            try { dev.SetProperty(new IntPtr(prop), h); } finally { Marshal.FreeHGlobal(h); }
        }

        // Opened to be read only (not exclusive, in the background), with the game's range: 0-65535, no dead zone.
        public static bool Open(DiDevice d, IntPtr hwnd)
        {
            if (d.Dev != null) return true;
            if (d.Made || !Start()) return false;
            try
            {
                IntPtr p;
                Guid inst = d.Inst;
                if (di.CreateDevice(ref inst, out p, IntPtr.Zero) < 0 || p == IntPtr.Zero) return false;
                var dev = new DiDev(p);
                if (dev.SetDataFormat(format) < 0) { dev.Release(); return false; }
                dev.SetCooperativeLevel(hwnd, 0x02 | 0x08);   // DISCL_NONEXCLUSIVE | DISCL_BACKGROUND
                IntPtr caps = Alloc(44);
                Marshal.WriteInt32(caps, 0, 44);
                if (dev.GetCapabilities(caps) >= 0)
                {
                    d.Buttons = Marshal.ReadInt32(caps, 16);
                    d.Povs = Marshal.ReadInt32(caps, 20);
                    if ((Marshal.ReadInt32(caps, 4) & 0x100) != 0) d.FF = true;   // DIDC_FORCEFEEDBACK
                }
                Marshal.FreeHGlobal(caps);
                IntPtr r = Alloc(24);
                Marshal.WriteInt32(r, 0, 24); Marshal.WriteInt32(r, 4, 16);   // DIPROPRANGE; DIPH_DEVICE
                Marshal.WriteInt32(r, 16, 0); Marshal.WriteInt32(r, 20, 65535);
                dev.SetProperty(new IntPtr(4), r);   // DIPROP_RANGE
                Marshal.FreeHGlobal(r);
                PropDword(dev, 5, 0);       // DIPROP_DEADZONE
                PropDword(dev, 6, 10000);   // DIPROP_SATURATION
                IntPtr oi = Alloc(576);     // DIDEVICEOBJECTINSTANCEW
                for (int a = 0; a < 8; a++)
                {
                    for (int i = 0; i < 576; i++) Marshal.WriteByte(oi, i, 0);
                    Marshal.WriteInt32(oi, 0, 576);
                    d.Present[a] = dev.GetObjectInfo(oi, 4 * a, 1) >= 0;   // DIPH_BYOFFSET
                    d.AxisName[a] = d.Present[a] ? (Marshal.PtrToStringUni(Add(oi, 32)) ?? "").Trim() : "";
                }
                Marshal.FreeHGlobal(oi);
                dev.Acquire();
                d.Dev = dev;
                d.Rest = null;
                return true;
            }
            catch (Exception e) { Error = e.Message; return false; }
        }

        public static bool Read(DiDevice d)
        {
            if (d.Made) return d.Ok;
            if (d.Dev == null || state == IntPtr.Zero) { d.Ok = false; return false; }
            try
            {
                if (d.Dev.Poll() < 0) d.Dev.Acquire();
                d.Ok = d.Dev.GetDeviceState(StateSize, state) >= 0;
                if (!d.Ok) return false;
                for (int a = 0; a < 8; a++) d.Axis[a] = Marshal.ReadInt32(state, 4 * a);
                for (int i = 0; i < 4; i++) d.Pov[i] = Marshal.ReadInt32(state, 32 + 4 * i);
                for (int i = 0; i < 128; i++) d.Btn[i] = (Marshal.ReadByte(state, 48 + i) & 0x80) != 0;
                if (d.Rest == null) WheelMath.TakeRest(d);
                return true;
            }
            catch { d.Ok = false; return false; }
        }

        public static void Close(DiDevice d)
        {
            if (d.Dev == null) return;
            try { d.Dev.Unacquire(); } catch { }
            try { d.Dev.Release(); } catch { }
            d.Dev = null;
            d.Ok = false;
        }

        // A gentle push to one side, then the other (0.4 s each, at pct % of the wheel's full force), on a press only.
        // The wheel is taken exclusively for that and given back. "" when it went, else what stopped it.
        public static string Push(DiDevice d, IntPtr hwnd, int pct)
        {
            if (d.Dev == null || !d.FF) return "nofx";
            var dev = d.Dev;
            IntPtr axes = Alloc(4), dir = Alloc(4), prm = Alloc(4), eff = IntPtr.Zero;
            DiFx fx = null;
            try
            {
                dev.Unacquire();
                if (dev.SetCooperativeLevel(hwnd, 0x01 | 0x08) < 0) return "busy";   // DISCL_EXCLUSIVE | DISCL_BACKGROUND
                if (dev.Acquire() < 0) return "busy";
                dev.SendForceFeedbackCommand(0x01);    // DISFFC_RESET
                dev.SendForceFeedbackCommand(0x10);    // DISFFC_SETACTUATORSON
                PropDword(dev, 9, 0);                  // DIPROP_AUTOCENTER off, as the game has it
                int ps = IntPtr.Size, size = ps == 8 ? 80 : 56;
                eff = Alloc(size);
                Marshal.WriteInt32(eff, 0, size);
                Marshal.WriteInt32(eff, 4, 0x10 | 0x02);          // DIEFF_CARTESIAN | DIEFF_OBJECTOFFSETS
                Marshal.WriteInt32(eff, 8, 400000);               // 0.4 s: it ends by itself
                Marshal.WriteInt32(eff, 16, 10000);               // gain
                Marshal.WriteInt32(eff, 20, -1);                  // DIEB_NOTRIGGER
                Marshal.WriteInt32(eff, 28, 1);                   // one axis: X (offset 0); the sign of the force is the direction
                int o = 32;
                Marshal.WriteIntPtr(eff, o, axes); o += ps;
                Marshal.WriteIntPtr(eff, o, dir); o += ps;
                Marshal.WriteIntPtr(eff, o, IntPtr.Zero); o += ps; // no envelope
                Marshal.WriteInt32(eff, o, 4); o += ps;           // sizeof(DICONSTANTFORCE)
                Marshal.WriteIntPtr(eff, o, prm);
                int mag = Math.Max(0, Math.Min(100, pct)) * 100;
                Marshal.WriteInt32(prm, 0, mag);
                Guid cf = new Guid("13541C20-8E33-11D0-9AD0-00A0C9A06E35");   // GUID_ConstantForce
                IntPtr pfx;
                int hr = dev.CreateEffect(ref cf, eff, out pfx, IntPtr.Zero);
                if (hr < 0 || pfx == IntPtr.Zero) return "nofx";
                fx = new DiFx(pfx);
                fx.Start(1, 0);
                Thread.Sleep(450);
                Marshal.WriteInt32(prm, 0, -mag);
                fx.SetParameters(eff, 0x100 | 0x20000000);         // DIEP_TYPESPECIFICPARAMS | DIEP_START
                Thread.Sleep(450);
                fx.Stop();
                return "";
            }
            catch (Exception e) { return "error: " + e.Message; }
            finally
            {
                if (fx != null) { try { fx.Stop(); fx.Unload(); } catch { } try { fx.Release(); } catch { } }
                try { dev.SendForceFeedbackCommand(0x01); } catch { }   // nothing left running
                try { dev.Unacquire(); dev.SetCooperativeLevel(hwnd, 0x02 | 0x08); dev.Acquire(); } catch { }
                Marshal.FreeHGlobal(axes); Marshal.FreeHGlobal(dir); Marshal.FreeHGlobal(prm);
                if (eff != IntPtr.Zero) Marshal.FreeHGlobal(eff);
            }
        }
    }

    // ---- The controllers are read in a process of their own ([wheelreader], #177) ------------------------------------
    // A wheel's own driver runs inside whichever program reads the wheel, and a driver that fails takes that program
    // with it: for WhisperST13 the launcher closed each time this window opened (v0.1.263). So the window never calls
    // DirectInput itself. GT5Launcher.exe --wheel-reader (WheelReaderHost) does, with no window, and writes what it
    // reads as lines; WheelReader is the window's side of it. When the helper stops, launcher.log names its exit code
    // and the device it was at, that device is left out, and a new helper reads the others.
    //
    // The helper's lines (UTF-8, tabs between the fields):
    //   at <scan|open|read|push> <instance> <vid:pid "name">    what it is about to do, sent before it does it
    //   err <text>                                             DirectInput didn't start
    //   dev <instance> <vid> <pid> <type> <ff> <skipped> <buttons> <povs> <axes present, 8 bits> <8 axis names, |> <name>
    //   list                                                   the dev lines since the last "list" are every controller
    //   s <instance> <ok> <8 axes,> <4 hats,> <128 buttons, hex>
    //   pushed <result>                                        Test's push has ended ("" = it went)
    // The window's lines: push <instance> <percent>. The end of its input ends the helper.
    static class WheelReaderHost
    {
        [DllImport("kernel32.dll")] static extern uint SetErrorMode(uint mode);
        static StreamWriter o;
        static IntPtr hwnd;
        static readonly List<DiDevice> devs = new List<DiDevice>();
        static readonly Dictionary<Guid, string> sent = new Dictionary<Guid, string>();
        static readonly Queue<string> cmds = new Queue<string>();
        static readonly List<string> skip = new List<string>();
        static bool slow, listed;                   // slow: one new controller every 2 s, after a stop nobody could place
        static string newest = "\t";                // the controller opened last (instance, name), for "at read"
        static string error = "";
        static DateTime nextScan = DateTime.MinValue, nextAll = DateTime.MinValue;

        public static void Run(string[] args)
        {
            SetErrorMode(0x0001 | 0x0002);          // a stop here shows no Windows box: the window says it in its own words
            Application.SetUnhandledExceptionMode(UnhandledExceptionMode.ThrowException);
            for (int i = 1; i < args.Length; i++)
                if (args[i] == "slow") slow = true; else skip.Add(args[i].ToLowerInvariant());
            o = new StreamWriter(Console.OpenStandardOutput(), new UTF8Encoding(false));
            o.NewLine = "\n";
            DInput.Step = delegate(string s) { At("scan", "\t" + Clean(s)); };
            var input = new StreamReader(Console.OpenStandardInput(), new UTF8Encoding(false));
            var t = new Thread(delegate()
            {
                try { string l; while ((l = input.ReadLine()) != null) lock (cmds) cmds.Enqueue(l); } catch { }
                Environment.Exit(0);                // the window has closed (or the launcher is gone)
            });
            t.IsBackground = true;
            t.Start();
            var f = new Form();                     // never shown: DirectInput wants a window of this process
            hwnd = f.Handle;
            var tick = new System.Windows.Forms.Timer { Interval = 30 };
            tick.Tick += delegate { Tick(); };
            tick.Start();
            Application.Run();
            GC.KeepAlive(f);
        }

        static string Clean(string s) { return Regex.Replace(s ?? "", @"[\x00-\x1F|]", " ").Trim(); }
        static string Label(DiDevice d) { return d.Inst.ToString("D") + "\t" + d.VidPid + " \"" + Clean(d.Name) + "\""; }
        static void Send(string line)
        {
            try { o.WriteLine(line); o.Flush(); } catch { Environment.Exit(0); }
        }
        static void At(string what, string who) { Send("at\t" + what + "\t" + who); }

        static void Tick()
        {
            for (;;)
            {
                string c = null;
                lock (cmds) if (cmds.Count > 0) c = cmds.Dequeue();
                if (c == null) break;
                Command(c.TrimStart('\uFEFF'));
            }
            if (DateTime.Now >= nextScan)
            {
                // DirectInput's look for controllers takes a second or more on some PCs (some USB devices' drivers): the
                // next look waits 20 times as long as this one took (2 s at least, 30 s at most).
                var t0 = DateTime.UtcNow;
                Scan();
                nextScan = DateTime.Now.AddSeconds(Math.Max(2.0, Math.Min(30.0, (DateTime.UtcNow - t0).TotalSeconds * 20)));
            }
            bool all = DateTime.Now >= nextAll;
            if (all) nextAll = DateTime.Now.AddSeconds(1);
            var sb = new StringBuilder();
            foreach (var d in devs)
            {
                if (d.Skipped) continue;
                DInput.Read(d);
                string line = StateLine(d), was;
                if (!all && sent.TryGetValue(d.Inst, out was) && was == line) continue;
                sent[d.Inst] = line;
                sb.Append(line).Append('\n');
            }
            if (sb.Length > 0) { try { o.Write(sb.ToString()); o.Flush(); } catch { Environment.Exit(0); } }
        }

        static string StateLine(DiDevice d)
        {
            var hex = new StringBuilder(32);
            for (int i = 0; i < 128; i += 4)
                hex.Append("0123456789abcdef"[(d.Btn[i] ? 1 : 0) | (d.Btn[i + 1] ? 2 : 0) | (d.Btn[i + 2] ? 4 : 0) | (d.Btn[i + 3] ? 8 : 0)]);
            return "s\t" + d.Inst.ToString("D") + "\t" + (d.Ok ? "1" : "0") + "\t" + Join(d.Axis) + "\t" + Join(d.Pov) + "\t" + hex;
        }
        static string Join(int[] v)
        {
            var s = new string[v.Length];
            for (int i = 0; i < v.Length; i++) s[i] = v[i].ToString(CultureInfo.InvariantCulture);
            return string.Join(",", s);
        }

        static void Scan()
        {
            At("scan", "\t");
            var now = DInput.Enumerate();
            if (DInput.Error != error) { error = DInput.Error; Send("err\t" + Clean(error)); }
            bool changed = !listed || now.Count != devs.Count;
            if (!changed) for (int i = 0; i < now.Count; i++) if (now[i].Inst != devs[i].Inst) changed = true;
            if (changed)
            {
                var keep = new Dictionary<Guid, DiDevice>();
                foreach (var d in devs) keep[d.Inst] = d;
                devs.Clear();
                bool opened = false;
                foreach (var n in now)
                {
                    DiDevice d;
                    if (keep.TryGetValue(n.Inst, out d)) { keep.Remove(n.Inst); devs.Add(d); continue; }
                    if (slow && opened) continue;   // the next look takes it
                    if (skip.Contains(n.Inst.ToString("D"))) { n.Skipped = true; devs.Add(n); continue; }
                    At("open", Label(n));
                    DInput.Open(n, hwnd);
                    newest = Label(n);
                    opened = true;
                    devs.Add(n);
                }
                foreach (var gone in keep.Values) { DInput.Close(gone); sent.Remove(gone.Inst); }
                foreach (var d in devs)
                {
                    string bits = "";
                    for (int a = 0; a < 8; a++) bits += d.Present[a] ? "1" : "0";
                    var names = new string[8];
                    for (int a = 0; a < 8; a++) names[a] = Clean(d.AxisName[a]);
                    Send(string.Join("\t", new[] { "dev", d.Inst.ToString("D"), d.Vid.ToString(CultureInfo.InvariantCulture), d.Pid.ToString(CultureInfo.InvariantCulture),
                         d.Type.ToString(CultureInfo.InvariantCulture), d.FF ? "1" : "0", d.Skipped ? "1" : "0", d.Buttons.ToString(CultureInfo.InvariantCulture),
                         d.Povs.ToString(CultureInfo.InvariantCulture), bits, string.Join("|", names), Clean(d.Name) }));
                }
                Send("list");
                listed = true;
                nextAll = DateTime.MinValue;
            }
            At("read", newest);
        }

        static void Command(string c)
        {
            string[] w = c.Split('\t');
            if (w.Length < 3 || w[0] != "push") return;
            foreach (var d in devs)
                if (d.Inst.ToString("D") == w[1] && !d.Skipped)
                {
                    int pct;
                    if (!int.TryParse(w[2], NumberStyles.Integer, CultureInfo.InvariantCulture, out pct)) pct = 3;
                    At("push", Label(d));
                    string r = DInput.Push(d, hwnd, pct);
                    Send("pushed\t" + Clean(r));
                    At("read", newest);
                    return;
                }
            Send("pushed\tnofx");
        }
    }

    // The window's side: starts the helper, keeps what it last said, starts another when it stops.
    class WheelReader
    {
        public static string ExeForTest;            // the tests' stand-in for the helper
        const int MaxStops = 5;                     // after that many stops the window gives up reading
        readonly Action<string> log;
        readonly object gate = new object();
        readonly Dictionary<Guid, DiDevice> last = new Dictionary<Guid, DiDevice>();   // the newest readings, under gate
        readonly List<string> skip = new List<string>();
        readonly AutoResetEvent pushed = new AutoResetEvent(false);
        List<DiDevice> list = new List<DiDevice>();
        volatile int listNo;
        volatile bool closing, failed;
        volatile string error = "";
        string pushResult = "";
        Process proc;                               // under gate
        string atWhat = "", atInst = "", atName = "";
        int stops;

        public WheelReader(Action<string> log) { this.log = log; }
        public int ListNo { get { return listNo; } }        // 0 = nothing listed yet; changes with every new list
        public bool Failed { get { return failed; } }
        public string Error { get { return error; } }

        public void Start()
        {
            var t = new Thread(Work);
            t.IsBackground = true;
            t.Start();
        }

        public void Stop()
        {
            closing = true;
            Process p;
            lock (gate) p = proc;
            pushed.Set();
            if (p == null) return;
            try { p.StandardInput.Close(); } catch { }
            try { if (!p.WaitForExit(700)) p.Kill(); } catch { }
        }

        void Work()
        {
            while (!closing && !failed)
            {
                Process p = null;
                int code = 0;
                atWhat = "start"; atInst = atName = "";
                try
                {
                    string args = "--wheel-reader" + (stops > 0 ? " slow" : "");
                    foreach (string s in skip) args += " " + s;
                    var si = new ProcessStartInfo(ExeForTest ?? typeof(WheelReader).Assembly.Location, args);
                    si.UseShellExecute = false; si.CreateNoWindow = true;
                    si.RedirectStandardInput = true; si.RedirectStandardOutput = true;
                    si.StandardOutputEncoding = new UTF8Encoding(false);
                    p = Process.Start(si);
                    lock (gate) proc = p;
                    if (closing) { Stop(); return; }
                    var next = new List<DiDevice>();
                    string l;
                    while ((l = p.StandardOutput.ReadLine()) != null)
                    {
                        try { Line(l, next); } catch (Exception e) { if (!closing) log("wheel window: a line of the controller reader wasn't understood (" + e.Message + ")"); }
                    }
                    p.WaitForExit();
                    code = p.ExitCode;
                }
                catch (Exception e)
                {
                    if (closing) return;
                    log("wheel window: the controller reader didn't run: " + e.Message);
                    failed = true;
                    lock (gate) { proc = null; }
                    pushed.Set();
                    return;
                }
                lock (gate) { proc = null; foreach (var d in last.Values) d.Ok = false; }
                if (closing) return;
                stops++;
                // Blamed: the controller it was opening, or, when it opens them one at a time, the newest one it read.
                bool leave = atInst != "" && (atWhat == "open" || (atWhat == "read" && stops > 1)) && !skip.Contains(atInst);
                if (leave) skip.Add(atInst);
                log("wheel window: the controller reader stopped by itself (exit code 0x" + code.ToString("X8") + ") at \"" + atWhat + "\"" +
                    (atName != "" ? ", " + (atWhat == "read" ? "the controller opened last: " : "") + atName : "") + (leave ? "; that controller is left out" : ""));
                pushResult = "stopped";
                pushed.Set();
                if (stops >= MaxStops) { failed = true; return; }
                for (int i = 0; i < 5 && !closing; i++) Thread.Sleep(100);
            }
        }

        void Line(string l, List<DiDevice> next)
        {
            string[] w = l.Split('\t');
            if (w[0] == "at" && w.Length >= 4) { atWhat = w[1]; atInst = w[2]; atName = w[3]; return; }
            if (w[0] == "err" && w.Length >= 2) { error = w[1]; return; }
            if (w[0] == "pushed") { pushResult = w.Length > 1 ? w[1] : ""; pushed.Set(); return; }
            if (w[0] == "dev" && w.Length >= 12)
            {
                var d = new DiDevice();
                d.Inst = new Guid(w[1]);
                d.Vid = Num(w[2]); d.Pid = Num(w[3]); d.Type = Num(w[4]);
                d.FF = w[5] == "1"; d.Skipped = w[6] == "1";
                d.Buttons = Num(w[7]); d.Povs = Num(w[8]);
                string[] names = w[10].Split('|');
                for (int a = 0; a < 8; a++) { d.Present[a] = a < w[9].Length && w[9][a] == '1'; d.AxisName[a] = a < names.Length ? names[a] : ""; }
                d.Name = w[11];
                next.Add(d);
                return;
            }
            if (w[0] == "list")
            {
                lock (gate)
                {
                    list = new List<DiDevice>(next);
                    var ids = new Dictionary<Guid, bool>();
                    foreach (var d in next) { ids[d.Inst] = true; if (!last.ContainsKey(d.Inst)) last[d.Inst] = new DiDevice(); }
                    foreach (var g in new List<Guid>(last.Keys)) if (!ids.ContainsKey(g)) last.Remove(g);
                }
                next.Clear();
                listNo++;
                return;
            }
            if (w[0] == "s" && w.Length >= 6)
            {
                lock (gate)
                {
                    DiDevice d;
                    if (!last.TryGetValue(new Guid(w[1]), out d)) return;
                    string[] ax = w[3].Split(','), pv = w[4].Split(',');
                    for (int a = 0; a < 8 && a < ax.Length; a++) d.Axis[a] = Num(ax[a]);
                    for (int i = 0; i < 4 && i < pv.Length; i++) d.Pov[i] = Num(pv[i]);
                    for (int i = 0; i < 128 && i / 4 < w[5].Length; i++) d.Btn[i] = (Convert.ToInt32(w[5].Substring(i / 4, 1), 16) & (1 << (i % 4))) != 0;
                    d.Ok = w[2] == "1";
                }
            }
        }
        static int Num(string s) { int v; return int.TryParse(s, NumberStyles.Integer, CultureInfo.InvariantCulture, out v) ? v : 0; }

        // The controllers of the newest list, each a copy of its own for the window.
        public List<DiDevice> Devices()
        {
            lock (gate) return new List<DiDevice>(list);
        }

        // The newest reading of d into d.
        public bool Read(DiDevice d)
        {
            if (d.Made) return d.Ok;
            lock (gate)
            {
                DiDevice n;
                if (d.Skipped || !last.TryGetValue(d.Inst, out n) || !n.Ok) { d.Ok = false; return false; }
                Array.Copy(n.Axis, d.Axis, 8); Array.Copy(n.Pov, d.Pov, 4); Array.Copy(n.Btn, d.Btn, 128);
                d.Ok = true;
            }
            if (d.Rest == null) WheelMath.TakeRest(d);
            return true;
        }

        // Test's push (DInput.Push, in the helper): waits for its end.
        public string Push(DiDevice d, int pct)
        {
            Process p;
            lock (gate) p = proc;
            if (p == null || d.Skipped) return "stopped";
            pushed.Reset();
            try
            {
                p.StandardInput.WriteLine("push\t" + d.Inst.ToString("D") + "\t" + pct.ToString(CultureInfo.InvariantCulture));
                p.StandardInput.Flush();
            }
            catch { return "stopped"; }
            return pushed.WaitOne(6000) ? pushResult : "stopped";
        }
    }

    // ---- The switches and the wheel's profile, as the game reads them -----------------------------------------------
    // A pedal: where it is read from ("" = as the game decides: its own device, else the pedals' device, else the wheel;
    // "wheel" = the wheel's own; else part of a device's name or its VID:PID), its axis ("" = not named: the game's
    // default; "none"; "X".."S1") and whether it is reversed ("inv": the other end is released).
    class WheelSetup
    {
        public string Wheel = "", Steer = "", PedalsFrom = "", ButtonsFrom = "", ShifterFrom = "";
        public string Buttons = "";          // the profile's button words, then PS3_WHEEL_BUTTONS' (a later word wins)
        public readonly string[] PedalFrom = { "", "", "" };
        public readonly string[] PedalAxis = { "", "", "" };
        public readonly bool[] PedalInv = new bool[3];
        public readonly bool[] Curve = new bool[3];   // the profile has a curve for that pedal (it replaces the dead zone)
        public int DeadZone = 2;

        public static readonly string[] Switches = { "PS3_WHEEL", "PS3_WHEEL_STEER", "PS3_WHEEL_PEDALS", "PS3_WHEEL_BUTTONS", "PS3_WHEEL_PEDAL_DEVICE",
            "PS3_WHEEL_BUTTON_DEVICE", "PS3_WHEEL_THROTTLE_DEVICE", "PS3_WHEEL_BRAKE_DEVICE", "PS3_WHEEL_CLUTCH_DEVICE", "PS3_WHEEL_SHIFTER_DEVICE",
            "PS3_WHEEL_PEDAL_DEADZONE", "PS3_WHEEL_RANGE", "PS3_WHEEL_FFB", "PS3_WHEEL_FFB_INVERT" };
        public static readonly string[] PedalKey = { "PS3_WHEEL_THROTTLE_DEVICE", "PS3_WHEEL_BRAKE_DEVICE", "PS3_WHEEL_CLUTCH_DEVICE" };
        public static readonly string[] PedalWord = { "throttle", "brake", "clutch" };

        // get: a switch's value; prof: the wheel's profile lines (ReadProfile), or null.
        public static WheelSetup From(Func<string, string> get, Dictionary<string, string> prof)
        {
            var w = new WheelSetup();
            w.Wheel = (get("PS3_WHEEL") ?? "").Trim();
            w.Steer = AxisWord(get("PS3_WHEEL_STEER"));
            if (w.Steer == "" && prof != null) w.Steer = AxisWord(Val(prof, "steer"));
            if (w.Steer == "NONE") w.Steer = "";
            w.PedalsFrom = (get("PS3_WHEEL_PEDAL_DEVICE") ?? "").Trim();
            w.ButtonsFrom = (get("PS3_WHEEL_BUTTON_DEVICE") ?? "").Trim();
            w.ShifterFrom = (get("PS3_WHEEL_SHIFTER_DEVICE") ?? "").Trim();
            for (int p = 0; p < 3; p++) w.PedalFrom[p] = (get(PedalKey[p]) ?? "").Trim();
            // PS3_WHEEL_PEDALS, then the profile's: the first word for a pedal counts (wheel_host_win.c pedals_setting)
            string words = (get("PS3_WHEEL_PEDALS") ?? "").ToLowerInvariant();
            for (int p = 0; p < 3; p++)
            {
                int at = words.IndexOf(PedalWord[p] + "=", StringComparison.Ordinal);
                string v = null;
                if (at >= 0)
                {
                    v = words.Substring(at + PedalWord[p].Length + 1);
                    int end = v.IndexOfAny(new[] { ',', ';', ' ' });
                    if (end >= 0) v = v.Substring(0, end);
                }
                else if (prof != null && Val(prof, PedalWord[p]) != "") v = Val(prof, PedalWord[p]);
                if (prof != null) w.Curve[p] = Val(prof, "curve " + PedalWord[p]) != "";
                if (v == null) continue;
                string up = v.Trim().ToUpperInvariant();
                string ax = AxisWord(up);
                if (ax == "") continue;   // the game skips a word it can't read
                w.PedalAxis[p] = ax == "NONE" ? "none" : ax;
                w.PedalInv[p] = up.Contains("INV") && ax != "NONE";
            }
            var bw = new List<string>();
            if (prof != null)
                foreach (var kv in prof)
                    if (kv.Key.StartsWith("button ", StringComparison.Ordinal) && kv.Value != "")
                        bw.Add(kv.Key.Substring(7).Trim() + "=" + (kv.Value.Trim().ToLowerInvariant() == "none" ? "0" : kv.Value.Trim()));
            string env = (get("PS3_WHEEL_BUTTONS") ?? "").Trim();
            if (env != "") bw.Add(env);
            w.Buttons = string.Join(",", bw.ToArray());
            int dz;
            if (int.TryParse((get("PS3_WHEEL_PEDAL_DEADZONE") ?? "").Trim(), out dz)) w.DeadZone = Math.Max(0, Math.Min(30, dz));
            return w;
        }

        static string Val(Dictionary<string, string> d, string k) { string v; return d != null && d.TryGetValue(k, out v) ? v : ""; }

        // "RZinv", "rz inverted", "Slider", "none" -> "RZ", "S0", "NONE"; "" = not an axis
        public static string AxisWord(string s)
        {
            string v = Regex.Replace((s ?? "").ToUpperInvariant(), @"INVERTED|INVERT|INV|\s", "");
            if (v == "SLIDER" || v == "SLIDER0" || v == "SLIDER1") v = v == "SLIDER1" ? "S1" : "S0";
            if (v == "NONE") return "NONE";
            return Array.IndexOf(DInput.AxisNames, v) >= 0 ? v : "";
        }

        public string PedalsWords()
        {
            var parts = new List<string>();
            for (int p = 0; p < 3; p++)
            {
                if (PedalAxis[p] == "") continue;
                parts.Add(PedalWord[p] + "=" + (PedalAxis[p] == "none" ? "none" : PedalAxis[p] + (PedalInv[p] ? "inv" : "")));
            }
            return string.Join(",", parts.ToArray());
        }

        // Words like PS3_WHEEL_BUTTONS' with one set ("gear1", "5"; "" takes it out), the others as they were.
        public static string SetWord(string words, string name, string value)
        {
            var outw = new List<string>();
            bool done = false;
            foreach (string t in (words ?? "").Split(new[] { ',', ';', ' ' }, StringSplitOptions.RemoveEmptyEntries))
            {
                int eq = t.IndexOf('=');
                string k = eq > 0 ? t.Substring(0, eq).Trim().ToLowerInvariant() : t;
                if (k == name) { if (!done && value != "") outw.Add(name + "=" + value); done = true; continue; }
                outw.Add(t);
            }
            if (!done && value != "") outw.Add(name + "=" + value);
            return string.Join(",", outw.ToArray());
        }
        public static string GetWord(string words, string name)
        {
            string got = "";
            foreach (string t in (words ?? "").Split(new[] { ',', ';', ' ' }, StringSplitOptions.RemoveEmptyEntries))
            {
                int eq = t.IndexOf('=');
                if (eq > 0 && t.Substring(0, eq).Trim().ToLowerInvariant() == name) got = t.Substring(eq + 1).Trim();   // a later word wins
            }
            return got == "0" ? "" : got;
        }

        // ---- profile files (input_layer.c's format: "key = value" lines, # comments) ----
        public static string Canon(string key)
        {
            string k = Regex.Replace((key ?? "").Trim().ToLowerInvariant(), @"\s+", " ");
            if (k == "force feedback") return "ffb";
            if (k == "rotation") return "range";
            if (k == "ffb inverted" || k == "force feedback invert") return "ffb invert";
            return k;
        }

        public static Dictionary<string, string> ReadProfile(string text)
        {
            var d = new Dictionary<string, string>(StringComparer.Ordinal);
            foreach (string raw in (text ?? "").Replace("\r", "").Split('\n'))
            {
                string line = raw;
                int h = line.IndexOf('#');
                if (h >= 0) line = line.Substring(0, h);
                int eq = line.IndexOf('=');
                if (eq < 0) continue;
                string k = Canon(line.Substring(0, eq));
                if (k != "" && !d.ContainsKey(k)) d[k] = line.Substring(eq + 1).Trim();
            }
            return d;
        }

        // The text with the line for key set to value ("" takes it out), every other line as it was.
        public static string SetProfileLine(string text, string key, string value)
        {
            var outl = new List<string>();
            bool done = false;
            foreach (string raw in (text ?? "").Replace("\r", "").Split('\n'))
            {
                int h = raw.IndexOf('#'), eq = raw.IndexOf('=');
                if (eq > 0 && (h < 0 || eq < h) && Canon(raw.Substring(0, eq)) == key)
                {
                    if (!done && value != "") outl.Add(key + " = " + value);
                    done = true;
                    continue;
                }
                outl.Add(raw);
            }
            while (outl.Count > 0 && outl[outl.Count - 1] == "") outl.RemoveAt(outl.Count - 1);
            if (!done && value != "") outl.Add(key + " = " + value);
            return string.Join("\n", outl.ToArray()) + "\n";
        }
    }

    // Where the game reads one pedal from, and how: the result of WheelMath.Resolve.
    class PedalRead
    {
        public DiDevice Dev;      // null: that device isn't connected (the pedal reads released)
        public int Axis = -1;     // -1: none
        public bool Inv, Named, Split, SplitBelow;
        public int SplitAt = 32768;
        public string Note = "";  // why the game leaves it out: "same" (the throttle's or brake's axis), "mid" (rests in the middle)
    }

    // ---- What the game makes of the switches: wheel_host_win.c's rules, ported ----------------------------------------
    static class WheelMath
    {
        static bool Matches(DiDevice d, string match)
        {
            if (d == null || string.IsNullOrEmpty(match)) return false;
            string m = match.Trim().ToLowerInvariant();
            return m != "" && (d.Name.ToLowerInvariant().Contains(m) || d.VidPid.Contains(m));
        }

        static bool On(string v) { v = (v ?? "").Trim().ToLowerInvariant(); return v == "1" || v == "on" || v == "yes"; }

        // The device the game takes as the wheel (read_settings, enum_cb), null = none. PS3_WHEEL off, or mouse, stick or
        // tilt steering: none.
        public static DiDevice GameWheel(List<DiDevice> devs, WheelSetup w, Func<string, string> get)
        {
            string mode = (w.Wheel ?? "").Trim().ToLowerInvariant();
            if (mode == "off" || mode == "0" || mode == "no" || mode == "virtual") return null;
            if (On(get("PS3_PAD_STEER")) || On(get("PS3_TILT_STEER")) || On(get("PS3_MOUSE_STEER"))) return null;
            bool auto = mode == "" || mode == "auto" || mode == "1" || mode == "on" || mode == "list";
            string[] extra = { w.PedalsFrom, w.ButtonsFrom, w.PedalFrom[0], w.PedalFrom[1], w.PedalFrom[2], w.ShifterFrom };
            DiDevice best = null; int bestScore = 0;
            foreach (var d in devs)
            {
                bool isExtra = false;
                foreach (string x in extra) if (x.Trim().ToLowerInvariant() != "wheel" && Matches(d, x)) isExtra = true;
                if (isExtra && !d.FF && !(!auto && Matches(d, mode))) continue;
                int score = 0;
                if (!auto) score = Matches(d, mode) ? 10 : 0;
                else
                {
                    string n = d.Name.ToLowerInvariant();
                    if (d.Driving) score += 4;
                    if (d.FF) score += 1;
                    bool wheelWord = n.Contains("wheel") || n.Contains("driving") || n.Contains("racing") || n.Contains("base");
                    bool padWord = n.Contains("pad") || n.Contains("joystick") || n.Contains("controller") || n.Contains("vibration") || n.Contains("rumble") || n.Contains("stick");
                    if (d.FF && !d.Gamepad && (wheelWord || !padWord)) score += 3;
                    if (n.Contains("wheel") || n.Contains("driving force")) score += 3;
                    else if (n.Contains("racing")) score += 2;
                    if (score < 3) score = 0;
                }
                if (score > bestScore) { best = d; bestScore = score; }
            }
            return best;
        }

        // A device of its own the game finds for a setting: the first listed that matches, never the wheel itself.
        public static DiDevice Find(List<DiDevice> devs, string match, DiDevice wheel)
        {
            if (string.IsNullOrEmpty(match) || match.Trim().ToLowerInvariant() == "wheel") return null;
            foreach (var d in devs) if (d != wheel && Matches(d, match)) return d;
            return null;
        }

        // The pedals' default axes on the wheel itself, by model (map_model_defaults): throttle, brake, clutch.
        public static int[] ModelPedals(int vid, int pid)
        {
            int[] a = { 1, 5, 2 };                                           // Y, RZ, Z
            if (vid == 0x044F) { a[0] = 5; a[1] = 1; a[2] = 6; }             // Thrustmaster: RZ, Y, S0
            if (vid == 0x046D)
            {
                if (pid == 0xC262 || pid == 0xC26D || pid == 0xC26E) { a[1] = 2; a[2] = 5; }
                else if (pid == 0xC298) { a[1] = 5; a[2] = -1; }
                else if (pid == 0xC299 || pid == 0xC29A || pid == 0xC29B || pid == 0xC294) { a[1] = 2; a[2] = 5; }
            }
            return a;
        }

        static int AxisIndex(string s) { return Array.IndexOf(DInput.AxisNames, (s ?? "").ToUpperInvariant()); }

        static bool Separate(string match, DiDevice wheel) { return match != "" && match.Trim().ToLowerInvariant() != "wheel" && !Matches(wheel, match); }

        // Where pedal p is read from (pedal_src): 0..2 = its own device, 3 = the pedals' device, -1 = the wheel.
        public static int Source(WheelSetup w, int p, DiDevice wheel)
        {
            if (w.PedalFrom[p].Trim().ToLowerInvariant() == "wheel") return -1;
            if (Separate(w.PedalFrom[p], wheel)) return p;
            if (Separate(w.PedalsFrom, wheel)) return 3;
            return -1;
        }

        // Where the axes rest (the game: the first reading with an axis off the middle, wheel_host_win.c dev_poll).
        public static void TakeRest(DiDevice d)
        {
            bool fresh = false;
            for (int a = 0; a < 8; a++) if (d.Present[a] && d.Axis[a] != 32767 && d.Axis[a] != 32768) fresh = true;
            if (fresh) d.Rest = (int[])d.Axis.Clone();
        }

        // Every pedal as the game will read it with the devices connected now (build_map, pedals_settle,
        // pedals_map_device, pedals_settle_devices, pedals_decide).
        public static PedalRead[] Resolve(WheelSetup w, List<DiDevice> devs, DiDevice wheel)
        {
            var r = new PedalRead[3];
            var src = new int[3];
            var dev = new DiDevice[3];
            for (int p = 0; p < 3; p++)
            {
                r[p] = new PedalRead();
                src[p] = Source(w, p, wheel);
                dev[p] = src[p] < 0 ? wheel : Find(devs, src[p] == 3 ? w.PedalsFrom : w.PedalFrom[p], wheel);
                r[p].Dev = dev[p];
                r[p].Named = w.PedalAxis[p] != "";
                r[p].Inv = w.PedalInv[p];
            }
            // the wheel's own pedals: the model's axes, the named ones over them, an axis it hasn't left out
            int[] model = wheel != null ? ModelPedals(wheel.Vid, wheel.Pid) : new[] { 1, 5, 2 };
            for (int p = 0; p < 3; p++)
            {
                if (src[p] >= 0) continue;
                int a = r[p].Named ? (w.PedalAxis[p] == "none" ? -1 : AxisIndex(w.PedalAxis[p])) : model[p];
                if (a >= 0 && wheel != null && !wheel.Present[a]) a = -1;
                r[p].Axis = a;
            }
            // pedals_settle: an unnamed clutch on the throttle's or the brake's axis of the wheel goes
            if (src[2] < 0 && !r[2].Named && r[2].Axis >= 0)
                for (int p = 0; p < 2; p++)
                    if (src[p] < 0 && r[p].Axis == r[2].Axis) { r[2].Axis = -1; r[2].Note = "same"; break; }
            // devices of their own: by order on the pedals' device (an unnamed pedal whose axis by order a named pedal
            // took gets that pedal's axis by order, if no other pedal has it), the first axis on a pedal's own device
            foreach (int x in new[] { 3, 0, 1, 2 })
            {
                DiDevice d = null;
                var order = new[] { -1, -1, -1 };
                var present = new List<int>();
                int rank = 0;
                for (int p = 0; p < 3; p++)
                {
                    if (src[p] != x) continue;
                    d = dev[p];
                    if (d == null) { r[p].Axis = -1; continue; }
                    if (present.Count == 0) for (int a = 0; a < 8; a++) if (d.Present[a]) present.Add(a);
                    int k = x == 3 ? rank++ : 0;
                    order[p] = k < present.Count ? present[k] : -1;
                    r[p].Axis = r[p].Named ? (w.PedalAxis[p] == "none" ? -1 : AxisIndex(w.PedalAxis[p])) : order[p];
                }
                if (d == null) continue;
                for (int p = 0; p < 3; p++)
                {
                    if (src[p] != x || r[p].Named || r[p].Axis < 0) continue;
                    bool clash = false;
                    for (int q = 0; q < 3; q++) if (q != p && src[q] == x && r[q].Named && r[q].Axis == r[p].Axis) clash = true;
                    if (!clash) continue;
                    r[p].Axis = -1;
                    for (int q = 0; q < 3 && r[p].Axis < 0; q++)
                    {
                        if (src[q] != x || !r[q].Named || order[q] < 0) continue;
                        bool used = false;
                        for (int s = 0; s < 3; s++) if (s != p && src[s] == x && r[s].Axis == order[q]) used = true;
                        if (!used) r[p].Axis = order[q];
                    }
                }
                for (int p = 0; p < 3; p++) if (src[p] == x && r[p].Axis >= 0 && !d.Present[r[p].Axis]) r[p].Axis = -1;
            }
            // pedals_settle_devices: an unnamed clutch on the same controller and axis as the throttle or the brake goes
            if (!r[2].Named && r[2].Axis >= 0)
                for (int p = 0; p < 2; p++)
                    if (r[p].Axis == r[2].Axis && r[p].Dev != null && r[p].Dev == r[2].Dev) { r[2].Axis = -1; r[2].Note = "same"; break; }
            // pedals_decide: throttle and brake on one axis, or both resting in the middle: split where it rests
            int[] rt = r[0].Dev != null ? r[0].Dev.Rest : null;
            int sa = -1;
            if (rt != null && r[0].Dev == r[1].Dev)
            {
                int ta = r[0].Axis, ba = r[1].Axis;
                if (ta >= 0 && (ba == ta || (ba < 0 && Mid(rt, ta)))) sa = ta;
                else if (Mid(rt, ta) && Mid(rt, ba)) sa = (ta == 1 || ba == 1) ? 1 : ta;
                if (sa >= 0)
                {
                    bool swap = r[0].Inv != r[1].Inv;
                    for (int p = 0; p < 2; p++)
                    {
                        r[p].Axis = sa; r[p].Split = true;
                        r[p].SplitAt = Math.Abs(rt[sa] - 32768) <= 6554 ? rt[sa] : 32768;
                        r[p].SplitBelow = (p == 0) != swap;
                    }
                }
            }
            int[] rc = r[2].Dev != null ? r[2].Dev.Rest : null;
            if (Mid(rc, r[2].Axis) && !(r[2].Axis == sa && r[2].Dev == r[0].Dev)) { r[2].Axis = -1; r[2].Note = "mid"; }
            return r;
        }

        static bool Mid(int[] rest, int a) { return rest != null && a >= 0 && rest[a] >= 6554 && rest[a] <= 58981; }

        // One pedal's value as the game makes it (pedal()), 0 = released, 1 = all the way down.
        public static float Pedal(PedalRead r, int deadZonePct)
        {
            if (r == null || r.Dev == null || r.Axis < 0 || r.Dev.Rest == null || !r.Dev.Ok) return 0f;
            return PedalValue(r.Dev.Axis[r.Axis], r.Dev.Rest[r.Axis], r.Inv, r.Split, r.SplitAt, r.SplitBelow, deadZonePct);
        }

        public static float PedalValue(int v, int rest, bool inv, bool split, int splitAt, bool below, int deadZonePct)
        {
            float f;
            if (split)
            {
                f = below ? (float)(splitAt - v) / splitAt : (float)(v - splitAt) / (65535 - splitAt);
                float sdz = Math.Max(0.02f, deadZonePct / 100f);
                f = (f - sdz) / (1f - sdz);
                return Math.Max(0f, Math.Min(1f, f));
            }
            bool high = rest >= 6554;   // released at the top unless it rests at the bottom (the middle: the top, as the game)
            if (inv) high = !high;
            f = high ? (65535f - v) / 65535f : v / 65535f;
            float dz = deadZonePct / 100f;
            if (dz > 0f) f = (f - dz) / (1f - dz);
            return Math.Max(0f, Math.Min(1f, f));
        }

        public static float Steer(int v) { return (v - 32767.5f) / 32767.5f; }

        // A pedal pushed from rest to pressed: whether it needs "inv" for the game to read it released at rest.
        public static bool NeedsInv(int rest, int pressed)
        {
            bool high = rest >= 6554;          // the game's guess: released at the top, unless it rests at the bottom
            return high == (pressed > rest);   // released at the top must press down; released at the bottom, up
        }

        // Throttle and brake on one axis resting in the middle (combined pedals), one of them pushed from rest to pressed:
        // whether the throttle needs "inv" (the throttle is the side below the rest point unless it has "inv").
        public static bool ThrottleInvCombined(int p, int rest, int pressed)
        {
            bool below = pressed < rest;
            bool throttleBelow = p == 0 ? below : !below;
            return !throttleBelow;
        }

        public static bool RestsMid(int rest) { return rest >= 6554 && rest <= 58981; }

        // Of the axes that moved since base, the one that moved most past min (0..1 of the travel), else null.
        public static DiDevice Moved(List<DiDevice> devs, Dictionary<DiDevice, int[]> bases, float min, out int axis, out int from)
        {
            axis = -1; from = 0;
            DiDevice best = null; float most = min;
            foreach (var d in devs)
            {
                int[] b;
                if (!d.Ok || !bases.TryGetValue(d, out b) || b == null) continue;
                for (int a = 0; a < 8; a++)
                {
                    if (!d.Present[a]) continue;
                    float m = Math.Abs(d.Axis[a] - b[a]) / 65535f;
                    if (m > most) { most = m; best = d; axis = a; from = b[a]; }
                }
            }
            return best;
        }
    }

    class WwPanel : Panel
    {
        public WwPanel() { DoubleBuffered = true; ResizeRedraw = true; }
    }

    // ---- The window ------------------------------------------------------------------------------------------------
    class WheelForm : Form
    {
        [DllImport("dwmapi.dll")] static extern int DwmSetWindowAttribute(IntPtr h, int attr, ref int v, int size);
        readonly LauncherForm owner;
        readonly bool shot;
        readonly Dictionary<string, string> before = new Dictionary<string, string>();
        readonly Dictionary<string, string> filesBefore = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);   // profile -> its text (null: there was none)
        readonly List<DiDevice> devs = new List<DiDevice>();
        readonly ListBox list;
        readonly WwPanel live;
        readonly Label status, profNote;
        readonly Label[] partFrom = new Label[6];
        readonly WwPanel[] partSee = new WwPanel[6];
        readonly CheckBox[] partInv = new CheckBox[3];
        readonly FlatButton testFfb;
        readonly TextBox nameBox;
        readonly NumericUpDown dz;
        readonly ComboBox range, ffb;
        readonly System.Windows.Forms.Timer timer;
        readonly Font fSmall, fTiny, fBold;
        readonly StringFormat oneLine = new StringFormat { Trimming = StringTrimming.EllipsisCharacter, FormatFlags = StringFormatFlags.NoWrap };
        readonly StringFormat centred = new StringFormat { Alignment = StringAlignment.Center, LineAlignment = StringAlignment.Center };
        WheelSetup setup = new WheelSetup();
        DiDevice wheel;
        string profFile = "";                  // the profile the game takes for the wheel ("" = none)
        Dictionary<string, string> prof;      // its lines
        PedalRead[] reads = { new PedalRead(), new PedalRead(), new PedalRead() };
        readonly WheelReader reader;           // null in the screenshot
        int listSeen;                          // the reader's list shown now (0: none yet)
        bool readEnded;
        bool quiet;
        string rangePick, ffbPick;             // the rotation / force feedback strength the player picked in this window (null: none)
        int waiting = -1, gearStep;           // a part waiting to be moved: 0 steering, 1-3 pedals, 4 shifter, 5 handbrake
        DateTime waitUntil;
        readonly Dictionary<DiDevice, int[]> baseAxes = new Dictionary<DiDevice, int[]>();
        readonly Dictionary<DiDevice, bool[]> baseBtns = new Dictionary<DiDevice, bool[]>();
        DiDevice gearDev;
        static readonly string[] GearWord = { "gear1", "gear2", "gear3", "gear4", "gear5", "gear6", "gearr" };
        static readonly string[] PartKey = { "ww.steer", "ww.throttle", "ww.brake", "ww.clutch", "ww.shifter", "ww.handbrake" };

        public WheelForm(LauncherForm owner, bool screenshot)
        {
            this.owner = owner;
            shot = screenshot;
            fSmall = Look.F(9f, FontStyle.Regular); fTiny = Look.F(6.5f, FontStyle.Regular); fBold = Look.F(10f, FontStyle.Bold);
            Text = T.Get("ww.title");
            StartPosition = FormStartPosition.CenterParent;
            FormBorderStyle = FormBorderStyle.FixedSingle; MaximizeBox = false; MinimizeBox = false; ShowInTaskbar = false;
            BackColor = Look.Bg; ForeColor = Look.Text; Font = Look.F(10f, FontStyle.Regular);
            KeyPreview = true;
            try { Icon = Icon.ExtractAssociatedIcon(Application.ExecutablePath); } catch { }
            foreach (string k in WheelSetup.Switches) before[k] = Get(k);

            Controls.Add(new Label { Text = T.Get("ww.title"), Font = Look.F(14f, FontStyle.Bold), AutoSize = true, Location = new Point(20, 14) });
            var intro = new Label { Text = T.Get("ww.intro"), ForeColor = Look.Dim, Font = fSmall, Location = new Point(20, 50), MaximumSize = new Size(960, 0), AutoSize = true };
            Controls.Add(intro);
            int y = 52 + intro.PreferredHeight + 8;

            Controls.Add(new Label { Text = T.Get("ww.devices"), AutoSize = true, Location = new Point(20, y), ForeColor = Look.Dim, Font = fSmall });
            list = new ListBox { Location = new Point(20, y + 22), Size = new Size(330, 236), BackColor = Look.Panel, ForeColor = Look.Text,
                                 BorderStyle = BorderStyle.None, DrawMode = DrawMode.OwnerDrawFixed, ItemHeight = 46, IntegralHeight = false };
            list.DrawItem += DrawDevice;
            list.SelectedIndexChanged += delegate { live.Invalidate(); };
            Controls.Add(list);
            live = new WwPanel { Location = new Point(366, y + 22), Size = new Size(614, 236), BackColor = Look.Panel };
            live.Paint += PaintLive;
            Controls.Add(live);
            y += 22 + 236 + 14;

            Controls.Add(new Label { Text = T.Get("ww.setup"), Font = Look.F(11f, FontStyle.Bold), AutoSize = true, Location = new Point(20, y) });
            Controls.Add(new Label { Text = T.Get("ww.sees"), AutoSize = true, Location = new Point(830, y + 3), ForeColor = Look.Dim, Font = fSmall });
            y += 28;
            for (int i = 0; i < 6; i++)
            {
                int part = i;
                Controls.Add(new Label { Text = T.Get(PartKey[i]), AutoSize = false, Size = new Size(130, 24), Location = new Point(20, y + 6), AutoEllipsis = true });
                partFrom[i] = new Label { AutoSize = false, Size = new Size(340, 24), Location = new Point(150, y + 6), ForeColor = Look.Dim, AutoEllipsis = true };
                Controls.Add(partFrom[i]);
                var set = new FlatButton(T.Get("ww.set"), Look.Panel, Look.NavHot) { Size = new Size(100, 28), Location = new Point(496, y + 2) };
                set.Click += delegate { StartWait(part); };
                Controls.Add(set);
                var none = new FlatButton(T.Get(i == 0 ? "ww.auto" : "ww.none"), Look.Panel, Look.NavHot) { Size = new Size(110, 28), Location = new Point(600, y + 2) };
                none.Click += delegate { Clear(part); };
                Controls.Add(none);
                if (i >= 1 && i <= 3)
                {
                    partInv[i - 1] = new CheckBox { Text = T.Get("ww.inv"), AutoSize = true, Location = new Point(716, y + 6), ForeColor = Look.Text, Font = fSmall };
                    partInv[i - 1].CheckedChanged += delegate { if (!quiet) SetInv(part - 1, partInv[part - 1].Checked); };
                    Controls.Add(partInv[i - 1]);
                }
                partSee[i] = new WwPanel { Location = new Point(830, y + 6), Size = new Size(150, 22), BackColor = Look.Line };
                partSee[i].Paint += delegate(object s, PaintEventArgs e) { PaintSee(part, e.Graphics); };
                Controls.Add(partSee[i]);
                y += 34;
            }
            y += 8;
            Controls.Add(new Label { Text = T.Get("ww.dz"), AutoSize = true, Location = new Point(20, y + 4) });
            dz = new NumericUpDown { Minimum = 0, Maximum = 30, Increment = 1, Width = 60, Location = new Point(220, y + 1), BackColor = Look.Panel, ForeColor = Look.Text, Value = 2 };
            dz.ValueChanged += delegate { if (!quiet) { Set("PS3_WHEEL_PEDAL_DEADZONE", dz.Value == 2 ? "" : ((int)dz.Value).ToString(CultureInfo.InvariantCulture)); Reread(); } };
            Controls.Add(dz);
            Controls.Add(new Label { Text = T.Get("range"), AutoSize = true, Location = new Point(320, y + 4) });
            range = Combo(496, y, 214);
            foreach (string v in new[] { "", "270", "540", "720", "900", "1080" }) range.Items.Add(new Choice(v, v == "" ? T.Get("size.default") : v + "°"));
            range.SelectedIndexChanged += delegate { if (!quiet) { rangePick = ((Choice)range.SelectedItem).Value; SetFeel("PS3_WHEEL_RANGE", "range", rangePick); } };
            Controls.Add(range);
            y += 34;
            Controls.Add(new Label { Text = T.Get("ffb"), AutoSize = true, Location = new Point(20, y + 4) });
            ffb = Combo(220, y, 90);
            ffb.Items.Add(new Choice("", T.Get("size.default")));
            for (int v = 100; v >= 0; v -= 10) ffb.Items.Add(new Choice(v.ToString(CultureInfo.InvariantCulture), v + "%"));
            ffb.SelectedIndexChanged += delegate { if (!quiet) { ffbPick = ((Choice)ffb.SelectedItem).Value; SetFeel("PS3_WHEEL_FFB", "ffb", ffbPick); } };
            Controls.Add(ffb);
            testFfb = new FlatButton(T.Get("ww.test"), Look.Panel, Look.NavHot) { Size = new Size(214, 28), Location = new Point(496, y) };
            testFfb.Click += delegate { TestFfb(); };
            Controls.Add(testFfb);
            y += 34;
            profNote = new Label { AutoSize = true, MaximumSize = new Size(960, 0), Location = new Point(20, y), ForeColor = Look.Dim, Font = fSmall, Visible = false };
            Controls.Add(profNote);
            y += 22;
            Controls.Add(new Label { Text = T.Get("ww.pname"), AutoSize = true, Location = new Point(20, y + 4) });
            nameBox = new TextBox { Location = new Point(220, y + 1), Width = 200, BackColor = Look.Panel, ForeColor = Look.Text, BorderStyle = BorderStyle.FixedSingle };
            Controls.Add(nameBox);
            var save = new FlatButton(T.Get("ww.psave"), Look.Panel, Look.NavHot) { Size = new Size(214, 28), Location = new Point(496, y) };
            save.Click += delegate { SaveProfile(); };
            Controls.Add(save);
            y += 44;
            var back = new FlatButton(T.Get("ww.back"), Look.Accent, Look.AccentHot) { Size = new Size(200, 32), Location = new Point(20, y) };
            back.Click += delegate { BackToBefore(); };
            Controls.Add(back);
            var clear = new FlatButton(T.Get("ww.clear"), Look.Panel, Look.NavHot) { Size = new Size(150, 32), Location = new Point(230, y) };
            clear.Click += delegate { ClearAll(); };
            Controls.Add(clear);
            var close = new FlatButton(T.Get("ww.close"), Look.Panel, Look.NavHot) { Size = new Size(110, 32), Location = new Point(870, y) };
            close.Click += delegate { Close(); };
            Controls.Add(close);
            y += 40;
            // three lines: the "Saved" line names what the profile holds (Holds)
            status = new Label { AutoSize = false, Size = new Size(960, 58), Location = new Point(20, y), ForeColor = Look.Dim, Font = fSmall };
            Controls.Add(status);
            ClientSize = new Size(1000, y + 62);

            KeyDown += delegate(object s, KeyEventArgs e)
            {
                if (e.KeyCode == System.Windows.Forms.Keys.Escape && waiting >= 0) { e.Handled = true; e.SuppressKeyPress = true; StopWait(T.Get("ww.cancelled")); }
            };
            Shown += delegate { try { int on = 1; DwmSetWindowAttribute(Handle, 20, ref on, 4); } catch { } };
            if (shot) { MadeUp(); listSeen = 1; }
            Reread();
            Say(T.Get("ww.ready"));
            timer = new System.Windows.Forms.Timer { Interval = 30 };
            timer.Tick += delegate { Tick(); };
            if (!shot)
            {
                reader = new WheelReader(delegate(string line) { owner.WheelLog(line); });
                reader.Start();
                timer.Start();
            }
            FormClosed += delegate
            {
                timer.Stop();
                if (reader != null) reader.Stop();
                fSmall.Dispose(); fTiny.Dispose(); fBold.Dispose();
            };
        }

        ComboBox Combo(int x, int y, int w)
        {
            return new ComboBox { DropDownStyle = ComboBoxStyle.DropDownList, FlatStyle = FlatStyle.Flat, BackColor = Look.Panel, ForeColor = Look.Text,
                                  Location = new Point(x, y), Width = w };
        }

        string Get(string k) { return shot ? "" : owner.WheelGet(k); }
        void Set(string k, string v) { if (!shot) owner.WheelSet(k, v); }
        void Say(string s) { status.Text = s ?? ""; }

        // The screenshot's stand-in: a base, its pedals on a USB of their own and an H-shifter, made up (nothing of this PC).
        void MadeUp()
        {
            var b = new DiDevice { Name = "Example Wheel Base", Vid = 0x1234, Pid = 0x0001, Type = 0x16, FF = true, Made = true, Ok = true, Buttons = 24, Povs = 1 };
            b.Present[0] = true; b.AxisName[0] = "X Axis";
            b.Axis[0] = 41000; b.Rest = new int[8]; b.Rest[0] = 32768;
            var p = new DiDevice { Name = "Example Pedals", Vid = 0x1234, Pid = 0x0002, Type = 0x1C, Made = true, Ok = true };
            for (int a = 0; a < 3; a++) { p.Present[a] = true; p.AxisName[a] = DInput.AxisNames[a] + " Axis"; }
            p.Rest = new int[8];
            p.Axis[0] = 0; p.Axis[1] = 21000; p.Axis[2] = 47000;
            var s = new DiDevice { Name = "Example H-Shifter", Vid = 0x1234, Pid = 0x0003, Type = 0x14, Made = true, Ok = true, Buttons = 8 };
            s.Btn[2] = true; s.Rest = new int[8];
            devs.Add(b); devs.Add(p); devs.Add(s);
            setup.PedalsFrom = "Example Pedals";
            setup.PedalAxis[0] = "Z"; setup.PedalAxis[1] = "Y";
            setup.ShifterFrom = "Example H-Shifter";
            setup.Buttons = "gear1=1,gear2=2,gear3=3,gear4=4,gear5=5,gear6=6,gearr=7";
            foreach (var d in devs) list.Items.Add(d);
        }

        // The switches and the wheel's profile as they are now, and the game's reading of them.
        void Reread()
        {
            quiet = true;
            try
            {
                Func<string, string> g = Get;
                if (!shot)
                {
                    // the wheel decides which profile counts, and its profile can't change which wheel it is
                    setup = WheelSetup.From(g, null);
                    wheel = WheelMath.GameWheel(devs, setup, g);
                    profFile = wheel != null ? owner.WheelProfileFile(wheel.Vid, wheel.Pid) : "";
                    prof = profFile != "" ? WheelSetup.ReadProfile(owner.WheelProfileText(profFile)) : null;
                    setup = WheelSetup.From(g, prof);
                }
                wheel = WheelMath.GameWheel(devs, setup, g);
                reads = WheelMath.Resolve(setup, devs, wheel);
                dz.Value = setup.DeadZone;
                Pick(range, Feel("PS3_WHEEL_RANGE", "range"), "°");
                Pick(ffb, Feel("PS3_WHEEL_FFB", "ffb"), "%");
                for (int p = 0; p < 3; p++) partInv[p].Checked = setup.PedalInv[p];
                for (int i = 0; i < 6; i++) partFrom[i].Text = FromText(i);
                bool feelInProf = prof != null && (prof.ContainsKey("range") || prof.ContainsKey("ffb"));
                profNote.Visible = feelInProf;
                if (feelInProf) profNote.Text = string.Format(T.Get("ww.inprofile"), "GT5\\controls\\" + profFile);
                testFfb.Enabled = wheel != null && wheel.FF;
                if (nameBox.Text == "" && prof != null) { string n; if (prof.TryGetValue("name", out n)) nameBox.Text = n; }
                if (shot && list.SelectedIndex < 0 && list.Items.Count > 1) list.SelectedIndex = 1;
                list.Invalidate();
            }
            finally { quiet = false; }
        }

        // Rotation and force feedback: the wheel's profile has the say when it has the line (input_layer.c), else the switch.
        string Feel(string sw, string line)
        {
            string v;
            if (prof != null && prof.TryGetValue(line, out v)) return Regex.Replace(v, @"[^0-9]", "");
            return Get(sw);
        }
        void SetFeel(string sw, string line, string value)
        {
            if (shot) return;
            if (prof != null && prof.ContainsKey(line)) EditProfile(profFile, line, value);
            else Set(sw, value);
            Reread();
        }

        void EditProfile(string file, string key, string value)
        {
            string text = owner.WheelProfileText(file);
            if (!filesBefore.ContainsKey(file)) filesBefore[file] = text;
            owner.WheelProfileWrite(file, WheelSetup.SetProfileLine(text, key, value));
        }

        // unit: "%" or "°". A value the list doesn't have (a profile's "ffb = 75", "range = 1440") is shown as itself, added
        // at the end as the Controls page's rows do (SelectValue), not as Default.
        static void Pick(ComboBox cb, string v, string unit)
        {
            v = v ?? "";
            for (int i = 0; i < cb.Items.Count; i++) if (((Choice)cb.Items[i]).Value == v) { cb.SelectedIndex = i; return; }
            if (v == "") { cb.SelectedIndex = 0; return; }
            cb.Items.Add(new Choice(v, v + unit));
            cb.SelectedIndex = cb.Items.Count - 1;
        }

        string DevName(DiDevice d) { return d == null ? T.Get("ww.notconn") : "\"" + d.Name + "\""; }

        // What a *_DEVICE switch names this controller by: its name, or its VID:PID (which the game matches as well)
        // when the name is empty (the switch would be empty: the wheel's own) or can't go through settings.bat and the
        // game's match unchanged (a letter outside plain ASCII; % " ! which a .bat line or the launcher's writer drops).
        static string MatchOf(DiDevice d)
        {
            string n = (d.Name ?? "").Trim();
            if (n == "") return d.VidPid;
            foreach (char c in n) if (c < 0x20 || c > 0x7E || c == '%' || c == '"' || c == '!') return d.VidPid;
            return n;
        }

        DiDevice ShifterDev()
        {
            string sf = setup.ShifterFrom.Trim().ToLowerInvariant();
            if (sf != "" && sf != "wheel") return WheelMath.Find(devs, setup.ShifterFrom, wheel);
            if (sf == "" && setup.ButtonsFrom != "" && setup.ButtonsFrom.Trim().ToLowerInvariant() != "wheel") return WheelMath.Find(devs, setup.ButtonsFrom, wheel);
            return wheel;
        }
        bool ShifterOwn() { string sf = setup.ShifterFrom.Trim().ToLowerInvariant(); return sf != "" && sf != "wheel"; }

        string FromText(int part)
        {
            if (part == 0)
            {
                if (wheel == null) return T.Get("ww.nowheel");
                return string.Format(T.Get("ww.axisof"), setup.Steer != "" ? setup.Steer : "X", DevName(wheel));
            }
            if (part <= 3)
            {
                int p = part - 1;
                var r = reads[p];
                if (setup.PedalAxis[p] == "none") return T.Get("ww.none");
                if (r.Note == "same") return T.Get("ww.clutchsame");
                if (r.Note == "mid") return T.Get("ww.clutchmid");
                if (r.Dev == null)
                {
                    int s = WheelMath.Source(setup, p, wheel);
                    string want = s < 0 ? "" : s == 3 ? setup.PedalsFrom : setup.PedalFrom[p];
                    return T.Get("ww.notconn") + (want != "" ? ": \"" + want + "\"" : "");
                }
                if (r.Axis < 0) return T.Get("ww.noaxis");
                string t = string.Format(T.Get("ww.axisof"), DInput.AxisNames[r.Axis], DevName(r.Dev));
                if (r.Split) t += ", " + T.Get("ww.split");
                if (!r.Named) t += " " + T.Get("ww.bydefault");
                if (setup.Curve[p]) t += " " + T.Get("ww.curve");
                return t;
            }
            if (part == 4)
            {
                DiDevice sd = ShifterDev();
                var nums = new List<string>();
                for (int g = 0; g < 7; g++)
                {
                    string v = WheelSetup.GetWord(setup.Buttons, GearWord[g]);
                    if (v != "") nums.Add((g < 6 ? (g + 1).ToString(CultureInfo.InvariantCulture) : "R") + "=" + v);
                }
                string head = sd == null ? T.Get("ww.notconn") + (setup.ShifterFrom != "" ? ": \"" + setup.ShifterFrom + "\"" : "") : DevName(sd);
                return head + ", " + (nums.Count > 0 ? string.Format(T.Get("ww.buttons"), string.Join(" ", nums.ToArray())) : T.Get("ww.gearsdefault"));
            }
            string hb = WheelSetup.GetWord(setup.Buttons, "circle");
            return hb == "" ? T.Get("ww.hbnone") : string.Format(T.Get("ww.hbset"), hb);
        }

        void DrawDevice(object sender, DrawItemEventArgs e)
        {
            if (e.Index < 0 || e.Index >= list.Items.Count) return;
            var d = (DiDevice)list.Items[e.Index];
            bool sel = (e.State & DrawItemState.Selected) != 0;
            using (var bg = new SolidBrush(sel ? Look.NavHot : Look.Panel)) e.Graphics.FillRectangle(bg, e.Bounds);
            var roles = new List<string>();
            if (d == wheel) roles.Add(T.Get("ww.role.wheel"));
            for (int p = 0; p < 3; p++) if (reads[p].Dev == d && d != wheel && reads[p].Axis >= 0) { roles.Add(T.Get("ww.role.pedals")); break; }
            if (ShifterOwn() && ShifterDev() == d) roles.Add(T.Get("ww.role.shifter"));
            string kind = d.Driving ? T.Get("ww.kind.wheel") : d.Gamepad ? T.Get("ww.kind.pad") : T.Get("ww.kind.other");
            using (var tb = new SolidBrush(Look.Text))
            using (var db = new SolidBrush(roles.Count > 0 ? Look.Blue : Look.Dim))
            {
                e.Graphics.DrawString(d.Name == "" ? "?" : d.Name, fBold, tb, new RectangleF(e.Bounds.X + 8, e.Bounds.Y + 4, e.Bounds.Width - 12, 20), oneLine);
                string line2 = d.VidPid.ToUpperInvariant() + "  ·  " + kind + (d.FF ? "  ·  " + T.Get("ww.ff") : "") + (roles.Count > 0 ? "  ·  " + string.Join(", ", roles.ToArray()) : "");
                e.Graphics.DrawString(line2, fSmall, db, new RectangleF(e.Bounds.X + 8, e.Bounds.Y + 24, e.Bounds.Width - 12, 18), oneLine);
            }
        }

        // The chosen controller, live: each axis the game can read (with where it rests), its buttons, its hat.
        void PaintLive(object sender, PaintEventArgs e)
        {
            var g = e.Graphics;
            var d = list.SelectedItem as DiDevice;
            using (var tb = new SolidBrush(Look.Text))
            using (var dim = new SolidBrush(Look.Dim))
            using (var bar = new SolidBrush(Look.Blue))
            using (var line = new SolidBrush(Look.Line))
            {
                if (d == null) { if (listSeen != 0) g.DrawString(devs.Count == 0 ? T.Get("ww.nodevices") : T.Get("ww.pick"), fSmall, dim, new RectangleF(12, 12, live.Width - 24, 60)); return; }
                if (d.Skipped) { g.DrawString(T.Get("ww.skipped"), fSmall, dim, new RectangleF(12, 12, live.Width - 24, 120)); return; }
                if (!d.Ok) { g.DrawString(T.Get("ww.noread"), fSmall, dim, new RectangleF(12, 12, live.Width - 24, 60)); return; }
                int y = 10;
                for (int a = 0; a < 8; a++)
                {
                    if (!d.Present[a]) continue;
                    string label = DInput.AxisNames[a] + (d.AxisName[a] != "" ? "   " + d.AxisName[a] : "");
                    g.DrawString(label, fSmall, tb, new RectangleF(10, y, 190, 18), oneLine);
                    g.FillRectangle(line, 205, y + 3, 300, 12);
                    g.FillRectangle(bar, 205, y + 3, (int)(300L * Math.Max(0, Math.Min(65535, d.Axis[a])) / 65535), 12);
                    if (d.Rest != null) g.FillRectangle(tb, 205 + (int)(299L * Math.Max(0, Math.Min(65535, d.Rest[a])) / 65535), y + 1, 2, 16);
                    g.DrawString(d.Axis[a].ToString(CultureInfo.InvariantCulture), fSmall, dim, 512, y);
                    y += 20;
                }
                if (y == 10) { g.DrawString(T.Get("ww.noaxes"), fSmall, dim, 10, y); y += 20; }
                y += 4;
                int n = Math.Min(128, Math.Max(d.Buttons, 0));
                if (n > 0)
                {
                    g.DrawString(T.Get("ww.btns"), fSmall, dim, 10, y);
                    int x0 = 100, x = x0;
                    for (int i = 0; i < n; i++)
                    {
                        if (x > 590) { x = x0; y += 20; }
                        var rr = new Rectangle(x, y + 1, 17, 17);
                        g.FillRectangle(d.Btn[i] ? bar : line, rr);
                        g.DrawString((i + 1).ToString(CultureInfo.InvariantCulture), fTiny, tb, rr, centred);
                        x += 20;
                    }
                    y += 24;
                }
                if (d.Povs > 0)
                {
                    int pov = d.Pov[0];
                    string hat = (pov & 0xFFFF) == 0xFFFF ? T.Get("ww.hat.none") : (pov / 100).ToString(CultureInfo.InvariantCulture) + "°";
                    g.DrawString(T.Get("ww.hat") + " " + hat, fSmall, dim, 10, y);
                }
            }
        }

        // What the game will see for that part, live.
        void PaintSee(int part, Graphics g)
        {
            var b = partSee[part].ClientRectangle;
            using (var bar = new SolidBrush(Look.Blue))
            using (var tb = new SolidBrush(Look.Text))
            {
                if (part == 0)
                {
                    if (wheel == null || !wheel.Ok) return;
                    int ax = Array.IndexOf(DInput.AxisNames, setup.Steer != "" ? setup.Steer : "X");
                    if (ax < 0 || !wheel.Present[ax]) return;
                    float s = WheelMath.Steer(wheel.Axis[ax]);
                    int mid = b.Width / 2, w = (int)(Math.Min(1f, Math.Abs(s)) * mid);
                    g.FillRectangle(bar, s < 0 ? mid - w : mid, 0, w, b.Height);
                    g.FillRectangle(tb, mid, 0, 1, b.Height);
                    return;
                }
                if (part <= 3)
                {
                    float v = WheelMath.Pedal(reads[part - 1], setup.DeadZone);
                    g.FillRectangle(bar, 0, 0, (int)(v * b.Width), b.Height);
                    g.DrawString((int)Math.Round(v * 100) + "%", fSmall, tb, 4, 3);
                    return;
                }
                if (part == 4)
                {
                    string gear = "N";
                    DiDevice sd = ShifterDev();
                    bool own = ShifterOwn();
                    if (sd != null && sd.Ok && !(own && sd.Buttons > 0 && sd.Buttons <= 3))
                        for (int gi = 0; gi < 7; gi++)
                        {
                            string v = WheelSetup.GetWord(setup.Buttons, GearWord[gi]);
                            int n;
                            if (v == "") n = own ? gi + 1 : 13 + gi;   // the game's defaults: a shifter's own 1-7; on the wheel, 13-19
                            else if (!int.TryParse(v, out n)) continue;
                            if (n >= 1 && n <= 128 && sd.Btn[n - 1]) gear = gi < 6 ? (gi + 1).ToString(CultureInfo.InvariantCulture) : "R";
                        }
                    g.DrawString(T.Get("ww.gear") + " " + gear, fSmall, tb, 4, 3);
                    return;
                }
                string hb = WheelSetup.GetWord(setup.Buttons, "circle");
                bool onSh = hb.StartsWith("s");
                int hn;
                if (hb == "" || !int.TryParse(onSh ? hb.Substring(1) : hb, out hn) || hn < 1 || hn > 128) return;
                DiDevice hd = onSh ? ShifterDev()
                            : setup.ButtonsFrom != "" && setup.ButtonsFrom.Trim().ToLowerInvariant() != "wheel" ? WheelMath.Find(devs, setup.ButtonsFrom, wheel) : wheel;
                if (hd != null && hd.Ok && hd.Btn[hn - 1]) g.FillRectangle(bar, b);
            }
        }

        // ---- showing every 30 ms what the helper read last ([wheelreader]); one plugged in or out shows up in its next list ----
        void Tick()
        {
            if (reader.ListNo != listSeen) { listSeen = reader.ListNo; NewList(); }
            bool restNew = false;
            foreach (var d in devs) { bool had = d.Rest != null; reader.Read(d); if (!had && d.Rest != null) restNew = true; }
            if (restNew) Reread();   // a split or a middle-resting clutch is decided where the axes rest
            if (reader.Failed && !readEnded) { readEnded = true; waiting = -1; Say(T.Get("ww.readend")); }
            if (waiting >= 0) Watch();
            live.Invalidate();
            foreach (var p in partSee) p.Invalidate();
        }

        void NewList()
        {
            var keep = new Dictionary<Guid, DiDevice>();
            foreach (var d in devs) keep[d.Inst] = d;
            var next = new List<DiDevice>();
            foreach (var n in reader.Devices())
            {
                DiDevice d;
                if (keep.TryGetValue(n.Inst, out d)) { d.Take(n); next.Add(d); } else next.Add(n);
            }
            var sel = list.SelectedItem as DiDevice;
            devs.Clear(); devs.AddRange(next);
            list.Items.Clear();
            foreach (var d in devs) list.Items.Add(d);
            Reread();
            int at = sel != null ? devs.IndexOf(sel) : -1;
            if (at < 0 && wheel != null) at = devs.IndexOf(wheel);
            if (at < 0 && devs.Count > 0) at = 0;
            list.SelectedIndex = at;
            if (devs.Count == 0 && waiting < 0) Say(reader.Error != "" ? T.Get("ww.nodi") : T.Get("ww.nodevices"));
        }

        // ---- "Set": wait for that part to move ----
        void StartWait(int part)
        {
            if (shot) return;
            if (owner.GameIsRunning()) { Say(T.Get("ww.gamerunning")); return; }
            waiting = part; gearStep = 0; gearDev = null;
            waitUntil = DateTime.Now.AddSeconds(part == 4 ? 30 : 15);
            Snapshot();
            Say(T.Get(part == 0 ? "ww.wait.steer" : part <= 3 ? "ww.wait.pedal" : part == 4 ? "ww.wait.gear1" : "ww.wait.hb"));
        }

        void Snapshot()
        {
            baseAxes.Clear(); baseBtns.Clear();
            foreach (var d in devs) if (d.Ok) { baseAxes[d] = (int[])d.Axis.Clone(); baseBtns[d] = (bool[])d.Btn.Clone(); }
        }

        void StopWait(string why) { waiting = -1; Say(why); }

        // A button pressed since the snapshot (not one already held then), else -1.
        int Pressed(out DiDevice on)
        {
            on = null;
            foreach (var d in devs)
            {
                bool[] b;
                if (!d.Ok || !baseBtns.TryGetValue(d, out b)) continue;
                for (int i = 0; i < 128; i++) if (d.Btn[i] && !b[i]) { on = d; return i; }
                for (int i = 0; i < 128; i++) if (!d.Btn[i]) b[i] = false;   // let go: a new press counts
            }
            return -1;
        }

        void Watch()
        {
            if (DateTime.Now > waitUntil) { StopWait(T.Get("ww.timeout")); return; }
            int part = waiting;
            if (part <= 3)
            {
                int axis, from;
                DiDevice d = WheelMath.Moved(devs, baseAxes, part == 0 ? 0.08f : 0.3f, out axis, out from);
                if (d == null) return;
                if (part == 0) TakeSteer(d, axis); else TakePedal(part - 1, d, axis, from);
                return;
            }
            DiDevice on;
            int btn = Pressed(out on);
            if (btn < 0) return;
            if (part == 5) { TakeHandbrake(on, btn); return; }
            // the shifter: 1st to 6th and reverse, all from one device
            if (gearDev != null && on != gearDev) { Say(string.Format(T.Get("ww.gearother"), on.Name, gearDev.Name)); Snapshot(); return; }
            if (gearDev == null)
            {
                gearDev = on;
                string bf = setup.ButtonsFrom.Trim().ToLowerInvariant();
                Set("PS3_WHEEL_SHIFTER_DEVICE", on == wheel ? (bf != "" && bf != "wheel" ? "wheel" : "") : MatchOf(on));
                if (on != wheel && on.Buttons > 0 && on.Buttons <= 3)
                {
                    // wheel_host_win.c xd_open: 3 buttons or fewer on a shifter of its own = paddles
                    Reread();
                    StopWait(string.Format(T.Get("ww.paddles"), on.Name));
                    return;
                }
            }
            Set("PS3_WHEEL_BUTTONS", WheelSetup.SetWord(Get("PS3_WHEEL_BUTTONS"), GearWord[gearStep], (btn + 1).ToString(CultureInfo.InvariantCulture)));
            gearStep++;
            Snapshot();
            Reread();
            if (gearStep >= 7) { StopWait(T.Get("ww.gearsdone")); return; }
            waitUntil = DateTime.Now.AddSeconds(20);
            Say(string.Format(T.Get("ww.wait.gearn"), gearStep < 6 ? (gearStep + 1).ToString(CultureInfo.InvariantCulture) : T.Get("ww.reverse")));
        }

        void TakeSteer(DiDevice d, int axis)
        {
            if (d != wheel) Set("PS3_WHEEL", d.VidPid);   // that controller becomes the wheel, by its VID:PID (PS3_WHEEL's match)
            Set("PS3_WHEEL_STEER", axis == 0 ? "" : DInput.AxisNames[axis]);
            Reread();
            StopWait(string.Format(T.Get("ww.got"), T.Get("ww.steer"), string.Format(T.Get("ww.axisof"), DInput.AxisNames[axis], DevName(d))));
        }

        void TakePedal(int p, DiDevice d, int axis, int from)
        {
            int rest = d.Rest != null ? d.Rest[axis] : from;
            int pressed = d.Axis[axis];
            string where;   // the pedal's device switch: the wheel's own, the pedals' device already set, or a device of its own
            if (d == wheel) where = setup.PedalsFrom.Trim() != "" && setup.PedalsFrom.Trim().ToLowerInvariant() != "wheel" ? "wheel" : "";
            else if (setup.PedalsFrom.Trim() != "" && WheelMath.Find(devs, setup.PedalsFrom, wheel) == d) where = "";
            else where = MatchOf(d);
            Set(WheelSetup.PedalKey[p], where);
            setup.PedalAxis[p] = DInput.AxisNames[axis];
            if (p < 2 && WheelMath.RestsMid(rest))
            {
                // combined pedals: one axis resting in the middle, the throttle on one side and the brake on the other; the
                // game splits it (pedals_decide). Both are named on it, the throttle reversed when it is the upper side.
                int o = 1 - p;
                Set(WheelSetup.PedalKey[o], where);
                setup.PedalAxis[o] = DInput.AxisNames[axis];
                setup.PedalInv[0] = WheelMath.ThrottleInvCombined(p, rest, pressed);
                setup.PedalInv[1] = false;
            }
            else setup.PedalInv[p] = WheelMath.NeedsInv(rest, pressed);
            Set("PS3_WHEEL_PEDALS", setup.PedalsWords());
            Reread();
            string how = string.Format(T.Get("ww.axisof"), DInput.AxisNames[axis], DevName(d)) + (setup.PedalInv[p] ? ", " + T.Get("ww.inv").ToLowerInvariant() : "");
            StopWait(string.Format(T.Get("ww.got"), T.Get(PartKey[p + 1]), how));
        }

        void TakeHandbrake(DiDevice d, int btn)
        {
            string bf = setup.ButtonsFrom.Trim().ToLowerInvariant();
            DiDevice buttons = bf != "" && bf != "wheel" ? WheelMath.Find(devs, setup.ButtonsFrom, wheel) : wheel;
            DiDevice shifter = ShifterOwn() ? ShifterDev() : null;
            string v;
            if (d == buttons) v = (btn + 1).ToString(CultureInfo.InvariantCulture);
            else if (d == shifter) v = "s" + (btn + 1).ToString(CultureInfo.InvariantCulture);   // [paddles] "s<N>": the shifter's button
            else { StopWait(string.Format(T.Get("ww.hbother"), d.Name)); return; }
            Set("PS3_WHEEL_BUTTONS", WheelSetup.SetWord(Get("PS3_WHEEL_BUTTONS"), "circle", v));
            Reread();
            StopWait(string.Format(T.Get("ww.got"), T.Get("ww.handbrake"), string.Format(T.Get("ww.button"), btn + 1, DevName(d))));
        }

        void SetInv(int p, bool on)
        {
            if (setup.PedalAxis[p] == "" || setup.PedalAxis[p] == "none")
            {
                // reversing a pedal the game reads by default: its axis is named as it is read now
                if (reads[p].Axis < 0) { Reread(); return; }
                setup.PedalAxis[p] = DInput.AxisNames[reads[p].Axis];
            }
            setup.PedalInv[p] = on;
            Set("PS3_WHEEL_PEDALS", setup.PedalsWords());
            Reread();
        }

        // "None" (a pedal: no such pedal; the shifter: the wheel's own gears again; the handbrake: no button), "Automatic"
        // (steering: the wheel the game finds, on X)
        void Clear(int part)
        {
            if (shot) return;
            waiting = -1;
            if (part == 0) { Set("PS3_WHEEL_STEER", ""); if (Get("PS3_WHEEL").Trim().ToLowerInvariant() != "off") Set("PS3_WHEEL", ""); }
            else if (part <= 3)
            {
                int p = part - 1;
                setup.PedalAxis[p] = "none"; setup.PedalInv[p] = false;
                Set(WheelSetup.PedalKey[p], "");
                Set("PS3_WHEEL_PEDALS", setup.PedalsWords());
            }
            else if (part == 4)
            {
                Set("PS3_WHEEL_SHIFTER_DEVICE", "");
                string w = Get("PS3_WHEEL_BUTTONS");
                foreach (string g in GearWord) w = WheelSetup.SetWord(w, g, "");
                Set("PS3_WHEEL_BUTTONS", w);
            }
            else Set("PS3_WHEEL_BUTTONS", WheelSetup.SetWord(Get("PS3_WHEEL_BUTTONS"), "circle", ""));
            Reread();
            Say(T.Get("ww.cleared"));
        }

        void BackToBefore()
        {
            if (shot) return;
            waiting = -1;
            foreach (var kv in before) Set(kv.Key, kv.Value);
            foreach (var kv in filesBefore) owner.WheelProfileWrite(kv.Key, kv.Value);   // null: the window made it, so it goes
            filesBefore.Clear();
            rangePick = ffbPick = null;
            Reread();
            Say(T.Get("ww.backdone"));
        }

        void ClearAll()
        {
            if (shot) return;
            if (MessageBox.Show(this, T.Get("ww.clear.ask"), T.Get("ww.title"), MessageBoxButtons.OKCancel, MessageBoxIcon.None) != DialogResult.OK) return;
            waiting = -1;
            foreach (string k in WheelSetup.Switches) Set(k, "");
            Reread();
            Say(T.Get("ww.cleared.all"));
        }

        void TestFfb()
        {
            if (shot || wheel == null) return;
            if (owner.GameIsRunning()) { Say(T.Get("ww.gamerunning")); return; }
            if (wheel.Skipped) { Say(T.Get("ww.skipped")); return; }
            // gentle: 15 % of the wheel's full force at most (a direct-drive base's full force is a lot), less with a lower strength
            int set, pct = 15;
            if (int.TryParse(Feel("PS3_WHEEL_FFB", "ffb"), out set)) pct = Math.Max(3, Math.Min(15, set * 15 / 100));
            if (set <= 0 && Feel("PS3_WHEEL_FFB", "ffb") != "") { Say(T.Get("ww.ffbzero")); return; }   // the game sends nothing then
            Say(T.Get("ww.testing")); status.Refresh();
            string r = reader.Push(wheel, pct);
            Say(r == "" ? T.Get("ww.tested") : r == "busy" ? T.Get("ww.ffbbusy") : r == "nofx" ? T.Get("ww.nofx") : r == "stopped" ? T.Get("ww.pushstop") : T.Get("ww.nofx") + " (" + r + ")");
        }

        // The wheel's setup as its profile in GT5\controls (Controls > Profiles' format, which shares it with Export... and
        // Import...): the axes, the gears and the handbrake button, and rotation and force feedback when picked in this
        // window (ProfileLines). Which controller the
        // pedals and the shifter come from stays in the switches: a profile has no line for that.
        void SaveProfile()
        {
            if (shot) return;
            if (wheel == null) { Say(T.Get("ww.nowheel")); return; }
            string name = Regex.Replace(nameBox.Text ?? "", @"[\r\n#]", " ").Trim();
            if (name == "") name = Regex.Replace(wheel.Name ?? "", @"[\r\n#]", " ").Trim();
            string file = owner.WheelProfileFileOwn(wheel.Vid, wheel.Pid);
            string text = file != "" ? owner.WheelProfileText(file) : null;
            if (file == "") file = owner.WheelProfileNewName(wheel.Vid, wheel.Pid);
            if (!filesBefore.ContainsKey(file)) filesBefore[file] = text;
            // A new profile of this wheel's own takes the place of the one for every wheel the game used for it until now
            // (profFile): it starts as a copy of that one, so its other lines (buttons, curves) still count for this wheel.
            if (text == null && profFile != "" && !string.Equals(profFile, file, StringComparison.OrdinalIgnoreCase))
                text = owner.WheelProfileText(profFile);
            string t = text ?? "# GT5 Recomp: a profile made in the launcher's Wheel and pedals window. The game reads it when it starts.\n";
            t = WheelSetup.SetProfileLine(t, "device", string.Format("wheel {0:x4}:{1:x4}", wheel.Vid, wheel.Pid));
            t = WheelSetup.SetProfileLine(t, "name", name);
            foreach (var kv in ProfileLines()) t = WheelSetup.SetProfileLine(t, kv.Key, kv.Value);
            Say(owner.WheelProfileWrite(file, t) ? Holds(file, WheelSetup.ReadProfile(t)) : T.Get("ww.psavefail"));
            Reread();
        }

        // The "Saved" line: what the profile now holds, and whether its rotation and force feedback count over the
        // Controls page's two rows (input_layer.c: a profile's line wins over the switch).
        static string Holds(string file, Dictionary<string, string> p)
        {
            Func<string, bool> any = delegate(string start) { foreach (string k in p.Keys) if (k.StartsWith(start, StringComparison.Ordinal)) return true; return false; };
            var w = new List<string>();
            if (p.ContainsKey("steer")) w.Add(T.Get("ww.ph.steer"));
            if (p.ContainsKey("throttle") || p.ContainsKey("brake") || p.ContainsKey("clutch")) w.Add(T.Get("ww.ph.pedals"));
            if (any("button ")) w.Add(T.Get("ww.ph.buttons"));
            if (any("curve ")) w.Add(T.Get("ww.ph.curves"));
            bool feel = p.ContainsKey("range") || p.ContainsKey("ffb");
            if (p.ContainsKey("range")) w.Add(T.Get("ww.ph.range"));
            if (p.ContainsKey("ffb")) w.Add(T.Get("ww.ph.ffb"));
            return string.Format(T.Get("ww.psaved"), file, string.Join(T.Zh ? "、" : ", ", w.ToArray())) + " " +
                   T.Get(feel ? "ww.psaved.feel" : "ww.psaved.nofeel");
        }

        List<KeyValuePair<string, string>> ProfileLines()
        {
            var l = new List<KeyValuePair<string, string>>();
            Action<string, string> add = delegate(string k, string v) { l.Add(new KeyValuePair<string, string>(k, v)); };
            add("steer", (setup.Steer != "" ? setup.Steer : "X").ToLowerInvariant());
            for (int p = 0; p < 3; p++)
                if (setup.PedalAxis[p] != "")
                    add(WheelSetup.PedalWord[p], setup.PedalAxis[p] == "none" ? "none" : setup.PedalAxis[p].ToLowerInvariant() + (setup.PedalInv[p] ? " inverted" : ""));
            for (int g = 0; g < 7; g++)
            {
                string v = WheelSetup.GetWord(setup.Buttons, GearWord[g]);
                if (v != "") add("button " + GearWord[g], v);
            }
            string hb = WheelSetup.GetWord(setup.Buttons, "circle");
            if (hb != "") add("button circle", hb);
            // Rotation and force feedback only when picked in this window: a profile line wins over the Controls page's
            // rows at every start, so copying the switches in would quietly take those rows away. A line the profile
            // already has stays in the saved text as it is (SaveProfile sets only these lines).
            if (!string.IsNullOrEmpty(rangePick)) add("range", rangePick);
            if (!string.IsNullOrEmpty(ffbPick)) add("ffb", ffbPick);
            return l;
        }

        // --screenshot: the window with its made-up controllers (launcher_wheel.png).
        public static void Screenshot(LauncherForm owner, string dir)
        {
            using (var f = new WheelForm(owner, true))
            {
                f.StartPosition = FormStartPosition.Manual; f.Location = new Point(-4000, -4000);
                f.Show(); Application.DoEvents();
                using (var bmp = new Bitmap(f.Width, f.Height))
                {
                    f.DrawToBitmap(bmp, new Rectangle(0, 0, f.Width, f.Height));
                    bmp.Save(Path.Combine(dir, "launcher_wheel.png"), System.Drawing.Imaging.ImageFormat.Png);
                }
                f.Close();
            }
        }
    }

    partial class LauncherForm
    {
        // [wheelwin] The Wheel and pedals window's way to the switches (written at once, as every row) and to the profiles.
        internal string WheelGet(string k) { return S != null ? S.Get(k) : ""; }
        internal void WheelLog(string line) { ProblemReport.Log(P, line); }
        internal void WheelSet(string k, string v)
        {
            if (S == null || S.Get(k) == (v ?? "")) return;
            S.Set(k, v ?? "");
            SaveQuiet();
        }

        // The profile the game takes for this wheel: its own (by vid:pid), else one for every wheel; "" = none.
        internal string WheelProfileFile(int vid, int pid)
        {
            string own = WheelProfileFileOwn(vid, pid);
            if (own != "") return own;
            foreach (var f in ProfFiles())
            {
                bool w, any; int v, pd; string nm;
                if (ProfDeviceOf(f, out w, out any, out v, out pd, out nm) && w && any) return f;
            }
            return "";
        }
        internal string WheelProfileFileOwn(int vid, int pid)
        {
            foreach (var f in ProfFiles())
            {
                bool w, any; int v, pd; string nm;
                if (ProfDeviceOf(f, out w, out any, out v, out pd, out nm) && w && !any && v == vid && pd == pid) return f;
            }
            return "";
        }
        internal string WheelProfileNewName(int vid, int pid)
        {
            string b = string.Format("wheel_{0:x4}_{1:x4}", vid, pid), f = b + ".txt";
            for (int i = 2; File.Exists(Path.Combine(ProfDir(), f)); i++) f = b + "_" + i + ".txt";
            return f;
        }
        internal string WheelProfileText(string file)
        {
            try { string p = Path.Combine(ProfDir(), file); return File.Exists(p) ? File.ReadAllText(p) : null; } catch { return null; }
        }
        // text null: the file goes (one this window made, on Back to how it was)
        internal bool WheelProfileWrite(string file, string text)
        {
            try
            {
                string p = Path.Combine(ProfDir(), file);
                if (text == null) { if (File.Exists(p)) File.Delete(p); return true; }
                Directory.CreateDirectory(ProfDir());
                File.WriteAllText(p, text, new UTF8Encoding(false));
                return true;
            }
            catch { return false; }
        }

        void OpenWheelWindow()
        {
            ReloadSettings();
            using (var f = new WheelForm(this, false)) f.ShowDialog(this);
            WheelHintSeen();
            RefreshControls();
        }

        // Controls page: the button to the window.
        int AddWheelWindowRow(Panel p, int y)
        {
            var b = new FlatButton(T.Get("ww.open"), Look.Panel, Look.NavHot) { Size = new Size(240, 32), Location = new Point(0, y) };
            b.Click += delegate { OpenWheelWindow(); };
            p.Controls.Add(b);
            var help = new Label { Text = T.Get("ww.open.help"), ForeColor = Look.Dim, Font = Look.F(9f, FontStyle.Regular), Location = new Point(252, y + 2),
                                   MaximumSize = new Size(460, 0), AutoSize = true };
            p.Controls.Add(help);
            return y + Math.Max(40, help.PreferredHeight + 10);
        }

        // ---- The Play page's line, said once: a wheel is connected and nothing of a wheel was ever set up. Looked for
        // once a launcher start, on a pool thread through winmm (as Controls > Profiles lists devices), never in the
        // off-screen render. Remembered in .gt5\wheel-hint-seen.txt as soon as it shows. ----
        static int wheelHintLooked;
        string WheelHintFile() { return Path.Combine(P.Root ?? P.Gt5, ".gt5", "wheel-hint-seen.txt"); }
        void WheelHintSeen()
        {
            try { string f = WheelHintFile(); Directory.CreateDirectory(Path.GetDirectoryName(f)); if (!File.Exists(f)) File.WriteAllText(f, DateTime.Now.ToString("yyyy-MM-dd") + "\n"); } catch { }
        }
        bool WheelSetUpBefore()
        {
            if (S == null) return true;
            string w = S.Get("PS3_WHEEL").Trim().ToLowerInvariant();
            if (w == "off" || w == "0" || w == "no") return true;
            foreach (string k in WheelSetup.Switches) if (k != "PS3_WHEEL" && S.Get(k).Trim() != "") return true;
            foreach (var f in ProfFiles())
            {
                bool wh, any; int v, pd; string nm;
                if (ProfDeviceOf(f, out wh, out any, out v, out pd, out nm) && wh) return true;
            }
            return false;
        }

        void AddWheelHintLine(Panel p, int y)
        {
            var line = new Label { ForeColor = Look.Text, AutoSize = true, Location = new Point(0, y + 6), MaximumSize = new Size(480, 0), Font = Look.F(10f, FontStyle.Regular), Visible = false };
            var open = new FlatButton(T.Get("ww.open"), Look.Panel, Look.NavHot) { Location = new Point(490, y), Size = new Size(210, 32), Visible = false };
            open.Click += delegate { line.Visible = open.Visible = false; OpenWheelWindow(); };
            p.Controls.Add(line); p.Controls.Add(open);
            if (Program.Screenshot || Interlocked.Exchange(ref wheelHintLooked, 1) != 0) return;
            if (File.Exists(WheelHintFile()) || WheelSetUpBefore()) return;
            ThreadPool.QueueUserWorkItem(delegate
            {
                string found = null;
                try
                {
                    int n = joyGetNumDevs();
                    for (int i = 0; i < n && i < 16 && found == null; i++)
                    {
                        var pos = new JoyInfoEx { dwSize = Marshal.SizeOf(typeof(JoyInfoEx)), dwFlags = 0xFF };
                        var caps = new JoyCaps();
                        if (joyGetPosEx(i, ref pos) != 0) continue;
                        if (joyGetDevCaps(new IntPtr(i), ref caps, Marshal.SizeOf(typeof(JoyCaps))) != 0) continue;
                        string name = JoyName(caps);
                        if (LooksLikeWheel(name, caps.wMid, caps.wPid)) found = name;
                    }
                }
                catch { }
                if (found == null) return;
                // The Play page is built in the launcher's constructor, before its window exists: BeginInvoke then
                // throws (and the line was lost for good). Wait for the window, a minute at most.
                for (int i = 0; i < 600 && !IsHandleCreated && !IsDisposed; i++) Thread.Sleep(100);
                try
                {
                    BeginInvoke((Action)delegate
                    {
                        if (line.IsDisposed) return;
                        line.Text = string.Format(T.Get("ww.hint"), found);
                        line.Visible = open.Visible = true;
                        WheelHintSeen();
                    });
                }
                catch { }
            });
        }

        // --screenshot: the window, and the Play page's line as it shows with a made-up wheel (launcher_wheel_hint.png)
        void WheelShots(string dir)
        {
            WheelForm.Screenshot(this, dir);
            using (var host = new Form { FormBorderStyle = FormBorderStyle.None, StartPosition = FormStartPosition.Manual, Location = new Point(-4000, -4000),
                                         ClientSize = new Size(720, 44), BackColor = Look.Bg, ForeColor = Look.Text, ShowInTaskbar = false })
            {
                var line = new Label { ForeColor = Look.Text, AutoSize = true, Location = new Point(0, 6), MaximumSize = new Size(480, 0), Font = Look.F(10f, FontStyle.Regular),
                                       Text = string.Format(T.Get("ww.hint"), "Example Wheel Base") };
                var open = new FlatButton(T.Get("ww.open"), Look.Panel, Look.NavHot) { Location = new Point(490, 0), Size = new Size(210, 32) };
                host.Controls.Add(line); host.Controls.Add(open);
                host.Show(); Application.DoEvents();
                host.ClientSize = new Size(720, Math.Max(44, line.PreferredHeight + 14));
                Application.DoEvents();
                using (var bmp = new Bitmap(host.Width, host.Height))
                {
                    host.DrawToBitmap(bmp, new Rectangle(0, 0, host.Width, host.Height));
                    bmp.Save(Path.Combine(dir, "launcher_wheel_hint.png"), System.Drawing.Imaging.ImageFormat.Png);
                }
                host.Close();
            }
        }
    }
}
