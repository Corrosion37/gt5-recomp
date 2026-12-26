// Where things are in an install folder, what this PC has, and what an update or a version change left behind.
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
    // ---- Where things are ------------------------------------------------------------------------
    class Paths
    {
        public string Root, Gt5, PlayBat, Settings, Exe, Elf, Logs, Mods, VersionFile, Icon0, Update, Readme, Vol, FixFiles;
        // The update channel this install follows (update.ps1 reads it too), and the build kept for going back.
        public string ChannelFile, KeptInfo, KeptExe;
        public Paths() : this(AppDomain.CurrentDomain.BaseDirectory) { }
        public Paths(string dir)
        {
            string here = dir.TrimEnd('\\');
            // The launcher sits in the install folder (next to update.ps1); a bare GT5 folder works too.
            if (Directory.Exists(Path.Combine(here, "GT5"))) { Root = here; Gt5 = Path.Combine(here, "GT5"); }
            else { Gt5 = here; Root = Path.GetDirectoryName(here); }
            PlayBat = Path.Combine(Gt5, "play.bat");
            Settings = Path.Combine(Gt5, "settings.bat");
            Exe = Path.Combine(Gt5, "build", "gt5.exe");
            Elf = Path.Combine(Gt5, "input", "EBOOT.elf");
            Logs = Path.Combine(Gt5, "logs");
            Mods = Path.Combine(Gt5, "mods");
            VersionFile = Path.Combine(Root, ".gt5", "version.txt");
            ChannelFile = Path.Combine(Root, ".gt5", "channel.txt");
            KeptInfo = Path.Combine(Root, ".gt5", "previous.txt");
            KeptExe = Path.Combine(Gt5, "build", "gt5.previous.exe");
            Icon0 = Path.Combine(Gt5, "vfs", "PS3_GAME", "ICON0.PNG");
            Update = Path.Combine(Root, "update.ps1");
            Readme = Path.Combine(Root, "README.md");
            Vol = Path.Combine(Gt5, "vfs", "PS3_GAME", "USRDIR", "GT.VOL");
            FixFiles = Path.Combine(Gt5, "scripts", "fix_game_files.ps1");
        }
        // GT.VOL in pieces (GT.VOL.66600, .66601, ...): a dump made to a FAT32 drive.
        public bool VolInPieces() { return File.Exists(Vol + ".66600"); }
        public string InstalledVersion()
        {
            try { return File.ReadAllLines(VersionFile)[0].Trim(); } catch { return ""; }
        }
        // Updates come through git. Its folder (.git) is hidden, so a copy made in Explorer can lack it: update.ps1 fetches it again when the
        // folder says it had one (Get-LostVersions there). A ZIP from GitHub never had one.
        public bool Updates()
        {
            if (!File.Exists(Update)) return false;
            if (Directory.Exists(Path.Combine(Root, ".git")) || Regex.IsMatch(InstalledVersion(), @"^(v\d|test-build-|development build )")) return true;
            try { return Regex.IsMatch(File.ReadAllText(Path.Combine(Root, ".gt5", "built.txt")), @"(?m)^commit [0-9a-f]{40}"); } catch { return false; }
        }
        // stable, weekly or test; an install that never chose follows test (every release, as updates always gave).
        public string Channel()
        {
            try
            {
                string c = File.ReadAllLines(ChannelFile)[0].Trim().ToLowerInvariant();
                if (c == "stable" || c == "weekly" || c == "test") return c;
            }
            catch { }
            return "test";
        }
        // The build update.ps1 keeps for going back (.gt5\previous.txt): its version, and whether gt5.previous.exe is
        // still that build (then going back takes seconds; otherwise that version is built again).
        public string KeptVersion(out bool ready)
        {
            ready = false;
            try
            {
                if (!File.Exists(KeptInfo)) return "";
                string v = "", exe = "";
                foreach (var l in File.ReadAllLines(KeptInfo))
                {
                    if (l.StartsWith("version ")) v = l.Substring(8).Trim();
                    else if (l.StartsWith("exe ")) exe = l.Substring(4).Trim();
                }
                var fi = new FileInfo(KeptExe);
                ready = fi.Exists && exe == fi.Length + " " + fi.LastWriteTimeUtc.Ticks;
                return v;
            }
            catch { return ""; }
        }
    }

    // ---- This PC's graphics cards ------------------------------------------------------------------
    // NVIDIA DLSS runs on an NVIDIA RTX card only, and its frame generation on an RTX 40 series or newer: the
    // launcher offers them only there. The names come from DXGI (every graphics card, also a laptop's NVIDIA chip
    // that drives no screen), else from the display devices.
    class GpuInfo
    {
        public bool Rtx, RtxFrameGen;
        public bool FgAddOn;                    // RtxFrameGen on an RTX 20 or 30, by an add-on of the player's own beside gt5.exe (dlssg_sm86: not ours, never shipped)
        public int Mb;                          // the most memory of its own any of them has
        public List<string> Names = new List<string>();
        public bool Named(string part) { foreach (string n in Names) if (n.IndexOf(part, StringComparison.OrdinalIgnoreCase) >= 0) return true; return false; }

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
        [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
        struct DisplayDevice
        {
            public int cb;
            [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 32)] public string DeviceName;
            [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 128)] public string DeviceString;
            public int StateFlags;
            [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 128)] public string DeviceID;
            [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 128)] public string DeviceKey;
        }
        [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern bool EnumDisplayDevices(string device, uint i, ref DisplayDevice dd, uint flags);

        public void LookForAddOn(string exe)
        {
            try { if (Rtx && !RtxFrameGen && File.Exists(Path.Combine(Path.GetDirectoryName(exe), "dlssg_sm86", "backend", "sm86_backend.dll"))) RtxFrameGen = FgAddOn = true; }
            catch { }
        }

        public static GpuInfo Read()
        {
            var g = new GpuInfo();
            // GT5_LAUNCHER_GPU=<name> (testing): as if that were the only card.
            string test = Environment.GetEnvironmentVariable("GT5_LAUNCHER_GPU");
            if (!string.IsNullOrEmpty(test))
            {
                g.Names.Add(test);
                if (!int.TryParse(Environment.GetEnvironmentVariable("GT5_LAUNCHER_VRAM"), out g.Mb)) g.Mb = 16 * 1024;
            }
            else
            {
                try
                {
                    var iid = typeof(IDXGIFactory1).GUID;
                    IDXGIFactory1 f;
                    if (CreateDXGIFactory1(ref iid, out f) == 0 && f != null)
                    {
                        for (uint i = 0; i < 16; i++)
                        {
                            IDXGIAdapter1 a;
                            if (f.EnumAdapters1(i, out a) != 0 || a == null) break;
                            AdapterDesc1 d;
                            if (a.GetDesc1(out d) == 0 && (d.Flags & 2) == 0 && !string.IsNullOrEmpty(d.Description))   // flag 2: a software adapter
                            {
                                if (!g.Names.Contains(d.Description.Trim())) g.Names.Add(d.Description.Trim());
                                g.Mb = Math.Max(g.Mb, (int)Math.Min(int.MaxValue, d.DedicatedVideoMemory.ToUInt64() >> 20));
                            }
                            Marshal.ReleaseComObject(a);
                        }
                        Marshal.ReleaseComObject(f);
                    }
                }
                catch { }
                if (g.Names.Count == 0)
                {
                    try
                    {
                        var dd = new DisplayDevice(); dd.cb = Marshal.SizeOf(typeof(DisplayDevice));
                        for (uint i = 0; EnumDisplayDevices(null, i, ref dd, 0); i++) { if (!g.Names.Contains(dd.DeviceString)) g.Names.Add(dd.DeviceString); dd.cb = Marshal.SizeOf(typeof(DisplayDevice)); }
                    }
                    catch { }
                }
            }
            foreach (var n in g.Names)
            {
                if (n.IndexOf("NVIDIA", StringComparison.OrdinalIgnoreCase) < 0 || !Regex.IsMatch(n, @"\bRTX\b", RegexOptions.IgnoreCase)) continue;
                g.Rtx = true;
                // RTX 40 / 50 series (GeForce "RTX 4070", laptops too), and the Ada and Blackwell workstation cards.
                Match m = Regex.Match(n, @"\bRTX\s+(\d\d)\d\d\b", RegexOptions.IgnoreCase);
                if (Regex.IsMatch(n, @"\b(Ada|Blackwell)\b", RegexOptions.IgnoreCase) ||
                    (m.Success && n.IndexOf("Quadro", StringComparison.OrdinalIgnoreCase) < 0 && int.Parse(m.Groups[1].Value) >= 40))
                    g.RtxFrameGen = true;
            }
            return g;
        }
    }

    // ---- A change of the game's version that isn't done ----------------------------------------------------
    // .gt5\version-change.txt, kept by GT5\scripts\version_change.ps1 from the first file an update package (or Help >
    // Game version, or the Master Mod's button) changes until the game is built for the new version. While it is there
    // the version before is kept, and gt5.exe, EBOOT.elf and the game's data may belong to different versions: Play
    // doesn't start the game then. (Before, a build that failed left just that, and only a new install helped: #144.)
    class VersionChange
    {
        public string Stage = "install", From = "", To = "";
        public bool Busy;                              // another window (setup.bat, say) is working on it
        // The versions people have played on this port (install_pkg.ps1 has the same list). Another one is said, not refused.
        public static readonly string[] Tried = { "1.00", "2.01", "2.11", "2.17" };

        public static string FileOf(Paths p) { return Path.Combine(p.Root ?? p.Gt5, ".gt5", "version-change.txt"); }
        // (stage "done": the game is whole, only what was kept still has to go)
        public static bool Pending(Paths p) { var v = Read(p); return v != null && v.Stage != "done"; }

        // null: no change is open. A note that can't be read counts as a change that was cut short.
        public static VersionChange Read(Paths p)
        {
            bool seen = false;
            foreach (string f in new[] { FileOf(p), FileOf(p) + ".new" })
            {
                string[] lines;
                try { if (!File.Exists(f)) continue; if (f == FileOf(p)) seen = true; lines = File.ReadAllLines(f); } catch { continue; }
                var v = new VersionChange();
                bool whole = false;
                foreach (string l in lines)
                {
                    int s = l.IndexOf(' ');
                    string k = s < 0 ? l : l.Substring(0, s), x = s < 0 ? "" : l.Substring(s + 1).Trim();
                    if (k == "stage") v.Stage = x;
                    else if (k == "from") v.From = x;
                    else if (k == "to") v.To = x;
                    else if (k == "owner") v.Busy = Alive(x);
                    else if (k == "end") whole = true;
                }
                if (whole) return v;
            }
            return seen ? new VersionChange() : null;
        }

        // "<process id> <its start time in ticks>": the window that works on it is still there.
        static bool Alive(string owner)
        {
            try
            {
                string[] o = owner.Split(' ');
                using (var pr = Process.GetProcessById(int.Parse(o[0], CultureInfo.InvariantCulture)))
                    return pr.StartTime.ToUniversalTime().Ticks.ToString(CultureInfo.InvariantCulture) == o[1];
            }
            catch { return false; }
        }

        // version_change.ps1 -Back's last line: GT5_VERSION_BACK from=1.00 to=2.05 mod=0 rebuild=0
        static readonly Regex BackLine = new Regex(@"^GT5_VERSION_BACK from=(\S+) to=(\S+) mod=([01]) rebuild=([01])");
        // What to tell the player once the version before is back; how: "failed" (the build), "notin" (an update didn't
        // install), "stopped" (Cancel) or "cut" (the launcher or the PC went off meanwhile). null: not that line.
        public static string Told(string line, string how, ref string from, ref bool rebuild)
        {
            Match m = BackLine.Match(line);
            if (!m.Success) return null;
            from = m.Groups[1].Value; rebuild = m.Groups[4].Value == "1";
            string to = m.Groups[2].Value;
            string s = rebuild ? string.Format(T.Get("vc.rebuild"), from)
                     : how == "failed" ? string.Format(T.Get("vc.failed"), to, from) : string.Format(T.Get("vc." + how), from);
            if (m.Groups[3].Value == "1") s += " " + T.Get("vc.mod");
            return s;
        }
    }

    // ---- The screens of this PC, as Windows numbers them, in real pixels --------------------------------------
    class Screen1 { public int N, X, Y, W, H, Hz; public bool Main; }
    static class Screens
    {
        [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
        struct Mode
        {
            [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 32)] public string Device;
            public short SpecVersion, DriverVersion, Size, DriverExtra; public int Fields, PosX, PosY, Orientation, FixedOutput;
            public short Color, Duplex, YResolution, TTOption, Collate;
            [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 32)] public string FormName;
            public short LogPixels; public int BitsPerPel, PelsWidth, PelsHeight, DisplayFlags, DisplayFrequency;
            public int IcmMethod, IcmIntent, MediaType, DitherType, Reserved1, Reserved2, PanningWidth, PanningHeight;
        }
        [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
        struct Device
        {
            public int cb;
            [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 32)] public string Name;
            [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 128)] public string Text;
            public int State;
            [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 128)] public string Id;
            [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 128)] public string Key;
        }
        [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern bool EnumDisplayDevices(string device, uint i, ref Device dd, uint flags);
        [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern bool EnumDisplaySettings(string device, int mode, ref Mode m);
        [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
        struct Info
        {
            public int cb, L, T, R, B, WL, WT, WR, WB, Flags;
            [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 32)] public string Name;
        }
        [DllImport("user32.dll")] static extern IntPtr MonitorFromWindow(IntPtr h, int flags);
        [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern bool GetMonitorInfo(IntPtr m, ref Info i);

        // GT5_LAUNCHER_SCREENS=3840x2160@240,1920x1080@60 (tests and pictures): as if these were the screens, the first the main one.
        public static List<Screen1> All()
        {
            var l = new List<Screen1>();
            string test = Environment.GetEnvironmentVariable("GT5_LAUNCHER_SCREENS");
            if (!string.IsNullOrEmpty(test))
            {
                foreach (Match m in Regex.Matches(test, @"(\d+)x(\d+)@(\d+)"))
                    l.Add(new Screen1 { N = l.Count + 1, W = int.Parse(m.Groups[1].Value), H = int.Parse(m.Groups[2].Value), Hz = int.Parse(m.Groups[3].Value), Main = l.Count == 0 });
                return l;
            }
            try
            {
                var d = new Device(); d.cb = Marshal.SizeOf(typeof(Device));
                for (uint i = 0; EnumDisplayDevices(null, i, ref d, 0); i++, d.cb = Marshal.SizeOf(typeof(Device)))
                {
                    int at = d.Name.IndexOf("DISPLAY", StringComparison.OrdinalIgnoreCase), n;
                    if ((d.State & 1) == 0 || at < 0 || !int.TryParse(d.Name.Substring(at + 7), out n)) continue;   // 1: part of the desktop
                    var m = new Mode(); m.Size = (short)Marshal.SizeOf(typeof(Mode));
                    if (!EnumDisplaySettings(d.Name, -1, ref m)) continue;
                    l.Add(new Screen1 { N = n, X = m.PosX, Y = m.PosY, W = m.PelsWidth, H = m.PelsHeight, Hz = m.DisplayFrequency > 1 ? m.DisplayFrequency : 60, Main = (d.State & 4) != 0 });
                }
            }
            catch { }
            l.Sort(delegate (Screen1 a, Screen1 b) { return a.N.CompareTo(b.N); });
            return l;
        }
        public static Screen1 First()
        {
            var all = All();
            foreach (var s in all) if (s.Main) return s;
            return all.Count > 0 ? all[0] : new Screen1 { N = 1, W = 1920, H = 1080, Hz = 60, Main = true };
        }
        // The one the game will open on: the chosen monitor, else the main one.
        public static Screen1 Chosen(string monitor)
        {
            foreach (var s in All()) if (s.N.ToString(CultureInfo.InvariantCulture) == monitor) return s;
            return First();
        }
        // Whether it can show HDR at all (Windows' own word for it, on or off).
        [StructLayout(LayoutKind.Sequential)] struct PathInfo { public uint SrcLow; public int SrcHigh; public uint SrcId, SrcMode, SrcStatus, DstLow; public int DstHigh; public uint DstId, DstMode, Tech, Rot, Scaling, Num, Den, Scan, Avail, DstStatus, Flags; }
        [StructLayout(LayoutKind.Sequential, Size = 64)] struct ModeInfo { public uint Type; }
        [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)] struct SourceName { public uint Type, Size, Low; public int High; public uint Id; [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 32)] public string Name; }
        [StructLayout(LayoutKind.Sequential)] struct ColorInfo { public uint Type, Size, Low; public int High; public uint Id, Value, Encoding, Bits; }
        [DllImport("user32.dll")] static extern int GetDisplayConfigBufferSizes(uint flags, out uint paths, out uint modes);
        [DllImport("user32.dll")] static extern int QueryDisplayConfig(uint flags, ref uint paths, [Out] PathInfo[] p, ref uint modes, [Out] ModeInfo[] m, IntPtr topology);
        [DllImport("user32.dll", EntryPoint = "DisplayConfigGetDeviceInfo", CharSet = CharSet.Unicode)] static extern int GetSourceName(ref SourceName n);
        [DllImport("user32.dll", EntryPoint = "DisplayConfigGetDeviceInfo")] static extern int GetColor(ref ColorInfo c);
        public static bool Hdr(Screen1 s)
        {
            string test = Environment.GetEnvironmentVariable("GT5_LAUNCHER_HDR");
            if (!string.IsNullOrEmpty(test)) return test != "0";
            try
            {
                uint np, nm;
                if (GetDisplayConfigBufferSizes(2, out np, out nm) != 0) return false;      // 2: the ways in use
                var p = new PathInfo[np]; var m = new ModeInfo[nm];
                if (QueryDisplayConfig(2, ref np, p, ref nm, m, IntPtr.Zero) != 0) return false;
                for (int i = 0; i < np; i++)
                {
                    var n = new SourceName { Type = 1, Low = p[i].SrcLow, High = p[i].SrcHigh, Id = p[i].SrcId }; n.Size = (uint)Marshal.SizeOf(typeof(SourceName));
                    if (GetSourceName(ref n) != 0 || !(n.Name ?? "").EndsWith("DISPLAY" + s.N, StringComparison.OrdinalIgnoreCase)) continue;
                    var c = new ColorInfo { Type = 9, Low = p[i].DstLow, High = p[i].DstHigh, Id = p[i].DstId }; c.Size = (uint)Marshal.SizeOf(typeof(ColorInfo));
                    if (GetColor(ref c) == 0 && (c.Value & 1) != 0) return true;
                }
            }
            catch { }
            return false;
        }
        public static Screen1 Of(IntPtr window)
        {
            var i = new Info(); i.cb = Marshal.SizeOf(typeof(Info));
            if (!GetMonitorInfo(MonitorFromWindow(window, 2), ref i)) return First();
            return new Screen1 { X = i.L, Y = i.T, W = i.R - i.L, H = i.B - i.T };
        }
    }
}
