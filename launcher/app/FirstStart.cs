// What suits this PC at the first start.
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Diagnostics.Eventing.Reader;
using System.Globalization;
using System.IO;
using System.Net;
using System.Reflection;
using System.Runtime.InteropServices;
using System.Text;
using System.Text.RegularExpressions;
using System.Threading;
using System.Web.Script.Serialization;

namespace Gt5Launcher
{
    // What the rules know about a PC, as plain values.
    class TunePc
    {
        public string Cpu = "", Gpu = "";
        public int Cores, Threads, Mhz, VramMb, ScreenW, ScreenH, ScreenHz;
        public bool Avx2 = true;
        public bool AutoDetailOk = true;       // Automatic detail isn't missing on this game version
    }

    static class TuneRules
    {
        const RegexOptions I = RegexOptions.IgnoreCase | RegexOptions.CultureInvariant;

        // How fast one core of this processor runs the game, an i5-9400F = 100, from its name (the rated clock only for
        // a name it doesn't know). Rough on purpose: it picks a step, the last drive's numbers correct it.
        public static int CpuIndex(string name, int mhz)
        {
            string n = Regex.Replace(name ?? "", @"\((R|TM)\)", "", I);
            Match m;
            // Steam Deck (Zen 2 at 3.5 GHz)
            if (Regex.IsMatch(n, @"AMD Custom APU (0405|0932)", I)) return 85;
            m = Regex.Match(n, @"Ryzen\s+(?:AI\s+)?(?:\d+\s+)?(?:PRO\s+)?(?:HX\s+)?(\d)(\d)(\d)(\d?)([A-Z0-9]*)", I);
            if (m.Success && n.IndexOf("Threadripper", StringComparison.OrdinalIgnoreCase) < 0)
            {
                int a = m.Groups[1].Value[0] - '0', c = m.Groups[3].Value[0] - '0';
                string suf = m.Groups[5].Value.ToUpperInvariant();
                bool ai = Regex.IsMatch(n, @"Ryzen\s+AI", I) || m.Groups[4].Value == "";
                double zen;   // one Zen 2 core = 100
                if (ai) zen = 170;
                else if (a == 1) zen = 75;
                else if (a == 2) zen = 82;
                else if (a == 3) zen = suf.StartsWith("G") || suf.StartsWith("U") || suf.StartsWith("H") ? 82 : 100;
                else if (a == 4) zen = 100;
                else if (a == 5) zen = suf.StartsWith("U") && c == 0 ? 100 : 125;
                else if (a == 6) zen = 130;
                else if (a == 7) zen = suf == "" || suf.StartsWith("X") ? 155 : c <= 2 ? 100 : c == 3 ? 125 : 155;
                else if (a == 8) zen = 155;
                else zen = 170;
                if (suf.Contains("X3D")) zen *= 1.12;
                if (suf.StartsWith("U")) zen *= 0.8;
                else if (suf.StartsWith("H")) zen *= 0.92;
                return (int)Math.Round(zen);
            }
            if (Regex.IsMatch(n, @"Threadripper", I)) return 110;
            if (Regex.IsMatch(n, @"\bFX-|\bA\d+-\d|Phenom|Athlon\s+(II|X\d)|Opteron", I)) return 50;
            if (Regex.IsMatch(n, @"Athlon", I)) return 70;
            // Intel Core Ultra (Meteor / Lunar Lake 1xx, Arrow Lake 2xx)
            m = Regex.Match(n, @"Core\s+Ultra\s+\d\s+(\d)(\d\d)([A-Z]*)", I);
            if (m.Success)
            {
                double v = m.Groups[1].Value == "1" ? 140 : 160;
                string suf = m.Groups[3].Value.ToUpperInvariant();
                if (suf.StartsWith("U") || suf.StartsWith("V")) v *= 0.85; else if (suf.StartsWith("H")) v *= 0.92;
                return (int)Math.Round(v);
            }
            m = Regex.Match(n, @"\bi[3579]-?\s*(\d{3,5})([A-Z]*)(\d?)", I);
            if (m.Success)
            {
                string d = m.Groups[1].Value, suf = (m.Groups[2].Value + m.Groups[3].Value).ToUpperInvariant();
                int gen = d.Length == 5 ? int.Parse(d.Substring(0, 2)) : d.Length == 4 && d[0] == '1' ? int.Parse(d.Substring(0, 2))
                        : d.Length == 4 ? d[0] - '0' : 1;
                int[] byGen = { 50, 50, 60, 65, 75, 78, 85, 90, 95, 100, 103, 120, 140, 155, 158 };
                double v = byGen[Math.Max(0, Math.Min(byGen.Length - 1, gen))];
                if (Regex.IsMatch(suf, @"^(U|Y|G\d|P)")) v *= 0.8;
                else if (suf.StartsWith("H")) v *= 0.92;
                else if (suf.StartsWith("T")) v *= 0.9;
                return (int)Math.Round(v);
            }
            m = Regex.Match(n, @"Xeon.*?E[357]-\d{4}\w*\s*v(\d)", I);
            if (m.Success)
            {
                int[] byV = { 60, 60, 65, 75, 78, 85, 90 };
                int v = int.Parse(m.Groups[1].Value);
                return byV[Math.Max(0, Math.Min(byV.Length - 1, v))] - (Regex.IsMatch(n, @"E[57]-", I) ? 8 : 0);
            }
            if (Regex.IsMatch(n, @"Xeon.*?E[357]-\d{4}", I)) return 60;                 // the first ones had no "v"
            if (Regex.IsMatch(n, @"Xeon.*?\b(W-\d{4,5}|w[579]-)", I)) return 110;
            if (Regex.IsMatch(n, @"Xeon", I)) return 80;
            if (Regex.IsMatch(n, @"Pentium.*G\d{4}|Pentium\s+Gold", I)) return 85;
            if (Regex.IsMatch(n, @"Celeron|Pentium|Atom|Intel\s+Processor\s+N\d|\bN\d{3}\b", I)) return 55;
            if (mhz > 0) return Math.Max(50, Math.Min(150, mhz / 36));
            return 90;
        }

        // 0 very light work only ... 4 plenty. Threads count too: the game keeps about six busy.
        public static int CpuTier(TunePc pc)
        {
            int idx = CpuIndex(pc.Cpu, pc.Mhz);
            if (!pc.Avx2) idx = Math.Min(idx, 85);   // a processor without AVX2 runs the game's slower build
            int th = pc.Threads > 0 ? pc.Threads : 4, co = pc.Cores > 0 ? pc.Cores : Math.Max(1, th / 2);
            if (th < 4 || co < 2 || idx < 70) return 0;
            if (co <= 4 && idx < 85) return 0;
            if (co <= 4 || th <= 6 || idx < 95) return 1;
            if (idx < 115) return 2;
            if (idx < 145) return 3;
            return 4;
        }

        // 0 integrated or very old ... 4 high end, from the name; the card's own memory where the name says nothing.
        public static int GpuTier(TunePc pc)
        {
            string n = (pc.Gpu ?? "").Trim();
            int mb = pc.VramMb;
            Match m;
            if (n == "") return mb >= 8192 ? 3 : mb >= 6144 ? 2 : mb >= 3072 ? 1 : mb > 0 ? 0 : 1;
            bool laptop = Regex.IsMatch(n, @"Laptop|Mobile|Max-Q|\b\d{3,4}M\b", I);
            bool shared = false;   // built into the processor: its "own memory" is a small slice of the PC's
            int t = -1;
            if (Regex.IsMatch(n, @"Custom GPU (0405|0932)|Van Gogh|Sephiroth", I)) { t = 0; shared = true; }   // Steam Deck
            else if (Regex.IsMatch(n, @"\bArc\b", I))
            {
                m = Regex.Match(n, @"\b([AB])(\d)(\d\d)", I);
                t = !m.Success ? 1 : m.Groups[1].Value.ToUpperInvariant() == "B" ? 3 : m.Groups[2].Value == "3" ? 1 : m.Groups[2].Value == "5" ? 2 : 3;
            }
            else if (Regex.IsMatch(n, @"Intel", I)) t = 0;                                                  // UHD, Iris Xe
            else if (Regex.IsMatch(n, @"Radeon\s+(\d)(\d)0M\b", I))                                         // 680M ... 890M
            {
                m = Regex.Match(n, @"Radeon\s+(\d)(\d)0M\b", I);
                t = m.Groups[1].Value[0] >= '7' ? 1 : 0;
                shared = true;
            }
            else if (Regex.IsMatch(n, @"Radeon(\s*\(TM\))?\s+(Graphics|Vega|R[2-7]\b)|Vega\s+\d+\s+Graphics", I)) t = 0;
            else if ((m = Regex.Match(n, @"RX\s*(\d{3,4})\s*(XT|GRE|XTX)?", I)).Success)
            {
                int num = int.Parse(m.Groups[1].Value);
                if (num < 1000)            // RX 460 ... 590
                    t = num >= 580 || num == 480 ? 2 : num >= 570 || num == 470 ? 1 : 0;
                else if (num < 6000)       // RX 5300 ... 5700
                    t = num >= 5700 ? 3 : num >= 5500 ? 2 : 1;
                else if (num < 7000)       // RX 6400 ... 6950
                    t = num >= 6800 ? 4 : num >= 6600 ? 3 : 1;
                else if (num < 8000)       // RX 7600 ... 7900
                    t = num >= 7700 ? 4 : 3;
                else                       // RX 9060, 9070
                    t = num >= 9070 ? 4 : 3;
            }
            else if (Regex.IsMatch(n, @"\b(R[579]|HD)\s+\d", I)) t = 0;                                    // older AMD
            else if ((m = Regex.Match(n, @"RTX\s*A?(\d{2})(\d0)", I)).Success && n.IndexOf("Quadro", StringComparison.OrdinalIgnoreCase) < 0)
            {
                int series = int.Parse(m.Groups[1].Value), model = int.Parse(m.Groups[2].Value);
                if (series == 20) t = model >= 70 ? 3 : 2;
                else if (series == 30) t = model >= 80 ? 4 : model >= 60 ? 3 : 2;
                else if (series == 40) t = model >= 70 ? 4 : model >= 60 ? 3 : 2;
                else if (series >= 50) t = model >= 70 ? 4 : 3;
                else t = 3;
            }
            else if ((m = Regex.Match(n, @"GTX\s*(\d{3,4})\s*(Ti|SUPER)?", I)).Success)
            {
                int num = int.Parse(m.Groups[1].Value);
                bool plus = m.Groups[2].Success && m.Groups[2].Value != "";
                if (num >= 1600) t = num >= 1660 ? 2 : num >= 1650 ? (plus ? 2 : 1) : 0;   // 1630, 1650, 1650 Super, 1660
                else if (num >= 1000) t = num >= 1080 ? 3 : num >= 1060 ? 2 : num == 1050 && plus ? 1 : 0;
                else t = num >= 970 ? 1 : num >= 960 ? 1 : 0;                             // 900 series and older
                if (num == 1060 && mb > 0 && mb < 4096) t = 1;
                if (num == 980 && plus) t = 2;
            }
            else if (Regex.IsMatch(n, @"\b(GT|MX)\s*\d", I)) t = 0;
            else if (Regex.IsMatch(n, @"Quadro|RTX", I)) t = 2;
            if (t < 0) t = mb >= 8192 ? 3 : mb >= 6144 ? 2 : mb >= 3072 ? 1 : mb > 0 ? 0 : 1;
            if (laptop && t > 0 && !Regex.IsMatch(n, @"Radeon\s+\d{3}M", I)) t--;
            if (mb > 0 && mb < 2048 && t > 0 && !shared) t = 0;
            return t;
        }

        // A new install's resolution: the screen's own height when the card is surely strong enough at the settings every
        // install starts with (no upscaler counted on, 60 frames a second also in rain), else 1080. An ultrawide has a
        // third more points at the same height: one class more. Players' logs: 5.6 ms a picture at 1080p on a GTX 1650, 5.8
        // at 1440p on an RTX 2070 Super, up to 13 in rain at 3440 x 1440 on an RTX 2080 Super. The two lowest classes go by
        // the card's own speed (WeakLines), down to 540.
        public static int FirstLines(TunePc pc)
        {
            int h = Math.Min(pc.ScreenW, pc.ScreenH), w = Math.Max(pc.ScreenW, pc.ScreenH), gt = GpuTier(pc);
            if (gt < 2) return WeakLines(pc);
            if (w > h * 2) gt--;
            if (h >= 2000) return gt >= 4 ? 2160 : gt >= 2 ? 1440 : 1080;
            return h >= 1400 && gt >= 2 ? 1440 : 1080;
        }

        // A new install's anti-aliasing: SMAA, except on the weakest cards (most graphics built into processors).
        public static string FirstAa(TunePc pc) { return GpuTier(pc) >= 1 || CardIndex(pc) >= 45 ? "smaa" : ""; }

        // How fast the weaker cards draw, a GTX 1650 = 100, by name: the first line that fits. Rough on purpose: it is where
        // Resolution on Automatic starts, and the game measures from there. GT5\linux\settings_menu.py has the same list
        // (test_linux_settings.py compares them).
        public static readonly string[] WeakCards =
        {
            @"Custom GPU (0405|0932)|Van ?Gogh|Sephiroth=55",
            @"\bArc.*\bA3\d\d=85", @"\bArc\b=55", @"Iris.*Xe=38", @"Iris.*(Plus|Pro)=18", @"UHD Graphics 7[357]0=18", @"Intel=10",
            @"Radeon\s+8[89]0M=62", @"Radeon\s+8\d0M=42", @"Radeon\s+780M=58", @"Radeon\s+760M=45", @"Radeon\s+7\d0M=28",
            @"Radeon\s+680M=50", @"Radeon\s+660M=30", @"Radeon\s+6\d0M=8", @"Vega\s+1[01]=34", @"Vega\s+[89]=28", @"Vega\s+\d\b=20",
            @"RX\s*6[45]\d0=95", @"RX\s*5[35]\d0=95", @"RX\s*[45][78]0=105", @"RX\s*[45]60=55", @"RX\s*(540|550|640)=30",
            @"R9\s+([23]9\d|Fury)=115", @"R9\s+[23]8\d=75", @"R9\s+[23]7\d=52", @"R7\s+[23]6\d=40", @"R7\s+[23][45]\d=16", @"R9\s+[23]\d\d=60", @"R7\s+[23]\d\d=22",
            @"HD\s+79\d\d=72", @"HD\s+78\d\d=48", @"HD\s+77\d\d=26", @"\b(R[579]|HD)\s+\d=8", @"Radeon=26",
            @"GTX\s*1650=100", @"GTX\s*1630=50", @"GTX\s*1060=130", @"GTX\s*1050\s*Ti=72", @"GTX\s*1050=60",
            @"GTX\s*980M=95", @"GTX\s*970M=75", @"GTX\s*965M=55", @"GTX\s*8[78]0M=52", @"GTX\s*[89]\d0M=38",
            @"GTX\s*9[78]0=130", @"GTX\s*960=75", @"GTX\s*950=60", @"GTX\s*780=100", @"GTX\s*770=78", @"GTX\s*760=64",
            @"GTX\s*750\s*Ti=45", @"GTX\s*750=38", @"GTX\s*6[78]0=72", @"GTX\s*660=55", @"GTX\s*650\s*Ti=40", @"GTX\s*\d+=30",
            @"MX\s*(350|4[35]0|5\d0)=48", @"MX\s*(150|250|330)=28", @"MX\s*\d+=18", @"GT\s*1030=28", @"\bGT\s*\d=8", @"\b\d{3}MX?\b=18",
        };
        // The card's place in that list, or by its class where it isn't in it; 0 = nothing known.
        public static int CardIndex(TunePc pc)
        {
            int gt = GpuTier(pc);
            if (gt >= 2) return new[] { 160, 260, 450 }[gt - 2];
            foreach (string s in WeakCards)
            {
                int at = s.LastIndexOf('=');
                if (Regex.IsMatch(pc.Gpu ?? "", s.Substring(0, at), I)) return int.Parse(s.Substring(at + 1), CultureInfo.InvariantCulture);
            }
            return (pc.Gpu ?? "") == "" && pc.VramMb <= 0 ? 0 : gt == 1 ? 90 : 25;
        }
        // The lines a weaker card surely has time for 60 times a second. A GTX 1650 takes 5.7 ms a picture at 1080p in players'
        // logs, a quarter of it whatever the lines.
        static int WeakLines(TunePc pc)
        {
            int i = CardIndex(pc);
            if (Math.Max(pc.ScreenW, pc.ScreenH) > Math.Min(pc.ScreenW, pc.ScreenH) * 2) i = i * 3 / 4;   // an ultrawide: a third more points
            return i == 0 || i >= 60 ? 1080 : i >= 45 ? 900 : i >= 30 ? 720 : 540;
        }

        // A new install's settings, those that aren't the game's own: the key and its value.
        public static Dictionary<string, string> First(TunePc pc)
        {
            var d = new Dictionary<string, string>();
            int gt = GpuTier(pc), ct = CpuTier(pc), index = CardIndex(pc);
            // The slowest graphics, or a really old processor: fewer things to draw, whatever the lines. (A processor that is only
            // too slow for a full grid has Automatic detail, which gives the detail back where there is time.)
            bool light = (index > 0 && index < 25) || (ct == 0 && (CpuIndex(pc.Cpu, pc.Mhz) < 70 || pc.Threads < 4));
            if (light) d["GT5_DETAIL"] = "light";
            d["LD_RES_TARGET"] = "auto";                          // changes with what the races show
            d["LD_RES_FIRST"] = FirstLines(pc).ToString(CultureInfo.InvariantCulture);
            if (FirstAa(pc) == "") d["LD_AA"] = "off";             // nothing set is SMAA
            if (index > 0 && index < 45) d["LD_ANISO"] = "4";
            if (ct <= 2 && pc.AutoDetailOk) d["GT5_AUTO_DETAIL"] = "1";
            return d;
        }
    }

    // This PC's parts, read without starting anything (registry, DXGI, the display settings).
    static class TuneProbe
    {
        [ComImport, Guid("770aae78-f26f-4dba-a829-253c83d1b387"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
        interface IDXGIFactory1
        {
            void SetPrivateData(); void SetPrivateDataInterface(); void GetPrivateData(); void GetParent();
            void EnumAdapters(); void MakeWindowAssociation(); void GetWindowAssociation(); void CreateSwapChain(); void CreateSoftwareAdapter();
            [PreserveSig] int EnumAdapters1(uint index, out IDXGIAdapter1 adapter);
        }
        [ComImport, Guid("29038f61-3839-4626-91fd-086879011a05"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
        interface IDXGIAdapter1
        {
            void SetPrivateData(); void SetPrivateDataInterface(); void GetPrivateData(); void GetParent();
            void EnumOutputs(); void GetDesc(); void CheckInterfaceSupport();
            [PreserveSig] int GetDesc1(out AdapterDesc1 desc);
        }
        [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
        struct AdapterDesc1
        {
            [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 128)] public string Description;
            public uint VendorId, DeviceId, SubSysId, Revision;
            public UIntPtr DedicatedVideoMemory, DedicatedSystemMemory, SharedSystemMemory;
            public uint LuidLow; public int LuidHigh; public uint Flags;
        }
        [DllImport("dxgi.dll")] static extern int CreateDXGIFactory1(ref Guid riid, [MarshalAs(UnmanagedType.Interface)] out IDXGIFactory1 factory);
        [DllImport("kernel32.dll")] static extern bool IsProcessorFeaturePresent(int feature);
        [DllImport("kernel32.dll", SetLastError = true)] static extern bool GetLogicalProcessorInformationEx(int relation, IntPtr buffer, ref int length);
        [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
        struct DevMode
        {
            [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 32)] public string dmDeviceName;
            public short dmSpecVersion, dmDriverVersion, dmSize, dmDriverExtra;
            public int dmFields, dmPositionX, dmPositionY, dmDisplayOrientation, dmDisplayFixedOutput;
            public short dmColor, dmDuplex, dmYResolution, dmTTOption, dmCollate;
            [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 32)] public string dmFormName;
            public short dmLogPixels;
            public int dmBitsPerPel, dmPelsWidth, dmPelsHeight, dmDisplayFlags, dmDisplayFrequency;
            public int dmICMMethod, dmICMIntent, dmMediaType, dmDitherType, dmReserved1, dmReserved2, dmPanningWidth, dmPanningHeight;
        }
        [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern bool EnumDisplaySettings(string device, int mode, ref DevMode dm);

        // monitor: PS3_MONITOR (the n of \\.\DISPLAYn), "" = the main screen.
        public static TunePc Read(string monitor)
        {
            var pc = new TunePc();
            try
            {
                using (var k = Microsoft.Win32.Registry.LocalMachine.OpenSubKey(@"HARDWARE\DESCRIPTION\System\CentralProcessor\0"))
                    if (k != null)
                    {
                        pc.Cpu = Regex.Replace(Convert.ToString(k.GetValue("ProcessorNameString")) ?? "", @"\s+", " ").Trim();
                        object mhz = k.GetValue("~MHz");
                        if (mhz is int) pc.Mhz = (int)mhz;
                    }
            }
            catch { }
            pc.Threads = Environment.ProcessorCount;
            pc.Cores = Cores();
            try { pc.Avx2 = IsProcessorFeaturePresent(40); } catch { pc.Avx2 = true; }   // PF_AVX2_INSTRUCTIONS_AVAILABLE
            ReadGpu(pc);
            ReadScreen(pc, monitor);
            return pc;
        }

        // Physical cores: one RelationProcessorCore record each.
        static int Cores()
        {
            int len = 0;
            try
            {
                GetLogicalProcessorInformationEx(0, IntPtr.Zero, ref len);
                if (len <= 0) return 0;
                IntPtr buf = Marshal.AllocHGlobal(len);
                try
                {
                    if (!GetLogicalProcessorInformationEx(0, buf, ref len)) return 0;
                    int n = 0, off = 0;
                    while (off + 8 <= len)
                    {
                        int size = Marshal.ReadInt32(buf, off + 4);
                        if (size <= 0) break;
                        if (Marshal.ReadInt32(buf, off) == 0) n++;
                        off += size;
                    }
                    return n;
                }
                finally { Marshal.FreeHGlobal(buf); }
            }
            catch { return 0; }
        }

        // The card with the most memory of its own (the one games run on); GT5_LAUNCHER_GPU (testing) names one.
        static void ReadGpu(TunePc pc)
        {
            string test = Environment.GetEnvironmentVariable("GT5_LAUNCHER_GPU");
            if (!string.IsNullOrEmpty(test)) { pc.Gpu = test; return; }
            try
            {
                var iid = typeof(IDXGIFactory1).GUID;
                IDXGIFactory1 f;
                if (CreateDXGIFactory1(ref iid, out f) != 0 || f == null) return;
                long best = -1;
                for (uint i = 0; i < 16; i++)
                {
                    IDXGIAdapter1 a;
                    if (f.EnumAdapters1(i, out a) != 0 || a == null) break;
                    AdapterDesc1 d;
                    if (a.GetDesc1(out d) == 0 && (d.Flags & 2) == 0 && !string.IsNullOrEmpty(d.Description) &&
                        d.Description.IndexOf("Basic Render", StringComparison.OrdinalIgnoreCase) < 0)
                    {
                        long mem = (long)d.DedicatedVideoMemory.ToUInt64();
                        if (mem > best) { best = mem; pc.Gpu = d.Description.Trim(); pc.VramMb = (int)(mem / (1024 * 1024)); }
                    }
                    Marshal.ReleaseComObject(a);
                }
                Marshal.ReleaseComObject(f);
            }
            catch { }
        }

        static void ReadScreen(TunePc pc, string monitor)
        {
            try
            {
                var s = Screens.Chosen(monitor);
                pc.ScreenW = s.W; pc.ScreenH = s.H; pc.ScreenHz = s.Hz;
            }
            catch { }
        }
    }
}
