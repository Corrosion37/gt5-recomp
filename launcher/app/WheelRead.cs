// Reading the game controllers: DirectInput 8, in a process of its own that the launcher starts (--wheel-reader).
using System;
using System.Collections.Generic;
using System.Diagnostics;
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
}
