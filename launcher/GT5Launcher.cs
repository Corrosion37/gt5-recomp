// GT5 Launcher: settings, play, updates and help for the Gran Turismo 5 PC recompilation.
// Built on your PC by launcher\build-launcher.ps1 with the C# compiler that comes with Windows
// (.NET Framework 4), so nothing prebuilt is downloaded. C# 5 only: that is what that compiler takes.
//
// Settings are written to GT5\settings.bat, which GT5\play.bat runs after its own defaults, so the
// launcher and play.bat always start the game the same way. Pictures come from your own disc
// (GT5\vfs\PS3_GAME\ICON0.PNG); nothing from the game is part of this file.
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Diagnostics.Eventing.Reader;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Globalization;
using System.IO;
using System.Net;
using System.Reflection;
using System.Runtime.InteropServices;
using System.Text;
using System.Text.RegularExpressions;
using System.Threading;
using System.Web.Script.Serialization;
using System.Windows.Forms;

[assembly: AssemblyTitle("GT5 Launcher")]
[assembly: AssemblyProduct("Gran Turismo 5 PC recompilation")]
[assembly: AssemblyVersion("1.0.0.0")]

namespace Gt5Launcher
{
    static class Program
    {
        [DllImport("user32.dll")] static extern bool SetProcessDpiAwarenessContext(IntPtr value);
        // --screenshot: the pages are pictures for the README; nothing of this PC (its network address) goes in them.
        public static bool Screenshot;

        [STAThread]
        static void Main(string[] args)
        {
            // The layout is in 100%-scaling pixels. As a DPI-aware program only its text followed the
            // screen's scaling, so on a 4K screen at 200% the text outgrew its boxes and the window was cut
            // off (discussion #9). DPI-unaware with GDI scaling instead (-5): Windows draws the whole window
            // at the screen's scaling and keeps the text sharp (Windows 10 1809 and later; older versions
            // stretch it, or lack the call and stay unaware, which also fits).
            try { SetProcessDpiAwarenessContext(new IntPtr(-5)); } catch { }
            Application.EnableVisualStyles();
            Application.SetCompatibleTextRenderingDefault(false);
            if (args.Length >= 2 && args[0] == "--screenshot")
            {
                // Every page as a PNG in the given folder (for the README and for testing), then exit.
                // A third argument "online" checks GitHub first, to show the Updates page filled in.
                bool online = args.Length > 2 && args[2] == "online";
                Screenshot = true;
                var f = new LauncherForm(!online);
                f.StartPosition = FormStartPosition.Manual; f.Location = new Point(-4000, -4000);
                f.Show(); Application.DoEvents();
                if (online) { var until = DateTime.Now.AddSeconds(8); while (DateTime.Now < until) { Application.DoEvents(); Thread.Sleep(50); } }
                f.SaveScreenshots(args[1]);
                return;
            }
            // --save-report [folder]: the report of the last run (ProblemReport) as a ZIP in that folder (else on the
            // desktop), with no window: for testing, and for a helper that collects a report.
            if (args.Length >= 1 && args[0] == "--fix-shortcut") { FixMovedShortcut(); return; }
            if (args.Length >= 1 && args[0] == "--save-report")
            {
                var p = new Paths();
                try { ProblemReport.Save(p, ProblemReport.LastRun(p), args.Length > 1 ? args[1] : null, null); } catch { }
                return;
            }
            // --update-window <install folder> <launcher> [update.ps1 arguments]: the update window (#39), run
            // by "Update now" from a copy of this exe, so the build can replace GT5Launcher.exe meanwhile.
            if (args.Length >= 3 && args[0] == "--update-window")
            {
                var rest = new string[args.Length - 3];
                Array.Copy(args, 3, rest, 0, rest.Length);
                Application.Run(new UpdateForm(args[1], args[2], rest));
                return;
            }
            // One launcher per install: a second start brings the open one to the front instead (two would each write
            // settings.bat over the other's changes, and an update can't replace an open one).
            bool first;
            string dir = AppDomain.CurrentDomain.BaseDirectory.TrimEnd('\\').ToLowerInvariant();
            uint h = 2166136261;   // FNV-1a of the folder: the same name in every run
            foreach (char c in dir) { h ^= c; h *= 16777619; }
            one = new Mutex(true, "Local\\GT5Launcher-" + h.ToString("x8"), out first);
            if (!first) { ShowOther(dir); return; }
            FixMovedShortcut();
            // Update windows of launchers before #103 ran from %TEMP%\GT5Updater*.exe: those copies go (one still
            // running stays, since it can't be deleted).
            try { foreach (string f in Directory.GetFiles(Path.GetTempPath(), "GT5Updater*.exe")) { try { File.Delete(f); } catch { } } } catch { }
            // --play: press Play straight away (a "play directly" shortcut).
            var form = new LauncherForm(false);
            if (Array.IndexOf(args, "--play") >= 0) form.Shown += delegate { form.PlayNow(); };
            Application.Run(form);
            GC.KeepAlive(one);
        }

        // The install folder was moved (to an SSD, another drive): the desktop shortcut the installer made still points
        // at the old place. Started from the new place, the launcher points it here, and only when the shortcut's own
        // target is gone, so another install's shortcut is never taken over. GT5_INSTALL_LNKDIR (as for the installer)
        // names another folder for the shortcut; "--fix-shortcut" does only this and exits (for testing).
        static void FixMovedShortcut()
        {
            try
            {
                string me = Application.ExecutablePath;
                if (!string.Equals(Path.GetFileName(me), "GT5Launcher.exe", StringComparison.OrdinalIgnoreCase)) return;
                string where = Environment.GetEnvironmentVariable("GT5_INSTALL_LNKDIR");
                if (string.IsNullOrEmpty(where)) where = Environment.GetFolderPath(Environment.SpecialFolder.Desktop);
                string lnk = Path.Combine(where, "Gran Turismo 5 (PC).lnk");
                if (!File.Exists(lnk)) return;
                Type shellType = Type.GetTypeFromProgID("WScript.Shell");
                if (shellType == null) return;
                object shell = Activator.CreateInstance(shellType);
                object sc = shellType.InvokeMember("CreateShortcut", BindingFlags.InvokeMethod, null, shell, new object[] { lnk });
                Type st = sc.GetType();
                string target = st.InvokeMember("TargetPath", BindingFlags.GetProperty, null, sc, null) as string;
                if (string.IsNullOrEmpty(target) || File.Exists(target)) return;
                if (!string.Equals(Path.GetFileName(target), "GT5Launcher.exe", StringComparison.OrdinalIgnoreCase)) return;
                string dir = Path.GetDirectoryName(me);
                st.InvokeMember("TargetPath", BindingFlags.SetProperty, null, sc, new object[] { me });
                st.InvokeMember("WorkingDirectory", BindingFlags.SetProperty, null, sc, new object[] { dir });
                string ico = Path.Combine(Path.Combine(dir, "tools"), "gt5.ico");
                if (File.Exists(ico)) st.InvokeMember("IconLocation", BindingFlags.SetProperty, null, sc, new object[] { ico + ",0" });
                st.InvokeMember("Save", BindingFlags.InvokeMethod, null, sc, null);
            }
            catch { }
        }

        static Mutex one;
        [DllImport("user32.dll")] static extern bool SetForegroundWindow(IntPtr h);
        [DllImport("user32.dll")] static extern bool ShowWindow(IntPtr h, int cmd);
        [DllImport("user32.dll")] static extern bool IsIconic(IntPtr h);

        // The launcher already open from this folder (also one an update renamed while it ran): to the front.
        static void ShowOther(string dir)
        {
            try
            {
                int me = Process.GetCurrentProcess().Id;
                foreach (var p in Process.GetProcesses())
                {
                    try
                    {
                        if (p.Id == me || !p.ProcessName.StartsWith("GT5Launcher", StringComparison.OrdinalIgnoreCase)) continue;
                        if (!string.Equals(Path.GetDirectoryName(p.MainModule.FileName).TrimEnd('\\'), dir, StringComparison.OrdinalIgnoreCase)) continue;
                        IntPtr w = p.MainWindowHandle;
                        if (w == IntPtr.Zero) continue;
                        if (IsIconic(w)) ShowWindow(w, 9);   // SW_RESTORE
                        SetForegroundWindow(w);
                        return;
                    }
                    catch { }
                }
            }
            catch { }
        }
    }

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
        public List<string> Names = new List<string>();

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

        public static GpuInfo Read()
        {
            var g = new GpuInfo();
            // GT5_LAUNCHER_GPU=<name> (testing): as if that were the only card.
            string test = Environment.GetEnvironmentVariable("GT5_LAUNCHER_GPU");
            if (!string.IsNullOrEmpty(test)) g.Names.Add(test);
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
                            if (a.GetDesc1(out d) == 0 && (d.Flags & 2) == 0 && !string.IsNullOrEmpty(d.Description) && !g.Names.Contains(d.Description.Trim()))
                                g.Names.Add(d.Description.Trim());   // flag 2: a software adapter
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

    // ---- Text in two languages ---------------------------------------------------------------------
    static class T
    {
        public static bool Zh;
        static readonly Dictionary<string, string[]> S = new Dictionary<string, string[]>
        {
            { "subtitle", new[] { "PC recompilation", "PC 重编译版" } },
            { "nav.play", new[] { "Play", "开始" } },
            { "nav.display", new[] { "Display", "画面" } },
            { "nav.controls", new[] { "Controls", "操控" } },
            { "nav.detail", new[] { "Detail", "细节" } },
            // <settings-gen launcher-texts detail> made by GT5/scripts/settings_gen.py from GT5/config/settings.toml: change that file, not these lines
            { "detail.title", new[] { "Detail: for slow PCs", "细节：适合较慢的电脑" } },
            { "detail.intro", new[] { "On most PCs the processor sets the pace of this game. Each row here takes work away from it, and the picture gets simpler. Nothing changes until you pick something; every row is also in the game's menu (F1).",
                                      "在大多数电脑上，决定本游戏速度的是处理器。这里的每一项都会减轻它的负担，画面也会随之简化。在你选择之前不会有任何改变；每一项在游戏菜单（F1）中也有。" } },
            { "detail.more", new[] { "Resolution (down to 240p), anti-aliasing, shadows and the 30 fps game are on the Display page; the old-console picture is under Colours there.",
                                     "分辨率（最低 240p）、抗锯齿、阴影和 30 帧模式在“画面”页；老主机画面在该页的“色彩”下。" } },
            { "detail.parts", new[] { "Each part on its own", "逐项调整" } },
            { "detail", new[] { "Detail", "细节" } },
            { "detail.help", new[] { "How much of the picture to give up for speed, in one step. Lighter: simpler cars sooner, plain shadows. Light: also a simpler track, shorter shadows, no cars in reflections, no spectators. Very light: also no car shadows, fewer shadow layers, no rain on the glass, reflections redrawn less often, 720p, half-size textures, the 30 fps game. 1999: the lowest of everything, no mirror, 240p, big pixels. Each step sets the other rows; change one of them and this says Custom.",
                                     "一步决定为速度放弃多少画面。较轻：车辆更早简化，普通阴影。轻：赛道也简化，阴影更短，反射中不显示车辆，无观众。很轻：车辆不投射阴影，阴影层更少，车窗无雨滴，反射重绘更少，720p，贴图减半，30 帧模式。1999：一切最低，无后视镜，240p，大像素。每一档都会设置其他各项；改动其中任何一项后，这里显示“自定义”。" } },
            { "detail.orig", new[] { "Original", "原始" } },
            { "detail.lighter", new[] { "Lighter", "较轻" } },
            { "detail.light", new[] { "Light", "轻" } },
            { "detail.vlight", new[] { "Very light", "很轻" } },
            { "detail.custom", new[] { "Custom", "自定义" } },
            { "autodetail", new[] { "Automatic detail", "自动细节" } },
            { "autodetail.help", new[] { "While you drive, the game lowers the least noticeable detail for a while when your PC can't keep up, and brings it back when it can. Your own settings stay as they are.",
                                         "驾驶时，如果电脑跟不上，游戏会暂时降低最不显眼的细节，跟得上时再恢复。你自己的设置保持不变。" } },
            { "racecars", new[] { "Cars in a race", "比赛车辆数" } },
            { "racecars.help", new[] { "The most cars a race starts with: fewer cars is the biggest saving on a slow processor. From the next race. Licence tests, missions and other events that name their own cars keep them. Not in LAN play.",
                                       "一场比赛起步时最多有多少辆车：车越少，对慢速处理器的帮助越大。从下一场比赛起生效。驾照考试、任务等自带车辆名单的赛事保持原样。局域网对战中无效。" } },
            { "cardetail", new[] { "Car detail", "车辆细节" } },
            { "cardetail.help", new[] { "How far away cars switch to simpler models. Lower: simpler cars sooner, less work for the processor.",
                                        "车辆切换为简化模型的距离。越低：车辆越早简化，处理器负担越小。" } },
            { "det.200", new[] { "200 % (more detail)", "200 %（更多细节）" } },
            { "det.50", new[] { "50 % (faster)", "50 %（更快）" } },
            { "det.10", new[] { "10 % (simplest)", "10 %（最简）" } },
            { "worlddetail", new[] { "Track detail", "赛道细节" } },
            { "worlddetail.help", new[] { "How far away the track's objects switch to simpler models. Lower: simpler scenery sooner, less work for the processor.",
                                          "赛道物体切换为简化模型的距离。越低：景物越早简化，处理器负担越小。" } },
            { "detaildist", new[] { "Detail distance", "细节距离" } },
            { "detaildist.help", new[] { "For fast PCs: cars and the track keep their detailed models this much further away. Works on top of Car detail and Track detail.",
                                         "适合高性能电脑：车辆和赛道在更远的距离仍保持精细模型。在“车辆细节”和“赛道细节”之上叠加生效。" } },
            { "detaildist.300", new[] { "300 % (fast PCs)", "300 %（高性能电脑）" } },
            { "shadowdist", new[] { "Shadow distance", "阴影距离" } },
            { "shadowdist.help", new[] { "How far from the camera a track's sun shadows reach. Lower: fewer things in the shadow pass, less work for the processor.",
                                         "赛道上太阳阴影离镜头多远为止。越低：阴影绘制的物体越少，处理器负担越小。" } },
            { "shadowlayers", new[] { "Shadow layers", "阴影层数" } },
            { "shadowlayers.help", new[] { "A track's sun shadow is drawn in several layers, near to far. Fewer layers: less work, rougher shadows further away. Off: no sun shadows on the track, the least work.",
                                           "赛道的太阳阴影由近到远分几层绘制。层数越少：负担越小，远处阴影越粗糙。关：赛道上没有太阳阴影，负担最小。" } },
            { "lampshadows", new[] { "Shadows from lamps", "灯光阴影" } },
            { "lampshadows.help", new[] { "How many of a track's own lamps cast shadows (night tracks). Fewer: less work for the processor.",
                                          "赛道自身的灯有多少盏投射阴影（夜间赛道）。越少：处理器负担越小。" } },
            { "lampshadows.one", new[] { "One lamp", "一盏灯" } },
            { "shadowrate", new[] { "Sun shadows redrawn", "太阳阴影重绘" } },
            { "shadowrate.help", new[] { "How often the sun's shadows are redrawn. Less often: less work for the processor, but in a race the shadows of moving cars jump at each redraw and can look like they flicker.",
                                         "太阳阴影多久重绘一次。次数越少，处理器负担越小，但比赛中移动车辆的阴影会在每次重绘时跳动，看起来像闪烁。" } },
            { "redraw.every", new[] { "Every frame", "每帧" } },
            { "redraw.30", new[] { "30 times a second", "每秒 30 次" } },
            { "redraw.15", new[] { "15 times a second", "每秒 15 次" } },
            { "redraw.8", new[] { "8 times a second", "每秒 8 次" } },
            { "farshadowrate", new[] { "Far shadows redrawn", "远处阴影重绘" } },
            { "farshadowrate.help", new[] { "How often the sun's shadows further from the camera are redrawn. The shadows near the camera are still redrawn every frame. Less often: less work for the processor; far shadows lag a little behind moving cars.",
                                            "离镜头较远的太阳阴影多久重绘一次。镜头附近的阴影仍然每帧重绘。次数越少，处理器负担越小；远处阴影会略微落后于移动的车辆。" } },
            { "redraw.far2", new[] { "Every 2nd frame", "每 2 帧" } },
            { "redraw.far3", new[] { "Every 3rd frame", "每 3 帧" } },
            { "redraw.far4", new[] { "Every 4th frame", "每 4 帧" } },
            { "envrate", new[] { "Reflections redrawn", "反射重绘" } },
            { "envrate.help", new[] { "How often the surroundings mirrored in the cars' paint are redrawn. Less often: less work for the processor; the reflections lag a little.",
                                      "车漆上映出的周围环境多久重绘一次。次数越少，处理器负担越小；反射会略有滞后。" } },
            { "roughest", new[] { "Simplest models", "最简模型" } },
            { "roughest.help", new[] { "On a track everything, the cars too, is drawn as its simplest model at any distance. The plainest picture, the least work.",
                                       "在赛道上，所有物体（包括车辆）在任何距离都用最简模型绘制。画面最朴素，负担最小。" } },
            { "nomirror", new[] { "No rear-view mirror", "无后视镜" } },
            { "nomirror.help", new[] { "The picture in the rear-view mirrors of the cockpit view and the bumper view is not drawn, so the game no longer draws the track a second time looking back. The mirror housings are part of the car and still show.",
                                       "不绘制车内视角和保险杠视角后视镜中的画面，游戏不必再向后把赛道绘制一遍。后视镜外壳属于车身，仍会显示。" } },
            { "nocrowd", new[] { "No spectators", "无观众" } },
            { "nocrowd.help", new[] { "The crowd at the trackside is not drawn.", "不绘制赛道边的观众。" } },
            { "noglassfx", new[] { "No rain and dirt on the glass", "车窗无雨滴和污渍" } },
            { "noglassfx.help", new[] { "The cockpit view's rain drops and dirt on the car windows are not run: less work for the processor in that view. The glass itself is still drawn, wet tracks included.",
                                        "不运行座舱视角车窗上的雨滴和污渍效果：该视角下处理器负担更小。车窗玻璃本身照常绘制，湿滑赛道上也一样。" } },
            { "nointerior", new[] { "No car interiors", "不加载车内饰" } },
            { "nointerior.help", new[] { "The cars of a race are loaded without their cockpit interior, the game's own lighter setting. From the next race. Experimental: the cockpit view may look empty.",
                                         "比赛中的车辆不加载座舱内饰，这是游戏自带的轻量设置。从下一场比赛起生效。实验性：座舱视角可能显得空荡。" } },
            { "carnoshadow", new[] { "Cars cast no shadows", "车辆不投射阴影" } },
            { "carnoshadow.help", new[] { "The cars are left out of the shadow pass: less work for the processor. The track's own shadows stay.",
                                          "车辆不参与阴影绘制：减轻处理器负担。赛道自身的阴影保留。" } },
            { "carshadownear", new[] { "Car shadows", "车辆阴影" } },
            { "carshadownear.help", new[] { "Which cars cast a shadow. Fewer: less work for the processor. Your car keeps its shadow; the cars furthest away lose theirs first.",
                                            "哪些车辆投射阴影。越少：处理器负担越小。你的车始终保留阴影；离得最远的车最先失去阴影。" } },
            { "csn.all", new[] { "Every car", "所有车辆" } },
            { "csn.5", new[] { "Yours and the 5 nearest", "你的车和最近的 5 辆" } },
            { "csn.3", new[] { "Yours and the 3 nearest", "你的车和最近的 3 辆" } },
            { "csn.1", new[] { "Yours and the nearest", "你的车和最近的 1 辆" } },
            { "csn.0", new[] { "Only yours", "只有你的车" } },
            { "carshadowdist", new[] { "Car shadow distance", "车辆阴影距离" } },
            { "carshadowdist.help", new[] { "Cars further from the camera than this cast no shadow. Your car keeps its shadow.",
                                            "比这更远的车辆不投射阴影。你的车始终保留阴影。" } },
            { "csd.any", new[] { "Any distance", "任何距离" } },
            { "carshadowrough", new[] { "Simplest cars in shadows", "阴影中使用最简车辆模型" } },
            { "carshadowrough.help", new[] { "The cars' shadows are drawn from their simplest models: less work for the processor. The cars themselves look as before.",
                                             "车辆的阴影用其最简模型绘制：减轻处理器负担。车辆本身的样子不变。" } },
            { "carnoreflect", new[] { "No cars in reflections", "反射中不显示车辆" } },
            { "carnoreflect.help", new[] { "Other cars don't show in a car's paint and glass: less work for the processor. The track still does.",
                                           "车漆和玻璃的反射中不再出现其他车辆：减轻处理器负担。赛道仍会反射。" } },
            { "texdetail", new[] { "Texture detail", "贴图细节" } },
            { "texdetail.help", new[] { "Smaller textures on cars and tracks: a little less work for a slow graphics chip, and the look of an older game.",
                                        "车辆和赛道使用更小的贴图：略微减轻较慢显卡的负担，并带来老游戏的观感。" } },
            { "texdetail.full", new[] { "Full", "完整" } },
            { "texdetail.half", new[] { "Half", "一半" } },
            { "texdetail.quarter", new[] { "Quarter", "四分之一" } },
            { "texdetail.eighth", new[] { "Eighth", "八分之一" } },
            { "texfilter", new[] { "Texture filtering", "贴图过滤" } },
            { "texfilter.help", new[] { "Sharp pixels: the textures on cars and tracks are not smoothed, as on a 1990s console. Only a look.",
                                        "锐利像素：车辆和赛道的贴图不做平滑处理，如同 1990 年代的主机。仅是画面风格。" } },
            { "texfilter.smooth", new[] { "Smooth", "平滑" } },
            { "texfilter.sharp", new[] { "Sharp pixels", "锐利像素" } },
            // </settings-gen launcher-texts detail>
            { "nav.game", new[] { "Game", "游戏" } },
            { "nav.updates", new[] { "Updates", "更新" } },
            { "nav.help", new[] { "Help", "帮助" } },
            { "play", new[] { "PLAY", "开始游戏" } },
            { "running", new[] { "RUNNING", "运行中" } },
            { "ready", new[] { "Ready.", "就绪。" } },
            { "notbuilt", new[] { "The game isn't installed yet: run the installer.", "游戏尚未安装：请运行安装程序。" } },
            { "noelf", new[] { "The install isn't finished: run the installer again.", "安装尚未完成：请再次运行安装程序。" } },
            { "novol", new[] { "The game's data is missing: run the installer again and choose your game.", "缺少游戏数据：请再次运行安装程序并选择你的游戏。" } },
            { "volparts.page", new[] { "The game's data is in pieces: Play joins them first (a few minutes, 12 GB free space).", "游戏数据被分成了多个部分：按“开始游戏”会先合并（几分钟，需 12 GB 可用空间）。" } },
            { "already", new[] { "The game is already running.", "游戏已经在运行。" } },
            { "started", new[] { "Starting the game...", "正在启动游戏..." } },
            { "stopped", new[] { "The game has closed.", "游戏已关闭。" } },
            // The game ended on its own with an exit code that isn't one of its own (0, or 20 / 21 / 22, where it has told
            // the player itself): what Windows recorded goes to GT5\logs\play.err, not here. The report line's buttons
            // follow it (ProblemReport).
            { "crashed", new[] { "The game stopped unexpectedly.", "游戏意外停止。" } },
            // After a freeze or a start that showed nothing, the same line (ProblemReport).
            { "rep.freeze", new[] { "The game stopped responding.", "游戏停止响应。" } },
            { "rep.nostart", new[] { "The game didn't start properly.", "游戏未能正常启动。" } },
            { "rep.save", new[] { "Save a report", "保存报告" } },
            { "rep.page", new[] { "Open the report page", "打开报告页面" } },
            { "rep.hide", new[] { "Hide", "隐藏" } },
            { "rep.saved", new[] { "Report saved: attach it on the report page.", "报告已保存：请在报告页面附上它。" } },
            { "rep.notsaved", new[] { "The report couldn't be saved.", "无法保存报告。" } },
            // After a run the game left a note about (its own logs\freeze_*.txt / crash_*.txt) or whose graphics stopped
            // (exit code 21): one sentence and one button that makes the ZIP and opens the report page (MakeReport).
            { "rep.freeze.note", new[] { "The game stopped responding last time and saved a note about what it was doing.", "上次游戏停止了响应，并保存了一份记录，写明它当时在做什么。" } },
            { "rep.crash.note", new[] { "The game closed unexpectedly last time and saved a note about it.", "上次游戏意外关闭，并保存了一份相关记录。" } },
            { "rep.gpu.note", new[] { "The graphics stopped working last time; the game saved a note about what the card was doing.", "上次图形停止了工作；游戏保存了一份记录，写明显卡当时在做什么。" } },
            { "rep.gpu", new[] { "The graphics stopped working last time.", "上次图形停止了工作。" } },
            { "rep.make", new[] { "Make a report", "生成报告" } },
            { "rep.made.desk", new[] { "The report {0} is on your desktop: add it to the page that just opened.", "报告 {0} 已保存在桌面上：请把它添加到刚刚打开的页面中。" } },
            { "rep.made.logs", new[] { "The report {0} is in GT5\\logs\\reports: add it to the page that just opened.", "报告 {0} 已保存在 GT5\\logs\\reports 中：请把它添加到刚刚打开的页面中。" } },
            { "nostart", new[] { "The game couldn't be started.", "无法启动游戏。" } },
            // The game stopped at its start: it was built on a PC with another processor (src/gt5_cpuguard.c, exit code
            // 22, after the install folder moved here). Update now builds it for this one (update.ps1 reads the same line).
            { "cpu.status", new[] { "The game was built for another processor: Update now builds it for this PC.", "游戏是为另一种处理器构建的：点击“立即更新”即可为这台电脑重新构建。" } },
            { "cpu.ask", new[] { "Build the game for this PC?", "为这台电脑构建游戏？" } },
            { "cpu.text", new[] { "This copy of the game was built on a PC with another processor. Update now builds it for this one; it takes a while, like the first install. Saves and settings stay.", "此游戏副本是在另一种处理器的电脑上构建的。“立即更新”会为这台电脑重新构建，与首次安装一样需要一些时间。存档和设置会保留。" } },
            { "cpu.old", new[] { "This PC's processor is too old for the game.", "这台电脑的处理器太旧，无法运行本游戏。" } },
            // The last update was stopped before the game was built (update.ps1's note .gt5\build-pending.txt).
            { "upd.unfinished", new[] { "The last update didn't finish: Update now completes it.", "上次更新没有完成：点击“立即更新”即可完成。" } },
            { "version", new[] { "Version", "版本" } },
            { "devbuild", new[] { "development build", "开发版本" } },
            // Display. The rows say what the game's own menu says (ps3recomp runtime\settings\gt5_settings_table.h).
            { "res", new[] { "Resolution", "分辨率" } },
            { "aa", new[] { "Anti-aliasing", "抗锯齿" } },
            { "aa.off", new[] { "Off", "关" } },
            { "aa.smaa", new[] { "SMAA", "SMAA" } },
            { "aa.dlaa", new[] { "DLAA", "DLAA" } },
            { "aa.q", new[] { "DLSS: Quality", "DLSS：质量" } },
            { "aa.b", new[] { "DLSS: Balanced", "DLSS：平衡" } },
            { "aa.p", new[] { "DLSS: Performance", "DLSS：性能" } },
            { "aa.u", new[] { "DLSS: Ultra Performance", "DLSS：超级性能" } },
            { "aa.c", new[] { "DLSS: custom scale", "DLSS：自定义比例" } },
            { "aa.fsr_aa", new[] { "FSR: Native AA", "FSR：原生抗锯齿" } },
            { "aa.fsr_q", new[] { "FSR: Quality", "FSR：质量" } },
            { "aa.fsr_b", new[] { "FSR: Balanced", "FSR：平衡" } },
            { "aa.fsr_p", new[] { "FSR: Performance", "FSR：性能" } },
            { "shadows", new[] { "Shadows", "阴影" } },
            { "shadows.standard", new[] { "Standard", "标准" } },
            { "shadows.high", new[] { "High", "高" } },
            { "shadows.ultra", new[] { "Ultra", "极高" } },
            // New shaders (LD_SHADERS), as the game's menu says it (gt5_settings_table.h, k_ch_shaders).
            { "shaders", new[] { "Asynchronous shader loading", "异步着色器加载" } },
            { "shaders.wait", new[] { "Off", "关" } },
            { "shaders.bg", new[] { "On", "开" } },
            // [prepare] Shaders made before the game starts (gt5.exe --prepare-shaders; GT5_PREPARE_SHADERS=0 off).
            { "prepare", new[] { "Prepare shaders before playing", "游戏前预先准备着色器" } },
            { "prepare.on", new[] { "On", "开" } },
            { "prepare.off", new[] { "Off", "关" } },
            { "prepare.help", new[] { "After an update or a settings change, the shaders this PC has used are made before the game starts, so races stutter less. Off: the game makes them when it first needs them.", "更新或更改设置后，会在游戏启动前准备好这台电脑用过的着色器，让比赛更少卡顿。关闭：游戏在第一次需要时才生成它们。" } },
            // The NVIDIA DLSS row under Anti-aliasing (an add-on: see class Addon). [[...]] is the link.
            { "dlss.name", new[] { "NVIDIA DLSS", "NVIDIA DLSS" } },
            { "dlss.note", new[] { "From NVIDIA, about 60 MB. Adding it accepts [[NVIDIA's licence]].", "来自 NVIDIA，约 60 MB。添加即表示接受 [[NVIDIA 的许可协议]]。" } },
            { "dlss.note.added", new[] { "NVIDIA's software, under [[NVIDIA's licence]].", "NVIDIA 的软件，适用 [[NVIDIA 的许可协议]]。" } },
            { "dlss.title.add", new[] { "Adding NVIDIA DLSS", "正在添加 NVIDIA DLSS" } },
            { "dlss.title.remove", new[] { "Removing NVIDIA DLSS", "正在移除 NVIDIA DLSS" } },
            { "dlss.ask.remove", new[] { "Remove NVIDIA DLSS?", "移除 NVIDIA DLSS？" } },
            { "dlss.ask.remove.text", new[] { "Anti-aliasing goes back to Off. You can add it again any time.", "抗锯齿会改回关闭。之后可随时再次添加。" } },
            { "dlss.added", new[] { "NVIDIA DLSS is ready: pick a mode in Anti-aliasing.", "NVIDIA DLSS 已就绪：在“抗锯齿”中选择模式即可。" } },
            { "dlss.notadded", new[] { "NVIDIA DLSS wasn't added.", "未添加 NVIDIA DLSS。" } },
            { "dlss.removed", new[] { "NVIDIA DLSS is removed.", "已移除 NVIDIA DLSS。" } },
            { "dlss.notremoved", new[] { "NVIDIA DLSS wasn't removed.", "未能移除 NVIDIA DLSS。" } },
            { "dlss.first", new[] { "Add NVIDIA DLSS first (the button below).", "请先添加 NVIDIA DLSS（下面的按钮）。" } },
            { "addon.add", new[] { "Add", "添加" } },
            { "addon.adding", new[] { "Adding...", "正在添加…" } },
            { "addon.added", new[] { "Added", "已添加" } },
            { "addon.remove", new[] { "Remove", "移除" } },
            { "addon.removing", new[] { "Removing...", "正在移除…" } },
            { "shape", new[] { "Screen shape", "画面比例" } },
            { "shape.help", new[] { "", "" } },
            { "shape.auto", new[] { "Auto (your monitor)", "自动（跟随显示器）" } },
            { "vmode", new[] { "Game's video mode", "游戏视频模式" } },
            { "vmode.help", new[] { "On a screen wider than 16:9, the game's 720p mode draws races at the full width, so they are sharper across. Not every screen is drawn wide, and the screens before a race take more graphics card time. Resolution sets how sharp either mode is drawn.", "在比 16:9 更宽的屏幕上，游戏的 720p 模式会按全宽绘制比赛画面，横向更清晰。并非每个画面都按宽屏绘制，赛前画面也更占显卡。两种模式的清晰度都由“分辨率”决定。" } },
            { "vmode.1080", new[] { "1080p (default)", "1080p（默认）" } },
            { "vmode.720", new[] { "720p, drawn wide on wide screens", "720p（宽屏时按全宽绘制）" } },
            { "fill", new[] { "Fill the screen", "铺满画面" } },
            { "fill.on", new[] { "On (no black border)", "开（无黑边）" } },
            { "fill.off", new[] { "Off (sharper, black border)", "关（更清晰，有黑边）" } },
            { "conv", new[] { "Smooth the final picture (test)", "平滑最终画面（测试）" } },
            { "conv.help", new[] { "The game's last copy of the 3D picture to the screen is read smoothed, as RPCS3 reads it. Off reads it sharp, as before, which can turn small bright details such as rain drops on the windscreen into hard squares. A test: the picture may look a little softer. From the next start.", "游戏把 3D 画面最后复制到屏幕时进行平滑读取，与 RPCS3 相同。关闭则与以前一样锐利读取，挡风玻璃上的雨滴等细小明亮的细节可能变成硬方块。测试功能：画面可能稍微柔和一些。下次启动生效。" } },
            { "window", new[] { "Window", "窗口" } },
            { "window.help", new[] { "", "" } },
            { "window.windowed", new[] { "Window", "窗口模式" } },
            { "window.max", new[] { "Maximized window", "最大化窗口" } },
            { "window.borderless", new[] { "Borderless full screen", "无边框全屏" } },
            { "monitor", new[] { "Monitor", "显示器" } },
            { "monitor.help", new[] { "", "" } },
            { "monitor.mouse", new[] { "Where the mouse is", "鼠标所在的显示器" } },
            { "monitor.main", new[] { "(main)", "（主）" } },
            { "size", new[] { "Window size", "窗口大小" } },
            { "size.help", new[] { "", "" } },
            { "size.default", new[] { "Default", "默认" } },
            { "speed", new[] { "Frame rate", "帧率" } },
            { "intro", new[] { "Skip the opening movie", "跳过开场动画" } },
            { "intro.help", new[] { "", "" } },
            // LAN play (BuildLanPage): two or more PCs on one network race each other (the Master Mod's LAN Battle).
            { "nav.lan", new[] { "LAN play", "局域网对战" } },
            { "lan.on", new[] { "Play on a local network", "在局域网中对战" } },
            { "lan.on.help", new[] { "Race other PCs on the same network: in the game, Online Race > LAN Battle.", "与同一网络中的其他电脑比赛：在游戏中选择 Online Race > LAN Battle。" } },
            { "lan.need", new[] { "Needs game update 2.11 with the Master Mod (Help > GT5 Master Mod).", "需要游戏更新 2.11 和 Master Mod（帮助 > GT5 Master Mod）。" } },
            { "lan.name.help", new[] { "The others see it in the room with the last number of this PC's address, like Jess-23. Letters A-Z, digits, - and _ only.", "其他人在房间里会看到这个名字，后面加上这台电脑地址的最后一个数字，例如 Jess-23。只能使用英文字母、数字、- 和 _。" } },
            { "lan.ip", new[] { "This PC", "这台电脑" } },
            { "lan.ip.help", new[] { "The network the other PCs are on. Give them this address.", "其他电脑所在的网络。把这个地址告诉他们。" } },
            { "lan.ip.none", new[] { "No network found", "未找到网络" } },
            { "lan.peers", new[] { "Other PCs", "其他电脑" } },
            { "lan.peers.help", new[] { "Their addresses, when their rooms don't show up. Separate them with commas.", "如果看不到他们的房间，在这里填写他们的地址，用逗号分隔。" } },
            { "lan.pw", new[] { "LAN password", "局域网密码" } },
            { "lan.pw.help", new[] { "Optional. With one, what the game sends on the network is encrypted, and only PCs with the same password see each other's rooms. Every PC needs the same one. Letters, digits, spaces, - and _.", "可选。设置后，游戏在网络上发送的数据会被加密，只有密码相同的电脑才能看到彼此的房间。每台电脑都要填写相同的密码。只能使用英文字母、数字、空格、- 和 _。" } },
            { "lan.fw", new[] { "Windows may ask once whether the game may use the network: allow it.", "Windows 可能会询问一次是否允许游戏使用网络：请允许。" } },
            // Online parties (BuildPartyPage): LAN play over the internet, a player hosting, through GT5Link.exe.
            { "nav.party", new[] { "Online parties", "在线联机" } },
            { "party.show", new[] { "Online parties (test version)", "在线联机（测试版）" } },
            { "party.show.help", new[] { "Adds the Online parties page: LAN play over the internet, with a party list to find each other. New, and not yet tried between two real PCs.", "添加“在线联机”页面：通过互联网进行局域网对战，并用派对列表找到彼此。这是新功能，还没有在两台真实电脑之间试过。" } },
            { "party.intro", new[] { "Race players over the internet. One player hosts, the race goes straight between your PCs, and the party list only brings you together.", "通过互联网与其他玩家比赛。由一名玩家做主机，比赛数据直接在你们的电脑之间传输，派对列表只负责让你们找到彼此。" } },
            { "party.list", new[] { "Open parties", "开放的派对" } },
            { "party.refresh", new[] { "Refresh", "刷新" } },
            { "party.loading", new[] { "Loading the parties...", "正在载入派对…" } },
            { "party.none", new[] { "No open parties right now. Open one below and share its code.", "现在没有开放的派对。可以在下面开一个，并分享它的代码。" } },
            { "party.offline", new[] { "The party list can't be reached right now.", "现在无法连接派对列表。" } },
            { "party.code", new[] { "Code", "代码" } },
            { "party.pw", new[] { "Password", "密码" } },
            { "party.join", new[] { "Join", "加入" } },
            { "party.open", new[] { "Open a party", "开一个派对" } },
            { "party.name", new[] { "Name", "名称" } },
            { "party.defname", new[] { "{0}'s party", "{0} 的派对" } },
            // The name an unnamed party gets when "Show my name" is unticked: the host's name stays out of public lists.
            { "party.defname.hidden", new[] { "Online party", "在线派对" } },
            { "party.slots", new[] { "Players", "人数" } },
            { "party.note", new[] { "Note", "备注" } },
            { "party.openbtn", new[] { "Open party", "开派对" } },
            { "party.other", new[] { "another version", "版本不同" } },
            { "party.full", new[] { "full", "已满" } },
            { "party.host", new[] { "host", "主机" } },
            { "party.you", new[] { "you", "你" } },
            { "party.leave", new[] { "Leave", "离开" } },
            { "party.invite", new[] { "Copy invite", "复制邀请" } },
            { "party.copied", new[] { "Invite copied: paste it in Discord.", "邀请已复制：粘贴到 Discord 即可。" } },
            { "party.info", new[] { "Code {0}  ·  you are player {1}", "代码 {0}  ·  你是第 {1} 位玩家" } },
            { "party.st.direct", new[] { "connected", "已连接" } },
            { "party.st.via", new[] { "connected through {0}", "经由 {0} 连接" } },
            { "party.st.connecting", new[] { "connecting", "连接中" } },
            { "party.st.reconnecting", new[] { "reconnecting", "重新连接中" } },
            { "party.starting", new[] { "Getting into the party...", "正在进入派对…" } },
            { "party.inplay", new[] { "Press Play to start the game in this party. In the game: Online Race > LAN Battle. The host makes the room and the others join it.", "按“开始游戏”在这个派对中启动游戏。在游戏中选择 Online Race > LAN Battle。主机创建房间，其他人加入。" } },
            { "party.ping", new[] { "Your ping to the host: {0} ms", "你到主机的延迟：{0} 毫秒" } },
            { "party.ishost", new[] { "You are the host.", "你是主机。" } },
            { "party.better", new[] { "{0} would be a better host: the highest ping in the party would be {1} ms instead of {2} ms.", "{0} 做主机会更好：派对中最高的延迟会是 {1} 毫秒，而不是 {2} 毫秒。" } },
            { "party.options", new[] { "If each player hosted (highest ping / average):", "如果由每位玩家做主机（最高延迟 / 平均）：" } },
            { "party.err.gone", new[] { "The party has closed.", "派对已关闭。" } },
            { "party.err.unreach", new[] { "The party list can't be reached right now. Check the internet connection and try again.", "现在无法连接派对列表。请检查网络连接后再试。" } },
            { "party.err.refused", new[] { "Couldn't join: {0}", "无法加入：{0}" } },
            { "party.err.code", new[] { "A party code has 6 letters and digits.", "派对代码由 6 个字母和数字组成。" } },
            { "party.err.nolink", new[] { "GT5Link.exe isn't there yet: run Update.bat once.", "还没有 GT5Link.exe：请运行一次 Update.bat。" } },
            { "party.nobat", new[] { "play.bat couldn't be prepared for the party.", "无法为派对准备 play.bat。" } },
            { "party.fw", new[] { "Windows may ask once whether GT5Link may use the network: allow it.", "Windows 可能会询问一次是否允许 GT5Link 使用网络：请允许。" } },
            { "party.help", new[] { "Help", "帮助" } },
            { "party.tips.title", new[] { "Online parties: how it works", "在线联机：使用方法" } },
            { "party.tips", new[] {
                "Hosting\r\n" +
                "•  Open a party here, press Play, then in the game: Online Race > LAN Battle > Create New.\r\n" +
                "•  Copy invite and paste the line in Discord, or tell your friends the 6-character code.\r\n\r\n" +
                "Joining\r\n" +
                "•  Pick a party in the list (or type its code) and Join. Press Play, then Online Race > LAN Battle and pick the host's room (Triangle refreshes the list).\r\n\r\n" +
                "Everyone needs\r\n" +
                "•  Game update 2.11 with the same Master Mod version, and a car in the garage. Parties on another version are greyed in the list.\r\n" +
                "•  The game started with Play while in the party. Windows may ask once whether GT5Link may use the network: allow it.\r\n\r\n" +
                "Ping\r\n" +
                "•  Each player's ping shows in the party. Under 80 ms is smooth; over 150 ms other cars may jump.\r\n" +
                "•  The page lists how the highest and average ping would look with each player as the host. If another player would be clearly better, the host can Leave and that player opens a new party.\r\n\r\n" +
                "If something doesn't work\r\n" +
                "•  \"Reconnecting\": that player's connection dropped. It keeps trying, through another player when it can, and a PC that restarts gets its place back within 2 minutes.\r\n" +
                "•  No room in the game: check that everyone is in the same party and started the game from here, and has the same game version.\r\n" +
                "•  Still stuck: Save logs, then ask on Discord with the zip file.",
                "做主机\r\n" +
                "•  在这里开一个派对，按“开始游戏”，然后在游戏中选择 Online Race > LAN Battle > Create New。\r\n" +
                "•  点“复制邀请”并粘贴到 Discord，或把 6 位代码告诉朋友。\r\n\r\n" +
                "加入\r\n" +
                "•  在列表中选择派对（或输入代码）并点“加入”。按“开始游戏”，然后选择 Online Race > LAN Battle，选主机的房间（三角键刷新列表）。\r\n\r\n" +
                "每个人都需要\r\n" +
                "•  游戏更新 2.11 和相同版本的 Master Mod，车库里至少有一辆车。版本不同的派对在列表中显示为灰色。\r\n" +
                "•  在派对中用“开始游戏”启动游戏。Windows 可能会询问一次是否允许 GT5Link 使用网络：请允许。\r\n\r\n" +
                "延迟\r\n" +
                "•  派对中会显示每位玩家的延迟。低于 80 毫秒很流畅；高于 150 毫秒时其他车可能会跳动。\r\n" +
                "•  页面会列出由每位玩家做主机时的最高和平均延迟。如果另一位玩家明显更合适，主机可以离开，由那位玩家开新的派对。\r\n\r\n" +
                "遇到问题时\r\n" +
                "•  “重新连接中”：那位玩家的连接断了。它会一直重试，能的话经由其他玩家连接；电脑重启后 2 分钟内会回到原来的位置。\r\n" +
                "•  游戏里看不到房间：确认大家在同一个派对、都从这里启动游戏，并且游戏版本相同。\r\n" +
                "•  仍然不行：保存日志，然后带着压缩文件到 Discord 提问。" } },
            { "party.ask", new[] { "Ask on Discord", "到 Discord 提问" } },
            { "party.close", new[] { "Close", "关闭" } },
            { "party.tip.list", new[] { "Open parties. Double-click one to join it. Greyed: another game version, or full.", "开放的派对。双击即可加入。灰色：游戏版本不同，或已满。" } },
            { "party.tip.code", new[] { "The party's 6-character code, from the list or from an invite.", "派对的 6 位代码，来自列表或邀请。" } },
            { "party.tip.pw", new[] { "Only for a party with a padlock: the host gives you the password.", "只有带锁的派对需要：密码由主机告诉你。" } },
            { "party.tip.slots", new[] { "How many players can join, you included.", "最多可加入的人数，包括你自己。" } },
            { "party.tip.note", new[] { "Shown in the list: the cars, the rules, a time.", "显示在列表中：用什么车、规则、时间等。" } },
            { "party.tip.open", new[] { "Opens a party with you as the host. Then press Play and create the room in the game.", "开一个由你做主机的派对。然后按“开始游戏”，在游戏中创建房间。" } },
            { "party.tip.invite", new[] { "Copies a line with the code to paste in Discord.", "复制一行带代码的文字，可以粘贴到 Discord。" } },
            { "party.tip.leave", new[] { "Leaves the party. If you are the host, the party closes for everyone.", "离开派对。如果你是主机，派对会为所有人关闭。" } },
            { "party.tip.members", new[] { "Everyone in the party, with their connection and ping to you.", "派对中的每个人，以及他们的连接和到你的延迟。" } },
            { "party.vis", new[] { "Who can find it", "谁能找到它" } },
            { "party.public", new[] { "Public (listed)", "公开（显示在列表中）" } },
            { "party.private", new[] { "Private (code only)", "私密（只能凭代码加入）" } },
            { "party.showname", new[] { "Show my name in public lists", "在公开列表中显示我的名字" } },
            { "party.hidden", new[] { "Hidden driver", "隐藏的车手" } },
            { "party.totals", new[] { "{0} open  ·  {1} players", "{0} 个开放  ·  {1} 位玩家" } },
            { "party.drivers", new[] { "Drivers: {0}", "车手：{0}" } },
            { "party.needpw", new[] { "This party has a password: type it next to Password, then press Join.", "这个派对有密码：在“密码”旁输入后，再按“加入”。" } },
            { "party.info.hidden", new[] { "your name is hidden in public lists", "你的名字在公开列表中隐藏" } },
            { "party.st.lobby", new[] { "through the lobby relay", "经由大厅中继" } },
            { "party.st.server", new[] { "through a relay server", "经由中继服务器" } },
            { "party.st.unreach", new[] { "can't be reached yet", "暂时无法连接" } },
            { "party.unreach", new[] { "Can't reach {0} yet: no direct path has worked so far. The link keeps trying by itself. If it stays like this, the help (?) on this page has what to try.",
                                       "暂时无法连接 {0}：到目前为止还没有可用的直接连接。连接程序会自己继续尝试。如果一直这样，可以看看本页的帮助 (?)。" } },
            { "party.unreach.relay", new[] { "Can't reach {0} yet: there is no direct path, and the lobby relay isn't available right now. The link keeps trying by itself.",
                                             "暂时无法连接 {0}：没有直接连接，大厅中继现在也不可用。连接程序会自己继续尝试。" } },
            { "party.tip.vis", new[] { "Public: the party is in the list for everyone. Private: it isn't in any list, and players join with its code (Copy invite puts it on the clipboard).",
                                       "公开：所有人都能在列表中看到这个派对。私密：它不在任何列表中，玩家凭代码加入（“复制邀请”会复制代码）。" } },
            { "party.tip.showname", new[] { "Untick to show as \"Hidden driver\" in public lists. The members of your party still see your name.",
                                            "取消勾选后，你在公开列表中显示为“隐藏的车手”。派对里的成员仍然能看到你的名字。" } },
            // The host's Kick (a button on each other player's row, or a right-click), and why a player is out of a party.
            { "party.kick", new[] { "Kick", "踢出" } },
            { "party.kick.menu", new[] { "Kick {0} from the party", "将 {0} 踢出派对" } },
            { "party.kick.title", new[] { "Kick a player", "踢出玩家" } },
            { "party.kick.ask", new[] { "Kick {0} from the party? They can't join this party again from the same internet connection for 30 minutes.",
                                        "要将 {0} 踢出派对吗？30 分钟内，对方无法从同一网络连接再次加入这个派对。" } },
            { "party.kick.done", new[] { "{0} was kicked from the party.", "{0} 已被踢出派对。" } },
            { "party.kick.fail", new[] { "Couldn't kick {0}: {1}", "无法踢出 {0}：{1}" } },
            { "party.tip.members.host", new[] { "Everyone in the party, with their connection and ping to you. As the host, you can kick a player with the Kick button on their row, or with a right-click.",
                                                "派对中的每个人，以及他们的连接和到你的延迟。作为主机，你可以用该行的“踢出”按钮或右键单击踢出玩家。" } },
            { "party.err.kicked", new[] { "The host removed you from the party. You can join other parties right away, and this one again after 30 minutes.",
                                          "主机把你移出了派对。你可以马上加入其他派对，30 分钟后也可以再次加入这个派对。" } },
            { "party.err.removed", new[] { "You were removed from the party.", "你已被移出派对。" } },
            { "party.err.closed", new[] { "This party was closed.", "这个派对已关闭。" } },
            { "party.err.expired", new[] { "Your place in the party was given up: this PC was out of touch for more than 2 minutes.", "你在派对中的位置已被释放：这台电脑超过 2 分钟没有联系。" } },
            { "party.err.host", new[] { "Couldn't open the party: {0}", "无法开派对：{0}" } },
            // The lobby relay when it says no: what happens and when it works again ({0}: this PC's time of 00:00 UTC).
            { "party.relay.flood", new[] { "The lobby relay is paused for you for 10 minutes: too much was sent through it at once. Direct connections still work, and the relay comes back by itself.",
                                           "大厅中继对你暂停 10 分钟：一次通过它发送的数据太多。直接连接仍然可用，中继之后会自动恢复。" } },
            { "party.relay.party", new[] { "This party has used its share of the lobby relay for today. It works again at {0}. Direct connections still work.",
                                           "这个派对今天的大厅中继额度已用完。{0} 后恢复。直接连接仍然可用。" } },
            { "party.relay.address", new[] { "Your internet connection has used its share of the lobby relay for today. It works again at {0}. Direct connections still work.",
                                             "你的网络连接今天的大厅中继额度已用完。{0} 后恢复。直接连接仍然可用。" } },
            { "party.relay.day", new[] { "The lobby relay has reached today's limit for everyone. It works again at {0}. Direct connections still work.",
                                         "大厅中继今天的总额度已用完。{0} 后恢复。直接连接仍然可用。" } },
            { "party.relay.busy", new[] { "The lobby relay isn't available right now. The link tries again by itself.", "大厅中继现在不可用。连接程序会自己再试。" } },
            // The party list's answers when hosting or joining is refused (its English sentences, in the player's language).
            { "party.no.hostban", new[] { "Parties can't be opened from this internet connection.", "无法从这个网络连接开派对。" } },
            { "party.no.joinban", new[] { "Parties can't be joined from this internet connection.", "无法从这个网络连接加入派对。" } },
            { "party.no.open3", new[] { "This internet connection already has 3 open parties. Close one first.", "这个网络连接已经开了 3 个派对。请先关闭一个。" } },
            { "party.no.hour", new[] { "Too many new parties from this internet connection in the last hour. Try again later.", "这个网络连接在过去一小时内开的派对太多了。请稍后再试。" } },
            { "party.no.joins", new[] { "Too many tries to join from this internet connection. Wait a few minutes and try again.", "这个网络连接尝试加入的次数太多了。请等几分钟再试。" } },
            { "party.no.kicked", new[] { "The host removed you from this party. You can join it again after 30 minutes.", "主机把你移出了这个派对。30 分钟后可以再次加入。" } },
            { "party.no.pwparty", new[] { "Too many wrong passwords for this party. Wait a few minutes and try again.", "这个派对的密码错误次数太多了。请等几分钟再试。" } },
            { "party.no.pwaddr", new[] { "Too many wrong passwords from this internet connection. Wait a few minutes and try again.", "这个网络连接输错密码的次数太多了。请等几分钟再试。" } },
            { "party.no.seats", new[] { "Too many players from this internet connection are in parties already.", "这个网络连接已经有太多玩家在派对中了。" } },
            { "party.no.pw", new[] { "Wrong password.", "密码错误。" } },
            { "party.no.code", new[] { "There is no open party with that code.", "没有使用这个代码的开放派对。" } },
            { "party.no.full", new[] { "The party is full.", "派对已满。" } },
            { "party.no.lobbyfull", new[] { "The party list is full right now. Try again later.", "派对列表现在已满。请稍后再试。" } },
            { "uname", new[] { "Player name", "玩家名称" } },
            { "uname.help", new[] { "The name the game shows on GT Life and beside the other drivers in a race, up to 16 characters. Empty: User. Used from the next start of the game.",
                                    "游戏在 GT Life 和比赛中与其他车手并列显示的名字，最多 16 个字符。留空为 User。下次启动游戏时生效。" } },
            { "speed.full", new[] { "60 fps", "60 fps" } },
            { "speed.30", new[] { "30 fps", "30 fps" } },
            { "speed.help", new[] { "For PCs that can't hold 60: the game draws 30 pictures a second and still runs at real speed, with less work for the processor.",
                                    "适合无法保持 60 帧的电脑：游戏每秒绘制 30 幅画面，仍以真实速度运行，处理器负担更轻。" } },
            { "speed.fgnote", new[] { "Frame generation, the next row, can make a picture between each two, so the screen shows 60 again.",
                                      "下一项“帧生成”可以在每两幅画面之间生成一幅，让屏幕重新显示 60 帧。" } },
            { "framegen", new[] { "Frame generation", "帧生成" } },
            { "fgmult", new[] { "Multiplier", "倍数" } },
            { "fg.off", new[] { "Off", "关" } },
            { "fg.on", new[] { "On", "开" } },
            { "fgmethod", new[] { "Generator", "生成器" } },
            { "fgmethod.auto", new[] { "Auto (best available)", "自动（最佳可用）" } },
            { "fgmethod.builtin", new[] { "Built-in", "内置" } },
            { "vsync", new[] { "Vertical sync", "垂直同步" } },
            { "vsync.on", new[] { "On", "开" } },
            { "vsync.off", new[] { "Off", "关" } },
            // The AMD FSR 3 row (an add-on, like NVIDIA DLSS).
            { "fsr.name", new[] { "AMD FSR 3", "AMD FSR 3" } },
            { "fsr.note", new[] { "From AMD, about 70 MB.", "来自 AMD，约 70 MB。" } },
            { "fsr.note.added", new[] { "", "" } },
            { "fsr.title.add", new[] { "Adding AMD FSR 3", "正在添加 AMD FSR 3" } },
            { "fsr.title.remove", new[] { "Removing AMD FSR 3", "正在移除 AMD FSR 3" } },
            { "fsr.ask.remove", new[] { "Remove AMD FSR 3?", "移除 AMD FSR 3？" } },
            { "fsr.ask.remove.text", new[] { "Frame generation will use another generator, and FSR anti-aliasing goes off. You can add it again any time.", "帧生成将改用其他生成器，FSR 抗锯齿也会关闭。之后可随时再次添加。" } },
            { "fsr.added", new[] { "AMD FSR 3 is ready.", "AMD FSR 3 已就绪。" } },
            { "fsr.notadded", new[] { "AMD FSR 3 wasn't added.", "未添加 AMD FSR 3。" } },
            { "fsr.removed", new[] { "AMD FSR 3 is removed.", "已移除 AMD FSR 3。" } },
            { "fsr.notremoved", new[] { "AMD FSR 3 wasn't removed.", "未能移除 AMD FSR 3。" } },
            { "fsr.first", new[] { "Add AMD FSR 3 first (the button below).", "请先添加 AMD FSR 3（下面的按钮）。" } },
            { "renderer", new[] { "Renderer", "渲染器" } },
            { "renderer.dx12", new[] { "DirectX 12", "DirectX 12" } },
            { "renderer.vk", new[] { "Vulkan (experimental)", "Vulkan（实验性）" } },
            // Under Renderer while Vulkan is chosen: the rows it does nothing with yet are greyed.
            { "renderer.dx12only", new[] { "Greyed settings need DirectX 12.", "灰色的设置需要 DirectX 12。" } },
            { "camera", new[] { "Camera", "视角" } },
            { "cockpit.game", new[] { "As in the game", "游戏原样" } },
            { "cpreset", new[] { "Camera preset", "视角预设" } },
            { "cpreset.help", new[] { "A preset is the camera settings below under one name: pick one to apply it, then change anything you like. Save keeps the settings as they are now as a preset of your own.",
                                      "预设是下面这些视角设置的一个组合：选择即可应用，之后仍可随意调整。“保存”会把当前设置存为你自己的预设。" } },
            { "cpreset.custom", new[] { "Your own settings", "自定义设置" } },
            { "cpreset.sim", new[] { "Steering wheel: narrow and steady", "方向盘：窄视野、稳定" } },
            { "cpreset.wide", new[] { "Wide view", "宽视野" } },
            { "cpreset.steady", new[] { "Steady view", "稳定视角" } },
            { "cpreset.turns", new[] { "Controller: look into turns", "手柄：转弯时看向弯道" } },
            { "cpreset.saveas", new[] { "Save as a preset", "保存为预设" } },
            { "cfov", new[] { "Cockpit field of view", "车内视野" } },
            { "cfov.help", new[] { "", "" } },
            { "ofov", new[] { "Outside views' field of view", "车外视野" } },
            { "ofov.help", new[] { "Bumper, roof and chase views.", "保险杠、车顶和追尾视角。" } },
            { "chdist", new[] { "Chase view distance", "追尾视角距离" } },
            { "chdist.help", new[] { "Against each car's own. Lower is closer.", "以每辆车自己的距离为准。数值越低越近。" } },
            { "chhigh", new[] { "Chase view height", "追尾视角高度" } },
            { "chhigh.help", new[] { "Against each car's own. Lower is nearer the road.", "以每辆车自己的高度为准。数值越低越贴近路面。" } },
            { "orbit", new[] { "Look around with the right stick", "右摇杆环视" } },
            { "orbit.help", new[] { "The controller's right stick swings the chase camera around your car and turns the bumper, cockpit and roof views to the side; let go and it swings back.", "手柄右摇杆让追尾镜头绕车转动，并让保险杠、车内和车顶视角转向侧面，松开后回到原位。" } },
            { "cfov.wider", new[] { "{0}° wider", "加宽 {0}°" } },
            { "cfov.narrower", new[] { "{0}° narrower", "缩小 {0}°" } },
            { "cseat", new[] { "Seat forward / back", "座椅前后" } },
            { "cseat.help", new[] { "", "" } },
            { "cseat.fwd", new[] { "{0} cm forward", "向前 {0} 厘米" } },
            { "cseat.back", new[] { "{0} cm back", "向后 {0} 厘米" } },
            { "cheight", new[] { "Seat height", "座椅高度" } },
            { "cheight.up", new[] { "{0} cm higher", "升高 {0} 厘米" } },
            { "cheight.down", new[] { "{0} cm lower", "降低 {0} 厘米" } },
            { "chead", new[] { "Head movement", "头部晃动" } },
            { "chead.help", new[] { "How much the driver's head moves with braking, corners and bumps.", "刹车、过弯和颠簸时驾驶员头部的晃动幅度。" } },
            { "chead.none", new[] { "None", "无" } },
            { "clevel", new[] { "Keep the horizon level", "保持地平线水平" } },
            { "clevel.help", new[] { "The cockpit view turns with the car but never tilts sideways.", "车内视角随车转动，但不会左右倾斜。" } },
            { "clook", new[] { "Look into turns", "转弯时看向弯道" } },
            { "clook.help", new[] { "The cockpit view turns toward the steering (wheel, mouse steering or stick), this far at full lock.", "车内视角随转向（方向盘、鼠标转向或摇杆）转动，满舵时转到此角度。" } },
            { "clook.off", new[] { "Off", "关" } },
            // The game's trophies (TrophiesForm, the Play page's line).
            { "tro.title", new[] { "Trophies", "奖杯" } },
            { "tro.button", new[] { "Trophies...", "奖杯..." } },
            { "tro.line", new[] { "Trophies: {0} of {1}", "奖杯：{0} / {1}" } },
            { "tro.count", new[] { "{0} of {1} earned", "已获得 {0} / {1}" } },
            // The PC's processor check (the Play page's line, AddPcCheckLine; pc-check.ps1).
            { "cpu.line", new[] { "Processors {0} gave wrong answers in a check on {1}: the game and the build tools keep off them.", "处理器 {0} 在 {1} 的检查中给出了错误的结果：游戏和构建工具不再使用它们。" } },
            { "cpu.line1", new[] { "Processor {0} gave wrong answers in a check on {1}: the game and the build tools keep off it.", "处理器 {0} 在 {1} 的检查中给出了错误的结果：游戏和构建工具不再使用它。" } },
            { "cpu.and", new[] { "{0} and {1}", "{0} 和 {1}" } },
            { "cpu.again", new[] { "Check again", "重新检查" } },
            { "cpu.more", new[] { "What to do", "怎么办" } },
            { "cpu.title", new[] { "Checking the processors", "正在检查处理器" } },
            { "cpu.done", new[] { "The processors were checked again.", "已重新检查处理器。" } },
            { "tro.intro", new[] { "The game's own trophies, earned as you play. They are kept on this PC (GT5\\gamedata\\trophies) and are not sent to PlayStation Network.", "游戏自带的奖杯，随游玩获得。它们只保存在这台电脑上（GT5\\gamedata\\trophies），不会发送到 PlayStation Network。" } },
            { "tro.hidden", new[] { "Hidden trophy", "隐藏奖杯" } },
            { "tro.hidden.detail", new[] { "Keep playing to find out.", "继续游玩即可揭晓。" } },
            { "tro.earned", new[] { "Earned", "已获得" } },
            { "tro.p", new[] { "Platinum", "白金" } },
            { "tro.g", new[] { "Gold", "金" } },
            { "tro.s", new[] { "Silver", "银" } },
            { "tro.b", new[] { "Bronze", "铜" } },
            { "htrack", new[] { "Head tracking", "头部追踪" } },
            { "htrack.help", new[] { "Your own head turns the driver's in the cockpit view. Needs OpenTrack on this PC (or a phone app) with its output set to \"UDP over network\", address 127.0.0.1 (a phone: this PC's address), and the port below. README: Head tracking.", "在车内视角中，你的头部带动驾驶员的头部。需要本机上的 OpenTrack（或手机应用），输出设为“UDP over network”，地址 127.0.0.1（手机：本机地址），端口见下。详见 README：Head tracking。" } },
            { "htrack.off", new[] { "Off", "关" } },
            { "htrack.pc", new[] { "On: a tracker on this PC", "开：本机上的追踪软件" } },
            { "htrack.net", new[] { "On: from the network too (phone app)", "开：也接收网络（手机应用）" } },
            { "htport", new[] { "Head tracking port", "头部追踪端口" } },
            { "colours", new[] { "Colours", "色彩" } },
            { "collook", new[] { "Colour look", "色彩风格" } },
            { "collook.help", new[] { "Changes the colours of the whole picture, the game's own menus included. The four numbers below work on top of it. DirectX 12 only, and not with frame generation. README: Colour look.", "改变整个画面的色彩，包括游戏自带的菜单。下面四个数值在此基础上叠加。仅限 DirectX 12，开启帧生成时无效。README：Colour look。" } },
            { "collook.vivid", new[] { "Vivid", "鲜艳" } },
            { "collook.warm", new[] { "Warm", "暖色" } },
            { "collook.cool", new[] { "Cool", "冷色" } },
            { "collook.soft", new[] { "Soft", "柔和" } },
            { "collook.mono", new[] { "Black and white", "黑白" } },
            { "lcolour", new[] { "Colour strength", "色彩浓度" } },
            { "lcontrast", new[] { "Contrast", "对比度" } },
            { "lbright", new[] { "Brightness", "亮度" } },
            { "lwarm", new[] { "Warmth", "色温" } },
            { "lnums.help", new[] { "Colour strength and Contrast: 100 is the game's own. Brightness and Warmth: 0 is the game's own; a higher Warmth is more red, a lower one more blue.", "色彩浓度和对比度：100 为游戏原样。亮度和色温：0 为游戏原样；色温越高越偏红，越低越偏蓝。" } },
            { "inrace", new[] { "In a race", "比赛中" } },
            { "hinputs", new[] { "Show pedals and steering", "显示踏板和转向" } },
            { "hinputs.help", new[] { "In a race, bottom right: the steering above, the brake to the left and the accelerator to the right.", "比赛中显示在右下角：上方为转向，左侧为刹车，右侧为油门。" } },
            { "hdelta", new[] { "Show lap time difference", "显示圈速差" } },
            { "hradar", new[] { "Radar", "雷达" } },
            { "hradar.help", new[] { "In a race, a small view from above: your car red in the middle, the cars around it blue (amber when beside you), rings at half the range and at the range.", "比赛中显示一个小俯视图：你的车为红色位于中间，周围的车为蓝色（在你旁边时为琥珀色），圆环分别表示一半范围和完整范围。" } },
            { "hradar.off", new[] { "Off", "关" } },
            { "hradar.on", new[] { "While driving", "驾驶时" } },
            { "hradar.near", new[] { "Only with a car close by", "仅在附近有车时" } },
            { "hradarr", new[] { "Radar range", "雷达范围" } },
            { "hradarr.help", new[] { "How far the radar looks around your car. Cars farther away are left out.", "雷达在你的车周围探测的距离。更远的车不显示。" } },
            { "hradarp", new[] { "Radar position", "雷达位置" } },
            { "hradarp.left", new[] { "Left", "左侧" } },
            { "hradarp.right", new[] { "Right", "右侧" } },
            { "hradarp.bottom", new[] { "Bottom middle", "底部中间" } },
            { "hradars", new[] { "Radar size", "雷达大小" } },
            { "hradars.small", new[] { "Small", "小" } },
            { "hradars.normal", new[] { "Normal", "正常" } },
            { "hradars.large", new[] { "Large", "大" } },
            { "hradarl", new[] { "Radar style", "雷达样式" } },
            { "hradarl.help", new[] { "Standard: rings, the other cars blue (amber beside you). Crosshair: lines through your car, faint rings, light grey cars, and an orange cone toward any car close beside, behind or ahead of you. Minimal: no background, only the cars and a red cone.", "标准：带圆环，其他车为蓝色（在你旁边时为琥珀色）。十字线：穿过你的车的直线、淡淡的圆环、浅灰色的车，并有一个橙色扇形指向紧挨在你旁边、后方或前方的车。极简：没有背景，只有车和红色扇形。" } },
            { "hradarl.std", new[] { "Standard", "标准" } },
            { "hradarl.cross", new[] { "Crosshair", "十字线" } },
            { "hradarl.min", new[] { "Minimal", "极简" } },
            { "hradarp.top", new[] { "Top middle", "顶部中间" } },
            { "hradarp.custom", new[] { "Own place", "自定义位置" } },
            { "hradarp.help", new[] { "Own place: the two rows below say where, in percent of the picture.", "自定义位置：由下面两行设定位置，以画面的百分比表示。" } },
            { "hradarx", new[] { "Own place: left to right", "自定义位置：左右" } },
            { "hradarx.help", new[] { "0 % is the left edge, 50 % the middle, 100 % the right edge. The whole radar stays on the picture.", "0% 为左边缘，50% 为中间，100% 为右边缘。雷达始终完整显示在画面内。" } },
            { "hradary", new[] { "Own place: top to bottom", "自定义位置：上下" } },
            { "hradary.help", new[] { "0 % is the top edge, 50 % the middle, 100 % the bottom edge. The whole radar stays on the picture.", "0% 为上边缘，50% 为中间，100% 为下边缘。雷达始终完整显示在画面内。" } },
            { "hdelta.help", new[] { "This lap against your best whole lap of this drive, at the same place on the track. It shows from the lap after your first whole lap.", "当前圈与本次驾驶中最快完整圈在赛道同一位置的时间差。跑完第一个完整圈后的下一圈开始显示。" } },
            { "tele", new[] { "Send car data to other programs", "向其他程序发送车辆数据" } },
            { "tele.help", new[] { "For dashboards, rev lights and bass shakers: revs, speed, gear, pedals and lap times go out over UDP while you drive. README: Car data for other programs.", "用于仪表盘、转速灯和震动器：驾驶时通过 UDP 发送转速、速度、挡位、踏板和圈速。详见 README：Car data for other programs。" } },
            { "tele.off", new[] { "Off", "关" } },
            { "tele.dirt", new[] { "DiRT Rally format (SimHub, port 20777)", "DiRT Rally 格式（SimHub，端口 20777）" } },
            { "tele.og", new[] { "OutGauge format (rev lights, port 4444)", "OutGauge 格式（转速灯，端口 4444）" } },
            { "lpixels", new[] { "Old-console picture", "老主机画面" } },
            { "lpixels.help", new[] { "Big square pixels and fewer colours, like a late-1990s console. Only a look: the game does not run faster with it. Not with frame generation.",
                                      "大方块像素、较少颜色，像 1990 年代末的主机。仅是画面风格：游戏不会因此变快。开启帧生成时无效。" } },
            { "lpixels.off", new[] { "Off", "关" } },
            { "lpixels.480", new[] { "480 lines", "480 行" } },
            { "lpixels.360", new[] { "360 lines", "360 行" } },
            { "lpixels.240", new[] { "240 lines (1999)", "240 行（1999）" } },
            { "lpixels.144", new[] { "144 lines", "144 行" } },
            { "discord", new[] { "Discord application ID", "Discord 应用 ID" } },
            { "discord.help", new[] { "Shows the game on your Discord profile while you play: the time played, and on track the lap and your position. Make an application at discord.com/developers/applications (its name is what Discord shows) and paste its Application ID here. Empty: off. Used from the next start of the game. README: Discord.",
                                      "游玩时把游戏显示在你的 Discord 个人资料上：已玩时间，在赛道上还有圈数和名次。在 discord.com/developers/applications 创建一个应用（它的名称就是 Discord 显示的名称），然后把它的 Application ID 粘贴到这里。留空：关闭。下次启动游戏时生效。详见 README：Discord。" } },
            { "teleaddr", new[] { "Send it to", "发送到" } },
            { "teleaddr.help", new[] { "Empty: this PC. Another PC or a phone on your network: its address, such as 192.168.1.20. A port can follow: 192.168.1.20:20777.", "留空：本机。网络中的另一台电脑或手机：填其地址，例如 192.168.1.20。可以加端口：192.168.1.20:20777。" } },
            // Controls
            { "triggers", new[] { "Triggers", "扳机键" } },
            { "triggers.drive", new[] { "Throttle and brake", "油门和刹车" } },
            { "triggers.ps3", new[] { "As on a PS3 pad", "与 PS3 手柄相同" } },
            { "symbols", new[] { "Button symbols", "按键图标" } },
            { "symbols.game", new[] { "As in the game", "游戏原样" } },
            { "symbols.xbox", new[] { "Xbox", "Xbox" } },
            { "symbols.keys", new[] { "Keyboard", "键盘" } },
            { "symbols.auto", new[] { "Automatic", "自动" } },
            { "padbg", new[] { "Controller works when the game isn't in front", "游戏不在前台时手柄仍可用" } },
            { "clip", new[] { "Keep the mouse inside the window", "鼠标限制在窗口内" } },
            { "wheel", new[] { "Steering wheel", "方向盘" } },
            { "wheel.help", new[] { "", "" } },
            { "wheel.on", new[] { "Use one if connected", "已连接时使用" } },
            { "wheel.off", new[] { "Don't look for a wheel", "不使用方向盘" } },
            { "range", new[] { "Wheel rotation", "方向盘转角" } },
            { "range.help", new[] { "", "" } },
            { "ffb", new[] { "Force feedback strength", "力反馈强度" } },
            { "ffbinv", new[] { "Forces push the wrong way (invert)", "力反馈方向相反（反转）" } },
            { "pedaldz", new[] { "Pedal dead zone", "踏板死区" } },
            { "mouse", new[] { "Steer with the mouse", "用鼠标转向" } },
            { "mouse.help", new[] { "", "" } },
            { "msens", new[] { "Mouse steering speed", "鼠标转向灵敏度" } },
            { "msens.help", new[] { "", "" } },
            { "msens.normal", new[] { "Normal", "正常" } },
            { "mcenter", new[] { "Wheel straightens by itself", "方向盘自动回正" } },
            { "mcenter.help", new[] { "", "" } },
            { "mcenter.slow", new[] { "Slowly", "慢" } },
            { "mcenter.mid", new[] { "Medium", "中" } },
            { "mcenter.fast", new[] { "Quickly", "快" } },
            { "padsteer", new[] { "Steer with the stick, without delay", "用摇杆转向，无延迟" } },
            { "padsteer.help", new[] { "", "" } },
            { "padlock", new[] { "Stick steering lock", "摇杆转向幅度" } },
            { "padsteer.short", new[] { "Stick steering", "摇杆转向" } },
            { "mouse.short", new[] { "Mouse steering", "鼠标转向" } },
            // The Play page: how to reach the game's own settings ({0}: the menu key, and the controller's buttons).
            { "menukey", new[] { "In the game, {0} opens the settings.", "游戏中按 {0} 打开设置。" } },
            // Keyboard keys (PS3_KEYS)
            { "kb.title", new[] { "Keyboard keys", "键盘按键" } },
            { "kb.help", new[] { "", "" } },
            { "kb.views", new[] { "Left View, Right View, Flash Lights: give them a button in the game first.", "左视角、右视角、闪灯：先在游戏中为它们分配按钮。" } },
            { "kb.reset", new[] { "Reset to defaults", "恢复默认" } },
            { "kb.press", new[] { "Press a key...", "请按一个键..." } },
            { "kb.none", new[] { "(no key)", "（无按键）" } },
            // Profiles for one wheel or controller (GT5\controls\*.txt, read by the game's input layer)
            { "prof.title", new[] { "Profiles for a wheel or controller", "方向盘或手柄的配置文件" } },
            { "prof.help", new[] { "A profile changes one device only: its buttons, its axes and how its sticks, pedals or rim respond. Nothing changes until you save one. Profiles are small text files in GT5\\controls that you can share.", "配置文件只改变一个设备：它的按键、轴，以及摇杆、踏板或方向盘的响应。保存之前不会有任何改变。配置文件是 GT5\\controls 中的小文本文件，可以分享。" } },
            { "prof.device", new[] { "Device", "设备" } },
            { "prof.rescan", new[] { "Look again", "重新查找" } },
            { "prof.kind", new[] { "It is a", "类型" } },
            { "prof.kind.wheel", new[] { "Wheel", "方向盘" } },
            { "prof.kind.pad", new[] { "Controller", "手柄" } },
            { "prof.anywheel", new[] { "Every wheel", "所有方向盘" } },
            { "prof.anypad", new[] { "Every controller", "所有手柄" } },
            { "prof.saved", new[] { "{0} (saved, not connected)", "{0}（已保存，未连接）" } },
            { "prof.live", new[] { "Now: buttons held {0}; axes {1}", "当前：按住的按键 {0}；轴 {1}" } },
            { "prof.live.none", new[] { "Connect the device and press Look again to see what it sends.", "连接设备并按“重新查找”即可看到它发送的内容。" } },
            { "prof.name", new[] { "Name (optional)", "名称（可选）" } },
            { "prof.axes", new[] { "Axes", "轴" } },
            { "prof.steer", new[] { "Steering", "转向" } },
            { "prof.throttle", new[] { "Throttle pedal", "油门踏板" } },
            { "prof.brake", new[] { "Brake pedal", "刹车踏板" } },
            { "prof.clutch", new[] { "Clutch pedal", "离合踏板" } },
            { "prof.default", new[] { "As the game sets it", "游戏默认" } },
            { "prof.slider", new[] { "Slider {0}", "滑块 {0}" } },
            { "prof.none", new[] { "None", "无" } },
            { "prof.reversed", new[] { "Reversed", "反向" } },
            { "prof.buttons", new[] { "Buttons", "按键" } },
            { "prof.wbtn.help", new[] { "Click a row, then press the button on the wheel. × gives the row back to the game.", "点击一行，然后按下方向盘上的按键。× 恢复为游戏默认。" } },
            { "prof.pbtn.help", new[] { "Which of the controller's buttons gives each PS3 button.", "每个 PS3 按键由手柄上的哪个按键触发。" } },
            { "prof.press", new[] { "Press a button...", "请按一个按键..." } },
            { "prof.btn.n", new[] { "Button {0}", "按键 {0}" } },
            { "prof.btn.sh", new[] { "Shifter button {0}", "换挡器按键 {0}" } },
            { "prof.gear", new[] { "Gear {0}", "{0} 挡" } },
            { "prof.gearr", new[] { "Reverse gear", "倒挡" } },
            { "prof.songnext", new[] { "Your music: next song", "自己的音乐：下一首" } },
            { "prof.songprev", new[] { "Your music: previous song", "自己的音乐：上一首" } },
            { "prof.curves", new[] { "Response", "响应" } },
            { "prof.curves.help", new[] { "Dead zone: the first part of the travel does nothing. End: the last part already gives all. Linearity: above 1 is gentler at first, below 1 quicker. Least: the smallest movement past the centre gives this much (with a dead zone of 0). Most: the most it gives.", "死区：行程的开始部分不起作用。末端：行程的最后部分已是全量。线性度：大于 1 起初更柔和，小于 1 更快。最小：越过中心的最小移动给出这么多（死区为 0 时）。最大：给出的最大值。" } },
            { "prof.own", new[] { "Tick a row to give it a curve of its own. Not ticked, it responds as it does now, as its numbers show.",
                                  "勾选一行即可为它设置自己的曲线。不勾选时，它的响应和现在一样，如数字所示。" } },
            { "prof.dz", new[] { "Dead zone", "死区" } },
            { "prof.end", new[] { "End", "末端" } },
            { "prof.lin", new[] { "Linearity", "线性度" } },
            { "prof.start", new[] { "Least", "最小" } },
            { "prof.max", new[] { "Most", "最大" } },
            { "prof.lstick", new[] { "Left stick", "左摇杆" } },
            { "prof.rstick", new[] { "Right stick", "右摇杆" } },
            { "prof.ltrig", new[] { "L2 trigger", "L2 扳机" } },
            { "prof.rtrig", new[] { "R2 trigger", "R2 扳机" } },
            { "prof.watch", new[] { "If the wheel stops responding in a race, the game reconnects it", "比赛中方向盘停止响应时，游戏会重新连接它" } },
            { "prof.save", new[] { "Save profile", "保存配置文件" } },
            { "prof.remove", new[] { "Remove profile", "删除配置文件" } },
            { "prof.folder", new[] { "Open the folder", "打开文件夹" } },
            { "prof.state.none", new[] { "No profile for this device: the game uses its own settings.", "此设备没有配置文件：游戏使用自己的设置。" } },
            { "prof.state.any", new[] { "No profile of its own: the game uses {0}, the one for every device of this kind. Saving here makes one for this device only.",
                                        "没有它自己的配置文件：游戏使用 {0}，即适用于此类所有设备的配置文件。在此保存只会为这个设备创建一个。" } },
            { "prof.state.file", new[] { "Profile: {0}", "配置文件：{0}" } },
            { "prof.state.saved", new[] { "Saved as {0}. The game reads it when it starts.", "已保存为 {0}。游戏启动时读取。" } },
            { "prof.state.changed", new[] { "Changed, not saved yet.", "已更改，尚未保存。" } },
            { "prof.state.removed", new[] { "Removed. The game uses its own settings for this device.", "已删除。游戏对此设备使用自己的设置。" } },
            { "prof.state.fail", new[] { "It couldn't be saved: {0}", "无法保存：{0}" } },
            { "prof.remove.ask", new[] { "Remove the profile {0}?", "删除配置文件 {0}？" } },
            { "kb.stick", new[] { "Sticks (full tilt)", "摇杆（推到底）" } },
            { "kb.a.cross", new[] { "Accelerate, OK", "加速、确定" } },
            { "kb.a.square", new[] { "Brake", "刹车" } },
            { "kb.a.r2", new[] { "Shift up", "升挡" } },
            { "kb.a.l2", new[] { "Shift down", "降挡" } },
            { "kb.a.circle", new[] { "Handbrake, Back", "手刹、返回" } },
            { "kb.a.triangle", new[] { "Reverse", "倒车" } },
            { "kb.a.l1", new[] { "Look back", "后视" } },
            { "kb.a.r1", new[] { "Headlights: flash, high/low beam", "大灯：闪灯、远/近光" } },
            { "kb.a.l3", new[] { "Horn", "喇叭" } },
            { "kb.a.r3", new[] { "Windscreen wipers", "雨刷" } },
            { "kb.a.select", new[] { "Change view (camera)", "切换视角" } },
            { "kb.a.start", new[] { "Pause", "暂停" } },
            { "kb.a.up", new[] { "Ghost, menu up", "幽灵车、菜单上" } },
            { "kb.a.down", new[] { "Menu down", "菜单下" } },
            { "kb.a.left", new[] { "Steer left, menu left", "左转、菜单左" } },
            { "kb.a.right", new[] { "Steer right, menu right", "右转、菜单右" } },
            { "kb.a.lstick_up", new[] { "(nothing by default)", "（默认无）" } },
            { "kb.a.lstick_down", new[] { "(nothing by default)", "（默认无）" } },
            { "kb.a.lstick_left", new[] { "Steer left", "左转" } },
            { "kb.a.lstick_right", new[] { "Steer right", "右转" } },
            { "kb.a.rstick_up", new[] { "Accelerate", "加速" } },
            { "kb.a.rstick_down", new[] { "Brake", "刹车" } },
            { "kb.a.rstick_left", new[] { "(nothing by default)", "（默认无）" } },
            { "kb.a.rstick_right", new[] { "(nothing by default)", "（默认无）" } },
            { "kb.b.cross", new[] { "Cross", "✕" } }, { "kb.b.square", new[] { "Square", "□" } },
            { "kb.b.circle", new[] { "Circle", "○" } }, { "kb.b.triangle", new[] { "Triangle", "△" } },
            { "kb.b.l1", new[] { "L1", "L1" } }, { "kb.b.r1", new[] { "R1", "R1" } }, { "kb.b.l2", new[] { "L2", "L2" } },
            { "kb.b.r2", new[] { "R2", "R2" } }, { "kb.b.l3", new[] { "L3 (left stick press)", "L3（按下左摇杆）" } },
            { "kb.b.r3", new[] { "R3 (right stick press)", "R3（按下右摇杆）" } },
            { "kb.b.select", new[] { "Select", "Select" } }, { "kb.b.start", new[] { "Start", "Start" } },
            { "kb.b.up", new[] { "D-pad up", "十字键上" } }, { "kb.b.down", new[] { "D-pad down", "十字键下" } },
            { "kb.b.left", new[] { "D-pad left", "十字键左" } }, { "kb.b.right", new[] { "D-pad right", "十字键右" } },
            { "kb.b.lstick_up", new[] { "Left stick up", "左摇杆上" } }, { "kb.b.lstick_down", new[] { "Left stick down", "左摇杆下" } },
            { "kb.b.lstick_left", new[] { "Left stick left", "左摇杆左" } }, { "kb.b.lstick_right", new[] { "Left stick right", "左摇杆右" } },
            { "kb.b.rstick_up", new[] { "Right stick up", "右摇杆上" } }, { "kb.b.rstick_down", new[] { "Right stick down", "右摇杆下" } },
            { "kb.b.rstick_left", new[] { "Right stick left", "右摇杆左" } }, { "kb.b.rstick_right", new[] { "Right stick right", "右摇杆右" } },
            // Game
            { "lang", new[] { "Game language", "游戏语言" } },
            { "lang.help", new[] { "Only languages your disc has.", "仅限光盘包含的语言。" } },
            { "lang.system", new[] { "Same as Windows", "与 Windows 相同" } },
            { "mods", new[] { "Mods", "模组" } },
            // The Mods page (BuildModsPage), Add patches from RPCS3 (Rpcs3Form), the update window for -Mods.
            { "nav.mods", new[] { "Mods", "模组" } },
            { "mods.intro", new[] { "Everything that changes the game. A tick takes effect the next time you start the game. A mod that changes the game's code is built into the game, so after adding or removing one the game is built again (about 10 minutes).", "所有改变游戏的内容都在这里。勾选在下次启动游戏时生效。修改游戏代码的模组会构建进游戏，所以添加或移除后需要重新构建游戏（约 10 分钟）。" } },
            { "mods.game", new[] { "Game mods", "游戏模组" } },
            { "mods.none", new[] { "No mods yet. Install one someone shared, add patches from RPCS3, or make your own (MODDING.md says how).", "还没有模组。可以安装别人分享的模组、从 RPCS3 添加补丁，或自己制作（见 MODDING.md）。" } },
            { "mods.by", new[] { "RPCS3 patch by {0}.", "RPCS3 补丁，作者 {0}。" } },
            { "mods.code", new[] { "Changes the game's code.", "修改游戏代码。" } },
            { "mods.data", new[] { "Changes the game's data.", "修改游戏数据。" } },
            { "mods.cars", new[] { "Changes car stats. In LAN play and online parties your name ends in -mod, so other players can see it.",
                                   "修改车辆性能数据。在局域网对战和在线派对中，你的名字会以 -mod 结尾，其他玩家都能看到。" } },
            { "mods.files", new[] { "Replaces files of the game. In LAN play and online parties your name ends in -mod, so other players can see it.",
                                    "替换游戏的文件。在局域网对战和在线派对中，你的名字会以 -mod 结尾，其他玩家都能看到。" } },
            { "mods.remove", new[] { "Remove", "移除" } },
            // Mods as zip files (scripts\mod_tool.py): install one someone shared, share one of your own, and what a
            // mod's row says when it can't work as it is.
            { "mods.share", new[] { "Share...", "分享..." } },
            { "mods.add", new[] { "Install a mod (.zip)...", "安装模组（.zip）..." } },
            { "mods.folder", new[] { "Open the mods folder", "打开模组文件夹" } },
            { "mods.add.help", new[] { "A mod someone shared is a zip with a mod.json in it. Install checks it against this copy of the game and puts it in GT5\\mods; Share makes such a zip from a mod of yours.",
                                       "别人分享的模组是一个内含 mod.json 的 zip。安装时会按这份游戏进行检查，然后放进 GT5\\mods；分享则把你自己的模组打包成这样的 zip。" } },
            { "mods.author", new[] { "By {0}.", "作者：{0}。" } },
            { "mods.version", new[] { "Version {0}.", "版本 {0}。" } },
            { "mods.s.other", new[] { "Made for another version of the game: it does nothing on this one.", "为其他版本的游戏制作：在这个版本上不起作用。" } },
            { "mods.s.notbuilt", new[] { "Not in the game yet: press Build the game again.", "尚未进入游戏：请点“重新构建游戏”。" } },
            { "mods.s.clash", new[] { "Changes the same place as {0}: only one of them can work at a time.", "与 {0} 修改同一处：同一时间只有其中一个能生效。" } },
            { "mods.s.bad", new[] { "This mod has a mistake, and the game can't be built while it is here: remove it. ({0})", "这个模组有错误，有它在就无法构建游戏：请移除它。（{0}）" } },
            { "mods.in.wait", new[] { "Checking the mod...", "正在检查模组..." } },
            { "mods.in.done", new[] { "The mod is installed. It takes effect the next time you start the game.", "模组已安装。下次启动游戏时生效。" } },
            { "mods.in.code", new[] { "The mod is installed. It changes the game's code, so the game has to be built again.", "模组已安装。它修改游戏代码，所以需要重新构建游戏。" } },
            { "mods.in.other", new[] { "The mod is installed, but it was made for another version of the game: it does nothing on this one.", "模组已安装，但它是为其他版本的游戏制作的：在这个版本上不起作用。" } },
            { "mods.in.rep.title", new[] { "Replace this mod?", "替换这个模组？" } },
            { "mods.in.rep.text", new[] { "A mod with this name is already installed. The new one takes its place.", "已安装同名模组。新的会取代它。" } },
            { "mods.in.rep.yes", new[] { "Replace", "替换" } },
            { "mods.in.f.nozip", new[] { "That file isn't a zip that can be read.", "这个文件不是可读取的 zip。" } },
            { "mods.in.f.nomod", new[] { "That zip isn't a mod for GT5\\mods: it has no mod.json. A mod for the game's files and a texture pack each have their own button further down.", "这个 zip 不是 GT5\\mods 的模组：里面没有 mod.json。游戏文件模组和材质包各有自己的按钮，在下方。" } },
            { "mods.in.f.many", new[] { "That zip holds more than one mod. Install them one at a time.", "这个 zip 里有多个模组。请一次安装一个。" } },
            { "mods.in.f.badjson", new[] { "The mod's mod.json can't be read.", "无法读取该模组的 mod.json。" } },
            { "mods.in.f.badname", new[] { "The mod has no usable name (lowercase letters, digits and dashes).", "该模组没有可用的名称（小写字母、数字和连字符）。" } },
            { "mods.in.f.reserved", new[] { "The mod uses a name the port keeps for itself. Its maker has to rename it.", "该模组使用了移植版自用的名称。需要由作者改名。" } },
            { "mods.in.f.empty", new[] { "The mod changes nothing.", "该模组没有任何修改。" } },
            { "mods.in.f.files", new[] { "This mod comes with a files folder, which a zip doesn't carry. Copy the mod's folder into the mods folder by hand (Open the mods folder).",
                                         "该模组带有 files 文件夹，zip 不包含它。请手动把模组文件夹复制到模组文件夹里（点“打开模组文件夹”）。" } },
            { "mods.in.f.mistake", new[] { "The mod has a mistake and wasn't installed: {0}", "该模组有错误，未安装：{0}" } },
            { "mods.in.f.other", new[] { "The mod wasn't installed: {0}", "模组未安装：{0}" } },
            { "mods.share.done", new[] { "Saved {0}. Anyone with this port can install it from their Mods page.", "已保存 {0}。任何使用本移植版的人都可以在模组页面安装它。" } },
            { "mods.share.fail", new[] { "The mod couldn't be saved: {0}", "无法保存模组：{0}" } },
            // The mods' order (GT5\mods\order.txt, top first) and what two mods both change (mod_tool.py status "conflicts").
            { "mods.order.help", new[] { "When two mods change the same thing, the one higher in this list wins. ▲ and ▼ move a mod; the order is used the next time you start the game. For the game's code the name first in the alphabet wins instead.",
                                         "两个模组修改同一项内容时，列表中靠上的那个生效。用 ▲ 和 ▼ 移动模组；新的顺序在下次启动游戏时生效。游戏代码例外：名称按字母顺序靠前的那个生效。" } },
            { "mods.up", new[] { "Move up", "上移" } },
            { "mods.down", new[] { "Move down", "下移" } },
            { "mods.cf.note", new[] { "This mod and {0} both change {1}; {2} wins.", "这个模组和 {0} 都修改了{1}；{2}生效。" } },
            { "mods.cf.this", new[] { "this mod", "这个模组" } },
            { "mods.cf.code", new[] { "For the game's code the name first in the alphabet wins, whatever the order.", "对于游戏代码，无论顺序如何，名称按字母顺序靠前的那个生效。" } },
            { "mods.cf.k.code", new[] { "the game's code", "游戏代码" } },
            { "mods.cf.k.data", new[] { "the game's data", "游戏数据" } },
            { "mods.cf.k.cars", new[] { "car values", "车辆数值" } },
            { "mods.cf.k.events", new[] { "event values", "赛事数值" } },
            { "mods.cf.k.files", new[] { "game files", "游戏文件" } },
            // Find mods: the list of shared mods (mods-index.json in the published repository), downloaded only when asked.
            { "mods.find", new[] { "Find mods...", "查找模组..." } },
            { "mb.title", new[] { "Find mods", "查找模组" } },
            { "mb.intro", new[] { "Mods other players have shared. Nothing is downloaded until you press a button. Get the list downloads the list of mods from {0}. Install downloads that one mod's zip from the address shown under the list, checks that it is the very file the list names, and installs it the way Install a mod (.zip) does.",
                                  "其他玩家分享的模组。只有在你按下按钮时才会下载。“获取列表”从 {0} 下载模组列表。“安装”从列表下方显示的地址下载该模组的 zip，确认它正是列表中指定的文件，然后像“安装模组（.zip）”一样安装它。" } },
            { "mb.get", new[] { "Get the list", "获取列表" } },
            { "mb.wait", new[] { "Getting the list...", "正在获取列表..." } },
            { "mb.none", new[] { "The list has no mods in it yet.", "列表中还没有模组。" } },
            { "mb.fail", new[] { "The list could not be read: {0}", "无法读取列表：{0}" } },
            { "mb.count", new[] { "{0} mod(s) in the list.", "列表中有 {0} 个模组。" } },
            { "mb.col.name", new[] { "Mod", "模组" } },
            { "mb.col.by", new[] { "By", "作者" } },
            { "mb.col.ver", new[] { "Version", "版本" } },
            { "mb.col.what", new[] { "Changes", "修改内容" } },
            { "mb.col.for", new[] { "For", "适用于" } },
            { "mb.fits", new[] { "this copy of the game", "这份游戏" } },
            { "mb.other", new[] { "another version", "其他版本" } },
            { "mb.any", new[] { "any version", "任何版本" } },
            { "mb.from", new[] { "Install downloads {0} KB from {1}.", "“安装”会从 {1} 下载 {0} KB。" } },
            { "mb.install", new[] { "Install", "安装" } },
            { "mb.page", new[] { "Open its page", "打开其页面" } },
            { "mb.dl", new[] { "Downloading from {0}...", "正在从 {0} 下载..." } },
            { "mb.bad", new[] { "The file that arrived is not the one the list names, so it was not installed.", "下载到的文件不是列表中指定的文件，因此未安装。" } },
            { "mb.dlfail", new[] { "The download did not finish: {0}", "下载未完成：{0}" } },
            { "mb.https", new[] { "This mod's address is not an https address, so it is not downloaded.", "这个模组的地址不是 https 地址，因此不会下载。" } },
            // Save backups (scripts\save_backup.py): the whole save as a zip in GT5\save_backups.
            { "mods.saves", new[] { "Save backups", "存档备份" } },
            { "mods.saves.help", new[] { "A backup holds your whole save: progress, garage, replays, ghosts and tracks. One is made by itself before a mod for the game's files goes on or comes off.",
                                         "备份包含你的完整存档：进度、车库、回放、幽灵车和赛道。在安装或移除游戏文件模组之前会自动备份一次。" } },
            { "mods.saves.last", new[] { "Newest backup: {0}.", "最新备份：{0}。" } },
            { "mods.saves.none", new[] { "No backups yet.", "还没有备份。" } },
            { "mods.saves.now", new[] { "Back up the save now", "立即备份存档" } },
            { "mods.saves.restore", new[] { "Restore a backup...", "恢复备份..." } },
            { "mods.saves.folder", new[] { "Open the backups folder", "打开备份文件夹" } },
            { "mods.saves.edit", new[] { "Credits and levels...", "积分与等级..." } },
            { "se.title", new[] { "Credits and levels", "积分与等级" } },
            { "se.intro", new[] { "Change the credits and the A-Spec and B-Spec levels in your save. The whole save is backed up first, so Restore a backup... on the Mods page undoes it. With a higher level the game tells you, level by level, what it opens the next time you go into GT Mode. Close the game first.",
                                  "修改存档中的积分以及 A-Spec、B-Spec 等级。修改前会先备份整个存档，可用模组页面的“恢复备份...”撤销。等级提高后，下次进入 GT 模式时游戏会逐级提示解锁的内容。请先关闭游戏。" } },
            { "se.credits", new[] { "Credits (Cr.)", "积分 (Cr.)" } },
            { "se.aspec", new[] { "A-Spec level", "A-Spec 等级" } },
            { "se.bspec", new[] { "B-Spec level", "B-Spec 等级" } },
            { "se.wait", new[] { "Reading the save...", "正在读取存档..." } },
            { "se.saving", new[] { "Backing up and saving...", "正在备份并保存..." } },
            { "se.bad", new[] { "\"{0}\" has to be a whole number from 0 to {1}.", "“{0}”必须是 0 到 {1} 之间的整数。" } },
            { "se.saved", new[] { "Saved. The save as it was is in {0}.", "已保存。原存档保存在 {0}。" } },
            { "se.same", new[] { "Nothing to change: the save already has those numbers.", "无需更改：存档中已是这些数值。" } },
            { "se.layout", new[] { "This save is laid out in a way the launcher does not know. Nothing was changed.", "此存档的格式启动器无法识别。未作任何更改。" } },
            { "se.fail", new[] { "The save could not be changed: {0}", "无法修改存档：{0}" } },
            // Garage and gifts (scripts\save_edit.py garage / cars / add-car / remove-car / add-paint / remove-gift).
            { "mods.saves.garage", new[] { "Garage and gifts...", "车库与礼物..." } },
            { "ge.title", new[] { "Garage and gifts", "车库与礼物" } },
            { "ge.intro", new[] { "Add a car as a gift, take a car out of the garage, or get more of a paint item you have. A car you add arrives in GT Mode under Gifts as a Special Car Coupon: open it there and the game puts the car in your garage. The whole save is backed up first. Close the game before you change anything.",
                                  "以礼物形式添加车辆、把车辆移出车库，或复制你已有的涂装道具。添加的车辆会以“特别车辆兑换券”的形式出现在 GT 模式的“礼物”中：在那里打开它，游戏就会把车辆放进你的车库。修改前会先备份整个存档。请先关闭游戏再做任何修改。" } },
            { "ge.cars", new[] { "Your garage", "你的车库" } },
            { "ge.gifts", new[] { "Waiting in Gifts", "礼物中待领取" } },
            { "ge.drive", new[] { "(you drive this one)", "（当前驾驶）" } },
            { "ge.add", new[] { "Add a car", "添加车辆" } },
            { "ge.find", new[] { "Find a car:", "查找车辆：" } },
            { "ge.count", new[] { "How many:", "数量：" } },
            { "ge.addbtn", new[] { "Add as a gift", "作为礼物添加" } },
            { "ge.remove", new[] { "Remove from the garage", "移出车库" } },
            { "ge.remove.ask", new[] { "Take car {0} ({1}) out of the garage? It can be put back with Restore a backup.", "把车辆 {0}（{1}）移出车库？可以用“恢复备份”找回。" } },
            { "ge.more", new[] { "One more", "再来一个" } },
            { "ge.giftrm", new[] { "Remove from Gifts", "从礼物中移除" } },
            { "ge.gift.ask", new[] { "Take gift {0} ({1}) out of Gifts?", "把礼物 {0}（{1}）从礼物中移除？" } },
            { "ge.selall", new[] { "Select all", "全选" } },
            { "ge.giftsel", new[] { "{0} selected. Ctrl and Shift work as in Explorer.", "已选 {0} 项。可像资源管理器一样使用 Ctrl 和 Shift。" } },
            { "ge.gifts.ask", new[] { "Take these {0} gifts out of Gifts? {1} of them are car coupons. Restore a backup puts them back.", "把这 {0} 件礼物从礼物中移除？其中 {1} 件是车辆兑换券。可以用“恢复备份”找回。" } },
            { "ge.coupon", new[] { "Car coupon: {0}", "车辆兑换券：{0}" } },
            { "ge.paint", new[] { "Paint item: {0}", "涂装道具：{0}" } },
            { "ge.other", new[] { "Other gift", "其他礼物" } },
            { "ge.addsaved", new[] { "Saved. Open Gifts in GT Mode to get the car. The save as it was is in {0}.", "已保存。在 GT 模式中打开“礼物”即可获得车辆。原存档保存在 {0}。" } },
            { "ge.left", new[] { "The game's second copy of the save was different and was left as it was.", "游戏的第二份存档副本与之不同，已保持原样。" } },
            { "ge.nocars", new[] { "The list of the game's cars couldn't be read. Start GT Mode once with this save, then try again.", "无法读取游戏的车辆列表。请用这个存档进入一次 GT 模式，然后再试。" } },
            { "ge.nolabel", new[] { "Pick a car from the list.", "请从列表中选择一辆车。" } },
            { "ge.inuse", new[] { "That is the car you drive (or lend online). Pick another car in the game first.", "这是你当前驾驶（或在线出借）的车辆。请先在游戏中选择另一辆车。" } },
            { "ge.last", new[] { "That is the last car in the garage.", "这是车库中的最后一辆车。" } },
            { "ge.full", new[] { "Gifts is full.", "礼物已满。" } },
            // Licences (scripts\save_edit.py licences / set-licences).
            { "mods.saves.lic", new[] { "Licences...", "驾照..." } },
            { "mods.saves.drv", new[] { "B-Spec drivers...", "B-Spec 车手..." } },
            { "lc.title", new[] { "Licences", "驾照" } },
            { "lc.intro", new[] { "The medal you have in each licence test. Click a test to change it, or use the list at the end of the row for all ten, then press Save. The whole save is backed up first, so Restore a backup... on the Mods page undoes it. When all ten tests of a licence have a medal, the licence is complete and the game gives its prize cars the next time you go into GT Mode. Close the game first.",
                                  "每项驾照测试中你获得的奖牌。点击某项测试即可更改，或用行末的列表一次设置全部十项，然后按“保存”。修改前会先备份整个存档，可用模组页面的“恢复备份...”撤销。某个驾照的十项测试都有奖牌时，该驾照即完成，下次进入 GT 模式时游戏会发放奖励车辆。请先关闭游戏。" } },
            { "lc.gold", new[] { "Gold", "金" } },
            { "lc.silver", new[] { "Silver", "银" } },
            { "lc.bronze", new[] { "Bronze", "铜" } },
            { "lc.none", new[] { "Not done", "未完成" } },
            { "lc.row", new[] { "Set all ten...", "设置全部十项..." } },
            { "lc.everything", new[] { "All licences:", "全部驾照：" } },
            { "lc.every", new[] { "Set every test...", "设置所有测试..." } },
            { "lc.same", new[] { "Nothing to change: the save already has those medals.", "无需更改：存档中已是这些奖牌。" } },
            { "lc.new", new[] { "This save has no licence tests yet. Open the licences in GT Mode once, then try again.", "此存档还没有驾照测试。请先在 GT 模式中打开一次驾照，然后再试。" } },
            { "dn.title", new[] { "B-Spec drivers", "B-Spec 车手" } },
            { "dn.intro", new[] { "The names of the B-Spec drivers in your team, up to {0} letters each. Change them, then press Save. The whole save is backed up first, so Restore a backup... on the Mods page undoes it. Close the game first.", "您车队中 B-Spec 车手的名字，每个最多 {0} 个字符。修改后按“保存”。会先备份整个存档，因此可以用“模组”页上的“还原备份...”撤销。请先关闭游戏。" } },
            { "dn.none", new[] { "No B-Spec driver is in this save yet. Take one on in GT Mode's B-Spec first.", "此存档中还没有 B-Spec 车手。请先在 GT 模式的 B-Spec 中招募一名。" } },
            { "dn.empty", new[] { "Every driver needs a name.", "每位车手都需要一个名字。" } },
            { "dn.same", new[] { "Nothing to change: the save already has those names.", "无需更改：存档中已是这些名字。" } },
            { "mods.saves.pics", new[] { "Profile pictures...", "个人资料图片..." } },
            { "pp.title", new[] { "Profile pictures", "个人资料图片" } },
            { "pp.intro", new[] { "Your profile pictures from the game. To make one, go to GT Mode > Basic Information > Take Profile Picture in the game and pick any of the nine. Then choose it here and use a picture of your own: it is cut to a square and saved over the game's picture. Leave GT Mode and go back in to see it. The game's picture is kept, so Put the game's back undoes it.",
                                  "游戏中的个人资料图片。制作方法：在游戏中进入 GT 模式 > 基本信息 > 拍摄个人资料图片，任选九张中的一张。然后在这里选中它，换成你自己的图片：图片会被裁成正方形并覆盖游戏的图片。退出 GT 模式再进入即可看到。游戏的原图会保留，“恢复游戏的图片”可撤销。" } },
            { "pp.use", new[] { "Use a picture of mine...", "使用我的图片..." } },
            { "pp.back", new[] { "Put the game's back", "恢复游戏的图片" } },
            { "pp.files", new[] { "Pictures", "图片" } },
            { "pp.yours", new[] { "{0} (yours)", "{0}（你的）" } },
            { "pp.pick", new[] { "Choose a profile picture in the list first.", "请先在列表中选择一张个人资料图片。" } },
            { "pp.none", new[] { "No profile pictures yet. Take one in the game first (GT Mode > Basic Information > Take Profile Picture), then open this again.", "还没有个人资料图片。请先在游戏中拍摄一张（GT 模式 > 基本信息 > 拍摄个人资料图片），然后再打开这里。" } },
            { "pp.nogame", new[] { "The game's data folder isn't there yet: start the game once first.", "游戏的数据文件夹还不存在：请先启动一次游戏。" } },
            { "pp.done", new[] { "Done. Leave GT Mode and go back in to see it.", "完成。退出 GT 模式再进入即可看到。" } },
            { "pp.undone", new[] { "The game's picture is back.", "游戏的图片已恢复。" } },
            { "pp.nokept", new[] { "That one is still the game's own picture.", "这张仍是游戏自己的图片。" } },
            { "pp.fail", new[] { "That didn't work: {0}", "操作失败：{0}" } },
            { "pp.badfile", new[] { "The launcher can't read {0} as a picture.", "启动器无法将 {0} 读取为图片。" } },
            { "save.wait", new[] { "Backing up the save...", "正在备份存档..." } },
            { "save.done", new[] { "The save is backed up: {0}.", "存档已备份：{0}。" } },
            { "save.fail", new[] { "The save couldn't be backed up: {0}", "无法备份存档：{0}" } },
            { "save.nosave", new[] { "There's no save yet. Play the game once first.", "还没有存档。请先玩一次游戏。" } },
            { "save.ask.title", new[] { "Put this backup back?", "恢复这个备份？" } },
            { "save.ask.text", new[] { "Your save becomes what it was when the backup was made. The save as it is now is backed up first, so this can be undone.", "你的存档会变回备份时的状态。当前存档会先被备份，所以可以撤销。" } },
            { "save.ask.yes", new[] { "Restore", "恢复" } },
            { "save.r.wait", new[] { "Restoring the save...", "正在恢复存档..." } },
            { "save.r.done", new[] { "The save is restored. The save as it was is kept as {0}.", "存档已恢复。之前的存档保留为 {0}。" } },
            { "save.r.fail", new[] { "The save wasn't restored: {0}", "存档未恢复：{0}" } },
            { "save.r.notbackup", new[] { "That file isn't a save backup made here.", "这个文件不是这里生成的存档备份。" } },
            { "save.r.other", new[] { "That backup is from another release of the game.", "这个备份来自其他发行版本的游戏。" } },
            { "mods.carstats", new[] { "Car stats...", "车辆参数..." } },
            { "mod.car-stats", new[] { "Car stats", "车辆参数" } },
            { "mod.event-changes", new[] { "Event changes", "赛事修改" } },
            { "mods.events", new[] { "Events...", "赛事..." } },
            { "mods.evpart", new[] { "Changes the game's events (prize money, experience, laps).", "修改游戏的赛事（奖金、经验、圈数）。" } },
            { "ev.title", new[] { "Event changes", "赛事修改" } },
            { "ev.intro", new[] { "Change every event of the game's career at once: A-Spec, B-Spec and the special events. A number sets the value, x2 multiplies it, +1 or -1 adds to it, and an empty box keeps the game's own. Prize money and experience are what each finishing place pays; laps are for races counted in laps. The changes take effect the next time you start the game, and with the tick off on the Mods page every event is as it always was. A single event, or other numbers of an event, can be changed by hand: MODDING.md says how.",
                                  "一次修改游戏生涯中的所有赛事：A-Spec、B-Spec 和特别赛事。填数字是直接设定，x2 是乘以倍数，+1 或 -1 是加减，留空则保持游戏原值。奖金和经验是每个名次获得的数值；圈数只对按圈数计算的比赛有效。更改在下次启动游戏时生效；在模组页面取消勾选后，所有赛事恢复原样。单个赛事或赛事的其他数值可以手动修改，详见 MODDING.md。" } },
            { "ev.prize", new[] { "Prize money", "奖金" } },
            { "ev.exp", new[] { "Experience", "经验" } },
            { "ev.laps", new[] { "Laps", "圈数" } },
            { "ev.saved.none", new[] { "Saved with no changes: every event is the game's own.", "已保存，没有任何修改：所有赛事保持游戏原样。" } },
            { "cs.title", new[] { "Car stats", "车辆参数" } },
            { "cs.intro", new[] { "Change a car's numbers. A number sets the value, x1.5 multiplies it, +20 or -20 adds to it, and an empty box keeps the game's value. Weight is in kg, power in PS (1 PS is 0.986 hp), torque in kgfm, the rev limit in rpm, drag as the Cd figure (for example 0.30), front weight as the share of the weight on the front wheels, and the price in credits. The car * is every car that has no line of its own. The changes take effect the next time you start the game. While this is on, your name ends in -mod in LAN play and online parties.",
                                  "修改车辆的数值。填数字即设为该值，x1.5 表示乘以 1.5，+20 或 -20 表示加减，留空则保持游戏原值。重量单位为 kg，马力为 PS（1 PS 约等于 0.986 hp），扭矩为 kgfm，转速上限为 rpm，风阻填 Cd 值（例如 0.30），前轴配重为前轮承担的重量比例，价格为游戏内的 Cr.。车辆 * 代表所有没有单独一行的车辆。更改在下次启动游戏时生效。开启期间，你在局域网对战和在线派对中的名字会以 -mod 结尾。" } },
            { "cs.car", new[] { "Car", "车辆" } },
            { "cs.nolist", new[] { "The list of cars shows here after you save, start the game and reach a car screen once (GT Mode's cars, or a race), then quit and open this window again. Until then, type a car's label (for example _500_f_68).",
                                   "保存设置、启动游戏并进入一次车辆画面（GT 模式的车辆或一场比赛），然后退出游戏并重新打开此窗口，这里就会显示车辆列表。在此之前，请输入车辆的标签（例如 _500_f_68）。" } },
            { "cs.weight", new[] { "Weight (kg)", "重量 (kg)" } },
            { "cs.power", new[] { "Power (PS)", "马力 (PS)" } },
            { "cs.torque", new[] { "Torque (kgfm)", "扭矩 (kgfm)" } },
            { "cs.revlimit", new[] { "Rev limit (rpm)", "转速上限 (rpm)" } },
            { "cs.drag", new[] { "Drag (Cd)", "风阻 (Cd)" } },
            { "cs.frontw", new[] { "Front weight (%)", "前轴配重 (%)" } },
            { "cs.price", new[] { "Price (Cr.)", "价格 (Cr.)" } },
            { "cs.add", new[] { "Add or change", "添加或修改" } },
            { "cs.remove", new[] { "Remove car", "移除车辆" } },
            { "cs.save", new[] { "Save", "保存" } },
            { "cs.pick", new[] { "Pick a car first.", "请先选择一辆车。" } },
            { "cs.unknown", new[] { "\"{0}\" is not in this game's list of cars.", "“{0}”不在本游戏的车辆列表中。" } },
            { "cs.bad", new[] { "\"{0}\" is not a number, x1.5 or +20.", "“{0}”不是数字、x1.5 或 +20 这样的写法。" } },
            { "cs.empty", new[] { "Fill in at least one box.", "请至少填写一项。" } },
            { "cs.added", new[] { "{0} is in the list. Save to keep it.", "{0} 已加入列表。点保存以保留。" } },
            { "cs.saved", new[] { "Saved. The changes take effect the next time you start the game.", "已保存。更改在下次启动游戏时生效。" } },
            { "cs.saved.none", new[] { "Saved with no cars. Start the game once and the list of cars shows here.", "已保存（没有车辆）。启动一次游戏后，这里会显示车辆列表。" } },
            { "mods.rpcs3", new[] { "Add patches from RPCS3...", "从 RPCS3 添加补丁..." } },
            { "mods.rebuild", new[] { "Build the game again", "重新构建游戏" } },
            { "mods.rpcs3.help", new[] { "RPCS3's community patches for this copy of the game, the ones that can work in this port. The list comes from rpcs3.net when you ask for it.", "RPCS3 社区为这份游戏制作的补丁中，能在本移植版中使用的那些。列表在你请求时从 rpcs3.net 获取。" } },
            { "mods.mm.on", new[] { "Installed: {0}", "已安装：{0}" } },
            { "mods.mm.off", new[] { "Not installed. It brings back unused tracks and adds LAN Battle, among other things, for the game at version 2.11.", "未安装。它为 2.11 版游戏恢复未使用的赛道并加入局域网对战等内容。" } },
            { "mods.mm.open", new[] { "GT5 Master Mod...", "GT5 Master Mod..." } },
            { "mods.file.add", new[] { "Install a mod for the game's files (.zip)...", "安装游戏文件模组（.zip）..." } },
            { "mods.file.remove", new[] { "Remove the installed mod", "移除已安装的模组" } },
            { "mods.file.help", new[] { "Mods for the game's files replace files in the game's update data, one mod at a time. The Master Mod is one of them.", "游戏文件模组会替换游戏更新数据中的文件，一次只能装一个。Master Mod 就是其中之一。" } },
            // The Master Mod's Debug Cam add-on (install_mod.ps1 -Addon), a tick shown only when it can be used.
            { "mods.dcam", new[] { "Debug Cam add-on", "Debug Cam 附加组件" } },
            { "mods.dcam.help", new[] { "Part of the Master Mod, off unless ticked: in Photo Mode during a replay, a free debug camera takes the place of the walking camera. Takes effect the next time you start the game; untick to put the Master Mod's own files back.",
                                        "Master Mod 的一部分，勾选后才会开启：在回放的照片模式中，自由的调试镜头会取代步行镜头。下次启动游戏时生效；取消勾选即可恢复 Master Mod 原本的文件。" } },
            { "dcam.title", new[] { "Turning on the Debug Cam add-on", "正在开启 Debug Cam 附加组件" } },
            { "dcam.rtitle", new[] { "Turning off the Debug Cam add-on", "正在关闭 Debug Cam 附加组件" } },
            { "dcam.on", new[] { "The Debug Cam add-on is on from the next start of the game.", "Debug Cam 附加组件将在下次启动游戏时开启。" } },
            { "dcam.off", new[] { "The Debug Cam add-on is off: the Master Mod's own files are back.", "Debug Cam 附加组件已关闭：Master Mod 原本的文件已恢复。" } },
            { "dcam.fail", new[] { "The Debug Cam add-on wasn't changed. The log says why.", "Debug Cam 附加组件未更改。详情见日志。" } },
            // Course Maker tracks (TracksForm): the game's own saved tracks, exported to a .zip and imported from one.
            { "mods.tracks", new[] { "Course Maker tracks", "赛道编辑器赛道" } },
            { "mods.tracks.open", new[] { "Tracks...", "赛道..." } },
            // GT5 Course Maker (GT5CourseMaker.exe, built next to the launcher from coursemaker\): the track editor.
            { "mods.coursemaker", new[] { "Course Maker...", "赛道编辑器..." } },
            { "mods.coursemaker.none", new[] { "GT5CourseMaker.exe isn't there yet: run Update.bat once.", "还没有 GT5CourseMaker.exe：请运行一次 Update.bat。" } },
            { "mods.tracks.help", new[] { "Tracks made in the game's Course Maker: export one as a .zip to share it, or import one someone sent you.", "在游戏的赛道编辑器中制作的赛道：可以导出为 .zip 分享，也可以导入别人发给你的赛道。" } },
            { "trk.title", new[] { "Course Maker tracks", "赛道编辑器赛道" } },
            { "trk.intro", new[] { "The tracks you made in the game's Course Maker. Export saves one as a .zip to share. Import adds a track from such a .zip as your next free track and puts it in the game's own track list (a copy of that list is kept first).",
                                   "你在游戏赛道编辑器中制作的赛道。“导出”把一条赛道存为 .zip 用于分享。“导入”把这样的 .zip 中的赛道加为你的下一条空位赛道，并把它加入游戏自己的赛道列表（会先保留一份该列表的副本）。" } },
            { "trk.test", new[] { "Import is a test feature. It has been tried in the game: an imported track showed in Arcade > My Tracks and raced (European game, 1.00). Your own tracks stay as they are.",
                                  "导入是测试功能。已在游戏中试过：导入的赛道出现在街机模式 > 我的赛道中，并且可以比赛（欧版游戏 1.00）。你自己的赛道不会受影响。" } },
            { "trk.busy", new[] { "Still working: the window can be closed once this is done.", "仍在处理中：完成后才能关闭此窗口。" } },
            { "trk.none", new[] { "No tracks yet. Tracks you make in the game's Course Maker show here.", "还没有赛道。你在游戏赛道编辑器中制作的赛道会显示在这里。" } },
            { "trk.nodata", new[] { "The game's data folder isn't there yet. Start the game once, then try again.", "游戏的数据文件夹还不存在。请先启动一次游戏，然后再试。" } },
            { "trk.col.track", new[] { "Track", "赛道" } },
            { "trk.col.author", new[] { "Made by", "制作者" } },
            { "trk.col.length", new[] { "Length", "长度" } },
            { "trk.col.corners", new[] { "Corners", "弯道" } },
            { "trk.col.inlist", new[] { "Shown in game", "游戏中显示" } },
            { "trk.listed", new[] { "yes", "是" } },
            { "trk.notlisted", new[] { "no", "否" } },
            { "trk.export", new[] { "Export...", "导出..." } },
            { "trk.import", new[] { "Import (test)...", "导入（测试）..." } },
            { "trk.folder", new[] { "Open the folder", "打开文件夹" } },
            { "trk.pick", new[] { "Pick a track first.", "请先选择一条赛道。" } },
            { "trk.working", new[] { "Working...", "处理中..." } },
            { "trk.exported", new[] { "Saved as {0}.", "已保存为 {0}。" } },
            { "trk.imported", new[] { "Added. Start the game to see it in your track list.", "已加入。启动游戏即可在你的赛道列表中看到它。" } },
            { "trk.noscript", new[] { "This needs the course tracks tool that comes with the install (GT5\\scripts\\course_tracks.py). Update the install, then try again.",
                                      "这需要安装附带的赛道工具（GT5\\scripts\\course_tracks.py）。请更新安装后再试。" } },
            { "trk.game", new[] { "Close the game first: it keeps its list of tracks while it runs.", "请先关闭游戏：游戏运行时会占用赛道列表。" } },
            { "trk.fail", new[] { "That didn't work: {0}", "未成功：{0}" } },
            { "mods.ghosts", new[] { "Ghost laps", "幽灵圈" } },
            { "ghost.share", new[] { "Ghost sharing", "幽灵分享" } },
            { "ghost.share.help", new[] { "Share your Time Trial ghost laps with a short code you can post on Discord, and add other players' ghosts to race against.",
                                          "用一个可以发到 Discord 的短代码分享你的计时赛幽灵圈，也可以加入其他玩家的幽灵来比赛。" } },
            { "ghost.open", new[] { "Ghosts...", "幽灵..." } },
            { "gh.title", new[] { "Ghost laps", "幽灵圈" } },
            { "gh.intro", new[] { "Your one-lap ghosts from Time Trial. Share one to get a 6-letter code for Discord; the code works for 90 days. Sharing sends the lap (course, car, time), the driver name the game shows, when the lap was saved, and the game's title ID and version. Nothing else. To race someone else's ghost, type their code below and add it, then pick Load Ghost Replay in Time Trial on that course.",
                                  "你在计时赛中保存的单圈幽灵。分享一个即可得到一个 6 个字母的代码，发到 Discord；代码 90 天内有效。分享会发送这一圈（赛道、车辆、时间）、游戏中显示的车手名字、这一圈的保存时间，以及游戏的标题 ID 和版本，不会发送其他内容。要和别人的幽灵比赛，在下面输入对方的代码并加入，然后在该赛道的计时赛中选择读取幽灵。" } },
            { "gh.col.course", new[] { "Track", "赛道" } },
            { "gh.col.car", new[] { "Car", "车辆" } },
            { "gh.col.time", new[] { "Lap time", "单圈时间" } },
            { "gh.col.date", new[] { "Saved", "保存时间" } },
            { "gh.none", new[] { "No ghosts yet. In Time Trial, drive a lap, then save it as a ghost from the pause menu. It shows here after that.",
                                 "还没有幽灵。在计时赛中跑一圈，然后在暂停菜单中把它存为幽灵，之后就会显示在这里。" } },
            { "gh.share", new[] { "Share this ghost", "分享这个幽灵" } },
            { "gh.sending", new[] { "Sending...", "正在发送..." } },
            { "gh.copy", new[] { "Copy for Discord", "复制到 Discord" } },
            { "gh.line", new[] { "GT5 ghost lap: {0}. Add it in the GT5 PC launcher (Mods > Ghost laps > Ghosts...) with the code {1}",
                                 "GT5 幽灵圈：{0}。在 GT5 PC 启动器中（模组 > 幽灵圈 > 幽灵...）用代码 {1} 加入" } },
            { "gh.shared", new[] { "Shared. The code works until {0}. Copy it and post it on Discord.", "已分享。代码有效期至 {0}。复制后发到 Discord 即可。" } },
            { "gh.shared.nodate", new[] { "Shared. Copy the code and post it on Discord.", "已分享。复制代码后发到 Discord 即可。" } },
            { "gh.copied", new[] { "Copied. Paste it in Discord.", "已复制。粘贴到 Discord 即可。" } },
            { "gh.add.label", new[] { "Someone's code (6 letters):", "别人的代码（6 个字母）：" } },
            { "gh.add", new[] { "Add the ghost", "加入幽灵" } },
            { "gh.badcode", new[] { "A ghost code is 6 letters, such as KTRWXA.", "幽灵代码是 6 个字母，例如 KTRWXA。" } },
            { "gh.fetching", new[] { "Getting the ghost...", "正在获取幽灵..." } },
            { "gh.added", new[] { "Added. In Time Trial on that course, pick Load Ghost Replay.", "已加入。在该赛道的计时赛中选择读取幽灵。" } },
            { "gh.pick", new[] { "Pick a ghost first.", "请先选择一个幽灵。" } },
            { "gh.game", new[] { "Close the game first: it keeps its list of replays while it runs.", "请先关闭游戏：游戏运行时会占用回放列表。" } },
            { "gh.noscript", new[] { "This needs the ghosts tool that comes with the install (GT5\\scripts\\ghosts.py). Update the install, then try again.",
                                     "这需要安装附带的幽灵工具（GT5\\scripts\\ghosts.py）。请更新安装后再试。" } },
            { "gh.export", new[] { "Save as a file...", "存为文件..." } },
            { "gh.import", new[] { "Add from a file...", "从文件加入..." } },
            { "gh.remove", new[] { "Remove...", "移除..." } },
            { "gh.remove.ask", new[] { "Take the ghost \"{0}\" out of the game? A copy of its lap and of the replay list is kept.",
                                       "要把幽灵“{0}”从游戏中移除吗？会保留这一圈和回放列表的副本。" } },
            { "gh.removed", new[] { "Removed. Time Trial no longer offers it.", "已移除。计时赛中将不再提供它。" } },
            { "mods.tex", new[] { "Texture packs", "纹理包" } },
            { "mods.tex.none", new[] { "No texture packs yet. A pack is a folder of pictures in GT5\\textures\\replace.", "还没有纹理包。纹理包是 GT5\\textures\\replace 中的一个图片文件夹。" } },
            { "mods.tex.add", new[] { "Install a texture pack (.zip)...", "安装纹理包（.zip）..." } },
            { "mods.tex.folder", new[] { "Open the textures folder", "打开纹理文件夹" } },
            { "mods.tex.help", new[] { "Ticked packs are used the next time you start the game. To make your own, tick Save the game's textures: what the game draws is saved in GT5\\textures\\dump, named the way a pack needs.", "勾选的纹理包会在下次启动游戏时使用。要自己制作，请勾选“保存游戏的纹理”：游戏绘制的内容会以纹理包需要的名称保存到 GT5\\textures\\dump。" } },
            { "texdump", new[] { "Save the game's textures", "保存游戏的纹理" } },
            { "mods.rb.title", new[] { "Build the game again?", "重新构建游戏？" } },
            { "mods.rb.text", new[] { "Mods that change the game's code are built into it. This takes about 10 minutes; the launcher closes and opens again when it's done.", "修改游戏代码的模组需要构建进游戏。大约需要 10 分钟；启动器会关闭，完成后再次打开。" } },
            { "mods.rb.yes", new[] { "Build now", "立即构建" } },
            { "mods.rb.later", new[] { "Later", "稍后" } },
            { "mods.rm.title", new[] { "Remove this mod?", "移除此模组？" } },
            { "mods.rm.text", new[] { "Its folder in GT5\\mods is deleted.", "它在 GT5\\mods 中的文件夹将被删除。" } },
            { "mods.rm.done", new[] { "The mod was removed.", "模组已移除。" } },
            { "mods.rm.fail", new[] { "The mod couldn't be removed: {0}", "无法移除模组：{0}" } },
            { "mods.nolist", new[] { "Get RPCS3's list first: Add patches from RPCS3, then Get RPCS3's GT5 patches.", "请先获取 RPCS3 的列表：点击“从 RPCS3 添加补丁”，再点“获取 RPCS3 的 GT5 补丁”。" } },
            { "mods.val.wait", new[] { "Changing the mod...", "正在更改模组..." } },
            { "mods.val.done", new[] { "Done. It takes effect the next time you start the game.", "完成。下次启动游戏时生效。" } },
            { "mods.val.fail", new[] { "The mod couldn't be changed: {0}", "无法更改模组：{0}" } },
            { "tex.title", new[] { "Adding a texture pack", "正在添加纹理包" } },
            { "tex.done", new[] { "The pack is used the next time you start the game.", "纹理包会在下次启动游戏时使用。" } },
            { "tex.notdone", new[] { "The pack wasn't added.", "纹理包未添加。" } },
            { "tex.on", new[] { "The pack is used the next time you start the game.", "纹理包会在下次启动游戏时使用。" } },
            { "tex.off", new[] { "The pack is kept but not used.", "纹理包已保留，但不会使用。" } },
            { "tex.fail", new[] { "The pack couldn't be moved: {0}", "无法移动纹理包：{0}" } },
            { "tex.f.none", new[] { "This zip has no texture files (.dds or .png) in it.", "此 zip 中没有纹理文件（.dds 或 .png）。" } },
            { "tex.f.there", new[] { "A pack with that name is already there. Remove it first.", "已有同名的纹理包。请先移除它。" } },
            { "r3.title", new[] { "Patches from RPCS3", "来自 RPCS3 的补丁" } },
            { "r3.intro", new[] { "RPCS3's community patches for this copy of the game, made by the people named with each. Tick the ones you want and press Apply. Greyed ones can't work in this port (it says why). A patch that changes the game's code needs the game built again.", "RPCS3 社区为这份游戏制作的补丁，作者列在每一项旁边。勾选想要的补丁后点“应用”。灰色的无法在本移植版中使用（会说明原因）。修改游戏代码的补丁需要重新构建游戏。" } },
            { "r3.get", new[] { "Get RPCS3's GT5 patches", "获取 RPCS3 的 GT5 补丁" } },
            { "r3.apply", new[] { "Apply", "应用" } },
            { "r3.none", new[] { "Press Get RPCS3's GT5 patches: it downloads the patch list RPCS3 itself uses (from rpcs3.net) and shows which patches fit your game. Nothing is downloaded until you press it.", "点击“获取 RPCS3 的 GT5 补丁”：会下载 RPCS3 自己使用的补丁列表（来自 rpcs3.net），并显示哪些补丁适合你的游戏。按下之前不会下载任何东西。" } },
            { "r3.getting", new[] { "Getting the list from rpcs3.net...", "正在从 rpcs3.net 获取列表..." } },
            { "r3.reading", new[] { "Reading the list...", "正在读取列表..." } },
            { "r3.applying", new[] { "Applying...", "正在应用..." } },
            { "r3.listed", new[] { "{0} patches for this copy, {1} can be used. List from {2}.", "这份游戏有 {0} 个补丁，其中 {1} 个可用。列表日期 {2}。" } },
            { "r3.empty", new[] { "RPCS3's list has no patches for this copy of the game.", "RPCS3 的列表中没有适用于这份游戏的补丁。" } },
            { "r3.fail", new[] { "That didn't work: {0}", "未成功：{0}" } },
            { "r3.no", new[] { "Can't be used: {0}.", "无法使用：{0}。" } },
            { "r3.kcode", new[] { "Changes code (build again)", "修改代码（需重新构建）" } },
            { "r3.kdata", new[] { "Changes data", "修改数据" } },
            { "uw.mtitle", new[] { "Building the game with your mods", "正在用你的模组构建游戏" } },
            { "uw.mdone", new[] { "Built with your mods", "已用你的模组构建" } },
            // Mods the port ships have a few words here by their folder name ("mod.<name>", GT5\mods\<name>) in place of
            // mod.json's text; another mod shows its own name only. (half-rate is Frame rate's 30 now: no tick of its own.)
            { "sound", new[] { "Sound", "声音" } },
            { "volume", new[] { "Volume", "音量" } },
            { "bgmute", new[] { "Mute when in the background", "在后台时静音" } },
            // Speakers (PS3_AUDIO_CHANNELS): the same words as the game's Sound page (gt5_settings_table.h).
            { "speakers", new[] { "Speakers", "扬声器" } },
            { "speakers.help", new[] { "Stereo suits headphones and two speakers. 5.1 and 7.1 give the game's surround sound to a surround system set up in Windows; with fewer speakers it is mixed down.", "立体声适合耳机和两个扬声器。5.1 和 7.1 会把游戏的环绕声送到在 Windows 中设置好的环绕声系统；扬声器较少时会自动缩混。" } },
            { "speakers.stereo", new[] { "Stereo", "立体声" } },
            { "mymusic", new[] { "Play my own music in the game", "在游戏中播放我自己的音乐" } },
            { "mymusic.help", new[] { "Where the game offers music from the PS3's music library (its options call it your own or personal music), it gets the files in the music folder, in name order: MP3, M4A, FLAC, OGG, Opus, WAV, WMA and others. README: Your own music.", "游戏中提供 PS3 音乐库音乐的地方（游戏选项里称为自选或个人音乐）将播放音乐文件夹中的文件，按名称排序：MP3、M4A、FLAC、OGG、Opus、WAV、WMA 等。README：Your own music。" } },
            { "musicdir", new[] { "Music folder", "音乐文件夹" } },
            { "musicdir.help", new[] { "Empty: the folder named music beside the game. Folders inside it are played too.", "留空：游戏旁名为 music 的文件夹。其中的子文件夹也会播放。" } },
            { "musicmenu", new[] { "Menu music folder", "菜单音乐文件夹" } },
            { "musicrace", new[] { "Race music folder", "比赛音乐文件夹" } },
            { "musicslide", new[] { "Slideshow music folder", "幻灯片音乐文件夹" } },
            { "musicpre", new[] { "Music before a race", "赛前音乐" } },
            { "musicpost", new[] { "Music after a race", "赛后音乐" } },
            { "musicfinish", new[] { "Music when a race is finished", "比赛结束时的音乐" } },
            { "musicfinishline", new[] { "Finish music at the line", "终点线播放终点音乐" } },
            { "musicfinishline.help", new[] { "Starts your finish music as your car crosses the finish line, instead of at the results screen. Off (default): it starts at the results screen.", "你的车越过终点线时就开始播放终点音乐，而不是等到结果画面。关闭（默认）：在结果画面开始。" } },
            { "musicsit.help", new[] { "Empty: the music folder above. Plays where the game's own options use your own music for this. Europe 1.00 and 2.11.", "留空：上面的音乐文件夹。仅在游戏自身选项中此项使用你自己的音乐时播放。欧版 1.00 和 2.11。" } },
            { "musicquick.help", new[] { "The screens just before or after a race, where the game plays its menu music. Empty: the menu music folder. Needs your own music for menus in the game's options. Europe 1.00 and 2.11.", "比赛前后的画面，游戏在此播放菜单音乐。留空：菜单音乐文件夹。需要在游戏选项中将菜单音乐设为你自己的音乐。欧版 1.00 和 2.11。" } },
            { "musicfinish.help", new[] { "Once your car has crossed the finish line the race music fades out and this folder plays. Empty: the race music plays on. Needs your own music for races in the game's options. Europe 1.00 and 2.11.", "你的车冲过终点线后，比赛音乐淡出并播放此文件夹。留空：比赛音乐继续播放。需要在游戏选项中将比赛音乐设为你自己的音乐。欧版 1.00 和 2.11。" } },
            { "musicdealer", new[] { "New car dealership music", "新车经销商音乐" } },
            { "musicused", new[] { "Used car dealership music", "二手车经销商音乐" } },
            { "musicgtauto", new[] { "GT Auto music", "GT Auto 音乐" } },
            { "musictuning", new[] { "Tuning shop music", "改装店音乐" } },
            { "musicreward", new[] { "Car reward screen music", "获得车辆画面的音乐" } },
            { "musicdealerkeep", new[] { "Keep the music playing at the new car dealerships", "在新车经销商处继续播放当前音乐" } },
            { "musicusedkeep", new[] { "Keep the music playing at the used car dealership", "在二手车经销商处继续播放当前音乐" } },
            { "musicgtautokeep", new[] { "Keep the music playing at GT Auto", "在 GT Auto 继续播放当前音乐" } },
            { "musictuningkeep", new[] { "Keep the music playing at the tuning shop", "在改装店继续播放当前音乐" } },
            { "musicrewardkeep", new[] { "Keep the music playing on the car reward screen", "在获得车辆画面继续播放当前音乐" } },
            { "musicshop.help", new[] { "Your own music for this GT Mode screen instead of the game's. The car reward screen comes after buying a car or opening a car ticket. Empty: the game's own music there, as before. A folder with no music in it: the menu music folder. Needs your own music for menus in the game's options. Europe 1.00 and 2.11.", "在这个 GT 模式画面播放你自己的音乐，代替游戏的音乐。获得车辆画面出现在买车或打开车辆兑换券之后。留空：和以前一样播放游戏自己的音乐。文件夹里没有音乐：使用菜单音乐文件夹。需要在游戏选项中把菜单设为你自己的音乐。欧版 1.00 和 2.11。" } },
            { "musickeep.help", new[] { "The menu music that is playing goes on here instead of this screen's own music, and goes on after it. Wins over the folder above. At GT Auto, and on the car reward screen when you come from the GT Mode menu, it plays on while the game loads that screen; if the load takes longer than usual it can still fade out and come back. Needs your own music for menus in the game's options. Europe 1.00 and 2.11.", "正在播放的菜单音乐在这里继续播放，代替这个画面自己的音乐，离开后也继续。优先于上面的文件夹。在 GT Auto，以及从 GT 模式菜单进入获得车辆画面时，游戏加载该画面期间音乐继续播放；如果加载比平时久，音乐仍可能淡出后再恢复。需要在游戏选项中把菜单设为你自己的音乐。欧版 1.00 和 2.11。" } },
            { "mshuffle", new[] { "Shuffle the music", "随机播放音乐" } },
            { "musicopen", new[] { "Open the music folder", "打开音乐文件夹" } },
            { "photodir", new[] { "Photos folder", "照片文件夹" } },
            { "photodir.help", new[] { "Photo Mode's export saves a file here. Empty: the folder named photos beside the game.", "照片模式的导出会在此保存文件。留空：游戏旁名为 photos 的文件夹。" } },
            { "launcher", new[] { "Launcher", "启动器" } },
            { "ui", new[] { "Launcher language", "启动器语言" } },
            { "hide", new[] { "Minimize the launcher while playing", "游戏时最小化启动器" } },
            { "autocheck", new[] { "Check for updates when the launcher opens", "打开启动器时检查更新" } },
            // Updates
            { "upd.installed", new[] { "Installed", "已安装" } },
            { "upd.latest", new[] { "Newest release", "最新版本" } },
            { "upd.check", new[] { "Check now", "立即检查" } },
            { "upd.now", new[] { "Update now", "立即更新" } },
            { "upd.checking", new[] { "Checking...", "正在检查..." } },
            { "upd.uptodate", new[] { "You're up to date.", "已是最新版本。" } },
            { "upd.available", new[] { "Update available: {0}", "有可用更新：{0}" } },
            { "upd.failed", new[] { "Couldn't check for updates.", "无法检查更新。" } },
            { "upd.notes", new[] { "What's new", "更新内容" } },
            { "upd.running", new[] { "The game is running: close it before updating.", "游戏正在运行：请先关闭游戏再更新。" } },
            { "upd.nogit", new[] { "Updating needs an install made by the installer.", "需要由安装程序创建的安装才能更新。" } },
            // Update channels (channels.json, .gt5\channel.txt) and going back to the version before.
            { "upd.chan", new[] { "Updates", "更新渠道" } },
            { "upd.chan.test", new[] { "Newest: every release as it comes out", "最新：每个版本一发布就更新" } },
            { "upd.chan.weekly", new[] { "Weekly: a release players have tried for a few days", "每周：玩家已试用几天的版本" } },
            { "upd.chan.stable", new[] { "Stable: the release tried longest", "稳定：试用最久的版本" } },
            { "upd.chan.help", new[] { "Which release Update now gives. Newest gets every release on the day it comes out; Weekly and Stable wait until players have tried it for a while.",
                                       "“立即更新”会给你哪个版本。“最新”在每个版本发布当天就更新；“每周”和“稳定”会等玩家试用一段时间后再更新。" } },
            { "upd.chan.line", new[] { "Stable: {0}   Weekly: {1}   Newest: {2}", "稳定：{0}   每周：{1}   最新：{2}" } },
            { "upd.chanrel", new[] { "Release for your channel", "你的更新渠道的版本" } },
            { "upd.pulled", new[] { "{0} was taken back: Update now goes to {1}.", "{0} 已被撤回：“立即更新”会转到 {1}。" } },
            { "upd.chan.notsaved", new[] { "The choice couldn't be saved (is the install folder read-only?).", "无法保存此选择（安装文件夹是否为只读？）。" } },
            { "upd.chan.ask", new[] { "Go to {0} now?", "现在转到 {0}？" } },
            { "upd.chan.ask.text", new[] { "That channel is on {0}, older than {1} on this PC. Go there now (saves and settings stay), or keep {1} until the channel moves past it.",
                                           "该渠道目前是 {0}，比这台电脑上的 {1} 旧。可以现在转过去（存档和设置都会保留），或保留 {1} 直到该渠道超过它。" } },
            { "upd.chan.ask.yes", new[] { "Go now", "现在转到" } },
            { "upd.chan.ask.no", new[] { "Keep this version", "保留此版本" } },
            { "upd.goback", new[] { "Back to {0}", "回到 {0}" } },
            { "upd.goback.line", new[] { "The version you had before. Its build is kept on this PC, so going back takes a few seconds.", "你之前的版本。它的构建保留在这台电脑上，回去只需几秒。" } },
            { "upd.goback.slow", new[] { "The version you had before. It is built again for this PC, which takes as long as an update.", "你之前的版本。需要为这台电脑重新构建，耗时与一次更新相同。" } },
            { "upd.goback.ask", new[] { "Go back to {0}?", "回到 {0}？" } },
            { "upd.goback.ask.text", new[] { "The game and the launcher go back to {0} in a few seconds. Saves and settings stay, and Update now brings the newer version back at any time.",
                                             "游戏和启动器会在几秒内回到 {0}。存档和设置都会保留，随时可用“立即更新”回到较新的版本。" } },
            { "upd.goback.ask.slow", new[] { "{0} is built again for this PC, which takes as long as an update. Saves and settings stay, and Update now brings the newer version back at any time.",
                                             "{0} 需要为这台电脑重新构建，耗时与一次更新相同。存档和设置都会保留，随时可用“立即更新”回到较新的版本。" } },
            { "upd.goback.yes", new[] { "Go back", "回去" } },
            // Test builds next to Update now: what is being tried before the next release, with its own notes.
            { "upd.test.try", new[] { "Try test build {0}", "试用测试版 {0}" } },
            { "upd.test.update", new[] { "Update to test build {0}", "更新到测试版 {0}" } },
            { "upd.test.none", new[] { "No test build now", "目前没有测试版" } },
            { "upd.test.on", new[] { "On the test build", "正在使用测试版" } },
            { "upd.back", new[] { "Back to the release", "回到正式版" } },
            { "upd.test.line", new[] { "Test build {0} ({1}): changes still being tried before the next release. Its notes are below. Update now goes back to the release at any time.",
                                       "测试版 {0}（{1}）：下一个正式版之前仍在试用的改动。说明见下方。随时可用“立即更新”回到正式版。" } },
            { "upd.test.line.none", new[] { "Test builds: none newer than the release right now. New ones are posted in #gt5-test-builds on the Discord.",
                                            "测试版：目前没有比正式版更新的测试版。新的测试版会发布在 Discord 的 #gt5-test-builds。" } },
            { "upd.test.line.on", new[] { "You're on test build {0}. Back to the release (or Update now) returns to the release; saves and settings stay.",
                                          "你正在使用测试版 {0}。“回到正式版”（或“立即更新”）会回到正式版；存档和设置都会保留。" } },
            { "upd.notes.release", new[] { "Release {0}", "正式版 {0}" } },
            { "upd.notes.test", new[] { "Test build {0}", "测试版 {0}" } },
            { "upd.updated", new[] { "Updated to {0}.", "已更新到 {0}。" } },
            { "upd.whatchanged", new[] { "What changed", "有哪些改动" } },
            { "upd.tester", new[] { "What needs a tester", "需要有人试的内容" } },
            { "upd.tester.intro", new[] { "Not tried here yet. If your PC can try one of these, a short note on GitHub or Discord helps.",
                                          "这些还没有在这里试过。如果你的电脑能试其中一项，在 GitHub 或 Discord 留个简短的说明会很有帮助。" } },
            { "upd.test.ask", new[] { "Try test build {0}?", "试用测试版 {0}？" } },
            { "upd.test.ask.text", new[] { "A test build has changes still being tried out, so something may be wrong that the release gets right. Saves and settings stay, and Update now goes back to the release at any time.",
                                           "测试版包含仍在试用的改动，可能有正式版里没有的问题。存档和设置都会保留，随时可用“立即更新”回到正式版。" } },
            { "upd.test.ask.yes", new[] { "Try it", "试用" } },
            { "devtest", new[] { "test build", "测试版" } },
            // The update window
            { "uw.title", new[] { "Updating Gran Turismo 5", "正在更新 Gran Turismo 5" } },
            { "uw.start", new[] { "Starting the update", "正在开始更新" } },
            { "uw.fetch", new[] { "Getting the new version", "正在获取新版本" } },
            { "uw.prep", new[] { "Getting the build ready", "正在准备构建" } },
            { "uw.relift", new[] { "Translating the game's code again (about 10 minutes)", "正在重新转换游戏代码（约 10 分钟）" } },
            { "uw.relift2", new[] { "Translating the game's code again", "正在重新转换游戏代码" } },
            // How long this update takes on this PC (GT5\scripts\update_estimate.py: its "GT5_ESTIMATE" line)
            { "uw.eta", new[] { "About {0} minutes on this PC", "在这台电脑上大约需要 {0} 分钟" } },
            { "uw.eta1", new[] { "About a minute on this PC", "在这台电脑上大约需要 1 分钟" } },
            // What the build is working on, from the step ninja names
            { "uw.b.main", new[] { "The game's main code", "游戏的主要代码" } },
            { "uw.b.spu", new[] { "The game's co-processor code", "游戏的协处理器代码" } },
            { "uw.b.rt", new[] { "The PS3 system layer", "PS3 系统层" } },
            { "uw.b.pc", new[] { "The PC parts", "PC 部分" } },
            { "uw.b.link", new[] { "Putting the game together", "正在组合游戏" } },
            { "uw.build", new[] { "Building the game", "正在构建游戏" } },
            { "uw.files", new[] { "{0:N0} of {1:N0} steps", "第 {0:N0} / {1:N0} 步" } },
            { "uw.finish", new[] { "Finishing", "正在完成" } },
            { "uw.addon", new[] { "Adding {0}", "正在添加 {0}" } },
            { "uw.shaders", new[] { "Preparing shaders", "正在准备着色器" } },
            { "uw.shcount", new[] { "{0:N0} of {1:N0}", "{0:N0} / {1:N0}" } },
            { "prep.status", new[] { "Preparing shaders {0:N0} of {1:N0}", "正在准备着色器 {0:N0} / {1:N0}" } },
            { "prep.now", new[] { "PLAY NOW", "立即开始" } },
            { "uw.done", new[] { "Updated to {0}", "已更新到 {0}" } },
            { "uw.donegen", new[] { "Update finished", "更新完成" } },
            { "uw.uptodate", new[] { "Already up to date", "已是最新版本" } },
            { "uw.back", new[] { "Putting back the build kept on this PC", "正在恢复保留在这台电脑上的构建" } },
            { "uw.backdone", new[] { "Now on {0}", "现在是 {0}" } },
            { "uw.opening", new[] { "Opening the launcher...", "正在打开启动器..." } },
            { "uw.failed", new[] { "The update stopped", "更新已中止" } },
            { "uw.f.game", new[] { "Close the game, then update again.", "请关闭游戏后再次更新。" } },
            { "uw.f.net", new[] { "Couldn't connect. Check the internet connection and try again.", "无法连接。请检查网络连接后重试。" } },
            { "uw.f.other", new[] { "It stopped before the end. Run Update now again to carry on.", "更新在完成前中断。再次点击“立即更新”即可继续。" } },
            { "uw.log", new[] { "The full text is under Details.", "完整内容见“详细信息”。" } },
            { "uw.details", new[] { "Details", "详细信息" } },
            { "uw.hide", new[] { "Hide details", "隐藏详细信息" } },
            { "uw.open", new[] { "Open the launcher", "打开启动器" } },
            { "uw.close", new[] { "Close", "关闭" } },
            { "uw.stop", new[] { "Stop the update?\n\nRun Update now again later to finish it.", "要停止更新吗？\n\n之后再次点击“立即更新”即可完成。" } },
            // Help
            { "help.logs", new[] { "Open the logs folder", "打开日志文件夹" } },
            { "help.save", new[] { "Save logs for a report", "保存日志用于报告" } },
            { "help.saved", new[] { "Saved to your desktop: {0}. Attach them to your report.", "已保存到桌面：{0}。请附加到报告中。" } },
            { "help.nologs", new[] { "No logs yet: start the game once first.", "还没有日志：请先启动一次游戏。" } },
            { "help.report", new[] { "Report a problem", "报告问题" } },
            { "help.shaders", new[] { "Clear the shader cache", "清除着色器缓存" } },
            { "help.pkg", new[] { "Install a game update or DLC (.pkg)", "安装游戏更新或 DLC（.pkg）" } },
            { "pkg.title", new[] { "Installing game updates and DLC", "正在安装游戏更新和 DLC" } },
            { "pkg.done", new[] { "Installed.", "已安装。" } },
            { "pkg.next", new[] { "Installed. The game is now built for this update (about 20 minutes).", "已安装。现在为这个更新构建游戏（约 20 分钟）。" } },
            { "pkg.next.manual", new[] { "Installed. To play the update, run setup.bat in the install folder once (about an hour).", "已安装。要玩这个更新，请在安装文件夹中运行一次 setup.bat（约一小时）。" } },
            { "pkg.build.title", new[] { "Building the game for the update", "正在为更新构建游戏" } },
            { "pkg.build.done", new[] { "The game is built for the update. Press Play.", "游戏已为更新构建完成。请按“开始游戏”。" } },
            { "pkg.build.notdone", new[] { "Building for the update didn't finish. Run setup.bat in the install folder to carry on.", "为更新构建未完成。请在安装文件夹中运行 setup.bat 继续。" } },
            { "pkg.dlc", new[] { "Installed. Each DLC also needs its licence key (README, DLC).", "已安装。每个 DLC 还需要对应的许可密钥（见 README 的 DLC 部分）。" } },
            { "pkg.notdone", new[] { "The packages weren't all installed.", "部分安装包未能安装。" } },
            { "pkg.nounpack", new[] { "This install is missing a part it needs to unpack packages. Press Update now on the Updates page, then try again.", "此安装缺少解包所需的组件。请先在“更新”页点击“立即更新”，然后重试。" } },
            { "pkg.notpkg", new[] { "Those files aren't PS3 game packages.", "这些文件不是 PS3 游戏包。" } },
            { "pkg.some", new[] { "Some packages weren't installed. The log says which.", "部分安装包未能安装。详情见日志。" } },
            { "pkg.order", new[] { "Updates install only in order, and some before these are missing (Details says which). Pick every update from 1.05 on, or use Help > Game version and DLC, which downloads them for you.", "更新只能按顺序安装，前面缺少一些更新（详情中列出）。请选择从 1.05 起的所有更新，或使用“帮助 > 游戏版本和 DLC”，它会为你下载。" } },
            // The game's version (1.00 or an official update up to 2.17) and DLC: game_version.ps1, VersionForm
            { "help.version", new[] { "Game version and DLC", "游戏版本和 DLC" } },
            { "ver.title", new[] { "Changing the game version", "正在更改游戏版本" } },
            { "ver.heading", new[] { "Game version", "游戏版本" } },
            { "ver.yours", new[] { "Your game: {0} ({1}), version {2}", "你的游戏：{0}（{1}），版本 {2}" } },
            { "ver.unknown", new[] { "The game's version couldn't be read (is the game installed?).", "无法读取游戏版本（游戏是否已安装？）。" } },
            { "ver.yours.upd", new[] { "Your game: {0} ({1}), with a game update whose version can't be read", "你的游戏：{0}（{1}），已装游戏更新，但无法读取其版本" } },
            { "ver.to", new[] { "Change to", "更改为" } },
            { "ver.disc", new[] { "{0} (the disc)", "{0}（光盘版）" } },
            { "ver.mm", new[] { "{0} (the one the Master Mod needs)", "{0}（Master Mod 需要的版本）" } },
            { "ver.newest", new[] { "{0} (the newest)", "{0}（最新）" } },
            { "ver.same", new[] { "This is the version installed now.", "这是当前安装的版本。" } },
            { "ver.modon", new[] { "A game mod is installed: remove it first (Help > GT5 Master Mod > Remove it), then change the version.", "已安装游戏模组：请先移除（帮助 > GT5 Master Mod > 移除），再更改版本。" } },
            { "ver.to100", new[] { "The updates' data is removed and the game is built again for the disc's version (about 20 minutes).", "将移除更新数据，并为光盘版重新构建游戏（约 20 分钟）。" } },
            { "ver.dl", new[] { "Downloads {0} MB of official updates from Sony and installs them, then builds the game for that version (about 20 minutes once they're downloaded).", "从 Sony 下载 {0} MB 官方更新并安装，然后为该版本构建游戏（下载完成后约 20 分钟）。" } },
            { "ver.dl0", new[] { "The updates it needs are already downloaded: installs them, then builds the game for that version (about 20 minutes).", "所需更新已下载：安装后为该版本构建游戏（约 20 分钟）。" } },
            { "ver.back", new[] { "Going back installs the updates from 1.05 on again.", "回退会从 1.05 起重新安装更新。" } },
            { "ver.note", new[] { "Updates come straight from Sony's servers, the same ones a PS3 gets, and each is checked against Sony's list before it's used. Your saves aren't touched.", "更新直接来自 Sony 的服务器（与 PS3 获取的相同），使用前会按 Sony 的列表逐一校验。你的存档不会被改动。" } },
            { "ver.dlc.head", new[] { "DLC", "DLC" } },
            { "ver.dlc.text", new[] { "DLC is bought content, so it can't be downloaded here: install the packages you have. Each also needs its licence key (README, DLC).", "DLC 是付费内容，无法在这里下载：请安装你已有的安装包。每个 DLC 还需要对应的许可密钥（见 README 的 DLC 部分）。" } },
            { "ver.dlc.btn", new[] { "Install DLC (.pkg)...", "安装 DLC（.pkg）..." } },
            { "ver.change", new[] { "Change", "更改" } },
            { "ver.done", new[] { "The game is at the version you chose.", "游戏已是你选择的版本。" } },
            { "ver.notdone", new[] { "The version wasn't changed; the game is as it was. The log says why.", "版本未更改，游戏保持原样。详情见日志。" } },
            { "ver.space", new[] { "There isn't enough free disk space for the updates (the log says how much is needed).", "磁盘空间不足，无法下载更新（日志中写明需要多少）。" } },
            { "ver.net", new[] { "Downloading from Sony didn't work. Try again later: what's downloaded is kept.", "从 Sony 下载失败。请稍后再试：已下载的部分会保留。" } },
            // What this game version has (VersionForm's button, FeaturesForm): GT5\logs\features.txt from gt5_features.cpp
            { "feat.btn", new[] { "What this version has...", "此版本有哪些功能..." } },
            { "feat.head", new[] { "What this game version has", "此游戏版本有哪些功能" } },
            { "feat.from", new[] { "Checked by the game at its last start ({0}).", "由游戏在上次启动时检查（{0}）。" } },
            { "feat.game", new[] { "Your game: {0} ({1})", "你的游戏：{0}（{1}）" } },
            { "feat.works", new[] { "works", "可用" } },
            { "feat.not", new[] { "not on this version", "此版本没有" } },
            { "feat.none", new[] { "The game makes this list each time it starts: start it once, then look here again.", "游戏每次启动时都会生成此列表：先启动一次游戏，再来这里查看。" } },
            { "feat.old", new[] { "The game has been built again since then: start it once to bring this list up to date.", "此后游戏已重新构建：启动一次游戏即可更新此列表。" } },
            { "feat.note", new[] { "A setting for something this version doesn't have is kept, but does nothing there.", "此版本没有的功能，其设置会保留，但在此版本中不起作用。" } },
            { "feat.ultrawide", new[] { "Ultrawide (wider than 16:9)", "超宽屏（比 16:9 更宽）" } },
            { "feat.cockpit", new[] { "Cockpit view: field of view, seat, horizon, head", "车内视角：视野、座椅、水平、头部" } },
            { "feat.freecam", new[] { "Free camera", "自由视角" } },
            { "feat.hud", new[] { "Pedals and time difference on screen", "屏幕上的踏板和时间差" } },
            { "feat.modfiles", new[] { "Mods for the game's files and events", "游戏文件和赛事的模组" } },
            { "feat.fixarrays", new[] { "Fix: the game's script arrays", "修复：游戏脚本数组" } },
            { "feat.fixerrors", new[] { "Fix: script errors (Time Trial)", "修复：脚本错误（计时赛）" } },
            { "feat.fixonemake", new[] { "Fix: one-make races", "修复：单一车型赛" } },
            // A game mod that comes as a zip of PDIPFS files (the GT5 Master Mod): install_mod.ps1
            { "help.mod", new[] { "Install a game mod (.zip)", "安装游戏模组（.zip）" } },
            { "help.modremove", new[] { "Remove the game mod", "移除游戏模组" } },
            { "mod.title", new[] { "Installing the game mod", "正在安装游戏模组" } },
            { "mod.rtitle", new[] { "Removing the game mod", "正在移除游戏模组" } },
            { "mod.done", new[] { "Installed. The first start after this can take a while.", "已安装。之后的第一次启动可能需要一些时间。" } },
            { "mod.notdone", new[] { "The mod wasn't installed. Nothing was changed.", "模组未安装。没有任何更改。" } },
            { "mod.removed", new[] { "Removed. The game's own files are back.", "已移除。游戏原本的文件已恢复。" } },
            { "mod.notremoved", new[] { "The mod wasn't removed.", "模组未能移除。" } },
            { "mod.nofit", new[] { "This mod doesn't fit the game installed here. The Master Mod needs game update 2.11 exactly, and the zip made for your game's region.", "这个模组与这里安装的游戏不匹配。Master Mod 需要游戏更新 2.11（不能更高或更低），并且要用对应你游戏地区的 zip。" } },
            { "mod.noupdate", new[] { "Install the game update the mod needs first (the button above).", "请先安装模组所需的游戏更新（上面的按钮）。" } },
            { "mod.notmod", new[] { "That zip isn't a mod this can install.", "这个 zip 不是可以安装的模组。" } },
            { "mod.ask.remove", new[] { "Remove the game mod?", "移除游戏模组？" } },
            { "mod.ask.remove.text", new[] { "The game's own files come back. A save made with the mod may not load without it.", "游戏原本的文件会恢复。用模组存的存档在没有模组时可能无法读取。" } },
            // The GT5 Master Mod in one window (MasterModForm): master_mod.ps1 finds the newest version on the mod's own site,
            // downloads the zip for the game's ID and installs it; the game is taken to 2.11 first when it isn't there.
            { "help.mm", new[] { "GT5 Master Mod", "GT5 Master Mod" } },
            { "mm.about", new[] { "Nenkai's and ddm's mod for update 2.11: restored debug features and PS2 tracks, new dealerships, Arcade's Master difficulty, custom events and more. It comes straight from the mod's own site, gt5mm.gt-mod.site.", "Nenkai 和 ddm 为 2.11 更新制作的模组：恢复调试功能和 PS2 赛道、新的车行、街机模式 Master 难度、自定义赛事等。直接从模组官网 gt5mm.gt-mod.site 下载。" } },
            { "mm.installed", new[] { "Installed: Master Mod {0}", "已安装：Master Mod {0}" } },
            { "mm.installed.other", new[] { "Installed: {0}", "已安装：{0}" } },
            { "mm.none", new[] { "Not installed", "未安装" } },
            { "mm.newest", new[] { "Newest on the mod's site: {0}", "模组官网上的最新版本：{0}" } },
            { "mm.offline", new[] { "The mod's site couldn't be reached just now.", "暂时无法连接模组官网。" } },
            { "mm.do.ver", new[] { "Takes the game to update 2.11 first (the version the mod needs; downloads {0} MB from Sony), then downloads the Master Mod for your release (about 400 MB) and installs it, then builds the game for 2.11 (about 20 minutes).", "先把游戏更新到 2.11（模组需要的版本；从 Sony 下载 {0} MB），再下载适合你版本的 Master Mod（约 400 MB）并安装，然后为 2.11 构建游戏（约 20 分钟）。" } },
            { "mm.do.ver0", new[] { "Takes the game to update 2.11 first (the version the mod needs; its updates are already downloaded), then downloads the Master Mod for your release (about 400 MB) and installs it, then builds the game for 2.11 (about 20 minutes).", "先把游戏更新到 2.11（模组需要的版本；所需更新已下载），再下载适合你版本的 Master Mod（约 400 MB）并安装，然后为 2.11 构建游戏（约 20 分钟）。" } },
            { "mm.do.new", new[] { "Downloads the Master Mod {0} made for your release (about 400 MB) and installs it. A copy you put in by hand is replaced; your saves stay. The first start afterwards takes longer.", "下载适合你版本的 Master Mod {0}（约 400 MB）并安装。你手动复制的版本会被替换；你的存档不变。之后的第一次启动会比较慢。" } },
            { "mm.do.upd", new[] { "Downloads the Master Mod {0} and puts it in place of the one installed. Your saves stay.", "下载 Master Mod {0} 并替换已安装的版本。你的存档不变。" } },
            { "mm.do.same", new[] { "You have the newest version.", "你已经是最新版本。" } },
            { "mm.do.offline", new[] { "Try again later. A zip you downloaded yourself from the mod's site installs with From a zip.", "请稍后再试。你自己从模组官网下载的 zip 可以用“从 zip 安装”安装。" } },
            { "mm.save", new[] { "A save made with the mod may not load without it: keep a copy of your save from before (the GT5\\gamedata folder).", "用模组存的存档在没有模组时可能无法读取：请先备份存档（GT5\\gamedata 文件夹）。" } },
            { "mm.btn.install", new[] { "Install it", "安装" } },
            { "mm.btn.update", new[] { "Update to {0}", "更新到 {0}" } },
            { "mm.btn.same", new[] { "Installed", "已安装" } },
            { "mm.btn.remove", new[] { "Remove it", "移除" } },
            { "mm.btn.zip", new[] { "From a zip...", "从 zip 安装..." } },
            { "mm.title", new[] { "Installing the Master Mod", "正在安装 Master Mod" } },
            { "mm.done", new[] { "Installed. The first start after this can take a while.", "已安装。之后的第一次启动可能需要一些时间。" } },
            { "mm.notdone", new[] { "The Master Mod wasn't installed. The log says why.", "Master Mod 未安装。详情见日志。" } },
            { "mm.net", new[] { "The mod's site couldn't be reached. Try again later: what's downloaded is kept.", "无法连接模组官网。请稍后再试：已下载的部分会保留。" } },
            { "mm.not211", new[] { "The game isn't at update 2.11, which the Master Mod needs.", "游戏不是 Master Mod 需要的 2.11 更新。" } },
            // Joining GT.VOL when it was copied in pieces (Play)
            { "vol.ask", new[] { "Join the game's data?", "合并游戏数据？" } },
            { "vol.text", new[] { "The game's data was copied in pieces, as happens with some USB drives. The game needs it in one piece: joining takes a few minutes and about 12 GB of free space.", "游戏数据是分成多个部分复制的（某些 U 盘会这样）。游戏需要完整的一份：合并需要几分钟和约 12 GB 可用空间。" } },
            { "vol.join", new[] { "Join", "合并" } },
            { "vol.title", new[] { "Joining the game's data", "正在合并游戏数据" } },
            { "vol.done", new[] { "The game's data is in one piece.", "游戏数据已合并完成。" } },
            { "vol.failed", new[] { "The game's data wasn't joined, so the game can't start yet.", "游戏数据未能合并，游戏暂时无法启动。" } },
            // The task strip: questions and progress at the bottom of the page area (class TaskStrip)
            { "ask.add", new[] { "Add it", "添加" } },
            { "ask.notnow", new[] { "Not now", "暂不" } },
            { "ask.keep", new[] { "Keep it", "保留" } },
            { "busy", new[] { "One thing at a time: wait until this one finishes.", "请等当前任务完成后再试。" } },
            { "st.start", new[] { "Starting", "正在开始" } },
            { "st.download", new[] { "Downloading", "正在下载" } },
            { "st.unpack", new[] { "Unpacking", "正在解包" } },
            { "st.prepare", new[] { "Getting ready", "正在准备" } },
            { "st.build", new[] { "Building", "正在构建" } },
            { "st.buildgame", new[] { "Building the game", "正在构建游戏" } },
            { "st.install", new[] { "Installing", "正在安装" } },
            { "st.copy", new[] { "Copying", "正在复制" } },
            { "st.join", new[] { "Joining", "正在合并" } },
            { "st.remove", new[] { "Removing", "正在移除" } },
            { "st.working", new[] { "Working", "正在处理" } },
            { "st.shaders", new[] { "Preparing shaders", "正在准备着色器" } },
            { "st.stopping", new[] { "Stopping", "正在停止" } },
            { "st.done", new[] { "Done.", "完成。" } },
            { "st.failed", new[] { "Didn't finish.", "未完成。" } },
            { "st.stopped", new[] { "Stopped.", "已停止。" } },
            { "st.again", new[] { "You can try again any time.", "之后可随时重试。" } },
            { "st.cancel", new[] { "Cancel", "取消" } },
            { "st.log", new[] { "Open the log", "打开日志" } },
            { "st.closeask", new[] { "This isn't finished yet. Stop it and close the launcher?", "尚未完成。要停止并关闭启动器吗？" } },
            { "st.stopclose", new[] { "Stop and close", "停止并关闭" } },
            { "st.keepgoing", new[] { "Keep going", "继续" } },
            // [sofa] Basics, the search box, the big-screen layout and the button hints (the end of LauncherForm).
            { "nav.basics", new[] { "Basics", "基本" } },
            { "sofa.advanced", new[] { "Advanced", "高级" } },
            { "sofa.intro", new[] { "The main settings. The search box at the top finds every other one.", "主要设置。顶部的搜索框可以找到其他所有设置。" } },
            { "sofa.allpages", new[] { "Show every page", "显示所有页面" } },
            { "sofa.big", new[] { "Big-screen layout", "大屏幕布局" } },
            { "sofa.big.help", new[] { "For a TV or a handheld. Key: F11.", "适合电视或掌机。按键：F11。" } },
            { "sofa.big.ask", new[] { "Use the big-screen layout?", "使用大屏幕布局？" } },
            { "sofa.big.text", new[] { "Larger text, filling the whole screen. F11 switches back at any time.", "更大的文字，铺满整个屏幕。随时按 F11 切换回来。" } },
            { "sofa.big.yes", new[] { "Use it", "使用" } },
            { "sofa.big.no", new[] { "Keep this layout", "保持当前布局" } },
            { "sofa.cue", new[] { "Search settings", "搜索设置" } },
            { "sofa.search", new[] { "Search", "搜索" } },
            { "sofa.none", new[] { "Nothing found.", "没有找到。" } },
            { "sofa.ok", new[] { "Choose", "选择" } },
            { "sofa.back", new[] { "Back", "返回" } },
            { "sofa.page", new[] { "Page", "翻页" } },
            { "sofa.bigscreen", new[] { "Big screen", "大屏幕" } },
            { "sofa.normal", new[] { "Normal window", "普通窗口" } },
            { "sofa.close", new[] { "Close the launcher?", "关闭启动器？" } },
            { "sofa.keep", new[] { "Keep it open", "保持打开" } },
            { "fail.net", new[] { "The download didn't finish. Check the internet connection and try again.", "下载未完成。请检查网络连接后重试。" } },
            { "fail.game", new[] { "The game is running. Close it, then try again.", "游戏正在运行。请关闭后重试。" } },
            { "fail.update", new[] { "This needs the newest version first: update on the Updates page.", "需要先更新到最新版本（更新页面）。" } },
            { "fail.notbuilt", new[] { "The game isn't built yet: finish the setup first.", "游戏尚未构建：请先完成安装。" } },
            { "fail.tools", new[] { "The game's build tools weren't found. Running the installer again sets them up.", "未找到游戏的构建工具。重新运行安装程序即可安装。" } },
            { "fail.space", new[] { "There isn't enough free disk space. Free some, then try again.", "磁盘可用空间不足。请释放一些空间后重试。" } },
            { "fail.nonvidia", new[] { "DLSS needs an NVIDIA graphics card, and none was found in this PC.", "DLSS 需要 NVIDIA 显卡，这台电脑上没有找到。" } },
            { "fail.build", new[] { "The build stopped before the end. The log says why: attach it if you report this.", "构建在完成前中断。原因见日志，报告问题时请附上。" } },
            { "fail.other", new[] { "It stopped before the end. The log says why.", "在完成前中断。原因见日志。" } },
            { "fail.start", new[] { "It couldn't be started. The log says why.", "无法启动。原因见日志。" } },
            { "shaders.ask", new[] { "Delete the shader cache ({0} files, {1:0} MB)?\n\nThe game makes them again as you play, with some stutter at first. Saves and settings stay.", "删除着色器缓存（{0} 个文件，{1:0} MB）？\n\n游戏会在游玩时重新生成，起初会有些卡顿。存档和设置不受影响。" } },
            { "shaders.empty", new[] { "The shader cache is already empty.", "着色器缓存已经是空的。" } },
            { "shaders.done", new[] { "Shader cache cleared. The game compiles its shaders again as you play.", "已清除着色器缓存。游戏会在你游玩时重新编译着色器。" } },
            { "shaders.partly", new[] { "Some files couldn't be deleted: close the game and try again.", "部分文件无法删除：请关闭游戏后重试。" } },
            { "shaders.running", new[] { "The game is running: close it first.", "游戏正在运行：请先关闭游戏。" } },
            { "help.readme", new[] { "Read the FAQ", "常见问题" } },
            { "help.changes", new[] { "Changelog", "更新日志" } },
            { "help.discord", new[] { "Discord", "Discord" } },
            { "help.about", new[] { "An unofficial PC port of Gran Turismo 5 made by static recompilation. It needs your own copy of the game; nothing from the game is distributed.", "通过静态重编译制作的非官方《GT赛车5》PC 移植版。需要你自己拥有的游戏副本；不分发任何游戏内容。" } },
            { "on", new[] { "On", "开" } },
            { "off", new[] { "Off", "关" } },
        };
        public static string Get(string key)
        {
            string[] v;
            if (!S.TryGetValue(key, out v)) return key;
            return Zh && v.Length > 1 && v[1].Length > 0 ? v[1] : Tr(v[0]);
        }

        // Further languages: GT5\lang\<code>.txt ("English<TAB>translation", \n = new line), shared with the
        // in-game menu and built into this exe (build-launcher.ps1). A text with no translation shows in English.
        public static readonly string[][] More = {
            new[] { "es", "Español" }, new[] { "pt-br", "Português (Brasil)" }, new[] { "fr", "Français" },
            new[] { "it", "Italiano" }, new[] { "de", "Deutsch" } };
        public static string Lang = "en";              // the language in use: en, zh or one of More
        static Dictionary<string, string> tr;

        // GT5_LAUNCHER_LANG: "" = Windows' display language when the launcher has it, else English.
        public static void SetLang(string v)
        {
            v = (v ?? "").Trim().ToLowerInvariant();
            if (v == "") v = WindowsLang();
            Zh = v == "zh";
            Lang = Zh ? "zh" : "en";
            tr = null;
            if (Zh || v == "en") return;
            var t = Load(v);
            if (t != null && t.Count > 0) { tr = t; Lang = v; }
        }
        public static string WindowsLang()
        {
            string two = "";
            try { two = System.Globalization.CultureInfo.CurrentUICulture.TwoLetterISOLanguageName.ToLowerInvariant(); } catch { }
            if (two == "zh") return "zh";
            if (two == "pt") two = "pt-br";
            return Has(two) ? two : "en";
        }
        public static bool Has(string code)
        {
            try { using (var st = typeof(T).Assembly.GetManifestResourceStream("lang." + code + ".txt")) return st != null; }
            catch { return false; }
        }
        static Dictionary<string, string> Load(string code)
        {
            try
            {
                using (var st = typeof(T).Assembly.GetManifestResourceStream("lang." + code + ".txt"))
                {
                    if (st == null) return null;
                    var d = new Dictionary<string, string>();
                    using (var r = new StreamReader(st, new UTF8Encoding(false)))
                    {
                        string line;
                        while ((line = r.ReadLine()) != null)
                        {
                            int tab = line.IndexOf('\t');
                            if (line.Length == 0 || line[0] == '#' || tab <= 0) continue;
                            string t = Unesc(line.Substring(tab + 1));   // spaces at the ends are meant (", ")
                            if (t.Trim().Length > 0) d[Unesc(line.Substring(0, tab))] = t;
                        }
                    }
                    return d;
                }
            }
            catch { return null; }
        }
        static string Unesc(string s)
        {
            if (s.IndexOf('\\') < 0) return s;
            var b = new StringBuilder(s.Length);
            for (int i = 0; i < s.Length; i++)
            {
                if (s[i] == '\\' && i + 1 < s.Length)
                {
                    char e = s[++i];
                    if (e == 'n') b.Append('\n'); else if (e == 't') b.Append('\t'); else if (e == '\\') b.Append('\\'); else b.Append('\\').Append(e);
                }
                else b.Append(s[i]);
            }
            return b.ToString();
        }
        // An English text in the language in use (the text itself when there's no translation).
        public static string Tr(string en)
        {
            if (tr == null || string.IsNullOrEmpty(en)) return en;
            string t;
            if (!tr.TryGetValue(en.Replace("\r\n", "\n"), out t)) return en;
            return en.Contains("\r\n") ? t.Replace("\n", "\r\n") : t;
        }
    }

    // ---- Settings: environment variables for play.bat ------------------------------------------------
    class Choice
    {
        public string Value, Label;
        // The add-on this choice needs (a DLSS mode needs NVIDIA DLSS): without it the choice is greyed and can't be picked.
        public Addon Needs;
        public Choice(string v, string l) { Value = v; Label = l; }
        public bool Off { get { return Needs != null && !Needs.Present(); } }
        public override string ToString() { return Label; }
    }

    class Settings
    {
        // Every key the launcher manages, with play.bat's default. "" = not set. (LD_WATCH and SPURS_EXTRA_SPUS no
        // longer have rows, as in the game's menu: a value set before is kept, as the game keeps it.) The window
        // starts borderless full screen, as the game's own table has it (gt5_settings_table.h).
        public static readonly string[][] Defaults = new[]
        {
            new[] { "PS3_VIDEO_MODE", "1080" }, new[] { "PS3_ASPECT", "auto" }, new[] { "PS3_WINDOW_SIZE", "" }, new[] { "PS3_MONITOR", "" },
            new[] { "LD_WATCH", "" }, new[] { "SPURS_EXTRA_SPUS", "2" }, new[] { "PAD_BACKGROUND", "1" },
            new[] { "PAD_CURSOR_CLIP", "" }, new[] { "PS3_WHEEL", "" }, new[] { "PS3_WHEEL_RANGE", "" },
            new[] { "PS3_WHEEL_FFB", "" }, new[] { "PS3_WHEEL_FFB_INVERT", "" }, new[] { "PS3_WHEEL_PEDAL_DEADZONE", "" }, new[] { "PS3_LANG", "" },
            new[] { "GT5_LAUNCH_WINDOW", "borderless" }, new[] { "GT5_LAUNCHER_LANG", "" },
            new[] { "GT5_LAUNCHER_HIDE", "1" }, new[] { "GT5_LAUNCHER_AUTOCHECK", "1" },
            new[] { "GT5_SPEED", "" }, new[] { "PS3_SKIP_INTRO", "1" }, new[] { "LD_WATCH_DRAW", "" },
            new[] { "LD_FG_METHOD", "" }, new[] { "LD_FRAMEGEN", "" }, new[] { "LD_FRAMEGEN_MULT", "" }, new[] { "LD_RES_TARGET", "" }, new[] { "LD_AA", "" }, new[] { "LD_FILL", "" }, new[] { "LD_CONV_FILTER", "" }, new[] { "GT5_RENDERER", "" }, new[] { "PS3_TEX_DUMP", "" },
            new[] { "PS3_MOUSE_STEER", "" }, new[] { "PS3_MOUSE_STEER_SENS", "" }, new[] { "PS3_MOUSE_STEER_CENTER", "" },
            new[] { "PS3_PAD_STEER", "" }, new[] { "PS3_PAD_STEER_LOCK", "" },
            new[] { "PS3_KEYS", "" },
            new[] { "PS3_COCKPIT_FOV", "" }, new[] { "PS3_COCKPIT_SEAT", "" }, new[] { "PS3_COCKPIT_HEIGHT", "" },
            new[] { "PS3_COCKPIT_HEAD", "" }, new[] { "PS3_COCKPIT_LEVEL", "" }, new[] { "PS3_COCKPIT_LOOK", "" },
            new[] { "PS3_HEADTRACK", "" }, new[] { "PS3_HEADTRACK_PORT", "" },
            new[] { "GT5_LOOK", "" }, new[] { "GT5_LOOK_COLOUR", "" }, new[] { "GT5_LOOK_CONTRAST", "" }, new[] { "GT5_LOOK_BRIGHT", "" }, new[] { "GT5_LOOK_WARM", "" }, new[] { "GT5_LOOK_PIXELS", "" },
            new[] { "GT5_MUSIC", "" }, new[] { "GT5_MUSIC_DIR", "" }, new[] { "GT5_MUSIC_SHUFFLE", "" }, new[] { "GT5_MUSIC_MENU_DIR", "" }, new[] { "GT5_MUSIC_RACE_DIR", "" }, new[] { "GT5_MUSIC_SLIDESHOW_DIR", "" }, new[] { "GT5_MUSIC_PRERACE_DIR", "" }, new[] { "GT5_MUSIC_POSTRACE_DIR", "" }, new[] { "GT5_MUSIC_FINISH_DIR", "" }, new[] { "GT5_MUSIC_DEALER_DIR", "" }, new[] { "GT5_MUSIC_DEALER_KEEP", "" }, new[] { "GT5_MUSIC_USEDCAR_DIR", "" }, new[] { "GT5_MUSIC_USEDCAR_KEEP", "" }, new[] { "GT5_MUSIC_GTAUTO_DIR", "" }, new[] { "GT5_MUSIC_GTAUTO_KEEP", "" }, new[] { "GT5_MUSIC_TUNING_DIR", "" }, new[] { "GT5_MUSIC_TUNING_KEEP", "" }, new[] { "GT5_MUSIC_REWARD_DIR", "" }, new[] { "GT5_MUSIC_REWARD_KEEP", "" }, new[] { "GT5_PHOTO_DIR", "" },
            new[] { "GT5_HUD_INPUTS", "" }, new[] { "GT5_HUD_DELTA", "" }, new[] { "GT5_HUD_RADAR", "" }, new[] { "GT5_HUD_RADAR_RANGE", "" }, new[] { "GT5_HUD_RADAR_POS", "" }, new[] { "GT5_HUD_RADAR_SIZE", "" }, new[] { "GT5_HUD_RADAR_STYLE", "" }, new[] { "GT5_HUD_RADAR_X", "" }, new[] { "GT5_HUD_RADAR_Y", "" }, new[] { "GT5_TELEMETRY", "" }, new[] { "GT5_TELEMETRY_ADDR", "" },
            new[] { "PS3_OUTSIDE_FOV", "" }, new[] { "PS3_CHASE_DIST", "" }, new[] { "PS3_CHASE_HEIGHT", "" }, new[] { "GT5_ORBIT_CAM", "" }, new[] { "PS3_USER_NAME", "" }, new[] { "GT5_DISCORD_APP", "" },
            // The Detail page (BuildDetailPage): for slow PCs. "" = the game's own.
            // <settings-gen launcher-keys detail> made by GT5/scripts/settings_gen.py from GT5/config/settings.toml: change that file, not these lines
            new[] { "GT5_DETAIL", "" }, new[] { "GT5_AUTO_DETAIL", "" }, new[] { "PS3_RACE_CARS", "" }, new[] { "PS3_CAR_DETAIL", "" }, new[] { "PS3_WORLD_DETAIL", "" }, new[] { "PS3_DETAIL_DIST", "" },
            new[] { "PS3_SHADOW_DIST", "" }, new[] { "PS3_SHADOW_CASCADES", "" }, new[] { "PS3_LIGHT_SHADOWS", "" }, new[] { "PS3_SHADOW_RATE", "" }, new[] { "PS3_SHADOW_FAR_RATE", "" }, new[] { "PS3_ENVMAP_RATE", "" },
            new[] { "PS3_WORLD_ROUGHEST", "" }, new[] { "PS3_NO_MIRROR", "" }, new[] { "PS3_NO_CROWD", "" }, new[] { "PS3_NO_WINDOW_FX", "" }, new[] { "PS3_NO_INTERIOR", "" }, new[] { "PS3_CAR_NO_SHADOW", "" },
            new[] { "PS3_CAR_SHADOW_NEAR", "" }, new[] { "PS3_CAR_SHADOW_DIST", "" }, new[] { "PS3_CAR_SHADOW_ROUGH", "" }, new[] { "PS3_CAR_NO_REFLECT", "" }, new[] { "LD_TEX_DETAIL", "" }, new[] { "LD_TEX_FILTER", "" },
            // </settings-gen launcher-keys detail>
            // LAN play (BuildLanPage; play.bat turns them into the game's network settings).
            new[] { "GT5_LAN", "" }, new[] { "GT5_LAN_IP", "" }, new[] { "GT5_LAN_PEERS", "" }, new[] { "GT5_LAN_ID", "" }, new[] { "GT5_LAN_PASSWORD", "" },
        };
        // True when there was no settings.bat yet: the launcher's first start on this install.
        public bool Fresh;
        public Dictionary<string, string> V = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
        readonly string path;
        const string SpeedMark = "REM Speed";
        const string OwnMark = "REM Your own lines";
        // set "NAME=value", and set NAME=value without the quotes, which cmd takes just the same
        // (before v0.1.86 a line without them was dropped at the next save).
        static readonly Regex SetLine = new Regex("^\\s*@?set\\s+(?:\"([A-Za-z0-9_]+)=(.*)\"|([A-Za-z0-9_]+)=(.*))\\s*$", RegexOptions.IgnoreCase);
        // The Speed lines older launchers wrote after SpeedMark for 30 fps: the launcher's, not the player's.
        static readonly string[] SpeedKeys = { "LD_WATCH", "LD_WATCH_PRIORITY", "LD_WATCH_DRAW" };

        // The values as the file had them when it was last read or written. A value the launcher hasn't
        // changed since then gives way to an edit made by hand meanwhile: the launcher stays open (hidden)
        // while the game runs, and before v0.1.67 its next save wrote its old copy over lines players had
        // added, such as PS3_WHEEL_PEDALS ("it just got deleted every time I launched the game").
        Dictionary<string, string> Base;

        public Settings(string path)
        {
            this.path = path;
            Fresh = !File.Exists(path);
            foreach (var d in Defaults) V[d[0]] = d[1];
            try { foreach (var kv in Read(path)) V[kv.Key] = kv.Value; } catch { }
            Base = new Dictionary<string, string>(V, StringComparer.OrdinalIgnoreCase);
            stamp = Stamp();
            HasSpeedLines = SpeedLinesInFile();
        }

        // The file still ends in the Speed lines an older launcher wrote for 30 fps (LD_WATCH=2 ...): the next save
        // leaves them out (LauncherForm.Normalize saves at once then).
        public bool HasSpeedLines;
        bool SpeedLinesInFile()
        {
            try
            {
                if (!File.Exists(path)) return false;
                foreach (var line in File.ReadAllLines(path))
                    if (line.Trim().StartsWith(SpeedMark, StringComparison.OrdinalIgnoreCase)) return true;
            }
            catch { }
            return false;
        }

        // The file's size and time when it was last read or written here. The game's own menu (F1) writes the same
        // file while the launcher waits, so the launcher reads it again when the game has ended and whenever its
        // window comes to the front (ChangedOnDisk, Reload).
        string stamp;
        string Stamp()
        {
            try { var f = new FileInfo(path); return f.Exists ? f.Length + "/" + f.LastWriteTimeUtc.Ticks : ""; } catch { return ""; }
        }
        public bool ChangedOnDisk() { return Stamp() != stamp; }

        // The file as it is now: every key takes the file's value (or its default when the file has none), except one
        // the launcher changed and hasn't written yet (there is none normally: each change is written at once).
        // True when any value changed.
        public bool Reload()
        {
            Dictionary<string, string> disk;
            try { if (!File.Exists(path)) return false; disk = Read(path); } catch { return false; }
            var now = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
            foreach (var d in Defaults) now[d[0]] = d[1];
            foreach (var kv in disk) now[kv.Key] = kv.Value;
            var next = new Dictionary<string, string>(now, StringComparer.OrdinalIgnoreCase);
            foreach (var kv in V) { string b; if (!Base.TryGetValue(kv.Key, out b) || b != kv.Value) next[kv.Key] = kv.Value; }
            bool changed = next.Count != V.Count;
            foreach (var kv in next) { string v; if (!V.TryGetValue(kv.Key, out v) || v != kv.Value) { changed = true; break; } }
            V = next;
            Base = now;
            stamp = Stamp();
            HasSpeedLines = SpeedLinesInFile();
            return changed;
        }

        static bool IsSpeedKey(string k)
        {
            foreach (var s in SpeedKeys) if (s.Equals(k, StringComparison.OrdinalIgnoreCase)) return true;
            return false;
        }
        // Lines the launcher writes itself (now or in earlier versions), so not the player's own.
        static bool LauncherLine(string t)
        {
            return t.Length == 0 || t.Equals("@echo off", StringComparison.OrdinalIgnoreCase)
                || t.StartsWith("REM Written by the GT5 Launcher", StringComparison.OrdinalIgnoreCase)
                || t.StartsWith("REM launcher, or edit them here", StringComparison.OrdinalIgnoreCase)
                || t.StartsWith("REM Lines of your own", StringComparison.OrdinalIgnoreCase)
                || t.StartsWith(OwnMark, StringComparison.OrdinalIgnoreCase)
                || t.StartsWith(SpeedMark, StringComparison.OrdinalIgnoreCase);
        }

        static Dictionary<string, string> Read(string path) { return Read(path, null); }

        // The set lines of a settings.bat; any other line of the player's own goes to `own` as written.
        // A key set twice takes the later value, as cmd does: a line added at the end of the file wins.
        // The Speed lines older launchers added after SpeedMark are the launcher's own and left out, but reading
        // goes on past them (before v0.1.86 it stopped there, and a player's lines added below them were dropped).
        // v0.1.20-v0.1.22 wrote the Speed lines with no marker, so they were read back as LD_WATCH=2 and
        // 30 fps stayed on after Speed was set back: for those keys the first value counts, and
        // LD_WATCH_PRIORITY that came with such a repeated LD_WATCH is dropped.
        static Dictionary<string, string> Read(string path, List<string> own)
        {
            var r = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
            bool speedSection = false, speedLines = false;
            foreach (var line in File.ReadAllLines(path))
            {
                string t = line.Trim();
                if (t.StartsWith(SpeedMark, StringComparison.OrdinalIgnoreCase)) { speedSection = true; continue; }
                var m = SetLine.Match(line);
                if (!m.Success) { if (own != null && !LauncherLine(t)) own.Add(line.TrimEnd()); continue; }
                bool quoted = m.Groups[1].Success;
                string k = quoted ? m.Groups[1].Value : m.Groups[3].Value;
                string v = quoted ? m.Groups[2].Value : m.Groups[4].Value.TrimEnd();
                if (IsSpeedKey(k))
                {
                    if (speedSection) continue;
                    if (r.ContainsKey(k)) { if (k.Equals("LD_WATCH", StringComparison.OrdinalIgnoreCase)) speedLines = true; continue; }
                    if (speedLines && k.Equals("LD_WATCH_PRIORITY", StringComparison.OrdinalIgnoreCase)) continue;
                }
                r[k] = v;
            }
            return r;
        }

        static bool Managed(string k)
        {
            foreach (var d in Defaults) if (d[0].Equals(k, StringComparison.OrdinalIgnoreCase)) return true;
            return false;
        }

        // Takes in what was edited by hand since the last read or write: a key the launcher changed keeps
        // the launcher's value, any other key takes the file's, and a line of the player's own that was
        // deleted by hand stays deleted.
        void Merge()
        {
            Dictionary<string, string> disk;
            try { if (!File.Exists(path)) return; disk = Read(path); } catch { return; }
            var keys = new HashSet<string>(V.Keys, StringComparer.OrdinalIgnoreCase);
            keys.UnionWith(disk.Keys);
            keys.UnionWith(Base.Keys);
            var merged = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
            foreach (var k in keys)
            {
                string v, b, d;
                bool inV = V.TryGetValue(k, out v), inB = Base.TryGetValue(k, out b);
                if (inV != inB || (inV && v != b)) { if (inV) merged[k] = v; }
                else if (disk.TryGetValue(k, out d)) merged[k] = d;
                else if (inV && Managed(k)) merged[k] = v;
            }
            V = merged;
        }

        public string Get(string k) { string v; return V.TryGetValue(k, out v) ? v : ""; }
        public void Set(string k, string v) { V[k] = v ?? ""; }
        public void Save()
        {
            Merge();
            // Lines of the player's own that aren't settings (comments, anything else) are kept as written.
            var own = new List<string>();
            try { if (File.Exists(path)) Read(path, own); } catch { }
            var sb = new StringBuilder();
            sb.AppendLine("@echo off");
            sb.AppendLine("REM Written by the GT5 Launcher; play.bat runs it after its own defaults. Change these in the");
            sb.AppendLine("REM launcher, or edit them here: one set \"NAME=value\" per line, an empty value means not set.");
            sb.AppendLine("REM Lines of your own (like PS3_WHEEL_PEDALS) are kept, wherever you add them.");
            var keys = new List<string>(V.Keys);
            keys.Sort(StringComparer.OrdinalIgnoreCase);
            foreach (var k in keys)
                sb.AppendLine(string.Format("set \"{0}={1}\"", k, V[k].Replace("\"", "")));
            if (own.Count > 0)
            {
                sb.AppendLine(OwnMark + ", as you wrote them:");
                foreach (var l in own) sb.AppendLine(l);
            }
            // Frame rate (GT5_SPEED) is read by the game itself now (its half rate, libs\video\rsx_frame_rate.c): no
            // Speed lines after the keys any more. A file that has them from an older launcher loses them here
            // (Read leaves them out), and the game reads such a file without them meanwhile (gt5_settings.c).
            File.WriteAllText(path, sb.ToString(), new UTF8Encoding(false));
            Base = new Dictionary<string, string>(V, StringComparer.OrdinalIgnoreCase);
            stamp = Stamp();
            HasSpeedLines = false;
        }
    }

    class ModInfo
    {
        public string Name, Description, Switch;
        public bool Default;
        // The Mods page: its folder, where it came from ("rpcs3": an RPCS3 patch, with the patch's own name and authors),
        // whether it changes the game's code (built in) or data (written at start-up), and an RPCS3 patch's settings.
        public string Dir = "", Source = "", Title = "", Author = "";
        public string Folder = "", Version = "";   // its folder's name in GT5\mods (what mod_tool.py knows it by)
        public bool Code, Data;
        public bool Cars;   // "cars": changes car stats (src/gt5_carstats.cpp); shown to other players in LAN play
        public bool Events; // "events": changes numbers of the game's events (src/gt5_modevents.cpp)
        public bool Files;  // a files folder: replaces files of the game (src/gt5_modfiles.cpp); shown the same way
        public List<ModValue> Values = new List<ModValue>();
    }

    // A setting of an RPCS3 patch made into a mod (rpcs3_mods.py: "values" in mod.json and in its --json list).
    class ModValue
    {
        public string Name = "", Type = "", Min = "", Max = "", Default = "", Value = "";
        public List<string[]> Allowed = new List<string[]>();   // [label, value]: a list to pick from; empty: a number

        public static ModValue From(Dictionary<string, object> d)
        {
            var v = new ModValue { Name = ModTools.Str(d, "name"), Type = ModTools.Str(d, "type"), Min = ModTools.Str(d, "min"),
                                   Max = ModTools.Str(d, "max"), Default = ModTools.Str(d, "default") };
            // mod.json: "value" is the one chosen; the --json list: "value" is the patch's default, "current" the chosen one.
            v.Value = d.ContainsKey("current") ? ModTools.Str(d, "current") : ModTools.Str(d, "value");
            if (v.Default == "") v.Default = ModTools.Str(d, "value");
            object o;
            if (d.TryGetValue("allowed", out o) && o is System.Collections.IEnumerable && !(o is string))
                foreach (object pair in (System.Collections.IEnumerable)o)
                {
                    var l = new List<string>();
                    if (pair is System.Collections.IEnumerable && !(pair is string))
                        foreach (object x in (System.Collections.IEnumerable)pair) l.Add(Convert.ToString(x, CultureInfo.InvariantCulture));
                    if (l.Count == 2) v.Allowed.Add(l.ToArray());
                }
            return v;
        }

        public static List<ModValue> ListFrom(Dictionary<string, object> d)
        {
            var list = new List<ModValue>();
            object o;
            if (d != null && d.TryGetValue("values", out o) && o is System.Collections.IEnumerable && !(o is string))
                foreach (object x in (System.Collections.IEnumerable)o)
                {
                    var vd = x as Dictionary<string, object>;
                    if (vd != null) list.Add(ModValue.From(vd));
                }
            return list;
        }

        int Index(string val)
        {
            for (int i = 0; i < Allowed.Count; i++) if (Allowed[i][0] == val || Allowed[i][1] == val) return i;
            return -1;
        }

        // A list or a number box at (x, y) showing cur; changed(the new value) when the player picks another.
        public Control Make(int x, int y, string cur, Action<string> changed)
        {
            if (Allowed.Count > 0)
            {
                var cb = new ComboBox { DropDownStyle = ComboBoxStyle.DropDownList, FlatStyle = FlatStyle.Flat, BackColor = Look.Panel, ForeColor = Look.Text,
                                        Location = new Point(x, y), Width = 240, DrawMode = DrawMode.OwnerDrawFixed, ItemHeight = 22 };
                cb.DrawItem += LauncherForm.DrawDarkItem;
                foreach (var a in Allowed) cb.Items.Add(a[0]);
                int i = Index(cur);
                cb.SelectedIndex = i >= 0 ? i : Math.Max(0, Index(Default));
                cb.SelectedIndexChanged += delegate { if (cb.SelectedIndex >= 0) changed(Allowed[cb.SelectedIndex][0]); };
                return cb;
            }
            decimal lo, hi, now;
            if (!decimal.TryParse(Min, NumberStyles.Float, CultureInfo.InvariantCulture, out lo)) lo = -100000m;
            if (!decimal.TryParse(Max, NumberStyles.Float, CultureInfo.InvariantCulture, out hi)) hi = 100000m;
            if (hi < lo) hi = lo;
            if (!decimal.TryParse(cur, NumberStyles.Float, CultureInfo.InvariantCulture, out now)) now = lo;
            var n = new NumericUpDown { Minimum = lo, Maximum = hi, DecimalPlaces = 3, Increment = hi - lo > 20m ? 1m : 0.05m,
                                        BackColor = Look.Panel, ForeColor = Look.Text, BorderStyle = BorderStyle.FixedSingle,
                                        Location = new Point(x, y), Width = 110, TextAlign = HorizontalAlignment.Right };
            n.Value = Math.Max(lo, Math.Min(hi, now));
            n.ValueChanged += delegate { changed(n.Value.ToString("0.###", CultureInfo.InvariantCulture)); };
            return n;
        }
    }

    // The Mods page's tools: rpcs3_mods.py through the install's own Python (no window, answered on the window's
    // thread), and RPCS3's patch list, fetched from rpcs3.net when the player asks (the same address RPCS3's own patch
    // manager uses; its answer is JSON whose "patch" is patch.yml's text), kept in <install>\downloads\rpcs3.
    static class ModTools
    {
        public const string ListUrl = "https://rpcs3.net/compatibility?patch&api=v1&v=1.2";
        public static string Py(Paths P) { return Path.Combine(P.Root, "venv", "Scripts", "python.exe"); }
        public static string Script(Paths P) { return Path.Combine(P.Gt5, "scripts", "rpcs3_mods.py"); }
        public static string PatchFile(Paths P) { return Path.Combine(P.Root, "downloads", "rpcs3", "patch.yml"); }
        // mod_tool.py: mods as zips and what each mod does on this copy of the game; save_backup.py: the save as a zip.
        public static string Tool(Paths P) { return Path.Combine(P.Gt5, "scripts", "mod_tool.py"); }
        public static string SaveTool(Paths P) { return Path.Combine(P.Gt5, "scripts", "save_backup.py"); }
        // The list of objects at k in a script's answer (empty when there is none).
        public static List<Dictionary<string, object>> Rows(Dictionary<string, object> r, string k)
        {
            var list = new List<Dictionary<string, object>>();
            object o;
            if (r != null && r.TryGetValue(k, out o) && o is System.Collections.IEnumerable && !(o is string))
                foreach (object x in (System.Collections.IEnumerable)o) { var d = x as Dictionary<string, object>; if (d != null) list.Add(d); }
            return list;
        }

        public static string SaveEditTool(Paths P) { return Path.Combine(P.Gt5, "scripts", "save_edit.py"); }
        public static bool Ready(Paths P, string script) { return File.Exists(script) && File.Exists(Py(P)); }

        // The JSON object a tool printed with --json (its last line that is one), or null.
        public static Dictionary<string, object> Json(string output)
        {
            if (string.IsNullOrEmpty(output)) return null;
            var lines = output.Replace("\r", "").Split('\n');
            for (int i = lines.Length - 1; i >= 0; i--)
            {
                string l = lines[i].Trim();
                if (!l.StartsWith("{")) continue;
                try { return new JavaScriptSerializer { MaxJsonLength = int.MaxValue }.Deserialize<Dictionary<string, object>>(l); } catch { }
            }
            return null;
        }

        // What a tool said went wrong, as the words for "why" (prefix + why) when the launcher has them, else its own sentence.
        public static string Why(Dictionary<string, object> r, string prefix, string otherKey, string o, string e)
        {
            string why = Str(r, "why"), text = Str(r, "text");
            if (text == "") text = LastLine(o, e);
            if (why != "" && T.Get(prefix + why) != prefix + why)
                return T.Get(prefix + why).Contains("{0}") ? string.Format(T.Get(prefix + why), text) : T.Get(prefix + why);
            return string.Format(T.Get(otherKey), text);
        }

        public static string Str(Dictionary<string, object> d, string k)
        {
            object o;
            return d != null && d.TryGetValue(k, out o) && o != null ? Convert.ToString(o, CultureInfo.InvariantCulture) : "";
        }
        public static bool True(Dictionary<string, object> d, string k)
        {
            object o;
            return d != null && d.TryGetValue(k, out o) && o is bool && (bool)o;
        }
        // "patches" / "data" in mod.json: {EBOOT SHA-1: [...]}, with something in it.
        public static bool Has(Dictionary<string, object> d, string k)
        {
            object o;
            if (d == null || !d.TryGetValue(k, out o)) return false;
            var m = o as Dictionary<string, object>;
            if (m == null) return false;
            foreach (var kv in m)
            {
                var c = kv.Value as System.Collections.ICollection;
                if (c != null && c.Count > 0) return true;
            }
            return false;
        }

        public static string LastLine(string a, string b)
        {
            foreach (string s in new[] { a, b })
            {
                if (string.IsNullOrEmpty(s)) continue;
                var lines = s.Replace("\r", "").Split('\n');
                for (int i = lines.Length - 1; i >= 0; i--) if (lines[i].Trim() != "") return lines[i].Trim();
            }
            return "?";
        }

        static string Quote(string a)
        {
            if (a.Length > 0 && a.IndexOfAny(new[] { ' ', '\t', '"' }) < 0) return a;
            var sb = new StringBuilder("\"");
            int bs = 0;
            foreach (char c in a)
            {
                if (c == '\\') { bs++; continue; }
                if (c == '"') { sb.Append('\\', bs * 2 + 1); sb.Append('"'); bs = 0; continue; }
                sb.Append('\\', bs); bs = 0; sb.Append(c);
            }
            sb.Append('\\', bs * 2); sb.Append('"');
            return sb.ToString();
        }

        // (exit code, its output, its errors); -1 when Python couldn't start.
        public static void Run(Control owner, Paths P, List<string> args, Action<int, string, string> done)
        {
            var t = new Thread(delegate ()
            {
                int code; string o, e;
                Exec(P, args, out code, out o, out e);
                try { owner.BeginInvoke((MethodInvoker)delegate { done(code, o, e); }); } catch { }
            });
            t.IsBackground = true;
            t.Start();
        }

        // The same, waited for: on a thread of the caller's choosing.
        public static void Exec(Paths P, List<string> args, out int code, out string o, out string e)
        {
            code = -1; o = ""; e = "";
            try
            {
                var q = new List<string>();
                foreach (var a in args) q.Add(Quote(a));
                var si = new ProcessStartInfo(Py(P), string.Join(" ", q.ToArray()))
                {
                    UseShellExecute = false, CreateNoWindow = true, RedirectStandardOutput = true, RedirectStandardError = true,
                    WorkingDirectory = P.Gt5, StandardOutputEncoding = Encoding.UTF8, StandardErrorEncoding = Encoding.UTF8
                };
                // Another Python's settings (Anaconda and others set them for everyone) would load that one's libraries.
                si.EnvironmentVariables.Remove("PYTHONHOME"); si.EnvironmentVariables.Remove("PYTHONPATH");
                si.EnvironmentVariables["PYTHONIOENCODING"] = "utf-8";
                using (var pr = Process.Start(si))
                {
                    var err = pr.StandardError.ReadToEndAsync();
                    o = pr.StandardOutput.ReadToEnd();
                    pr.WaitForExit();
                    e = err.Result;
                    code = pr.ExitCode;
                }
            }
            catch (Exception ex) { e = ex.Message; }
        }

        // null when the list arrived, else why not.
        public static string Download(Paths P)
        {
            try
            {
                ServicePointManager.SecurityProtocol |= SecurityProtocolType.Tls12;
                string json;
                using (var wc = new WebClient())
                {
                    wc.Encoding = Encoding.UTF8;
                    wc.Headers[HttpRequestHeader.UserAgent] = "GT5Launcher";
                    json = wc.DownloadString(ListUrl);
                }
                var d = new JavaScriptSerializer { MaxJsonLength = int.MaxValue }.Deserialize<Dictionary<string, object>>(json);
                if (Str(d, "return_code") != "0" || !(d["patch"] is string) || ((string)d["patch"]).Length < 100) return "rpcs3.net sent no list";
                string f = PatchFile(P);
                Directory.CreateDirectory(Path.GetDirectoryName(f));
                File.WriteAllText(f + ".part", (string)d["patch"], new UTF8Encoding(false));
                if (File.Exists(f)) File.Delete(f);
                File.Move(f + ".part", f);
                return null;
            }
            catch (Exception e) { return e.Message; }
        }

        // rpcs3_mods.py --add for one patch, with its settings.
        public static List<string> AddArgs(Paths P, string name, Dictionary<string, string> values)
        {
            var a = new List<string> { Script(P), PatchFile(P), "--add", name };
            if (values != null)
                foreach (var kv in values) { a.Add("--set"); a.Add(kv.Key + "=" + kv.Value); }
            return a;
        }

        // A mod folder rpcs3_mods.py made (the only ones the RPCS3 window removes).
        public static bool FromRpcs3(string dir)
        {
            try
            {
                var d = new JavaScriptSerializer().Deserialize<Dictionary<string, object>>(File.ReadAllText(Path.Combine(dir, "mod.json")));
                return Str(d, "source") == "rpcs3";
            }
            catch { return false; }
        }
    }

    // Mods > Add patches from RPCS3: RPCS3's community patches for this copy of the game, as rpcs3_mods.py lists them, a
    // tick each for the ones that can work in the port (greyed, with the reason, for the rest), their settings under the
    // list. Apply adds the ticked ones as mods (GT5\mods\rpcs3-<name>) and removes the ones unticked.
    class Rpcs3Form : Form
    {
        [DllImport("dwmapi.dll")] static extern int DwmSetWindowAttribute(IntPtr h, int attr, ref int v, int size);
        readonly Paths P;
        readonly ListView list;
        readonly Label notes, state;
        readonly Panel settings;
        readonly FlatButton getBtn, applyBtn, closeBtn;
        readonly Dictionary<string, Dictionary<string, string>> chosen = new Dictionary<string, Dictionary<string, string>>();
        bool busy, filling;
        public int Changed;          // mods added, changed or removed
        public bool CodeChanged;     // one of them changes the game's code: the game needs building again
        public bool Ready;           // the list is shown (or there is none to show): for the screenshots

        public Rpcs3Form(Paths p)
        {
            P = p;
            Text = T.Get("r3.title");
            ClientSize = new Size(820, 620);
            StartPosition = FormStartPosition.CenterParent;
            FormBorderStyle = FormBorderStyle.FixedSingle; MaximizeBox = false; MinimizeBox = false; ShowInTaskbar = false;
            BackColor = Look.Bg; ForeColor = Look.Text; Font = Look.F(10f, FontStyle.Regular);
            try { Icon = Icon.ExtractAssociatedIcon(Application.ExecutablePath); } catch { }
            int x = 20, y = 16;
            Controls.Add(new Label { Text = T.Get("r3.title"), Font = Look.F(14f, FontStyle.Bold), AutoSize = true, Location = new Point(x, y) });
            y += 40;
            var intro = new Label { Text = T.Get("r3.intro"), ForeColor = Look.Dim, Font = Look.F(9f, FontStyle.Regular), Location = new Point(x, y),
                                    MaximumSize = new Size(780, 0), AutoSize = true };
            Controls.Add(intro);
            y += intro.PreferredHeight + 10;
            list = new ListView { View = View.Details, CheckBoxes = true, FullRowSelect = true, HideSelection = false, MultiSelect = false,
                                  HeaderStyle = ColumnHeaderStyle.None, BackColor = Look.Panel, ForeColor = Look.Text, BorderStyle = BorderStyle.None,
                                  Location = new Point(x, y), Size = new Size(780, 250) };
            list.Columns.Add("", 330); list.Columns.Add("", 170); list.Columns.Add("", 258);
            list.ItemCheck += delegate (object s, ItemCheckEventArgs e)
            {
                if (filling) return;
                var r = list.Items[e.Index].Tag as Dictionary<string, object>;
                if (busy || r == null || !ModTools.True(r, "fits")) e.NewValue = e.CurrentValue;
            };
            list.SelectedIndexChanged += delegate { ShowRow(list.SelectedItems.Count > 0 ? list.SelectedItems[0].Tag as Dictionary<string, object> : null); };
            Controls.Add(list);
            y += 258;
            notes = new Label { ForeColor = Look.Dim, Font = Look.F(9f, FontStyle.Regular), Location = new Point(x, y), Size = new Size(780, 52), AutoEllipsis = true };
            Controls.Add(notes);
            y += 56;
            settings = new Panel { Location = new Point(x, y), Size = new Size(780, 560 - y), BackColor = Look.Bg, AutoScroll = true };
            Controls.Add(settings);
            state = new Label { ForeColor = Look.Dim, Font = Look.F(9f, FontStyle.Regular), AutoSize = false, Location = new Point(x, 570), Size = new Size(250, 40),
                                TextAlign = ContentAlignment.MiddleLeft };
            Controls.Add(state);
            // RPCS3's own patch list, downloaded only when this is pressed (ModTools.Download), then listed for this game.
            getBtn = new FlatButton(T.Get("r3.get"), Look.Panel, Look.NavHot) { Location = new Point(280, 574), Size = new Size(260, 34) };
            getBtn.Click += delegate { GetList(); };
            applyBtn = new FlatButton(T.Get("r3.apply"), Look.Blue, Color.FromArgb(90, 160, 240)) { Location = new Point(550, 574), Size = new Size(120, 34) };
            applyBtn.Click += delegate { Apply(); };
            closeBtn = new FlatButton(T.Get("uw.close"), Look.Panel, Look.NavHot) { Location = new Point(680, 574), Size = new Size(120, 34) };
            closeBtn.Click += delegate { Close(); };
            Controls.Add(getBtn); Controls.Add(applyBtn); Controls.Add(closeBtn);
            Shown += delegate
            {
                try { int on = 1; DwmSetWindowAttribute(Handle, 20, ref on, 4); } catch { }
                if (File.Exists(ModTools.PatchFile(P))) ListPatches(); else { notes.Text = T.Get("r3.none"); Ready = true; }
            };
            FormClosing += delegate (object s, FormClosingEventArgs e) { if (busy) e.Cancel = true; };
        }

        void Busy(bool on, string key)
        {
            busy = on;
            getBtn.Enabled = applyBtn.Enabled = closeBtn.Enabled = !on;
            Cursor = on ? Cursors.AppStarting : Cursors.Default;
            if (key != null) state.Text = T.Get(key);
        }

        void GetList()
        {
            Busy(true, "r3.getting");
            var t = new Thread(delegate ()
            {
                string err = ModTools.Download(P);
                try
                {
                    BeginInvoke((MethodInvoker)delegate
                    {
                        Busy(false, null);
                        if (err != null) state.Text = string.Format(T.Get("r3.fail"), err); else ListPatches();
                    });
                }
                catch { }
            });
            t.IsBackground = true;
            t.Start();
        }

        void ListPatches()
        {
            Busy(true, "r3.reading");
            ModTools.Run(this, P, new List<string> { ModTools.Script(P), ModTools.PatchFile(P), "--json" }, delegate (int code, string o, string e)
            {
                Busy(false, null);
                Ready = true;
                if (code != 0) { state.Text = string.Format(T.Get("r3.fail"), ModTools.LastLine(e, o)); return; }
                try
                {
                    var d = new JavaScriptSerializer { MaxJsonLength = int.MaxValue }.Deserialize<Dictionary<string, object>>(o);
                    object ps;
                    Fill(d.TryGetValue("patches", out ps) ? ps as System.Collections.IEnumerable : null);
                }
                catch (Exception ex) { state.Text = string.Format(T.Get("r3.fail"), ex.Message); }
            });
        }

        static int Code(Dictionary<string, object> r) { int n; return int.TryParse(ModTools.Str(r, "code"), out n) ? n : 0; }

        void Fill(System.Collections.IEnumerable ps)
        {
            filling = true;
            list.BeginUpdate();
            list.Items.Clear();
            int n = 0, ok = 0;
            var rows = new List<Dictionary<string, object>>();
            if (ps != null) foreach (object o in ps) { var r = o as Dictionary<string, object>; if (r != null) rows.Add(r); }
            // The ones that can be used first.
            foreach (bool fits in new[] { true, false })
                foreach (var r in rows)
                {
                    if (ModTools.True(r, "fits") != fits) continue;
                    n++; if (fits) ok++;
                    var it = new ListViewItem(ModTools.Str(r, "name")) { Tag = r, Checked = fits && ModTools.True(r, "added") };
                    it.SubItems.Add(ModTools.Str(r, "author"));
                    it.SubItems.Add(fits ? T.Get(Code(r) > 0 ? "r3.kcode" : "r3.kdata") : ModTools.Str(r, "why"));
                    if (!fits) it.ForeColor = Look.Dim;
                    list.Items.Add(it);
                }
            list.EndUpdate();
            filling = false;
            string when = File.GetLastWriteTime(ModTools.PatchFile(P)).ToString("d", CultureInfo.CurrentCulture);
            state.Text = n == 0 ? T.Get("r3.empty") : string.Format(T.Get("r3.listed"), n, ok, when);
            if (list.Items.Count > 0) list.Items[0].Selected = true; else ShowRow(null);
        }

        string Current(string patch, ModValue v)
        {
            Dictionary<string, string> c;
            string s;
            return chosen.TryGetValue(patch, out c) && c.TryGetValue(v.Name, out s) ? s : v.Value;
        }

        void ShowRow(Dictionary<string, object> r)
        {
            settings.Controls.Clear();
            if (r == null) { notes.Text = ""; return; }
            string name = ModTools.Str(r, "name"), n = ModTools.Str(r, "notes");
            bool fits = ModTools.True(r, "fits");
            notes.Text = fits ? n : string.Format(T.Get("r3.no"), ModTools.Str(r, "why")) + (n != "" ? "  " + n : "");
            int yy = 0;
            foreach (var v in ModValue.ListFrom(r))
            {
                settings.Controls.Add(new Label { Text = v.Name, AutoSize = true, ForeColor = Look.Text, Location = new Point(0, yy + 4) });
                var vv = v;
                var c = v.Make(250, yy, Current(name, v), delegate (string nv)
                {
                    if (!chosen.ContainsKey(name)) chosen[name] = new Dictionary<string, string>();
                    chosen[name][vv.Name] = nv;
                });
                c.Enabled = fits;
                settings.Controls.Add(c);
                yy += 34;
            }
        }

        // Ticked and new, or already a mod with a setting changed here.
        bool WantsAdd(ListViewItem it, Dictionary<string, object> r)
        {
            if (!it.Checked || !ModTools.True(r, "fits")) return false;
            if (!ModTools.True(r, "added")) return true;
            string name = ModTools.Str(r, "name");
            foreach (var v in ModValue.ListFrom(r)) if (Current(name, v) != v.Value) return true;
            return false;
        }

        void Apply()
        {
            var adds = new List<Dictionary<string, object>>();
            foreach (ListViewItem it in list.Items)
            {
                var r = (Dictionary<string, object>)it.Tag;
                if (WantsAdd(it, r)) { adds.Add(r); continue; }
                if (it.Checked || !ModTools.True(r, "added")) continue;
                string dir = Path.Combine(P.Mods, ModTools.Str(r, "mod"));
                try
                {
                    if (Directory.Exists(dir) && ModTools.FromRpcs3(dir)) Directory.Delete(dir, true);
                    Changed++;
                    if (Code(r) > 0) CodeChanged = true;
                }
                catch (Exception ex) { state.Text = string.Format(T.Get("r3.fail"), ex.Message); return; }
            }
            if (adds.Count == 0) { Close(); return; }
            Busy(true, "r3.applying");
            AddNext(adds, 0);
        }

        void AddNext(List<Dictionary<string, object>> adds, int i)
        {
            if (i >= adds.Count) { Busy(false, null); Close(); return; }
            var r = adds[i];
            string name = ModTools.Str(r, "name");
            Dictionary<string, string> vals;
            chosen.TryGetValue(name, out vals);
            ModTools.Run(this, P, ModTools.AddArgs(P, name, vals), delegate (int code, string o, string e)
            {
                if (code != 0)
                {
                    Busy(false, null);
                    state.Text = string.Format(T.Get("r3.fail"), ModTools.LastLine(o, e));
                    return;
                }
                Changed++;
                if (Code(r) > 0) CodeChanged = true;
                AddNext(adds, i + 1);
            });
        }
    }

    // ---- Car stats (Mods page): the player's own car-stats mod, GT5\mods\car-stats\mod.json ------------------------
    // A car (its label, from mods\car_labels.txt, which the game writes once it has read its car database) and new
    // weight / power / torque / rev limit / drag / front weight / price: a number sets, "x1.5" multiplies, "+20" /
    // "-20" adds, empty keeps the game's. The game applies them as it reads the car (src\gt5_carstats.cpp). Saved
    // with no car, the mod still has the game write the car list at its next start. Fields this window does not show
    // (raw columns written into the mod.json by hand) are kept as they are when it saves.
    class CarStatsForm : Form
    {
        [DllImport("dwmapi.dll")] static extern int DwmSetWindowAttribute(IntPtr h, int attr, ref int v, int size);
        public const string ModName = "car-stats";
        static readonly string[] Fields = { "weight", "power", "torque", "rev_limit", "drag", "front_weight", "price" };
        static readonly string[] Names = { "cs.weight", "cs.power", "cs.torque", "cs.revlimit", "cs.drag", "cs.frontw", "cs.price" };
        const int N = 7;
        static readonly Regex Value = new Regex(@"^\s*((x|X|\*)?\d+(\.\d+)?|[+-]\d+(\.\d+)?)\s*$");
        readonly Paths P;
        readonly ComboBox car;
        readonly TextBox[] boxes = new TextBox[N];
        readonly ListView list;
        readonly Label state;
        readonly SortedDictionary<string, string[]> cars = new SortedDictionary<string, string[]>(StringComparer.Ordinal);
        readonly Dictionary<string, List<string>> others = new Dictionary<string, List<string>>(StringComparer.Ordinal);   // car -> "\"field\": value" this window does not show
        public bool Saved;

        public static string Dir(Paths p) { return Path.Combine(p.Mods, ModName); }

        public CarStatsForm(Paths p)
        {
            P = p;
            Text = T.Get("cs.title");
            ClientSize = new Size(920, 640);
            StartPosition = FormStartPosition.CenterParent;
            FormBorderStyle = FormBorderStyle.FixedSingle; MaximizeBox = false; MinimizeBox = false; ShowInTaskbar = false;
            BackColor = Look.Bg; ForeColor = Look.Text; Font = Look.F(10f, FontStyle.Regular);
            try { Icon = Icon.ExtractAssociatedIcon(Application.ExecutablePath); } catch { }
            int x = 20, y = 16;
            Controls.Add(new Label { Text = T.Get("cs.title"), Font = Look.F(14f, FontStyle.Bold), AutoSize = true, Location = new Point(x, y) });
            y += 40;
            var intro = new Label { Text = T.Get("cs.intro"), ForeColor = Look.Dim, Font = Look.F(9f, FontStyle.Regular), Location = new Point(x, y),
                                    MaximumSize = new Size(880, 0), AutoSize = true };
            Controls.Add(intro);
            y += intro.PreferredHeight + 12;

            var labels = LoadLabels();
            Controls.Add(new Label { Text = T.Get("cs.car"), AutoSize = true, Location = new Point(x, y + 4) });
            car = new ComboBox { DropDownStyle = ComboBoxStyle.DropDown, Location = new Point(x + 170, y), Width = 300, BackColor = Look.Panel, ForeColor = Look.Text,
                                 FlatStyle = FlatStyle.Flat, AutoCompleteMode = AutoCompleteMode.SuggestAppend, AutoCompleteSource = AutoCompleteSource.ListItems,
                                 MaxDropDownItems = 20 };
            if (labels.Count > 0) car.Items.Add("*");   // every car (src\gt5_carstats.cpp)
            car.Items.AddRange(labels.ToArray());
            Controls.Add(car);
            y += 32;
            if (labels.Count == 0)
            {
                var nl = new Label { Text = T.Get("cs.nolist"), ForeColor = Look.Dim, Font = Look.F(9f, FontStyle.Regular), Location = new Point(x + 170, y),
                                     MaximumSize = new Size(700, 0), AutoSize = true };
                Controls.Add(nl);
                y += nl.PreferredHeight + 6;
            }
            const int rows = 4;   // two columns of boxes: the first four fields, then the rest
            for (int i = 0; i < N; i++)
            {
                int bx = x + (i / rows) * 450, by = y + (i % rows) * 32;
                Controls.Add(new Label { Text = T.Get(Names[i]), AutoSize = true, Location = new Point(bx, by + 4) });
                boxes[i] = new TextBox { Location = new Point(bx + 170, by), Width = 120, BackColor = Look.Panel, ForeColor = Look.Text, BorderStyle = BorderStyle.FixedSingle,
                                         TabIndex = 10 + i };
                Controls.Add(boxes[i]);
            }
            y += rows * 32;
            var add = new FlatButton(T.Get("cs.add"), Look.Panel, Look.NavHot) { Location = new Point(x + 170, y + 2), Size = new Size(180, 32) };
            add.Click += delegate { AddCar(); };
            var del = new FlatButton(T.Get("cs.remove"), Look.Panel, Look.NavHot) { Location = new Point(x + 360, y + 2), Size = new Size(180, 32) };
            del.Click += delegate { RemoveCar(); };
            Controls.Add(add); Controls.Add(del);
            y += 44;
            list = new ListView { View = View.Details, FullRowSelect = true, HideSelection = false, MultiSelect = false,
                                  BackColor = Look.Panel, ForeColor = Look.Text, BorderStyle = BorderStyle.None,
                                  Location = new Point(x, y), Size = new Size(880, 576 - y) };
            int[] widths = { 90, 90, 105, 115, 85, 125, 100 };
            list.Columns.Add(T.Get("cs.car"), 170);
            for (int i = 0; i < N; i++) list.Columns.Add(T.Get(Names[i]), widths[i]);
            list.SelectedIndexChanged += delegate { ShowSelected(); };
            Controls.Add(list);
            state = new Label { ForeColor = Look.Dim, Font = Look.F(9f, FontStyle.Regular), AutoSize = false, Location = new Point(x, 588), Size = new Size(600, 40),
                                TextAlign = ContentAlignment.MiddleLeft };
            Controls.Add(state);
            var save = new FlatButton(T.Get("cs.save"), Look.Blue, Color.FromArgb(90, 160, 240)) { Location = new Point(640, 592), Size = new Size(120, 34) };
            save.Click += delegate { Save(); };
            var close = new FlatButton(T.Get("uw.close"), Look.Panel, Look.NavHot) { Location = new Point(780, 592), Size = new Size(120, 34) };
            close.Click += delegate { Close(); };
            Controls.Add(save); Controls.Add(close);
            LoadMod();
            Fill();
            Shown += delegate { try { int on = 1; DwmSetWindowAttribute(Handle, 20, ref on, 4); } catch { } };
        }

        List<string> LoadLabels()
        {
            var l = new List<string>();
            try
            {
                string f = Path.Combine(P.Mods, "car_labels.txt");
                if (File.Exists(f))
                    foreach (string line in File.ReadAllLines(f))
                        if (line.Trim() != "" && !line.StartsWith("#")) l.Add(line.Trim());
            }
            catch { }
            return l;
        }

        // The mod as saved: its "cars" part (values as the game reads them: a number, or "x1.5" / "+20" as text).
        void LoadMod()
        {
            try
            {
                string f = Path.Combine(Dir(P), "mod.json");
                if (!File.Exists(f)) return;
                var d = new JavaScriptSerializer().Deserialize<Dictionary<string, object>>(File.ReadAllText(f));
                object o;
                var c = d != null && d.TryGetValue("cars", out o) ? o as Dictionary<string, object> : null;
                if (c == null) return;
                foreach (var kv in c)
                {
                    var f3 = kv.Value as Dictionary<string, object>;
                    if (f3 == null) continue;
                    var v = new string[N];
                    for (int i = 0; i < N; i++)
                        v[i] = f3.TryGetValue(Fields[i], out o) && o != null ? Convert.ToString(o, CultureInfo.InvariantCulture) : "";
                    cars[kv.Key] = v;
                    var rest = new List<string>();
                    foreach (var fv in f3)
                        if (Array.IndexOf(Fields, fv.Key) < 0 && fv.Value != null)
                            rest.Add(Quote(fv.Key) + ": " + (fv.Value is string ? Quote((string)fv.Value) : Convert.ToString(fv.Value, CultureInfo.InvariantCulture)));
                    if (rest.Count > 0) others[kv.Key] = rest;
                }
            }
            catch (Exception e) { state.Text = e.Message; }
        }

        void Fill()
        {
            list.BeginUpdate();
            list.Items.Clear();
            foreach (var kv in cars)
            {
                var cells = new string[N + 1];
                cells[0] = kv.Key;
                for (int i = 0; i < N; i++) cells[i + 1] = Show(kv.Value[i]);
                list.Items.Add(new ListViewItem(cells) { Tag = kv.Key });
            }
            list.EndUpdate();
        }

        static string Show(string v) { return v == "" ? "-" : v; }
        static string Quote(string v) { return "\"" + v.Replace("\\", "\\\\").Replace("\"", "\\\"") + "\""; }

        void ShowSelected()
        {
            if (list.SelectedItems.Count == 0) return;
            string k = (string)list.SelectedItems[0].Tag;
            string[] v;
            if (!cars.TryGetValue(k, out v)) return;
            car.Text = k;
            for (int i = 0; i < N; i++) boxes[i].Text = v[i];
        }

        void AddCar()
        {
            string k = car.Text.Trim();
            if (k == "") { state.Text = T.Get("cs.pick"); return; }
            if (car.Items.Count > 0 && !car.Items.Contains(k)) { state.Text = string.Format(T.Get("cs.unknown"), k); return; }
            var v = new string[N];
            bool any = others.ContainsKey(k);
            for (int i = 0; i < N; i++)
            {
                v[i] = boxes[i].Text.Trim().Replace(',', '.');
                if (v[i] != "" && !Value.IsMatch(v[i])) { state.Text = string.Format(T.Get("cs.bad"), boxes[i].Text); return; }
                if (v[i].StartsWith("X") || v[i].StartsWith("*")) v[i] = "x" + v[i].Substring(1);
                if (v[i] != "") any = true;
            }
            if (!any) { state.Text = T.Get("cs.empty"); return; }
            cars[k] = v;
            Fill();
            state.Text = string.Format(T.Get("cs.added"), k);
        }

        void RemoveCar()
        {
            if (list.SelectedItems.Count == 0) { state.Text = T.Get("cs.pick"); return; }
            cars.Remove((string)list.SelectedItems[0].Tag);
            others.Remove((string)list.SelectedItems[0].Tag);
            Fill();
        }

        static string Num(string v)
        {
            // a plain number stays a number in mod.json; "x1.5" and "+20" are text
            double d;
            if (Regex.IsMatch(v, @"^\d+(\.\d+)?$") && double.TryParse(v, NumberStyles.Float, CultureInfo.InvariantCulture, out d))
                return d.ToString(CultureInfo.InvariantCulture);
            return "\"" + v + "\"";
        }

        void Save()
        {
            try
            {
                var sb = new StringBuilder();
                sb.Append("{\n  \"name\": \"" + ModName + "\",\n");
                sb.Append("  \"description\": \"Car stats set in the launcher (Mods > Car stats).\",\n");
                sb.Append("  \"default\": true,\n");
                sb.Append("  \"cars\": {");
                bool first = true;
                foreach (var kv in cars)
                {
                    var parts = new List<string>();
                    for (int i = 0; i < N; i++) if (kv.Value[i] != "") parts.Add("\"" + Fields[i] + "\": " + Num(kv.Value[i]));
                    List<string> rest;
                    if (others.TryGetValue(kv.Key, out rest)) parts.AddRange(rest);
                    sb.Append(first ? "\n" : ",\n");
                    sb.Append("    " + Quote(kv.Key) + ": {" + string.Join(", ", parts) + "}");
                    first = false;
                }
                sb.Append(cars.Count > 0 ? "\n  }\n}\n" : "}\n}\n");
                Directory.CreateDirectory(Dir(P));
                File.WriteAllText(Path.Combine(Dir(P), "mod.json"), sb.ToString(), new UTF8Encoding(false));
                Saved = true;
                state.Text = T.Get(cars.Count > 0 ? "cs.saved" : "cs.saved.none");
            }
            catch (Exception e) { state.Text = e.Message; }
        }
    }

    // ---- Event changes (Mods page): the player's own events mod, GT5\mods\event-changes\mod.json -------------------
    // Three numbers for every event of the game at once (src\gt5_modevents.cpp: the "*" entry of a mod's "events"
    // part): prize money, experience, laps. Whatever else the mod's "events" part holds (other fields of "*" and
    // entries for single event files, written by hand) is kept as it is when the window saves.
    class EventChangesForm : Form
    {
        [DllImport("dwmapi.dll")] static extern int DwmSetWindowAttribute(IntPtr h, int attr, ref int v, int size);
        public const string ModName = "event-changes";
        static readonly string[] Fields = { "prize", "experience", "laps" };
        static readonly string[] Names = { "ev.prize", "ev.exp", "ev.laps" };
        const int N = 3;
        static readonly Regex Value = new Regex(@"^\s*((x|X|\*)?\d+(\.\d+)?|[+-]\d+(\.\d+)?)\s*$");
        readonly Paths P;
        readonly TextBox[] boxes = new TextBox[N];
        readonly Label state;
        readonly List<string> rest = new List<string>();    // "*": the fields this window does not show, as "\"field\": value"
        readonly List<string> files = new List<string>();   // the entries for single event files, as "\"file\": {...}"
        public bool Saved;

        public static string Dir(Paths p) { return Path.Combine(p.Mods, ModName); }

        public EventChangesForm(Paths p)
        {
            P = p;
            Text = T.Get("ev.title");
            ClientSize = new Size(660, 360);
            StartPosition = FormStartPosition.CenterParent;
            FormBorderStyle = FormBorderStyle.FixedSingle; MaximizeBox = false; MinimizeBox = false; ShowInTaskbar = false;
            BackColor = Look.Bg; ForeColor = Look.Text; Font = Look.F(10f, FontStyle.Regular);
            try { Icon = Icon.ExtractAssociatedIcon(Application.ExecutablePath); } catch { }
            int x = 20, y = 16;
            Controls.Add(new Label { Text = T.Get("ev.title"), Font = Look.F(14f, FontStyle.Bold), AutoSize = true, Location = new Point(x, y) });
            y += 40;
            var intro = new Label { Text = T.Get("ev.intro"), ForeColor = Look.Dim, Font = Look.F(9f, FontStyle.Regular), Location = new Point(x, y),
                                    MaximumSize = new Size(620, 0), AutoSize = true };
            Controls.Add(intro);
            y += intro.PreferredHeight + 14;
            for (int i = 0; i < N; i++)
            {
                Controls.Add(new Label { Text = T.Get(Names[i]), AutoSize = true, Location = new Point(x, y + 4) });
                boxes[i] = new TextBox { Location = new Point(x + 170, y), Width = 120, BackColor = Look.Panel, ForeColor = Look.Text, BorderStyle = BorderStyle.FixedSingle,
                                         TabIndex = 10 + i };
                Controls.Add(boxes[i]);
                y += 32;
            }
            state = new Label { ForeColor = Look.Dim, Font = Look.F(9f, FontStyle.Regular), AutoSize = false, Location = new Point(x, ClientSize.Height - 52), Size = new Size(350, 40),
                                TextAlign = ContentAlignment.MiddleLeft };
            Controls.Add(state);
            var save = new FlatButton(T.Get("cs.save"), Look.Blue, Color.FromArgb(90, 160, 240)) { Location = new Point(380, ClientSize.Height - 48), Size = new Size(120, 34) };
            save.Click += delegate { Save(); };
            var close = new FlatButton(T.Get("uw.close"), Look.Panel, Look.NavHot) { Location = new Point(520, ClientSize.Height - 48), Size = new Size(120, 34) };
            close.Click += delegate { Close(); };
            Controls.Add(save); Controls.Add(close);
            LoadMod();
            Shown += delegate { try { int on = 1; DwmSetWindowAttribute(Handle, 20, ref on, 4); } catch { } };
        }

        static string Quote(string v) { return "\"" + v.Replace("\\", "\\\\").Replace("\"", "\\\"") + "\""; }
        static string Lit(object v) { return v is string ? Quote((string)v) : Convert.ToString(v, CultureInfo.InvariantCulture); }

        // The mod as saved: the "*" entry of its "events" part fills the boxes; the rest is kept for Save.
        void LoadMod()
        {
            try
            {
                string f = Path.Combine(Dir(P), "mod.json");
                if (!File.Exists(f)) return;
                var js = new JavaScriptSerializer();
                var d = js.Deserialize<Dictionary<string, object>>(File.ReadAllText(f));
                object o;
                var ev = d != null && d.TryGetValue("events", out o) ? o as Dictionary<string, object> : null;
                if (ev == null) return;
                foreach (var kv in ev)
                {
                    var fields = kv.Value as Dictionary<string, object>;
                    if (fields == null) continue;
                    if (kv.Key != "*") { files.Add(Quote(kv.Key) + ": " + js.Serialize(fields)); continue; }
                    foreach (var fv in fields)
                    {
                        if (fv.Value == null) continue;
                        int i = Array.IndexOf(Fields, fv.Key);
                        if (i >= 0) boxes[i].Text = Convert.ToString(fv.Value, CultureInfo.InvariantCulture);
                        else rest.Add(Quote(fv.Key) + ": " + Lit(fv.Value));
                    }
                }
            }
            catch (Exception e) { state.Text = e.Message; }
        }

        static string Num(string v)
        {
            // a plain number stays a number in mod.json; "x1.5" and "+2" are text
            double d;
            if (Regex.IsMatch(v, @"^\d+(\.\d+)?$") && double.TryParse(v, NumberStyles.Float, CultureInfo.InvariantCulture, out d))
                return d.ToString(CultureInfo.InvariantCulture);
            return "\"" + v + "\"";
        }

        void Save()
        {
            try
            {
                var parts = new List<string>();
                for (int i = 0; i < N; i++)
                {
                    string v = boxes[i].Text.Trim().Replace(',', '.');
                    if (v == "") continue;
                    if (!Value.IsMatch(v)) { state.Text = string.Format(T.Get("cs.bad"), boxes[i].Text); return; }
                    if (v.StartsWith("X") || v.StartsWith("*")) v = "x" + v.Substring(1);
                    parts.Add("\"" + Fields[i] + "\": " + Num(v));
                }
                bool shown = parts.Count > 0;
                parts.AddRange(rest);
                var entries = new List<string>();
                if (parts.Count > 0) entries.Add("    \"*\": {" + string.Join(", ", parts) + "}");
                foreach (string e in files) entries.Add("    " + e);
                var sb = new StringBuilder();
                sb.Append("{\n  \"name\": \"" + ModName + "\",\n");
                sb.Append("  \"description\": \"Event changes set in the launcher (Mods > Events).\",\n");
                sb.Append("  \"default\": true,\n");
                sb.Append("  \"events\": {" + (entries.Count > 0 ? "\n" + string.Join(",\n", entries) + "\n  " : "") + "}\n}\n");
                Directory.CreateDirectory(Dir(P));
                File.WriteAllText(Path.Combine(Dir(P), "mod.json"), sb.ToString(), new UTF8Encoding(false));
                Saved = true;
                state.Text = T.Get(shown ? "cs.saved" : "ev.saved.none");
            }
            catch (Exception e) { state.Text = e.Message; }
        }
    }

    // ---- Credits and levels (Mods page, under Save backups): GT5\scripts\save_edit.py -------------------------
    // "show --json" fills the three boxes; "set --credits N --aspec-level N --bspec-level N --json" backs the whole
    // save up (save_backup.py) and writes the numbers that differ. Only with the game closed.
    class SaveEditForm : Form
    {
        [DllImport("dwmapi.dll")] static extern int DwmSetWindowAttribute(IntPtr h, int attr, ref int v, int size);
        static readonly string[] Keys = { "credits", "aspec_level", "bspec_level" };
        static readonly string[] Args = { "--credits", "--aspec-level", "--bspec-level" };
        static readonly string[] Names = { "se.credits", "se.aspec", "se.bspec" };
        static readonly int[] Limit = { 20000000, 40, 40 };
        const int N = 3;
        readonly Paths P;
        readonly Func<bool> gameRunning;
        readonly TextBox[] boxes = new TextBox[N];
        readonly Label state;
        readonly FlatButton save;
        bool busy;

        public SaveEditForm(Paths p, Func<bool> running)
        {
            P = p; gameRunning = running;
            Text = T.Get("se.title");
            ClientSize = new Size(660, 340);
            StartPosition = FormStartPosition.CenterParent;
            FormBorderStyle = FormBorderStyle.FixedSingle; MaximizeBox = false; MinimizeBox = false; ShowInTaskbar = false;
            BackColor = Look.Bg; ForeColor = Look.Text; Font = Look.F(10f, FontStyle.Regular);
            try { Icon = Icon.ExtractAssociatedIcon(Application.ExecutablePath); } catch { }
            int x = 20, y = 16;
            Controls.Add(new Label { Text = T.Get("se.title"), Font = Look.F(14f, FontStyle.Bold), AutoSize = true, Location = new Point(x, y) });
            y += 40;
            var intro = new Label { Text = T.Get("se.intro"), ForeColor = Look.Dim, Font = Look.F(9f, FontStyle.Regular), Location = new Point(x, y),
                                    MaximumSize = new Size(620, 0), AutoSize = true };
            Controls.Add(intro);
            y += intro.PreferredHeight + 14;
            for (int i = 0; i < N; i++)
            {
                Controls.Add(new Label { Text = T.Get(Names[i]), AutoSize = true, Location = new Point(x, y + 4) });
                boxes[i] = new TextBox { Location = new Point(x + 170, y), Width = 120, BackColor = Look.Panel, ForeColor = Look.Text, BorderStyle = BorderStyle.FixedSingle,
                                         TabIndex = 10 + i, Enabled = false };
                Controls.Add(boxes[i]);
                y += 32;
            }
            state = new Label { ForeColor = Look.Dim, Font = Look.F(9f, FontStyle.Regular), AutoSize = false, Location = new Point(x, ClientSize.Height - 52), Size = new Size(350, 40),
                                TextAlign = ContentAlignment.MiddleLeft };
            Controls.Add(state);
            save = new FlatButton(T.Get("cs.save"), Look.Blue, Color.FromArgb(90, 160, 240)) { Location = new Point(380, ClientSize.Height - 48), Size = new Size(120, 34), Enabled = false };
            save.Click += delegate { Save(); };
            var close = new FlatButton(T.Get("uw.close"), Look.Panel, Look.NavHot) { Location = new Point(520, ClientSize.Height - 48), Size = new Size(120, 34) };
            close.Click += delegate { Close(); };
            Controls.Add(save); Controls.Add(close);
            Shown += delegate { try { int on = 1; DwmSetWindowAttribute(Handle, 20, ref on, 4); } catch { } ReadSave(); };
        }

        string Why(Dictionary<string, object> r, string o, string e)
        {
            string why = ModTools.Str(r, "why");
            if (why == "nosave") return T.Get("save.nosave");
            if (why == "game") return T.Get("fail.game");
            if (why == "layout" || why == "many") return T.Get("se.layout");
            return string.Format(T.Get("se.fail"), r != null ? ModTools.Str(r, "text") : ModTools.LastLine(o, e));
        }

        void Fill(Dictionary<string, object> r)
        {
            for (int i = 0; i < N; i++) { boxes[i].Text = ModTools.Str(r, Keys[i]); boxes[i].Enabled = true; }
            save.Enabled = true;
        }

        void ReadSave()
        {
            state.Text = T.Get("se.wait");
            ModTools.Run(this, P, new List<string> { ModTools.SaveEditTool(P), "show", "--json" }, delegate (int code, string o, string e)
            {
                var r = ModTools.Json(o);
                if (code != 0 || r == null || !ModTools.True(r, "ok")) { state.Text = Why(r, o, e); return; }
                Fill(r);
                state.Text = "";
            });
        }

        void Save()
        {
            if (busy) return;
            if (gameRunning != null && gameRunning()) { state.Text = T.Get("fail.game"); return; }
            var a = new List<string> { ModTools.SaveEditTool(P), "set", "--json" };
            for (int i = 0; i < N; i++)
            {
                string v = boxes[i].Text.Trim().Replace(",", "").Replace(".", "").Replace(" ", "");
                long n;
                if (!long.TryParse(v, NumberStyles.None, CultureInfo.InvariantCulture, out n) || n > Limit[i])
                {
                    state.Text = string.Format(T.Get("se.bad"), boxes[i].Text, Limit[i].ToString("N0", CultureInfo.InvariantCulture));
                    return;
                }
                a.Add(Args[i]); a.Add(n.ToString(CultureInfo.InvariantCulture));
            }
            busy = true;
            state.Text = T.Get("se.saving");
            ModTools.Run(this, P, a, delegate (int code, string o, string e)
            {
                busy = false;
                var r = ModTools.Json(o);
                if (code != 0 || r == null || !ModTools.True(r, "ok")) { state.Text = Why(r, o, e); return; }
                Fill(r);
                string zip = ModTools.Str(r, "backup");
                state.Text = zip == "" ? T.Get("se.same") : string.Format(T.Get("se.saved"), zip);
            });
        }
    }

    // ---- Garage and gifts (Mods page, Save backups): scripts\save_edit.py's garage commands --------------------------
    // The garage's cars (take one out), the gifts waiting in GT Mode (one more of a paint item; take out a car coupon or
    // a paint item), and a car added by its label from the game's own car list, as a Special Car Coupon in Gifts.
    // save_edit.py backs the whole save up before every change and refuses while the game runs; the window checks too.
    class GarageForm : Form
    {
        [DllImport("dwmapi.dll")] static extern int DwmSetWindowAttribute(IntPtr h, int attr, ref int v, int size);
        readonly Paths P;
        readonly Func<bool> gameRunning;
        readonly ListView cars, gifts, pick;
        readonly TextBox find;
        readonly NumericUpDown count;
        readonly FlatButton removeCar, more, removeGift, selectAll, add;
        readonly Label state;
        readonly List<string> labels = new List<string>();
        bool busy, labelsOk, giftsMoved;

        public GarageForm(Paths p, Func<bool> running)
        {
            P = p; gameRunning = running;
            Text = T.Get("ge.title");
            ClientSize = new Size(900, 700);
            StartPosition = FormStartPosition.CenterParent;
            FormBorderStyle = FormBorderStyle.FixedSingle; MaximizeBox = false; MinimizeBox = false; ShowInTaskbar = false;
            BackColor = Look.Bg; ForeColor = Look.Text; Font = Look.F(10f, FontStyle.Regular);
            try { Icon = Icon.ExtractAssociatedIcon(Application.ExecutablePath); } catch { }
            int x = 20, y = 16;
            Controls.Add(new Label { Text = T.Get("ge.title"), Font = Look.F(14f, FontStyle.Bold), AutoSize = true, Location = new Point(x, y) });
            y += 40;
            var intro = new Label { Text = T.Get("ge.intro"), ForeColor = Look.Dim, Font = Look.F(9f, FontStyle.Regular), Location = new Point(x, y),
                                    MaximumSize = new Size(860, 0), AutoSize = true };
            Controls.Add(intro);
            y += intro.PreferredHeight + 12;
            Controls.Add(new Label { Text = T.Get("ge.cars"), Font = Look.F(10.5f, FontStyle.Bold), AutoSize = true, Location = new Point(x, y) });
            Controls.Add(new Label { Text = T.Get("ge.gifts"), Font = Look.F(10.5f, FontStyle.Bold), AutoSize = true, Location = new Point(460, y) });
            y += 26;
            cars = NewList(x, y, 420, 210);
            cars.Columns.Add("", 60); cars.Columns.Add("", 230); cars.Columns.Add("", 110);
            cars.SelectedIndexChanged += delegate { Buttons(); };
            gifts = NewList(460, y, 420, 210);
            gifts.Columns.Add("", 60); gifts.Columns.Add("", 340);
            gifts.MultiSelect = true;
            // One event for every row that changes: thousands at once with Select all, so the buttons follow once, after them.
            gifts.SelectedIndexChanged += delegate
            {
                if (giftsMoved) return;
                giftsMoved = true;
                BeginInvoke((MethodInvoker)delegate
                {
                    giftsMoved = false;
                    Buttons();
                    int n = gifts.SelectedItems.Count;
                    if (!busy && n > 1) state.Text = string.Format(T.Get("ge.giftsel"), n);
                });
            };
            gifts.KeyDown += delegate (object o, KeyEventArgs e)
            {
                if (e.Control && e.KeyCode == Keys.A) { SelectAllGifts(); e.Handled = e.SuppressKeyPress = true; }
                else if (e.KeyCode == Keys.Delete && removeGift.Enabled) { RemoveGift(); e.Handled = true; }
            };
            y += 218;
            removeCar = new FlatButton(T.Get("ge.remove"), Look.Panel, Look.NavHot) { Location = new Point(x, y), Size = new Size(220, 32), Enabled = false };
            removeCar.Click += delegate { RemoveCar(); };
            selectAll = new FlatButton(T.Get("ge.selall"), Look.Panel, Look.NavHot) { Location = new Point(460, y), Size = new Size(130, 32), Font = Look.F(9f, FontStyle.Regular), Enabled = false };
            selectAll.Click += delegate { SelectAllGifts(); };
            more = new FlatButton(T.Get("ge.more"), Look.Panel, Look.NavHot) { Location = new Point(596, y), Size = new Size(110, 32), Font = Look.F(9f, FontStyle.Regular), Enabled = false };
            more.Click += delegate { MorePaint(); };
            removeGift = new FlatButton(T.Get("ge.giftrm"), Look.Panel, Look.NavHot) { Location = new Point(712, y), Size = new Size(168, 32), Font = Look.F(9f, FontStyle.Regular), Enabled = false };
            removeGift.Click += delegate { RemoveGift(); };
            Controls.Add(removeCar); Controls.Add(selectAll); Controls.Add(more); Controls.Add(removeGift);
            y += 46;
            Controls.Add(new Label { Text = T.Get("ge.add"), Font = Look.F(10.5f, FontStyle.Bold), AutoSize = true, Location = new Point(x, y) });
            y += 28;
            Controls.Add(new Label { Text = T.Get("ge.find"), AutoSize = true, Location = new Point(x, y + 3) });
            find = new TextBox { Location = new Point(x + 140, y), Width = 280, BackColor = Look.Panel, ForeColor = Look.Text, BorderStyle = BorderStyle.FixedSingle, Enabled = false };
            find.TextChanged += delegate { FillPick(); };
            Controls.Add(find);
            Controls.Add(new Label { Text = T.Get("ge.count"), AutoSize = true, Location = new Point(460, y + 3) });
            count = new NumericUpDown { Location = new Point(600, y), Width = 70, Minimum = 1, Maximum = 10, Value = 1, BackColor = Look.Panel, ForeColor = Look.Text, Enabled = false };
            Controls.Add(count);
            y += 32;
            pick = NewList(x, y, 420, 120);
            pick.Columns.Add("", 390);
            pick.SelectedIndexChanged += delegate { Buttons(); };
            add = new FlatButton(T.Get("ge.addbtn"), Look.Blue, Color.FromArgb(90, 160, 240)) { Location = new Point(460, y), Size = new Size(200, 34), Enabled = false };
            add.Click += delegate { AddCar(); };
            Controls.Add(add);
            state = new Label { ForeColor = Look.Text, Font = Look.F(9f, FontStyle.Regular), AutoSize = false, Location = new Point(x, ClientSize.Height - 56), Size = new Size(720, 46),
                                TextAlign = ContentAlignment.MiddleLeft };
            Controls.Add(state);
            var close = new FlatButton(T.Get("uw.close"), Look.Panel, Look.NavHot) { Location = new Point(760, ClientSize.Height - 48), Size = new Size(120, 34) };
            close.Click += delegate { Close(); };
            Controls.Add(close);
            Shown += delegate { try { int on = 1; DwmSetWindowAttribute(Handle, 20, ref on, 4); } catch { } ReadGarage(null); };
        }

        ListView NewList(int x, int y, int w, int h)
        {
            var l = new ListView { View = View.Details, HeaderStyle = ColumnHeaderStyle.None, FullRowSelect = true, HideSelection = false, MultiSelect = false,
                                   BackColor = Look.Panel, ForeColor = Look.Text, BorderStyle = BorderStyle.None, Location = new Point(x, y), Size = new Size(w, h) };
            Controls.Add(l);
            return l;
        }

        static Dictionary<string, object> Picked(ListView l) { return l.SelectedItems.Count == 1 ? l.SelectedItems[0].Tag as Dictionary<string, object> : null; }

        // The selected gifts that can be taken out: car coupons and paint items (anything else is left to the game).
        List<Dictionary<string, object>> PickedGifts()
        {
            var list = new List<Dictionary<string, object>>();
            foreach (ListViewItem it in gifts.SelectedItems)
            {
                var g = it.Tag as Dictionary<string, object>;
                string kind = g == null ? "" : ModTools.Str(g, "kind");
                if (kind == "paint" || kind == "car") list.Add(g);
            }
            return list;
        }

        void SelectAllGifts()
        {
            if (busy) return;
            gifts.BeginUpdate();
            foreach (ListViewItem it in gifts.Items) it.Selected = true;
            gifts.EndUpdate();
            gifts.Focus();
        }

        // Gift numbers as save_edit.py's --ids takes them: 3,7-900 (thousands of numbers would not fit a command line).
        static string Ids(List<Dictionary<string, object>> list)
        {
            var n = new List<int>();
            foreach (var g in list) { int v; if (int.TryParse(ModTools.Str(g, "id"), NumberStyles.None, CultureInfo.InvariantCulture, out v)) n.Add(v); }
            n.Sort();
            var sb = new StringBuilder();
            for (int i = 0; i < n.Count; )
            {
                int j = i;
                while (j + 1 < n.Count && n[j + 1] == n[j] + 1) j++;
                if (sb.Length > 0) sb.Append(',');
                sb.Append(n[i].ToString(CultureInfo.InvariantCulture));
                if (j > i) sb.Append('-').Append(n[j].ToString(CultureInfo.InvariantCulture));
                i = j + 1;
            }
            return sb.ToString();
        }

        void Buttons()
        {
            var c = Picked(cars);
            removeCar.Enabled = !busy && c != null && !ModTools.True(c, "in_use") && !ModTools.True(c, "friend") && cars.Items.Count > 1;
            var g = Picked(gifts);
            more.Enabled = !busy && g != null && ModTools.Str(g, "kind") == "paint";
            removeGift.Enabled = !busy && PickedGifts().Count > 0;
            selectAll.Enabled = !busy && gifts.Items.Count > 0;
            find.Enabled = count.Enabled = labelsOk && !busy;
            add.Enabled = !busy && labelsOk && pick.SelectedItems.Count == 1;
        }

        string Why(Dictionary<string, object> r, string o, string e)
        {
            switch (ModTools.Str(r, "why"))
            {
                case "nosave": return T.Get("save.nosave");
                case "game": return T.Get("fail.game");
                case "layout": case "many": case "check": return T.Get("se.layout");
                case "cars": return T.Get("ge.nocars");
                case "label": case "nothing": return T.Get("ge.nolabel");
                case "in_use": return T.Get("ge.inuse");
                case "last": return T.Get("ge.last");
                case "full": return T.Get("ge.full");
            }
            return string.Format(T.Get("se.fail"), r != null ? ModTools.Str(r, "text") : ModTools.LastLine(o, e));
        }

        // The garage and the gifts as the save has them now; then (once) the game's car list for Add a car.
        void ReadGarage(string after)
        {
            busy = true; Buttons();
            if (after == null) state.Text = T.Get("se.wait");
            ModTools.Run(this, P, new List<string> { ModTools.SaveEditTool(P), "garage", "--json" }, delegate (int code, string o, string e)
            {
                busy = false;
                var r = ModTools.Json(o);
                if (code != 0 || r == null || !ModTools.True(r, "ok")) { state.Text = Why(r, o, e); Buttons(); return; }
                cars.BeginUpdate(); cars.Items.Clear();
                foreach (var c in ModTools.Rows(r, "cars"))
                {
                    string name = ModTools.Str(c, "name");
                    if (name == "") name = ModTools.Str(c, "name_jp");
                    if (name == "") name = ModTools.Str(c, "code");
                    var it = new ListViewItem(ModTools.Str(c, "id"));
                    it.SubItems.Add(ModTools.True(c, "in_use") ? name + " " + T.Get("ge.drive") : name);
                    it.SubItems.Add(ModTools.Str(c, "colour"));
                    it.Tag = c;
                    cars.Items.Add(it);
                }
                cars.EndUpdate();
                gifts.BeginUpdate(); gifts.Items.Clear();
                foreach (var g in ModTools.Rows(r, "gifts"))
                {
                    string kind = ModTools.Str(g, "kind");
                    string what = kind == "car" ? string.Format(T.Get("ge.coupon"), ModTools.Str(g, "code"))
                                : kind == "paint" ? string.Format(T.Get("ge.paint"), ModTools.Str(g, "name")) : T.Get("ge.other");
                    var it = new ListViewItem(ModTools.Str(g, "id"));
                    it.SubItems.Add(what);
                    it.Tag = g;
                    gifts.Items.Add(it);
                }
                gifts.EndUpdate();
                state.Text = after ?? "";
                Buttons();
                if (!labelsOk) ReadLabels();
            });
        }

        void ReadLabels()
        {
            ModTools.Run(this, P, new List<string> { ModTools.SaveEditTool(P), "cars", "--json" }, delegate (int code, string o, string e)
            {
                var r = ModTools.Json(o);
                if (code != 0 || r == null || !ModTools.True(r, "ok")) { if (state.Text == "") state.Text = Why(r, o, e); return; }
                labels.Clear();
                foreach (var c in ModTools.Rows(r, "cars")) { string l = ModTools.Str(c, "label"); if (l != "") labels.Add(l); }
                labelsOk = labels.Count > 0;
                FillPick();
            });
        }

        // The game's car labels that hold what is typed (at most 500 shown).
        void FillPick()
        {
            string want = find.Text.Trim().ToLowerInvariant();
            pick.BeginUpdate(); pick.Items.Clear();
            foreach (string l in labels)
            {
                if (want != "" && l.IndexOf(want, StringComparison.OrdinalIgnoreCase) < 0) continue;
                pick.Items.Add(new ListViewItem(l));
                if (pick.Items.Count >= 500) break;
            }
            pick.EndUpdate();
            Buttons();
        }

        // One change to the save (save_edit.py backs it up first), then the lists read again.
        void Change(List<string> args, bool car)
        {
            if (busy) return;
            if (gameRunning != null && gameRunning()) { state.Text = T.Get("fail.game"); return; }
            busy = true; Buttons();
            state.Text = T.Get("se.saving");
            var a = new List<string> { ModTools.SaveEditTool(P) };
            a.AddRange(args);
            a.Add("--json");
            ModTools.Run(this, P, a, delegate (int code, string o, string e)
            {
                busy = false;
                var r = ModTools.Json(o);
                if (code != 0 || r == null || !ModTools.True(r, "ok")) { state.Text = Why(r, o, e); Buttons(); return; }
                string said = string.Format(T.Get(car ? "ge.addsaved" : "se.saved"), ModTools.Str(r, "backup"));
                if (ModTools.Str(r, "second_copy") == "left") said += " " + T.Get("ge.left");
                ReadGarage(said);
            });
        }

        bool Ask(string text)
        {
            return MessageBox.Show(this, text, T.Get("ge.title"), MessageBoxButtons.YesNo, MessageBoxIcon.None) == DialogResult.Yes;
        }

        void RemoveCar()
        {
            var c = Picked(cars);
            if (c == null || !removeCar.Enabled) return;
            string id = ModTools.Str(c, "id"), name = ModTools.Str(c, "name");
            if (!Ask(string.Format(T.Get("ge.remove.ask"), id, name))) return;
            Change(new List<string> { "remove-car", "--id", id }, false);
        }

        void MorePaint()
        {
            var g = Picked(gifts);
            if (g == null || ModTools.Str(g, "kind") != "paint") return;
            Change(new List<string> { "add-paint", "--gift", ModTools.Str(g, "id") }, false);
        }

        void RemoveGift()
        {
            var list = PickedGifts();
            if (busy || list.Count == 0) return;
            if (list.Count > 1)
            {
                int coupons = 0;
                foreach (var x in list) if (ModTools.Str(x, "kind") == "car") coupons++;
                if (!Ask(string.Format(T.Get("ge.gifts.ask"), list.Count, coupons))) return;
                Change(new List<string> { "remove-gift", "--ids", Ids(list) }, false);
                return;
            }
            var g = list[0];
            string kind = ModTools.Str(g, "kind"), id = ModTools.Str(g, "id");
            if (!Ask(string.Format(T.Get("ge.gift.ask"), id, kind == "car" ? ModTools.Str(g, "code") : ModTools.Str(g, "name")))) return;
            Change(new List<string> { "remove-gift", "--id", id }, false);
        }

        void AddCar()
        {
            if (pick.SelectedItems.Count != 1) { state.Text = T.Get("ge.nolabel"); return; }
            string label = pick.SelectedItems[0].Text;
            if (!labels.Contains(label)) { state.Text = T.Get("ge.nolabel"); return; }
            Change(new List<string> { "add-car", "--label", label, "--count", ((int)count.Value).ToString(CultureInfo.InvariantCulture) }, true);
        }
    }

    // ---- B-Spec drivers (Mods page, Save backups): scripts\save_edit.py's drivers and name-drivers --------------------
    // One box for each driver in the team. Save sends only the names that differ; the script backs the save up first.
    class DriversForm : Form
    {
        [DllImport("dwmapi.dll")] static extern int DwmSetWindowAttribute(IntPtr h, int attr, ref int v, int size);
        const int Rows = 6;                                   // the places in the game's team
        readonly Paths P;
        readonly Func<bool> gameRunning;
        readonly Label[] place = new Label[Rows];
        readonly TextBox[] box = new TextBox[Rows];
        readonly string[] number = new string[Rows], saved = new string[Rows];
        readonly Label state;
        readonly FlatButton save;
        int count;
        bool busy;

        public DriversForm(Paths p, Func<bool> running)
        {
            P = p; gameRunning = running;
            Text = T.Get("dn.title");
            StartPosition = FormStartPosition.CenterParent;
            FormBorderStyle = FormBorderStyle.FixedSingle; MaximizeBox = false; MinimizeBox = false; ShowInTaskbar = false;
            BackColor = Look.Bg; ForeColor = Look.Text; Font = Look.F(10f, FontStyle.Regular);
            try { Icon = Icon.ExtractAssociatedIcon(Application.ExecutablePath); } catch { }
            int x = 20, y = 16;
            Controls.Add(new Label { Text = T.Get("dn.title"), Font = Look.F(14f, FontStyle.Bold), AutoSize = true, Location = new Point(x, y) });
            y += 40;
            var intro = new Label { Text = string.Format(T.Get("dn.intro"), 24), ForeColor = Look.Dim, Font = Look.F(9f, FontStyle.Regular), Location = new Point(x, y),
                                    MaximumSize = new Size(520, 0), AutoSize = true };
            Controls.Add(intro);
            y += intro.PreferredHeight + 14;
            for (int i = 0; i < Rows; i++)
            {
                place[i] = new Label { AutoSize = false, Location = new Point(x, y), Size = new Size(30, 26), TextAlign = ContentAlignment.MiddleLeft, Visible = false };
                box[i] = new TextBox { Location = new Point(x + 34, y), Width = 300, MaxLength = 24, BackColor = Look.Panel, ForeColor = Look.Text, BorderStyle = BorderStyle.FixedSingle, Visible = false };
                box[i].TextChanged += delegate { if (!busy) { state.Text = ""; Draw(); } };
                Controls.Add(place[i]); Controls.Add(box[i]);
                y += 34;
            }
            y += 8;
            ClientSize = new Size(560, y + 100);
            state = new Label { ForeColor = Look.Text, Font = Look.F(9f, FontStyle.Regular), AutoSize = false, Location = new Point(x, y), Size = new Size(520, 44), TextAlign = ContentAlignment.MiddleLeft };
            Controls.Add(state);
            save = new FlatButton(T.Get("cs.save"), Look.Blue, Color.FromArgb(90, 160, 240)) { Location = new Point(290, y + 52), Size = new Size(120, 34), Enabled = false };
            save.Click += delegate { Save(); };
            var close = new FlatButton(T.Get("uw.close"), Look.Panel, Look.NavHot) { Location = new Point(420, y + 52), Size = new Size(120, 34) };
            close.Click += delegate { Close(); };
            Controls.Add(save); Controls.Add(close);
            Shown += delegate { try { int on = 1; DwmSetWindowAttribute(Handle, 20, ref on, 4); } catch { } ReadSave(); };
        }

        void Draw()
        {
            bool differs = false;
            for (int i = 0; i < Rows; i++)
            {
                place[i].Visible = box[i].Visible = i < count;
                box[i].Enabled = !busy;
                if (i < count && box[i].Text.Trim() != saved[i]) differs = true;
            }
            save.Enabled = !busy && differs;
        }

        void Fill(Dictionary<string, object> r)
        {
            count = 0;
            foreach (var d in ModTools.Rows(r, "drivers"))
            {
                if (count == Rows) break;
                number[count] = ModTools.Str(d, "n");
                place[count].Text = number[count];
                box[count].Text = saved[count] = ModTools.Str(d, "name");
                count++;
            }
        }

        string Why(Dictionary<string, object> r, string o, string e)
        {
            switch (ModTools.Str(r, "why"))
            {
                case "nosave": return T.Get("save.nosave");
                case "game": return T.Get("fail.game");
                case "layout": case "many": return T.Get("se.layout");
            }
            return string.Format(T.Get("se.fail"), r != null ? ModTools.Str(r, "text") : ModTools.LastLine(o, e));
        }

        void ReadSave()
        {
            busy = true; Draw();
            state.Text = T.Get("se.wait");
            ModTools.Run(this, P, new List<string> { ModTools.SaveEditTool(P), "drivers", "--json" }, delegate (int code, string o, string e)
            {
                var r = ModTools.Json(o);
                if (code != 0 || r == null || !ModTools.True(r, "ok")) state.Text = Why(r, o, e);
                else { Fill(r); state.Text = count > 0 ? "" : T.Get("dn.none"); }
                busy = false; Draw();
            });
        }

        void Save()
        {
            if (busy) return;
            if (gameRunning != null && gameRunning()) { state.Text = T.Get("fail.game"); return; }
            var a = new List<string> { ModTools.SaveEditTool(P), "name-drivers", "--json" };
            for (int i = 0; i < count; i++)
            {
                string name = box[i].Text.Trim();
                if (name == "") { state.Text = T.Get("dn.empty"); return; }
                if (name != saved[i]) { a.Add("--name"); a.Add(number[i] + "=" + name); }
            }
            busy = true; Draw();
            state.Text = T.Get("se.saving");
            ModTools.Run(this, P, a, delegate (int code, string o, string e)
            {
                var r = ModTools.Json(o);
                if (code != 0 || r == null || !ModTools.True(r, "ok")) { state.Text = Why(r, o, e); busy = false; Draw(); return; }
                Fill(r);
                string zip = ModTools.Str(r, "backup");
                state.Text = zip == "" ? T.Get("dn.same") : string.Format(T.Get("se.saved"), zip);
                if (ModTools.Str(r, "second_copy") == "left") state.Text += " " + T.Get("ge.left");
                busy = false; Draw();
            });
        }
    }

    // ---- Licences (Mods page, Save backups): scripts\save_edit.py's licences and set-licences ------------------------
    // Six licences of ten tests. A click on a test goes not done > bronze > silver > gold > not done; the lists set a
    // whole licence, or everything. Nothing is written before Save, which sends only the tests that differ; the script
    // backs the whole save up first. The prize cars and the next licence's opening are left to the game.
    class LicencesForm : Form
    {
        [DllImport("dwmapi.dll")] static extern int DwmSetWindowAttribute(IntPtr h, int attr, ref int v, int size);
        static readonly string[] Names = { "B", "A", "IC", "IB", "IA", "S" };
        static readonly string[] Medals = { "none", "bronze", "silver", "gold" };
        static readonly string[] MedalText = { "lc.none", "lc.bronze", "lc.silver", "lc.gold" };
        static readonly Color[] Back = { Look.Panel, Color.FromArgb(150, 92, 48), Color.FromArgb(176, 182, 192), Color.FromArgb(222, 184, 64) };
        static readonly Color[] Fore = { Look.Dim, Color.FromArgb(255, 244, 232), Color.FromArgb(20, 22, 30), Color.FromArgb(20, 22, 30) };
        const int L = 6, N = 10;
        readonly Paths P;
        readonly Func<bool> gameRunning;
        readonly FlatButton[,] cells = new FlatButton[L, N];
        readonly int[,] now = new int[L, N], saved = new int[L, N];
        readonly ComboBox[] whole = new ComboBox[L + 1];      // the last one sets every licence
        readonly Label state;
        readonly FlatButton save;
        bool busy, ok, quiet;

        public LicencesForm(Paths p, Func<bool> running)
        {
            P = p; gameRunning = running;
            Text = T.Get("lc.title");
            ClientSize = new Size(940, 470);
            StartPosition = FormStartPosition.CenterParent;
            FormBorderStyle = FormBorderStyle.FixedSingle; MaximizeBox = false; MinimizeBox = false; ShowInTaskbar = false;
            BackColor = Look.Bg; ForeColor = Look.Text; Font = Look.F(10f, FontStyle.Regular);
            try { Icon = Icon.ExtractAssociatedIcon(Application.ExecutablePath); } catch { }
            int x = 20, y = 16;
            Controls.Add(new Label { Text = T.Get("lc.title"), Font = Look.F(14f, FontStyle.Bold), AutoSize = true, Location = new Point(x, y) });
            y += 40;
            var intro = new Label { Text = T.Get("lc.intro"), ForeColor = Look.Dim, Font = Look.F(9f, FontStyle.Regular), Location = new Point(x, y),
                                    MaximumSize = new Size(900, 0), AutoSize = true };
            Controls.Add(intro);
            y += intro.PreferredHeight + 12;
            const int cw = 68, left = 60;
            for (int t = 0; t < N; t++)
                Controls.Add(new Label { Text = (t + 1).ToString(CultureInfo.InvariantCulture), ForeColor = Look.Dim, Font = Look.F(9f, FontStyle.Regular), AutoSize = false,
                                         Location = new Point(left + t * cw, y), Size = new Size(cw - 4, 18), TextAlign = ContentAlignment.MiddleCenter });
            y += 20;
            for (int c = 0; c < L; c++)
            {
                Controls.Add(new Label { Text = Names[c], Font = Look.F(10.5f, FontStyle.Bold), AutoSize = true, Location = new Point(x, y + 5) });
                for (int t = 0; t < N; t++)
                {
                    int cc = c, tt = t;
                    var b = new FlatButton("", Look.Panel, Look.NavHot) { Location = new Point(left + t * cw, y), Size = new Size(cw - 4, 30), Font = Look.F(8.5f, FontStyle.Regular),
                                                                          Enabled = false, TabStop = true };
                    b.Click += delegate { if (busy || !ok) return; now[cc, tt] = (now[cc, tt] + 1) % Medals.Length; Draw(); state.Text = ""; };
                    cells[c, t] = b;
                    Controls.Add(b);
                }
                whole[c] = NewList(left + N * cw + 8, y + 2, "lc.row", c);
                y += 36;
            }
            y += 4;
            Controls.Add(new Label { Text = T.Get("lc.everything"), AutoSize = false, Location = new Point(left + N * cw - 300, y), Size = new Size(296, 28), TextAlign = ContentAlignment.MiddleRight });
            whole[L] = NewList(left + N * cw + 8, y + 2, "lc.every", -1);
            y += 44;
            if (y + 58 > ClientSize.Height) ClientSize = new Size(ClientSize.Width, y + 58);      // a longer text in another language
            state = new Label { ForeColor = Look.Text, Font = Look.F(9f, FontStyle.Regular), AutoSize = false, Location = new Point(x, ClientSize.Height - 54), Size = new Size(630, 44),
                                TextAlign = ContentAlignment.MiddleLeft };
            Controls.Add(state);
            save = new FlatButton(T.Get("cs.save"), Look.Blue, Color.FromArgb(90, 160, 240)) { Location = new Point(670, ClientSize.Height - 48), Size = new Size(120, 34), Enabled = false };
            save.Click += delegate { Save(); };
            var close = new FlatButton(T.Get("uw.close"), Look.Panel, Look.NavHot) { Location = new Point(800, ClientSize.Height - 48), Size = new Size(120, 34) };
            close.Click += delegate { Close(); };
            Controls.Add(save); Controls.Add(close);
            Draw();
            Shown += delegate { try { int on = 1; DwmSetWindowAttribute(Handle, 20, ref on, 4); } catch { } ReadSave(); };
        }

        // A list that sets one licence's ten tests (c), or every licence's (c = -1), then shows its own name again.
        ComboBox NewList(int x, int y, string title, int c)
        {
            var cb = new ComboBox { DropDownStyle = ComboBoxStyle.DropDownList, FlatStyle = FlatStyle.Flat, BackColor = Look.Panel, ForeColor = Look.Text, Location = new Point(x, y), Width = 172,
                                    Font = Look.F(9f, FontStyle.Regular), Enabled = false };
            cb.Items.Add(T.Get(title));
            foreach (string m in MedalText) cb.Items.Add(T.Get(m));
            cb.SelectedIndex = 0;
            cb.SelectedIndexChanged += delegate
            {
                int m = cb.SelectedIndex - 1;
                if (quiet || m < 0) return;
                if (!busy && ok)
                {
                    for (int l = 0; l < L; l++) if (c < 0 || l == c) for (int t = 0; t < N; t++) now[l, t] = m;
                    state.Text = "";
                }
                quiet = true; cb.SelectedIndex = 0; quiet = false;
                Draw();
            };
            Controls.Add(cb);
            return cb;
        }

        bool Differs()
        {
            for (int c = 0; c < L; c++) for (int t = 0; t < N; t++) if (now[c, t] != saved[c, t]) return true;
            return false;
        }

        void Draw()
        {
            bool on = ok && !busy;
            for (int c = 0; c < L; c++)
                for (int t = 0; t < N; t++)
                {
                    var b = cells[c, t];
                    int m = ok ? now[c, t] : 0;
                    b.Text = m == 0 ? "-" : T.Get(MedalText[m]);
                    b.AccessibleName = Names[c] + "-" + (t + 1).ToString(CultureInfo.InvariantCulture) + ": " + T.Get(MedalText[m]);
                    b.Normal = b.BackColor = Back[m]; b.ForeColor = Fore[m];
                    b.Hot = b.FlatAppearance.MouseOverBackColor = b.FlatAppearance.MouseDownBackColor = m == 0 ? Look.NavHot : ControlPaint.Light(Back[m], 0.3f);
                    b.Enabled = on;
                }
            foreach (var cb in whole) cb.Enabled = on;
            save.Enabled = on && Differs();
        }

        string Why(Dictionary<string, object> r, string o, string e)
        {
            switch (ModTools.Str(r, "why"))
            {
                case "nosave": return T.Get("save.nosave");
                case "game": return T.Get("fail.game");
                case "layout": case "many": case "check": return T.Get("se.layout");
                case "nolicences": return T.Get("lc.new");
            }
            return string.Format(T.Get("se.fail"), r != null ? ModTools.Str(r, "text") : ModTools.LastLine(o, e));
        }

        // The script's "licences" list into the cells; false when it is not six licences of ten.
        bool Fill(Dictionary<string, object> r)
        {
            var read = new int[L, N];
            int seen = 0;
            foreach (var l in ModTools.Rows(r, "licences"))
            {
                int c = Array.IndexOf(Names, ModTools.Str(l, "name"));
                if (c < 0) return false;
                foreach (var t in ModTools.Rows(l, "tests"))
                {
                    int n, m = Array.IndexOf(Medals, ModTools.Str(t, "result"));
                    if (!int.TryParse(ModTools.Str(t, "n"), NumberStyles.None, CultureInfo.InvariantCulture, out n) || n < 1 || n > N || m < 0) return false;
                    read[c, n - 1] = m; seen++;
                }
            }
            if (seen != L * N) return false;
            Array.Copy(read, now, read.Length); Array.Copy(read, saved, read.Length);
            return true;
        }

        void ReadSave()
        {
            busy = true; Draw();
            state.Text = T.Get("se.wait");
            ModTools.Run(this, P, new List<string> { ModTools.SaveEditTool(P), "licences", "--json" }, delegate (int code, string o, string e)
            {
                busy = false;
                var r = ModTools.Json(o);
                if (code != 0 || r == null || !ModTools.True(r, "ok")) state.Text = Why(r, o, e);
                else { ok = Fill(r); state.Text = ok ? "" : T.Get("se.layout"); }
                Draw();
            });
        }

        void Save()
        {
            if (busy || !ok) return;
            if (gameRunning != null && gameRunning()) { state.Text = T.Get("fail.game"); return; }
            var a = new List<string> { ModTools.SaveEditTool(P), "set-licences", "--json" };
            for (int c = 0; c < L; c++)
                for (int t = 0; t < N; t++)
                    if (now[c, t] != saved[c, t]) { a.Add("--set"); a.Add(Names[c] + "-" + (t + 1).ToString(CultureInfo.InvariantCulture) + "=" + Medals[now[c, t]]); }
            if (a.Count == 3) { state.Text = T.Get("lc.same"); return; }
            busy = true; Draw();
            state.Text = T.Get("se.saving");
            ModTools.Run(this, P, a, delegate (int code, string o, string e)
            {
                busy = false;
                var r = ModTools.Json(o);
                if (code != 0 || r == null || !ModTools.True(r, "ok")) { state.Text = Why(r, o, e); Draw(); return; }
                Fill(r);
                string zip = ModTools.Str(r, "backup");
                state.Text = zip == "" ? T.Get("lc.same") : string.Format(T.Get("se.saved"), zip);
                if (ModTools.Str(r, "second_copy") == "left") state.Text += " " + T.Get("ge.left");
                Draw();
            });
        }
    }

    // ---- Find mods (Mods page): the list of mods players have shared, mods-index.json in the published repository ----
    // Nothing is downloaded until the player presses Get the list (the list, a few KB, from the address the window
    // names) or Install (that one mod's zip, from the address shown under the list: https only, no more than the size
    // the list gives). The zip is checked here against the list's size and SHA-256, kept in downloads\mods, and
    // installed by the main window as Install a mod (.zip) does, with --sha256 (mod_tool.py checks it once more before
    // it reads it). A mod with a files folder is not in the list (a zip doesn't carry one). GT5_LAUNCHER_MODS_INDEX
    // (tests): the list from that file, or from that https address, instead.
    class ModBrowserForm : Form
    {
        [DllImport("dwmapi.dll")] static extern int DwmSetWindowAttribute(IntPtr h, int attr, ref int v, int size);
        public const string IndexUrl = "https://raw.githubusercontent.com/MormonFTP-hub/gt5-recomp/main/mods-index.json";
        const long MaxZip = 64L << 20;
        readonly Paths P;
        readonly string eboot;
        readonly ListView list;
        readonly Label detail, state;
        readonly FlatButton get, install, page;
        bool busy;
        public string Zip, Sha256;   // the mod the player installed: its zip, checked, and its SHA-256

        public ModBrowserForm(Paths p, string ourEboot)
        {
            P = p; eboot = ourEboot ?? "";
            Text = T.Get("mb.title");
            ClientSize = new Size(820, 660);
            StartPosition = FormStartPosition.CenterParent;
            FormBorderStyle = FormBorderStyle.FixedSingle; MaximizeBox = false; MinimizeBox = false; ShowInTaskbar = false;
            BackColor = Look.Bg; ForeColor = Look.Text; Font = Look.F(10f, FontStyle.Regular);
            try { Icon = Icon.ExtractAssociatedIcon(Application.ExecutablePath); } catch { }
            int x = 20, y = 16;
            Controls.Add(new Label { Text = T.Get("mb.title"), Font = Look.F(14f, FontStyle.Bold), AutoSize = true, Location = new Point(x, y) });
            y += 40;
            var intro = new Label { Text = string.Format(T.Get("mb.intro"), Host(Source())), ForeColor = Look.Dim, Font = Look.F(9f, FontStyle.Regular),
                                    Location = new Point(x, y), MaximumSize = new Size(780, 0), AutoSize = true };
            Controls.Add(intro);
            y += intro.PreferredHeight + 10;
            get = new FlatButton(T.Get("mb.get"), Look.Blue, Color.FromArgb(90, 160, 240)) { Location = new Point(x, y), Size = new Size(200, 34) };
            get.Click += delegate { GetList(); };
            Controls.Add(get);
            y += 44;
            list = new ListView { View = View.Details, FullRowSelect = true, HideSelection = false, MultiSelect = false, BackColor = Look.Panel, ForeColor = Look.Text,
                                  BorderStyle = BorderStyle.None, Location = new Point(x, y), Size = new Size(780, 250), HeaderStyle = ColumnHeaderStyle.Nonclickable };
            list.Columns.Add(T.Get("mb.col.name"), 220); list.Columns.Add(T.Get("mb.col.by"), 120); list.Columns.Add(T.Get("mb.col.ver"), 70);
            list.Columns.Add(T.Get("mb.col.what"), 180); list.Columns.Add(T.Get("mb.col.for"), 170);
            list.SelectedIndexChanged += delegate { ShowPicked(); };
            Controls.Add(list);
            y += 258;
            detail = new Label { ForeColor = Look.Text, Font = Look.F(9f, FontStyle.Regular), Location = new Point(x, y), Size = new Size(780, ClientSize.Height - 64 - y) };
            Controls.Add(detail);
            state = new Label { ForeColor = Look.Dim, Font = Look.F(9f, FontStyle.Regular), AutoSize = false, Location = new Point(x, ClientSize.Height - 52), Size = new Size(390, 42),
                                TextAlign = ContentAlignment.MiddleLeft };
            Controls.Add(state);
            install = new FlatButton(T.Get("mb.install"), Look.Blue, Color.FromArgb(90, 160, 240)) { Location = new Point(420, ClientSize.Height - 48), Size = new Size(120, 34), Enabled = false };
            install.Click += delegate { Install(); };
            page = new FlatButton(T.Get("mb.page"), Look.Panel, Look.NavHot) { Location = new Point(550, ClientSize.Height - 48), Size = new Size(140, 34), Enabled = false };
            page.Click += delegate { OpenPage(); };
            var close = new FlatButton(T.Get("uw.close"), Look.Panel, Look.NavHot) { Location = new Point(700, ClientSize.Height - 48), Size = new Size(100, 34) };
            close.Click += delegate { Close(); };
            Controls.Add(install); Controls.Add(page); Controls.Add(close);
            Shown += delegate { try { int on = 1; DwmSetWindowAttribute(Handle, 20, ref on, 4); } catch { } };
        }

        static string Source()
        {
            string s = Environment.GetEnvironmentVariable("GT5_LAUNCHER_MODS_INDEX");
            return string.IsNullOrEmpty(s) ? IndexUrl : s;
        }

        static string Host(string url)
        {
            try { return new Uri(url).IsFile ? url : new Uri(url).Host; } catch { return url; }
        }

        static bool Https(string url)
        {
            Uri u;
            return Uri.TryCreate(url, UriKind.Absolute, out u) && u.Scheme == Uri.UriSchemeHttps;
        }

        // An entry's text, on one line and cut to n characters (the list is other people's words).
        static string Txt(Dictionary<string, object> d, string k, int n)
        {
            string s = ModTools.Str(d, k).Replace("\r", " ").Replace("\n", " ").Trim();
            return s.Length > n ? s.Substring(0, n) : s;
        }

        static List<string> Strings(Dictionary<string, object> d, string k)
        {
            var l = new List<string>();
            object o;
            if (d != null && d.TryGetValue(k, out o) && o is System.Collections.IEnumerable && !(o is string))
                foreach (object x in (System.Collections.IEnumerable)o) if (x != null && l.Count < 20) l.Add(Convert.ToString(x, CultureInfo.InvariantCulture));
            return l;
        }

        static string Changes(Dictionary<string, object> d)
        {
            var l = new List<string>();
            foreach (string k in Strings(d, "changes"))
                if (k == "code" || k == "data" || k == "cars" || k == "events") l.Add(T.Get("mods.cf.k." + k));
            return string.Join(", ", l.ToArray());
        }

        // Whether it is for this copy of the game (its lists name this EBOOT), any copy, or another; with its maker's words.
        string ForWhat(Dictionary<string, object> d)
        {
            var eb = Strings(d, "eboots");
            string fits = eb.Count == 0 || eb.Contains("*") ? T.Get("mb.any")
                        : eboot == "" ? ""
                        : eb.Exists(s => s.Equals(eboot, StringComparison.OrdinalIgnoreCase)) ? T.Get("mb.fits") : T.Get("mb.other");
            var rel = Strings(d, "releases");
            for (int i = 0; i < rel.Count; i++) if (rel[i].Length > 40) rel[i] = rel[i].Substring(0, 40);
            string words = string.Join(", ", rel.ToArray());
            return fits == "" ? words : words == "" ? fits : fits + " (" + words + ")";
        }

        Dictionary<string, object> Picked() { return list.SelectedItems.Count == 1 ? list.SelectedItems[0].Tag as Dictionary<string, object> : null; }

        void GetList()
        {
            if (busy) return;
            busy = true; get.Enabled = false; install.Enabled = false;
            state.Text = T.Get("mb.wait");
            string src = Source();
            var th = new Thread(delegate ()
            {
                string json = null, err = null;
                try
                {
                    if (!Https(src) && File.Exists(src)) json = File.ReadAllText(src, Encoding.UTF8);   // GT5_LAUNCHER_MODS_INDEX=<file>
                    else if (!Https(src)) err = T.Get("mb.https");
                    else
                    {
                        ServicePointManager.SecurityProtocol = (SecurityProtocolType)3072;   // TLS 1.2
                        using (var wc = new WebClient())
                        {
                            wc.Headers[HttpRequestHeader.UserAgent] = "GT5-Launcher";
                            wc.Encoding = Encoding.UTF8;
                            json = wc.DownloadString(src);
                        }
                    }
                }
                catch (Exception e) { err = e.Message; }
                try { BeginInvoke((MethodInvoker)delegate { busy = false; get.Enabled = true; Fill(json, err); }); } catch { }
            });
            th.IsBackground = true;
            th.Start();
        }

        void Fill(string json, string err)
        {
            list.Items.Clear(); detail.Text = ""; install.Enabled = false; page.Enabled = false;
            if (err != null) { state.Text = string.Format(T.Get("mb.fail"), err); return; }
            Dictionary<string, object> d = null;
            try { d = new JavaScriptSerializer { MaxJsonLength = 8 << 20 }.Deserialize<Dictionary<string, object>>(json); }
            catch (Exception e) { state.Text = string.Format(T.Get("mb.fail"), e.Message); return; }
            object o;
            if (d == null || ModTools.Str(d, "format") != "1" || !d.TryGetValue("mods", out o) || !(o is System.Collections.IEnumerable) || o is string)
            {
                state.Text = string.Format(T.Get("mb.fail"), "{\"format\": 1, \"mods\": [...]}");
                return;
            }
            list.BeginUpdate();
            foreach (object x in (System.Collections.IEnumerable)o)
            {
                var e = x as Dictionary<string, object>;
                if (e == null || Txt(e, "name", 48) == "" || Txt(e, "zip", 400) == "") continue;
                if (list.Items.Count >= 500) break;
                string title = Txt(e, "title", 80);
                var it = new ListViewItem(title != "" ? title : Txt(e, "name", 48));
                it.SubItems.Add(Txt(e, "author", 60));
                it.SubItems.Add(Txt(e, "version", 20));
                it.SubItems.Add(Changes(e));
                it.SubItems.Add(ForWhat(e));
                it.Tag = e;
                list.Items.Add(it);
            }
            list.EndUpdate();
            state.Text = list.Items.Count == 0 ? T.Get("mb.none") : string.Format(T.Get("mb.count"), list.Items.Count);
        }

        void ShowPicked()
        {
            var e = Picked();
            install.Enabled = e != null && !busy;
            page.Enabled = e != null && Https(Txt(e, "page", 300));
            if (e == null) { detail.Text = ""; return; }
            string zip = Txt(e, "zip", 400), desc = Txt(e, "description", 300);
            long size;
            long.TryParse(ModTools.Str(e, "size"), NumberStyles.None, CultureInfo.InvariantCulture, out size);
            var sb = new StringBuilder();
            if (desc != "") sb.Append(desc).Append(Environment.NewLine).Append(Environment.NewLine);
            sb.Append(Https(zip) ? string.Format(T.Get("mb.from"), Math.Max(1, (size + 1023) / 1024).ToString("N0", CultureInfo.InvariantCulture), Host(zip)) : T.Get("mb.https"));
            sb.Append(Environment.NewLine).Append(zip);
            detail.Text = sb.ToString();
        }

        void OpenPage()
        {
            var e = Picked();
            string u = e == null ? "" : Txt(e, "page", 300);
            if (!Https(u)) return;
            try { Process.Start(u); } catch { }
        }

        // That one mod's zip: https only, no larger than the list says, then its size and SHA-256 against the list's.
        void Install()
        {
            var e = Picked();
            if (e == null || busy) return;
            string url = Txt(e, "zip", 400), name = Txt(e, "name", 48), want = ModTools.Str(e, "sha256").ToLowerInvariant();
            long size;
            if (!Https(url)) { state.Text = T.Get("mb.https"); return; }
            if (!Regex.IsMatch(name, "^[a-z0-9][a-z0-9-]{0,47}$") || !Regex.IsMatch(want, "^[0-9a-f]{64}$")
                || !long.TryParse(ModTools.Str(e, "size"), NumberStyles.None, CultureInfo.InvariantCulture, out size) || size <= 0 || size > MaxZip)
            {
                state.Text = T.Get("mb.bad");
                return;
            }
            busy = true; install.Enabled = false; get.Enabled = false;
            state.Text = string.Format(T.Get("mb.dl"), Host(url));
            string dir = Path.Combine(P.Root, "downloads", "mods"), file = Path.Combine(dir, name + ".zip"), part = file + ".part";
            var th = new Thread(delegate ()
            {
                string err = null;
                bool bad = false;
                try
                {
                    Directory.CreateDirectory(dir);
                    ServicePointManager.SecurityProtocol = (SecurityProtocolType)3072;   // TLS 1.2
                    var rq = (HttpWebRequest)WebRequest.Create(url);
                    rq.UserAgent = "GT5-Launcher";
                    rq.Timeout = 30000; rq.ReadWriteTimeout = 30000;
                    using (var rs = (HttpWebResponse)rq.GetResponse())
                    {
                        if (rs.ResponseUri.Scheme != Uri.UriSchemeHttps) throw new Exception(T.Get("mb.https"));   // redirected away from https
                        bad = rs.ContentLength > size;
                        if (!bad)
                        {
                            using (var input = rs.GetResponseStream())
                            using (var output = File.Create(part))
                            using (var sha = System.Security.Cryptography.SHA256.Create())
                            {
                                var buf = new byte[65536];
                                long got = 0;
                                int n;
                                while ((n = input.Read(buf, 0, buf.Length)) > 0)
                                {
                                    got += n;
                                    if (got > size) { bad = true; break; }
                                    output.Write(buf, 0, n);
                                    sha.TransformBlock(buf, 0, n, null, 0);
                                }
                                sha.TransformFinalBlock(buf, 0, 0);
                                if (!bad && (got != size || BitConverter.ToString(sha.Hash).Replace("-", "").ToLowerInvariant() != want)) bad = true;
                            }
                        }
                    }
                    if (bad) { try { File.Delete(part); } catch { } }
                    else
                    {
                        if (File.Exists(file)) File.Delete(file);
                        File.Move(part, file);
                    }
                }
                catch (Exception ex) { err = ex.Message; try { File.Delete(part); } catch { } }
                try
                {
                    BeginInvoke((MethodInvoker)delegate
                    {
                        busy = false; get.Enabled = true; ShowPicked();
                        if (err != null) { state.Text = string.Format(T.Get("mb.dlfail"), err); return; }
                        if (bad) { state.Text = T.Get("mb.bad"); return; }
                        Zip = file; Sha256 = want;
                        Close();
                    });
                }
                catch { }
            });
            th.IsBackground = true;
            th.Start();
        }
    }

    // ---- Profile pictures (Mods page, under Save backups): Keroppi's way of doing it by hand, 7 Dec 2026 -------------
    // The game keeps each profile picture as two JPEGs in hdd0\game\<title ID>\USRDIR\photo: photoNNNN.jpg (320x320) and
    // photoNNNN_t.jpg, its thumbnail. A picture of the player's own is cut to its middle square, scaled to each file's
    // own size and saved over both. The game's two files are kept once, in GT5\photo-backup\<title ID>, for "Put the
    // game's back". The game may be running: it reads the files again when GT Mode is entered.
    class ProfilePicsForm : Form
    {
        [DllImport("dwmapi.dll")] static extern int DwmSetWindowAttribute(IntPtr h, int attr, ref int v, int size);
        static readonly Regex Thumb = new Regex(@"^(.+)_t\.jpg$", RegexOptions.IgnoreCase);
        readonly string dir, keep;
        readonly ListView list;
        readonly ImageList pics;
        readonly Label state;

        public ProfilePicsForm(Paths p)
        {
            string usr;
            string title = TracksForm.GameId(p, out usr);
            dir = usr == null ? null : Path.Combine(usr, "photo");
            keep = Path.Combine(p.Gt5, "photo-backup", title != "" ? title : "game");
            Text = T.Get("pp.title");
            ClientSize = new Size(760, 600);
            StartPosition = FormStartPosition.CenterParent;
            FormBorderStyle = FormBorderStyle.FixedSingle; MaximizeBox = false; MinimizeBox = false; ShowInTaskbar = false;
            BackColor = Look.Bg; ForeColor = Look.Text; Font = Look.F(10f, FontStyle.Regular);
            try { Icon = Icon.ExtractAssociatedIcon(Application.ExecutablePath); } catch { }
            int x = 20, y = 16;
            Controls.Add(new Label { Text = T.Get("pp.title"), Font = Look.F(14f, FontStyle.Bold), AutoSize = true, Location = new Point(x, y) });
            y += 40;
            var intro = new Label { Text = T.Get("pp.intro"), ForeColor = Look.Dim, Font = Look.F(9f, FontStyle.Regular), Location = new Point(x, y),
                                    MaximumSize = new Size(720, 0), AutoSize = true };
            Controls.Add(intro);
            y += intro.PreferredHeight + 12;
            pics = new ImageList { ImageSize = new Size(96, 96), ColorDepth = ColorDepth.Depth32Bit };
            list = new ListView { View = View.LargeIcon, HideSelection = false, MultiSelect = false, LargeImageList = pics,
                                  BackColor = Look.Panel, ForeColor = Look.Text, BorderStyle = BorderStyle.None,
                                  Location = new Point(x, y), Size = new Size(720, 490 - y) };
            list.DoubleClick += delegate { Use(); };
            Controls.Add(list);
            state = new Label { ForeColor = Look.Text, Font = Look.F(9.5f, FontStyle.Regular), AutoSize = false, Location = new Point(x, 498), Size = new Size(720, 44),
                                TextAlign = ContentAlignment.MiddleLeft };
            Controls.Add(state);
            var use = new FlatButton(T.Get("pp.use"), Look.Blue, Color.FromArgb(90, 160, 240)) { Location = new Point(x, 552), Size = new Size(220, 34) };
            use.Click += delegate { Use(); };
            var back = new FlatButton(T.Get("pp.back"), Look.Panel, Look.NavHot) { Location = new Point(x + 230, 552), Size = new Size(190, 34) };
            back.Click += delegate { PutBack(); };
            var folder = new FlatButton(T.Get("trk.folder"), Look.Panel, Look.NavHot) { Location = new Point(x + 430, 552), Size = new Size(160, 34) };
            folder.Click += delegate
            {
                if (dir == null || !Directory.Exists(dir)) return;
                try { Process.Start("explorer.exe", "\"" + dir + "\""); } catch { }
            };
            var close = new FlatButton(T.Get("uw.close"), Look.Panel, Look.NavHot) { Location = new Point(620, 552), Size = new Size(120, 34) };
            close.Click += delegate { Close(); };
            Controls.Add(use); Controls.Add(back); Controls.Add(folder); Controls.Add(close);
            Shown += delegate { try { int on = 1; DwmSetWindowAttribute(Handle, 20, ref on, 4); } catch { } Fill(null); };
        }

        // A picture read whole, so its file stays free; null when it can't be read.
        internal static Bitmap ReadPicture(string path)
        {
            try
            {
                using (var ms = new MemoryStream(File.ReadAllBytes(path)))
                using (var im = Image.FromStream(ms))
                    return new Bitmap(im);
            }
            catch { return null; }
        }

        // The middle square of src, scaled to w x h (a see-through picture on black, as the game's own are).
        internal static Bitmap Fit(Image src, int w, int h)
        {
            int side = Math.Min(src.Width, src.Height);
            var b = new Bitmap(w, h, System.Drawing.Imaging.PixelFormat.Format24bppRgb);
            using (var g = Graphics.FromImage(b))
            using (var ia = new System.Drawing.Imaging.ImageAttributes())
            {
                g.Clear(Color.Black);
                g.InterpolationMode = InterpolationMode.HighQualityBicubic;
                g.PixelOffsetMode = PixelOffsetMode.HighQuality;
                g.CompositingQuality = CompositingQuality.HighQuality;
                ia.SetWrapMode(WrapMode.TileFlipXY);   // no dark rim along the edges
                g.DrawImage(src, new Rectangle(0, 0, w, h), (src.Width - side) / 2, (src.Height - side) / 2, side, side, GraphicsUnit.Pixel, ia);
            }
            return b;
        }

        // b as a JPEG over path: written in `scratch` first, then copied over it.
        static void SaveJpeg(Bitmap b, string path, string scratch)
        {
            System.Drawing.Imaging.ImageCodecInfo jpg = null;
            foreach (var c in System.Drawing.Imaging.ImageCodecInfo.GetImageEncoders()) if (c.MimeType == "image/jpeg") jpg = c;
            string tmp = Path.Combine(scratch, "new_" + Path.GetFileName(path));
            using (var ps = new System.Drawing.Imaging.EncoderParameters(1))
            {
                ps.Param[0] = new System.Drawing.Imaging.EncoderParameter(System.Drawing.Imaging.Encoder.Quality, 95L);
                b.Save(tmp, jpg, ps);
            }
            File.Copy(tmp, path, true);
            File.Delete(tmp);
        }

        // The picture in `file` in place of profile picture n (in photo folder dir); the game's two files are copied to
        // keep the first time. null when done, else why not.
        internal static string Replace(string dir, string keep, string n, string file)
        {
            using (var src = ReadPicture(file))
            {
                if (src == null) return string.Format(T.Get("pp.badfile"), Path.GetFileName(file));
                Directory.CreateDirectory(keep);
                foreach (string f in new[] { n + ".jpg", n + "_t.jpg" })
                {
                    string at = Path.Combine(dir, f), kept = Path.Combine(keep, f);
                    Size s = new Size(320, 320);
                    using (var old = ReadPicture(at)) if (old != null) s = old.Size;
                    if (!File.Exists(kept)) File.Copy(at, kept);
                    using (var b = Fit(src, s.Width, s.Height)) SaveJpeg(b, at, keep);
                }
            }
            return null;
        }

        // The game's own two files back over profile picture n; false when none were kept.
        internal static bool Restore(string dir, string keep, string n)
        {
            bool any = false;
            foreach (string f in new[] { n + ".jpg", n + "_t.jpg" })
            {
                string kept = Path.Combine(keep, f);
                if (!File.Exists(kept)) continue;
                File.Copy(kept, Path.Combine(dir, f), true);
                File.Delete(kept);
                any = true;
            }
            return any;
        }

        // The profile pictures: every photoNNNN_t.jpg with its photoNNNN.jpg beside it, that one square.
        internal static List<string> Names(string dir)
        {
            var names = new List<string>();
            try
            {
                if (dir != null && Directory.Exists(dir))
                    foreach (string t in Directory.GetFiles(dir, "*_t.jpg"))
                    {
                        var m = Thumb.Match(Path.GetFileName(t));
                        if (m.Success && File.Exists(Path.Combine(dir, m.Groups[1].Value + ".jpg"))) names.Add(m.Groups[1].Value);
                    }
            }
            catch { }
            names.Sort(StringComparer.OrdinalIgnoreCase);
            return names;
        }

        void Fill(string select)
        {
            list.BeginUpdate();
            list.Items.Clear();
            pics.Images.Clear();
            foreach (string n in Names(dir))
            {
                using (var big = ReadPicture(Path.Combine(dir, n + ".jpg")))
                {
                    if (big == null || big.Width != big.Height || big.Width > 1024) continue;
                    pics.Images.Add(n, Fit(big, 96, 96));
                }
                bool mine = File.Exists(Path.Combine(keep, n + ".jpg"));
                var it = new ListViewItem(mine ? string.Format(T.Get("pp.yours"), n) : n, n) { Tag = n };
                list.Items.Add(it);
                if (n == select) it.Selected = true;
            }
            list.EndUpdate();
            if (dir == null) state.Text = T.Get("pp.nogame");
            else if (list.Items.Count == 0) state.Text = T.Get("pp.none");
        }

        string Chosen()
        {
            if (list.SelectedItems.Count == 0) { state.Text = T.Get("pp.pick"); return null; }
            return (string)list.SelectedItems[0].Tag;
        }

        void Use()
        {
            string n = Chosen();
            if (n == null) return;
            string file;
            using (var dlg = new OpenFileDialog { Filter = T.Get("pp.files") + "|*.jpg;*.jpeg;*.png;*.bmp;*.gif;*.tif;*.tiff|*.*|*.*" })
            {
                if (dlg.ShowDialog(this) != DialogResult.OK || string.IsNullOrEmpty(dlg.FileName)) return;
                file = dlg.FileName;
            }
            try
            {
                string why = Replace(dir, keep, n, file);
                Fill(n);
                state.Text = why ?? T.Get("pp.done");
            }
            catch (Exception e) { state.Text = string.Format(T.Get("pp.fail"), e.Message); }
        }

        void PutBack()
        {
            string n = Chosen();
            if (n == null) return;
            try
            {
                bool any = Restore(dir, keep, n);
                Fill(n);
                state.Text = T.Get(any ? "pp.undone" : "pp.nokept");
            }
            catch (Exception e) { state.Text = string.Format(T.Get("pp.fail"), e.Message); }
        }
    }

    // ---- Course Maker tracks (Mods page): the player's saved tracks, through GT5\scripts\course_tracks.py ---------
    // A track is hdd0\game\<title ID>\USRDIR\course\courseNNNN.pwy with its pictures in course\L and course\M, and the
    // game lists it only when its own list (system.db, table t_course_files) has a row for it. The script does the
    // work, through the install's Python (ModTools.Run): "list <hdd0\game>" (JSON: slot, title, author, length,
    // corners, file, thumbnails, in-list), "export <slot> <zip>", and "import <zip>" (it checks the zip, takes the
    // next free slot and adds the row, with a copy of system.db kept first). Import is a test feature.
    class TracksForm : Form
    {
        [DllImport("dwmapi.dll")] static extern int DwmSetWindowAttribute(IntPtr h, int attr, ref int v, int size);
        static readonly Regex TitleRx = new Regex(@"^[A-Z]{4}\d{5}$");
        readonly Paths P;
        readonly Func<bool> gameRunning;
        readonly string title, usr;
        readonly ListView list;
        readonly ImageList pics;
        readonly Label state, empty;
        readonly List<Control> acts = new List<Control>();
        int pending;             // script runs not answered yet (the buttons wait)
        int writing;             // of those, the ones changing the save: the window stays open until they are done
        public int Imported;     // tracks added (the Mods page says so afterwards)
        public bool Ready { get { return pending == 0; } }
        public string Said { get { return state.Text; } }
        public string CourseDir { get { return usr == null ? null : Path.Combine(usr, "course"); } }
        public string Script { get { return Path.Combine(P.Gt5, "scripts", "course_tracks.py"); } }
        string Games { get { return Path.Combine(P.Gt5, "hdd0", "game"); } }

        public TracksForm(Paths p, Func<bool> running)
        {
            P = p; gameRunning = running;
            title = GameId(p, out usr);
            Text = T.Get("trk.title");
            ClientSize = new Size(760, 600);
            StartPosition = FormStartPosition.CenterParent;
            FormBorderStyle = FormBorderStyle.FixedSingle; MaximizeBox = false; MinimizeBox = false; ShowInTaskbar = false;
            BackColor = Look.Bg; ForeColor = Look.Text; Font = Look.F(10f, FontStyle.Regular);
            try { Icon = Icon.ExtractAssociatedIcon(Application.ExecutablePath); } catch { }
            int x = 20, y = 16;
            Controls.Add(new Label { Text = T.Get("trk.title"), Font = Look.F(14f, FontStyle.Bold), AutoSize = true, Location = new Point(x, y) });
            y += 40;
            var intro = new Label { Text = T.Get("trk.intro"), ForeColor = Look.Dim, Font = Look.F(9f, FontStyle.Regular), Location = new Point(x, y),
                                    MaximumSize = new Size(720, 0), AutoSize = true };
            Controls.Add(intro);
            y += intro.PreferredHeight + 12;
            pics = new ImageList { ImageSize = new Size(128, 72), ColorDepth = ColorDepth.Depth32Bit };
            list = new ListView { View = View.Details, FullRowSelect = true, HideSelection = false, MultiSelect = false, SmallImageList = pics,
                                  BackColor = Look.Panel, ForeColor = Look.Text, BorderStyle = BorderStyle.None,
                                  Location = new Point(x, y), Size = new Size(720, 440 - y) };
            list.Columns.Add(T.Get("trk.col.track"), 270); list.Columns.Add(T.Get("trk.col.author"), 140); list.Columns.Add(T.Get("trk.col.length"), 100);
            list.Columns.Add(T.Get("trk.col.corners"), 80); list.Columns.Add(T.Get("trk.col.inlist"), 110);
            // "No tracks yet" sits inside the list, over its empty space.
            empty = new Label { ForeColor = Look.Dim, AutoSize = false, Size = new Size(680, 44), Location = new Point(14, 40), BackColor = Look.Panel, Visible = false };
            list.Controls.Add(empty);
            Controls.Add(list);
            var test = new Label { Text = T.Get("trk.test"), ForeColor = Look.Dim, Font = Look.F(9f, FontStyle.Regular), Location = new Point(x, 450),
                                   MaximumSize = new Size(720, 0), AutoSize = true };
            Controls.Add(test);
            state = new Label { ForeColor = Look.Text, Font = Look.F(9.5f, FontStyle.Regular), AutoSize = false, Location = new Point(x, 496), Size = new Size(720, 44),
                                TextAlign = ContentAlignment.MiddleLeft };
            Controls.Add(state);
            var export = new FlatButton(T.Get("trk.export"), Look.Blue, Color.FromArgb(90, 160, 240)) { Location = new Point(x, 552), Size = new Size(160, 34) };
            export.Click += delegate { Export(); };
            var import = new FlatButton(T.Get("trk.import"), Look.Panel, Look.NavHot) { Location = new Point(x + 170, 552), Size = new Size(200, 34) };
            import.Click += delegate { Import(); };
            var folder = new FlatButton(T.Get("trk.folder"), Look.Panel, Look.NavHot) { Location = new Point(x + 380, 552), Size = new Size(190, 34) };
            folder.Click += delegate { OpenFolder(); };
            var close = new FlatButton(T.Get("uw.close"), Look.Panel, Look.NavHot) { Location = new Point(620, 552), Size = new Size(120, 34) };
            close.Click += delegate { Close(); };
            Controls.Add(export); Controls.Add(import); Controls.Add(folder); Controls.Add(close);
            acts.Add(export); acts.Add(import);
            // The list comes from the script, answered on this window's thread: so only once the window is there.
            Shown += delegate { try { int on = 1; DwmSetWindowAttribute(Handle, 20, ref on, 4); } catch { } Fill(); };
            // An import still running finishes first: closed now, the window could be opened again (or GT5 Course Maker
            // started) while the script is writing the save.
            FormClosing += delegate (object s, FormClosingEventArgs e)
            {
                if (writing > 0 && e.CloseReason == CloseReason.UserClosing) { e.Cancel = true; state.Text = T.Get("trk.busy"); }
            };
        }

        // TITLE_ID from a PARAM.SFO, "" when it can't be read.
        static string SfoTitle(string path)
        {
            try
            {
                byte[] b = File.ReadAllBytes(path);
                if (b.Length < 20 || b[1] != (byte)'P' || b[2] != (byte)'S' || b[3] != (byte)'F') return "";
                int keyT = BitConverter.ToInt32(b, 8), dataT = BitConverter.ToInt32(b, 12), n = BitConverter.ToInt32(b, 16);
                for (int i = 0; i < n && 20 + i * 16 + 16 <= b.Length; i++)
                {
                    int e = 20 + i * 16, ko = BitConverter.ToUInt16(b, e), len = BitConverter.ToInt32(b, e + 4), off = BitConverter.ToInt32(b, e + 12);
                    int k0 = keyT + ko, k1 = k0;
                    while (k1 < b.Length && b[k1] != 0) k1++;
                    if (Encoding.ASCII.GetString(b, k0, k1 - k0) != "TITLE_ID" || dataT + off + len > b.Length) continue;
                    return Encoding.ASCII.GetString(b, dataT + off, len).TrimEnd('\0').Trim();
                }
            }
            catch { }
            return "";
        }

        // The game's ID (its disc's PARAM.SFO, else the game folder in hdd0\game) and its data folder (null when it isn't there).
        public static string GameId(Paths p, out string usr)
        {
            usr = null;
            string id = SfoTitle(Path.Combine(p.Gt5, "vfs", "PS3_GAME", "PARAM.SFO"));
            string games = Path.Combine(p.Gt5, "hdd0", "game");
            try
            {
                if (!TitleRx.IsMatch(id) && Directory.Exists(games))
                    foreach (string g in Directory.GetDirectories(games))
                        if (TitleRx.IsMatch(Path.GetFileName(g)) && Directory.Exists(Path.Combine(g, "USRDIR"))) { id = Path.GetFileName(g); break; }
                if (TitleRx.IsMatch(id) && Directory.Exists(Path.Combine(games, id, "USRDIR"))) usr = Path.Combine(games, id, "USRDIR");
            }
            catch { }
            return TitleRx.IsMatch(id) ? id : "";
        }

        // The tool is there (it comes with the install, as does its Python); else says so.
        bool Tool()
        {
            if (File.Exists(Script) && File.Exists(ModTools.Py(P))) return true;
            state.Text = T.Get("trk.noscript");
            return false;
        }

        // course_tracks.py with these arguments; done gets (exit code, output, errors) on this window's thread.
        void Run(List<string> args, Action<int, string, string> done)
        {
            pending++;
            bool writes = args.Count > 0 && args[0] == "import";
            if (writes) writing++;
            foreach (var c in acts) c.Enabled = false;
            // This install's saves, and this game's folder when there are several (--save/--title-id go before the command).
            var a = new List<string> { Script, "--save", Games };
            if (title != "") { a.Add("--title-id"); a.Add(title); }
            a.AddRange(args);
            ModTools.Run(this, P, a, delegate (int code, string o, string e)
            {
                pending--;
                if (writes) writing--;
                if (pending == 0) foreach (var c in acts) c.Enabled = true;
                if (!IsDisposed) done(code, o, e);
            });
        }

        public void Fill()
        {
            if (usr == null) { Put(new List<Dictionary<string, object>>()); return; }
            if (!Tool()) { Put(new List<Dictionary<string, object>>()); return; }
            state.Text = T.Get("trk.working");
            Run(new List<string> { "list" }, delegate (int code, string o, string e)
            {
                var rows = code == 0 ? Rows(o) : null;
                if (rows == null) state.Text = string.Format(T.Get("trk.fail"), Why(e, o));
                else if (state.Text == T.Get("trk.working")) state.Text = "";   // an import's sentence stays
                Put(rows ?? new List<Dictionary<string, object>>());
            });
        }

        // The script's reason (its last line, without its "course_tracks: " name).
        static string Why(string e, string o)
        {
            string s = ModTools.LastLine(e, o);
            return s.StartsWith("course_tracks: ", StringComparison.Ordinal) ? s.Substring(15) : s;
        }

        // The script's list: [ {...}, ... ] or { "tracks": [ ... ] }; null when it isn't such JSON.
        static List<Dictionary<string, object>> Rows(string json)
        {
            try
            {
                object d = new JavaScriptSerializer { MaxJsonLength = int.MaxValue }.DeserializeObject(json);
                var arr = d as object[];
                var top = d as Dictionary<string, object>;
                if (arr == null && top != null)
                    foreach (string k in new[] { "tracks", "courses" }) if (top.ContainsKey(k) && top[k] is object[]) { arr = (object[])top[k]; break; }
                if (arr == null) return null;
                var l = new List<Dictionary<string, object>>();
                foreach (object o in arr) { var r = o as Dictionary<string, object>; if (r != null) l.Add(r); }
                return l;
            }
            catch { return null; }
        }

        static string Field(Dictionary<string, object> r, params string[] keys)
        {
            foreach (string k in keys) { string v = ModTools.Str(r, k); if (v != "") return v; }
            return "";
        }
        // "course0003" from 3 or "course0003" (for the pictures' names).
        static string SlotName(string slot)
        {
            var m = Regex.Match(slot ?? "", @"(\d+)$");
            int n;
            return m.Success && int.TryParse(m.Groups[1].Value, out n) ? "course" + n.ToString("D4", CultureInfo.InvariantCulture) : (slot ?? "");
        }
        // Whether the game's own list has it; null when the script doesn't say.
        static bool? InList(Dictionary<string, object> r)
        {
            foreach (string k in new[] { "in_list", "in-list", "inList", "listed" })
            {
                object o;
                if (r.TryGetValue(k, out o) && o is bool) return (bool)o;
            }
            return null;
        }
        // The length in km (the game keeps metres).
        static string Km(Dictionary<string, object> r)
        {
            object o;
            if (!r.TryGetValue("length", out o) || o == null) return "";
            if (o is string) return (string)o;
            double m;
            try { m = Convert.ToDouble(o, CultureInfo.InvariantCulture); } catch { return ""; }
            if (m <= 0) return "";
            return (m >= 100 ? m / 1000.0 : m).ToString("0.00", CultureInfo.CurrentCulture) + " km";
        }

        void Put(List<Dictionary<string, object>> rows)
        {
            list.BeginUpdate();
            list.Items.Clear();
            pics.Images.Clear();
            foreach (var r in rows)
            {
                string slot = Field(r, "slot"), name = SlotName(slot);
                if (slot == "") continue;
                pics.Images.Add(name, Thumb(r, name));
                string t = Field(r, "title");
                var it = new ListViewItem(t != "" ? t : name, name) { Tag = slot };
                it.SubItems.Add(Field(r, "author"));
                it.SubItems.Add(Km(r));
                it.SubItems.Add(Field(r, "corners", "corner"));
                bool? inl = InList(r);
                it.SubItems.Add(inl == null ? "" : T.Get(inl.Value ? "trk.listed" : "trk.notlisted"));
                list.Items.Add(it);
            }
            list.EndUpdate();
            empty.Text = T.Get(usr == null ? "trk.nodata" : "trk.none");
            empty.Visible = list.Items.Count == 0;
            if (list.Items.Count > 0) list.Items[list.Items.Count - 1].Selected = true;
        }

        // A picture path from the script: a full path, one in the game's terms (/APP_DATA_RAW/course/M/...), or one
        // under the game's data folder.
        string Local(string f)
        {
            if (string.IsNullOrEmpty(f)) return null;
            try
            {
                if (f.StartsWith("/APP_DATA", StringComparison.Ordinal))
                {
                    int i = f.IndexOf('/', 1);
                    return usr == null || i < 0 ? null : Path.Combine(usr, f.Substring(i + 1).Replace('/', '\\'));
                }
                if (Path.IsPathRooted(f)) return f;
                foreach (string b in new[] { usr, CourseDir, Games, P.Gt5 })
                    if (b != null && File.Exists(Path.Combine(b, f))) return Path.Combine(b, f);
            }
            catch { }
            return null;
        }

        // The track's smaller picture (the script's thumbnails, else course\M or course\L by its slot), fitted into
        // the list's 128 x 72.
        Image Thumb(Dictionary<string, object> r, string name)
        {
            var tries = new List<string>();
            object t;
            if (r.TryGetValue("thumbnails", out t) || r.TryGetValue("thumbnail", out t))
            {
                if (t is string) tries.Add((string)t);
                var arr = t as object[];
                if (arr != null) foreach (object o in arr) tries.Add(Convert.ToString(o, CultureInfo.InvariantCulture));
                var d = t as Dictionary<string, object>;
                if (d != null) foreach (string k in new[] { "M", "m", "L", "l" }) if (d.ContainsKey(k)) tries.Add(ModTools.Str(d, k));
            }
            if (CourseDir != null) { tries.Add(Path.Combine(CourseDir, "M", name + ".png")); tries.Add(Path.Combine(CourseDir, "L", name + ".png")); }
            var bmp = new Bitmap(128, 72);
            using (var g = Graphics.FromImage(bmp))
            {
                g.Clear(Look.Bg);
                foreach (string want in tries)
                {
                    string f = Local(want);
                    if (f == null || !File.Exists(f)) continue;
                    try
                    {
                        using (var ms = new MemoryStream(File.ReadAllBytes(f)))
                        using (var img = Image.FromStream(ms))
                        {
                            g.InterpolationMode = InterpolationMode.HighQualityBicubic;
                            float s = Math.Min(128f / img.Width, 72f / img.Height);
                            int w = Math.Max(1, (int)(img.Width * s)), h = Math.Max(1, (int)(img.Height * s));
                            g.DrawImage(img, (128 - w) / 2, (72 - h) / 2, w, h);
                        }
                        break;
                    }
                    catch { }
                }
            }
            return bmp;
        }

        void Export()
        {
            if (list.SelectedItems.Count == 0) { state.Text = T.Get("trk.pick"); return; }
            if (!Tool()) return;
            var it = list.SelectedItems[0];
            string slot = (string)it.Tag, safe = Regex.Replace(it.Text, "[\\\\/:*?\"<>|]", "").Trim();
            var dlg = new SaveFileDialog { Filter = "Track (*.zip)|*.zip", FileName = "GT5 track " + (safe != "" ? safe : SlotName(slot)) + ".zip",
                                           Title = T.Get("trk.export"), OverwritePrompt = true };
            if (dlg.ShowDialog(this) != DialogResult.OK || string.IsNullOrEmpty(dlg.FileName)) return;
            ExportTo(slot, dlg.FileName, null);
        }

        // done (tests): the sentence the window shows.
        public void ExportTo(string slot, string zip, Action<string> done)
        {
            state.Text = T.Get("trk.working");
            Run(new List<string> { "export", slot, zip }, delegate (int code, string o, string e)
            {
                state.Text = code == 0 ? string.Format(T.Get("trk.exported"), Path.GetFileName(zip)) : string.Format(T.Get("trk.fail"), Why(e, o));
                if (done != null) done(state.Text);
            });
        }

        void Import()
        {
            if (gameRunning != null && gameRunning()) { state.Text = T.Get("trk.game"); return; }
            if (!Tool()) return;
            var dlg = new OpenFileDialog { Filter = "Track (*.zip)|*.zip", Title = T.Get("trk.import") };
            if (dlg.ShowDialog(this) != DialogResult.OK || string.IsNullOrEmpty(dlg.FileName)) return;
            ImportFrom(dlg.FileName, null);
        }

        // The script checks the zip and refuses anything that isn't a track; the game must be closed (it keeps its
        // list while it runs). done (tests): the sentence the window shows.
        public void ImportFrom(string zip, Action<string> done)
        {
            string no = usr == null ? T.Get("trk.nodata") : gameRunning != null && gameRunning() ? T.Get("trk.game") : null;
            if (no != null) { state.Text = no; if (done != null) done(no); return; }
            state.Text = T.Get("trk.working");
            Run(new List<string> { "import", zip }, delegate (int code, string o, string e)
            {
                if (code == 0) Imported++;
                state.Text = code == 0 ? T.Get("trk.imported") : string.Format(T.Get("trk.fail"), Why(e, o));
                if (done != null) done(state.Text);
                if (code == 0) { string said = state.Text; Fill(); state.Text = said; }
            });
        }

        void OpenFolder()
        {
            string d = CourseDir != null && Directory.Exists(CourseDir) ? CourseDir : usr;
            if (d == null) { state.Text = T.Get("trk.nodata"); return; }
            try { Process.Start("explorer.exe", "\"" + d + "\""); } catch (Exception e) { state.Text = e.Message; }
        }
    }

    // ---- Ghost laps (Mods page, when "Ghost sharing" is ticked): GT5\scripts\ghosts.py ---------------------------------
    // A ghost is a one-lap replay Time Trial saved (USRDIR\replay\replayNNNN.dat) with its row in the game's replay list
    // (system.db, t_replay_files, onelap = 1). The script does the work through the install's Python: "list" (JSON),
    // "upload <slot>" (sends the lap to the ghost code service, answers {code, expires, course, car, time}),
    // "download <code>" (fetches and adds it, with a copy of system.db kept first), "export <slot> <file>" and
    // "import <file>" for .gt5ghost files. Time Trial > Load Ghost Replay then offers an added ghost on its course.
    class GhostsForm : Form
    {
        [DllImport("dwmapi.dll")] static extern int DwmSetWindowAttribute(IntPtr h, int attr, ref int v, int size);
        static readonly Regex CodeRx = new Regex("^[A-Za-z]{6}$"), CodeInText = new Regex(@"\b[A-Za-z]{6}\b");
        // The code where the shared line puts it: after "code" in the launcher's line (any of its languages) or the
        // ghost service's "Code ABCDEF".
        static readonly Regex CodeAfterWord = new Regex(@"(?:\bcode|\bc[oó]digo|\bcodice|代码)(?:\s*[:：]\s*|\s+)([A-Za-z]{6})(?![A-Za-z])", RegexOptions.IgnoreCase);
        readonly Paths P;
        readonly Func<bool> gameRunning;
        readonly string title, usr;
        readonly ListView list;
        readonly Label state, empty;
        readonly TextBox codeBox, addBox;
        readonly FlatButton copy;
        readonly List<Control> acts = new List<Control>();
        string line = "";
        int pending;             // script runs not answered yet (the buttons wait)
        int writing;             // of those, the ones changing the save: the window stays open until they are done
        public int Added;        // ghosts added while the window was open
        public bool Ready { get { return pending == 0; } }
        public string Said { get { return state.Text; } }
        public string Code { get { return codeBox.Text; } }
        public string Line { get { return line; } }
        public int Count { get { return list.Items.Count; } }
        public string Script { get { return Path.Combine(P.Gt5, "scripts", "ghosts.py"); } }
        string Games { get { return Path.Combine(P.Gt5, "hdd0", "game"); } }

        public GhostsForm(Paths p, Func<bool> running)
        {
            P = p; gameRunning = running;
            title = TracksForm.GameId(p, out usr);
            Text = T.Get("gh.title");
            ClientSize = new Size(760, 616);
            StartPosition = FormStartPosition.CenterParent;
            FormBorderStyle = FormBorderStyle.FixedSingle; MaximizeBox = false; MinimizeBox = false; ShowInTaskbar = false;
            BackColor = Look.Bg; ForeColor = Look.Text; Font = Look.F(10f, FontStyle.Regular);
            try { Icon = Icon.ExtractAssociatedIcon(Application.ExecutablePath); } catch { }
            int x = 20, y = 16;
            Controls.Add(new Label { Text = T.Get("gh.title"), Font = Look.F(14f, FontStyle.Bold), AutoSize = true, Location = new Point(x, y) });
            y += 40;
            var intro = new Label { Text = T.Get("gh.intro"), ForeColor = Look.Dim, Font = Look.F(9f, FontStyle.Regular), Location = new Point(x, y),
                                    MaximumSize = new Size(720, 0), AutoSize = true };
            Controls.Add(intro);
            y += intro.PreferredHeight + 12;
            list = new ListView { View = View.Details, FullRowSelect = true, HideSelection = false, MultiSelect = false,
                                  BackColor = Look.Panel, ForeColor = Look.Text, BorderStyle = BorderStyle.None,
                                  Location = new Point(x, y), Size = new Size(720, 392 - y) };
            list.Columns.Add(T.Get("gh.col.course"), 235); list.Columns.Add(T.Get("gh.col.car"), 195);
            list.Columns.Add(T.Get("gh.col.time"), 140); list.Columns.Add(T.Get("gh.col.date"), 140);
            empty = new Label { ForeColor = Look.Dim, AutoSize = false, Size = new Size(680, 66), Location = new Point(14, 40), BackColor = Look.Panel, Visible = false };
            list.Controls.Add(empty);
            Controls.Add(list);

            // Share: the code, and the line to paste in Discord.
            var share = new FlatButton(T.Get("gh.share"), Look.Blue, Color.FromArgb(90, 160, 240)) { Location = new Point(x, 404), Size = new Size(200, 34) };
            share.Click += delegate { Share(); };
            codeBox = new TextBox { ReadOnly = true, BorderStyle = BorderStyle.None, BackColor = Look.Bg, ForeColor = Look.Text, Font = Look.F(16f, FontStyle.Bold),
                                    Location = new Point(x + 216, 407), Size = new Size(120, 30), TabStop = false };
            copy = new FlatButton(T.Get("gh.copy"), Look.Panel, Look.NavHot) { Location = new Point(x + 346, 404), Size = new Size(230, 34), Enabled = false };
            copy.Click += delegate { Copy(); };
            Controls.Add(share); Controls.Add(codeBox); Controls.Add(copy);

            // Add a ghost: someone else's code.
            var addLabel = new Label { Text = T.Get("gh.add.label"), AutoSize = true, Location = new Point(x, 460) };
            Controls.Add(addLabel);
            int ax = x + Math.Max(200, addLabel.PreferredWidth + 10);
            // A whole pasted Discord message fits (2000 characters): CodeOf finds the code in it.
            addBox = new TextBox { Location = new Point(ax, 456), Size = new Size(120, 28), CharacterCasing = CharacterCasing.Upper, MaxLength = 2000,
                                   BackColor = Look.Panel, ForeColor = Look.Text, BorderStyle = BorderStyle.FixedSingle, Font = Look.F(12f, FontStyle.Bold) };
            addBox.KeyDown += delegate (object s, KeyEventArgs e) { if (e.KeyCode == Keys.Enter) { e.SuppressKeyPress = true; AddCode(addBox.Text, null); } };
            var add = new FlatButton(T.Get("gh.add"), Look.Blue, Color.FromArgb(90, 160, 240)) { Location = new Point(ax + 130, 452), Size = new Size(170, 34) };
            add.Click += delegate { AddCode(addBox.Text, null); };
            Controls.Add(addBox); Controls.Add(add);

            state = new Label { ForeColor = Look.Text, Font = Look.F(9.5f, FontStyle.Regular), AutoSize = false, Location = new Point(x, 500), Size = new Size(720, 54),
                                TextAlign = ContentAlignment.MiddleLeft };
            Controls.Add(state);
            var save = new FlatButton(T.Get("gh.export"), Look.Panel, Look.NavHot) { Location = new Point(x, 568), Size = new Size(180, 34) };
            save.Click += delegate { Export(); };
            var load = new FlatButton(T.Get("gh.import"), Look.Panel, Look.NavHot) { Location = new Point(x + 190, 568), Size = new Size(190, 34) };
            load.Click += delegate { Import(); };
            var remove = new FlatButton(T.Get("gh.remove"), Look.Panel, Look.NavHot) { Location = new Point(x + 390, 568), Size = new Size(180, 34) };
            remove.Click += delegate { Remove(); };
            var close = new FlatButton(T.Get("uw.close"), Look.Panel, Look.NavHot) { Location = new Point(620, 568), Size = new Size(120, 34) };
            close.Click += delegate { Close(); };
            Controls.Add(save); Controls.Add(load); Controls.Add(remove); Controls.Add(close);
            acts.Add(share); acts.Add(add); acts.Add(save); acts.Add(load); acts.Add(remove);
            // The list comes from the script, answered on this window's thread: so only once the window is there.
            Shown += delegate { try { int on = 1; DwmSetWindowAttribute(Handle, 20, ref on, 4); } catch { } Fill(); };
            // Adding or removing a ghost finishes first (see TracksForm).
            FormClosing += delegate (object s, FormClosingEventArgs e)
            {
                if (writing > 0 && e.CloseReason == CloseReason.UserClosing) { e.Cancel = true; state.Text = T.Get("trk.busy"); }
            };
        }

        bool Tool()
        {
            if (File.Exists(Script) && File.Exists(ModTools.Py(P))) return true;
            state.Text = T.Get("gh.noscript");
            return false;
        }

        // ghosts.py with these arguments; done gets (exit code, output, errors) on this window's thread.
        void Run(List<string> args, Action<int, string, string> done)
        {
            pending++;
            bool writes = args.Count > 0 && (args[0] == "import" || args[0] == "download" || args[0] == "remove");
            if (writes) writing++;
            foreach (var c in acts) c.Enabled = false;
            var a = new List<string> { Script, "--save", Games };
            if (title != "") { a.Add("--title-id"); a.Add(title); }
            a.AddRange(args);
            ModTools.Run(this, P, a, delegate (int code, string o, string e)
            {
                pending--;
                if (writes) writing--;
                if (pending == 0) foreach (var c in acts) c.Enabled = true;
                if (!IsDisposed) done(code, o, e);
            });
        }

        static string Why(string e, string o)
        {
            string s = ModTools.LastLine(e, o);
            return s.StartsWith("ghosts: ", StringComparison.Ordinal) ? s.Substring(8) : s;
        }

        static Dictionary<string, object> Json(string s)
        {
            try { return new JavaScriptSerializer { MaxJsonLength = int.MaxValue }.DeserializeObject(s) as Dictionary<string, object>; }
            catch { return null; }
        }

        public void Fill()
        {
            if (usr == null || !Tool()) { Put(new object[0]); return; }
            state.Text = T.Get("trk.working");
            Run(new List<string> { "list" }, delegate (int code, string o, string e)
            {
                var d = code == 0 ? Json(o) : null;
                object g = null;
                if (d == null || !d.TryGetValue("ghosts", out g) || !(g is object[])) { state.Text = string.Format(T.Get("trk.fail"), Why(e, o)); Put(new object[0]); return; }
                if (state.Text == T.Get("trk.working")) state.Text = "";   // an earlier sentence stays
                Put((object[])g);
            });
        }

        void Put(object[] rows)
        {
            string keep = list.SelectedItems.Count > 0 ? (string)list.SelectedItems[0].Tag : null;
            list.BeginUpdate();
            list.Items.Clear();
            foreach (object o in rows)
            {
                var r = o as Dictionary<string, object>;
                string slot = ModTools.Str(r, "slot");
                if (slot == "") continue;
                string course = ModTools.Str(r, "course");
                var it = new ListViewItem(course != "" ? course : "?") { Tag = slot };
                it.SubItems.Add(ModTools.Str(r, "car"));
                it.SubItems.Add(ModTools.Str(r, "time"));
                it.SubItems.Add(ModTools.Str(r, "date"));
                list.Items.Add(it);
                if (slot == keep) it.Selected = true;
            }
            list.EndUpdate();
            empty.Text = T.Get(usr == null ? "trk.nodata" : "gh.none");
            empty.Visible = list.Items.Count == 0;
            if (list.Items.Count > 0 && list.SelectedItems.Count == 0) list.Items[0].Selected = true;
        }

        // The selected ghost's slot, or null (and says so).
        string Picked()
        {
            if (list.SelectedItems.Count > 0) return (string)list.SelectedItems[0].Tag;
            state.Text = T.Get("gh.pick");
            return null;
        }

        void Share()
        {
            string slot = Picked();
            if (slot != null && Tool()) ShareSlot(slot, null);
        }

        // done (tests): the sentence the window shows.
        public void ShareSlot(string slot, Action<string> done)
        {
            state.Text = T.Get("gh.sending");
            Run(new List<string> { "upload", slot }, delegate (int code, string o, string e)
            {
                var d = code == 0 ? Json(o) : null;
                string c = d != null ? ModTools.Str(d, "code") : "";
                if (!CodeRx.IsMatch(c)) state.Text = string.Format(T.Get("trk.fail"), Why(e, o));
                else
                {
                    var what = new List<string>();
                    foreach (string k in new[] { "course", "car", "time" }) { string v = ModTools.Str(d, k); if (v != "") what.Add(v); }
                    ShowCode(c, string.Format(T.Get("gh.line"), string.Join(", ", what.ToArray()), c));
                    string until = ModTools.Str(d, "expires");
                    state.Text = until != "" ? string.Format(T.Get("gh.shared"), until) : T.Get("gh.shared.nodate");
                }
                if (done != null) done(state.Text);
            });
        }

        public void ShowCode(string code, string text)
        {
            codeBox.Text = code; line = text; copy.Enabled = true;
        }

        void Copy()
        {
            if (line == "") return;
            try { Clipboard.SetText(line); state.Text = T.Get("gh.copied"); }
            catch (Exception e) { state.Text = e.Message; }
        }

        // The code in what was typed or pasted: the 6 letters alone, or the code in a pasted Discord line: the letters
        // after "code" first, else the last 6-letter word that isn't a word of the shared line itself (GHOSTS ...).
        public static string CodeOf(string text)
        {
            text = (text ?? "").Trim();
            if (CodeRx.IsMatch(text)) return text.ToUpperInvariant();
            var after = CodeAfterWord.Matches(text);
            if (after.Count > 0) return after[after.Count - 1].Groups[1].Value.ToUpperInvariant();
            var words = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
            foreach (string l in new[] { T.Get("gh.line"), "GT5 ghost lap: {0}. Add it in the GT5 PC launcher (Mods > Ghost laps > Ghosts...) with the code {1}" })
                foreach (Match w in CodeInText.Matches(l)) words.Add(w.Value);
            var all = CodeInText.Matches(text);
            for (int i = all.Count - 1; i >= 0; i--)
                if (!words.Contains(all[i].Value)) return all[i].Value.ToUpperInvariant();
            return null;
        }

        // done (tests): the sentence the window shows.
        public void AddCode(string typed, Action<string> done)
        {
            string c = CodeOf(typed);
            string no = c == null ? T.Get("gh.badcode") : usr == null ? T.Get("trk.nodata") : gameRunning != null && gameRunning() ? T.Get("gh.game") : null;
            if (no == null && !Tool()) no = state.Text;
            if (no != null) { state.Text = no; if (done != null) done(no); return; }
            addBox.Text = c;
            state.Text = T.Get("gh.fetching");
            Run(new List<string> { "download", c }, delegate (int code, string o, string e) { AfterAdd(code, o, e, done); });
        }

        void AfterAdd(int code, string o, string e, Action<string> done)
        {
            if (code == 0) { Added++; addBox.Text = ""; }
            state.Text = code == 0 ? T.Get("gh.added") : string.Format(T.Get("trk.fail"), Why(e, o));
            if (done != null) done(state.Text);
            if (code == 0) { string said = state.Text; Fill(); state.Text = said; }
        }

        void Export()
        {
            string slot = Picked();
            if (slot == null || !Tool()) return;
            var it = list.SelectedItems[0];
            string safe = Regex.Replace(it.Text + " " + it.SubItems[2].Text, "[\\\\/:*?\"<>|]", "").Trim();
            var dlg = new SaveFileDialog { Filter = "GT5 ghost (*.gt5ghost)|*.gt5ghost", FileName = "GT5 ghost " + safe + ".gt5ghost",
                                           Title = T.Get("gh.export"), OverwritePrompt = true };
            if (dlg.ShowDialog(this) != DialogResult.OK || string.IsNullOrEmpty(dlg.FileName)) return;
            state.Text = T.Get("trk.working");
            string file = dlg.FileName;
            Run(new List<string> { "export", slot, file }, delegate (int code, string o, string e)
            {
                state.Text = code == 0 ? string.Format(T.Get("trk.exported"), Path.GetFileName(file)) : string.Format(T.Get("trk.fail"), Why(e, o));
            });
        }

        // Takes an added ghost out of the game's replay list (ghosts.py remove keeps its lap aside).
        void Remove()
        {
            string slot = Picked();
            if (slot == null) return;
            if (gameRunning != null && gameRunning()) { state.Text = T.Get("gh.game"); return; }
            if (!Tool()) return;
            var it = list.SelectedItems[0];
            string what = (it.Text + " " + it.SubItems[2].Text).Trim();
            if (MessageBox.Show(this, string.Format(T.Get("gh.remove.ask"), what), T.Get("gh.remove").TrimEnd('.'),
                                MessageBoxButtons.YesNo, MessageBoxIcon.Question) != DialogResult.Yes) return;
            state.Text = T.Get("trk.working");
            Run(new List<string> { "remove", slot }, delegate (int code, string o, string e)
            {
                state.Text = code == 0 ? T.Get("gh.removed") : string.Format(T.Get("trk.fail"), Why(e, o));
                if (code == 0) { string said = state.Text; Fill(); state.Text = said; }
            });
        }

        void Import()
        {
            if (usr == null) { state.Text = T.Get("trk.nodata"); return; }
            if (gameRunning != null && gameRunning()) { state.Text = T.Get("gh.game"); return; }
            if (!Tool()) return;
            var dlg = new OpenFileDialog { Filter = "GT5 ghost (*.gt5ghost)|*.gt5ghost", Title = T.Get("gh.import") };
            if (dlg.ShowDialog(this) != DialogResult.OK || string.IsNullOrEmpty(dlg.FileName)) return;
            state.Text = T.Get("trk.working");
            Run(new List<string> { "import", dlg.FileName }, delegate (int code, string o, string e) { AfterAdd(code, o, e, null); });
        }
    }


    // ---- Keyboard keys: PS3_KEYS, as the game reads it (ps3recomp libs\input\cellPad.c, kb_init) -------
    // "button:key[/key...]" pairs split by commas. A bound button takes only its keys; the others keep
    // their default key unless a binding took it. The launcher writes only the buttons that differ from
    // the defaults, so with nothing changed PS3_KEYS stays empty and the game keeps its old keys.
    static class KeyBinds
    {
        public static readonly string[] Order = { "cross", "square", "r2", "l2", "circle", "triangle", "l1", "r1", "l3", "r3",
            "select", "start", "up", "down", "left", "right",
            "lstick_up", "lstick_down", "lstick_left", "lstick_right", "rstick_up", "rstick_down", "rstick_left", "rstick_right" };
        static readonly Dictionary<string, string> Def = new Dictionary<string, string>
        {
            { "up", "Up" }, { "down", "Down" }, { "left", "Left" }, { "right", "Right" }, { "cross", "Z" }, { "circle", "X" },
            { "square", "A" }, { "triangle", "S" }, { "l1", "Q" }, { "r1", "W" }, { "l2", "1" }, { "r2", "2" },
            { "start", "Enter" }, { "select", "Tab" },
        };
        // Windows virtual-key code -> the name the game takes. Letters, digits, F-keys and Num0-9 are made below.
        static readonly Dictionary<int, string> Vk = new Dictionary<int, string>
        {
            { 0x20, "Space" }, { 0x0D, "Enter" }, { 0x09, "Tab" }, { 0x08, "Backspace" }, { 0x26, "Up" }, { 0x28, "Down" },
            { 0x25, "Left" }, { 0x27, "Right" }, { 0x2D, "Insert" }, { 0x2E, "Delete" }, { 0x24, "Home" }, { 0x23, "End" },
            { 0x21, "PageUp" }, { 0x22, "PageDown" }, { 0x14, "CapsLock" }, { 0x6B, "NumPlus" }, { 0x6D, "NumMinus" },
            { 0x6A, "NumMultiply" }, { 0x6F, "NumDivide" }, { 0x6E, "NumDecimal" }, { 0xBC, "Comma" }, { 0xBE, "Period" },
            { 0xBF, "Slash" }, { 0xBA, "Semicolon" }, { 0xDE, "Apostrophe" }, { 0xDB, "LBracket" }, { 0xDD, "RBracket" },
            { 0xDC, "Backslash" }, { 0xBD, "Minus" }, { 0xBB, "Equals" }, { 0xC0, "Grave" }, { 0xE2, "IntlBackslash" },
            { 0xA0, "LShift" }, { 0xA1, "RShift" }, { 0xA2, "LCtrl" }, { 0xA3, "RCtrl" }, { 0xA4, "LAlt" }, { 0xA5, "RAlt" },
            { 0x05, "Mouse4" }, { 0x06, "Mouse5" },
        };
        static readonly List<string> Known = MakeKnown();
        static List<string> MakeKnown()
        {
            var l = new List<string>(Vk.Values);
            for (char c = 'A'; c <= 'Z'; c++) l.Add(c.ToString());
            for (char c = '0'; c <= '9'; c++) { l.Add(c.ToString()); l.Add("Num" + c); }
            for (int i = 1; i <= 24; i++) l.Add("F" + i);
            l.Add("Shift"); l.Add("Ctrl"); l.Add("Alt");
            return l;
        }

        // A key name in the game's spelling, or null for one it doesn't know (and Esc, the quit key).
        public static string Canon(string name)
        {
            foreach (var k in Known) if (string.Equals(k, name, StringComparison.OrdinalIgnoreCase)) return k;
            return null;
        }

        // The name of a key pressed in the launcher (a WM_KEYDOWN/WM_SYSKEYDOWN), or null.
        public static string FromKey(int vk, long lParam)
        {
            bool ext = (lParam & 0x01000000) != 0;
            int scan = (int)((lParam >> 16) & 0xFF);
            if (vk == 0x10) vk = scan == 0x36 ? 0xA1 : 0xA0;   // Shift: the right one has its own scan code
            if (vk == 0x11) vk = ext ? 0xA3 : 0xA2;
            if (vk == 0x12) vk = ext ? 0xA5 : 0xA4;
            if ((vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9')) return ((char)vk).ToString();
            if (vk >= 0x70 && vk <= 0x87) return "F" + (vk - 0x6F);
            if (vk >= 0x60 && vk <= 0x69) return "Num" + (vk - 0x60);
            string n;
            return Vk.TryGetValue(vk, out n) ? n : null;
        }

        public static string Pretty(string k)
        {
            switch (k)
            {
                case "LAlt": return "Left Alt";
                case "RAlt": return "Right Alt";
                case "LCtrl": return "Left Ctrl";
                case "RCtrl": return "Right Ctrl";
                case "LShift": return "Left Shift";
                case "RShift": return "Right Shift";
                default: return k;
            }
        }

        public static List<string> Default(string b)
        {
            var l = new List<string>();
            string k;
            if (Def.TryGetValue(b, out k)) l.Add(k);
            return l;
        }

        public static Dictionary<string, List<string>> Defaults()
        {
            var m = new Dictionary<string, List<string>>();
            foreach (var b in Order) m[b] = Default(b);
            return m;
        }

        public static Dictionary<string, List<string>> Parse(string s)
        {
            var map = Defaults();
            var bound = new Dictionary<string, List<string>>();
            foreach (var item in (s ?? "").Split(','))
            {
                int c = item.IndexOf(':');
                if (c < 0) continue;
                string b = item.Substring(0, c).Trim().ToLowerInvariant();
                if (Array.IndexOf(Order, b) < 0) continue;
                if (!bound.ContainsKey(b)) bound[b] = new List<string>();
                foreach (var part in item.Substring(c + 1).Split('/'))
                {
                    string k = Canon(part.Trim());
                    if (k != null && !bound[b].Contains(k) && bound[b].Count < 4) bound[b].Add(k);
                }
            }
            foreach (var kv in bound) map[kv.Key] = kv.Value;
            foreach (var b in Order)
            {
                if (bound.ContainsKey(b)) continue;
                foreach (var kv in bound) foreach (var k in kv.Value) map[b].Remove(k);
            }
            return map;
        }

        public static string Format(Dictionary<string, List<string>> map)
        {
            var parts = new List<string>();
            foreach (var b in Order)
            {
                var cur = map[b];
                var def = Default(b);
                bool same = cur.Count == def.Count;
                for (int i = 0; same && i < cur.Count; i++) same = cur[i] == def[i];
                if (!same) parts.Add(b + ":" + (cur.Count == 0 ? "none" : string.Join("/", cur.ToArray())));
            }
            return string.Join(",", parts.ToArray());
        }
    }

    // ---- Look ---------------------------------------------------------------------------------------
    // The game's trophies. Their names and pictures come from the game's own trophy file (TROPHY.TRP, read here and
    // never changed), and which ones are earned from what the game wrote under GT5\gamedata\trophies. They stay on
    // this PC: nothing is sent anywhere.
    class Trophy
    {
        public int Id;
        public string Grade = "B", Name = "", Detail = "";
        public bool Hidden, Earned;
        public DateTime When;
        public byte[] Png;
    }

    class TrophySet
    {
        public string Title = "";
        public readonly List<Trophy> List = new List<Trophy>();
        public int Earned { get { int n = 0; foreach (var t in List) if (t.Earned) n++; return n; } }

        static long Be(byte[] d, int o, int n)
        {
            long v = 0;
            for (int i = 0; i < n; i++) v = (v << 8) | d[o + i];
            return v;
        }

        // The files inside a TROPHY.TRP: name -> {offset, size}. Null when it isn't one.
        static Dictionary<string, long[]> Entries(byte[] d)
        {
            if (d.Length < 0x40 || Be(d, 0, 4) != 0xDCA24D00L) return null;
            long count = Be(d, 16, 4), size = Be(d, 20, 4);
            if (count <= 0 || count > 4096 || size < 48 || size > 256) return null;
            var e = new Dictionary<string, long[]>(StringComparer.OrdinalIgnoreCase);
            for (int i = 0; i < count; i++)
            {
                int at = 0x40 + i * (int)size;
                if (at + size > d.Length) return null;
                int len = 0;
                while (len < 32 && d[at + len] != 0) len++;
                long off = Be(d, at + 32, 8), sz = Be(d, at + 40, 8);
                if (off < 0 || sz < 0 || off + sz > d.Length) continue;
                e[Encoding.ASCII.GetString(d, at, len)] = new[] { off, sz };
            }
            return e;
        }

        static string Text(byte[] d, Dictionary<string, long[]> e, string name)
        {
            long[] at;
            if (!e.TryGetValue(name, out at)) return null;
            return Encoding.UTF8.GetString(d, (int)at[0], (int)at[1]);
        }

        static string Tag(string xml, string tag)
        {
            var m = Regex.Match(xml, "<" + tag + ">(.*?)</" + tag + ">", RegexOptions.Singleline);
            return m.Success ? WebUtility.HtmlDecode(m.Groups[1].Value.Trim()) : "";
        }

        // The trophy files this install has: a game update's (GT5\hdd0\game\<id>\TROPDIR) before the disc's.
        public static List<string> Files(Paths p)
        {
            var found = new List<string>();
            try
            {
                string hdd = Path.Combine(p.Gt5, "hdd0", "game");
                if (Directory.Exists(hdd))
                    foreach (string g in Directory.GetDirectories(hdd))
                    {
                        string t = Path.Combine(g, "TROPDIR");
                        if (Directory.Exists(t)) found.AddRange(Directory.GetFiles(t, "TROPHY.TRP", SearchOption.AllDirectories));
                    }
                string disc = Path.Combine(p.Gt5, "vfs", "PS3_GAME", "TROPDIR");
                if (Directory.Exists(disc)) found.AddRange(Directory.GetFiles(disc, "TROPHY.TRP", SearchOption.AllDirectories));
            }
            catch { }
            return found;
        }

        // The PS3's number for each language of the launcher (TROP_<nn>.SFM), the closest ones first.
        static string[] LangFiles(string lang)
        {
            switch (lang)
            {
                case "zh": return new[] { "TROP_11.SFM", "TROP_10.SFM" };
                case "es": return new[] { "TROP_03.SFM" };
                case "pt-br": return new[] { "TROP_17.SFM", "TROP_07.SFM" };
                case "fr": return new[] { "TROP_02.SFM" };
                case "it": return new[] { "TROP_05.SFM" };
                case "de": return new[] { "TROP_04.SFM" };
                default: return new[] { "TROP_01.SFM" };
            }
        }

        // The set with what is earned, or null when the install has no trophy file that can be read. pictures: also
        // each trophy's picture (the window wants them; the Play page's one line doesn't).
        public static TrophySet Load(Paths p, string lang, bool pictures)
        {
            foreach (string file in Files(p))
            {
                try
                {
                    byte[] d = File.ReadAllBytes(file);
                    var e = Entries(d);
                    if (e == null) continue;
                    string conf = Text(d, e, "TROPCONF.SFM");
                    string names = null;
                    foreach (string n in LangFiles(lang)) { names = Text(d, e, n); if (names != null) break; }
                    if (names == null) names = Text(d, e, "TROP.SFM");
                    if (conf == null || names == null) continue;
                    var set = new TrophySet { Title = Tag(names, "title-name") };
                    var texts = new Dictionary<int, string[]>();
                    foreach (Match m in Regex.Matches(names, "<trophy id=\"(\\d+)\"[^>]*>(.*?)</trophy>", RegexOptions.Singleline))
                        texts[int.Parse(m.Groups[1].Value)] = new[] { Tag(m.Groups[2].Value, "name"), Tag(m.Groups[2].Value, "detail") };
                    foreach (Match m in Regex.Matches(conf, "<trophy id=\"(\\d+)\" hidden=\"(\\w+)\" ttype=\"(\\w)\""))
                    {
                        var t = new Trophy { Id = int.Parse(m.Groups[1].Value), Hidden = m.Groups[2].Value == "yes", Grade = m.Groups[3].Value.ToUpperInvariant() };
                        string[] tx;
                        if (texts.TryGetValue(t.Id, out tx)) { t.Name = tx[0]; t.Detail = tx[1]; }
                        long[] at;
                        if (pictures && e.TryGetValue("TROP" + t.Id.ToString("000") + ".PNG", out at))
                        {
                            t.Png = new byte[at[1]];
                            Array.Copy(d, at[0], t.Png, 0, at[1]);
                        }
                        set.List.Add(t);
                    }
                    if (set.List.Count == 0) continue;
                    set.ReadEarned(p, Tag(conf, "npcommid"));
                    return set;
                }
                catch { }
            }
            return null;
        }

        // GT5\gamedata\trophies\<set>.json, written by the game: { "trophies": [ { "id": 15, "timestamp": 1795058439 }, ... ] }.
        void ReadEarned(Paths p, string commId)
        {
            try
            {
                string dir = Path.Combine(p.Gt5, "gamedata", "trophies");
                if (!Directory.Exists(dir)) return;
                foreach (string f in Directory.GetFiles(dir, "*.json"))
                {
                    string stem = Path.GetFileNameWithoutExtension(f);
                    if (commId != "" && !commId.StartsWith(stem, StringComparison.OrdinalIgnoreCase)) continue;
                    var top = new JavaScriptSerializer().DeserializeObject(File.ReadAllText(f)) as Dictionary<string, object>;
                    object rows;
                    if (top == null || !top.TryGetValue("trophies", out rows) || !(rows is object[])) continue;
                    foreach (object row in (object[])rows)
                    {
                        var r = row as Dictionary<string, object>;
                        object id, ts;
                        if (r == null || !r.TryGetValue("id", out id)) continue;
                        int n = Convert.ToInt32(id, CultureInfo.InvariantCulture);
                        foreach (var t in List)
                        {
                            if (t.Id != n) continue;
                            t.Earned = true;
                            if (r.TryGetValue("timestamp", out ts))
                            {
                                long secs = Convert.ToInt64(ts, CultureInfo.InvariantCulture);
                                if (secs > 0) t.When = new DateTime(1970, 1, 1, 0, 0, 0, DateTimeKind.Utc).AddSeconds(secs).ToLocalTime();
                            }
                        }
                    }
                }
            }
            catch { }
        }
    }

    class TrophiesForm : Form
    {
        [DllImport("dwmapi.dll")] static extern int DwmSetWindowAttribute(IntPtr h, int attr, ref int v, int size);
        readonly TrophySet set;
        readonly ListBox list;
        readonly Dictionary<int, Image> pictures = new Dictionary<int, Image>();
        readonly Font nameFont = Look.F(10.5f, FontStyle.Bold), textFont = Look.F(9f, FontStyle.Regular);
        public int Count { get { return list.Items.Count; } }

        public static string GradeName(string g)
        {
            return T.Get(g == "P" ? "tro.p" : g == "G" ? "tro.g" : g == "S" ? "tro.s" : "tro.b");
        }
        static Color GradeColor(string g)
        {
            return g == "P" ? Color.FromArgb(160, 200, 235) : g == "G" ? Color.FromArgb(226, 186, 82) : g == "S" ? Color.FromArgb(190, 196, 206) : Color.FromArgb(196, 132, 86);
        }

        public TrophiesForm(TrophySet s)
        {
            set = s;
            Text = T.Get("tro.title");
            ClientSize = new Size(760, 640);
            StartPosition = FormStartPosition.CenterParent;
            FormBorderStyle = FormBorderStyle.FixedSingle; MaximizeBox = false; MinimizeBox = false; ShowInTaskbar = false;
            BackColor = Look.Bg; ForeColor = Look.Text; Font = Look.F(10f, FontStyle.Regular);
            try { Icon = Icon.ExtractAssociatedIcon(Application.ExecutablePath); } catch { }
            int x = 20, y = 16;
            Controls.Add(new Label { Text = T.Get("tro.title"), Font = Look.F(14f, FontStyle.Bold), AutoSize = true, Location = new Point(x, y) });
            y += 40;
            // "6 of 57", then each grade's share.
            var sb = new StringBuilder(string.Format(T.Get("tro.count"), set.Earned, set.List.Count));
            foreach (string g in new[] { "P", "G", "S", "B" })
            {
                int all = 0, got = 0;
                foreach (var t in set.List) if (t.Grade == g) { all++; if (t.Earned) got++; }
                if (all > 0) sb.Append("      " + GradeName(g) + "  " + got + " / " + all);
            }
            Controls.Add(new Label { Text = sb.ToString(), AutoSize = true, Location = new Point(x, y) });
            y += 26;
            var intro = new Label { Text = T.Get("tro.intro"), ForeColor = Look.Dim, Font = Look.F(9f, FontStyle.Regular), Location = new Point(x, y),
                                    MaximumSize = new Size(720, 0), AutoSize = true };
            Controls.Add(intro);
            y += intro.PreferredHeight + 12;
            list = new ListBox { DrawMode = DrawMode.OwnerDrawFixed, ItemHeight = 72, IntegralHeight = false, BorderStyle = BorderStyle.None,
                                 BackColor = Look.Panel, ForeColor = Look.Text, Location = new Point(x, y), Size = new Size(720, 580 - y),
                                 SelectionMode = SelectionMode.None };
            list.DrawItem += Draw;
            // Earned ones first (the newest on top), then the rest in the game's order.
            var rows = new List<Trophy>(set.List);
            rows.Sort(delegate (Trophy a, Trophy b)
            {
                if (a.Earned != b.Earned) return a.Earned ? -1 : 1;
                if (a.Earned && a.When != b.When) return b.When.CompareTo(a.When);
                return a.Id.CompareTo(b.Id);
            });
            foreach (var t in rows) list.Items.Add(t);
            Controls.Add(list);
            var close = new FlatButton(T.Get("uw.close"), Look.Panel, Look.NavHot) { Location = new Point(620, 592), Size = new Size(120, 34) };
            close.Click += delegate { Close(); };
            Controls.Add(close);
            Shown += delegate { try { int on = 1; DwmSetWindowAttribute(Handle, 20, ref on, 4); } catch { } };
            Disposed += delegate { foreach (var i in pictures.Values) i.Dispose(); nameFont.Dispose(); textFont.Dispose(); };
        }

        Image Picture(Trophy t)
        {
            Image img;
            if (pictures.TryGetValue(t.Id, out img)) return img;
            try { if (t.Png != null) img = Image.FromStream(new MemoryStream(t.Png)); } catch { img = null; }
            pictures[t.Id] = img;
            return img;
        }

        void Draw(object sender, DrawItemEventArgs e)
        {
            if (e.Index < 0 || e.Index >= list.Items.Count) return;
            var t = (Trophy)list.Items[e.Index];
            var g = e.Graphics;
            Rectangle r = e.Bounds;
            using (var back = new SolidBrush(e.Index % 2 == 0 ? Look.Panel : Color.FromArgb(28, 31, 41))) g.FillRectangle(back, r);
            bool secret = t.Hidden && !t.Earned;
            var box = new Rectangle(r.X + 10, r.Y + 8, 56, 56);
            Image img = secret ? null : Picture(t);
            if (img != null)
            {
                g.InterpolationMode = InterpolationMode.HighQualityBicubic;
                if (t.Earned) g.DrawImage(img, box);
                else
                    using (var dim = new System.Drawing.Imaging.ImageAttributes())
                    {
                        // not earned yet: grey and darker
                        var m = new System.Drawing.Imaging.ColorMatrix(new[] {
                            new[] { 0.12f, 0.12f, 0.12f, 0f, 0f }, new[] { 0.22f, 0.22f, 0.22f, 0f, 0f }, new[] { 0.06f, 0.06f, 0.06f, 0f, 0f },
                            new[] { 0f, 0f, 0f, 1f, 0f }, new[] { 0f, 0f, 0f, 0f, 1f } });
                        dim.SetColorMatrix(m);
                        g.DrawImage(img, box, 0, 0, img.Width, img.Height, GraphicsUnit.Pixel, dim);
                    }
            }
            else
                using (var b = new SolidBrush(Look.NavHot)) g.FillRectangle(b, box);
            Color nameColor = t.Earned ? Look.Text : Look.Dim;
            string name = secret ? T.Get("tro.hidden") : t.Name, detail = secret ? T.Get("tro.hidden.detail") : t.Detail;
            const TextFormatFlags One = TextFormatFlags.Left | TextFormatFlags.EndEllipsis | TextFormatFlags.NoPrefix;
            const TextFormatFlags Wrap = TextFormatFlags.Left | TextFormatFlags.WordBreak | TextFormatFlags.EndEllipsis | TextFormatFlags.NoPrefix;
            TextRenderer.DrawText(g, name, nameFont, new Rectangle(r.X + 78, r.Y + 8, r.Width - 78 - 190, 22), nameColor, One);
            TextRenderer.DrawText(g, detail, textFont, new Rectangle(r.X + 78, r.Y + 31, r.Width - 78 - 190, 36), Look.Dim, Wrap);
            const TextFormatFlags Right = TextFormatFlags.Right | TextFormatFlags.NoPrefix;
            TextRenderer.DrawText(g, GradeName(t.Grade), textFont, new Rectangle(r.Right - 186, r.Y + 10, 172, 20), t.Earned ? GradeColor(t.Grade) : Look.Dim, Right);
            if (t.Earned)
                TextRenderer.DrawText(g, t.When.Year > 1971 ? t.When.ToString("d", CultureInfo.CurrentCulture) : T.Get("tro.earned"), textFont,
                                      new Rectangle(r.Right - 186, r.Y + 32, 172, 20), Look.Text, Right);
        }
    }

    static class Look
    {
        public static readonly Color Bg = Color.FromArgb(14, 16, 22);
        public static readonly Color Panel = Color.FromArgb(24, 27, 36);
        public static readonly Color Nav = Color.FromArgb(19, 21, 29);
        public static readonly Color NavHot = Color.FromArgb(34, 38, 50);
        public static readonly Color Text = Color.FromArgb(232, 234, 240);
        public static readonly Color Dim = Color.FromArgb(150, 156, 172);
        public static readonly Color Accent = Color.FromArgb(214, 32, 40);
        public static readonly Color AccentHot = Color.FromArgb(236, 56, 62);
        public static readonly Color Blue = Color.FromArgb(64, 140, 230);
        public static readonly Color Line = Color.FromArgb(44, 48, 62);
        // Segoe UI has no Chinese: Windows then mixes fonts character by character, in different weights. In Chinese
        // the whole launcher uses Microsoft YaHei UI (every Windows since 8 has it), as the update window already did.
        public static Font F(float size, FontStyle st) { return new Font(T.Zh ? "Microsoft YaHei UI" : "Segoe UI", size, st, GraphicsUnit.Point); }
    }

    class FlatButton : Button
    {
        public Color Normal, Hot;
        public FlatButton(string text, Color normal, Color hot)
        {
            Text = text; Normal = normal; Hot = hot; BackColor = normal; ForeColor = Look.Text;
            FlatStyle = FlatStyle.Flat; FlatAppearance.BorderSize = 0; Cursor = Cursors.Hand;
            FlatAppearance.MouseOverBackColor = hot; FlatAppearance.MouseDownBackColor = hot;
            Font = Look.F(10f, FontStyle.Regular); UseVisualStyleBackColor = false;
        }
    }

    // ---- Game version and DLC (Help page) ------------------------------------------------------------------
    // Which official update the game is at, and a change to another: 1.00 (the disc) up to 2.17. What the game is
    // at now and the megabytes each version would still download come from game_version.ps1 -Show; the change
    // itself is a job (RunVersion). DLC is the player's own packages, through the .pkg picker as before.
    class VersionForm : Form
    {
        [DllImport("dwmapi.dll")] static extern int DwmSetWindowAttribute(IntPtr h, int attr, ref int v, int size);
        public string Choice;          // "version", "dlc" or null
        public string Version;         // "02.11", with Choice "version"
        string title = "", installed = "";
        bool modOn, read;
        readonly List<string> vers = new List<string>();
        readonly Dictionary<string, long> mb = new Dictionary<string, long>();
        readonly ComboBox box;
        readonly Label info;
        readonly FlatButton change;

        static string ShowVer(string v) { return v.StartsWith("0") ? v.Substring(1) : v; }
        internal static string RegionName(string id)
        {
            switch (id)
            {
                case "BCES00569": return T.Zh ? "欧洲" : "Europe";
                case "BCUS98114": return T.Zh ? "北美" : "North America";
                case "BCAS20108": return T.Zh ? "亚洲" : "Asia";
                case "BCJS30001": return T.Zh ? "日本" : "Japan";
            }
            return id;
        }

        public VersionForm(string script, string gt5)
        {
            ReadState(script, gt5);
            Text = T.Get("help.version");
            ClientSize = new Size(600, 420);
            StartPosition = FormStartPosition.CenterParent;
            FormBorderStyle = FormBorderStyle.FixedSingle; MaximizeBox = false; MinimizeBox = false; ShowInTaskbar = false;
            BackColor = Look.Bg; ForeColor = Look.Text; Font = Look.F(10f, FontStyle.Regular);
            try { Icon = Icon.ExtractAssociatedIcon(Application.ExecutablePath); } catch { }
            int x = 24, w = 552, y = 18;
            var head = new Label { Text = T.Get("ver.heading"), Font = Look.F(14f, FontStyle.Bold), AutoSize = true, Location = new Point(x, y) };
            Controls.Add(head);
            // What the game found in this version's code at its last start (GT5\logs\features.txt): read only.
            var has = new FlatButton(T.Get("feat.btn"), Look.Panel, Look.NavHot) { Location = new Point(x + w - 250, y), Size = new Size(250, 30) };
            has.Click += delegate
            {
                using (var f = new FeaturesForm(Path.Combine(gt5, "logs"), Path.Combine(gt5, "build", "gt5.exe"))) f.ShowDialog(this);
            };
            Controls.Add(has); y += 40;
            var yours = new Label { ForeColor = Look.Dim, AutoSize = false, Size = new Size(w, 22), Location = new Point(x, y),
                                    Text = !read || title == "" ? T.Get("ver.unknown")
                                         : installed == "unknown" ? string.Format(T.Get("ver.yours.upd"), RegionName(title), title)
                                         : string.Format(T.Get("ver.yours"), RegionName(title), title, ShowVer(installed)) };
            Controls.Add(yours); y += 32;
            var to = new Label { Text = T.Get("ver.to"), AutoSize = true, Location = new Point(x, y + 4) };
            Controls.Add(to);
            box = new ComboBox { DropDownStyle = ComboBoxStyle.DropDownList, Location = new Point(x + 110, y), Size = new Size(300, 28),
                                 BackColor = Look.Panel, ForeColor = Look.Text, FlatStyle = FlatStyle.Flat };
            for (int i = 0; i < vers.Count; i++)
            {
                string v = vers[i], s = ShowVer(v);
                if (v == "01.00") s = string.Format(T.Get("ver.disc"), s);
                else if (v == "02.11") s = string.Format(T.Get("ver.mm"), s);
                else if (i == vers.Count - 1) s = string.Format(T.Get("ver.newest"), s);
                box.Items.Add(s);
            }
            Controls.Add(box); y += 40;
            info = new Label { AutoSize = false, Size = new Size(w, 66), Location = new Point(x, y) };
            Controls.Add(info); y += 70;
            var note = new Label { Text = T.Get("ver.note"), ForeColor = Look.Dim, Font = Look.F(9f, FontStyle.Regular), AutoSize = false, Size = new Size(w, 40), Location = new Point(x, y) };
            Controls.Add(note); y += 50;
            var line = new Panel { BackColor = Look.Line, Location = new Point(x, y), Size = new Size(w, 1) };
            Controls.Add(line); y += 12;
            var dh = new Label { Text = T.Get("ver.dlc.head"), Font = Look.F(11f, FontStyle.Bold), AutoSize = true, Location = new Point(x, y) };
            Controls.Add(dh); y += 28;
            var dt = new Label { Text = T.Get("ver.dlc.text"), ForeColor = Look.Dim, AutoSize = false, Size = new Size(w, 40), Location = new Point(x, y) };
            Controls.Add(dt); y += 44;
            var dlc = new FlatButton(T.Get("ver.dlc.btn"), Look.Panel, Look.NavHot) { Location = new Point(x, y), Size = new Size(220, 34) };
            dlc.Click += delegate { Choice = "dlc"; Close(); };
            Controls.Add(dlc);
            change = new FlatButton(T.Get("ver.change"), Look.Blue, Color.FromArgb(90, 160, 240)) { Location = new Point(x + w - 260, y), Size = new Size(120, 34) };
            change.Click += delegate
            {
                if (box.SelectedIndex < 0 || box.SelectedIndex >= vers.Count) return;
                Choice = "version"; Version = vers[box.SelectedIndex]; Close();
            };
            Controls.Add(change);
            var close = new FlatButton(T.Get("uw.close"), Look.Panel, Look.NavHot) { Location = new Point(x + w - 130, y), Size = new Size(130, 34) };
            close.Click += delegate { Close(); };
            Controls.Add(close);
            box.SelectedIndexChanged += delegate { Explain(); };
            int at = vers.IndexOf(installed);
            // An update whose version can't be read is most often 2.11 copied in by hand for the Master Mod: 2.11 is
            // offered first rather than 1.00 (which would remove the update's data).
            if (at < 0 && installed == "unknown") at = vers.IndexOf("02.11");
            if (box.Items.Count > 0) box.SelectedIndex = at >= 0 ? at : 0;
            Explain();
        }

        protected override void OnHandleCreated(EventArgs e)
        {
            base.OnHandleCreated(e);
            try { int on = 1; if (DwmSetWindowAttribute(Handle, 20, ref on, 4) != 0) DwmSetWindowAttribute(Handle, 19, ref on, 4); } catch { }
        }

        // game_version.ps1 -Show: title=, installed=, mod=, then version=<v> mb=<n> for each version.
        void ReadState(string script, string gt5)
        {
            try
            {
                var psi = new ProcessStartInfo("powershell.exe",
                    "-NoProfile -ExecutionPolicy Bypass -File \"" + script + "\" -Show -Gt5 \"" + gt5 + "\"")
                { UseShellExecute = false, CreateNoWindow = true, RedirectStandardOutput = true, StandardOutputEncoding = Encoding.UTF8 };
                using (var p = Process.Start(psi))
                {
                    string all = p.StandardOutput.ReadToEnd();
                    p.WaitForExit(20000);
                    foreach (string raw in all.Split('\n'))
                    {
                        string l = raw.Trim();
                        if (l.StartsWith("title=")) title = l.Substring(6);
                        else if (l.StartsWith("installed=")) installed = l.Substring(10);
                        else if (l.StartsWith("mod=")) modOn = l.Substring(4) == "1";
                        else if (l.StartsWith("version="))
                        {
                            var m = Regex.Match(l, @"^version=([\d.]+) mb=(\d+)");
                            if (m.Success) { vers.Add(m.Groups[1].Value); mb[m.Groups[1].Value] = long.Parse(m.Groups[2].Value, CultureInfo.InvariantCulture); }
                        }
                    }
                    read = installed != "";
                }
            }
            catch { read = false; }
        }

        void Explain()
        {
            string v = box.SelectedIndex >= 0 && box.SelectedIndex < vers.Count ? vers[box.SelectedIndex] : null;
            bool can = v != null && v != installed && !modOn;
            change.Enabled = can;
            change.BackColor = can ? Look.Blue : Look.Panel;
            change.ForeColor = can ? Look.Text : Look.Dim;
            info.ForeColor = Look.Text;
            if (v == null) { info.Text = T.Get("ver.unknown"); return; }
            if (v == installed) { info.Text = T.Get("ver.same"); return; }
            if (modOn) { info.Text = T.Get("ver.modon"); info.ForeColor = Color.FromArgb(240, 190, 90); return; }
            if (v == "01.00") { info.Text = T.Get("ver.to100"); return; }
            long n; mb.TryGetValue(v, out n);
            string s = n > 0 ? string.Format(T.Get("ver.dl"), n) : T.Get("ver.dl0");
            double a, b;
            if (double.TryParse(v, NumberStyles.Float, CultureInfo.InvariantCulture, out a) && double.TryParse(installed, NumberStyles.Float, CultureInfo.InvariantCulture, out b) && a < b)
                s += " " + T.Get("ver.back");
            info.Text = s;
        }
    }

    // ---- What this game version has (Game version and DLC > the button at the top) ----------------------------------
    // At each start the game looks in this version's code for what each of its features works on and writes
    // GT5\logs\features.txt (gt5_features.cpp): a "game" line (title id, release), a "written" line and one "feature" line
    // each (id, works|missing, on|off, kind, switches, English name, why). This window only reads that file.
    class FeaturesForm : Form
    {
        [DllImport("dwmapi.dll")] static extern int DwmSetWindowAttribute(IntPtr h, int attr, ref int v, int size);

        // The launcher's own name for each feature (its translations come with it); one it doesn't know shows the
        // game's English name.
        static readonly Dictionary<string, string> Names = new Dictionary<string, string>
        {
            { "ultrawide", "feat.ultrawide" }, { "cockpit_view", "feat.cockpit" }, { "outside_fov", "ofov" },
            { "chase_view", "chdist" }, { "orbit_camera", "orbit" }, { "free_camera", "feat.freecam" },
            { "car_hud", "feat.hud" }, { "radar", "hradar" }, { "telemetry", "tele" },
            { "car_detail", "cardetail" }, { "world_detail", "worlddetail" }, { "shadows", "shadowdist" },
            { "shadow_rate", "shadowrate" }, { "shadow_far_rate", "farshadowrate" }, { "reflection_rate", "envrate" },
            { "no_crowd", "nocrowd" }, { "no_window_fx", "noglassfx" }, { "car_no_shadow", "carnoshadow" },
            { "car_no_reflect", "carnoreflect" }, { "car_shadow_near", "carshadownear" }, { "car_shadow_rough", "carshadowrough" },
            { "auto_detail", "autodetail" }, { "no_mirror", "nomirror" }, { "no_interior", "nointerior" },
            { "race_size", "racecars" }, { "mod_files", "feat.modfiles" }, { "mod_car_stats", "mod.car-stats" },
            { "music", "mymusic" }, { "finish_music", "musicfinishline" }, { "fix_script_arrays", "feat.fixarrays" },
            { "fix_script_errors", "feat.fixerrors" }, { "fix_one_make", "feat.fixonemake" },
            { "button_symbols", "symbols" }, { "lan", "nav.lan" },
        };

        // gt5_find_release_name()'s names; null = a release the game's list doesn't know
        static string Ver(string release)
        {
            switch (release)
            {
                case "Europe 1.00": case "Asia 1.00": return "1.00";
                case "2.11": return "2.11";
                case "2.17": return "2.17";
                case "Asia 2.01": return "2.01";
            }
            return null;
        }

        public FeaturesForm(string logs, string exe)
        {
            Text = T.Get("feat.head");
            ClientSize = new Size(560, 560);
            StartPosition = FormStartPosition.CenterParent;
            FormBorderStyle = FormBorderStyle.FixedSingle; MaximizeBox = false; MinimizeBox = false; ShowInTaskbar = false;
            BackColor = Look.Bg; ForeColor = Look.Text; Font = Look.F(10f, FontStyle.Regular);
            try { Icon = Icon.ExtractAssociatedIcon(Application.ExecutablePath); } catch { }
            int x = 24, w = 512, y = 18;
            Controls.Add(new Label { Text = T.Get("feat.head"), Font = Look.F(14f, FontStyle.Bold), AutoSize = true, Location = new Point(x, y) });
            y += 40;

            string file = Path.Combine(logs, "features.txt"), title = "", release = "", written = "";
            var rows = new List<string[]>();
            try
            {
                if (File.Exists(file))
                    foreach (string raw in File.ReadAllLines(file, Encoding.UTF8))
                    {
                        if (raw.StartsWith("#")) continue;
                        string[] c = raw.TrimEnd('\r').Split('\t');
                        if (c[0] == "game" && c.Length >= 3) { title = c[1]; release = c[2]; }
                        else if (c[0] == "written" && c.Length >= 2) written = c[1];
                        else if (c[0] == "feature" && c.Length >= 7) rows.Add(c);
                    }
            }
            catch { rows.Clear(); }

            string top;
            if (rows.Count == 0) top = T.Get("feat.none");
            else
            {
                string v = Ver(release);
                top = v != null ? string.Format(T.Get("ver.yours"), VersionForm.RegionName(title), title, v)
                                : string.Format(T.Get("feat.game"), VersionForm.RegionName(title), title);
                top += "\n" + string.Format(T.Get("feat.from"), written);
                try { if (File.Exists(exe) && File.GetLastWriteTimeUtc(exe) > File.GetLastWriteTimeUtc(file)) top += "\n" + T.Get("feat.old"); }
                catch { }
            }
            Controls.Add(new Label { Text = top, ForeColor = Look.Dim, AutoSize = false, Size = new Size(w, 66), Location = new Point(x, y) });
            y += 72;

            var list = new Panel { Location = new Point(x, y), Size = new Size(w, 320), AutoScroll = true, BackColor = Look.Panel };
            int ry = 8;
            foreach (var c in rows)
            {
                string key;
                string name = Names.TryGetValue(c[1], out key) ? T.Get(key) : T.Tr(c[6]);
                bool works = c[2] == "works";
                Color col = works ? Look.Text : Look.Dim;
                list.Controls.Add(new Label { Text = name, ForeColor = col, AutoSize = false, AutoEllipsis = true,
                                              Size = new Size(w - 220, 22), Location = new Point(10, ry) });
                list.Controls.Add(new Label { Text = T.Get(works ? "feat.works" : "feat.not"), ForeColor = col, AutoSize = false,
                                              Size = new Size(180, 22), Location = new Point(w - 210, ry), TextAlign = ContentAlignment.TopRight });
                ry += 24;
            }
            Controls.Add(list); y += 330;

            Controls.Add(new Label { Text = T.Get("feat.note"), ForeColor = Look.Dim, Font = Look.F(9f, FontStyle.Regular), AutoSize = false,
                                     Size = new Size(w, 40), Location = new Point(x, y) });
            var close = new FlatButton(T.Get("uw.close"), Look.Panel, Look.NavHot) { Location = new Point(x + w - 130, ClientSize.Height - 48), Size = new Size(130, 34) };
            close.Click += delegate { Close(); };
            Controls.Add(close);
        }

        protected override void OnHandleCreated(EventArgs e)
        {
            base.OnHandleCreated(e);
            try { int on = 1; if (DwmSetWindowAttribute(Handle, 20, ref on, 4) != 0) DwmSetWindowAttribute(Handle, 19, ref on, 4); } catch { }
        }
    }

    // The GT5 Master Mod in one window (Help > GT5 Master Mod): what is installed, the newest version on the mod's site,
    // and one button that does the rest (master_mod.ps1 -Get, after game_version.ps1 -To 2.11 when the game isn't there).
    // What it shows comes from master_mod.ps1 -Show; the work is the main window's (RunMasterMod).
    class MasterModForm : Form
    {
        [DllImport("dwmapi.dll")] static extern int DwmSetWindowAttribute(IntPtr h, int attr, ref int v, int size);
        public string Choice;          // "get", "remove", "zip" or null
        public bool NeedsVersion;      // with "get": the game goes to 2.11 first
        string title = "", version = "", mod = "", mmver = "", newest = "";
        long mb211 = -1;

        public MasterModForm(string script, string gt5)
        {
            ReadState(script, gt5);
            Text = T.Get("help.mm");
            ClientSize = new Size(600, 380);
            StartPosition = FormStartPosition.CenterParent;
            FormBorderStyle = FormBorderStyle.FixedSingle; MaximizeBox = false; MinimizeBox = false; ShowInTaskbar = false;
            BackColor = Look.Bg; ForeColor = Look.Text; Font = Look.F(10f, FontStyle.Regular);
            try { Icon = Icon.ExtractAssociatedIcon(Application.ExecutablePath); } catch { }
            int x = 24, w = 552, y = 18;
            Controls.Add(new Label { Text = T.Get("help.mm"), Font = Look.F(14f, FontStyle.Bold), AutoSize = true, Location = new Point(x, y) });
            y += 40;
            Controls.Add(new Label { Text = T.Get("mm.about"), ForeColor = Look.Dim, AutoSize = false, Size = new Size(w, 58), Location = new Point(x, y) });
            y += 64;
            // version "": an update whose version can't be read (data copied in by hand without its PARAM.SFO); the mod's
            // own check of the game's files decides, so the button doesn't offer to change the version.
            string game = title == "" ? T.Get("ver.unknown")
                        : version == "" ? string.Format(T.Get("ver.yours.upd"), VersionForm.RegionName(title), title)
                        : string.Format(T.Get("ver.yours"), VersionForm.RegionName(title), title, version);
            Controls.Add(new Label { Text = game, AutoSize = false, Size = new Size(w, 22), Location = new Point(x, y) });
            y += 26;
            string have = mmver != "" ? string.Format(T.Get("mm.installed"), mmver) : mod != "" ? string.Format(T.Get("mm.installed.other"), mod) : T.Get("mm.none");
            Controls.Add(new Label { Text = have, AutoSize = false, Size = new Size(w, 22), Location = new Point(x, y) });
            y += 26;
            Controls.Add(new Label { Text = newest != "" ? string.Format(T.Get("mm.newest"), newest) : T.Get("mm.offline"),
                                     ForeColor = newest != "" ? Look.Text : Color.FromArgb(240, 190, 90), AutoSize = false, Size = new Size(w, 22), Location = new Point(x, y) });
            y += 34;
            // What the button does, in one go.
            bool can = title != "" && newest != "";
            string info, btn;
            NeedsVersion = version != "2.11" && version != "";
            if (title == "") { info = ""; btn = T.Get("mm.btn.install"); }
            else if (newest == "") { info = T.Get("mm.do.offline"); btn = T.Get("mm.btn.install"); }
            else if (NeedsVersion) { info = mb211 > 0 ? string.Format(T.Get("mm.do.ver"), mb211) : T.Get("mm.do.ver0"); btn = T.Get("mm.btn.install"); }
            else if (mmver == "" && mod == "") { info = string.Format(T.Get("mm.do.new"), newest); btn = T.Get("mm.btn.install"); }
            else if (mmver == newest) { info = T.Get("mm.do.same"); btn = T.Get("mm.btn.same"); can = false; }
            else { info = string.Format(T.Get("mm.do.upd"), newest); btn = string.Format(T.Get("mm.btn.update"), newest); }
            // With a mod installed and the game not at 2.11 the version can't change: remove it first (game_version.ps1 refuses).
            if (NeedsVersion && mod != "") { info = T.Get("ver.modon"); can = false; }
            Controls.Add(new Label { Text = info, AutoSize = false, Size = new Size(w, 62), Location = new Point(x, y) });
            y += 66;
            Controls.Add(new Label { Text = T.Get("mm.save"), ForeColor = Look.Dim, Font = Look.F(9f, FontStyle.Regular), AutoSize = false, Size = new Size(w, 36), Location = new Point(x, y) });
            y += 44;
            var zip = new FlatButton(T.Get("mm.btn.zip"), Look.Panel, Look.NavHot) { Location = new Point(x, y), Size = new Size(130, 34) };
            zip.Click += delegate { Choice = "zip"; Close(); };
            Controls.Add(zip);
            if (mod != "")
            {
                var rem = new FlatButton(T.Get("mm.btn.remove"), Look.Panel, Look.NavHot) { Location = new Point(x + 140, y), Size = new Size(110, 34) };
                rem.Click += delegate { Choice = "remove"; Close(); };
                Controls.Add(rem);
            }
            var get = new FlatButton(btn, can ? Look.Blue : Look.Panel, can ? Color.FromArgb(90, 160, 240) : Look.Panel) { Location = new Point(x + w - 300, y), Size = new Size(160, 34), Enabled = can };
            if (!can) get.ForeColor = Look.Dim;
            get.Click += delegate { Choice = "get"; Close(); };
            Controls.Add(get);
            var close = new FlatButton(T.Get("uw.close"), Look.Panel, Look.NavHot) { Location = new Point(x + w - 130, y), Size = new Size(130, 34) };
            close.Click += delegate { Close(); };
            Controls.Add(close);
        }

        protected override void OnHandleCreated(EventArgs e)
        {
            base.OnHandleCreated(e);
            try { int on = 1; if (DwmSetWindowAttribute(Handle, 20, ref on, 4) != 0) DwmSetWindowAttribute(Handle, 19, ref on, 4); } catch { }
        }

        // master_mod.ps1 -Show: title=, version=, mod=, mmver=, newest=, file=, mb211=
        void ReadState(string script, string gt5)
        {
            try
            {
                var psi = new ProcessStartInfo("powershell.exe",
                    "-NoProfile -ExecutionPolicy Bypass -File \"" + script + "\" -Show -Gt5 \"" + gt5 + "\"")
                { UseShellExecute = false, CreateNoWindow = true, RedirectStandardOutput = true, StandardOutputEncoding = Encoding.UTF8 };
                using (var p = Process.Start(psi))
                {
                    string all = p.StandardOutput.ReadToEnd();
                    p.WaitForExit(40000);
                    foreach (string raw in all.Split('\n'))
                    {
                        string l = raw.Trim();
                        if (l.StartsWith("title=")) title = l.Substring(6);
                        else if (l.StartsWith("version=")) version = l.Substring(8);
                        else if (l.StartsWith("mod=")) mod = l.Substring(4);
                        else if (l.StartsWith("mmver=")) mmver = l.Substring(6);
                        else if (l.StartsWith("newest=")) newest = l.Substring(7);
                        else if (l.StartsWith("mb211=")) long.TryParse(l.Substring(6), NumberStyles.Integer, CultureInfo.InvariantCulture, out mb211);
                    }
                }
            }
            catch { }
        }
    }

    // ---- The update window (#39) -----------------------------------------------------------------------
    // "Update now" used to open update.ps1 in a console window. The launcher can't show the progress
    // itself, as it closes so the build can replace GT5Launcher.exe; it starts a copy of itself
    // (GT5Updater.exe in %TEMP%) with --update-window, and the copy runs update.ps1 without a console:
    // the player's own Photo Mode pictures behind it (the GT logo when there are none), a car that drives
    // along one bar following the real steps (the build's own [n/total] count), the full text one click
    // away and in GT5\logs\update.log, and the new launcher opened at the end.
    class UpdateForm : Form
    {
        [DllImport("dwmapi.dll")] static extern int DwmSetWindowAttribute(IntPtr h, int attr, ref int v, int size);
        static readonly Regex NinjaLine = new Regex(@"^\[(\d+)/(\d+)\]");
        static readonly Regex SwitchLine = new Regex(@"^Switching from (.+) to (.+)$");
        static readonly Regex AddProgress = new Regex(@"^GT5_ADD (\w+) (\d+|-) ?(.*)$");
        // gt5.exe --prepare-shaders: "GT5_SHADERS done total" (rsx_shader_prep.inc)
        internal static readonly Regex ShaderLine = new Regex(@"^GT5_SHADERS (\d+) (\d+)$");
        // update.ps1 before the work (GT5\scripts\update_estimate.py): "GT5_ESTIMATE total relift build finish", seconds
        static readonly Regex EstimateLine = new Regex(@"^GT5_ESTIMATE (\d+) (\d+) (\d+) (\d+)$");
        double estRelift, estBuild;   // 0: no estimate (an older update.ps1); the steps keep their old guesses
        string addPrev;   // the step's words while an add-on runs
        readonly Paths P;
        readonly string relaunch;
        readonly string[] updArgs;
        readonly bool modsOnly;   // -Mods: the game built again for the mods (Mods page), no switch
        Process proc;
        readonly object qlock = new object();
        readonly List<string> queue = new List<string>();
        readonly List<string> tail = new List<string>();   // the last lines, for Details (the log has them all)
        bool tailChanged;
        StreamWriter log;
        readonly System.Windows.Forms.Timer tick = new System.Windows.Forms.Timer();
        readonly DateTime t0 = DateTime.Now;
        DateTime stepT0 = DateTime.Now, exitSeen = DateTime.MinValue, doneAt = DateTime.MinValue;
        // Each step owns a slice [lo, hi] of the bar. A step that prints no count creeps through its slice
        // over about `secs`; the build follows ninja's own count.
        double lo, hi = 0.05, within, shown, secs = 20;
        bool counted, relifted, finished, failed, upToDate, opened, putBack;
        string step, sub = "", raw = "", label = "", failMsg = "";
        readonly List<string> photos = new List<string>();
        Image bg, logo;
        int photoIdx;
        DateTime photoT = DateTime.Now;
        float wheel;
        readonly TextBox details;
        readonly FlatButton detailsBtn, openBtn, closeBtn;

        public UpdateForm(string root, string launcher, string[] args)
        {
            P = new Paths(root);
            relaunch = launcher;
            updArgs = args;
            modsOnly = Array.IndexOf(args, "-Mods") >= 0;
            try { T.SetLang(new Settings(P.Settings).Get("GT5_LAUNCHER_LANG")); } catch { }
            step = T.Get("uw.start");
            Text = T.Get(modsOnly ? "uw.mtitle" : "uw.title");
            ClientSize = new Size(960, 540);
            StartPosition = FormStartPosition.CenterScreen;
            FormBorderStyle = FormBorderStyle.FixedSingle; MaximizeBox = false;
            BackColor = Look.Bg; ForeColor = Look.Text;
            SetStyle(ControlStyles.AllPaintingInWmPaint | ControlStyles.OptimizedDoubleBuffer | ControlStyles.UserPaint, true);
            try { Icon = Icon.ExtractAssociatedIcon(Application.ExecutablePath); } catch { }
            try { if (File.Exists(P.Icon0)) logo = Image.FromStream(new MemoryStream(File.ReadAllBytes(P.Icon0))); } catch { }
            FindPhotos();
            NextPhoto();

            details = new TextBox
            {
                Multiline = true, ReadOnly = true, ScrollBars = ScrollBars.Vertical, WordWrap = false,
                BackColor = Color.FromArgb(10, 11, 15), ForeColor = Look.Dim, BorderStyle = BorderStyle.None,
                Font = new Font("Consolas", 9f), Location = new Point(24, 24), Size = new Size(912, 330), Visible = false
            };
            Controls.Add(details);
            detailsBtn = new FlatButton(T.Get("uw.details"), Look.Panel, Look.NavHot) { Size = new Size(130, 34), Location = new Point(806, 490) };
            detailsBtn.Click += delegate { ShowDetails(!details.Visible); };
            Controls.Add(detailsBtn);
            openBtn = new FlatButton(T.Get("uw.open"), Look.Blue, Color.FromArgb(90, 160, 240)) { Size = new Size(170, 34), Location = new Point(482, 490), Visible = false };
            openBtn.Click += delegate { OpenLauncher(); Close(); };
            Controls.Add(openBtn);
            closeBtn = new FlatButton(T.Get("uw.close"), Look.Panel, Look.NavHot) { Size = new Size(140, 34), Location = new Point(660, 490), Visible = false };
            closeBtn.Click += delegate { Close(); };
            Controls.Add(closeBtn);
            foreach (var bt in new[] { detailsBtn, openBtn, closeBtn }) bt.Font = UF(10f, FontStyle.Regular);

            tick.Interval = 40;
            tick.Tick += delegate { OnTick(); };
            Shown += delegate { Start(); };
        }

        protected override void OnHandleCreated(EventArgs e)
        {
            base.OnHandleCreated(e);
            try { int on = 1; if (DwmSetWindowAttribute(Handle, 20, ref on, 4) != 0) DwmSetWindowAttribute(Handle, 19, ref on, 4); } catch { }
        }

        // Photo Mode saves to hdd0\game\<disc>\USRDIR\photo: the newest pictures first.
        void FindPhotos()
        {
            try
            {
                var found = new List<FileInfo>();
                var games = Path.Combine(P.Gt5, "hdd0", "game");
                if (Directory.Exists(games))
                    foreach (var d in Directory.GetDirectories(games))
                    {
                        var ph = Path.Combine(d, "USRDIR", "photo");
                        if (!Directory.Exists(ph)) continue;
                        foreach (var f in new DirectoryInfo(ph).GetFiles("*.jpg"))
                            if (!f.Name.EndsWith("_t.jpg", StringComparison.OrdinalIgnoreCase)) found.Add(f);   // not the thumbnails
                    }
                found.Sort(delegate(FileInfo a, FileInfo b) { return b.LastWriteTimeUtc.CompareTo(a.LastWriteTimeUtc); });
                for (int i = 0; i < found.Count && i < 40; i++) photos.Add(found[i].FullName);
            }
            catch { }
        }

        void NextPhoto()
        {
            for (int tries = 0; tries < photos.Count; tries++)
            {
                string p = photos[photoIdx % photos.Count]; photoIdx++;
                try
                {
                    var img = Image.FromStream(new MemoryStream(File.ReadAllBytes(p)));
                    if (bg != null) bg.Dispose();
                    bg = img;
                    return;
                }
                catch { }
            }
        }

        void Start()
        {
            if (!File.Exists(P.Update)) { Fail(T.Get("upd.nogit")); return; }
            try
            {
                Directory.CreateDirectory(P.Logs);
                string lp = Path.Combine(P.Logs, "update.log");
                try { if (File.Exists(lp)) File.Copy(lp, Path.Combine(P.Logs, "update.prev.log"), true); } catch { }
                log = new StreamWriter(lp, false, new UTF8Encoding(false));
                log.AutoFlush = true;
                log.WriteLine("update window " + DateTime.Now.ToString("yyyy-MM-dd HH:mm:ss") + ", in " + P.Root);
            }
            catch { log = null; }
            var a = new StringBuilder("-NoProfile -NonInteractive -ExecutionPolicy Bypass -File \"" + P.Update + "\"");
            foreach (var x in updArgs) a.Append(" \"" + x.Replace("\"", "") + "\"");
            var psi = new ProcessStartInfo("powershell.exe", a.ToString());
            psi.WorkingDirectory = P.Root;
            psi.UseShellExecute = false; psi.CreateNoWindow = true;
            psi.RedirectStandardOutput = true; psi.RedirectStandardError = true; psi.RedirectStandardInput = true;
            psi.StandardOutputEncoding = Encoding.UTF8; psi.StandardErrorEncoding = Encoding.UTF8;
            psi.EnvironmentVariables["GIT_TERMINAL_PROMPT"] = "0";
            try
            {
                proc = new Process { StartInfo = psi };
                proc.OutputDataReceived += Got;
                proc.ErrorDataReceived += Got;
                proc.Start();
                // Below normal, and so is everything it starts (git, the compiler): the PC stays usable meanwhile.
                try { proc.PriorityClass = ProcessPriorityClass.BelowNormal; } catch { }
                proc.StandardInput.Close();
                proc.BeginOutputReadLine(); proc.BeginErrorReadLine();
            }
            catch (Exception e) { Fail(e.Message); return; }
            tick.Start();
        }

        void Got(object s, DataReceivedEventArgs e)
        {
            if (e.Data == null) return;
            lock (qlock) queue.Add(e.Data);
        }

        void Step(double l, double h, string text, double expect)
        {
            lo = Math.Max(l, shown); hi = Math.Max(h, lo); step = text; sub = ""; secs = expect; addPrev = null;
            within = 0; counted = false; stepT0 = DateTime.Now;
        }

        // The part of the game a build step belongs to, from ninja's words for it ("Building CXX object
        // CMakeFiles/gt5.dir/generated/ppu_recomp_009.cpp.obj", "Linking CXX executable gt5.exe", a custom step's
        // comment). "" when it isn't one of these.
        static string BuildPart(string what)
        {
            string w = what.Replace('\\', '/');
            if (w.StartsWith("Linking")) return T.Get("uw.b.link");
            if (w.Contains("ps3recomp_runtime.dir")) return T.Get("uw.b.rt");
            if (w.Contains("/generated/") || w.Contains("ppu_native/") || w.StartsWith("Native PPU")) return T.Get("uw.b.main");
            if (w.Contains("/spu/") || w.Contains("spu_dbi/") || w.Contains("spu_native/") || w.Contains("spu_jobs")
                || w.StartsWith("Native SPU") || w.StartsWith("Direct branches")) return T.Get("uw.b.spu");
            if (w.StartsWith("Building")) return T.Get("uw.b.pc");
            return "";
        }

        void Line(string l)
        {
            if (log != null) { try { log.WriteLine(l); } catch { } }
            tail.Add(l); if (tail.Count > 1500) tail.RemoveRange(0, 300); tailChanged = true;
            // The script's own lines are read for the steps, never shown under the bar (Details has them all).
            string t = l.Trim();
            Match m = NinjaLine.Match(t);
            if (m.Success)
            {
                double n = double.Parse(m.Groups[1].Value, CultureInfo.InvariantCulture);
                double of = double.Parse(m.Groups[2].Value, CultureInfo.InvariantCulture);
                if (of > 0)
                {
                    if (n >= of) { Step(0.97, 0.995, T.Get("uw.finish"), 15); return; }
                    if (!counted) { counted = true; stepT0 = DateTime.Now; }
                    within = n / of;
                    // What it is working on, in plain words, then the count: "The game's main code · 120 of 456 steps".
                    string part = BuildPart(t.Substring(m.Length));
                    sub = (part != "" ? part + "  ·  " : "") + string.Format(T.Get("uw.files"), n, of);
                }
                return;
            }
            m = EstimateLine.Match(t);
            if (m.Success)
            {
                double total = double.Parse(m.Groups[1].Value, CultureInfo.InvariantCulture);
                estRelift = double.Parse(m.Groups[2].Value, CultureInfo.InvariantCulture);
                estBuild = double.Parse(m.Groups[3].Value, CultureInfo.InvariantCulture);
                int mins = (int)Math.Round(total / 60.0);
                if (mins > 20) mins = (int)(Math.Round(mins / 5.0) * 5);
                // Under the bar until the end (a failure puts its own line there).
                if (!failed) raw = mins <= 1 ? T.Get("uw.eta1") : string.Format(T.Get("uw.eta"), mins);
                return;
            }
            // The parts update.ps1 builds with the game or next to it (GT5\scripts\addon_common.ps1: "GT5_ADD phase
            // percent words"): shown as what the step is doing, then the step's own words come back.
            m = AddProgress.Match(t);
            if (m.Success)
            {
                string ph = m.Groups[1].Value;
                if (ph == "start") { addPrev = step; step = string.Format(T.Get("uw.addon"), m.Groups[3].Value.Trim()); sub = ""; }
                else if (ph == "done" || ph == "skip" || ph == "fail") { if (addPrev != null) step = addPrev; addPrev = null; sub = ""; }
                else if (addPrev != null && m.Groups[2].Value != "-") sub = m.Groups[2].Value + "%";
                return;
            }
            // The shaders, made again for the new version before the game starts: "Preparing shaders 1,234 of 9,876".
            m = ShaderLine.Match(t);
            if (m.Success)
            {
                double n = double.Parse(m.Groups[1].Value, CultureInfo.InvariantCulture);
                double of = double.Parse(m.Groups[2].Value, CultureInfo.InvariantCulture);
                if (of > 0)
                {
                    if (step != T.Get("uw.shaders")) { Step(0.97, 0.995, T.Get("uw.shaders"), 60); counted = true; }
                    within = Math.Min(1, n / of);
                    sub = string.Format(T.Get("uw.shcount"), n, of);
                }
                return;
            }
            m = SwitchLine.Match(t);
            if (m.Success) { label = m.Groups[2].Value.Trim(); Step(0.02, 0.08, T.Get("uw.fetch"), 15); return; }
            if (t.StartsWith("Reinstalling ")) { label = t.Substring(13).Trim(); Step(0.02, 0.08, T.Get("uw.fetch"), 15); return; }
            if (t.StartsWith("Already on ")) { upToDate = true; return; }
            // update.ps1 -Back (or a switch to the version kept on this PC): the two builds change places, no build.
            if (t.StartsWith("Putting back the build")) { putBack = true; Step(0.1, 0.95, T.Get("uw.back"), 8); return; }
            if (t.StartsWith("ps3recomp:")) { Step(0.08, 0.12, T.Get("uw.prep"), 40); return; }
            // With an estimate, the bar is shared between translating and building as their times are, and each step's
            // creep follows its own estimate; without one (an older update.ps1), as before.
            double mid = estRelift > 0 && estBuild > 0 ? 0.12 + 0.85 * Math.Min(0.8, Math.Max(0.2, estRelift / (estRelift + estBuild))) : 0.55;
            if (t.StartsWith("Re-lifting")) { relifted = true; Step(0.12, mid, T.Get(estRelift > 0 ? "uw.relift2" : "uw.relift"), estRelift > 0 ? estRelift : 600); return; }
            if (t.StartsWith("Building (only what changed)")) { Step(relifted ? mid : 0.12, 0.97, T.Get("uw.build"), estBuild > 0 ? estBuild : 300); return; }
            if (t.StartsWith("The build stopped. Trying again")) { counted = false; return; }   // a retry is Details' business
            if (t.StartsWith("update: ")) { failMsg = t.Substring(8); return; }
        }

        void OnTick()
        {
            List<string> got = null;
            lock (qlock) { if (queue.Count > 0) { got = new List<string>(queue); queue.Clear(); } }
            if (got != null) foreach (var l in got) Line(l);

            if (!finished && proc != null && proc.HasExited)
            {
                // The last lines arrive just after the exit.
                if (exitSeen == DateTime.MinValue) exitSeen = DateTime.Now;
                else if ((DateTime.Now - exitSeen).TotalSeconds > 1.5) Finish(proc.ExitCode);
            }
            if (!finished && !counted)
            {
                double el = (DateTime.Now - stepT0).TotalSeconds;
                within = Math.Min(0.95, 1 - Math.Exp(-el / Math.Max(1, secs)));
            }
            double target = finished && !failed ? 1.0 : lo + (hi - lo) * within;
            if (target > shown) { double d = (target - shown) * 0.12; shown += Math.Max(d, Math.Min(0.0005, target - shown)); }
            wheel += finished ? 0 : (float)(4 + 40 * Math.Max(0, target - shown) * 50);
            if (photos.Count > 1 && (DateTime.Now - photoT).TotalSeconds > 9) { photoT = DateTime.Now; NextPhoto(); }
            if (details.Visible && tailChanged) RefreshDetails();
            if (finished && !failed && !opened && (DateTime.Now - doneAt).TotalSeconds > 2.5)
            {
                opened = true; OpenLauncher(); Close(); return;
            }
            Invalidate();
        }

        void Finish(int code)
        {
            finished = true; doneAt = DateTime.Now;
            if (log != null) { try { log.WriteLine("update.ps1 ended with exit code " + code); } catch { } }
            if (code != 0)
            {
                // update.ps1's own words ("update: close the game first") are for the log; the window says it plainly.
                string f = failMsg.ToLowerInvariant();
                Fail(T.Get(f.Contains("close the game") ? "uw.f.game" : f.Contains("couldn't reach") || f.Contains("couldn't clone") ? "uw.f.net" : "uw.f.other"));
                return;
            }
            within = 1; shown = Math.Max(shown, 0.999);
            step = modsOnly ? T.Get("uw.mdone") : upToDate ? T.Get("uw.uptodate") : label != "" ? string.Format(T.Get(putBack ? "uw.backdone" : "uw.done"), label) : T.Get("uw.donegen");
            sub = T.Get("uw.opening");
        }

        // Segoe UI has no Chinese: Windows then mixes fonts character by character.
        static Font UF(float size, FontStyle st) { return Look.F(size, st); }

        void Fail(string why)
        {
            finished = true; failed = true;
            step = T.Get("uw.failed");
            sub = why.Length > 0 ? char.ToUpperInvariant(why[0]) + why.Substring(1) : why;
            raw = T.Get("uw.log");
            openBtn.Visible = File.Exists(relaunch);
            closeBtn.Visible = true;
            ShowDetails(true);
            Invalidate();
        }

        void ShowDetails(bool on)
        {
            details.Visible = on;
            detailsBtn.Text = T.Get(on ? "uw.hide" : "uw.details");
            if (on) RefreshDetails();
        }

        void RefreshDetails()
        {
            tailChanged = false;
            details.Text = string.Join("\r\n", tail.ToArray());
            details.SelectionStart = details.TextLength; details.ScrollToCaret();
        }

        void OpenLauncher()
        {
            try
            {
                if (!File.Exists(relaunch)) return;
                var psi = new ProcessStartInfo(relaunch) { WorkingDirectory = P.Root, UseShellExecute = true };
                Process.Start(psi);
            }
            catch { }
        }

        protected override void OnFormClosing(FormClosingEventArgs e)
        {
            if (!finished && proc != null && !proc.HasExited && e.CloseReason == CloseReason.UserClosing)
            {
                if (MessageBox.Show(this, T.Get("uw.stop"), T.Get("uw.title"), MessageBoxButtons.YesNo, MessageBoxIcon.Question) != DialogResult.Yes)
                { e.Cancel = true; return; }
                try
                {
                    // update.ps1 and everything it started (git, the build).
                    var k = new ProcessStartInfo("taskkill.exe", "/T /F /PID " + proc.Id) { CreateNoWindow = true, UseShellExecute = false };
                    Process.Start(k).WaitForExit(5000);
                }
                catch { }
                if (log != null) { try { log.WriteLine("stopped from the update window"); } catch { } }
            }
            tick.Stop();
            if (log != null) { try { log.Dispose(); } catch { } log = null; }
            base.OnFormClosing(e);
        }

        protected override void OnPaint(PaintEventArgs e)
        {
            var g = e.Graphics;
            g.SmoothingMode = SmoothingMode.AntiAlias;
            g.TextRenderingHint = System.Drawing.Text.TextRenderingHint.ClearTypeGridFit;
            int W = ClientSize.Width, H = ClientSize.Height;
            // The picture, filling the window.
            if (bg != null)
            {
                float s = Math.Max((float)W / bg.Width, (float)H / bg.Height);
                float iw = bg.Width * s, ih = bg.Height * s;
                g.InterpolationMode = InterpolationMode.HighQualityBilinear;
                g.DrawImage(bg, (W - iw) / 2, (H - ih) / 2, iw, ih);
            }
            else
            {
                using (var b = new LinearGradientBrush(new Rectangle(0, 0, W, H), Color.FromArgb(28, 32, 44), Look.Bg, 90f)) g.FillRectangle(b, 0, 0, W, H);
                if (logo != null && !details.Visible)
                {
                    float lw = 480, lh = lw * logo.Height / logo.Width;
                    g.DrawImage(logo, (W - lw) / 2, 70, lw, lh);
                }
            }
            // A dark band at the bottom for the text.
            var band = new Rectangle(0, H - 210, W, 210);
            using (var b = new LinearGradientBrush(band, Color.FromArgb(0, 8, 9, 12), Color.FromArgb(235, 8, 9, 12), 90f))
                g.FillRectangle(b, band.X, band.Y + 1, band.Width, band.Height);

            using (var f = UF(9.5f, FontStyle.Bold))
            using (var br = new SolidBrush(Color.FromArgb(200, Look.Text)))
                if (!details.Visible) g.DrawString(T.Get(modsOnly ? "uw.mtitle" : "uw.title").ToUpperInvariant(), f, br, 24, 20);

            // The step, its detail and the time so far.
            using (var f = UF(15f, FontStyle.Bold))
            using (var br = new SolidBrush(failed ? Look.AccentHot : Look.Text))
                g.DrawString(step, f, br, 22, H - 190);
            using (var f = UF(10f, FontStyle.Regular))
            using (var br = new SolidBrush(Look.Text))
                g.DrawString(sub, f, br, new RectangleF(24, H - 156, W - 48, 20), new StringFormat { Trimming = StringTrimming.EllipsisCharacter, FormatFlags = StringFormatFlags.NoWrap });
            var el = DateTime.Now - t0;
            string right = (finished ? "" : ((int)(shown * 100)).ToString(CultureInfo.InvariantCulture) + "%   ") +
                           string.Format(CultureInfo.InvariantCulture, "{0}:{1:00}", (int)el.TotalMinutes, el.Seconds);
            using (var f = UF(10f, FontStyle.Regular))
            using (var br = new SolidBrush(Look.Dim))
            {
                var sz = g.MeasureString(right, f);
                g.DrawString(right, f, br, W - 24 - sz.Width, H - 184);
            }

            // The road and the car.
            float rx = 24, rw = W - 48, ry = H - 92, rh = 10;
            using (var b = new SolidBrush(Color.FromArgb(200, 40, 44, 56))) FillRound(g, b, rx, ry, rw, rh);
            float carLen = 66, x = rx + carLen + (float)shown * (rw - carLen);
            using (var b = new LinearGradientBrush(new RectangleF(rx, ry, rw, rh), Look.Blue, Color.FromArgb(120, 190, 255), 0f))
                if (x - rx > 4) FillRound(g, b, rx, ry, x - rx - 6, rh);
            using (var pen = new Pen(Color.FromArgb(110, 255, 255, 255), 2f) { DashPattern = new float[] { 6f, 6f } })
                g.DrawLine(pen, x + 8, ry + rh / 2, rx + rw - 4, ry + rh / 2);
            DrawCar(g, x, ry, failed ? Look.Dim : Look.Accent);

            using (var f = UF(8.5f, FontStyle.Regular))
            using (var br = new SolidBrush(Look.Dim))
                g.DrawString(raw, f, br, new RectangleF(24, H - 70, W - 48 - 290, 18), new StringFormat { Trimming = StringTrimming.EllipsisCharacter, FormatFlags = StringFormatFlags.NoWrap });
        }

        static void FillRound(Graphics g, Brush b, float x, float y, float w, float h)
        {
            if (w < h) w = h;
            using (var p = new GraphicsPath())
            {
                p.AddArc(x, y, h, h, 90, 180);
                p.AddArc(x + w - h, y, h, h, 270, 180);
                p.CloseFigure();
                g.FillPath(b, p);
            }
        }

        // A low coupe seen from the side, its nose at x, its wheels on the road at y.
        void DrawCar(Graphics g, float x, float y, Color body)
        {
            float b = y - 1;
            using (var p = new GraphicsPath())
            {
                p.AddBezier(x - 66, b - 6, x - 66, b - 13, x - 60, b - 15, x - 50, b - 16);
                p.AddBezier(x - 50, b - 16, x - 42, b - 26, x - 26, b - 27, x - 16, b - 17);
                p.AddBezier(x - 16, b - 17, x - 6, b - 16, x, b - 12, x, b - 7);
                p.AddLine(x, b - 7, x - 2, b - 3);
                p.AddLine(x - 2, b - 3, x - 64, b - 3);
                p.CloseFigure();
                using (var br = new SolidBrush(body)) g.FillPath(br, p);
            }
            using (var p = new GraphicsPath())   // the side window
            {
                p.AddBezier(x - 46, b - 17, x - 40, b - 24, x - 28, b - 25, x - 21, b - 18);
                p.AddLine(x - 21, b - 18, x - 46, b - 17);
                p.CloseFigure();
                using (var br = new SolidBrush(Color.FromArgb(220, 20, 24, 34))) g.FillPath(br, p);
            }
            foreach (float wx in new[] { x - 52, x - 15 })
            {
                using (var br = new SolidBrush(Color.FromArgb(18, 18, 22))) g.FillEllipse(br, wx - 6.5f, b - 9, 13, 13);
                using (var br = new SolidBrush(Color.FromArgb(170, 176, 190))) g.FillEllipse(br, wx - 3.5f, b - 6, 7, 7);
                using (var pen = new Pen(Color.FromArgb(18, 18, 22), 1.5f))
                {
                    double a = wheel * Math.PI / 180;
                    float dx = (float)(Math.Cos(a) * 3.5), dy = (float)(Math.Sin(a) * 3.5);
                    g.DrawLine(pen, wx - dx, b - 2.5f - dy, wx + dx, b - 2.5f + dy);
                }
            }
        }
    }

    // ---- Add-ons: rows on the Display page that add something to the game -------------------------------
    // One row each: a name, one line of small text (with an optional link), and one button: Add, or "Added" with
    // Remove beside it. It is there when all its Files exist (read again each time the page is shown and after each
    // run). Add and Remove run its script hidden, with the progress in the launcher (TaskStrip). NVIDIA DLSS is the
    // first; AMD FSR 3 frame generation (add_fsr.ps1) and DLSS Frame Generation (add_dlss.ps1 again, plus one more
    // file) are each one more Addon in LauncherForm.Addons() and their texts in T.
    class Addon
    {
        public string Id;                              // "dlss"
        public string ForKey;                          // the setting it serves (LD_AA): greyed with that setting's row
        public string NameKey;                         // the row's label
        public string NoteKey, NoteAddedKey;           // the small line before and after adding; [[...]] is the link
        public string Link;                            // where that link goes (null: no link)
        public string Script;                          // its script in GT5\scripts
        public string[] AddArgs, RemoveArgs;           // the script's arguments for Add and for Remove
        public string[] Files;                         // all there = added
        public string AddTitleKey, RemoveTitleKey;     // the strip's title while it runs
        public string RemoveAskKey, RemoveTextKey;     // the one question before Remove
        public string AddedKey, NotAddedKey, RemovedKey, NotRemovedKey;   // the status line afterwards
        public string FirstKey;                        // the status line when a choice that needs it is picked
        public string Log;                             // GT5\logs\<Log>.log (Remove: <Log>-remove.log)
        public string WatchPath, CleanOnStop;          // see HelperJob
        public bool Present()
        {
            foreach (var f in Files) if (!File.Exists(f)) return false;
            return true;
        }
    }

    // ---- Helpers: scripts run with no window, their progress inside the launcher ---------------------------
    // One helper run: the script, its arguments, and how the launcher tells that it worked. The add-ons, Vulkan,
    // joining GT.VOL and installing .pkg files are each one of these, run and shown by the TaskStrip.
    class HelperJob
    {
        public string TitleKey;                        // a few plain words: "Adding NVIDIA DLSS"
        public string StartKey = "st.start";           // what the strip says before the script says more
        public string Script;                          // the .ps1
        public List<string> Args = new List<string>();
        public Dictionary<string, string> Env = new Dictionary<string, string>();
        public string[] DoneFiles;                     // all there at the end: it worked (null: exit code 0 says so)
        public bool DoneWhenGone;                      // a removal: it worked when none of DoneFiles is left
        public string Log;                             // GT5\logs\<Log>.log
        public string DoneKey;                         // the sentence after "Done."
        public string WatchPath;                       // a folder or file that grows while it downloads or joins: its size is the figure
        public long WatchTotal;                        // that size when it's finished, if known (then the bar follows it)
        public string CleanOnStop;                     // deleted when Cancel stops it while it downloads (a half fetch would stop the next try)
        public bool AutoHide = true;                   // the strip goes away by itself a few seconds after "Done."
        public Func<string, bool, string> Explain;     // (an output line, it worked) -> the text key for the end, or null
        public Action<bool> Ended;                     // on the window's thread, once the end is shown
    }

    // A script run by powershell.exe with no window at all: CreateNoWindow, its output and errors read on two threads
    // (the window never waits for it), stdin closed so nothing can wait for a key, and the whole process tree in a job
    // object, so Cancel ends all of it (git, cmake, the compiler) and so does the launcher closing or crashing.
    class HelperProcess
    {
        [StructLayout(LayoutKind.Sequential)]
        struct BasicLimits
        {
            public long PerProcessUserTimeLimit, PerJobUserTimeLimit; public uint LimitFlags;
            public UIntPtr MinimumWorkingSetSize, MaximumWorkingSetSize; public uint ActiveProcessLimit;
            public UIntPtr Affinity; public uint PriorityClass, SchedulingClass;
        }
        [StructLayout(LayoutKind.Sequential)]
        struct IoCounters { public ulong ReadOps, WriteOps, OtherOps, ReadBytes, WriteBytes, OtherBytes; }
        [StructLayout(LayoutKind.Sequential)]
        struct ExtendedLimits
        {
            public BasicLimits Basic; public IoCounters Io;
            public UIntPtr ProcessMemoryLimit, JobMemoryLimit, PeakProcessMemoryUsed, PeakJobMemoryUsed;
        }
        [DllImport("kernel32.dll", CharSet = CharSet.Unicode)] static extern IntPtr CreateJobObject(IntPtr attrs, string name);
        [DllImport("kernel32.dll")] static extern bool SetInformationJobObject(IntPtr job, int infoClass, ref ExtendedLimits info, int size);
        [DllImport("kernel32.dll")] static extern bool AssignProcessToJobObject(IntPtr job, IntPtr process);
        [DllImport("kernel32.dll")] static extern bool TerminateJobObject(IntPtr job, uint code);
        [DllImport("kernel32.dll")] static extern bool CloseHandle(IntPtr h);

        // Kind 0: a line. 1: text ended by a lone \r (a progress line that the next one writes over, as in a console).
        // 2: that \r was followed by \n after all, so the text before it was a whole line.
        public struct Item { public int Stream, Kind; public string Text; }
        Process proc;
        IntPtr job = IntPtr.Zero;
        readonly object qlock = new object();
        List<Item> queue = new List<Item>();
        int open;
        DateTime exitSeen = DateTime.MinValue;

        public int Id { get { try { return proc.Id; } catch { return 0; } } }

        // One argument as the command line takes it (quotes, and backslashes before a quote or the end doubled).
        public static string Quote(string a)
        {
            if (a.Length > 0 && a.IndexOfAny(new[] { ' ', '\t', '"' }) < 0) return a;
            var sb = new StringBuilder("\"");
            int bs = 0;
            foreach (char c in a)
            {
                if (c == '\\') { bs++; continue; }
                if (c == '"') { sb.Append('\\', bs * 2 + 1); sb.Append('"'); bs = 0; continue; }
                sb.Append('\\', bs); bs = 0; sb.Append(c);
            }
            sb.Append('\\', bs * 2); sb.Append('"');
            return sb.ToString();
        }

        public string CommandLine(string script, IList<string> args)
        {
            var a = new StringBuilder("-NoProfile -NonInteractive -ExecutionPolicy Bypass -File " + Quote(script));
            foreach (var x in args) a.Append(' ').Append(Quote(x));
            return a.ToString();
        }

        // Throws when powershell.exe can't be started.
        public void Start(string script, IList<string> args, string dir, IDictionary<string, string> env)
        {
            var psi = new ProcessStartInfo("powershell.exe", CommandLine(script, args));
            psi.WorkingDirectory = dir;
            psi.UseShellExecute = false; psi.CreateNoWindow = true; psi.WindowStyle = ProcessWindowStyle.Hidden;
            psi.RedirectStandardOutput = true; psi.RedirectStandardError = true; psi.RedirectStandardInput = true;
            psi.StandardOutputEncoding = Encoding.UTF8; psi.StandardErrorEncoding = Encoding.UTF8;
            psi.EnvironmentVariables["GIT_TERMINAL_PROMPT"] = "0";   // git never waits for a password
            psi.EnvironmentVariables["GCM_INTERACTIVE"] = "never";   // nor opens a sign-in window
            if (env != null) foreach (var kv in env) psi.EnvironmentVariables[kv.Key] = kv.Value;
            proc = new Process { StartInfo = psi };
            proc.Start();
            // Below normal, inherited by what it starts (git, the compiler): the PC stays usable while it builds.
            try { proc.PriorityClass = ProcessPriorityClass.BelowNormal; } catch { }
            try
            {
                job = CreateJobObject(IntPtr.Zero, null);
                var info = new ExtendedLimits();
                info.Basic.LimitFlags = 0x2000;   // JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE
                if (job != IntPtr.Zero && !(SetInformationJobObject(job, 9, ref info, Marshal.SizeOf(typeof(ExtendedLimits))) &&
                                            AssignProcessToJobObject(job, proc.Handle)))
                { CloseHandle(job); job = IntPtr.Zero; }
            }
            catch { job = IntPtr.Zero; }
            try { proc.StandardInput.Close(); } catch { }
            open = 2;
            Read(proc.StandardOutput, 0);
            Read(proc.StandardError, 1);
        }

        void Read(StreamReader r, int stream)
        {
            var th = new Thread(delegate ()
            {
                var buf = new char[4096];
                var sb = new StringBuilder();
                bool cr = false;
                try
                {
                    int n;
                    while ((n = r.Read(buf, 0, buf.Length)) > 0)
                        for (int i = 0; i < n; i++)
                        {
                            char c = buf[i];
                            if (cr) { cr = false; if (c == '\n') { Post(stream, 2, ""); continue; } }
                            if (c == '\r') { Post(stream, 1, sb.ToString()); sb.Length = 0; cr = true; }
                            else if (c == '\n') { Post(stream, 0, sb.ToString()); sb.Length = 0; }
                            else sb.Append(c);
                        }
                }
                catch { }
                if (sb.Length > 0) Post(stream, 0, sb.ToString());
                Interlocked.Decrement(ref open);
            });
            th.IsBackground = true;
            th.Start();
        }

        void Post(int s, int k, string t) { lock (qlock) queue.Add(new Item { Stream = s, Kind = k, Text = t }); }

        public List<Item> Take()
        {
            lock (qlock) { var q = queue; queue = new List<Item>(); return q; }
        }

        // Over: the script has exited and all its output is read (or 3 s after the exit, if something it left
        // behind still holds the pipe).
        public bool Ended
        {
            get
            {
                if (proc == null) return true;
                bool exited;
                try { exited = proc.HasExited; } catch { exited = true; }
                if (!exited) return false;
                if (exitSeen == DateTime.MinValue) exitSeen = DateTime.Now;
                return Thread.VolatileRead(ref open) <= 0 || (DateTime.Now - exitSeen).TotalSeconds > 3;
            }
        }

        public int ExitCode { get { try { return proc.ExitCode; } catch { return -1; } } }

        // Ends the script and everything it started.
        public void Stop()
        {
            if (job != IntPtr.Zero && TerminateJobObject(job, 1)) return;
            try
            {
                var k = new ProcessStartInfo("taskkill.exe", "/T /F /PID " + proc.Id) { CreateNoWindow = true, UseShellExecute = false };
                Process.Start(k).WaitForExit(5000);
            }
            catch { }
            try { if (!proc.HasExited) proc.Kill(); } catch { }
        }

        public void Close()
        {
            if (job != IntPtr.Zero) { CloseHandle(job); job = IntPtr.Zero; }
            try { proc.Dispose(); } catch { }
        }
    }

    // ---- The task strip: questions and progress inside the launcher ---------------------------------------
    // Before, the helpers (DLSS, Vulkan, joining GT.VOL, .pkg files) opened console windows over the launcher, with
    // their own questions in them. Now they run with no window and this strip shows them, docked at the bottom of the
    // page area: on every page, so the rest of the launcher stays usable while one runs. It asks (a question with two
    // buttons), runs one HelperJob at a time, says in a few plain words what is happening with a bar that shows a
    // real figure when the output has one (git's percentages, the build's [n/m], bytes of a download or a joined file;
    // a moving bar when not), has the full text under Details and in GT5\logs\<name>.log, and Cancel. It ends with
    // "Done." or one sentence of what went wrong, and "Open the log". A strip rather than a window of its own: it can't
    // be lost behind the launcher or pop up over the game, and a long build doesn't hold the rest of the launcher.
    class TaskStrip : Panel
    {
        enum Mode { Hidden, Ask, Note, Run, End, Confirm }
        static readonly Regex GitLine = new Regex(@"^(remote:\s*)?(Receiving objects|Resolving deltas|Updating files|Checking out files|Counting objects|Compressing objects|Enumerating objects|Unpacking objects):\s+(\d+)%");
        static readonly Regex GitSize = new Regex(@",\s*([\d.]+)\s*(KiB|MiB|GiB)");
        static readonly Regex NinjaLine = new Regex(@"^\[(\d+)/(\d+)\]");
        static readonly Regex BytesLine = new Regex(@"([\d.]+)\s*(MB|MiB)\s*(?:of|/)\s*([\d.]+)\s*(MB|MiB)", RegexOptions.IgnoreCase);
        static readonly Regex AddProgress = new Regex(@"^GT5_ADD (\w+) (\d+|-) ?(.*)$");
        bool addFmt;       // the script prints GT5_ADD lines: they lead the bar
        string addEnd;     // the words of its last "fail" or "skip" line
        const int Pad = 16;

        public string Logs, Gt5;   // GT5\logs, and the folder the scripts run in
        Mode mode = Mode.Hidden;
        HelperJob job;
        HelperProcess hp;
        string titleKey = "", textKey = "", headKey = "", phase = "st.start", figure = "";
        bool ok, stopped, cleaning;
        double pct = -1, watchPct = -1, shown;
        float marquee;
        DateTime t0, endAt;
        readonly List<string> lines = new List<string>();
        readonly string[] live = new string[2];
        bool linesChanged;
        DateTime detailsT;
        StreamWriter log;
        string logPath;
        Action yes, no, onStopped;
        long watched = -1;
        bool[] watchAlive;
        readonly FlatButton[] btn = new FlatButton[3];
        readonly Action[] act = new Action[3];
        readonly TextBox details;
        readonly System.Windows.Forms.Timer tick = new System.Windows.Forms.Timer();
        readonly Font fTitle = Look.F(10.5f, FontStyle.Bold), fText = Look.F(9.5f, FontStyle.Regular), fBold = Look.F(9.5f, FontStyle.Bold);
        int textY = 40, textH = 20, headW;

        public TaskStrip()
        {
            Dock = DockStyle.Bottom; Visible = false; BackColor = Look.Panel; DoubleBuffered = true;
            for (int i = 0; i < btn.Length; i++)
            {
                int k = i;
                btn[i] = new FlatButton("", Look.NavHot, Look.NavHot) { Height = 30, Visible = false };
                btn[i].Click += delegate { if (act[k] != null) act[k](); };
                Controls.Add(btn[i]);
            }
            details = new TextBox
            {
                Multiline = true, ReadOnly = true, ScrollBars = ScrollBars.Vertical, WordWrap = true, Visible = false,
                BackColor = Color.FromArgb(10, 11, 15), ForeColor = Look.Dim, BorderStyle = BorderStyle.None, Font = new Font("Consolas", 9f)
            };
            Controls.Add(details);
            tick.Interval = 40;
            tick.Tick += delegate { OnTick(); };
            Resize += delegate { Arrange(); };
        }

        public TextBox Details { get { return details; } }
        // A script runs (or its partial download is being removed): nothing else can start meanwhile.
        public bool Busy { get { return mode == Mode.Run || mode == Mode.Confirm || cleaning; } }
        public string Showing { get { return mode.ToString(); } }

        // A question with two buttons; nothing runs until the first is pressed. A question still open is answered
        // with its second button first.
        public bool Ask(string title, string text, string yesKey, string noKey, Action onYes, Action onNo)
        {
            if (Busy) return false;
            DropAsk();
            mode = Mode.Ask; titleKey = title; textKey = text; yes = onYes; no = onNo;
            Buttons(new[] { yesKey, noKey }, new[] { 1, 0 }, new Action[] {
                delegate { var y = yes; yes = null; no = null; Close2(); if (y != null) y(); },
                delegate { var n = no; yes = null; no = null; Close2(); if (n != null) n(); } });
            Open();
            return true;
        }

        // One calm sentence and Close (nothing was started: the game is running, say).
        public void Note(string title, string sentence)
        {
            if (Busy) return;
            DropAsk();
            mode = Mode.Note; titleKey = title; textKey = sentence;
            Buttons(new[] { "uw.close" }, new[] { 0 }, new Action[] { Close2 });
            Open();
        }

        void DropAsk()
        {
            if (mode != Mode.Ask) return;
            var n = no; yes = null; no = null;
            if (n != null) n();
        }

        public bool Run(HelperJob j)
        {
            if (Busy) return false;
            DropAsk();
            job = j; mode = Mode.Run; titleKey = j.TitleKey; phase = j.StartKey; figure = "";
            pct = -1; watchPct = -1; shown = 0; stopped = false; ok = false; onStopped = null; addFmt = false; addEnd = null;
            lines.Clear(); live[0] = live[1] = null; linesChanged = true; watched = -1; t0 = DateTime.Now;
            RunButtons();
            StartLog();
            hp = new HelperProcess();
            if (log != null) { try { log.WriteLine("powershell.exe " + hp.CommandLine(j.Script, j.Args)); } catch { } }
            try { hp.Start(j.Script, j.Args, Gt5, j.Env); }
            catch (Exception e)
            {
                hp = null;
                AddLine("powershell.exe could not be started: " + e.Message);
                Open();
                End(false, "st.failed", "fail.start");
                return true;
            }
            if (j.WatchPath != null) StartWatch(j.WatchPath);
            Open();
            return true;
        }

        void RunButtons()
        {
            Buttons(new[] { details.Visible ? "uw.hide" : "uw.details", "st.cancel" }, new[] { 0, 0 }, new Action[] { ToggleDetails, Cancel });
        }

        // The launcher is closing while a script runs: ask here, in the strip.
        public void AskClose(Action closeNow)
        {
            if (!Busy) { closeNow(); return; }
            if (mode == Mode.Confirm) return;
            mode = Mode.Confirm; textKey = "st.closeask";
            Buttons(new[] { "st.stopclose", "st.keepgoing" }, new[] { 2, 0 }, new Action[] {
                delegate { mode = Mode.Run; RunButtons(); onStopped = closeNow; Cancel(); Arrange(); Invalidate(); },
                delegate { mode = Mode.Run; RunButtons(); Arrange(); Invalidate(); } });
            Open();
        }

        // The launcher closes for another reason (Windows shutting down): end the script and all it started.
        public void Kill() { if (hp != null) hp.Stop(); }

        void Cancel()
        {
            if (hp == null || stopped) return;
            stopped = true;
            btn[1].Enabled = false;
            AddLine("[launcher] stopped by the player");
            hp.Stop();
            Invalidate();
        }

        void Open()
        {
            Visible = true;
            Arrange();
            Invalidate();
            tick.Start();
        }

        // Hides the strip (not while something runs).
        public void Close2()
        {
            if (Busy) return;
            mode = Mode.Hidden;
            details.Visible = false;
            Visible = false;
            tick.Stop();
        }

        // Done and shown: hide now (Play goes on after joining GT.VOL, say).
        public void HideIfDone() { if (mode == Mode.End && ok) Close2(); }

        void StartLog()
        {
            CloseLog();
            logPath = null;
            try
            {
                Directory.CreateDirectory(Logs);
                logPath = Path.Combine(Logs, job.Log + ".log");
                log = new StreamWriter(logPath, false, new UTF8Encoding(false));
                log.AutoFlush = true;
                log.WriteLine("GT5 Launcher, " + DateTime.Now.ToString("yyyy-MM-dd HH:mm:ss", CultureInfo.InvariantCulture) + ": " + T.Get(job.TitleKey));
            }
            catch { log = null; }
        }

        void CloseLog()
        {
            if (log == null) return;
            try { log.Dispose(); } catch { }
            log = null;
        }

        void ShowLogFile()
        {
            if (logPath == null || !File.Exists(logPath)) return;
            try { Process.Start(new ProcessStartInfo(logPath) { UseShellExecute = true }); }
            catch
            {
                try { Process.Start(new ProcessStartInfo("notepad.exe", HelperProcess.Quote(logPath)) { UseShellExecute = true }); } catch { }
            }
        }

        void ToggleDetails()
        {
            details.Visible = !details.Visible;
            for (int i = 0; i < btn.Length; i++)
                if (act[i] == (Action)ToggleDetails) { btn[i].Text = T.Get(details.Visible ? "uw.hide" : "uw.details"); FitButton(btn[i]); }
            if (details.Visible) RefreshDetails();
            Arrange();
            Invalidate();
        }

        void RefreshDetails()
        {
            linesChanged = false;
            detailsT = DateTime.Now;
            var sb = new StringBuilder();
            for (int i = Math.Max(0, lines.Count - 600); i < lines.Count; i++) sb.Append(lines[i]).Append("\r\n");
            foreach (var l in live) if (l != null) sb.Append(l).Append("\r\n");
            details.Text = sb.ToString();
            details.SelectionStart = details.TextLength;
            details.ScrollToCaret();
        }

        void AddLine(string l)
        {
            lines.Add(l);
            if (lines.Count > 5000) lines.RemoveRange(0, 1000);
            if (log != null) { try { log.WriteLine(l); } catch { } }
            linesChanged = true;
        }

        void Take(HelperProcess.Item it)
        {
            int s = it.Stream;
            if (it.Kind == 1) { live[s] = it.Text; Parse(it.Text); linesChanged = true; return; }
            if (it.Kind == 2) { if (live[s] != null) { AddLine(live[s]); live[s] = null; } return; }
            live[s] = null;   // a new line over a progress line: that one is gone, as in a console
            AddLine(it.Text);
            Parse(it.Text);
        }

        void Phase(string key)
        {
            if (phase == key) return;
            phase = key; pct = -1; watchPct = -1; shown = 0; figure = "";
        }

        static string PhaseOf(string step)
        {
            string l = step.ToLowerInvariant();
            if (l.Contains("fetching") || l.Contains("download")) return "st.download";
            if (l.Contains("building gt5") || l.Contains("building the game")) return "st.buildgame";
            if (l.Contains("configure") || l.Contains("turning")) return "st.prepare";
            if (l.Contains("build")) return "st.build";
            if (l.Contains("remov")) return "st.remove";
            return "st.working";
        }

        static double Mb(double v, string unit)
        {
            return unit.StartsWith("G", StringComparison.OrdinalIgnoreCase) ? v * 1024 : unit.StartsWith("K", StringComparison.OrdinalIgnoreCase) ? v / 1024 : v;
        }

        // What the script is doing, from its own output: the "== step" lines the GT5 scripts print, git's progress,
        // the build's [n/m] count, "x MB of y MB".
        void Parse(string text)
        {
            string t = text.Trim();
            if (t.Length == 0) return;
            // The add scripts' own progress lines (GT5\scripts\addon_common.ps1): the phase, and the whole run's
            // percent, which then leads the bar (git's and the build's own figures only fill in the words).
            Match m = UpdateForm.ShaderLine.Match(t);   /* gt5.exe --prepare-shaders */
            if (m.Success)
            {
                double n = double.Parse(m.Groups[1].Value, CultureInfo.InvariantCulture);
                double of = double.Parse(m.Groups[2].Value, CultureInfo.InvariantCulture);
                if (of > 0)
                {
                    if (phase != "st.shaders") Phase("st.shaders");
                    pct = Math.Min(100, n * 100 / of);
                    figure = string.Format(T.Get("uw.shcount"), n, of);
                }
                return;
            }
            m = AddProgress.Match(t);
            if (m.Success)
            {
                addFmt = true;
                string ph = m.Groups[1].Value;
                string key = ph == "fetch" ? "st.download" : ph == "check" ? "st.prepare" : ph == "build" ? "st.build" :
                             ph == "game" ? "st.buildgame" : ph == "remove" ? "st.remove" : null;
                if (key != null && key != phase) { phase = key; figure = ""; }
                if (m.Groups[2].Value != "-") pct = Math.Min(100, double.Parse(m.Groups[2].Value, CultureInfo.InvariantCulture));
                if (ph == "fail" || ph == "skip") addEnd = m.Groups[3].Value.Trim();
                return;
            }
            if (addFmt)
            {
                m = NinjaLine.Match(t);
                if (m.Success) figure = string.Format(T.Get("uw.files"), double.Parse(m.Groups[1].Value, CultureInfo.InvariantCulture), double.Parse(m.Groups[2].Value, CultureInfo.InvariantCulture));
                return;
            }
            m = GitLine.Match(t);
            if (m.Success)
            {
                if (m.Groups[1].Length > 0) { Phase("st.download"); return; }   // the server counting: no figure yet
                string what = m.Groups[2].Value;
                Phase(what == "Receiving objects" || what == "Unpacking objects" ? "st.download" : "st.unpack");
                pct = double.Parse(m.Groups[3].Value, CultureInfo.InvariantCulture);
                Match sz = GitSize.Match(t);
                double v;
                if (sz.Success && double.TryParse(sz.Groups[1].Value, NumberStyles.Float, CultureInfo.InvariantCulture, out v))
                    figure = string.Format(CultureInfo.InvariantCulture, "{0:0} MB", Mb(v, sz.Groups[2].Value));
                return;
            }
            m = NinjaLine.Match(t);
            if (m.Success)
            {
                double n = double.Parse(m.Groups[1].Value, CultureInfo.InvariantCulture), of = double.Parse(m.Groups[2].Value, CultureInfo.InvariantCulture);
                if (of > 0)
                {
                    if (phase != "st.build" && phase != "st.buildgame") Phase("st.build");
                    pct = Math.Min(100, n * 100 / of);
                    figure = string.Format(T.Get("uw.files"), n, of);
                }
                return;
            }
            m = BytesLine.Match(t);
            if (m.Success)
            {
                double a, b;
                if (double.TryParse(m.Groups[1].Value, NumberStyles.Float, CultureInfo.InvariantCulture, out a) &&
                    double.TryParse(m.Groups[3].Value, NumberStyles.Float, CultureInfo.InvariantCulture, out b) && b > 0)
                {
                    a = Mb(a, m.Groups[2].Value); b = Mb(b, m.Groups[4].Value);
                    pct = Math.Min(100, a * 100 / b);
                    figure = string.Format(CultureInfo.InvariantCulture, "{0:0} MB", a);
                }
                return;
            }
            if (t.StartsWith("== ")) { Phase(PhaseOf(t.Substring(3))); return; }
            if (t.StartsWith("Installing ")) { Phase("st.install"); return; }
            if (t.StartsWith("Copying ")) { Phase("st.copy"); return; }
            if (t.IndexOf("joining them", StringComparison.OrdinalIgnoreCase) >= 0) { Phase("st.join"); return; }
        }

        // The size of WatchPath, on a thread of its own once a second (a folder being downloaded into can hold
        // thousands of files).
        void StartWatch(string path)
        {
            var alive = new[] { true };
            watchAlive = alive;
            var th = new Thread(delegate ()
            {
                while (alive[0])
                {
                    Interlocked.Exchange(ref watched, SizeOf(path));
                    Thread.Sleep(1000);
                }
            });
            th.IsBackground = true;
            th.Start();
        }

        static long SizeOf(string path)
        {
            try
            {
                if (File.Exists(path)) return new FileInfo(path).Length;
                if (!Directory.Exists(path)) return -1;
                long n = 0;
                foreach (var f in Directory.GetFiles(path, "*", SearchOption.AllDirectories)) { try { n += new FileInfo(f).Length; } catch { } }
                return n;
            }
            catch { return -1; }
        }

        void OnTick()
        {
            if (hp != null)
            {
                foreach (var it in hp.Take()) Take(it);
                if (job.WatchPath != null && pct < 0 && (phase == "st.download" || phase == "st.join"))
                {
                    long w = Interlocked.Read(ref watched);
                    if (w > 0)
                    {
                        figure = string.Format(CultureInfo.InvariantCulture, "{0:0} MB", w / 1048576.0);
                        if (job.WatchTotal > 0) watchPct = Math.Min(100, w * 100.0 / job.WatchTotal);
                    }
                }
                if (hp.Ended)
                {
                    foreach (var it in hp.Take()) Take(it);
                    Finish();
                }
            }
            double bar = pct >= 0 ? pct : watchPct;
            if (bar >= 0) shown += (bar / 100.0 - shown) * 0.2;
            else marquee = (marquee + 0.01f) % 1.3f;
            if (details.Visible && linesChanged && (DateTime.Now - detailsT).TotalMilliseconds > 250) RefreshDetails();
            if (mode == Mode.End && ok && job != null && job.AutoHide && !details.Visible && (DateTime.Now - endAt).TotalSeconds > 6 &&
                !RectangleToScreen(ClientRectangle).Contains(Cursor.Position))
                Close2();
            if (mode == Mode.Run || mode == Mode.Confirm) Invalidate();
        }

        void Finish()
        {
            if (watchAlive != null) watchAlive[0] = false;
            for (int s = 0; s < 2; s++) if (live[s] != null) { AddLine(live[s]); live[s] = null; }
            int code = hp.ExitCode;
            hp.Close();
            hp = null;
            AddLine("[launcher] the script ended with exit code " + code + (stopped ? " (stopped)" : ""));
            bool worked;
            if (job.DoneFiles != null)
            {
                int there = 0;
                foreach (var f in job.DoneFiles) if (File.Exists(f)) there++;
                worked = job.DoneWhenGone ? there == 0 : there == job.DoneFiles.Length;
            }
            else worked = code == 0;
            if (worked) { End(true, "st.done", Explained(true) ?? job.DoneKey); return; }
            if (!stopped) { End(false, "st.failed", Explained(false) ?? ByPhase()); return; }
            // Stopped while downloading: what was half fetched goes, so the next try starts clean.
            string clean = job.CleanOnStop;
            if (clean == null || phase != "st.download" || !Inside(clean, Gt5)) { End(false, "st.stopped", "st.again"); return; }
            cleaning = true;
            AddLine("[launcher] removing the part-downloaded " + clean);
            var th = new Thread(delegate ()
            {
                DeleteTree(clean);
                try { BeginInvoke((MethodInvoker)delegate { cleaning = false; End(false, "st.stopped", "st.again"); }); } catch { }
            });
            th.IsBackground = true;
            th.Start();
        }

        static bool Inside(string path, string root)
        {
            try
            {
                string p = Path.GetFullPath(path).TrimEnd('\\'), r = Path.GetFullPath(root).TrimEnd('\\') + "\\";
                return p.StartsWith(r, StringComparison.OrdinalIgnoreCase);
            }
            catch { return false; }
        }

        // git leaves its files read-only, which Directory.Delete won't remove; a process that was just ended can
        // hold a file a moment longer.
        static void DeleteTree(string dir)
        {
            for (int tries = 0; tries < 6 && Directory.Exists(dir); tries++)
            {
                try
                {
                    foreach (var f in Directory.GetFiles(dir, "*", SearchOption.AllDirectories)) { try { File.SetAttributes(f, FileAttributes.Normal); } catch { } }
                    Directory.Delete(dir, true);
                }
                catch { Thread.Sleep(500); }
            }
        }

        // The sentence for the end: the job's own reading of the output first, then what the GT5 scripts say
        // when they stop (in their own words, which stay in Details and the log).
        string Explained(bool worked)
        {
            int from = Math.Max(0, lines.Count - 60);
            if (job.Explain != null)
            {
                if (worked) { for (int i = from; i < lines.Count; i++) { string k = job.Explain(lines[i].Trim(), true); if (k != null) return k; } }
                else for (int i = lines.Count - 1; i >= from; i--) { string k = job.Explain(lines[i].Trim(), false); if (k != null) return k; }
            }
            if (worked) return null;
            // The add scripts say why in their last GT5_ADD line (addon_common.ps1).
            switch (addEnd ?? "")
            {
                case "Game running": return "fail.game";
                case "No internet": return "fail.net";
                case "Update first": return "fail.update";
                case "No game build": return "fail.notbuilt";
                case "No compiler": return "fail.tools";
                case "Build failed": return "fail.build";
                case "No NVIDIA RTX card": return "fail.nonvidia";
            }
            for (int i = lines.Count - 1; i >= from; i--)
            {
                string l = lines[i];
                if (Has(l, "The game is running")) return "fail.game";
                if (Has(l, "internet connection") || Has(l, "Could not resolve host") || Has(l, "unable to access") || Has(l, "Failed to connect")) return "fail.net";
                if (Has(l, "update first")) return "fail.update";
                if (Has(l, "no game build")) return "fail.notbuilt";
                if (Has(l, "set up the compiler") || Has(l, "find clang-cl")) return "fail.tools";
                if (Has(l, "Free some space") || Has(l, "not enough space")) return "fail.space";
                if (Has(l, "No NVIDIA graphics card")) return "fail.nonvidia";
            }
            return null;
        }

        static bool Has(string l, string what) { return l.IndexOf(what, StringComparison.OrdinalIgnoreCase) >= 0; }

        string ByPhase()
        {
            if (phase == "st.download") return "fail.net";
            if (phase == "st.build" || phase == "st.buildgame" || phase == "st.prepare") return "fail.build";
            return "fail.other";
        }

        void End(bool good, string head, string sentence)
        {
            CloseLog();
            mode = Mode.End; ok = good; headKey = head; textKey = sentence; endAt = DateTime.Now;
            if (good) shown = 1;
            var keys = new List<string>(); var acts = new List<Action>();
            if (logPath != null && File.Exists(logPath)) { keys.Add("st.log"); acts.Add(ShowLogFile); }
            keys.Add(details.Visible ? "uw.hide" : "uw.details"); acts.Add(ToggleDetails);
            keys.Add("uw.close"); acts.Add(Close2);
            Buttons(keys.ToArray(), new int[keys.Count], acts.ToArray());
            if (details.Visible) RefreshDetails();
            Arrange();
            Invalidate();
            var j = job;
            if (j != null && j.Ended != null) j.Ended(good);
            if (onStopped != null) { var a = onStopped; onStopped = null; a(); }
        }

        // Styles: 0 plain, 1 blue (the answer that goes ahead), 2 red (stops something).
        void Buttons(string[] keys, int[] styles, Action[] acts)
        {
            for (int i = 0; i < btn.Length; i++)
            {
                bool on = i < keys.Length;
                act[i] = on ? acts[i] : null;
                btn[i].Visible = on;
                if (!on) continue;
                var b = btn[i];
                b.Text = T.Get(keys[i]); b.Enabled = true;
                Color n = styles[i] == 1 ? Look.Blue : styles[i] == 2 ? Look.Accent : Look.NavHot;
                Color h = styles[i] == 1 ? Color.FromArgb(90, 160, 240) : styles[i] == 2 ? Look.AccentHot : Color.FromArgb(52, 57, 74);
                b.Normal = n; b.Hot = h; b.BackColor = n;
                b.FlatAppearance.MouseOverBackColor = h; b.FlatAppearance.MouseDownBackColor = h;
                b.Font = styles[i] == 1 ? Look.F(10f, FontStyle.Bold) : Look.F(10f, FontStyle.Regular);
                FitButton(b);
            }
        }

        static void FitButton(FlatButton b) { b.Width = Math.Max(90, TextRenderer.MeasureText(b.Text, b.Font).Width + 30); }

        string Title()
        {
            if (mode == Mode.Confirm || mode == Mode.Run || mode == Mode.End) return T.Get(job != null ? job.TitleKey : titleKey);
            return T.Get(titleKey);
        }

        // Places the text, buttons and Details for the mode, and sets the strip's height.
        void Arrange()
        {
            int W = Math.Max(320, ClientSize.Width), y;
            if (mode == Mode.Run)
            {
                PlaceButtons(W, 34);
                y = 92;
            }
            else
            {
                headW = mode == Mode.End ? TextRenderer.MeasureText(T.Get(headKey), fBold).Width : 0;
                int w = W - 2 * Pad - (headW > 0 ? headW + 4 : 0);
                textY = 40;
                textH = TextRenderer.MeasureText(T.Get(textKey), fText, new Size(w, 2000), TextFormatFlags.WordBreak | TextFormatFlags.TextBoxControl).Height;
                int by = textY + textH + 12;
                PlaceButtons(W, by);
                y = by + 30 + 14;
            }
            if (details.Visible && (mode == Mode.Run || mode == Mode.End || mode == Mode.Confirm))
            {
                details.SetBounds(Pad, y - 4, W - 2 * Pad, 170);
                y += 180;
            }
            else details.Visible = false;
            if (Height != y)
            {
                Height = y;
                // A new height set during the page area's own layout (this runs on Resize) isn't placed until the
                // next one: without this the strip's bottom went under the edge of the page area.
                if (IsHandleCreated) BeginInvoke((MethodInvoker)delegate { if (Parent != null) Parent.PerformLayout(); });
            }
        }

        void PlaceButtons(int W, int y)
        {
            int total = 0;
            foreach (var b in btn) if (b.Visible) total += b.Width + 8;
            int x = W - Pad - total + 8;
            foreach (var b in btn) if (b.Visible) { b.Location = new Point(x, y); x += b.Width + 8; }
        }

        protected override void OnPaint(PaintEventArgs e)
        {
            base.OnPaint(e);
            var g = e.Graphics;
            int W = ClientSize.Width;
            using (var pen = new Pen(Look.Line)) g.DrawLine(pen, 0, 0, W, 0);
            var flags = TextFormatFlags.NoPrefix | TextFormatFlags.SingleLine | TextFormatFlags.EndEllipsis;
            TextRenderer.DrawText(g, Title(), fTitle, new Rectangle(Pad, 11, W - 2 * Pad - 120, 24), Look.Text, flags);
            if (mode == Mode.Run || mode == Mode.End)
            {
                var el = (mode == Mode.End ? endAt : DateTime.Now) - t0;
                double bar = pct >= 0 ? pct : watchPct;
                string right = (mode == Mode.Run && bar >= 0 ? ((int)bar).ToString(CultureInfo.InvariantCulture) + "%    " : "") +
                               string.Format(CultureInfo.InvariantCulture, "{0}:{1:00}", (int)el.TotalMinutes, el.Seconds);
                TextRenderer.DrawText(g, right, fText, new Rectangle(W - Pad - 160, 12, 160, 22), Look.Dim, flags | TextFormatFlags.Right);
            }
            if (mode == Mode.Run)
            {
                string now = T.Get(stopped ? "st.stopping" : phase);
                TextRenderer.DrawText(g, now, fText, new Point(Pad, 39), Look.Text, TextFormatFlags.NoPrefix);
                if (figure != "" && !stopped)
                {
                    int nw = TextRenderer.MeasureText(g, now, fText, new Size(1000, 30), TextFormatFlags.NoPrefix).Width;
                    TextRenderer.DrawText(g, "·  " + figure, fText, new Point(Pad + nw + 4, 39), Look.Dim, TextFormatFlags.NoPrefix);
                }
                DrawBar(g, Pad, 74, W - 2 * Pad, 6);
                return;
            }
            var wrap = TextFormatFlags.NoPrefix | TextFormatFlags.WordBreak | TextFormatFlags.TextBoxControl;
            int x = Pad;
            if (mode == Mode.End)
            {
                TextRenderer.DrawText(g, T.Get(headKey), fBold, new Point(Pad, textY), headKey == "st.failed" ? Look.AccentHot : Look.Text, TextFormatFlags.NoPrefix);
                x += headW + 4;
            }
            TextRenderer.DrawText(g, T.Get(textKey), fText, new Rectangle(x, textY, W - Pad - x, textH + 4), Look.Text, wrap);
        }

        void DrawBar(Graphics g, float x, float y, float w, float h)
        {
            g.SmoothingMode = SmoothingMode.AntiAlias;
            using (var b = new SolidBrush(Color.FromArgb(40, 44, 56))) Round(g, b, x, y, w, h);
            double bar = pct >= 0 ? pct : watchPct;
            if (stopped) return;
            using (var b = new LinearGradientBrush(new RectangleF(x, y, w, h), Look.Blue, Color.FromArgb(120, 190, 255), 0f))
            {
                if (bar >= 0) { float fw = (float)(w * Math.Max(0, Math.Min(1, shown))); if (fw > 1) Round(g, b, x, y, fw, h); }
                else
                {
                    // No figure: a piece of the bar moving along it.
                    float seg = w * 0.22f, sx = x + (marquee - 0.22f) * w;
                    float a = Math.Max(x, sx), z = Math.Min(x + w, sx + seg);
                    if (z - a > 1) Round(g, b, a, y, z - a, h);
                }
            }
        }

        static void Round(Graphics g, Brush b, float x, float y, float w, float h)
        {
            if (w < h) w = h;
            using (var p = new GraphicsPath())
            {
                p.AddArc(x, y, h, h, 90, 180);
                p.AddArc(x + w - h, y, h, h, 270, 180);
                p.CloseFigure();
                g.FillPath(b, p);
            }
        }
    }

    // ---- The window -----------------------------------------------------------------------------------
    // (partial: the controller, keyboard, big-screen, Basics and search part is at the end of this file, [sofa].)
    partial class LauncherForm : Form
    {
        [DllImport("user32.dll")] static extern int GetWindowLong(IntPtr h, int i);
        [DllImport("user32.dll")] static extern int SetWindowLong(IntPtr h, int i, int v);
        [DllImport("user32.dll")] static extern bool SetWindowPos(IntPtr h, IntPtr after, int x, int y, int w, int hh, uint f);
        [DllImport("user32.dll")] static extern bool ShowWindow(IntPtr h, int cmd);
        [DllImport("user32.dll")] static extern bool SetForegroundWindow(IntPtr h);
        const int GWL_STYLE = -16; const int WS_POPUP = unchecked((int)0x80000000); const int WS_VISIBLE = 0x10000000;
        const int WS_OVERLAPPEDWINDOW = 0x00CF0000;

        readonly Paths P = new Paths();
        Settings S;
        readonly Panel content = new Panel();
        readonly Dictionary<string, Panel> pages = new Dictionary<string, Panel>();
        readonly Dictionary<string, FlatButton> navButtons = new Dictionary<string, FlatButton>();
        FlatButton playButton;
        Label status, versionLabel, updateBadge, latestLabel, installedLabel;
        TextBox notes;
        FlatButton updateButton;
        // The test build beside Update now (a GitHub pre-release named test-build-<n>, made by ship-test.ps1).
        FlatButton testButton, notesRelBtn, notesTestBtn;
        Label testLabel;
        string testTag = "", testBody = "", testDate = "", relBody = "";
        bool testNewer;
        // Update channels (channels.json, published next to update.ps1): the release each channel gives, as read at
        // the last check (null: not read, or no file yet: then Update now gives the newest release, as before), and
        // the releases taken back. The channel row, its line, and "Back to" (the build update.ps1 keeps).
        Dictionary<string, string> chanTags;
        List<string> chanPulled = new List<string>();
        ComboBox chanCombo;
        Label chanLine, backLine;
        FlatButton backButton;
        bool chanQuiet;
        static readonly Color Amber = Color.FromArgb(196, 128, 36), AmberHot = Color.FromArgb(222, 152, 56);
        string page = "nav.play";
        volatile bool running;
        string latestTag = "";
        Image logo;
        // Helpers (add-ons, Vulkan, GT.VOL, .pkg): their questions and progress, at the bottom of the page area.
        TaskStrip strip;
        readonly Dictionary<string, ComboBox> combos = new Dictionary<string, ComboBox>();
        readonly Dictionary<string, AddonRow> addonRows = new Dictionary<string, AddonRow>();
        List<Addon> addons = new List<Addon>();
        string busyAddon;     // the add-on whose script runs now
        bool busyRemove;       // ... to remove it
        bool comboQuiet;       // a list or tick box being set by the launcher itself (nothing saved, nothing asked)
        bool closeNow;         // "Stop and close" was pressed
        GpuInfo Gpu;           // what this PC's graphics cards can run (NVIDIA DLSS needs an RTX card)
        // The line after a crash or a freeze (ProblemReport): the run it is about, its sentence, what the line said
        // before it, and its buttons.
        RunVerdict repRun;
        string repText, repBefore;
        bool repSaved, repOne;   // repOne: the one-button line (Make a report) of a run the game left a note about
        FlatButton repSave, repPage, repHide, repMake;
        DateTime runStart;       // when the running game was started (its report files are the ones written since)
        // Each setting's row, by its key (label, list or tick box, help line; an add-on row joins the row of the
        // setting it serves): a row can be greyed as a whole, and hidden as a whole with the rows below moving up.
        class Row { public string Key; public Panel Page; public int Top, Bottom; public readonly List<Control> Ctl = new List<Control>(); }
        readonly Dictionary<string, Row> rows = new Dictionary<string, Row>();
        // Every page control's place as the page was built (rows hidden above it move it up by their height).
        readonly Dictionary<Control, int> builtTop = new Dictionary<Control, int>();
        // Each list, tick box and number set again from the settings (after the game's own menu changed the file).
        readonly List<Action> refreshers = new List<Action>();
        Action playRefresh;
        // Settings the Vulkan renderer does nothing with yet: their rows are greyed while Vulkan is chosen, with one
        // line under Renderer. The rows the game's own menu hides on Vulkan (rsx_vulkan_backend.c, vk_menu_start, after
        // the Vulkan menu's first stage); take a key out when Vulkan gains that feature.
        static readonly string[] VulkanLacks = { "LD_FG_METHOD", "LD_FRAMEGEN_MULT", "LD_SHADERS", "GT5_PREPARE_SHADERS",
                                                 "GT5_LOOK", "GT5_LOOK_COLOUR", "GT5_LOOK_CONTRAST", "GT5_LOOK_BRIGHT", "GT5_LOOK_WARM", "GT5_LOOK_PIXELS" };
        // New shaders (LD_SHADERS) when not chosen ("" = this): false = wait for them, true = build in the background.
        // The game has the same constant (gt5_settings.h, GT5_SHADERS_BG_DEFAULT): flip both together.
        static readonly bool ShadersBgDefault = true;
        // The smallest window (its inside): the widest page row (the add-on rows, 700) beside the page list, and
        // room for a few rows above Play.
        const int MinClientW = 960, MinClientH = 540;

        readonly bool shots;
        public void SaveScreenshots(string dir)
        {
            Directory.CreateDirectory(dir);
            foreach (var k in new List<string>(pages.Keys))
            {
                ShowPage(k); Application.DoEvents();
                using (var bmp = new Bitmap(Width, Height))
                {
                    DrawToBitmap(bmp, new Rectangle(0, 0, Width, Height));
                    bmp.Save(Path.Combine(dir, "launcher_" + k.Substring(4) + ".png"), System.Drawing.Imaging.ImageFormat.Png);
                }
                // For testing: GT5_SHOT_SCROLL=400,800 also saves each page scrolled down that far (launcher_<page>_s400.png).
                foreach (string s in (Environment.GetEnvironmentVariable("GT5_SHOT_SCROLL") ?? "").Split(new[] { ',' }, StringSplitOptions.RemoveEmptyEntries))
                {
                    int by;
                    if (!int.TryParse(s.Trim(), out by) || by <= 0 || pages[k].DisplayRectangle.Height <= pages[k].ClientSize.Height + by - 200) continue;
                    pages[k].AutoScrollPosition = new Point(0, by); Application.DoEvents();
                    using (var bmp = new Bitmap(Width, Height))
                    {
                        DrawToBitmap(bmp, new Rectangle(0, 0, Width, Height));
                        bmp.Save(Path.Combine(dir, "launcher_" + k.Substring(4) + "_s" + by + ".png"), System.Drawing.Imaging.ImageFormat.Png);
                    }
                    pages[k].AutoScrollPosition = new Point(0, 0);
                }
            }
            // The Help page's Game version and DLC window, with what game_version.ps1 -Show reads for this install.
            if (File.Exists(VersionScript()))
            {
                using (var f = new VersionForm(VersionScript(), P.Gt5))
                {
                    f.StartPosition = FormStartPosition.Manual; f.Location = new Point(-4000, -4000);
                    f.Show(); Application.DoEvents();
                    using (var bmp = new Bitmap(f.Width, f.Height))
                    {
                        f.DrawToBitmap(bmp, new Rectangle(0, 0, f.Width, f.Height));
                        bmp.Save(Path.Combine(dir, "launcher_version.png"), System.Drawing.Imaging.ImageFormat.Png);
                    }
                    f.Close();
                }
            }
            // And the GT5 Master Mod window.
            if (File.Exists(MasterScript()))
            {
                using (var f = new MasterModForm(MasterScript(), P.Gt5))
                {
                    f.StartPosition = FormStartPosition.Manual; f.Location = new Point(-4000, -4000);
                    f.Show(); Application.DoEvents();
                    using (var bmp = new Bitmap(f.Width, f.Height))
                    {
                        f.DrawToBitmap(bmp, new Rectangle(0, 0, f.Width, f.Height));
                        bmp.Save(Path.Combine(dir, "launcher_mastermod.png"), System.Drawing.Imaging.ImageFormat.Png);
                    }
                    f.Close();
                }
            }
            // And Mods > Add patches from RPCS3, with this copy's list when one was fetched before.
            if (File.Exists(ModTools.Script(P)))
            {
                using (var f = new Rpcs3Form(P))
                {
                    f.StartPosition = FormStartPosition.Manual; f.Location = new Point(-4000, -4000);
                    f.Show();
                    var until = DateTime.Now.AddSeconds(30);
                    while (!f.Ready && DateTime.Now < until) { Application.DoEvents(); Thread.Sleep(50); }
                    Application.DoEvents();
                    using (var bmp = new Bitmap(f.Width, f.Height))
                    {
                        f.DrawToBitmap(bmp, new Rectangle(0, 0, f.Width, f.Height));
                        bmp.Save(Path.Combine(dir, "launcher_rpcs3.png"), System.Drawing.Imaging.ImageFormat.Png);
                    }
                    f.Close();
                }
            }
            using (var f = new CarStatsForm(P))
            {
                f.StartPosition = FormStartPosition.Manual; f.Location = new Point(-4000, -4000);
                f.Show();
                Application.DoEvents();
                using (var bmp = new Bitmap(f.Width, f.Height))
                {
                    f.DrawToBitmap(bmp, new Rectangle(0, 0, f.Width, f.Height));
                    bmp.Save(Path.Combine(dir, "launcher_carstats.png"), System.Drawing.Imaging.ImageFormat.Png);
                }
                f.Close();
            }
            // And Mods > Course Maker tracks, with this install's tracks.
            using (var f = new TracksForm(P, null))
            {
                f.StartPosition = FormStartPosition.Manual; f.Location = new Point(-4000, -4000);
                f.Show();
                var until = DateTime.Now.AddSeconds(30);   // the list comes from course_tracks.py
                do { Application.DoEvents(); Thread.Sleep(50); } while (!f.Ready && DateTime.Now < until);
                Application.DoEvents();
                using (var bmp = new Bitmap(f.Width, f.Height))
                {
                    f.DrawToBitmap(bmp, new Rectangle(0, 0, f.Width, f.Height));
                    bmp.Save(Path.Combine(dir, "launcher_tracks.png"), System.Drawing.Imaging.ImageFormat.Png);
                }
                f.Close();
            }
            // And Mods > Ghost laps > Ghosts, with this install's ghosts.
            using (var f = new GhostsForm(P, null))
            {
                f.StartPosition = FormStartPosition.Manual; f.Location = new Point(-4000, -4000);
                f.Show();
                var until = DateTime.Now.AddSeconds(30);   // the list comes from ghosts.py
                do { Application.DoEvents(); Thread.Sleep(50); } while (!f.Ready && DateTime.Now < until);
                Application.DoEvents();
                using (var bmp = new Bitmap(f.Width, f.Height))
                {
                    f.DrawToBitmap(bmp, new Rectangle(0, 0, f.Width, f.Height));
                    bmp.Save(Path.Combine(dir, "launcher_ghosts.png"), System.Drawing.Imaging.ImageFormat.Png);
                }
                f.Close();
            }
            // And Play > Trophies, with this install's trophies.
            TrophySet tro = TrophySet.Load(P, T.Lang, true);
            if (tro != null)
                using (var f = new TrophiesForm(tro))
                {
                    f.StartPosition = FormStartPosition.Manual; f.Location = new Point(-4000, -4000);
                    f.Show();
                    Application.DoEvents();
                    using (var bmp = new Bitmap(f.Width, f.Height))
                    {
                        f.DrawToBitmap(bmp, new Rectangle(0, 0, f.Width, f.Height));
                        bmp.Save(Path.Combine(dir, "launcher_trophies.png"), System.Drawing.Imaging.ImageFormat.Png);
                    }
                    f.Close();
                }
        }

        // (A first start used to pick 720p from the processor count: a graphics choice made from the CPU, while the
        // Play page went on saying 1080p. Every install now starts with the game's own defaults.)
        public LauncherForm(bool screenshots)
        {
            shots = screenshots;
            S = new Settings(P.Settings);
            // v0.1.20-v0.1.22 chose 30 fps by themselves for small CPUs and laptops; it rarely helps, so
            // those installs go back to every frame once (it can be chosen again on the Display page).
            if (S.Get("GT5_LAUNCHER_REV") == "")
            {
                if (!S.Fresh && S.Get("GT5_SPEED") == "30") S.Set("GT5_SPEED", "");
                // Saved again by those versions, the Speed lines became settings of their own (LD_WATCH=2,
                // which the launcher never offers), so 30 fps stayed on with Speed set back.
                if (!S.Fresh && S.Get("LD_WATCH") == "2") { S.Set("LD_WATCH", ""); S.V.Remove("LD_WATCH_PRIORITY"); }
                S.Set("GT5_LAUNCHER_REV", "23");
                if (!S.Fresh) { try { S.Save(); } catch { } }
            }
            T.SetLang(S.Get("GT5_LAUNCHER_LANG"));
            Text = "Gran Turismo 5 — PC";
            BackColor = Look.Bg; ForeColor = Look.Text;
            // A window like any other: its border sizes it, it maximises, and it opens where it was left. The
            // smallest size still shows a whole row of settings (the pages scroll up and down).
            FormBorderStyle = FormBorderStyle.Sizable; MaximizeBox = true;
            AutoScaleMode = AutoScaleMode.Dpi;
            ClientSize = new Size(980, 620);
            MinimumSize = SizeFromClientSize(new Size(MinClientW, MinClientH));
            StartPosition = FormStartPosition.CenterScreen;
            if (!shots) LoadPlacement();
            Gpu = GpuInfo.Read();
            Normalize();
            Font = Look.F(9.5f, FontStyle.Regular);
            try { Icon = Icon.ExtractAssociatedIcon(Application.ExecutablePath); } catch { }
            try { if (File.Exists(P.Icon0)) logo = Image.FromFile(P.Icon0); } catch { }
            DoubleBuffered = true;
            strip = new TaskStrip();   // after the language is known: its fonts are made with it
            strip.Logs = P.Logs; strip.Gt5 = P.Gt5;
            DarkScroll(strip.Details);
            SofaInit();
            Build();
            ShowPage("nav.play");
            // After the window exists: the check answers on the UI thread through BeginInvoke. Unticked ("" or "0")
            // means no check: the tick box writes "1" or nothing.
            Shown += delegate { if (S.Get("GT5_LAUNCHER_AUTOCHECK") == "1" && !shots) CheckForUpdates(false); };
            // The last run, when it crashed or froze and its line wasn't dismissed or used. Screenshots: the line itself
            // with GT5_LAUNCHER_REPORT_TEST=crash / freeze / nostart / graphics / saved, the one-button line of a run the
            // game left a note about with note-freeze / note-crash / note-graphics, and that line once used with made;
            // cpu / cpuold: the words after a start the processor check stopped (the install's own play.err counts too).
            if (!shots) Shown += delegate { CheckLastRun(); };
            else
            {
                string rt = Environment.GetEnvironmentVariable("GT5_LAUNCHER_REPORT_TEST") ?? "";
                // (Once shown, as after a real run: the strip places its buttons only in a window on the screen.)
                if (rt == "cpu" || rt == "cpuold") { bool again = rt == "cpu"; Shown += delegate { CpuNeedsBuild(again ? 1 : 2, again); }; rt = ""; }
                else if (BuildPending(P)) UpdateUnfinished();
                else { int cpu = ProblemReport.CpuRefused(P); if (cpu != 0) CpuNeedsBuild(cpu, false); }
                bool note = rt.StartsWith("note-", StringComparison.Ordinal) || rt == "made";
                string rk = rt.StartsWith("note-", StringComparison.Ordinal) ? rt.Substring(5) : rt;
                if (rt != "") ShowReportLine(new RunVerdict { Note = note, Zip = rt == "made" ? "GT5-report-2026-12-10-1405.zip" : null, ZipDesk = true,
                    Kind = rk == "freeze" || rk == "made" ? RunEnd.Freeze : rk == "nostart" ? RunEnd.NoStart : rk == "graphics" ? RunEnd.Graphics : RunEnd.Crash });
                if (rt == "saved") { repSaved = true; repSave.Visible = false; SetReportText("rep.saved"); }
            }
            // The game's own menu (F1) writes the same settings: read them again whenever the launcher comes to the front.
            Activated += delegate { if (!shots) ReloadSettings(); };
        }

        // Values this launcher can't show as they are, put the way it writes them. At start and after each read.
        void Normalize()
        {
            bool changed = false;
            // Settings this PC's graphics card can't use, from another PC or an older launcher: back to their default.
            // (DLSS's modes only: AMD FSR's run on any card.)
            if (!Gpu.Rtx && S.Get("LD_AA").StartsWith("dl", StringComparison.OrdinalIgnoreCase)) { S.Set("LD_AA", ""); changed = true; }
            if (S.Get("LD_FG_METHOD") == "dlss" && !(Gpu.Rtx && Gpu.RtxFrameGen)) { S.Set("LD_FG_METHOD", ""); changed = true; }
            // The game's video mode (Display > Game's video mode, PS3_VIDEO_MODE): 1080p by default, 720p kept when it
            // is chosen. Until v0.1.214 a 720 here was turned back into 1080, so a hand-set 720 never reached the game
            // (#64); on a screen wider than 16:9 the 720p mode draws races at the full width, sharper across. Anything
            // else the game can't be offered becomes the default.
            { string vm = S.Get("PS3_VIDEO_MODE"); if (vm != "720" && vm != "1080") { S.Set("PS3_VIDEO_MODE", "1080"); changed = true; } }
            // Vulkan saved as the renderer but not in gt5.exe (an older launcher's choice, or a build that left it
            // out): DirectX 12, which is what play.bat starts then anyway.
            if (S.Get("GT5_RENDERER") == "vulkan" && !VulkanBuilt()) { S.Set("GT5_RENDERER", ""); changed = true; }
            if (NormalizeFrameGen()) changed = true;
            // Triggers: "ps3" was v0.1.108's name for the game's own layout, which is the default ("") again.
            if (S.Get("PAD_TRIGGERS").Trim().ToLowerInvariant() == "ps3") { S.Set("PAD_TRIGGERS", ""); changed = true; }
            // The half-rate mod's tick (Game page, GT5_MOD_HALF_RATE) is Frame rate's 30 now: a tick that was on
            // becomes 30 where Frame rate was left unset, and the line goes either way.
            if (S.V.ContainsKey("GT5_MOD_HALF_RATE"))
            {
                if (S.Get("GT5_MOD_HALF_RATE") == "1" && S.Get("GT5_SPEED") == "") S.Set("GT5_SPEED", "30");
                S.V.Remove("GT5_MOD_HALF_RATE");
                changed = true;
            }
            // Frame rate is 60 ("") or 30. A test build's other values: "30fg" is 30, "60" and "auto" are 60.
            string sp = S.Get("GT5_SPEED").Trim().ToLowerInvariant();
            if (sp == "30fg") { S.Set("GT5_SPEED", "30"); changed = true; }
            else if (sp == "60" || sp == "auto") { S.Set("GT5_SPEED", ""); changed = true; }
            // Speed lines an older launcher left after the keys (its 30 fps): saved again without them.
            if (S.HasSpeedLines) changed = true;
            if (changed) SaveQuiet();
        }

        // The settings file again, when it changed since the launcher last read or wrote it (the game's F1 menu writes
        // it too): every list and tick box shows what is in it now.
        void ReloadSettings()
        {
            if (S == null || !S.ChangedOnDisk() || !S.Reload()) return;
            Normalize();
            string was = T.Lang;
            T.SetLang(S.Get("GT5_LAUNCHER_LANG"));
            if (T.Lang != was) { string pg = page; Build(); ShowPage(pg); return; }
            RefreshControls();
        }

        void RefreshControls()
        {
            comboQuiet = true;
            try { foreach (var a in refreshers) a(); }
            finally { comboQuiet = false; }
            if (keyMap != null) { keyMap = KeyBinds.Parse(S.Get("PS3_KEYS")); ShowKeys(); }
            ApplyRows();
            if (playRefresh != null) playRefresh();
        }

        // -- layout --
        void Build()
        {
            Controls.Clear(); pages.Clear(); navButtons.Clear(); combos.Clear(); addonRows.Clear(); rows.Clear();
            builtTop.Clear(); refreshers.Clear(); playRefresh = null; keyMap = null;
            // The pages of the Build before (the launcher's language changed) go. They used to stay in the page area,
            // and the one that was showing kept covering the new pages.
            var old = new List<Control>();
            foreach (Control c in content.Controls) if (c != strip) old.Add(c);
            content.Controls.Clear();
            foreach (var c in old) c.Dispose();
            var header = new Panel { Dock = DockStyle.Top, Height = 118, BackColor = Look.Bg };
            header.Paint += PaintHeader;
            var title = new Label { Text = "GRAN TURISMO 5", Font = Look.F(22f, FontStyle.Bold), ForeColor = Look.Text, AutoSize = true, BackColor = Color.Transparent, Location = new Point(logo != null ? 230 : 28, 26) };
            var sub = new Label { Text = T.Get("subtitle"), Font = Look.F(11f, FontStyle.Regular), ForeColor = Look.Dim, AutoSize = true, BackColor = Color.Transparent, Location = new Point(title.Left + 3, 68) };
            versionLabel = new Label { Font = Look.F(9.5f, FontStyle.Regular), ForeColor = Look.Dim, AutoSize = true, BackColor = Color.Transparent };
            updateBadge = new Label { Font = Look.F(9.5f, FontStyle.Bold), ForeColor = Color.White, BackColor = Look.Blue, AutoSize = true, Padding = new Padding(8, 4, 8, 4), Cursor = Cursors.Hand, Visible = false };
            updateBadge.Click += delegate { ShowPage("nav.updates"); };
            header.Controls.Add(title); header.Controls.Add(sub); header.Controls.Add(versionLabel); header.Controls.Add(updateBadge);
            header.Resize += delegate { PlaceHeaderRight(header); };

            var nav = new Panel { Dock = DockStyle.Left, Width = 180, BackColor = Look.Nav, Padding = new Padding(0, 8, 0, 0) };
            // Online parties only when ticked on the LAN page (GT5_PARTIES), or while this PC is in a party.
            bool parties = S.Get("GT5_PARTIES") == "1" || File.Exists(PartyFile("link_session.json"));
            string[] names = parties ? new[] { "nav.play", "nav.display", "nav.detail", "nav.controls", "nav.game", "nav.mods", "nav.lan", "nav.party", "nav.updates", "nav.help" }
                                     : new[] { "nav.play", "nav.display", "nav.detail", "nav.controls", "nav.game", "nav.mods", "nav.lan", "nav.updates", "nav.help" };
            int y = 10;
            // Ten pages (with Online parties) are one more than the list's height holds at the usual size.
            int pitch = names.Length > 9 ? 41 : 46;
            foreach (var n in names)
            {
                var b = new FlatButton("   " + T.Get(n), Look.Nav, Look.NavHot) { TextAlign = ContentAlignment.MiddleLeft, Font = Look.F(11f, FontStyle.Regular), Size = new Size(180, pitch - 2), Location = new Point(0, y) };
                string key = n;
                b.Click += delegate { ShowPage(key); };
                nav.Controls.Add(b); navButtons[n] = b; y += pitch;
            }

            var bottom = new Panel { Dock = DockStyle.Bottom, Height = 84, BackColor = Look.Panel };
            playButton = new FlatButton(T.Get("play"), Look.Accent, Look.AccentHot) { Font = Look.F(18f, FontStyle.Bold), Size = new Size(230, 56), Anchor = AnchorStyles.Right | AnchorStyles.Top };
            playButton.Click += delegate { Play(); };
            status = new Label { ForeColor = Look.Dim, AutoSize = false, Location = new Point(24, 18), Size = new Size(500, 48), Text = T.Get("ready"), TextAlign = ContentAlignment.MiddleLeft };
            bottom.Controls.Add(playButton); bottom.Controls.Add(status);
            bottom.Resize += delegate { playButton.Location = new Point(bottom.Width - playButton.Width - 24, 14); status.Width = Math.Max(100, playButton.Left - 48); };
            BuildReportLine(bottom);

            content.Dock = DockStyle.Fill; content.BackColor = Look.Bg; content.Padding = new Padding(28, 18, 28, 10);
            Controls.Add(content); Controls.Add(nav); Controls.Add(bottom); Controls.Add(header);

            addons = Addons();
            pages["nav.play"] = BuildPlayPage();
            pages["nav.display"] = BuildDisplayPage();
            pages["nav.detail"] = BuildDetailPage();
            pages["nav.controls"] = BuildControlsPage();
            pages["nav.game"] = BuildGamePage();
            pages["nav.mods"] = BuildModsPage();
            pages["nav.lan"] = BuildLanPage();
            if (parties) pages["nav.party"] = BuildPartyPage();
            pages["nav.updates"] = BuildUpdatesPage();
            pages["nav.help"] = BuildHelpPage();
            foreach (var p in pages.Values)
            {
                foreach (Control c in p.Controls) builtTop[c] = c.Top;   // where each one was put, before any row hides
                p.Dock = DockStyle.Fill; p.Visible = false;
                // Up and down only: the pages are never wider than the window, but when the task strip below made a
                // page shorter, WinForms added a horizontal scroll bar that then stayed.
                p.HorizontalScroll.Maximum = 0; p.HorizontalScroll.Visible = false;
                p.AutoScroll = true;
                DarkScroll(p); content.Controls.Add(p);
            }
            // The strip is docked first (last in the list), so the page fills what's left above it.
            content.Controls.Add(strip);
            strip.SendToBack();
            DarkScroll(notes);
            RefreshVersion();
            PlaceHeaderRight(header);
            bottom.Width = ClientSize.Width;
            ApplyRows();
            RefreshPlayButton();
            SofaBuilt();
        }

        // -- the window's size and place, kept in .gt5\launcher-window.txt ("x y width height max") --
        string PlacementFile { get { return Path.Combine(P.Root ?? P.Gt5, ".gt5", "launcher-window.txt"); } }

        void LoadPlacement()
        {
            try
            {
                var f = File.ReadAllText(PlacementFile).Split(new[] { ' ', '\t', '\r', '\n' }, StringSplitOptions.RemoveEmptyEntries);
                if (f.Length < 4) return;
                var r = new Rectangle(int.Parse(f[0], CultureInfo.InvariantCulture), int.Parse(f[1], CultureInfo.InvariantCulture),
                                      int.Parse(f[2], CultureInfo.InvariantCulture), int.Parse(f[3], CultureInfo.InvariantCulture));
                r.Width = Math.Max(r.Width, MinimumSize.Width); r.Height = Math.Max(r.Height, MinimumSize.Height);
                // Only where it can be seen and dragged: its title bar on a screen there now (a second screen may be gone).
                var bar = new Rectangle(r.X + 40, r.Y, Math.Max(1, r.Width - 80), 30);
                bool seen = false;
                foreach (var s in Screen.AllScreens) if (s.WorkingArea.IntersectsWith(bar)) seen = true;
                if (!seen) return;
                StartPosition = FormStartPosition.Manual;
                Bounds = r;
                if (f.Length > 4 && f[4] == "max") WindowState = FormWindowState.Maximized;
            }
            catch { }
        }

        void SavePlacement()
        {
            if (shots) return;
            try
            {
                var r = WindowState == FormWindowState.Normal ? Bounds : RestoreBounds;
                if (r.Width < 100 || r.Height < 100) return;
                Directory.CreateDirectory(Path.GetDirectoryName(PlacementFile));
                File.WriteAllText(PlacementFile, string.Format(CultureInfo.InvariantCulture, "{0} {1} {2} {3}{4}", r.X, r.Y, r.Width, r.Height,
                                  WindowState == FormWindowState.Maximized ? " max" : ""));
            }
            catch { }
        }

        // -- rows: greyed for the renderer chosen, hidden while they mean nothing (as in the game's menu) --
        // The controls added to page p since `from` belong to the row of `key`, which spans y0..y1 of the page.
        void RowControls(string key, Panel p, int from, int y0, int y1)
        {
            Row r;
            if (!rows.TryGetValue(key, out r)) { rows[key] = r = new Row { Key = key, Page = p, Top = y0, Bottom = y1 }; }
            r.Top = Math.Min(r.Top, y0); r.Bottom = Math.Max(r.Bottom, y1);
            for (int i = from; i < p.Controls.Count; i++) r.Ctl.Add(p.Controls[i]);
        }

        // Vulkan chosen (and in this gt5.exe): its row is greyed for each setting it does nothing with yet.
        bool RowOff(string key)
        {
            // LAN play's rows are greyed unless the game is at 2.11 with the Master Mod (lanReady, BuildLanPage).
            if (key != null && Array.IndexOf(LanRows, key) >= 0 && !lanReady) return true;
            // [releases] A setting of a feature the game didn't find in this version's code, while it's not set (one
            // that is set stays changeable, so it can be cleared).
            if (key != null && featMissing.Contains(key) && !IsOn(S.Get(key))) return true;
            return key != null && VulkanChosen() && Array.IndexOf(VulkanLacks, key) >= 0;
        }

        // [releases] The switches of the features GT5\logs\features.txt says are not on this version (the game writes it
        // at each start: gt5_features.cpp; Help > Game version and DLC > What this version has shows it). Read again
        // when the file changes; left empty when there is none or gt5.exe is newer than it (a change of version builds
        // the game again, and the list is of the version before). The screen shape row is never greyed: 16:9 is in it.
        readonly HashSet<string> featMissing = new HashSet<string>();
        DateTime featFileTime, featExeTime;
        void ReadFeatureList()
        {
            string file = Path.Combine(P.Logs, "features.txt");
            try
            {
                DateTime ft = File.Exists(file) ? File.GetLastWriteTimeUtc(file) : DateTime.MinValue;
                DateTime et = File.Exists(P.Exe) ? File.GetLastWriteTimeUtc(P.Exe) : DateTime.MinValue;
                if (ft == featFileTime && et == featExeTime) return;
                featFileTime = ft; featExeTime = et;
                featMissing.Clear();
                if (ft == DateTime.MinValue || et > ft) return;
                foreach (string raw in File.ReadAllLines(file, Encoding.UTF8))
                {
                    string[] c = raw.TrimEnd('\r').Split('\t');
                    if (c.Length < 6 || c[0] != "feature" || c[2] != "missing" || c[1] == "ultrawide") continue;
                    foreach (string k in c[5].Split(',')) if (k.Trim() != "") featMissing.Add(k.Trim());
                }
            }
            catch { featMissing.Clear(); }
        }
        bool VulkanChosen() { return S.Get("GT5_RENDERER") == "vulkan" && VulkanBuilt(); }

        static bool IsOn(string v)
        {
            v = (v ?? "").Trim().ToLowerInvariant();
            return v != "" && v != "0" && v != "off" && v != "no" && v != "false";
        }
        // Frame generation as the game reads it (rsx_framegen.c): LD_FRAMEGEN set, or a multiplier of 2 or more.
        bool FgOn()
        {
            int m;
            return IsOn(S.Get("LD_FRAMEGEN")) || (int.TryParse(S.Get("LD_FRAMEGEN_MULT"), out m) && m >= 2);
        }
        // AMD's and NVIDIA's generators make one frame between two (2x): the one named, or the one Auto takes here
        // (rsx_framegen.c, fg_method_auto: NVIDIA's where it runs and is added, then AMD's when added, else built-in).
        bool FgOneFrame()
        {
            string m = S.Get("LD_FG_METHOD").ToLowerInvariant();
            if (m == "fsr" || m == "dlss") return true;
            if (m != "") return false;
            var dlss = addons.Find(delegate (Addon a) { return a.Id == "dlss"; });
            var fsr = addons.Find(delegate (Addon a) { return a.Id == "fsr"; });
            return (dlss != null && Gpu.RtxFrameGen && dlss.Present()) || (fsr != null && fsr.Present());
        }

        // [fps30] Frame rate 30 needs the half-rate mod's switch in this gt5.exe: the mod is there, and the last conversion
        // built it in. mods.py leaves a mod out where its place isn't found in the game file (a release it doesn't know);
        // GT5\CMakeLists.txt looks for the same line in src\gen\mods.cpp to hand the switch to the game. A copy without
        // the source folder (only the game and its parts) goes by the mod alone, as before. Looked at again after 2 s at
        // most (RowIdle runs for every row of every page at each change).
        bool halfRateBuilt, halfRateKnown; int halfRateAt;
        bool HalfRateBuilt()
        {
            int now = Environment.TickCount;
            if (halfRateKnown && unchecked(now - halfRateAt) < 2000) return halfRateBuilt;
            halfRateKnown = true; halfRateAt = now;
            return halfRateBuilt = HalfRateBuiltNow();
        }
        bool HalfRateBuiltNow()
        {
            if (!File.Exists(Path.Combine(P.Mods, "half-rate", "mod.json"))) return false;
            string gen = Path.Combine(P.Gt5, "src", "gen");
            if (!Directory.Exists(gen)) return true;
            try
            {
                string mods = Path.Combine(gen, "mods.cpp");
                return File.Exists(mods) && File.ReadAllText(mods).Contains("int g_mod_half_rate");
            }
            catch { return true; }
        }

        // A row that means nothing while another setting has some value is not shown, as in the game's menu
        // (gt5_menu_ui.cpp, row_idle_reason): nothing greyed out, no reasons to read.
        bool RowIdle(string key)
        {
            switch (key)
            {
                case "renderer.note": return !VulkanChosen();
                // 30 is the half-rate mod's switch: no row without it (as the game's menu leaves it out then).
                case "GT5_SPEED": return !HalfRateBuilt();
                // [fps30] Under Frame rate while 30 is chosen and frame generation is off: the next row can show 60.
                case "speed.fgnote": return !HalfRateBuilt() || S.Get("GT5_SPEED") != "30" || FgOn() || RowOff("LD_FRAMEGEN");
                case "LD_FG_METHOD": return !FgOn();
                case "LD_FRAMEGEN_MULT": return !FgOn() || FgOneFrame();
                // [mon] One monitor: nothing to choose (a number set before stays shown).
                case "PS3_MONITOR": return Screen.AllScreens.Length < 2 && S.Get("PS3_MONITOR") == "";
                case "PS3_WINDOW_SIZE":
                    {
                        string w = S.Get("GT5_LAUNCH_WINDOW");
                        return w != "" && !w.Equals("windowed", StringComparison.OrdinalIgnoreCase);
                    }
                case "PS3_MOUSE_STEER_SENS": case "PS3_MOUSE_STEER_CENTER": return !IsOn(S.Get("PS3_MOUSE_STEER"));
                // [radar] Its style, range, place and size with the radar off; the own place's two numbers without "Own place"
                // (or both set by hand: the game places it by them then too).
                case "GT5_HUD_RADAR_RANGE": case "GT5_HUD_RADAR_POS": case "GT5_HUD_RADAR_SIZE": case "GT5_HUD_RADAR_STYLE": return S.Get("GT5_HUD_RADAR").Trim() == "";
                case "GT5_HUD_RADAR_X": case "GT5_HUD_RADAR_Y":
                    return S.Get("GT5_HUD_RADAR").Trim() == "" ||
                           !(S.Get("GT5_HUD_RADAR_POS").Trim().Equals("custom", StringComparison.OrdinalIgnoreCase) ||
                             (S.Get("GT5_HUD_RADAR_X").Trim() != "" && S.Get("GT5_HUD_RADAR_Y").Trim() != ""));
                // [padsteer] Mouse steering wins when both are on.
                case "PS3_PAD_STEER_LOCK": return !IsOn(S.Get("PS3_PAD_STEER")) || IsOn(S.Get("PS3_MOUSE_STEER"));
                case "PS3_WHEEL_RANGE": case "PS3_WHEEL_FFB": case "PS3_WHEEL_FFB_INVERT": case "PS3_WHEEL_PEDAL_DEADZONE":
                    {
                        string w = S.Get("PS3_WHEEL").Trim().ToLowerInvariant();
                        return w == "off" || w == "0" || w == "no" || IsOn(S.Get("PS3_MOUSE_STEER")) || IsOn(S.Get("PS3_PAD_STEER"));
                    }
            }
            return false;
        }

        // Every row as the settings are now: hidden or shown, greyed or not, and the rows below a hidden one moved up.
        void ApplyRows()
        {
            ReadFeatureList();
            var addonCtl = new HashSet<Control>();
            foreach (var a in addonRows.Values) { addonCtl.Add(a.Add); addonCtl.Add(a.Tick); addonCtl.Add(a.Added); addonCtl.Add(a.Remove); }
            foreach (var r in rows.Values)
            {
                bool hide = RowIdle(r.Key), off = RowOff(r.Key);
                foreach (var c in r.Ctl)
                {
                    if (hide) c.Visible = false;
                    else if (!addonCtl.Contains(c)) c.Visible = true;   // Add or Added/Remove: ShowAddonRow
                    if (!(c is FlatButton)) c.Enabled = !off;            // add-on buttons: ShowAddonRow
                }
            }
            foreach (var a in addonRows.Values) { Row r; if (!rows.TryGetValue(a.A.ForKey ?? "", out r) || !RowIdle(r.Key)) ShowAddonRow(a); }
            foreach (var p in pages.Values) Relayout(p);
            foreach (var cb in combos.Values) cb.Invalidate();
        }

        // Each control at its built place, less the height of every hidden row above it on its page. A page that has
        // been scrolled counts from its scroll position (a hidden control isn't moved when the page scrolls).
        void Relayout(Panel p)
        {
            var hidden = new List<Row>();
            foreach (var r in rows.Values) if (r.Page == p && RowIdle(r.Key)) hidden.Add(r);
            int sy = p.AutoScrollPosition.Y;
            p.SuspendLayout();
            foreach (Control c in p.Controls)
            {
                int b;
                if (!builtTop.TryGetValue(c, out b)) continue;
                int up = 0;
                foreach (var r in hidden) if (r.Top <= b && !r.Ctl.Contains(c)) up += r.Bottom - r.Top;
                int top = b - up + sy;
                if (c.Top != top) c.Top = top;
            }
            p.ResumeLayout();
        }

        void PlaceHeaderRight(Panel header)
        {
            versionLabel.Location = new Point(header.Width - versionLabel.Width - 28, 30);
            updateBadge.Location = new Point(header.Width - updateBadge.Width - 28, 62);
        }

        void PaintHeader(object sender, PaintEventArgs e)
        {
            var g = e.Graphics; var r = ((Control)sender).ClientRectangle;
            g.SmoothingMode = SmoothingMode.AntiAlias;
            using (var br = new LinearGradientBrush(r, Color.FromArgb(30, 34, 48), Look.Bg, LinearGradientMode.Vertical)) g.FillRectangle(br, r);
            // A few racing stripes on the right.
            using (var p1 = new SolidBrush(Color.FromArgb(40, Look.Accent)))
            using (var p2 = new SolidBrush(Color.FromArgb(28, Look.Blue)))
            {
                for (int i = 0; i < 3; i++)
                {
                    int x = r.Width - 420 + i * 46;
                    g.FillPolygon(i % 2 == 0 ? (Brush)p1 : p2, new[] { new Point(x, r.Height), new Point(x + 30, r.Height), new Point(x + 150, 0), new Point(x + 120, 0) });
                }
            }
            if (logo != null)
            {
                int h = 96, w = (int)(logo.Width * (h / (float)logo.Height));
                g.InterpolationMode = InterpolationMode.HighQualityBicubic;
                g.DrawImage(logo, new Rectangle(24, 11, w, h));
            }
            using (var pen = new Pen(Look.Accent, 3)) g.DrawLine(pen, 0, r.Height - 2, r.Width, r.Height - 2);
        }

        void ShowPage(string key)
        {
            page = key;
            if (keyWait != null) { keyWait = null; ShowKeys(); }
            foreach (var kv in pages) kv.Value.Visible = kv.Key == key;
            foreach (var kv in navButtons)
            {
                bool on = kv.Key == key;
                kv.Value.Normal = on ? Look.NavHot : Look.Nav; kv.Value.BackColor = kv.Value.Normal;
                kv.Value.ForeColor = on ? Color.White : Look.Dim;
                kv.Value.Font = Look.F(11f, on ? FontStyle.Bold : FontStyle.Regular);
            }
            // LAN play: the Master Mod may have come or gone since the page was made (Help > GT5 Master Mod): the pages
            // again, as for a change of language.
            if ((key == "nav.lan" || key == "nav.party") && IsHandleCreated && MasterModInstalled() != lanReady)
                BeginInvoke((MethodInvoker)delegate { string pg = page; Build(); ShowPage(pg); });
            if (key == "nav.party" && !PartyIn()) PartyFetch();
            // The Mods page: a mod, the Master Mod or a texture pack may have come or gone since it was made.
            if (key == "nav.mods" && ModsSignature() != modsSig) RebuildModsPage();
        }

        // -- page helpers --
        Panel NewPage() { return new Panel { BackColor = Look.Bg }; }
        int AddHeading(Panel p, string text, int y)
        {
            p.Controls.Add(new Label { Text = text, Font = Look.F(13f, FontStyle.Bold), ForeColor = Look.Text, AutoSize = true, Location = new Point(0, y) });
            return y + 34;
        }
        int AddHelp(Panel p, string text, int y, int x)
        {
            if (string.IsNullOrEmpty(text)) return y + 6;   // nothing to say: the label is enough
            var l = new Label { Text = text, ForeColor = Look.Dim, Font = Look.F(8.75f, FontStyle.Regular), Location = new Point(x, y), MaximumSize = new Size(700 - x, 0), AutoSize = true };
            p.Controls.Add(l);
            return y + l.PreferredHeight + 12;
        }
        // [box] A run of rows in one box (GT5/config/settings.toml: a page's [page.NAME.group.X], from its first row to its
        // last; settings_gen.py writes the two calls around them): its title inside at the top, the rows moved right a
        // little, and a thin frame the page draws around whatever of them is shown (a row that hides takes the frame's
        // bottom up with it; scrolling moves it with the rows).
        const int BoxIndent = 14;
        int boxFrom = -1;
        int BeginBox(Panel p, string title, int y)
        {
            boxFrom = p.Controls.Count;
            p.Controls.Add(new Label { Text = title, Font = Look.F(10.5f, FontStyle.Bold), ForeColor = Look.Text, AutoSize = true, Location = new Point(0, y + 14) });
            return y + 44;
        }
        int EndBox(Panel p, int y)
        {
            int from = boxFrom; boxFrom = -1;
            if (from < 0 || from >= p.Controls.Count) return y;
            var inBox = new List<Control>();
            for (int i = from; i < p.Controls.Count; i++) { Control c = p.Controls[i]; c.Left += BoxIndent; inBox.Add(c); }
            p.Paint += delegate(object s, PaintEventArgs e)
            {
                int top = int.MaxValue, bottom = int.MinValue, right = 0;
                foreach (Control c in inBox)
                    if (c.Visible) { top = Math.Min(top, c.Top); bottom = Math.Max(bottom, c.Bottom); right = Math.Max(right, c.Right); }
                if (top == int.MaxValue) return;
                int w = Math.Min(p.ClientSize.Width - 3, right + 12);
                using (var pen = new Pen(Look.Line)) e.Graphics.DrawRectangle(pen, 1, top - 10, w - 1, bottom - top + 20);
            };
            p.Layout += delegate { p.Invalidate(); };
            return y + 8;
        }
        // Frame generation as older versions wrote it (a multiplier alone meant "on", and LD_FRAMEGEN could name
        // the generator), put the way the game's menu writes it: LD_FRAMEGEN = 1 for on with a multiplier of 2 or
        // more, LD_FG_METHOD for the generator (empty = automatic). On stays on and off stays off. True: changed.
        bool NormalizeFrameGen()
        {
            string on = S.Get("LD_FRAMEGEN"), mult = S.Get("LD_FRAMEGEN_MULT"), how = S.Get("LD_FG_METHOD");
            bool multOn = mult == "2" || mult == "3" || mult == "4", changed = false;
            if (on != "" && on != "1")
            {
                if (how == "" && (on == "2" || on == "fsr" || on == "dlss")) S.Set("LD_FG_METHOD", on);
                S.Set("LD_FRAMEGEN", IsOn(on) || on == "2" || on == "fsr" || on == "dlss" ? "1" : ""); on = S.Get("LD_FRAMEGEN"); changed = true;
            }
            if (on == "" && multOn) { S.Set("LD_FRAMEGEN", "1"); on = "1"; changed = true; }
            if (on == "1" && !multOn) { S.Set("LD_FRAMEGEN_MULT", "2"); changed = true; }
            return changed;
        }

        // A value the list doesn't have (written by hand, or by a newer game menu): shown as it is, not as the first choice.
        static string Unlisted(string key, string v)
        {
            if (key == "LD_AA" && v.Equals("dlss_c", StringComparison.OrdinalIgnoreCase)) return T.Get("aa.c");
            Match m = Regex.Match(v, @"^(\d+)\s*[xX]\s*(\d+)$");
            return m.Success ? m.Groups[1].Value + " x " + m.Groups[2].Value : v;
        }
        // Two spellings of one value: a target of 1080 lines is the game's own 1080p mode (scale 1), an empty screen
        // shape is Auto.
        static string Same(string key, string v)
        {
            if (key == "LD_RES_TARGET" && v == "1080") return "";
            if (key == "PS3_ASPECT" && v == "") return "auto";
            return v;
        }
        static int SelectValue(ComboBox cb, string key, string cur)
        {
            cur = Same(key, cur);
            for (int i = 0; i < cb.Items.Count; i++) if (string.Equals(Same(key, ((Choice)cb.Items[i]).Value), cur, StringComparison.OrdinalIgnoreCase)) return i;
            if (cur == "") return 0;
            cb.Items.Add(new Choice(cur, Unlisted(key, cur)));
            return cb.Items.Count - 1;
        }

        int AddCombo(Panel p, string labelKey, string helpKey, string key, Choice[] choices, int y)
        {
            int c0 = p.Controls.Count, y0 = y;
            y = AddComboRow(p, labelKey, helpKey, key, choices, y);
            RowControls(key, p, c0, y0, y);
            return y;
        }
        int AddComboRow(Panel p, string labelKey, string helpKey, string key, Choice[] choices, int y)
        {
            p.Controls.Add(new Label { Text = T.Get(labelKey), AutoSize = true, Location = new Point(0, y + 4), ForeColor = Look.Text });
            var cb = new ComboBox { DropDownStyle = ComboBoxStyle.DropDownList, FlatStyle = FlatStyle.Flat, BackColor = Look.Panel, ForeColor = Look.Text, Location = new Point(250, y), Width = 300,
                                    DrawMode = DrawMode.OwnerDrawFixed, ItemHeight = 22 };
            cb.DrawItem += DrawDarkItem;
            WheelScrollsPage(cb);
            foreach (var c in choices) cb.Items.Add(c);
            var prev = new[] { SelectValue(cb, key, S.Get(key)) };
            cb.SelectedIndex = prev[0];
            combos[key] = cb;
            refreshers.Add(delegate { prev[0] = SelectValue(cb, key, S.Get(key)); if (cb.SelectedIndex != prev[0]) cb.SelectedIndex = prev[0]; });
            cb.SelectedIndexChanged += delegate
            {
                if (comboQuiet) return;
                var ch = (Choice)cb.SelectedItem;
                // A choice whose add-on isn't there (a DLSS mode without NVIDIA DLSS) is greyed: picking it asks
                // nothing; the choice goes back and the add-on's row is pointed at.
                if (ch.Off) { PutBack(cb, prev[0]); PointAt(ch.Needs); return; }
                prev[0] = cb.SelectedIndex;
                // Frame generation is one switch, as in the game's menu: On gives 2x unless a multiplier is chosen,
                // Off clears both.
                if (key == "LD_FRAMEGEN")
                {
                    int m;
                    if (ch.Value == "") S.Set("LD_FRAMEGEN_MULT", "");
                    else if (!int.TryParse(S.Get("LD_FRAMEGEN_MULT"), out m) || m < 2) S.Set("LD_FRAMEGEN_MULT", "2");
                }
                // [radar] One of the four places: the own place's numbers go (both set, they would still place the radar).
                if (key == "GT5_HUD_RADAR_POS" && ch.Value != "custom") { S.Set("GT5_HUD_RADAR_X", ""); S.Set("GT5_HUD_RADAR_Y", ""); }
                S.Set(key, ch.Value); SaveQuiet();
                if (key == "GT5_LAUNCHER_LANG")   // the launcher's own language: redraw everything in it
                {
                    BeginInvoke((MethodInvoker)delegate { T.SetLang(S.Get(key)); string pg = page; Build(); ShowPage(pg); if (latestTag != "") CheckForUpdates(false); });
                    return;
                }
                // Rows that depend on this one appear or go, other lists follow (Frame generation sets the multiplier).
                BeginInvoke((MethodInvoker)RefreshControls);
            };
            p.Controls.Add(cb);
            y += 34;
            return helpKey != null ? AddHelp(p, T.Get(helpKey), y - 2, 250) : y + 6;
        }
        // The mouse wheel over a list or a number scrolled the page until it reached one, then changed that setting:
        // Windows sends the wheel to whatever is under the pointer, so scrolling down the Display page could switch
        // Renderer to Vulkan without a click. Now the wheel over a closed list, or over a number box the player hasn't
        // clicked into, scrolls the page like anywhere else; an open list and a number being edited still take it.
        static void WheelScrollsPage(Control c)
        {
            c.MouseWheel += delegate(object sender, MouseEventArgs e)
            {
                var cb = c as ComboBox;
                if (cb != null ? cb.DroppedDown : c.ContainsFocus) return;
                var h = e as HandledMouseEventArgs;
                if (h != null) h.Handled = true;
                for (Control p = c.Parent; p != null; p = p.Parent)
                {
                    var sp = p as ScrollableControl;
                    if (sp == null || !sp.AutoScroll) continue;
                    // As a page scrolls itself: the wheel's own distance, kept inside the page.
                    sp.AutoScrollPosition = new Point(-sp.AutoScrollPosition.X, Math.Max(0, -sp.AutoScrollPosition.Y - e.Delta));
                    break;
                }
            };
        }
        // A number typed or stepped with the arrows (Up/Down, the mouse wheel once clicked into); the default value saves
        // as nothing.
        int AddNumber(Panel p, string labelKey, string helpKey, string key, decimal min, decimal max, decimal step, decimal def, int decimals, string unit, int y)
        {
            int c0 = p.Controls.Count, y0 = y;
            p.Controls.Add(new Label { Text = T.Get(labelKey), AutoSize = true, Location = new Point(0, y + 4), ForeColor = Look.Text });
            var n = new NumericUpDown { Minimum = min, Maximum = max, Increment = step, DecimalPlaces = decimals, BackColor = Look.Panel, ForeColor = Look.Text,
                                        BorderStyle = BorderStyle.FixedSingle, Location = new Point(250, y), Width = 90, TextAlign = HorizontalAlignment.Right };
            WheelScrollsPage(n);
            Func<decimal> stored = delegate
            {
                decimal cur;
                string s = S.Get(key).Trim().Replace(',', '.');
                if (s == "" || !decimal.TryParse(s, NumberStyles.Float, CultureInfo.InvariantCulture, out cur)) cur = def;
                return Math.Max(min, Math.Min(max, cur));
            };
            n.Value = stored();
            n.ValueChanged += delegate
            {
                if (comboQuiet) return;
                S.Set(key, n.Value == def ? "" : n.Value.ToString(decimals > 0 ? "0.#" : "0", CultureInfo.InvariantCulture)); SaveQuiet();
            };
            refreshers.Add(delegate { decimal v = stored(); if (n.Value != v) n.Value = v; });
            p.Controls.Add(n);
            p.Controls.Add(new Label { Text = unit, AutoSize = true, Location = new Point(346, y + 4), ForeColor = Look.Dim });
            y += 34;
            y = helpKey != null ? AddHelp(p, T.Get(helpKey), y - 2, 250) : y + 6;
            RowControls(key, p, c0, y0, y);
            return y;
        }
        // A line of text, saved as typed (without quotes, which settings.bat can't hold, or control characters).
        // rowKey: the row's own name when the same setting has a row on another page too (Player name on LAN play).
        // plain: only A-Z, a-z, digits, space, - and _ are kept (the LAN password: the same bytes on every PC, whatever
        // its language, and nothing settings.bat would read as its own).
        int AddText(Panel p, string labelKey, string helpKey, string key, int maxChars, int y, string rowKey = null, bool plain = false)
        {
            int c0 = p.Controls.Count, y0 = y;
            p.Controls.Add(new Label { Text = T.Get(labelKey), AutoSize = true, Location = new Point(0, y + 4), ForeColor = Look.Text });
            var t = new TextBox { MaxLength = maxChars, BackColor = Look.Panel, ForeColor = Look.Text, BorderStyle = BorderStyle.FixedSingle,
                                  Location = new Point(250, y), Width = 300, Text = S.Get(key) };
            Func<string, string> clean = delegate(string v)
            {
                var sb = new StringBuilder();
                foreach (char ch in v)
                {
                    if (ch == '"' || char.IsControl(ch)) continue;
                    if (plain && !((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == ' ' || ch == '-' || ch == '_')) continue;
                    sb.Append(ch);
                }
                return sb.ToString().Trim();
            };
            t.TextChanged += delegate
            {
                if (comboQuiet) return;
                string v = clean(t.Text);
                if (v == S.Get(key)) return;
                S.Set(key, v); SaveQuiet();
            };
            refreshers.Add(delegate { if (!t.Focused && clean(t.Text) != S.Get(key)) { comboQuiet = true; try { t.Text = S.Get(key); } finally { comboQuiet = false; } } });
            p.Controls.Add(t);
            y += 34;
            y = helpKey != null ? AddHelp(p, T.Get(helpKey), y - 2, 250) : y + 6;
            RowControls(rowKey ?? key, p, c0, y0, y);
            return y;
        }
        int AddCheck(Panel p, string labelKey, string helpKey, string key, string onValue, int y)
        {
            int c0 = p.Controls.Count, y0 = y;
            var c = new CheckBox { Text = T.Get(labelKey), AutoSize = true, Location = new Point(0, y), ForeColor = Look.Text, Checked = S.Get(key) == onValue };
            c.CheckedChanged += delegate
            {
                if (comboQuiet) return;
                S.Set(key, c.Checked ? onValue : ""); SaveQuiet();
                BeginInvoke((MethodInvoker)RefreshControls);   // rows that depend on it (mouse steering's speed)
            };
            refreshers.Add(delegate { bool on = S.Get(key) == onValue; if (c.Checked != on) c.Checked = on; });
            p.Controls.Add(c);
            y += 30;
            y = helpKey != null ? AddHelp(p, T.Get(helpKey), y - 4, 20) : y + 4;
            RowControls(key, p, c0, y0, y);
            return y;
        }
        // A heading or a line of its own that no setting owns, hidden by RowIdle(key) like a row.
        void Own(string key, Panel p, int c0, int y0, int y1) { RowControls(key, p, c0, y0, y1); }
        void SaveQuiet() { try { S.Save(); } catch { } }

        // A combo set back by the launcher, without saving or asking anything.
        void PutBack(ComboBox cb, int i)
        {
            comboQuiet = true;
            try { cb.SelectedIndex = i; } finally { comboQuiet = false; }
        }

        // Sets a setting's combo to the choice with this value, as if picked (saved), or just the setting when it
        // has no combo now.
        void SetChoice(string key, string value)
        {
            ComboBox cb;
            if (combos.TryGetValue(key, out cb) && !cb.IsDisposed)
                for (int i = 0; i < cb.Items.Count; i++)
                    if (((Choice)cb.Items[i]).Value == value) { if (cb.SelectedIndex != i) cb.SelectedIndex = i; return; }
            S.Set(key, value); SaveQuiet();
        }

        // Dark dropdowns: Windows draws DropDownList boxes in light colours unless they're drawn by hand. A choice
        // whose add-on isn't there is drawn greyed.
        internal static void DrawDarkItem(object sender, DrawItemEventArgs e)
        {
            var cb = (ComboBox)sender;
            bool hot = (e.State & DrawItemState.Selected) != 0 && (e.State & DrawItemState.ComboBoxEdit) == 0;
            var ch = e.Index >= 0 ? cb.Items[e.Index] as Choice : null;
            bool off = (ch != null && ch.Off) || !cb.Enabled;
            // The highlighted choice in blue, as in the game's menu (red is kept for a real failure).
            using (var b = new SolidBrush(hot ? (off ? Look.NavHot : Look.Blue) : Look.Panel)) e.Graphics.FillRectangle(b, e.Bounds);
            if (e.Index >= 0)
                TextRenderer.DrawText(e.Graphics, cb.Items[e.Index].ToString(), cb.Font, new Rectangle(e.Bounds.X + 6, e.Bounds.Y, e.Bounds.Width - 6, e.Bounds.Height),
                                      off ? Color.FromArgb(98, 103, 118) : Look.Text, TextFormatFlags.VerticalCenter | TextFormatFlags.Left | TextFormatFlags.EndEllipsis);
        }

        [DllImport("dwmapi.dll")] static extern int DwmSetWindowAttribute(IntPtr h, int attr, ref int v, int size);
        [DllImport("uxtheme.dll", CharSet = CharSet.Unicode)] static extern int SetWindowTheme(IntPtr h, string app, string id);
        protected override void OnHandleCreated(EventArgs e)
        {
            base.OnHandleCreated(e);
            try { int on = 1; if (DwmSetWindowAttribute(Handle, 20, ref on, 4) != 0) DwmSetWindowAttribute(Handle, 19, ref on, 4); } catch { }
        }
        static void DarkScroll(Control c)
        {
            c.HandleCreated += delegate { try { SetWindowTheme(c.Handle, "DarkMode_Explorer", null); } catch { } };
        }

        // -- pages --
        Panel BuildPlayPage()
        {
            var p = NewPage(); int y = 0;
            y = AddHeading(p, T.Get("nav.play"), y);
            var summary = new Label { ForeColor = Look.Text, AutoSize = true, Location = new Point(0, y), MaximumSize = new Size(700, 0), Font = Look.F(10.5f, FontStyle.Regular) };
            p.Controls.Add(summary);
            // Under the settings: how to reach the game's own settings, and what would stop the game (not installed,
            // its data missing or in pieces), in plain text: Play is greyed while it can't start.
            var menu = new Label { ForeColor = Look.Dim, AutoSize = true, Location = new Point(0, y + 150), MaximumSize = new Size(700, 0), Font = Look.F(10f, FontStyle.Regular) };
            var warn = new Label { ForeColor = Look.Text, AutoSize = true, Location = new Point(0, y + 186), MaximumSize = new Size(700, 0), Font = Look.F(10f, FontStyle.Regular) };
            p.Controls.Add(menu); p.Controls.Add(warn);
            // The game's trophies: how many are earned, and the list (only when this install has the game's trophy file).
            var troLine = new Label { ForeColor = Look.Text, AutoSize = true, Location = new Point(0, y + 246), Font = Look.F(10f, FontStyle.Regular), Visible = false };
            var troBtn = new FlatButton(T.Get("tro.button"), Look.Panel, Look.NavHot) { Location = new Point(0, y + 274), Size = new Size(170, 32), Visible = false };
            troBtn.Click += delegate { OpenTrophies(); };
            p.Controls.Add(troLine); p.Controls.Add(troBtn);
            Action cpu = AddPcCheckLine(p, y + 322);   // processors the PC's check left out (none: nothing shows)
            Action trophies = delegate
            {
                TrophySet set = TrophySet.Load(P, T.Lang, false);
                troLine.Visible = troBtn.Visible = set != null;
                if (set != null) troLine.Text = string.Format(T.Get("tro.line"), set.Earned, set.List.Count);
            };
            Action refresh = delegate { summary.Text = Summary(); menu.Text = string.Format(T.Get("menukey"), MenuKeys()); warn.Text = Warning(); RefreshPlayButton(); trophies(); cpu(); };
            p.VisibleChanged += delegate { if (p.Visible) refresh(); };
            playRefresh = refresh;
            refresh();
            return p;
        }

        void OpenTrophies()
        {
            TrophySet set = TrophySet.Load(P, T.Lang, true);
            if (set == null) return;
            using (var f = new TrophiesForm(set)) f.ShowDialog(this);
        }

        // The languages of the game's own list (gt5_settings_table.h, k_ch_lang).
        static Choice[] LangChoices()
        {
            return new[] {
                new Choice("", T.Get("lang.system")), new Choice("en", "English (US)"), new Choice("en-gb", "English (UK)"),
                new Choice("fr", "Français"), new Choice("es", "Español"), new Choice("de", "Deutsch"), new Choice("it", "Italiano"),
                new Choice("nl", "Nederlands"), new Choice("pt", "Português"), new Choice("pt-br", "Português (Brasil)"),
                new Choice("ru", "Русский"), new Choice("pl", "Polski"), new Choice("tr", "Türkçe"), new Choice("fi", "Suomi"),
                new Choice("sv", "Svenska"), new Choice("da", "Dansk"), new Choice("no", "Norsk"), new Choice("ja", "日本語"),
                new Choice("ko", "한국어"), new Choice("zh-t", "中文（繁體）"), new Choice("zh-s", "中文（简体）") };
        }
        static string LabelOf(Choice[] list, string v)
        {
            foreach (var c in list) if (string.Equals(c.Value, v, StringComparison.OrdinalIgnoreCase)) return c.Label;
            return v;
        }

        // The menu key (GT5_MENU_KEY, F1 when not set) and the controller's buttons for it (GT5_MENU_PAD).
        string MenuKeys()
        {
            string k = S.Get("GT5_MENU_KEY").Trim();
            k = k == "" ? "F1" : KeyBinds.Pretty(KeyBinds.Canon(k) ?? k);
            string pad = S.Get("GT5_MENU_PAD").Trim().ToLowerInvariant();
            if (pad == "off") return k;
            return k + " (" + (pad == "l3r3" ? "L3 + R3" : pad == "guide" ? "Xbox button" : "Select + Start") + ")";
        }

        // What the game will start with, as it reads the settings.
        string Summary()
        {
            bool vk = VulkanChosen();
            // Both renderers draw at the Resolution row (Vulkan too since its [res] work: rsx_draw_engine.c reads
            // LD_RES_TARGET, and the row is not in VulkanLacks). This said 1080p whenever Vulkan was chosen.
            string t = Same("LD_RES_TARGET", S.Get("LD_RES_TARGET"));
            string res = t == "" ? "1080p" : t == "720" ? "720p" : t == "1440" ? "1440p" : t == "2160" ? "4K" : t == "2880" ? "5K" : t;
            string wm = S.Get("GT5_LAUNCH_WINDOW").ToLowerInvariant();
            string win = wm == "borderless" ? T.Get("window.borderless") : wm == "max" ? T.Get("window.max") : T.Get("window.windowed");
            string size = S.Get("PS3_WINDOW_SIZE");
            if (wm != "borderless" && wm != "max" && size != "") win += ", " + Unlisted("PS3_WINDOW_SIZE", size);
            string wheel = IsOn(S.Get("PS3_MOUSE_STEER")) ? T.Get("mouse.short") : IsOn(S.Get("PS3_PAD_STEER")) ? T.Get("padsteer.short") : S.Get("PS3_WHEEL").ToLowerInvariant() == "off" ? T.Get("off") : T.Get("wheel.on");
            var sb = new StringBuilder();
            sb.AppendLine(string.Format("{0}:  {1}", T.Get("renderer"), T.Get(vk ? "renderer.vk" : "renderer.dx12")));
            sb.AppendLine(string.Format("{0}:  {1}", T.Get("res"), res));
            if (S.Get("PS3_VIDEO_MODE") == "720") sb.AppendLine(string.Format("{0}:  {1}", T.Get("vmode"), "720p"));
            sb.AppendLine(string.Format("{0}:  {1}", T.Get("window"), win));
            sb.AppendLine(string.Format("{0}:  {1}", T.Get("speed"), T.Get(S.Get("GT5_SPEED") == "30" ? "speed.30" : "speed.full")));
            sb.AppendLine(string.Format("{0}:  {1}", T.Get("wheel"), wheel));
            sb.AppendLine(string.Format("{0}:  {1}", T.Get("lang"), LabelOf(LangChoices(), S.Get("PS3_LANG"))));
            return sb.ToString();
        }

        string Warning()
        {
            if (!File.Exists(P.Exe)) return T.Get("notbuilt");
            if (!File.Exists(P.Elf)) return T.Get("noelf");
            if (!File.Exists(P.Vol)) return T.Get(P.VolInPieces() ? "volparts.page" : "novol");
            return "";
        }

        // Play only when the game can start (and nothing else runs): a missing part is said on the Play page.
        bool CanStart() { return File.Exists(P.Exe) && File.Exists(P.Elf) && (File.Exists(P.Vol) || (P.VolInPieces() && File.Exists(P.FixFiles))); }
        void RefreshPlayButton()
        {
            if (playButton == null || playButton.IsDisposed) return;
            playButton.Enabled = !running && CanStart();
        }

        Panel BuildDisplayPage()
        {
            var p = NewPage(); int y = 0;
            y = AddHeading(p, T.Get("nav.display"), y);
            // The renderers this gt5.exe has: Vulkan is built in by setup and updates (build\SDL2.dll says so); a game
            // built without it (its libraries couldn't be had) lists DirectX 12 alone until the next update adds it.
            if (VulkanBuilt())
            {
                y = AddCombo(p, "renderer", null, "GT5_RENDERER", new[] { new Choice("", T.Get("renderer.dx12")), new Choice("vulkan", T.Get("renderer.vk")) }, y);
                // While Vulkan is chosen, one line says why some rows below are greyed.
                int c0 = p.Controls.Count, y0 = y;
                y = AddHelp(p, T.Get("renderer.dx12only"), y - 4, 250) + 4;
                Own("renderer.note", p, c0, y0, y);
            }
            else
            {
                p.Controls.Add(new Label { Text = T.Get("renderer"), AutoSize = true, Location = new Point(0, y + 4), ForeColor = Look.Text });
                p.Controls.Add(new Label { Text = T.Get("renderer.dx12"), AutoSize = true, Location = new Point(256, y + 4), ForeColor = Look.Text });
                y += 40;
            }
            // The rows in the game's order (its Display page; Frame rate, from its Performance page, sits right above
            // Frame generation, which can fill 30 back up to 60). One Resolution:
            // the renderer scales the game's video mode (1080p unless Game's video mode, below, says 720p) to it.
            y = AddCombo(p, "res", null, "LD_RES_TARGET", new[] { new Choice("240", "240p"), new Choice("360", "360p"), new Choice("480", "480p"), new Choice("540", "540p"),
                new Choice("720", "720p"), new Choice("", "1080p"), new Choice("1440", "1440p"), new Choice("2160", "4K"), new Choice("2880", "5K") }, y);
            // Anti-aliasing: the game's own SMAA on any PC, NVIDIA DLSS on a PC with an NVIDIA RTX card, AMD FSR on any
            // (all DirectX 12). It never asks: without its add-on a mode is greyed; the row under it adds DLSS, the
            // Generator row's adds FSR. (The game's FXAA and MSAA entries can't be picked anywhere yet.)
            var dlss = addons.Find(delegate (Addon a) { return a.Id == "dlss"; });
            var fsr = addons.Find(delegate (Addon a) { return a.Id == "fsr"; });
            var aas = new List<Choice> { new Choice("", T.Get("aa.off")), new Choice("smaa", T.Get("aa.smaa")) };
            if (dlss != null)
            {
                aas.Add(new Choice("dlss_q", T.Get("aa.q")) { Needs = dlss }); aas.Add(new Choice("dlss_b", T.Get("aa.b")) { Needs = dlss });
                aas.Add(new Choice("dlss_p", T.Get("aa.p")) { Needs = dlss }); aas.Add(new Choice("dlss_u", T.Get("aa.u")) { Needs = dlss });
                aas.Add(new Choice("dlaa", T.Get("aa.dlaa")) { Needs = dlss });
            }
            if (fsr != null)
            {
                aas.Add(new Choice("fsr_q", T.Get("aa.fsr_q")) { Needs = fsr }); aas.Add(new Choice("fsr_b", T.Get("aa.fsr_b")) { Needs = fsr });
                aas.Add(new Choice("fsr_p", T.Get("aa.fsr_p")) { Needs = fsr }); aas.Add(new Choice("fsr_aa", T.Get("aa.fsr_aa")) { Needs = fsr });
            }
            y = AddCombo(p, "aa", null, "LD_AA", aas.ToArray(), y);
            if (dlss != null) y = AddAddonRow(p, dlss, y);   // part of the Anti-aliasing row (Addon.ForKey)
            // Shadows: DirectX 12 draws the sun's shadow map at 2x (High, the default) or 4x with soft edges.
            y = AddCombo(p, "shadows", null, "LD_SHADOWS", new[] { new Choice("standard", T.Get("shadows.standard")), new Choice("", T.Get("shadows.high")), new Choice("ultra", T.Get("shadows.ultra")) }, y);
            // New shaders: wait for them, or build them in the background (DirectX 12; Vulkan always builds in the background).
            y = AddCombo(p, "shaders", null, "LD_SHADERS", ShadersBgDefault
                ? new[] { new Choice("", T.Get("shaders.bg")), new Choice("wait", T.Get("shaders.wait")) }
                : new[] { new Choice("", T.Get("shaders.wait")), new Choice("bg", T.Get("shaders.bg")) }, y);
            // [prepare] Shaders made before the game starts (PrepareFirst; setup and updates run the same step, which
            // reads the setting itself): on unless set to 0. DirectX 12 only (VulkanLacks: Vulkan keeps its own list).
            y = AddCombo(p, "prepare", "prepare.help", "GT5_PREPARE_SHADERS", new[] { new Choice("", T.Get("prepare.on")), new Choice("0", T.Get("prepare.off")) }, y);
            p.VisibleChanged += delegate { if (p.Visible) RefreshAddons(); };
            // Frame rate: 30 fps is the game's own 30 frames a second, at real speed (its half rate: the game's menu,
            // Performance page; libs\video\rsx_frame_rate.c). Right above Frame generation, which fills it back up to
            // 60 on both renderers (LD_FRAMEGEN_FILL); while 30 is chosen and frame generation is off, one line says so.
            y = AddCombo(p, "speed", "speed.help", "GT5_SPEED", new[] { new Choice("", T.Get("speed.full")), new Choice("30", T.Get("speed.30")) }, y);
            {
                int c0 = p.Controls.Count, y0 = y;
                y = AddHelp(p, T.Get("speed.fgnote"), y - 6, 250) + 4;
                Own("speed.fgnote", p, c0, y0, y);
            }
            // Frame generation, as in the game's menu: one switch; the generator (automatic unless one is named;
            // NVIDIA's and AMD's each need their add-on) and the multiplier only while it is on.
            y = AddCombo(p, "framegen", null, "LD_FRAMEGEN", new[] { new Choice("", T.Get("fg.off")), new Choice("1", T.Get("fg.on")) }, y);
            // NVIDIA's generator only on a card that runs it (an RTX 40 series or newer).
            var gens = new List<Choice> { new Choice("", T.Get("fgmethod.auto")) };
            if (dlss != null && Gpu.RtxFrameGen) gens.Add(new Choice("dlss", "NVIDIA DLSS") { Needs = dlss });
            gens.Add(new Choice("fsr", "AMD FSR 3") { Needs = fsr });
            gens.Add(new Choice("2", T.Get("fgmethod.builtin")));
            y = AddCombo(p, "fgmethod", null, "LD_FG_METHOD", gens.ToArray(), y);
            y = AddAddonRow(p, fsr, y);   // part of the Generator row (Addon.ForKey)
            // 3x and 4x: the built-in generator (the others make one frame between two: the row goes, as in the game).
            y = AddCombo(p, "fgmult", null, "LD_FRAMEGEN_MULT", new[] { new Choice("2", "2x"), new Choice("3", "3x"), new Choice("4", "4x") }, y);
            // Vertical sync, as the game's menu has it (LD_PRESENT_SYNC: on unless 0). Off lets a G-Sync / FreeSync
            // screen follow uneven frames (it tears on a fixed-refresh one).
            y = AddCombo(p, "vsync", null, "LD_PRESENT_SYNC", new[] { new Choice("", T.Get("vsync.on")), new Choice("0", T.Get("vsync.off")) }, y);
            y = AddCombo(p, "window", "window.help", "GT5_LAUNCH_WINDOW", new[] { new Choice("windowed", T.Get("window.windowed")), new Choice("max", T.Get("window.max")), new Choice("borderless", T.Get("window.borderless")) }, y);
            // [mon] (#89) The monitor the game opens on (libs\video\display_aspect.c, PS3_MONITOR: the n of \\.\DISPLAYn).
            y = AddCombo(p, "monitor", "monitor.help", "PS3_MONITOR", MonitorChoices(), y);
            y = AddCombo(p, "size", "size.help", "PS3_WINDOW_SIZE", WindowSizes(), y);
            y = AddCombo(p, "shape", "shape.help", "PS3_ASPECT", new[] { new Choice("auto", T.Get("shape.auto")), new Choice("16:9", "16:9"), new Choice("21:9", "21:9"), new Choice("32:9", "32:9") }, y);
            // [vmode] (#64) The video mode the game is offered (PS3_VIDEO_MODE, libs\video\cellVideoOut.c). 1080p draws
            // the race 1280 pixels across and, on a wider screen, stretches it; 720p draws it at the screen's shape
            // (display_aspect.c, up to 1920x720), measured much sharper across at 21:9 (TacticalTurtleneck, 9 Dec).
            y = AddCombo(p, "vmode", "vmode.help", "PS3_VIDEO_MODE", new[] { new Choice("1080", T.Get("vmode.1080")), new Choice("720", T.Get("vmode.720")) }, y);
            // [fill] LD_FILL (on unless 0): GT5 draws inside a 90 % frame with a black border; on, the window shows only
            // the part drawn in (enlarged by 1/0.9); off, the whole frame 1:1, border and all (JohnnyGusta, #ideas, 6 Dec).
            y = AddCombo(p, "fill", null, "LD_FILL", new[] { new Choice("", T.Get("fill.on")), new Choice("0", T.Get("fill.off")) }, y);
            // [conv] The game's copy of the 3D scene to the screen sets the RSX kernel filter; read as point unless
            // LD_CONV_FILTER=linear (rsx_live_draw.c decode_sampler; steiner_77's blocky rain drops, 9 Dec). A test.
            y = AddCheck(p, "conv", "conv.help", "LD_CONV_FILTER", "linear", y);
            // The colour look (GT5\src\menu\gt5_look_dx12.cpp, DirectX 12): a named look ("" = none), and four numbers
            // on top of it (nothing written = the game's own: 100, 100, 0, 0).
            y = AddHeading(p, T.Get("colours"), y + 10);
            y = AddCombo(p, "collook", "collook.help", "GT5_LOOK", new[] { new Choice("", T.Get("cockpit.game")), new Choice("vivid", T.Get("collook.vivid")),
                new Choice("warm", T.Get("collook.warm")), new Choice("cool", T.Get("collook.cool")), new Choice("soft", T.Get("collook.soft")),
                new Choice("mono", T.Get("collook.mono")) }, y);
            y = AddNumber(p, "lcolour", null, "GT5_LOOK_COLOUR", 0m, 200m, 5m, 100m, 0, "%", y);
            y = AddNumber(p, "lcontrast", null, "GT5_LOOK_CONTRAST", 50m, 150m, 2m, 100m, 0, "%", y);
            y = AddNumber(p, "lbright", null, "GT5_LOOK_BRIGHT", -20m, 20m, 1m, 0m, 0, "", y);
            y = AddNumber(p, "lwarm", "lnums.help", "GT5_LOOK_WARM", -20m, 20m, 1m, 0m, 0, "", y);
            // The old-console picture (gt5_look_dx12.cpp, the same pass): big pixels, fewer colours. "" = off.
            y = AddCombo(p, "lpixels", "lpixels.help", "GT5_LOOK_PIXELS", new[] { new Choice("", T.Get("lpixels.off")), new Choice("480", T.Get("lpixels.480")),
                new Choice("360", T.Get("lpixels.360")), new Choice("240", T.Get("lpixels.240")), new Choice("144", T.Get("lpixels.144")) }, y + 4);
            return p;
        }

        // Detail: what a slow PC can leave out. Each row is one of the game's own settings.bat keys and is also in the
        // game's menu (F1: Performance and Display pages); nothing is changed until the player picks something.
        // Car and track detail and the cars' passes are game-side (GT5\src\gt5_carlod.cpp) and work with either
        // renderer; the two texture rows are the renderers' samplers (LD_TEX_DETAIL, LD_TEX_FILTER), from the next start.
        // The one Detail setting (GT5_DETAIL): a step writes the settings in DetailTable; nothing in the game reads the
        // key itself. The game's menu has the same table (k_detail_keys in GT5\src\menu\gt5_menu_ui.cpp): both are
        // made from [preset.detail] in GT5\config\settings.toml. "^" = the player's own value stays, unless it is one
        // a step puts there (then back to the game's).
        // <settings-gen launcher-preset detail> made by GT5/scripts/settings_gen.py from GT5/config/settings.toml: change that file, not these lines
        static readonly string[] DetailSteps = { "", "lighter", "light", "vlight", "1999" };
        static readonly string[][] DetailTable =
        {
            new[] { "PS3_CAR_DETAIL",       "",  "50",       "50",       "35",       "10" },
            new[] { "PS3_WORLD_DETAIL",     "",  "",         "50",       "35",       "10" },
            new[] { "PS3_SHADOW_DIST",      "",  "",         "75",       "50",       "25" },
            new[] { "PS3_SHADOW_CASCADES",  "",  "",         "",         "2",        "1" },
            new[] { "PS3_LIGHT_SHADOWS",    "",  "",         "",         "1",        "0" },
            new[] { "PS3_WORLD_ROUGHEST",   "",  "",         "",         "",         "1" },
            new[] { "PS3_NO_CROWD",         "",  "",         "1",        "1",        "1" },
            new[] { "PS3_NO_WINDOW_FX",     "",  "",         "",         "1",        "1" },
            new[] { "PS3_NO_MIRROR",        "",  "",         "",         "",         "1" },
            new[] { "PS3_SHADOW_RATE",      "",  "",         "",         "",         "" },
            new[] { "PS3_ENVMAP_RATE",      "",  "",         "",         "4",        "8" },
            new[] { "LD_SHADOWS",           "^", "standard", "standard", "standard", "standard" },
            new[] { "PS3_CAR_NO_REFLECT",   "",  "",         "1",        "1",        "1" },
            new[] { "PS3_CAR_NO_SHADOW",    "",  "",         "",         "1",        "1" },
            new[] { "GT5_SPEED",            "",  "",         "",         "30",       "30" },
            new[] { "LD_RES_TARGET",        "^", "^",        "^",        "720",      "240" },
            new[] { "LD_TEX_DETAIL",        "",  "",         "",         "half",     "quarter" },
            new[] { "LD_TEX_FILTER",        "^", "^",        "^",        "^",        "sharp" },
            new[] { "GT5_LOOK_PIXELS",      "^", "^",        "^",        "^",        "240" },
            new[] { "PS3_DETAIL_DIST",      "",  "^",        "^",        "^",        "^" },
            new[] { "PS3_SHADOW_FAR_RATE",  "",  "^",        "^",        "^",        "^" },
            new[] { "PS3_NO_INTERIOR",      "",  "^",        "^",        "^",        "^" },
            new[] { "PS3_CAR_SHADOW_NEAR",  "",  "^",        "^",        "^",        "^" },
            new[] { "PS3_CAR_SHADOW_DIST",  "",  "^",        "^",        "^",        "^" },
            new[] { "PS3_CAR_SHADOW_ROUGH", "",  "^",        "^",        "^",        "^" },
        };
        // </settings-gen launcher-preset detail>
        string DetailStored(string key)
        {
            string v = (S.Get(key) ?? "").Trim();
            return key == "LD_RES_TARGET" && v == "1080" ? "" : v;
        }
        static bool DetailLadderValue(string[] row, string cur)
        {
            for (int i = 1; i < row.Length; i++) if (row[i] != "" && row[i] != "^" && row[i] == cur) return true;
            return false;
        }
        bool DetailHolds(int step)
        {
            foreach (var row in DetailTable)
            {
                string cur = DetailStored(row[0]), want = row[1 + step];
                if (want == "^") { if (DetailLadderValue(row, cur)) return false; }
                else if (cur != want) return false;
            }
            return true;
        }
        void DetailApply(int step)
        {
            foreach (var row in DetailTable)
            {
                string cur = DetailStored(row[0]), want = row[1 + step];
                if (want == "^") { if (DetailLadderValue(row, cur)) S.Set(row[0], ""); }
                else if (cur != want) S.Set(row[0], want);
            }
        }
        // A step whose settings no longer hold (a row changed by hand, here or in the game's menu) becomes Custom.
        void DetailSync()
        {
            int i = Array.IndexOf(DetailSteps, S.Get("GT5_DETAIL"));
            if (i >= 0 && !DetailHolds(i)) { S.Set("GT5_DETAIL", "custom"); SaveQuiet(); }
        }

        // The Detail list's own step: picking one writes the settings of its column in DetailTable (the generated
        // rows call this right after making the list, as the hand-written page did).
        void DetailHook()
        {
            combos["GT5_DETAIL"].SelectedIndexChanged += delegate
            {
                if (comboQuiet) return;
                int i = Array.IndexOf(DetailSteps, S.Get("GT5_DETAIL"));
                if (i < 0) return;
                DetailApply(i); SaveQuiet();
                BeginInvoke((MethodInvoker)RefreshControls);
            };
        }

        Panel BuildDetailPage()
        {
            var p = NewPage(); int y = 0;
            y = AddHeading(p, T.Get("detail.title"), y);
            y = AddHelp(p, T.Get("detail.intro"), y, 0) + 6;
            refreshers.Add(DetailSync);   // before the list's own refresher, which then shows what this left
            DetailSync();
            // <settings-gen launcher-rows detail> made by GT5/scripts/settings_gen.py from GT5/config/settings.toml: change that file, not these lines
            y = AddCombo(p, "detail", "detail.help", "GT5_DETAIL", new[] { new Choice("", T.Get("detail.orig")),
                new Choice("lighter", T.Get("detail.lighter")), new Choice("light", T.Get("detail.light")),
                new Choice("vlight", T.Get("detail.vlight")), new Choice("1999", "1999"), new Choice("custom", T.Get("detail.custom")) }, y);
            DetailHook();
            y = AddCheck(p, "autodetail", "autodetail.help", "GT5_AUTO_DETAIL", "1", y + 2);
            y = BeginBox(p, T.Get("detail.parts"), y);
            y = AddCombo(p, "racecars", "racecars.help", "PS3_RACE_CARS", new[] { new Choice("", T.Get("cockpit.game")), new Choice("12", "12"),
                new Choice("8", "8"), new Choice("6", "6"), new Choice("4", "4") }, y + 6);
            y = AddCombo(p, "cardetail", "cardetail.help", "PS3_CAR_DETAIL", new[] { new Choice("", T.Get("cockpit.game")),
                new Choice("200", T.Get("det.200")), new Choice("140", "140 %"), new Choice("70", "70 %"), new Choice("50", T.Get("det.50")),
                new Choice("35", "35 %"), new Choice("20", "20 %"), new Choice("10", T.Get("det.10")) }, y);
            y = AddCombo(p, "worlddetail", "worlddetail.help", "PS3_WORLD_DETAIL", new[] { new Choice("", T.Get("cockpit.game")),
                new Choice("200", T.Get("det.200")), new Choice("140", "140 %"), new Choice("70", "70 %"), new Choice("50", T.Get("det.50")),
                new Choice("35", "35 %"), new Choice("20", "20 %"), new Choice("10", T.Get("det.10")) }, y);
            y = AddCombo(p, "detaildist", "detaildist.help", "PS3_DETAIL_DIST", new[] { new Choice("", T.Get("cockpit.game")),
                new Choice("150", "150 %"), new Choice("200", "200 %"), new Choice("300", T.Get("detaildist.300")) }, y);
            y = AddCombo(p, "shadowdist", "shadowdist.help", "PS3_SHADOW_DIST", new[] { new Choice("", T.Get("cockpit.game")),
                new Choice("75", "75 %"), new Choice("50", "50 %"), new Choice("25", "25 %"), new Choice("10", "10 %") }, y);
            y = AddCombo(p, "shadowlayers", "shadowlayers.help", "PS3_SHADOW_CASCADES", new[] { new Choice("", T.Get("cockpit.game")),
                new Choice("2", "2"), new Choice("1", "1"), new Choice("0", T.Get("off")) }, y);
            y = AddCombo(p, "lampshadows", "lampshadows.help", "PS3_LIGHT_SHADOWS", new[] { new Choice("", T.Get("cockpit.game")),
                new Choice("1", T.Get("lampshadows.one")), new Choice("0", T.Get("chead.none")) }, y);
            y = AddCombo(p, "shadowrate", "shadowrate.help", "PS3_SHADOW_RATE", new[] { new Choice("", T.Get("redraw.every")),
                new Choice("2", T.Get("redraw.30")), new Choice("4", T.Get("redraw.15")), new Choice("8", T.Get("redraw.8")) }, y);
            y = AddCombo(p, "farshadowrate", "farshadowrate.help", "PS3_SHADOW_FAR_RATE", new[] { new Choice("", T.Get("redraw.every")),
                new Choice("2", T.Get("redraw.far2")), new Choice("3", T.Get("redraw.far3")), new Choice("4", T.Get("redraw.far4")) }, y);
            y = AddCombo(p, "envrate", "envrate.help", "PS3_ENVMAP_RATE", new[] { new Choice("", T.Get("redraw.every")),
                new Choice("2", T.Get("redraw.30")), new Choice("4", T.Get("redraw.15")), new Choice("8", T.Get("redraw.8")) }, y);
            y = AddCheck(p, "roughest", "roughest.help", "PS3_WORLD_ROUGHEST", "1", y + 4);
            y = AddCheck(p, "nomirror", "nomirror.help", "PS3_NO_MIRROR", "1", y);
            y = AddCheck(p, "nocrowd", "nocrowd.help", "PS3_NO_CROWD", "1", y);
            y = AddCheck(p, "noglassfx", "noglassfx.help", "PS3_NO_WINDOW_FX", "1", y);
            y = AddCheck(p, "nointerior", "nointerior.help", "PS3_NO_INTERIOR", "1", y);
            y = AddCheck(p, "carnoshadow", "carnoshadow.help", "PS3_CAR_NO_SHADOW", "1", y);
            y = AddCombo(p, "carshadownear", "carshadownear.help", "PS3_CAR_SHADOW_NEAR", new[] { new Choice("", T.Get("csn.all")),
                new Choice("5", T.Get("csn.5")), new Choice("3", T.Get("csn.3")), new Choice("1", T.Get("csn.1")), new Choice("0", T.Get("csn.0")) }, y);
            y = AddCombo(p, "carshadowdist", "carshadowdist.help", "PS3_CAR_SHADOW_DIST", new[] { new Choice("", T.Get("csd.any")),
                new Choice("80", "80 m"), new Choice("50", "50 m"), new Choice("30", "30 m"), new Choice("15", "15 m") }, y);
            y = AddCheck(p, "carshadowrough", "carshadowrough.help", "PS3_CAR_SHADOW_ROUGH", "1", y);
            y = AddCheck(p, "carnoreflect", "carnoreflect.help", "PS3_CAR_NO_REFLECT", "1", y);
            y = AddCombo(p, "texdetail", "texdetail.help", "LD_TEX_DETAIL", new[] { new Choice("", T.Get("texdetail.full")),
                new Choice("half", T.Get("texdetail.half")), new Choice("quarter", T.Get("texdetail.quarter")),
                new Choice("eighth", T.Get("texdetail.eighth")) }, y + 4);
            y = AddCombo(p, "texfilter", "texfilter.help", "LD_TEX_FILTER", new[] { new Choice("", T.Get("texfilter.smooth")),
                new Choice("sharp", T.Get("texfilter.sharp")) }, y);
            y = EndBox(p, y);
            // </settings-gen launcher-rows detail>
            y = AddHelp(p, T.Get("detail.more"), y + 6, 0);
            return p;
        }

        // [mon] Each monitor as Windows numbers it (Screen.DeviceName \\.\DISPLAYn, the n the game looks for), "" = the one
        // the mouse is on when the game opens (where Play was pressed), as before there was a choice.
        static Choice[] MonitorChoices()
        {
            var l = new List<Choice> { new Choice("", T.Get("monitor.mouse")) };
            var mons = new List<KeyValuePair<int, Screen>>();
            foreach (var s in Screen.AllScreens)
            {
                int i = s.DeviceName.IndexOf("DISPLAY", StringComparison.OrdinalIgnoreCase), n;
                if (i >= 0 && int.TryParse(s.DeviceName.Substring(i + 7), out n) && n > 0) mons.Add(new KeyValuePair<int, Screen>(n, s));
            }
            mons.Sort((a, b) => a.Key.CompareTo(b.Key));
            foreach (var m in mons)
                l.Add(new Choice(m.Key.ToString(), m.Key + ":  " + m.Value.Bounds.Width + " x " + m.Value.Bounds.Height + (m.Value.Primary ? "  " + T.Get("monitor.main") : "")));
            return l.ToArray();
        }

        // The game's window sizes that fit on one of this PC's screens (a size larger than every screen can't be shown).
        static Choice[] WindowSizes()
        {
            int mw = 0, mh = 0;
            foreach (var s in Screen.AllScreens) { mw = Math.Max(mw, s.Bounds.Width); mh = Math.Max(mh, s.Bounds.Height); }
            var l = new List<Choice> { new Choice("", T.Get("size.default")) };
            foreach (var z in new[] { new[] { "1280", "720", "" }, new[] { "1600", "900", "" }, new[] { "1920", "1080", "" }, new[] { "2560", "1440", "" },
                                      new[] { "2560", "1080", " (21:9)" }, new[] { "3440", "1440", " (21:9)" }, new[] { "3840", "2160", "" } })
                if (mw == 0 || (int.Parse(z[0]) <= mw && int.Parse(z[1]) <= mh)) l.Add(new Choice(z[0] + "x" + z[1], z[0] + " x " + z[1] + z[2]));
            return l.ToArray();
        }

        // -- camera presets --
        // A preset is a set of the Camera settings under one name: the launcher's own ones below, and the player's,
        // kept one per line in GT5\camera_presets.txt as  name<TAB>KEY=value;KEY=value  (a key left out = as in the
        // game). Picking one writes its values to the settings; nothing else knows about presets.
        static readonly string[] CamKeys = { "PS3_COCKPIT_FOV", "PS3_OUTSIDE_FOV", "PS3_COCKPIT_SEAT", "PS3_COCKPIT_HEIGHT",
                                             "PS3_COCKPIT_HEAD", "PS3_COCKPIT_LEVEL", "PS3_COCKPIT_LOOK",
                                             "PS3_CHASE_DIST", "PS3_CHASE_HEIGHT" };
        class CamPreset
        {
            public string Name = ""; public bool Own, Custom;
            public readonly Dictionary<string, string> V = new Dictionary<string, string>();
            public string Get(string k) { string v; return V.TryGetValue(k, out v) ? v : ""; }
            public override string ToString() { return Name; }
        }
        string CamPresetFile() { return Path.Combine(P.Gt5, "camera_presets.txt"); }
        static CamPreset CamBuiltIn(string nameKey, params string[] kv)
        {
            var c = new CamPreset { Name = T.Get(nameKey) };
            for (int i = 0; i + 1 < kv.Length; i += 2) c.V[kv[i]] = kv[i + 1];
            return c;
        }
        // A value as the Camera settings hold them: a number, at most a sign and a point with it.
        static string CamClean(string v)
        {
            var sb = new StringBuilder();
            foreach (char ch in v.Trim())
                if (sb.Length < 8 && ((ch >= '0' && ch <= '9') || ch == '-' || ch == '.')) sb.Append(ch);
            return sb.ToString();
        }
        List<CamPreset> CamPresets()
        {
            var list = new List<CamPreset>
            {
                CamBuiltIn("cockpit.game"),
                CamBuiltIn("cpreset.sim", "PS3_COCKPIT_FOV", "-10", "PS3_COCKPIT_HEAD", "0", "PS3_COCKPIT_LEVEL", "1"),
                CamBuiltIn("cpreset.wide", "PS3_COCKPIT_FOV", "20", "PS3_OUTSIDE_FOV", "10"),
                CamBuiltIn("cpreset.steady", "PS3_COCKPIT_HEAD", "25", "PS3_COCKPIT_LEVEL", "1"),
                CamBuiltIn("cpreset.turns", "PS3_COCKPIT_LOOK", "20"),
            };
            try
            {
                string f = CamPresetFile();
                if (File.Exists(f))
                    foreach (string line in File.ReadAllLines(f, Encoding.UTF8))
                    {
                        int tab = line.IndexOf('\t');
                        if (tab <= 0) continue;
                        var c = new CamPreset { Name = line.Substring(0, tab).Trim(), Own = true };
                        foreach (string part in line.Substring(tab + 1).Split(';'))
                        {
                            int eq = part.IndexOf('=');
                            if (eq <= 0) continue;
                            string k = part.Substring(0, eq).Trim();
                            if (Array.IndexOf(CamKeys, k) >= 0) c.V[k] = CamClean(part.Substring(eq + 1));
                        }
                        if (c.Name != "") list.Add(c);
                    }
            }
            catch { }
            return list;
        }
        void CamPresetsWrite(List<CamPreset> list)
        {
            var sb = new StringBuilder();
            foreach (var c in list)
            {
                if (!c.Own) continue;
                var parts = new List<string>();
                foreach (string k in CamKeys) if (c.Get(k) != "") parts.Add(k + "=" + c.Get(k));
                sb.Append(c.Name).Append('\t').Append(string.Join(";", parts.ToArray())).Append("\r\n");
            }
            try { File.WriteAllText(CamPresetFile(), sb.ToString(), new UTF8Encoding(false)); } catch { }
        }
        bool CamMatches(CamPreset c)
        {
            foreach (string k in CamKeys) if (S.Get(k) != c.Get(k)) return false;
            return true;
        }
        // The preset row over the Camera settings: the list (the preset the settings match now, or "Your own
        // settings"), Remove for one of the player's, and a name with Save for the settings as they are.
        int AddCameraPresets(Panel p, int y)
        {
            p.Controls.Add(new Label { Text = T.Get("cpreset"), AutoSize = true, Location = new Point(0, y + 4), ForeColor = Look.Text });
            var cb = new ComboBox { DropDownStyle = ComboBoxStyle.DropDownList, FlatStyle = FlatStyle.Flat, BackColor = Look.Panel, ForeColor = Look.Text, Location = new Point(250, y), Width = 300,
                                    DrawMode = DrawMode.OwnerDrawFixed, ItemHeight = 22 };
            cb.DrawItem += DrawDarkItem;
            WheelScrollsPage(cb);
            var del = new FlatButton(T.Get("mods.remove"), Look.Panel, Look.NavHot) { Location = new Point(560, y - 1), Size = new Size(120, 28) };
            p.Controls.Add(new Label { Text = T.Get("cpreset.saveas"), AutoSize = true, Location = new Point(0, y + 38), ForeColor = Look.Text });
            var name = new TextBox { MaxLength = 32, BackColor = Look.Panel, ForeColor = Look.Text, BorderStyle = BorderStyle.FixedSingle, Location = new Point(250, y + 35), Width = 300 };
            var save = new FlatButton(T.Get("cs.save"), Look.Panel, Look.NavHot) { Location = new Point(560, y + 33), Size = new Size(120, 28) };
            var quiet = new[] { false };
            MethodInvoker fill = delegate
            {
                quiet[0] = true;
                try
                {
                    cb.Items.Clear();
                    var list = CamPresets();
                    int sel = -1;
                    foreach (var c in list) cb.Items.Add(c);
                    for (int i = 0; i < list.Count && sel < 0; i++) if (list[i].Own && CamMatches(list[i])) sel = i;   // the player's own first
                    for (int i = 0; i < list.Count && sel < 0; i++) if (CamMatches(list[i])) sel = i;
                    if (sel < 0) { cb.Items.Insert(0, new CamPreset { Name = T.Get("cpreset.custom"), Custom = true }); sel = 0; }
                    cb.SelectedIndex = sel;
                    var cur = cb.SelectedItem as CamPreset;
                    del.Enabled = cur != null && cur.Own;
                }
                finally { quiet[0] = false; }
            };
            cb.SelectedIndexChanged += delegate
            {
                if (quiet[0] || comboQuiet) return;
                var c = cb.SelectedItem as CamPreset;
                if (c == null || c.Custom) return;
                foreach (string k in CamKeys) S.Set(k, c.Get(k));
                SaveQuiet();
                BeginInvoke((MethodInvoker)RefreshControls);
            };
            save.Click += delegate
            {
                string n = name.Text.Replace('\t', ' ').Trim();
                if (n == "") { name.Focus(); return; }
                var list = CamPresets();
                list.RemoveAll(delegate(CamPreset c) { return c.Own && string.Equals(c.Name, n, StringComparison.OrdinalIgnoreCase); });
                var mine = new CamPreset { Name = n, Own = true };
                foreach (string k in CamKeys) mine.V[k] = S.Get(k);
                list.Add(mine);
                CamPresetsWrite(list);
                name.Text = "";
                fill();
            };
            del.Click += delegate
            {
                var c = cb.SelectedItem as CamPreset;
                if (c == null || !c.Own) return;
                var list = CamPresets();
                list.RemoveAll(delegate(CamPreset x) { return x.Own && x.Name == c.Name; });
                CamPresetsWrite(list);
                fill();
            };
            fill();
            refreshers.Add(delegate { fill(); });   // a Camera row changed: the preset the settings match now
            p.Controls.Add(cb); p.Controls.Add(del); p.Controls.Add(name); p.Controls.Add(save);
            return AddHelp(p, T.Get("cpreset.help"), y + 68, 250);
        }

        // "As in the game", then each step labelled with the text for its direction.
        Choice[] ChasePct()
        {
            var c = new List<Choice> { new Choice("", T.Get("cockpit.game")) };
            foreach (int v in new[] { 50, 60, 70, 80, 90, 110, 125, 150, 200 }) c.Add(new Choice(v.ToString(), v + " %"));
            return c.ToArray();
        }
        Choice[] CockpitChoices(int[] steps, string plusKey, string minusKey)
        {
            var c = new List<Choice> { new Choice("", T.Get("cockpit.game")) };
            foreach (int v in steps)
                c.Add(new Choice(v.ToString(), string.Format(T.Get(v > 0 ? plusKey : minusKey), Math.Abs(v))));
            return c.ToArray();
        }

        Panel BuildControlsPage()
        {
            var p = NewPage(); int y = 0;
            y = AddHeading(p, T.Get("nav.controls"), y);
            // A controller's triggers while driving (cellPad.c, PAD_TRIGGERS): as on a PS3 pad (the game's own layout,
            // the default), or throttle and brake.
            y = AddCombo(p, "triggers", null, "PAD_TRIGGERS", new[] { new Choice("", T.Get("triggers.ps3")), new Choice("drive", T.Get("triggers.drive")) }, y);
            // The game's button symbols (GT5\src\gt5_glyphs.cpp, GT5_BUTTON_SYMBOLS): the game's own (the default), an
            // Xbox pad's, the keys bound below, or by the device used last. The same row as in the game's menu.
            y = AddCombo(p, "symbols", null, "GT5_BUTTON_SYMBOLS", new[] { new Choice("", T.Get("symbols.game")), new Choice("xbox", T.Get("symbols.xbox")),
                new Choice("keys", T.Get("symbols.keys")), new Choice("auto", T.Get("symbols.auto")) }, y);
            y = AddCheck(p, "padbg", null, "PAD_BACKGROUND", "1", y);
            y = AddCheck(p, "clip", null, "PAD_CURSOR_CLIP", "1", y);
            y = AddCombo(p, "wheel", "wheel.help", "PS3_WHEEL", new[] { new Choice("", T.Get("wheel.on")), new Choice("off", T.Get("wheel.off")) }, y + 8);
            y = AddCombo(p, "range", "range.help", "PS3_WHEEL_RANGE", new[] { new Choice("", T.Get("size.default")), new Choice("270", "270°"), new Choice("540", "540°"), new Choice("720", "720°"), new Choice("900", "900°"), new Choice("1080", "1080°") }, y);
            var ffb = new List<Choice> { new Choice("", T.Get("size.default")) };
            for (int v = 100; v >= 0; v -= 10) ffb.Add(new Choice(v.ToString(), v + "%"));
            y = AddCombo(p, "ffb", null, "PS3_WHEEL_FFB", ffb.ToArray(), y);
            y = AddCheck(p, "ffbinv", null, "PS3_WHEEL_FFB_INVERT", "1", y);
            // [pedaldz] The first part of each pedal's travel reads as released (wheel_host_win.c pedal(); "" = 2 %).
            y = AddNumber(p, "pedaldz", null, "PS3_WHEEL_PEDAL_DEADZONE", 0m, 30m, 1m, 2m, 0, "%", y);
            y = AddCheck(p, "mouse", "mouse.help", "PS3_MOUSE_STEER", "1", y + 10);
            y = AddNumber(p, "msens", "msens.help", "PS3_MOUSE_STEER_SENS", 1m, 1000m, 0.5m, 100m, 1, "%", y);
            y = AddCombo(p, "mcenter", "mcenter.help", "PS3_MOUSE_STEER_CENTER", new[] { new Choice("", T.Get("off")), new Choice("50", T.Get("mcenter.slow")), new Choice("100", T.Get("mcenter.mid")), new Choice("200", T.Get("mcenter.fast")) }, y);
            // [padsteer] #86: the stick steers the emulated G27 in races, without the game's easing.
            y = AddCheck(p, "padsteer", "padsteer.help", "PS3_PAD_STEER", "1", y + 10);
            y = AddNumber(p, "padlock", null, "PS3_PAD_STEER_LOCK", 10m, 100m, 5m, 100m, 0, "%", y);
            y = AddKeyRows(p, y + 14);
            // [inl] One wheel's or controller's own profile (GT5\controls): last on the page, as its rows change with the device.
            y = AddProfiles(p, y + 20);
            return p;
        }

        // -- keyboard keys: one row per PS3 button, labelled with what it does in GT5 --
        Dictionary<string, List<string>> keyMap;
        readonly Dictionary<string, FlatButton> keyButtons = new Dictionary<string, FlatButton>();
        string keyWait;        // the button waiting for a key, or null
        bool keyAdd;           // the key goes next to the ones there (right-click) instead of replacing them
        int keySwallowUp;      // the key just taken: its key-up isn't passed on (Alt's would open the menu)
        KeyCatcher catcher;

        // Takes the next key (or Mouse4/5) for the button waiting, before the controls see it: Tab, the
        // arrows and Alt never move the focus or open a menu while a row waits.
        class KeyCatcher : IMessageFilter
        {
            readonly LauncherForm f;
            public KeyCatcher(LauncherForm form) { f = form; }
            public bool PreFilterMessage(ref Message m)
            {
                const int KEYDOWN = 0x100, KEYUP = 0x101, CHAR = 0x102, SYSKEYDOWN = 0x104, SYSKEYUP = 0x105, SYSCHAR = 0x106,
                          XDOWN = 0x20B, XUP = 0x20C;
                int msg = m.Msg;
                if (f.keySwallowUp != 0 && (msg == KEYDOWN || msg == SYSKEYDOWN) && f.keyWait == null &&
                    (int)(m.WParam.ToInt64() & 0xFFFF) == f.keySwallowUp)
                    return true;   // the taken key repeating while it's held
                if (f.keySwallowUp != 0 && (msg == KEYUP || msg == SYSKEYUP || msg == CHAR || msg == SYSCHAR))
                {
                    if (msg == KEYUP || msg == SYSKEYUP) f.keySwallowUp = 0;
                    return true;
                }
                if (f.keyWait == null) return false;
                if (msg == KEYDOWN || msg == SYSKEYDOWN)
                {
                    int vk = (int)(m.WParam.ToInt64() & 0xFFFF);
                    f.keySwallowUp = vk;
                    if (vk == 0x1B) { f.KeyTaken(null); return true; }   // Esc: cancel (it's the game's quit key)
                    string k = KeyBinds.FromKey(vk, m.LParam.ToInt64());
                    if (k != null) f.KeyTaken(k);
                    return true;
                }
                if (msg == XDOWN) { f.KeyTaken(((m.WParam.ToInt64() >> 16) & 0xFFFF) == 1 ? "Mouse4" : "Mouse5"); return true; }
                if (msg == XUP || msg == KEYUP || msg == SYSKEYUP || msg == CHAR || msg == SYSCHAR) return true;
                return false;
            }
        }

        int AddKeyRows(Panel p, int y)
        {
            keyMap = KeyBinds.Parse(S.Get("PS3_KEYS"));
            keyButtons.Clear();
            keyWait = null;
            if (catcher == null) { catcher = new KeyCatcher(this); Application.AddMessageFilter(catcher); }
            y = AddHeading(p, T.Get("kb.title"), y);
            y = AddHelp(p, T.Get("kb.help"), y - 4, 0);
            var reset = new FlatButton(T.Get("kb.reset"), Look.Panel, Look.NavHot) { Size = new Size(240, 30), Location = new Point(0, y) };
            reset.Click += delegate { keyWait = null; keyMap = KeyBinds.Defaults(); SaveKeys(); };
            p.Controls.Add(reset);
            y += 42;
            foreach (var b in KeyBinds.Order)
            {
                if (b == "lstick_up") { y = AddHelp(p, T.Get("kb.stick"), y + 6, 0) - 4; }
                string btn = b;
                var action = new Label { Text = T.Get("kb.a." + b), AutoSize = false, Size = new Size(250, 26), Location = new Point(0, y + 2), ForeColor = Look.Text, TextAlign = ContentAlignment.MiddleLeft, Cursor = Cursors.Hand };
                var pad = new Label { Text = T.Get("kb.b." + b), AutoSize = false, Size = new Size(195, 26), Location = new Point(255, y + 2), ForeColor = Look.Dim, TextAlign = ContentAlignment.MiddleLeft, Cursor = Cursors.Hand };
                var key = new FlatButton("", Look.Panel, Look.NavHot) { Size = new Size(190, 28), Location = new Point(455, y + 1), TextAlign = ContentAlignment.MiddleLeft };
                var clear = new FlatButton("×", Look.Panel, Look.NavHot) { Size = new Size(30, 28), Location = new Point(649, y + 1) };
                MouseEventHandler start = delegate(object s, MouseEventArgs e)
                {
                    if (e.Button != MouseButtons.Left && e.Button != MouseButtons.Right) return;
                    keyWait = btn; keyAdd = e.Button == MouseButtons.Right; ShowKeys();
                };
                action.MouseUp += start; pad.MouseUp += start; key.MouseUp += start;
                clear.Click += delegate { keyWait = null; keyMap[btn].Clear(); SaveKeys(); };
                p.Controls.Add(action); p.Controls.Add(pad); p.Controls.Add(key); p.Controls.Add(clear);
                keyButtons[b] = key;
                y += 32;
            }
            y = AddHelp(p, T.Get("kb.views"), y + 8, 0);
            ShowKeys();
            return y;
        }

        void KeyTaken(string k)
        {
            string b = keyWait;
            keyWait = null;
            if (b != null && k != null)
            {
                foreach (var kv in keyMap) if (kv.Key != b) kv.Value.Remove(k);   // a key used elsewhere moves here
                if (!keyAdd) keyMap[b].Clear();
                if (!keyMap[b].Contains(k) && keyMap[b].Count < 4) keyMap[b].Add(k);
                SaveKeys();
                return;
            }
            ShowKeys();
        }

        void SaveKeys()
        {
            S.Set("PS3_KEYS", KeyBinds.Format(keyMap));
            SaveQuiet();
            ShowKeys();
        }

        void ShowKeys()
        {
            foreach (var kv in keyButtons)
            {
                var names = new List<string>();
                foreach (var k in keyMap[kv.Key]) names.Add(KeyBinds.Pretty(k));
                bool wait = kv.Key == keyWait;
                kv.Value.Text = wait ? T.Get("kb.press") : names.Count == 0 ? T.Get("kb.none") : string.Join("  /  ", names.ToArray());
                kv.Value.Normal = wait ? Look.Blue : Look.Panel;   // waiting for a key: blue, not a failure's red
                kv.Value.BackColor = kv.Value.Normal;
                kv.Value.ForeColor = names.Count == 0 && !wait ? Look.Dim : Look.Text;
            }
        }

        // -- [inl] Profiles: one wheel's or one controller's own buttons, axes and curves, as small text files in
        //    GT5\controls that the game's input layer reads when it starts (runtime libs\input\input_layer.c, which has
        //    the format). Nothing is written until Save. The device is read through Windows' simple joystick calls
        //    (winmm), only while the Controls page is in front: its buttons for "press a button", its axes for the
        //    line under the device and the curves' dots. --
        [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
        struct JoyCaps
        {
            public ushort wMid, wPid;
            [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 32)] public string szPname;
            public uint wXmin, wXmax, wYmin, wYmax, wZmin, wZmax, wNumButtons, wPeriodMin, wPeriodMax,
                        wRmin, wRmax, wUmin, wUmax, wVmin, wVmax, wCaps, wMaxAxes, wNumAxes, wMaxButtons;
            [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 32)] public string szRegKey;
            [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 260)] public string szOEMVxD;
        }
        [StructLayout(LayoutKind.Sequential)]
        struct JoyInfoEx
        {
            public int dwSize, dwFlags;
            public uint dwXpos, dwYpos, dwZpos, dwRpos, dwUpos, dwVpos, dwButtons, dwButtonNumber, dwPOV, dwReserved1, dwReserved2;
        }
        [DllImport("winmm.dll", CharSet = CharSet.Unicode, EntryPoint = "joyGetDevCapsW", ExactSpelling = true)]
        static extern int joyGetDevCaps(IntPtr id, ref JoyCaps caps, int size);
        [DllImport("winmm.dll")] static extern int joyGetPosEx(int id, ref JoyInfoEx info);
        [DllImport("winmm.dll")] static extern int joyGetNumDevs();

        class ProfDev
        {
            public string Label = "", File = "";
            public bool Wheel, Any;
            public int Vid, Pid, Joy = -1;
            public override string ToString() { return Label; }
        }
        class ProfCurveRow
        {
            public string Name, Kind;        // the profile's name for it; "steer", "pedal" or "stick"
            public CheckBox On;
            public NumericUpDown[] N;        // dead zone, end, linearity, start, most
            public Panel Draw;
        }
        static readonly string[] ProfWheelBtns = { "cross", "square", "circle", "triangle", "r1", "l1", "r2", "l2", "select", "start", "r3", "l3",
                                                   "up", "down", "left", "right", "gear1", "gear2", "gear3", "gear4", "gear5", "gear6", "gearr", "songnext", "songprev" };
        static readonly string[] ProfPadBtns = { "cross", "circle", "square", "triangle", "l1", "r1", "l2", "r2", "l3", "r3",
                                                 "select", "start", "up", "down", "left", "right" };
        static readonly string[] ProfAxes = { "x", "y", "z", "rx", "ry", "rz", "s0", "s1" };
        Panel profBox;
        ComboBox profDevBox, profKindBox;
        Label profLive, profState;
        TextBox profName;
        CheckBox profWatch;
        readonly List<ProfDev> profDevs = new List<ProfDev>();
        readonly Dictionary<string, string> profAxis = new Dictionary<string, string>();   // steer / throttle / brake / clutch -> "rz", "rz inverted", "none"
        readonly Dictionary<string, string> profBtn = new Dictionary<string, string>();    // a PS3 button -> "3", "s1", "none" (wheel); "circle", "none" (controller)
        readonly Dictionary<string, string> profCurve = new Dictionary<string, string>();  // a curve's name -> its numbers, as in the file
        readonly List<string> profKeep = new List<string>();                               // lines this page doesn't show: kept as they were
        readonly Dictionary<string, FlatButton> profBtnRows = new Dictionary<string, FlatButton>();
        readonly List<ProfCurveRow> profCurveRows = new List<ProfCurveRow>();
        bool profWheel = true, profReopen, profQuiet;
        string profNameText = "";
        string profWait;          // the wheel button row waiting for a press, or null
        uint profWaitHeld;        // the buttons held when it began (a press is one that wasn't)
        System.Windows.Forms.Timer profTimer;
        JoyInfoEx profPos, profRest;
        bool profPosOk, profRestOk, profScanned;

        string ProfDir() { return Path.Combine(P.Gt5, "controls"); }

        int AddProfiles(Panel p, int y)
        {
            y = AddHeading(p, T.Get("prof.title"), y);
            y = AddHelp(p, T.Get("prof.help"), y - 4, 0);
            p.Controls.Add(new Label { Text = T.Get("prof.device"), AutoSize = true, Location = new Point(0, y + 4), ForeColor = Look.Text });
            profDevBox = ProfCombo(250, y, 300);
            p.Controls.Add(profDevBox);
            var again = new FlatButton(T.Get("prof.rescan"), Look.Panel, Look.NavHot) { Size = new Size(120, 28), Location = new Point(560, y) };
            p.Controls.Add(again);
            y += 34;
            p.Controls.Add(new Label { Text = T.Get("prof.kind"), AutoSize = true, Location = new Point(0, y + 4), ForeColor = Look.Text });
            profKindBox = ProfCombo(250, y, 300);
            profKindBox.Items.Add(new Choice("wheel", T.Get("prof.kind.wheel")));
            profKindBox.Items.Add(new Choice("pad", T.Get("prof.kind.pad")));
            p.Controls.Add(profKindBox);
            y += 34;
            profLive = new Label { Text = T.Get("prof.live.none"), ForeColor = Look.Dim, Font = Look.F(8.75f, FontStyle.Regular), AutoSize = false,
                                   Size = new Size(700, 36), Location = new Point(0, y) };
            p.Controls.Add(profLive);
            y += 40;
            profBox = new Panel { Location = new Point(0, y), Size = new Size(720, 10), BackColor = Look.Bg };
            p.Controls.Add(profBox);
            profDevBox.SelectedIndexChanged += delegate
            {
                if (profQuiet) return;
                var d = profDevBox.SelectedItem as ProfDev;
                if (d != null) ProfOpen(d);
            };
            profKindBox.SelectedIndexChanged += delegate
            {
                if (profQuiet) return;
                var d = profDevBox.SelectedItem as ProfDev;
                if (d == null || d.Any || (profKindBox.SelectedIndex == 0) == d.Wheel) return;
                d.Wheel = profKindBox.SelectedIndex == 0;
                ProfOpen(d);
            };
            again.Click += delegate { ProfFindDevices(true); };
            // The devices are asked for when the page is first shown (ProfTick), not while the launcher opens: Windows
            // can take a moment for each empty joystick slot.
            profScanned = false;
            ProfFindDevices(false);
            if (profTimer == null && !Program.Screenshot)
            {
                profTimer = new System.Windows.Forms.Timer { Interval = 50 };
                profTimer.Tick += delegate { ProfTick(); };
                profTimer.Start();
            }
            return y + profBox.Height;
        }

        ComboBox ProfCombo(int x, int y, int w)
        {
            var cb = new ComboBox { DropDownStyle = ComboBoxStyle.DropDownList, FlatStyle = FlatStyle.Flat, BackColor = Look.Panel, ForeColor = Look.Text,
                                    Location = new Point(x, y), Width = w, DrawMode = DrawMode.OwnerDrawFixed, ItemHeight = 22 };
            cb.DrawItem += DrawDarkItem;
            WheelScrollsPage(cb);
            return cb;
        }

        // The name Windows shows for a game controller (Game Controllers in the control panel), else winmm's.
        static string JoyName(JoyCaps c)
        {
            string key = string.Format(@"System\CurrentControlSet\Control\MediaProperties\PrivateProperties\Joystick\OEM\VID_{0:X4}&PID_{1:X4}", c.wMid, c.wPid);
            foreach (var root in new[] { Microsoft.Win32.Registry.CurrentUser, Microsoft.Win32.Registry.LocalMachine })
            {
                try
                {
                    using (var k = root.OpenSubKey(key))
                    {
                        string v = k != null ? k.GetValue("OEMName") as string : null;
                        if (!string.IsNullOrEmpty(v)) return v.Trim();
                    }
                }
                catch { }
            }
            return string.IsNullOrEmpty(c.szPname) ? "?" : c.szPname.Trim();
        }

        // A first guess at a wheel; "It is a" changes it.
        static bool LooksLikeWheel(string name, int vid, int pid)
        {
            string n = (name ?? "").ToLowerInvariant();
            if (n.Contains("wheel") || n.Contains("racing") || n.Contains("driving force") || n.Contains("fanatec") || n.Contains("moza") || n.Contains("simucube"))
                return true;
            if (vid == 0x044F || vid == 0x0EB7 || vid == 0x346E) return true;   // Thrustmaster, Fanatec, MOZA
            return vid == 0x046D && pid >= 0xC240 && pid <= 0xC2AF;              // Logitech's wheels
        }

        // The *.txt files of GT5\controls, in the order the game reads them (letters compared lower case).
        List<string> ProfFiles()
        {
            var l = new List<string>();
            try
            {
                if (Directory.Exists(ProfDir()))
                    foreach (var f in Directory.GetFiles(ProfDir(), "*.txt")) l.Add(Path.GetFileName(f));
            }
            catch { }
            l.Sort(delegate(string a, string b)
            {
                int n = Math.Min(a.Length, b.Length);
                for (int i = 0; i < n; i++) { int d = char.ToLowerInvariant(a[i]) - char.ToLowerInvariant(b[i]); if (d != 0) return d; }
                return a.Length - b.Length;
            });
            return l;
        }

        // A profile's device line, as the game reads it (input_layer.c parse_device); false: not a profile, or the test wheel's.
        bool ProfDeviceOf(string file, out bool wheel, out bool any, out int vid, out int pid, out string name)
        {
            wheel = false; any = true; vid = 0; pid = 0; name = "";
            string text;
            try { text = File.ReadAllText(Path.Combine(ProfDir(), file)); } catch { return false; }
            int kind = -1;
            bool virt = false, found = false;
            foreach (string raw in text.Replace("\r", "").Split('\n'))
            {
                string line = raw;
                int h = line.IndexOf('#');
                if (h >= 0) line = line.Substring(0, h);
                int eq = line.IndexOf('=');
                if (eq < 0) continue;
                string key = line.Substring(0, eq).Trim().ToLowerInvariant(), val = line.Substring(eq + 1).Trim();
                if (key == "name" && name == "") { name = val; continue; }
                if (key != "device" || found) continue;
                found = true;
                string[] w = val.ToLowerInvariant().Split(new[] { ' ', '\t', ',', '=', ':' }, StringSplitOptions.RemoveEmptyEntries);
                for (int i = 0; i < w.Length; i++)
                {
                    if (w[i] == "wheel") kind = 1;
                    else if (w[i] == "pad" || w[i] == "controller" || w[i] == "gamepad") kind = 0;
                    else if (w[i] == "virtual") virt = true;
                    else if (i + 1 < w.Length && Regex.IsMatch(w[i], "^[0-9a-f]{4}$") && Regex.IsMatch(w[i + 1], "^[0-9a-f]{4}$"))
                    {
                        vid = Convert.ToInt32(w[i], 16); pid = Convert.ToInt32(w[i + 1], 16); any = false; i++;
                    }
                    else { kind = -1; break; }
                }
            }
            if (kind < 0 || virt) return false;
            wheel = kind == 1;
            return true;
        }

        // The profile the game would take for this device: its own (by vid:pid), else none.
        string ProfFileFor(ProfDev d)
        {
            foreach (var f in ProfFiles())
            {
                bool w, any; int v, pd; string nm;
                if (!ProfDeviceOf(f, out w, out any, out v, out pd, out nm) || w != d.Wheel) continue;
                if (d.Any ? any : (!any && v == d.Vid && pd == d.Pid)) return f;
            }
            return "";
        }

        // 1: a wheel profile is saved for this vid:pid, 0: a controller profile, -1: none.
        int ProfSavedKind(int vid, int pid)
        {
            foreach (var f in ProfFiles())
            {
                bool w, any; int v, pd; string nm;
                if (ProfDeviceOf(f, out w, out any, out v, out pd, out nm) && !any && v == vid && pd == pid) return w ? 1 : 0;
            }
            return -1;
        }

        // The list: every wheel, every controller, the devices connected now (joy: asked of Windows) and devices with a
        // profile saved that aren't connected.
        void ProfFindDevices(bool joy)
        {
            var keep = profDevBox.SelectedItem as ProfDev;
            profDevs.Clear();
            profDevs.Add(new ProfDev { Label = T.Get("prof.anywheel"), Wheel = true, Any = true });
            profDevs.Add(new ProfDev { Label = T.Get("prof.anypad"), Wheel = false, Any = true });
            int n = 0;
            if (joy) { try { n = joyGetNumDevs(); } catch { n = 0; } }
            for (int i = 0; i < n && i < 16; i++)
            {
                var pos = new JoyInfoEx { dwSize = Marshal.SizeOf(typeof(JoyInfoEx)), dwFlags = 0xFF };
                var caps = new JoyCaps();
                try
                {
                    if (joyGetPosEx(i, ref pos) != 0) continue;   // nothing connected there
                    if (joyGetDevCaps(new IntPtr(i), ref caps, Marshal.SizeOf(typeof(JoyCaps))) != 0) continue;
                }
                catch { break; }
                bool listed = false;
                foreach (var e in profDevs) if (!e.Any && e.Vid == caps.wMid && e.Pid == caps.wPid) listed = true;
                if (listed) continue;
                string name = JoyName(caps);
                int saved = ProfSavedKind(caps.wMid, caps.wPid);   // a profile saved for it says what it is
                profDevs.Add(new ProfDev { Label = name + "  (" + caps.wMid.ToString("X4") + ":" + caps.wPid.ToString("X4") + ")",
                                           Wheel = saved >= 0 ? saved == 1 : LooksLikeWheel(name, caps.wMid, caps.wPid), Vid = caps.wMid, Pid = caps.wPid, Joy = i });
            }
            // a profile saved for a device that isn't connected now
            foreach (var f in ProfFiles())
            {
                bool w, any; int v, pd; string nm;
                if (!ProfDeviceOf(f, out w, out any, out v, out pd, out nm) || any) continue;
                bool listed = false;
                foreach (var e in profDevs) if (!e.Any && e.Vid == v && e.Pid == pd) listed = true;
                if (listed) continue;
                string label = (nm != "" ? nm : T.Get(w ? "prof.kind.wheel" : "prof.kind.pad")) + "  (" + v.ToString("X4") + ":" + pd.ToString("X4") + ")";
                profDevs.Add(new ProfDev { Label = string.Format(T.Get("prof.saved"), label), Wheel = w, Vid = v, Pid = pd });
            }
            profQuiet = true;
            try
            {
                profDevBox.Items.Clear();
                foreach (var d in profDevs) profDevBox.Items.Add(d);
                int pick = -1;
                if (keep != null)   // the one chosen before, if it is still there
                    for (int i = 0; i < profDevs.Count && pick < 0; i++)
                        if (profDevs[i].Any == keep.Any && profDevs[i].Vid == keep.Vid && profDevs[i].Pid == keep.Pid && (!keep.Any || profDevs[i].Wheel == keep.Wheel))
                            pick = i;
                for (int i = 2; i < profDevs.Count && pick < 0; i++) if (profDevs[i].Joy >= 0 && profDevs[i].Wheel) pick = i;   // else a wheel connected now
                for (int i = 2; i < profDevs.Count && pick < 0; i++) if (profDevs[i].Joy >= 0) pick = i;
                profDevBox.SelectedIndex = pick < 0 ? 0 : pick;
            }
            finally { profQuiet = false; }
            ProfOpen((ProfDev)profDevBox.SelectedItem);
        }

        // The device's profile into the rows (none: every row as the game sets it).
        void ProfOpen(ProfDev d)
        {
            profWait = null;
            profPosOk = false; profRestOk = false;
            profAxis.Clear(); profBtn.Clear(); profCurve.Clear(); profKeep.Clear();
            profReopen = false; profNameText = "";
            profWheel = d.Wheel;
            d.File = ProfFileFor(d);
            if (d.File != "")
            {
                string text = "";
                try { text = File.ReadAllText(Path.Combine(ProfDir(), d.File)); } catch { }
                foreach (string raw in text.Replace("\r", "").Split('\n'))
                {
                    string line = raw;
                    int h = line.IndexOf('#');
                    if (h >= 0) line = line.Substring(0, h);
                    line = line.Trim();
                    if (line == "") continue;
                    int eq = line.IndexOf('=');
                    if (eq < 0) { profKeep.Add(line); continue; }
                    string key = Regex.Replace(line.Substring(0, eq).Trim().ToLowerInvariant(), @"\s+", " ");
                    string val = line.Substring(eq + 1).Trim(), lv = Regex.Replace(val.ToLowerInvariant(), @"\s+", " ");
                    if (key == "device") continue;
                    if (key == "name") { profNameText = val; continue; }
                    if (key == "steering") key = "steer";
                    if (key == "steer" || key == "throttle" || key == "brake" || key == "clutch") { profAxis[key] = lv; continue; }
                    if (key.StartsWith("button ")) { profBtn[key.Substring(7).Trim()] = lv; continue; }
                    if (key.StartsWith("curve ")) { profCurve[key.Substring(6).Trim()] = lv; continue; }
                    if (key == "watch") { profReopen = lv == "reopen"; continue; }
                    profKeep.Add(line);
                }
            }
            profQuiet = true;
            try { profKindBox.SelectedIndex = profWheel ? 0 : 1; profKindBox.Enabled = !d.Any; } finally { profQuiet = false; }
            ProfBuildEditor();
            ProfSay(ProfStateText(d));
            if (ProfReadJoy() < 0) profLive.Text = T.Get("prof.live.none");
        }

        // Which file the game uses for this device: its own, else the one for every wheel / controller (input_layer.c inl_profile_for).
        string ProfStateText(ProfDev d)
        {
            if (d.File != "") return string.Format(T.Get("prof.state.file"), d.File);
            if (!d.Any)
            {
                string every = ProfFileFor(new ProfDev { Wheel = d.Wheel, Any = true });
                if (every != "") return string.Format(T.Get("prof.state.any"), every);
            }
            return T.Get("prof.state.none");
        }

        void ProfBuildEditor()
        {
            var old = new List<Control>();
            foreach (Control c in profBox.Controls) old.Add(c);
            profBox.Controls.Clear();
            foreach (var c in old) c.Dispose();
            profBtnRows.Clear(); profCurveRows.Clear();
            profQuiet = true;
            var b = profBox;
            int y = 0;
            b.Controls.Add(new Label { Text = T.Get("prof.name"), AutoSize = true, Location = new Point(0, y + 4), ForeColor = Look.Text });
            profName = new TextBox { MaxLength = 60, BackColor = Look.Panel, ForeColor = Look.Text, BorderStyle = BorderStyle.FixedSingle,
                                     Location = new Point(250, y), Width = 300, Text = profNameText };
            profName.TextChanged += delegate { if (!profQuiet) ProfChanged(); };
            b.Controls.Add(profName);
            y += 40;
            if (profWheel)
            {
                y = ProfSub(b, T.Get("prof.axes"), y);
                foreach (var ax in new[] { "steer", "throttle", "brake", "clutch" }) y = ProfAxisRow(b, ax, y);
                y = ProfSub(b, T.Get("prof.buttons"), y + 6);
                y = AddHelp(b, T.Get("prof.wbtn.help"), y - 6, 0);
                foreach (var name in ProfWheelBtns) y = ProfWheelBtnRow(b, name, y);
                profWatch = new CheckBox { Text = T.Get("prof.watch"), AutoSize = true, Location = new Point(0, y + 6), ForeColor = Look.Text, Checked = profReopen };
                profWatch.CheckedChanged += delegate { if (profQuiet) return; profReopen = profWatch.Checked; ProfChanged(); };
                b.Controls.Add(profWatch);
                y += 38;
            }
            else
            {
                y = ProfSub(b, T.Get("prof.buttons"), y);
                y = AddHelp(b, T.Get("prof.pbtn.help"), y - 6, 0);
                foreach (var name in ProfPadBtns) y = ProfPadBtnRow(b, name, y);
            }
            y = ProfSub(b, T.Get("prof.curves"), y + 6);
            y = AddHelp(b, T.Get("prof.curves.help"), y - 6, 0);
            y = AddHelp(b, T.Get("prof.own"), y - 8, 0);
            string[] cols = { "prof.dz", "prof.end", "prof.lin", "prof.start", "prof.max" };
            for (int k = 0; k < cols.Length; k++)
                b.Controls.Add(new Label { Text = T.Get(cols[k]) + (k == 2 ? "" : " %"), AutoSize = false, Size = new Size(74, 18), Location = new Point(250 + k * 76, y),
                                           ForeColor = Look.Dim, Font = Look.F(8.75f, FontStyle.Regular) });
            y += 22;
            if (profWheel)
            {
                y = ProfCurveRowAdd(b, "steer", "steer", T.Get("prof.steer"), y);
                y = ProfCurveRowAdd(b, "throttle", "pedal", T.Get("prof.throttle"), y);
                y = ProfCurveRowAdd(b, "brake", "pedal", T.Get("prof.brake"), y);
                y = ProfCurveRowAdd(b, "clutch", "pedal", T.Get("prof.clutch"), y);
            }
            else
            {
                y = ProfCurveRowAdd(b, "left stick", "stick", T.Get("prof.lstick"), y);
                y = ProfCurveRowAdd(b, "right stick", "stick", T.Get("prof.rstick"), y);
                y = ProfCurveRowAdd(b, "left trigger", "pedal", T.Get("prof.ltrig"), y);
                y = ProfCurveRowAdd(b, "right trigger", "pedal", T.Get("prof.rtrig"), y);
            }
            var save = new FlatButton(T.Get("prof.save"), Look.Panel, Look.NavHot) { Size = new Size(200, 30), Location = new Point(0, y + 10) };
            var remove = new FlatButton(T.Get("prof.remove"), Look.Panel, Look.NavHot) { Size = new Size(200, 30), Location = new Point(210, y + 10) };
            var folder = new FlatButton(T.Get("prof.folder"), Look.Panel, Look.NavHot) { Size = new Size(200, 30), Location = new Point(420, y + 10) };
            save.Click += delegate { ProfSave(); };
            remove.Click += delegate { ProfRemove(); };
            folder.Click += delegate
            {
                try { Directory.CreateDirectory(ProfDir()); Process.Start("explorer.exe", "\"" + ProfDir() + "\""); } catch { }
            };
            b.Controls.Add(save); b.Controls.Add(remove); b.Controls.Add(folder);
            y += 48;
            profState = new Label { Text = "", ForeColor = Look.Dim, AutoSize = false, Size = new Size(700, 40), Location = new Point(0, y) };
            b.Controls.Add(profState);
            y += 44;
            b.Height = y;
            profQuiet = false;
            ProfShowBtns();
        }

        int ProfSub(Panel b, string text, int y)
        {
            b.Controls.Add(new Label { Text = text, Font = Look.F(11f, FontStyle.Bold), ForeColor = Look.Text, AutoSize = true, Location = new Point(0, y + 2) });
            return y + 32;
        }

        // steer / throttle / brake / clutch: an axis by its name, or as the game sets it; a pedal can be reversed.
        int ProfAxisRow(Panel b, string ax, int y)
        {
            b.Controls.Add(new Label { Text = T.Get("prof." + ax), AutoSize = true, Location = new Point(0, y + 4), ForeColor = Look.Text });
            var cb = ProfCombo(250, y, 200);
            cb.Items.Add(new Choice("", T.Get("prof.default")));
            foreach (var a in ProfAxes)
                cb.Items.Add(new Choice(a, a[0] == 's' ? string.Format(T.Get("prof.slider"), a == "s0" ? 1 : 2) : a.ToUpperInvariant()));
            if (ax != "steer") cb.Items.Add(new Choice("none", T.Get("prof.none")));
            string cur;
            profAxis.TryGetValue(ax, out cur);
            string[] w = (cur ?? "").Split(new[] { ' ' }, StringSplitOptions.RemoveEmptyEntries);
            string a0 = w.Length > 0 ? w[0] : "";
            if (a0 == "slider" || a0 == "slider0") a0 = "s0";
            if (a0 == "slider1") a0 = "s1";
            bool inv = w.Length > 1 && (w[1] == "inverted" || w[1] == "reversed" || w[1] == "inv");
            int sel = 0;
            for (int i = 0; i < cb.Items.Count; i++) if (((Choice)cb.Items[i]).Value == a0) sel = i;
            if (a0 != "" && sel == 0) { cb.Items.Add(new Choice(a0, a0)); sel = cb.Items.Count - 1; }   // a word this list doesn't have: kept
            cb.SelectedIndex = sel;
            b.Controls.Add(cb);
            CheckBox rev = null;
            if (ax != "steer")
            {
                rev = new CheckBox { Text = T.Get("prof.reversed"), AutoSize = true, Location = new Point(462, y + 3), ForeColor = Look.Text, Checked = inv };
                b.Controls.Add(rev);
            }
            EventHandler set = delegate
            {
                string v = ((Choice)cb.SelectedItem).Value;
                bool canRev = v != "" && v != "none";
                if (rev != null) rev.Enabled = canRev;
                if (profQuiet) return;
                if (v == "") profAxis.Remove(ax);
                else profAxis[ax] = v + (canRev && rev != null && rev.Checked ? " inverted" : "");
                ProfChanged();
                foreach (var r in profCurveRows) r.Draw.Invalidate();
            };
            cb.SelectedIndexChanged += set;
            if (rev != null) rev.CheckedChanged += set;
            set(null, EventArgs.Empty);
            return y + 34;
        }

        // A wheel's button: click, then press it on the wheel; × gives the row back to the game.
        int ProfWheelBtnRow(Panel b, string name, int y)
        {
            string label = name == "gearr" || name.StartsWith("song") ? T.Get("prof." + name) : name.StartsWith("gear") ? string.Format(T.Get("prof.gear"), name.Substring(4)) : T.Get("kb.b." + name);
            var l = new Label { Text = label, AutoSize = false, Size = new Size(245, 26), Location = new Point(0, y + 2), ForeColor = Look.Text,
                                TextAlign = ContentAlignment.MiddleLeft, Cursor = Cursors.Hand };
            var btn = new FlatButton("", Look.Panel, Look.NavHot) { Size = new Size(190, 28), Location = new Point(250, y + 1), TextAlign = ContentAlignment.MiddleLeft };
            var clear = new FlatButton("×", Look.Panel, Look.NavHot) { Size = new Size(30, 28), Location = new Point(444, y + 1) };
            EventHandler wait = delegate
            {
                if (ProfReadJoy() < 0 && profWait == null) { profLive.Text = T.Get("prof.live.none"); return; }   // nothing to read a press from
                profWait = profWait == name ? null : name;   // a second click stops waiting
                profWaitHeld = profPosOk ? profPos.dwButtons : 0;
                ProfShowBtns();
            };
            l.Click += wait;
            btn.Click += wait;
            clear.Click += delegate { profWait = null; profBtn.Remove(name); ProfShowBtns(); ProfChanged(); };
            b.Controls.Add(l); b.Controls.Add(btn); b.Controls.Add(clear);
            profBtnRows[name] = btn;
            return y + 32;
        }

        void ProfShowBtns()
        {
            foreach (var kv in profBtnRows)
            {
                string v;
                profBtn.TryGetValue(kv.Key, out v);
                bool wait = kv.Key == profWait;
                kv.Value.Text = wait ? T.Get("prof.press") : ProfBtnText(v);
                kv.Value.Normal = wait ? Look.Blue : Look.Panel;   // waiting for a press: blue, as the keyboard rows
                kv.Value.BackColor = kv.Value.Normal;
                kv.Value.ForeColor = string.IsNullOrEmpty(v) && !wait ? Look.Dim : Look.Text;
            }
        }

        static string ProfBtnText(string v)
        {
            if (string.IsNullOrEmpty(v)) return T.Get("prof.default");
            if (v == "none" || v == "0") return T.Get("prof.none");
            if (v.StartsWith("s")) return string.Format(T.Get("prof.btn.sh"), v.Substring(1));
            return string.Format(T.Get("prof.btn.n"), v);
        }

        // A controller's PS3 button: which of its buttons gives it.
        int ProfPadBtnRow(Panel b, string name, int y)
        {
            b.Controls.Add(new Label { Text = T.Get("kb.b." + name), AutoSize = false, Size = new Size(245, 26), Location = new Point(0, y + 2), ForeColor = Look.Text,
                                       TextAlign = ContentAlignment.MiddleLeft });
            var cb = ProfCombo(250, y, 220);
            cb.Items.Add(new Choice("", T.Get("prof.default")));
            foreach (var s in ProfPadBtns) cb.Items.Add(new Choice(s, T.Get("kb.b." + s)));
            cb.Items.Add(new Choice("none", T.Get("prof.none")));
            string cur;
            profBtn.TryGetValue(name, out cur);
            cur = cur ?? "";
            int sel = -1;
            for (int i = 0; i < cb.Items.Count; i++) if (((Choice)cb.Items[i]).Value == cur) sel = i;
            if (sel < 0) { cb.Items.Add(new Choice(cur, cur)); sel = cb.Items.Count - 1; }   // "cross/circle" and the like: kept
            cb.SelectedIndex = sel;
            cb.SelectedIndexChanged += delegate
            {
                if (profQuiet) return;
                string v = ((Choice)cb.SelectedItem).Value;
                if (v == "") profBtn.Remove(name); else profBtn[name] = v;
                ProfChanged();
            };
            b.Controls.Add(cb);
            return y + 32;
        }

        // One axis' curve: off = as the game does it today (the numbers show that); on = the numbers, saved as a "curve" line.
        int ProfCurveRowAdd(Panel b, string name, string kind, string label, int y)
        {
            var r = new ProfCurveRow { Name = name, Kind = kind };
            string cur;
            bool on = profCurve.TryGetValue(name, out cur);
            decimal[] v = on ? new decimal[] { 0m, 0m, 1m, 0m, 100m } : ProfCurveDefaults(name, kind);   // a line's missing words are these
            if (on) ProfCurveParse(cur, v);
            r.On = new CheckBox { Text = label, AutoSize = false, Size = new Size(240, 26), Location = new Point(0, y + 2), ForeColor = Look.Text, Checked = on };
            b.Controls.Add(r.On);
            decimal[] lo = { 0m, 0m, 0.2m, 0m, 10m }, hi = { 50m, 70m, 5m, 50m, 100m }, step = { 1m, 1m, 0.1m, 1m, 5m };
            int[] dec = { 0, 0, 1, 0, 0 };
            r.N = new NumericUpDown[5];
            for (int k = 0; k < 5; k++)
            {
                var n = new NumericUpDown { Minimum = lo[k], Maximum = hi[k], Increment = step[k], DecimalPlaces = dec[k], BackColor = Look.Panel, ForeColor = Look.Text,
                                            BorderStyle = BorderStyle.FixedSingle, Location = new Point(250 + k * 76, y), Width = 66, TextAlign = HorizontalAlignment.Right };
                n.Value = Math.Max(lo[k], Math.Min(hi[k], v[k]));
                WheelScrollsPage(n);
                n.ValueChanged += delegate { if (profQuiet) return; r.Draw.Invalidate(); ProfChanged(); };
                b.Controls.Add(n);
                r.N[k] = n;
            }
            r.Draw = new Panel { Location = new Point(632, y - 6), Size = new Size(68, 40), BackColor = Look.Panel };
            r.Draw.Paint += delegate(object s, PaintEventArgs e) { ProfDrawCurve(r, e.Graphics, r.Draw.Width, r.Draw.Height); };
            b.Controls.Add(r.Draw);
            EventHandler en = delegate
            {
                for (int k = 0; k < 5; k++) r.N[k].Enabled = r.On.Checked && (k != 3 || kind != "pedal");   // a pedal has no start
                r.Draw.Invalidate();
            };
            r.On.CheckedChanged += delegate { en(null, EventArgs.Empty); if (!profQuiet) ProfChanged(); };
            en(null, EventArgs.Empty);
            profCurveRows.Add(r);
            return y + 44;
        }

        // What the game does today without a curve line: the pedals' dead zone (PS3_WHEEL_PEDAL_DEADZONE, 2 %), the
        // sticks' (PAD_STICK_DEADZONE 8 %, below 0 a start instead, and PAD_STICK_RANGE); nothing for the rim and triggers.
        decimal[] ProfCurveDefaults(string name, string kind)
        {
            var v = new decimal[] { 0m, 0m, 1m, 0m, 100m };
            decimal d;
            if (name == "throttle" || name == "brake" || name == "clutch")
            {
                v[0] = 2m;
                if (decimal.TryParse(S.Get("PS3_WHEEL_PEDAL_DEADZONE").Trim(), NumberStyles.Float, CultureInfo.InvariantCulture, out d)) v[0] = Math.Max(0m, Math.Min(30m, d));
            }
            else if (kind == "stick")
            {
                v[0] = 8m;
                if (decimal.TryParse(S.Get("PAD_STICK_DEADZONE").Trim(), NumberStyles.Float, CultureInfo.InvariantCulture, out d))
                {
                    d = Math.Max(-30m, Math.Min(30m, d));
                    if (d < 0) { v[0] = 0m; v[3] = -d; } else v[0] = d;
                }
                if (decimal.TryParse(S.Get("PAD_STICK_RANGE").Trim(), NumberStyles.Float, CultureInfo.InvariantCulture, out d) && d > 0)
                    v[1] = 100m - Math.Max(30m, Math.Min(100m, d));
            }
            return v;
        }

        static void ProfCurveParse(string s, decimal[] v)
        {
            string[] w = s.Split(new[] { ' ', '\t', ',', '=', ':' }, StringSplitOptions.RemoveEmptyEntries);
            for (int i = 0; i + 1 < w.Length; i += 2)
            {
                decimal x;
                if (!decimal.TryParse(w[i + 1], NumberStyles.Float, CultureInfo.InvariantCulture, out x)) continue;
                switch (w[i])
                {
                    case "deadzone": case "dz": v[0] = x; break;
                    case "end": case "outer": v[1] = x; break;
                    case "linearity": case "lin": v[2] = x; break;
                    case "start": case "anti": v[3] = x; break;
                    case "max": v[4] = x; break;
                }
            }
        }

        // The curve (input_layer.c's arithmetic, for the picture) and, for a wheel read now, where its axis is on it.
        void ProfDrawCurve(ProfCurveRow r, Graphics g, int w, int h)
        {
            g.Clear(Look.Panel);
            g.SmoothingMode = SmoothingMode.AntiAlias;
            double dz = (double)r.N[0].Value, end = (double)r.N[1].Value, lin = (double)r.N[2].Value, st = (double)r.N[3].Value, mx = (double)r.N[4].Value;
            var pts = new PointF[41];
            for (int i = 0; i <= 40; i++)
            {
                double x = i / 40.0, yv = ProfCurveAt(r.Kind, x, dz, end, lin, st, mx);
                pts[i] = new PointF((float)(2 + x * (w - 5)), (float)(h - 3 - yv * (h - 6)));
            }
            using (var pen = new Pen(r.On.Checked ? Look.Blue : Look.Dim, 1.5f)) g.DrawLines(pen, pts);
            double live = ProfLiveInput(r);
            if (live >= 0)
            {
                double yv = ProfCurveAt(r.Kind, live, dz, end, lin, st, mx);
                float px = (float)(2 + live * (w - 5)), py = (float)(h - 3 - yv * (h - 6));
                using (var br = new SolidBrush(Look.Text)) g.FillEllipse(br, px - 3, py - 3, 6, 6);
            }
        }

        static double ProfCurveAt(string kind, double a, double dz, double end, double lin, double st, double mx)
        {
            dz /= 100; st /= 100; mx /= 100;
            double full = (100 - end) / 100;
            if (kind == "pedal")
            {
                if (dz > 0) a = (a - dz) / (1 - dz);
                if (full > 0 && full < 1) a /= full;
                a = Math.Max(0, Math.Min(1, a));
                if (lin != 1 && a > 0) a = Math.Pow(a, lin);
                return a * mx;
            }
            if (st > 0 && dz <= 0) { if (a <= 0.01) a = 0; else if (a < 1) a = st + (1 - st) * (a - 0.01) / 0.99; }
            else if (dz > 0) a = a <= dz ? 0 : (a - dz) / (1 - dz);
            if (kind == "stick")
            {
                if (lin != 1 && a > 0 && a < 1) a = Math.Pow(a, lin);
                if (full > 0 && full < 1) a /= full;
                return Math.Min(1, a) * mx;
            }
            if (full > 0 && full < 1) a /= full;
            a = Math.Min(1, a);
            if (lin != 1 && a > 0) a = Math.Pow(a, lin);
            return a * mx;
        }

        // A wheel's axis now, 0..1 along its curve, or -1 (not read, or an axis winmm doesn't name the same way).
        double ProfLiveInput(ProfCurveRow r)
        {
            if (!profPosOk || !profRestOk || !profWheel) return -1;
            string cur;
            profAxis.TryGetValue(r.Name, out cur);
            string[] w = (cur ?? "").Split(new[] { ' ' }, StringSplitOptions.RemoveEmptyEntries);
            string a = w.Length > 0 ? w[0] : (r.Name == "steer" ? "x" : "");
            long v, rest;
            if (!ProfAxisValue(profPos, a, out v) || !ProfAxisValue(profRest, a, out rest)) return -1;
            if (r.Kind == "steer") return Math.Min(1.0, Math.Abs((v - 32767.5) / 32767.5));
            bool high = rest >= 6554;   // released where it rested at first, as wheel_host_win.c pedal() decides
            if (w.Length > 1) high = !high;
            double f = high ? (65535 - v) / 65535.0 : v / 65535.0;
            return Math.Max(0, Math.Min(1, f));
        }

        static bool ProfAxisValue(JoyInfoEx p, string a, out long v)
        {
            v = 0;
            switch (a)
            {
                case "x": v = p.dwXpos; return true;
                case "y": v = p.dwYpos; return true;
                case "z": v = p.dwZpos; return true;
                case "rz": v = p.dwRpos; return true;   // winmm's R is a wheel's RZ (a guess for other devices)
            }
            return false;
        }

        // The winmm device read for this page: the one chosen, or for "every wheel / controller" the first connected.
        int ProfReadJoy()
        {
            var d = profDevBox.SelectedItem as ProfDev;
            if (d == null) return -1;
            if (d.Joy >= 0) return d.Joy;
            if (!d.Any) return -1;
            foreach (var e in profDevs) if (!e.Any && e.Joy >= 0 && e.Wheel == d.Wheel) return e.Joy;
            return -1;
        }

        static int ProfPct(uint v) { return (int)Math.Round(Math.Min(65535u, v) * 100.0 / 65535.0); }

        // 20 times a second, only while the Controls page is in front: the device's buttons and axes.
        void ProfTick()
        {
            if (profDevBox == null || profDevBox.IsDisposed || profLive == null) return;
            if (page != "nav.controls")
            {
                if (profWait != null) { profWait = null; ProfShowBtns(); }
                return;
            }
            if (!profScanned) { profScanned = true; ProfFindDevices(true); return; }
            int joy = ProfReadJoy();
            if (joy < 0) { profPosOk = false; return; }
            var pos = new JoyInfoEx { dwSize = Marshal.SizeOf(typeof(JoyInfoEx)), dwFlags = 0xFF };
            bool ok;
            try { ok = joyGetPosEx(joy, ref pos) == 0; } catch { ok = false; }
            if (!ok)
            {
                if (profPosOk) { profPosOk = false; profLive.Text = T.Get("prof.live.none"); }
                return;
            }
            if (!profRestOk) { profRest = pos; profRestOk = true; }
            profPos = pos; profPosOk = true;
            var held = new List<string>();
            for (int k = 0; k < 32; k++) if ((pos.dwButtons & (1u << k)) != 0) held.Add((k + 1).ToString());
            string axes = string.Format("X {0}%  Y {1}%  Z {2}%  RZ {3}%  U {4}%  V {5}%",ProfPct(pos.dwXpos), ProfPct(pos.dwYpos), ProfPct(pos.dwZpos),
                                        ProfPct(pos.dwRpos), ProfPct(pos.dwUpos), ProfPct(pos.dwVpos));
            string t = string.Format(T.Get("prof.live"), held.Count > 0 ? string.Join(" ", held.ToArray()) : "-", axes);
            if (profLive.Text != t) profLive.Text = t;
            if (profWait != null)
            {
                uint fresh = pos.dwButtons & ~profWaitHeld;
                profWaitHeld &= pos.dwButtons;   // one let go of may be pressed again
                if (fresh != 0)
                {
                    int k = 0;
                    while ((fresh & (1u << k)) == 0) k++;
                    profBtn[profWait] = (k + 1).ToString();
                    profWait = null;
                    ProfShowBtns();
                    ProfChanged();
                }
            }
            if (profWheel) foreach (var r in profCurveRows) r.Draw.Invalidate();
        }

        void ProfChanged() { if (profState != null) profState.Text = T.Get("prof.state.changed"); }
        void ProfSay(string s) { if (profState != null) profState.Text = s; }

        static string ProfNum(decimal v) { return v.ToString("0.##", CultureInfo.InvariantCulture); }

        string ProfNewName(ProfDev d)
        {
            string stem = (profWheel ? "wheel" : "pad") + (d.Any ? "" : "-" + d.Vid.ToString("x4") + "-" + d.Pid.ToString("x4"));
            string f = stem + ".txt";
            for (int i = 2; File.Exists(Path.Combine(ProfDir(), f)) && i < 100; i++) f = stem + "-" + i + ".txt";
            return f;
        }

        // The rows as a profile, in the words input_layer.c reads; lines this page doesn't show go back as they were.
        void ProfSave()
        {
            var d = profDevBox.SelectedItem as ProfDev;
            if (d == null) return;
            var sb = new StringBuilder();
            sb.Append("# GT5 Recomp: a profile made on the launcher's Controls page. The game reads it when it starts.\n");
            sb.Append("device = ").Append(profWheel ? "wheel" : "pad");
            if (!d.Any) sb.Append(' ').Append(d.Vid.ToString("x4")).Append(':').Append(d.Pid.ToString("x4"));
            sb.Append('\n');
            string nm = Regex.Replace(profName.Text, @"[\r\n#]", " ").Trim();
            if (nm != "") sb.Append("name = ").Append(nm).Append('\n');
            if (profWheel)
                foreach (var ax in new[] { "steer", "throttle", "brake", "clutch" })
                {
                    string v;
                    if (profAxis.TryGetValue(ax, out v) && v != "") sb.Append(ax).Append(" = ").Append(v).Append('\n');
                }
            var order = new List<string>(profWheel ? ProfWheelBtns : ProfPadBtns);
            foreach (var kv in profBtn) if (!order.Contains(kv.Key)) order.Add(kv.Key);   // names this page has no row for: kept
            foreach (var k in order)
            {
                string v;
                if (profBtn.TryGetValue(k, out v) && v != "") sb.Append("button ").Append(k).Append(" = ").Append(v).Append('\n');
            }
            foreach (var r in profCurveRows)
            {
                if (!r.On.Checked) continue;
                sb.Append("curve ").Append(r.Name).Append(" = deadzone ").Append(ProfNum(r.N[0].Value)).Append(" end ").Append(ProfNum(r.N[1].Value))
                  .Append(" linearity ").Append(ProfNum(r.N[2].Value));
                if (r.Kind != "pedal") sb.Append(" start ").Append(ProfNum(r.N[3].Value));
                sb.Append(" max ").Append(ProfNum(r.N[4].Value)).Append('\n');
            }
            if (profWheel && profReopen) sb.Append("watch = reopen\n");
            foreach (var l in profKeep) sb.Append(l).Append('\n');
            string file = d.File != "" ? d.File : ProfNewName(d);
            try
            {
                Directory.CreateDirectory(ProfDir());
                File.WriteAllText(Path.Combine(ProfDir(), file), sb.ToString(), new UTF8Encoding(false));
                d.File = file;
                ProfSay(string.Format(T.Get("prof.state.saved"), Path.Combine("GT5", "controls", file)));
            }
            catch (Exception e) { ProfSay(string.Format(T.Get("prof.state.fail"), e.Message)); }
        }

        void ProfRemove()
        {
            var d = profDevBox.SelectedItem as ProfDev;
            if (d == null) return;
            if (d.File == "") { ProfSay(ProfStateText(d)); return; }
            if (MessageBox.Show(this, string.Format(T.Get("prof.remove.ask"), d.File), T.Get("prof.remove"), MessageBoxButtons.YesNo, MessageBoxIcon.Question) != DialogResult.Yes)
                return;
            try { File.Delete(Path.Combine(ProfDir(), d.File)); }
            catch (Exception e) { ProfSay(string.Format(T.Get("prof.state.fail"), e.Message)); return; }
            ProfOpen(d);
            string now = ProfStateText(d);
            ProfSay(now == T.Get("prof.state.none") ? T.Get("prof.state.removed") : now);
        }

        Panel BuildGamePage()
        {
            var p = NewPage(); int y = 0;
            y = AddHeading(p, T.Get("nav.game"), y);
            // In the game's order (its Game page): the cockpit view, the language, the opening movie.
            // Camera: the cockpit view and the outside views (GT5\src\gt5_cockpit.cpp): "" = the game's own camera.
            p.Controls.Add(new Label { Text = T.Get("camera"), Font = Look.F(11f, FontStyle.Bold), ForeColor = Look.Text, AutoSize = true, Location = new Point(0, y + 2) });
            y += 34;
            y = AddCameraPresets(p, y);
            y = AddCombo(p, "cfov", "cfov.help", "PS3_COCKPIT_FOV", CockpitChoices(new[] { -10, -5, 5, 10, 15, 20, 25, 30, 40 }, "cfov.wider", "cfov.narrower"), y);
            y = AddCombo(p, "ofov", "ofov.help", "PS3_OUTSIDE_FOV", CockpitChoices(new[] { -10, -5, 5, 10, 15, 20, 25, 30, 40 }, "cfov.wider", "cfov.narrower"), y);
            // [chasecam] #65: the chase view's distance and height, percent of each car's own (gt5_cockpit.cpp).
            y = AddCombo(p, "chdist", "chdist.help", "PS3_CHASE_DIST", ChasePct(), y);
            y = AddCombo(p, "chhigh", "chhigh.help", "PS3_CHASE_HEIGHT", ChasePct(), y);
            y = AddCheck(p, "orbit", "orbit.help", "GT5_ORBIT_CAM", "1", y + 4);   // [orbit] gt5_cockpit.cpp
            y = AddCombo(p, "cseat", "cseat.help", "PS3_COCKPIT_SEAT", CockpitChoices(new[] { -30, -20, -10, -5, 5, 10, 20, 30 }, "cseat.fwd", "cseat.back"), y + 4);
            y = AddCombo(p, "cheight", null, "PS3_COCKPIT_HEIGHT", CockpitChoices(new[] { -10, -5, 5, 10 }, "cheight.up", "cheight.down"), y);
            // The driver's head movement (percent kept, "" = all of the game's) and a level horizon (gt5_cockpit.cpp).
            y = AddCombo(p, "chead", "chead.help", "PS3_COCKPIT_HEAD", new[] { new Choice("", T.Get("cockpit.game")), new Choice("75", "75 %"),
                new Choice("50", "50 %"), new Choice("25", "25 %"), new Choice("0", T.Get("chead.none")) }, y);
            y = AddCheck(p, "clevel", "clevel.help", "PS3_COCKPIT_LEVEL", "1", y + 4);
            // Look into turns: degrees the cockpit view turns toward the steering at full lock ("" = off).
            y = AddCombo(p, "clook", "clook.help", "PS3_COCKPIT_LOOK", new[] { new Choice("", T.Get("clook.off")), new Choice("10", "10°"),
                new Choice("20", "20°"), new Choice("30", "30°"), new Choice("45", "45°"), new Choice("60", "60°") }, y + 4);
            // Head tracking (GT5\src\gt5_headtrack.cpp): OpenTrack's UDP output moves the cockpit view ("" = off).
            y = AddCombo(p, "htrack", "htrack.help", "PS3_HEADTRACK", new[] { new Choice("", T.Get("htrack.off")), new Choice("1", T.Get("htrack.pc")),
                new Choice("2", T.Get("htrack.net")) }, y + 4);
            y = AddNumber(p, "htport", null, "PS3_HEADTRACK_PORT", 1024m, 65535m, 1m, 4242m, 0, "", y);
            y = AddCombo(p, "lang", "lang.help", "PS3_LANG", LangChoices(), y + 8);
            y = AddCheck(p, "intro", "intro.help", "PS3_SKIP_INTRO", "1", y + 4);
            // The player's name (PS3_USER_NAME, ps3recomp libs\system\cellUserInfo.c): "" = the game's "User".
            y = AddText(p, "uname", "uname.help", "PS3_USER_NAME", 16, y + 4);
            // The game on the player's Discord profile (GT5\src\gt5_discord.cpp): the id of an application of their own.
            y = AddText(p, "discord", "discord.help", "GT5_DISCORD_APP", 22, y, null, true);
            // In a race (GT5\src\gt5_telemetry.cpp): the two displays the in-game menu draws from the car's data, and that
            // data for other programs over UDP ("" = off; the address "" = this PC and the format's usual port).
            y = AddHeading(p, T.Get("inrace"), y + 10);
            y = AddCheck(p, "hinputs", "hinputs.help", "GT5_HUD_INPUTS", "1", y);
            y = AddCheck(p, "hdelta", "hdelta.help", "GT5_HUD_DELTA", "1", y);
            // [radar] The cars around yours from above (gt5_telemetry.cpp reads where they are; gt5_menu_ui.cpp draws it).
            y = AddCombo(p, "hradar", "hradar.help", "GT5_HUD_RADAR", new[] { new Choice("", T.Get("hradar.off")), new Choice("1", T.Get("hradar.on")),
                new Choice("near", T.Get("hradar.near")) }, y + 4);
            y = AddCombo(p, "hradarl", "hradarl.help", "GT5_HUD_RADAR_STYLE", new[] { new Choice("", T.Get("hradarl.std")), new Choice("cross", T.Get("hradarl.cross")),
                new Choice("minimal", T.Get("hradarl.min")) }, y);
            y = AddCombo(p, "hradarr", "hradarr.help", "GT5_HUD_RADAR_RANGE", new[] { new Choice("20", "20 m"), new Choice("", "30 m"),
                new Choice("50", "50 m"), new Choice("80", "80 m") }, y);
            y = AddCombo(p, "hradarp", "hradarp.help", "GT5_HUD_RADAR_POS", new[] { new Choice("", T.Get("hradarp.left")), new Choice("right", T.Get("hradarp.right")),
                new Choice("bottom", T.Get("hradarp.bottom")), new Choice("top", T.Get("hradarp.top")), new Choice("custom", T.Get("hradarp.custom")) }, y);
            y = AddNumber(p, "hradarx", "hradarx.help", "GT5_HUD_RADAR_X", 0m, 100m, 1m, 50m, 0, "%", y);
            y = AddNumber(p, "hradary", "hradary.help", "GT5_HUD_RADAR_Y", 0m, 100m, 1m, 50m, 0, "%", y);
            y = AddCombo(p, "hradars", null, "GT5_HUD_RADAR_SIZE", new[] { new Choice("75", T.Get("hradars.small")), new Choice("", T.Get("hradars.normal")),
                new Choice("140", T.Get("hradars.large")) }, y);
            y = AddCombo(p, "tele", "tele.help", "GT5_TELEMETRY", new[] { new Choice("", T.Get("tele.off")), new Choice("dirt", T.Get("tele.dirt")),
                new Choice("outgauge", T.Get("tele.og")) }, y + 4);
            y = AddText(p, "teleaddr", "teleaddr.help", "GT5_TELEMETRY_ADDR", 40, y);
            // Sound, as on the game's Sound page (cellAudio.c): the volume of what reaches the speakers, 0-100 % in steps
            // of 5 (100 = nothing written), and quiet while another window is in front.
            y = AddHeading(p, T.Get("sound"), y + 10);
            y = AddNumber(p, "volume", null, "GT5_VOLUME", 0m, 100m, 5m, 100m, 0, "%", y);
            y = AddCheck(p, "bgmute", null, "GT5_MUTE_BACKGROUND", "1", y);
            // Speakers: how many channels the game is told the output has and the PC gets (cellAudio.c, cellAvconfExt.c);
            // "" = stereo as always. Read as the game starts.
            y = AddCombo(p, "speakers", "speakers.help", "PS3_AUDIO_CHANNELS", new[] { new Choice("", T.Get("speakers.stereo")),
                new Choice("6", "5.1"), new Choice("8", "7.1") }, y + 4);
            // Your own music (ps3recomp libs/codec/music_host.c, libs/misc/cellMusicDecode2_hle.c): where the game asks
            // the PS3 for music from its library it gets a folder of files ("" = off; the folder "" = GT5/music).
            // Photo Mode's export (libs/misc/cellPhotoExport_hle.c) saves a file ("" = GT5/photos).
            y = AddCheck(p, "mymusic", "mymusic.help", "GT5_MUSIC", "1", y + 4);
            y = AddText(p, "musicdir", "musicdir.help", "GT5_MUSIC_DIR", 240, y);
            y = AddCheck(p, "mshuffle", null, "GT5_MUSIC_SHUFFLE", "1", y);
            var mo = PageButton(p, T.Get("musicopen"), 250, y, 240);
            mo.Click += delegate
            {
                string d = S.Get("GT5_MUSIC_DIR").Trim();
                if (d == "") d = "music";
                try { if (!Path.IsPathRooted(d)) d = Path.Combine(P.Gt5, d); Directory.CreateDirectory(d); OpenFolder(d); } catch { }
            };
            y += 46;
            // A folder per situation (GT5/src/gt5_music.cpp tells music_host.c which of the game's music starts; the race
            // finish reads the car's lap record). "" = the music folder (before/after a race: the menu one; finish: none).
            y = AddText(p, "musicmenu", "musicsit.help", "GT5_MUSIC_MENU_DIR", 240, y);
            y = AddText(p, "musicrace", "musicsit.help", "GT5_MUSIC_RACE_DIR", 240, y);
            y = AddText(p, "musicslide", "musicsit.help", "GT5_MUSIC_SLIDESHOW_DIR", 240, y);
            y = AddText(p, "musicpre", "musicquick.help", "GT5_MUSIC_PRERACE_DIR", 240, y);
            y = AddText(p, "musicpost", "musicquick.help", "GT5_MUSIC_POSTRACE_DIR", 240, y);
            y = AddText(p, "musicfinish", "musicfinish.help", "GT5_MUSIC_FINISH_DIR", 240, y);
            y = AddCheck(p, "musicfinishline", "musicfinishline.help", "GT5_MUSIC_FINISH_AT", "line", y);
            // [shops] GT Mode shops and the car reward screen (gt5_music.cpp kShops): a folder of your own music and a
            // switch that keeps the menu music playing there. "" = the game's own music, as before.
            y = AddText(p, "musicdealer", "musicshop.help", "GT5_MUSIC_DEALER_DIR", 240, y);
            y = AddCheck(p, "musicdealerkeep", "musickeep.help", "GT5_MUSIC_DEALER_KEEP", "1", y);
            y = AddText(p, "musicused", "musicshop.help", "GT5_MUSIC_USEDCAR_DIR", 240, y);
            y = AddCheck(p, "musicusedkeep", "musickeep.help", "GT5_MUSIC_USEDCAR_KEEP", "1", y);
            y = AddText(p, "musicgtauto", "musicshop.help", "GT5_MUSIC_GTAUTO_DIR", 240, y);
            y = AddCheck(p, "musicgtautokeep", "musickeep.help", "GT5_MUSIC_GTAUTO_KEEP", "1", y);
            y = AddText(p, "musictuning", "musicshop.help", "GT5_MUSIC_TUNING_DIR", 240, y);
            y = AddCheck(p, "musictuningkeep", "musickeep.help", "GT5_MUSIC_TUNING_KEEP", "1", y);
            y = AddText(p, "musicreward", "musicshop.help", "GT5_MUSIC_REWARD_DIR", 240, y);
            y = AddCheck(p, "musicrewardkeep", "musickeep.help", "GT5_MUSIC_REWARD_KEEP", "1", y);
            y = AddText(p, "photodir", "photodir.help", "GT5_PHOTO_DIR", 240, y);
            // Mods: the Mods page.
            y = AddHeading(p, T.Get("launcher"), y + 10);
            var uiLangs = new List<Choice> { new Choice("", T.Get("lang.system")), new Choice("en", "English"), new Choice("zh", "中文（简体）") };
            foreach (var l in T.More) if (T.Has(l[0])) uiLangs.Add(new Choice(l[0], l[1]));
            y = AddCombo(p, "ui", null, "GT5_LAUNCHER_LANG", uiLangs.ToArray(), y);
            y = AddCheck(p, "hide", null, "GT5_LAUNCHER_HIDE", "1", y);
            y = AddCheck(p, "autocheck", null, "GT5_LAUNCHER_AUTOCHECK", "1", y);
            return p;
        }

        // LAN play: this PC races others on one network, in the Master Mod's LAN Battle (Online Race on the game's top
        // menu). play.bat turns GT5_LAN, GT5_LAN_IP, GT5_LAN_PEERS and GT5_LAN_ID into the game's network settings
        // (PS3_NET_*, signed in as PS3_NP_ONLINE_ID: the name players see, the lanmode argument). The game tells players
        // apart by that id alone, so GT5_LAN_ID carries the address's last number. Only for the game at 2.11 with the Master
        // Mod needs 2.11 exactly, and the version can't change while a mod is installed, so the mod's list in the game's
        // update data (USRDIR\mod_installed.txt, the same list Help > GT5 Master Mod reads) says both.
        // GT5_LAN_PASSWORD (optional): play.bat hands it to the game as PS3_NET_PASSWORD, which encrypts what the game
        // sends and only hears PCs with the same one (the runtime's net_lan_crypt.h).
        static readonly string[] LanRows = { "GT5_LAN", "lan.name", "GT5_LAN_IP", "GT5_LAN_PEERS", "GT5_LAN_PASSWORD" };
        bool lanReady;
        Panel BuildLanPage()
        {
            var p = NewPage(); int y = 0;
            lanReady = MasterModInstalled();
            y = AddHeading(p, T.Get("nav.lan"), y);
            if (!lanReady) y = AddHelp(p, T.Get("lan.need"), y, 0) + 4;
            int c0 = p.Controls.Count;
            y = AddCheck(p, "lan.on", "lan.on.help", "GT5_LAN", "1", y);
            // Turned on: an address at once, so that play.bat started by itself has one too.
            for (int i = c0; i < p.Controls.Count; i++)
            {
                var box = p.Controls[i] as CheckBox;
                if (box != null) box.CheckedChanged += delegate { if (comboQuiet) return; PrepareLan(); SaveQuiet(); };
            }
            y = AddText(p, "uname", "lan.name.help", "PS3_USER_NAME", 16, y + 4, "lan.name");
            y = AddCombo(p, "lan.ip", "lan.ip.help", "GT5_LAN_IP", LanAddressChoices(), y);
            y = AddText(p, "lan.peers", "lan.peers.help", "GT5_LAN_PEERS", 160, y);
            y = AddText(p, "lan.pw", "lan.pw.help", "GT5_LAN_PASSWORD", 32, y, null, true);
            y = AddHelp(p, T.Get("lan.fw"), y + 6, 0);
            // Online parties, opt-in while it is new: ticked, the pages are made again with its page in the list.
            int c1 = p.Controls.Count;
            AddCheck(p, "party.show", "party.show.help", "GT5_PARTIES", "1", y + 8);
            for (int i = c1; i < p.Controls.Count; i++)
            {
                var box = p.Controls[i] as CheckBox;
                if (box != null) box.CheckedChanged += delegate { if (comboQuiet) return; BeginInvoke((MethodInvoker)delegate { Build(); ShowPage("nav.lan"); }); };
            }
            return p;
        }

        bool MasterModInstalled()
        {
            try
            {
                string games = Path.Combine(P.Gt5, "hdd0", "game");
                if (!Directory.Exists(games)) return false;
                foreach (string g in Directory.GetDirectories(games))
                {
                    string f = Path.Combine(g, "USRDIR", "mod_installed.txt");
                    if (!File.Exists(f)) continue;
                    foreach (string l in File.ReadAllLines(f))
                        if (l.StartsWith("mod:") && l.IndexOf("Master_Mod_", StringComparison.OrdinalIgnoreCase) >= 0) return true;
                }
            }
            catch { }
            return false;
        }

        // This PC's networks: every adapter that is up, with its IPv4 addresses (not loopback, not the 169.254 ones
        // Windows gives itself when nothing answered). The screenshot pages show an example address instead of this PC's.
        Choice[] LanAddressChoices()
        {
            var list = new List<Choice>();
            if (Program.Screenshot) { list.Add(new Choice("192.0.2.10", "Ethernet  192.0.2.10")); return list.ToArray(); }
            try
            {
                foreach (var ni in System.Net.NetworkInformation.NetworkInterface.GetAllNetworkInterfaces())
                {
                    if (ni.OperationalStatus != System.Net.NetworkInformation.OperationalStatus.Up) continue;
                    if (ni.NetworkInterfaceType == System.Net.NetworkInformation.NetworkInterfaceType.Loopback) continue;
                    foreach (var ua in ni.GetIPProperties().UnicastAddresses)
                    {
                        var a = ua.Address;
                        if (a.AddressFamily != System.Net.Sockets.AddressFamily.InterNetwork) continue;
                        byte[] b = a.GetAddressBytes();
                        if (b[0] == 127 || (b[0] == 169 && b[1] == 254)) continue;
                        list.Add(new Choice(a.ToString(), ni.Name + "  " + a));
                    }
                }
            }
            catch { }
            if (list.Count == 0) list.Add(new Choice("", T.Get("lan.ip.none")));
            return list.ToArray();
        }

        // Before Play with LAN play on: an address when none is chosen yet (the first network), and the player's id on the
        // network (GT5_LAN_ID, play.bat's PS3_NP_ONLINE_ID): the name in the letters an id may have, made different for
        // each PC by the address's last number. Changes are saved by Play.
        void PrepareLan()
        {
            if (S.Get("GT5_LAN") != "1") return;
            // The Master Mod removed (or the game at another version) since LAN play was turned on: off, as the page shows it.
            if (!MasterModInstalled()) { S.Set("GT5_LAN", ""); return; }
            // No address yet, or the one chosen is gone (the router gave this PC another): the only network there is.
            string ip = S.Get("GT5_LAN_IP");
            var nets = new List<string>();
            foreach (var c in LanAddressChoices()) if (c.Value != "") nets.Add(c.Value);
            if (!nets.Contains(ip) && (ip == "" || nets.Count == 1) && nets.Count > 0) { ip = nets[0]; S.Set("GT5_LAN_IP", ip); }
            if (ip == "") return;
            string last = ip.Substring(ip.LastIndexOf('.') + 1);
            int n;
            if (last.Length > 3 || !int.TryParse(last, out n)) last = "0";
            S.Set("GT5_LAN_ID", LanId(S.Get("PS3_USER_NAME"), last));
        }

        // The id on the network: the player name in the letters an id may have, then "-" and a number that differs per
        // PC (the address's last number on a LAN, the player number in an online party), 16 characters at most.
        static string LanId(string userName, string num)
        {
            var sb = new StringBuilder();
            foreach (char ch in userName ?? "")
                if ((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == '-' || ch == '_') sb.Append(ch);
            string name = sb.ToString();
            if (name.Length == 0 || !char.IsLetter(name[0])) name = "Player" + name;
            if (name.Length > 16 - 1 - num.Length) name = name.Substring(0, 16 - 1 - num.Length);
            return name + "-" + num;
        }

        // ---- Online parties (BuildPartyPage) -------------------------------------------------------------------------
        // Parties from the lobby (a free Cloudflare worker; lobby\PLAN.md in the dev tree): GT5Link.exe joins one and
        // carries the game's LAN play between the members' PCs, peer to peer. The game plays as 127.77.0.<player> through
        // .gt5\party\play-party.bat: play.bat with the party's LAN values after its settings.bat line (settings.bat sets the
        // launcher's own LAN values, so the environment can't carry them). GT5Link runs hidden on its own: the launcher can
        // close and open again, and finds it by link.run (process id and start time). Leave = its quit file.
        const string LobbyDefault = "https://gt5-lobby.lack-age-im.workers.dev";
        string LobbyUrl { get { string u = Environment.GetEnvironmentVariable("GT5_LOBBY_URL"); return string.IsNullOrEmpty(u) ? LobbyDefault : u.TrimEnd('/'); } }
        string PartyDir { get { return Path.Combine(P.Root ?? P.Gt5, ".gt5", "party"); } }
        string PartyFile(string name) { return Path.Combine(PartyDir, name); }
        // Next to the launcher: build-launcher.ps1 puts both in the install folder (a bare GT5 folder has them inside it).
        string LinkExe { get { return Path.Combine(AppDomain.CurrentDomain.BaseDirectory, "GT5Link.exe"); } }

        Panel partyBrowse, partyIn;
        ListBox partyList, partyMembers;
        Label partyListNote, partyErr, partyTitle, partyInfo, partyAdvice;
        TextBox partyCode, partyJoinPw, partyNameBox, partyPwBox, partyNoteBox;
        NumericUpDown partySlots;
        ToolTip partyTips;
        System.Windows.Forms.Timer partyTimer;
        readonly List<Dictionary<string, object>> partyRows = new List<Dictionary<string, object>>();
        Dictionary<string, object> partyStatus;
        Process partyLink;
        string partyError = "", partyListText = "", partySel = "", partyShown = "", myGame = "", myRegion = "";
        DateTime partyListAt = DateTime.MinValue;
        bool partyFetching, partyLeaving, partyQuiet, partyHosting, partyCanKick;
        int partyResumes, partyKickSeen = -1;
        CheckBox partyShowName;
        RadioButton partyPublic, partyPrivate;
        Label partyTotals;
        // Since when each member has been "connecting": past 45 s it shows as can't be reached (an older link never says so).
        readonly Dictionary<int, DateTime> partyWaitSince = new Dictionary<int, DateTime>();

        static string PStr(Dictionary<string, object> d, string k) { object o; return d != null && d.TryGetValue(k, out o) && o != null ? Convert.ToString(o, CultureInfo.InvariantCulture) : ""; }
        static int PNum(Dictionary<string, object> d, string k, int dflt)
        {
            object o;
            if (d == null || !d.TryGetValue(k, out o) || o == null) return dflt;
            try { return Convert.ToInt32(o, CultureInfo.InvariantCulture); } catch { return dflt; }
        }
        static bool PBool(Dictionary<string, object> d, string k) { object o; return d != null && d.TryGetValue(k, out o) && o is bool && (bool)o; }

        Panel BuildPartyPage()
        {
            var p = NewPage(); int y = 0;
            partyTips = new ToolTip { AutoPopDelay = 15000, InitialDelay = 400, ReshowDelay = 100 };
            var help = new FlatButton("?  " + T.Get("party.help"), Look.Panel, Look.NavHot) { Size = new Size(110, 30), Location = new Point(590, 0) };
            help.Click += delegate { PartyHelp(); };
            p.Controls.Add(help);
            y = AddHeading(p, T.Get("nav.party"), y);
            y = AddHelp(p, T.Get("party.intro"), y, 0);
            if (!lanReady) y = AddHelp(p, T.Get("lan.need"), y, 0) + 4;
            myGame = PartyGame(out myRegion);
            // Two views in one place: the list (Join, Open a party), and the party this PC is in.
            partyBrowse = new Panel { Location = new Point(0, y), Size = new Size(720, 630), BackColor = Look.Bg, Enabled = lanReady };
            partyIn = new Panel { Location = new Point(0, y), Size = new Size(720, 560), BackColor = Look.Bg, Visible = false };
            p.Controls.Add(partyBrowse); p.Controls.Add(partyIn);
            BuildPartyBrowse(partyBrowse);
            BuildPartyIn(partyIn);
            partyShown = "";
            if (Program.Screenshot) partyListText = T.Get("party.none");
            else
            {
                if (partyTimer == null)
                {
                    partyTimer = new System.Windows.Forms.Timer { Interval = 1000 };
                    partyTimer.Tick += delegate { PartyTick(); };
                    partyTimer.Start();
                }
                PartyAttach();
            }
            PartyShowList();
            PartyShow();
            return p;
        }

        TextBox PartyBox(Panel b, int x, int y, int w, int max)
        {
            var t = new TextBox { MaxLength = max, BackColor = Look.Panel, ForeColor = Look.Text, BorderStyle = BorderStyle.FixedSingle, Location = new Point(x, y), Width = w };
            b.Controls.Add(t);
            return t;
        }
        void PartyLabel(Panel b, string key, int x, int y) { b.Controls.Add(new Label { Text = T.Get(key), ForeColor = Look.Text, AutoSize = true, Location = new Point(x, y + 4) }); }

        void BuildPartyBrowse(Panel b)
        {
            int y = 0;
            b.Controls.Add(new Label { Text = T.Get("party.list"), Font = Look.F(11f, FontStyle.Bold), ForeColor = Look.Text, AutoSize = true, Location = new Point(0, y + 4) });
            var refresh = new FlatButton(T.Get("party.refresh"), Look.Panel, Look.NavHot) { Size = new Size(110, 30), Location = new Point(590, y) };
            refresh.Click += delegate { partyListAt = DateTime.MinValue; PartyFetch(); };
            b.Controls.Add(refresh);
            partyTotals = new Label { ForeColor = Look.Dim, AutoSize = false, Size = new Size(300, 22), Location = new Point(280, y + 5), TextAlign = ContentAlignment.MiddleRight };
            b.Controls.Add(partyTotals);
            y += 38;
            // Kept up to date while the page is in view (PartyTick, every 5 s): public parties only, private ones never show.
            partyList = new ListBox { Location = new Point(0, y), Size = new Size(700, 266), BackColor = Look.Panel, ForeColor = Look.Text, BorderStyle = BorderStyle.None,
                                      DrawMode = DrawMode.OwnerDrawFixed, ItemHeight = 66, IntegralHeight = false };
            partyList.DrawItem += DrawPartyRow;
            partyList.MouseClick += (s, ev) =>
            {   // the Join button drawn on a row
                int i = partyList.IndexFromPoint(ev.Location);
                if (i < 0 || i >= partyRows.Count || !PartyCanJoin(partyRows[i]) || !PartyJoinRect(partyList.GetItemRectangle(i)).Contains(ev.Location)) return;
                partySel = PStr(partyRows[i], "code"); partyCode.Text = partySel;
                if (PBool(partyRows[i], "locked") && partyJoinPw.Text.Trim() == "") { partyErr.Text = T.Get("party.needpw"); partyJoinPw.Focus(); return; }
                PartyJoin();
            };
            partyList.SelectedIndexChanged += delegate
            {
                if (partyQuiet) return;
                int i = partyList.SelectedIndex;
                if (i < 0 || i >= partyRows.Count) return;
                partySel = PStr(partyRows[i], "code");
                partyCode.Text = partySel;
            };
            partyList.DoubleClick += delegate { PartyJoin(); };
            // The note ("no open parties", "can't be reached") sits inside the list, over its empty space.
            partyListNote = new Label { ForeColor = Look.Dim, AutoSize = false, Size = new Size(660, 40), Location = new Point(12, 16), BackColor = Look.Panel, Text = T.Get("party.loading") };
            partyList.Controls.Add(partyListNote);
            b.Controls.Add(partyList);
            y += 278;
            PartyLabel(b, "party.code", 0, y);
            partyCode = PartyBox(b, 90, y, 100, 6);
            partyCode.CharacterCasing = CharacterCasing.Upper;
            PartyLabel(b, "party.pw", 210, y);
            partyJoinPw = PartyBox(b, 300, y, 170, 32);
            var join = new FlatButton(T.Get("party.join"), Look.Accent, Look.AccentHot) { Size = new Size(110, 30), Location = new Point(590, y - 3), Font = Look.F(10f, FontStyle.Bold) };
            join.Click += delegate { PartyJoin(); };
            b.Controls.Add(join);
            y += 38;
            // For joining and for opening a party; kept in settings.bat. Unticked: "Hidden driver" in public lists (--hide-name).
            partyShowName = new CheckBox { Text = T.Get("party.showname"), AutoSize = true, Location = new Point(0, y), ForeColor = Look.Text, Checked = S.Get("GT5_PARTY_HIDE_NAME") != "1" };
            partyShowName.CheckedChanged += delegate { S.Set("GT5_PARTY_HIDE_NAME", partyShowName.Checked ? "" : "1"); SaveQuiet(); };
            b.Controls.Add(partyShowName);
            y += 40;
            b.Controls.Add(new Label { Text = T.Get("party.open"), Font = Look.F(11f, FontStyle.Bold), ForeColor = Look.Text, AutoSize = true, Location = new Point(0, y) });
            y += 32;
            PartyLabel(b, "party.name", 0, y);
            partyNameBox = PartyBox(b, 90, y, 380, 40);
            PartyLabel(b, "party.slots", 490, y);
            partySlots = new NumericUpDown { Minimum = 2, Maximum = 16, Value = 8, Location = new Point(590, y), Width = 110, BackColor = Look.Panel, ForeColor = Look.Text, BorderStyle = BorderStyle.FixedSingle };
            b.Controls.Add(partySlots);
            y += 38;
            PartyLabel(b, "party.pw", 0, y);
            partyPwBox = PartyBox(b, 90, y, 170, 32);
            PartyLabel(b, "party.note", 280, y);
            partyNoteBox = PartyBox(b, 350, y, 350, 80);
            y += 38;
            PartyLabel(b, "party.vis", 0, y);
            partyPublic = new RadioButton { Text = T.Get("party.public"), AutoSize = true, Location = new Point(180, y + 2), ForeColor = Look.Text, Checked = true };
            partyPrivate = new RadioButton { Text = T.Get("party.private"), AutoSize = true, Location = new Point(410, y + 2), ForeColor = Look.Text };
            b.Controls.Add(partyPublic); b.Controls.Add(partyPrivate);
            y += 38;
            var open = new FlatButton(T.Get("party.openbtn"), Look.Accent, Look.AccentHot) { Size = new Size(160, 34), Location = new Point(0, y), Font = Look.F(10f, FontStyle.Bold) };
            open.Click += delegate { PartyOpen(); };
            b.Controls.Add(open);
            partyErr = new Label { ForeColor = Look.Text, AutoSize = false, Size = new Size(520, 40), Location = new Point(180, y - 3), TextAlign = ContentAlignment.MiddleLeft };
            b.Controls.Add(partyErr);
            y += 46;
            AddHelp(b, T.Get("party.fw"), y, 0);
            partyTips.SetToolTip(partyList, T.Get("party.tip.list"));
            partyTips.SetToolTip(partyCode, T.Get("party.tip.code"));
            partyTips.SetToolTip(partyJoinPw, T.Get("party.tip.pw"));
            partyTips.SetToolTip(partySlots, T.Get("party.tip.slots"));
            partyTips.SetToolTip(partyNoteBox, T.Get("party.tip.note"));
            partyTips.SetToolTip(open, T.Get("party.tip.open"));
            partyTips.SetToolTip(partyPublic, T.Get("party.tip.vis"));
            partyTips.SetToolTip(partyPrivate, T.Get("party.tip.vis"));
            partyTips.SetToolTip(partyShowName, T.Get("party.tip.showname"));
        }

        // Help on the Online parties page: how hosting, joining and ping work, what to do when stuck, and the way to ask.
        Form PartyHelpForm(Action<string> pick)
        {
            var f = new Form { Text = T.Get("party.tips.title"), ClientSize = new Size(660, 600), StartPosition = FormStartPosition.CenterParent,
                               FormBorderStyle = FormBorderStyle.FixedSingle, MaximizeBox = false, MinimizeBox = false, ShowInTaskbar = false,
                               BackColor = Look.Bg, ForeColor = Look.Text, Font = Look.F(10f, FontStyle.Regular) };
            try { f.Icon = Icon.ExtractAssociatedIcon(Application.ExecutablePath); } catch { }
            f.Controls.Add(new Label { Text = T.Get("party.tips.title"), Font = Look.F(14f, FontStyle.Bold), AutoSize = true, Location = new Point(24, 16) });
            f.Controls.Add(new Label { Text = T.Get("party.tips"), AutoSize = false, Location = new Point(24, 58), Size = new Size(612, 470), Font = Look.F(9.5f, FontStyle.Regular), UseMnemonic = false });
            var ask = new FlatButton(T.Get("party.ask"), Look.Blue, Color.FromArgb(90, 160, 240)) { Location = new Point(24, 544), Size = new Size(170, 36) };
            ask.Click += delegate { f.Close(); pick("https://discord.gg/xvhGcuD7Kk"); };
            var save = new FlatButton(T.Get("help.save"), Look.Panel, Look.NavHot) { Location = new Point(204, 544), Size = new Size(240, 36) };
            save.Click += delegate { f.Close(); pick("save"); };
            var close = new FlatButton(T.Get("party.close"), Look.Panel, Look.NavHot) { Location = new Point(536, 544), Size = new Size(100, 36) };
            close.Click += delegate { f.Close(); };
            f.Controls.Add(ask); f.Controls.Add(save); f.Controls.Add(close);
            return f;
        }
        void PartyHelp() { using (var f = PartyHelpForm(HelpAction)) f.ShowDialog(this); }

        void BuildPartyIn(Panel b)
        {
            int y = 0;
            partyTitle = new Label { Font = Look.F(12f, FontStyle.Bold), ForeColor = Look.Text, AutoSize = false, AutoEllipsis = true, Size = new Size(460, 30), Location = new Point(0, y) };
            b.Controls.Add(partyTitle);
            var invite = new FlatButton(T.Get("party.invite"), Look.Blue, Color.FromArgb(90, 160, 240)) { Size = new Size(120, 30), Location = new Point(470, y - 2) };
            invite.Click += delegate { PartyInvite(); };
            var leave = new FlatButton(T.Get("party.leave"), Look.Panel, Look.NavHot) { Size = new Size(100, 30), Location = new Point(600, y - 2) };
            leave.Click += delegate { PartyLeave(); };
            b.Controls.Add(invite); b.Controls.Add(leave);
            partyTips.SetToolTip(invite, T.Get("party.tip.invite"));
            partyTips.SetToolTip(leave, T.Get("party.tip.leave"));
            y += 36;
            partyInfo = new Label { ForeColor = Look.Dim, AutoSize = false, AutoEllipsis = true, Size = new Size(700, 22), Location = new Point(0, y) };
            b.Controls.Add(partyInfo);
            y += 28;
            partyMembers = new ListBox { Location = new Point(0, y), Size = new Size(700, 206), BackColor = Look.Panel, ForeColor = Look.Text, BorderStyle = BorderStyle.None,
                                         DrawMode = DrawMode.OwnerDrawFixed, ItemHeight = 34, IntegralHeight = false, SelectionMode = SelectionMode.None };
            partyMembers.DrawItem += DrawMemberRow;
            b.Controls.Add(partyMembers);
            partyTips.SetToolTip(partyMembers, T.Get("party.tip.members"));
            // The host's Kick: the button drawn on each other player's row, or a right-click on the row.
            partyMembers.MouseClick += (s, ev) =>
            {
                int i = partyMembers.IndexFromPoint(ev.Location);
                if (ev.Button != MouseButtons.Left || i < 0 || i >= partyMembers.Items.Count) return;
                var m = partyMembers.Items[i] as Dictionary<string, object>;
                if (MemberKickable(m) && MemberKickRect(partyMembers.GetItemRectangle(i)).Contains(ev.Location)) PartyKick(PNum(m, "slot", 0), true);
            };
            var menu = new ContextMenuStrip();
            var kickItem = new ToolStripMenuItem();
            kickItem.Click += delegate { if (kickItem.Tag is int) PartyKick((int)kickItem.Tag, true); };
            menu.Items.Add(kickItem);
            menu.Opening += (s, ev) =>
            {
                int i = partyMembers.IndexFromPoint(partyMembers.PointToClient(Cursor.Position));
                var m = i >= 0 && i < partyMembers.Items.Count ? partyMembers.Items[i] as Dictionary<string, object> : null;
                if (!MemberKickable(m)) { ev.Cancel = true; return; }
                kickItem.Text = string.Format(T.Get("party.kick.menu"), PStr(m, "name"));
                kickItem.Tag = PNum(m, "slot", 0);
            };
            partyMembers.ContextMenuStrip = menu;
            y += 216;
            partyAdvice = new Label { ForeColor = Look.Text, AutoSize = false, Size = new Size(700, 160), Location = new Point(0, y) };
            b.Controls.Add(partyAdvice);
            y += 166;
            AddHelp(b, T.Get("party.inplay"), y, 0);
        }

        static void DrawLock(Graphics g, int x, int y, Color c)
        {
            g.SmoothingMode = SmoothingMode.AntiAlias;
            using (var pen = new Pen(c, 1.6f)) g.DrawArc(pen, x + 2, y, 7, 9, 180, 180);
            using (var pen = new Pen(c, 1.6f)) { g.DrawLine(pen, x + 2, y + 4, x + 2, y + 6); g.DrawLine(pen, x + 9, y + 4, x + 9, y + 6); }
            using (var br = new SolidBrush(c)) g.FillRectangle(br, x, y + 6, 12, 8);
            g.SmoothingMode = SmoothingMode.Default;
        }

        void DrawPartyRow(object sender, DrawItemEventArgs e)
        {
            var g = e.Graphics; var r = e.Bounds;
            bool sel = (e.State & DrawItemState.Selected) != 0;
            using (var bg = new SolidBrush(sel ? Look.NavHot : Look.Panel)) g.FillRectangle(bg, r);
            using (var pen = new Pen(Look.Line)) g.DrawLine(pen, r.Left, r.Bottom - 1, r.Right, r.Bottom - 1);
            if (e.Index < 0 || e.Index >= partyRows.Count) return;
            var p = partyRows[e.Index];
            string game = PStr(p, "game");
            bool other = game != "" && myGame != "" && game != myGame;
            int players = PNum(p, "players", 0), slots = PNum(p, "slots", 0);
            bool full = slots > 0 && players >= slots;
            Color main = other || full ? Look.Dim : Look.Text;
            const TextFormatFlags flags = TextFormatFlags.EndEllipsis | TextFormatFlags.NoPrefix | TextFormatFlags.SingleLine;
            using (var f = Look.F(10.5f, FontStyle.Bold))
            {
                string name = PStr(p, "name");
                TextRenderer.DrawText(g, name, f, new Rectangle(r.X + 12, r.Y + 4, 460, 22), main, flags);
                if (PBool(p, "locked")) DrawLock(g, r.X + 16 + Math.Min(450, TextRenderer.MeasureText(g, name, f, new Size(460, 22), flags).Width), r.Y + 8, Look.Dim);
            }
            var bits = new List<string>();
            string host = PBool(p, "host_hidden") ? T.Get("party.hidden") : PStr(p, "host");
            if (host != "") bits.Add(host + " (" + T.Get("party.host") + ")");
            if (game != "") bits.Add(game + (other ? " (" + T.Get("party.other") + ")" : ""));
            if (PStr(p, "region") != "") bits.Add(PStr(p, "region"));
            if (PStr(p, "note") != "") bits.Add(PStr(p, "note"));
            // The drivers' shown names (lobby API v2; an older lobby has no list): a hidden one is "Hidden driver".
            var names = new List<string>();
            var ms = p.ContainsKey("members") ? p["members"] as object[] : null;
            if (ms != null) foreach (object o in ms) { var m = o as Dictionary<string, object>; if (m != null) names.Add(PBool(m, "hidden") ? T.Get("party.hidden") : PStr(m, "name")); }
            using (var f = Look.F(8.75f, FontStyle.Regular))
            {
                TextRenderer.DrawText(g, string.Join("  ·  ", bits.ToArray()), f, new Rectangle(r.X + 12, r.Y + 25, 500, 18), Look.Dim, flags);
                if (names.Count > 0) TextRenderer.DrawText(g, string.Format(T.Get("party.drivers"), string.Join(", ", names.ToArray())), f, new Rectangle(r.X + 12, r.Y + 44, 500, 18), Look.Dim, flags);
                TextRenderer.DrawText(g, players + " / " + slots + (full ? "  " + T.Get("party.full") : ""), f, new Rectangle(r.Right - 170, r.Y + 6, 158, 18), main, flags | TextFormatFlags.Right);
            }
            using (var f = new Font("Consolas", 10f, FontStyle.Bold))
                TextRenderer.DrawText(g, PStr(p, "code"), f, new Rectangle(r.Right - 170, r.Y + 23, 158, 18), other || full ? Look.Dim : Look.Blue, flags | TextFormatFlags.Right);
            if (!PartyCanJoin(p)) return;
            var jr = PartyJoinRect(r);
            using (var br = new SolidBrush(Look.Accent)) g.FillRectangle(br, jr);
            using (var f = Look.F(8.75f, FontStyle.Bold))
                TextRenderer.DrawText(g, T.Get("party.join"), f, jr, Color.White, TextFormatFlags.HorizontalCenter | TextFormatFlags.VerticalCenter | TextFormatFlags.NoPrefix | TextFormatFlags.EndEllipsis);
        }
        static Rectangle PartyJoinRect(Rectangle row) { return new Rectangle(row.Right - 92, row.Y + 42, 80, 20); }
        // The same game version and a seat left: the row gets its own Join button (others stay greyed, as before).
        bool PartyCanJoin(Dictionary<string, object> p)
        {
            string game = PStr(p, "game");
            int players = PNum(p, "players", 0), slots = PNum(p, "slots", 0);
            return !(game != "" && myGame != "" && game != myGame) && !(slots > 0 && players >= slots) && !PBool(p, "full");
        }

        static Color PingColor(int ms)
        {
            if (ms < 0) return Look.Dim;
            if (ms < 80) return Color.FromArgb(61, 220, 151);
            if (ms < 150) return Color.FromArgb(255, 200, 90);
            return Color.FromArgb(255, 150, 90);
        }

        string MemberName(int slot)
        {
            var list = partyStatus != null && partyStatus.ContainsKey("members") ? partyStatus["members"] as object[] : null;
            if (list != null) foreach (object o in list) { var m = o as Dictionary<string, object>; if (PNum(m, "slot", 0) == slot) return PStr(m, "name"); }
            return "#" + slot;
        }

        // How a member is reached, from GT5Link's route (link_status.json, API v2): direct, through a member, through the
        // lobby relay, or can't be reached yet. An older link has no route: its lobby-relayed member shows as connected.
        string MemberRoute(Dictionary<string, object> m)
        {
            string state = PStr(m, "state");
            int via = PNum(m, "via", 0);
            if (state == "direct" || state == "relayed")
                return PStr(m, "route") == "lobby" ? T.Get("party.st.lobby") : PStr(m, "route") == "server" ? T.Get("party.st.server")
                     : via > 0 ? string.Format(T.Get("party.st.via"), MemberName(via)) : T.Get("party.st.direct");
            return T.Get(state == "unreachable" ? "party.st.unreach" : state == "reconnecting" ? "party.st.reconnecting" : "party.st.connecting");
        }

        void DrawMemberRow(object sender, DrawItemEventArgs e)
        {
            var g = e.Graphics; var r = e.Bounds;
            using (var bg = new SolidBrush(Look.Panel)) g.FillRectangle(bg, r);
            using (var pen = new Pen(Look.Line)) g.DrawLine(pen, r.Left, r.Bottom - 1, r.Right, r.Bottom - 1);
            if (e.Index < 0 || e.Index >= partyMembers.Items.Count) return;
            var m = partyMembers.Items[e.Index] as Dictionary<string, object>;
            if (m == null) return;
            string state = PStr(m, "state");
            int rtt = PNum(m, "rtt_ms", -1);
            bool up = state == "you" || state == "direct" || state == "relayed";
            Color dot = up ? Color.FromArgb(61, 220, 151) : state == "reconnecting" || state == "unreachable" ? Color.FromArgb(255, 200, 90) : Look.Dim;
            g.SmoothingMode = SmoothingMode.AntiAlias;
            using (var br = new SolidBrush(dot)) g.FillEllipse(br, r.X + 12, r.Y + 12, 10, 10);
            g.SmoothingMode = SmoothingMode.Default;
            const TextFormatFlags flags = TextFormatFlags.EndEllipsis | TextFormatFlags.NoPrefix | TextFormatFlags.SingleLine | TextFormatFlags.VerticalCenter;
            string name = PStr(m, "name") + (state == "you" ? "  (" + T.Get("party.you") + ")" : "");
            int x = r.X + 32, nameW = MemberKickable(m) ? 210 : 300;
            using (var f = Look.F(10f, FontStyle.Bold))
            {
                TextRenderer.DrawText(g, name, f, new Rectangle(x, r.Y, nameW, r.Height), Look.Text, flags);
                x += Math.Min(nameW, TextRenderer.MeasureText(g, name, f, new Size(nameW, r.Height), flags).Width) + 8;
            }
            if (PBool(m, "host"))
                using (var f = Look.F(8f, FontStyle.Bold))
                {
                    string tag = T.Get("party.host").ToUpper(CultureInfo.InvariantCulture);
                    var sz = TextRenderer.MeasureText(g, tag, f);
                    var box = new Rectangle(x, r.Y + (r.Height - sz.Height - 2) / 2, sz.Width + 6, sz.Height + 2);
                    using (var br = new SolidBrush(Color.FromArgb(70, 255, 191, 60))) g.FillRectangle(br, box);
                    TextRenderer.DrawText(g, tag, f, box, Color.FromArgb(255, 205, 110), TextFormatFlags.HorizontalCenter | TextFormatFlags.VerticalCenter | TextFormatFlags.NoPrefix);
                }
            if (state == "you") return;
            string what = MemberRoute(m);
            // The host sees a Kick button at the row's end; the route and the ping move left for it.
            bool kick = MemberKickable(m);
            int shift = kick ? 92 : 0;
            using (var f = Look.F(9.5f, FontStyle.Regular))
            {
                TextRenderer.DrawText(g, what, f, new Rectangle(r.X + 340 - shift, r.Y, 250, r.Height), Look.Dim, flags | TextFormatFlags.Right);
                TextRenderer.DrawText(g, rtt >= 0 && up ? rtt + " ms" : "–", f, new Rectangle(r.Right - 100 - shift, r.Y, 88, r.Height), PingColor(up ? rtt : -1), flags | TextFormatFlags.Right);
            }
            if (!kick) return;
            var kr = MemberKickRect(r);
            using (var br = new SolidBrush(Look.NavHot)) g.FillRectangle(br, kr);
            using (var pen = new Pen(Look.Line)) g.DrawRectangle(pen, kr.X, kr.Y, kr.Width - 1, kr.Height - 1);
            using (var f = Look.F(8.75f, FontStyle.Bold))
                TextRenderer.DrawText(g, T.Get("party.kick"), f, kr, Look.Text, TextFormatFlags.HorizontalCenter | TextFormatFlags.VerticalCenter | TextFormatFlags.NoPrefix | TextFormatFlags.EndEllipsis);
        }
        static Rectangle MemberKickRect(Rectangle row) { return new Rectangle(row.Right - 88, row.Y + 6, 80, row.Height - 13); }
        // Another player, and this PC's link is the party's host and can kick (GT5Link since 4 Dec says so in its status).
        bool MemberKickable(Dictionary<string, object> m)
        {
            string st = PStr(m, "state");
            return m != null && partyCanKick && st != "you" && st != "" && !PBool(m, "host") && PNum(m, "slot", 0) > 0;
        }

        // The host's Kick: asks first (unless a test says not to), then GT5Link takes the player out through the lobby
        // (the kick file: GT5Link's own --kick-file default, the session file's name with .kick). Its answer comes
        // back in the status ("kick") and shows in the status line.
        void PartyKick(int slot, bool ask)
        {
            if (slot <= 0 || !partyCanKick || !PartyAlive()) return;
            string name = MemberName(slot);
            if (ask && MessageBox.Show(this, string.Format(T.Get("party.kick.ask"), name), T.Get("party.kick.title"),
                                       MessageBoxButtons.YesNo, MessageBoxIcon.None, MessageBoxDefaultButton.Button2) != DialogResult.Yes) return;
            try { File.WriteAllText(PartyFile("link_session.kick"), slot.ToString(CultureInfo.InvariantCulture)); }
            catch (Exception e) { status.Text = string.Format(T.Get("party.kick.fail"), name, e.Message); }
        }

        // Why the party ended for this player, from GT5Link's last status: kicked, closed, ... or why it couldn't start.
        string PartyEndText(Dictionary<string, object> st)
        {
            string state = PStr(st, "state");
            if (state == "gone")
            {
                switch (PStr(st, "reason"))
                {
                    case "kicked": return T.Get("party.err.kicked");
                    case "removed": return T.Get("party.err.removed");
                    case "closed": return T.Get("party.err.closed");
                    case "expired": return T.Get("party.err.expired");
                    default: return T.Get("party.err.gone");
                }
            }
            if (state == "unreachable") return T.Get("party.err.unreach");
            if (state == "refused" || state == "error") return string.Format(T.Get(partyHosting ? "party.err.host" : "party.err.refused"), PartyLobbyText(PStr(st, "error")));
            return "";
        }
        // The party list's English answers (lobby\src\worker.js) in the player's language; others as they are.
        static string PartyLobbyText(string err)
        {
            string key = null;
            switch (err)
            {
                case "This address can't open parties.": key = "party.no.hostban"; break;
                case "This address can't join parties.": key = "party.no.joinban"; break;
                case "too many parties from one address": key = "party.no.open3"; break;
                case "Too many new parties from this address in the last hour. Try again later.": key = "party.no.hour"; break;
                case "Too many tries to join from this address. Wait a few minutes and try again.": key = "party.no.joins"; break;
                case "The host took you out of this party.": key = "party.no.kicked"; break;
                case "Too many wrong passwords for this party. Wait a few minutes and try again.": key = "party.no.pwparty"; break;
                case "Too many wrong passwords from this address. Wait a few minutes and try again.": key = "party.no.pwaddr"; break;
                case "Too many players from this address are in parties already.": key = "party.no.seats"; break;
                case "wrong party password": key = "party.no.pw"; break;
                case "no open party with that code": key = "party.no.code"; break;
                case "the party is full": key = "party.no.full"; break;
                case "the lobby is full, try again later": key = "party.no.lobbyfull"; break;
            }
            return key == null ? err : T.Get(key);
        }
        // The lobby relay's refusal (GT5Link's relay "reason"), in plain words, or "" when it isn't refused.
        static string PartyRelayText(Dictionary<string, object> relay)
        {
            if (PStr(relay, "state") != "refused") return "";
            string why = PStr(relay, "reason");
            // Daily shares open again at 00:00 UTC: shown in this PC's time too.
            DateTime mid = DateTime.UtcNow.Date.AddDays(1);
            string at = mid.ToLocalTime().ToString("t", CultureInfo.CurrentCulture) + " (00:00 UTC)";
            switch (why)
            {
                case "flood": return T.Get("party.relay.flood");
                case "party": return string.Format(T.Get("party.relay.party"), at);
                case "address": return string.Format(T.Get("party.relay.address"), at);
                case "day": return string.Format(T.Get("party.relay.day"), at);
                case "busy": return T.Get("party.relay.busy");
                default: return "";
            }
        }

        // "EU 2.11 + Master Mod 2.0.0" from the Master Mod's mod_installed.txt (mod: GT5_2.11_Master_Mod_2.0.0_(EU-BCES00569)),
        // and a region from the title ID: shown in the list, where another version is greyed (LAN play needs the same one).
        string PartyGame(out string region)
        {
            region = "";
            try
            {
                string games = Path.Combine(P.Gt5, "hdd0", "game");
                if (!Directory.Exists(games)) return "";
                foreach (string g in Directory.GetDirectories(games))
                {
                    string f = Path.Combine(g, "USRDIR", "mod_installed.txt");
                    if (!File.Exists(f)) continue;
                    foreach (string l in File.ReadAllLines(f))
                    {
                        var m = Regex.Match(l, @"^mod:\s*GT5_([0-9.]+)_Master_Mod_([0-9.]+)_\((\w+)-(\w+)\)");
                        if (!m.Success) continue;
                        string id = m.Groups[4].Value;
                        region = id.StartsWith("BCES") ? "Europe" : id.StartsWith("BCUS") ? "Americas" : id.StartsWith("BCAS") ? "Asia" : id.StartsWith("BCJS") ? "Japan" : "";
                        return m.Groups[3].Value + " " + m.Groups[1].Value + " + Master Mod " + m.Groups[2].Value;
                    }
                }
            }
            catch { }
            return "";
        }

        string PartyPlayer() { string n = S.Get("PS3_USER_NAME").Trim(); return CarTag(n == "" ? "Player" : n); }

        // A mod that changes car stats or replaces files of the game is on: in LAN play and online parties the name
        // ends in "-mod", the same name the game shows (src/gt5_carstats.cpp), at most 16 characters.
        bool CarStatsOn()
        {
            foreach (var m in LoadMods())
            {
                if (!m.Cars && !m.Files) continue;
                string cur = S.Get(m.Switch);
                if (cur == "" ? m.Default : cur == "1") return true;
            }
            return false;
        }
        string CarTag(string n)
        {
            if (!CarStatsOn() || n.EndsWith("-mod")) return n;
            if (n.Length > 12) n = n.Substring(0, char.IsHighSurrogate(n[11]) ? 11 : 12);
            return n.TrimEnd() + "-mod";
        }
        bool PartyAlive() { try { return partyLink != null && !partyLink.HasExited; } catch { return false; } }
        bool PartyIn()
        {
            string st = PStr(partyStatus, "state");
            return PartyAlive() && (st == "running" || st == "starting");
        }

        void PartyFetch()
        {
            if (partyFetching || Program.Screenshot) return;
            partyFetching = true; partyListAt = DateTime.Now;
            string url = LobbyUrl + "/api/parties";
            ThreadPool.QueueUserWorkItem(delegate
            {
                string text = null;
                try
                {
                    ServicePointManager.SecurityProtocol |= (SecurityProtocolType)3072;   // TLS 1.2
                    var req = (HttpWebRequest)WebRequest.Create(url);
                    req.Timeout = 8000; req.ReadWriteTimeout = 8000; req.UserAgent = "GT5Launcher";   // a stalled answer ends too
                    using (var resp = req.GetResponse())
                    using (var sr = new StreamReader(resp.GetResponseStream(), Encoding.UTF8)) text = sr.ReadToEnd();
                }
                catch { }
                try { BeginInvoke((MethodInvoker)delegate { partyFetching = false; PartyListArrived(text); }); }
                catch { partyFetching = false; partyListAt = DateTime.MinValue; }
            });
        }

        void PartyListArrived(string text)
        {
            if (text == null) { if (partyRows.Count == 0) partyListText = T.Get("party.offline"); PartyShowList(); return; }
            partyRows.Clear();
            try
            {
                var d = new JavaScriptSerializer().DeserializeObject(text) as Dictionary<string, object>;
                var list = d != null && d.ContainsKey("parties") ? d["parties"] as object[] : null;
                if (list != null) foreach (object o in list) { var p = o as Dictionary<string, object>; if (p != null) partyRows.Add(p); }
            }
            catch { }
            // This game version first, then the ones with seats left, then the newest.
            partyRows.Sort(delegate (Dictionary<string, object> a, Dictionary<string, object> b)
            {
                int c = (PStr(b, "game") == myGame).CompareTo(PStr(a, "game") == myGame);
                if (c != 0) return c;
                c = (PNum(a, "players", 0) >= PNum(a, "slots", 0)).CompareTo(PNum(b, "players", 0) >= PNum(b, "slots", 0));
                if (c != 0) return c;
                return PNum(b, "since", 0).CompareTo(PNum(a, "since", 0));
            });
            partyListText = partyRows.Count == 0 ? T.Get("party.none") : "";
            int players = 0;
            foreach (var p in partyRows) players += PNum(p, "players", 0);
            if (partyTotals != null) partyTotals.Text = partyRows.Count == 0 ? "" : string.Format(T.Get("party.totals"), partyRows.Count, players);
            PartyShowList();
        }

        void PartyShowList()
        {
            if (partyList == null || partyList.IsDisposed) return;
            partyQuiet = true;
            try
            {
                int top = partyList.TopIndex;   // refreshed every 5 s: keep the place the player scrolled to
                partyList.BeginUpdate();
                partyList.Items.Clear();
                foreach (var p in partyRows) partyList.Items.Add(PStr(p, "code"));
                int i = partyRows.FindIndex(p => PStr(p, "code") == partySel && partySel != "");
                if (i >= 0) partyList.SelectedIndex = i;
                if (top > 0 && top < partyList.Items.Count) partyList.TopIndex = top;
                partyList.EndUpdate();
            }
            finally { partyQuiet = false; }
            partyListNote.Text = partyListText;
            partyListNote.Visible = partyListText != "";
            if (partyListNote.Visible) partyListNote.BringToFront();
        }

        void PartyJoin()
        {
            string code = partyCode.Text.Trim().ToUpperInvariant();
            if (code.Length != 6) { partyErr.Text = T.Get("party.err.code"); return; }
            var args = new List<string> { "--join", code, "--name", PartyPlayer(), "--game", myGame };
            if (partyJoinPw.Text.Trim() != "") { args.Add("--password"); args.Add(partyJoinPw.Text.Trim()); }
            if (!partyShowName.Checked) args.Add("--hide-name");
            PartyStart(args);
        }

        void PartyOpen()
        {
            string name = partyNameBox.Text.Trim();
            if (name == "") name = partyShowName.Checked ? string.Format(T.Get("party.defname"), PartyPlayer()) : T.Get("party.defname.hidden");
            var args = new List<string> { "--host", name, "--name", PartyPlayer(), "--game", myGame, "--region", myRegion,
                                          "--slots", ((int)partySlots.Value).ToString(CultureInfo.InvariantCulture) };
            if (partyPwBox.Text.Trim() != "") { args.Add("--password"); args.Add(partyPwBox.Text.Trim()); }
            if (partyNoteBox.Text.Trim() != "") { args.Add("--note"); args.Add(partyNoteBox.Text.Trim()); }
            if (partyPrivate.Checked) args.Add("--private");
            if (!partyShowName.Checked) args.Add("--hide-name");
            PartyStart(args);
        }

        static string Quote(string s) { return "\"" + (s ?? "").Replace("\"", "").TrimEnd('\\') + "\""; }

        void PartyStart(List<string> args)
        {
            if (!File.Exists(LinkExe)) { partyErr.Text = T.Get("party.err.nolink"); return; }
            if (PartyAlive() || partyLeaving) return;
            try
            {
                Directory.CreateDirectory(PartyDir);
                try { File.Delete(PartyFile("link_status.json")); } catch { }
                var q = new List<string>();
                foreach (string a in args) q.Add(Quote(a));
                partyResumes = 0;
                partyHosting = args.Contains("--host");
                partyError = ""; partyErr.Text = "";
                partyStatus = new Dictionary<string, object> { { "state", "starting" } };
                partyLink = PartyLaunch(string.Join(" ", q.ToArray()));
                PartyShow();
            }
            catch (Exception e) { partyLink = null; partyStatus = null; partyErr.Text = e.Message; PartyShow(); }
        }

        Process PartyLaunch(string args)
        {
            try { File.Delete(PartyFile("link.quit")); } catch { }
            string extra = Environment.GetEnvironmentVariable("GT5_LINK_ARGS");   // tests: a local lobby, --bind 127.0.0.1 --no-stun
            // GT5_LINK_RELAY (settings.bat, opt-in, no page row yet): relay servers this player may use,
            // "host:port[,host:port]" (a host's are listed to its party's members by the lobby). Empty: none of its own.
            string relay = (S.Get("GT5_LINK_RELAY") ?? "").Trim();
            string common = " --lobby " + Quote(LobbyUrl) + " --session " + Quote(PartyFile("link_session.json")) + " --status " + Quote(PartyFile("link_status.json")) +
                            " --log " + Quote(PartyFile("link.log")) + " --quit-file " + Quote(PartyFile("link.quit")) +
                            (relay == "" ? "" : " --relay " + Quote(relay)) + (string.IsNullOrEmpty(extra) ? "" : " " + extra);
            var psi = new ProcessStartInfo(LinkExe, args + common) { UseShellExecute = false, CreateNoWindow = true, WorkingDirectory = PartyDir };
            var pr = Process.Start(psi);
            try { File.WriteAllText(PartyFile("link.run"), pr.Id + " " + pr.StartTime.ToUniversalTime().Ticks.ToString(CultureInfo.InvariantCulture)); } catch { }
            return pr;
        }

        // The launcher opened (or its pages were made again): the link that is already running, or, when it isn't but the
        // party's session is still there (the PC restarted or slept), the link again with --resume: the same player number.
        void PartyAttach()
        {
            if (partyLink != null) return;
            try
            {
                string[] f = File.ReadAllText(PartyFile("link.run")).Split(new[] { ' ', '\r', '\n' }, StringSplitOptions.RemoveEmptyEntries);
                var pr = Process.GetProcessById(int.Parse(f[0], CultureInfo.InvariantCulture));
                if (!pr.HasExited && pr.StartTime.ToUniversalTime().Ticks.ToString(CultureInfo.InvariantCulture) == f[1]) { partyLink = pr; PartyTick(); return; }
            }
            catch { }
            if (File.Exists(PartyFile("link_session.json"))) PartyResume();
        }

        void PartyResume()
        {
            if (partyResumes >= 3 || partyLeaving || !File.Exists(LinkExe)) return;
            partyResumes++;
            try { partyStatus = new Dictionary<string, object> { { "state", "starting" } }; partyLink = PartyLaunch("--resume"); }
            catch { partyLink = null; partyStatus = null; }
        }

        void PartyTick()
        {
            // The list, live: every 5 s while the page is in view (not minimized, not another page, not in a party).
            if (partyLink == null)
            {
                if (page == "nav.party" && Visible && WindowState != FormWindowState.Minimized && !partyFetching && (DateTime.Now - partyListAt).TotalSeconds >= 5) PartyFetch();
                return;
            }
            Dictionary<string, object> st = null;
            try { st = new JavaScriptSerializer().DeserializeObject(File.ReadAllText(PartyFile("link_status.json"))) as Dictionary<string, object>; } catch { }
            if (st != null) partyStatus = st;
            partyCanKick = PBool(partyStatus, "can_kick") && PStr(partyStatus, "state") == "running";
            // The answer to the host's Kick: a line in the status bar (the member list changes by itself).
            var kick = partyStatus != null && partyStatus.ContainsKey("kick") ? partyStatus["kick"] as Dictionary<string, object> : null;
            int kn = PNum(kick, "n", -1);
            if (kick != null && kn != partyKickSeen)
            {
                if (partyKickSeen >= 0 || kn > 0)
                    status.Text = PBool(kick, "ok") ? string.Format(T.Get("party.kick.done"), PStr(kick, "name"))
                                                    : string.Format(T.Get("party.kick.fail"), PStr(kick, "name"), PartyLobbyText(PStr(kick, "error")));
                partyKickSeen = kn;
            }
            if (!PartyAlive())
            {
                // It ended. Turned away or the party closed: why, in the list view. Stopped while in the party: back in.
                string state = PStr(partyStatus, "state");
                partyLink = null;
                if ((state == "running" || state == "starting") && !partyLeaving && File.Exists(PartyFile("link_session.json"))) PartyResume();
                else
                {
                    partyError = PartyEndText(partyStatus);
                    partyStatus = null; partyCanKick = false; partyKickSeen = -1;
                    try { File.Delete(PartyFile("link_status.json")); } catch { }
                    partyListAt = DateTime.MinValue;
                }
            }
            PartyShow();
        }

        void PartyShow()
        {
            if (partyBrowse == null || partyBrowse.IsDisposed) return;
            bool inParty = PartyIn();
            partyBrowse.Visible = !inParty; partyIn.Visible = inParty;
            if (!inParty) { partyErr.Text = partyError; partyShown = ""; partyWaitSince.Clear(); return; }
            var st = partyStatus;
            bool starting = PStr(st, "state") == "starting";
            var members = st.ContainsKey("members") ? st["members"] as object[] : null;
            var adv = st.ContainsKey("advice") ? st["advice"] as Dictionary<string, object> : null;
            var relay = st.ContainsKey("relay") ? st["relay"] as Dictionary<string, object> : null;
            // Never "connecting" for ever: GT5Link says unreachable by itself after about 30 s; past 45 s it shows so here too.
            var waiting = new HashSet<int>();
            if (members != null) foreach (object o in members)
            {
                var m = o as Dictionary<string, object>;
                string ms = PStr(m, "state");
                if (m == null || (ms != "connecting" && ms != "reconnecting")) continue;
                int slot = PNum(m, "slot", 0);
                DateTime since;
                waiting.Add(slot);
                if (!partyWaitSince.TryGetValue(slot, out since)) partyWaitSince[slot] = since = DateTime.Now;
                if ((DateTime.Now - since).TotalSeconds > 45) m["state"] = "unreachable";
            }
            foreach (int k in new List<int>(partyWaitSince.Keys)) if (!waiting.Contains(k)) partyWaitSince.Remove(k);
            var js = new JavaScriptSerializer();
            string sig = PStr(st, "state") + PStr(st, "party") + PStr(st, "code") + PStr(st, "visibility") + PStr(st, "show_name") + partyCanKick +
                         js.Serialize(members) + js.Serialize(adv) + js.Serialize(relay);
            if (sig == partyShown) return;   // the file is written every second; draw only what changed
            partyShown = sig;
            partyTitle.Text = starting ? T.Get("party.starting") : PStr(st, "party");
            string info = string.Format(T.Get("party.info"), PStr(st, "code"), PNum(st, "slot", 0));
            if (PStr(st, "visibility") != "") info += "  ·  " + T.Get(PStr(st, "visibility") == "private" ? "party.private" : "party.public");
            if (st.ContainsKey("show_name") && st["show_name"] is bool && !(bool)st["show_name"]) info += "  ·  " + T.Get("party.info.hidden");
            partyInfo.Text = starting ? "" : info;
            partyMembers.BeginUpdate();
            partyMembers.Items.Clear();
            if (members != null) foreach (object o in members) partyMembers.Items.Add(o);
            partyMembers.EndUpdate();
            partyTips.SetToolTip(partyMembers, T.Get(partyCanKick ? "party.tip.members.host" : "party.tip.members"));
            var sb = new StringBuilder();
            // The lobby relay said no: why, and when it works again.
            string relayText = PartyRelayText(relay);
            if (relayText != "") { sb.AppendLine(relayText); sb.AppendLine(); }
            // Who can't be reached, and why, in one plain sentence each (GT5Link's own in English, else the launcher's).
            if (members != null) foreach (object o in members)
            {
                var m = o as Dictionary<string, object>;
                if (PStr(m, "state") != "unreachable") continue;
                string err = PStr(m, "error");
                sb.AppendLine(T.Lang == "en" && err != "" ? err
                              : string.Format(T.Get(PStr(relay, "state") == "refused" ? "party.unreach.relay" : "party.unreach"), PStr(m, "name")));
            }
            if (sb.Length > 0) sb.AppendLine();
            if (adv != null)
            {
                int me = PNum(st, "slot", 0), host = PNum(adv, "host", 0), ping = PNum(adv, "your_ping_to_host_ms", -1), best = PNum(adv, "best", 0);
                if (me == host) sb.AppendLine(T.Get("party.ishost"));
                else if (ping >= 0) sb.AppendLine(string.Format(T.Get("party.ping"), ping));
                var opts = adv.ContainsKey("options") ? adv["options"] as object[] : null;
                if (PStr(adv, "suggestion") != "" && opts != null)
                {
                    // The link's rule (15 ms and 15 % better); the sentence made here, in the launcher's language.
                    int bestWorst = -1, curWorst = -1;
                    foreach (object o in opts)
                    {
                        var d = o as Dictionary<string, object>;
                        if (PNum(d, "slot", 0) == best) bestWorst = PNum(d, "worst_ms", -1);
                        if (PBool(d, "current")) curWorst = PNum(d, "worst_ms", -1);
                    }
                    if (bestWorst >= 0 && curWorst >= 0) sb.AppendLine(string.Format(T.Get("party.better"), MemberName(best), bestWorst, curWorst));
                }
                if (opts != null && opts.Length > 1)
                {
                    sb.AppendLine();
                    sb.AppendLine(T.Get("party.options"));
                    foreach (object o in opts)
                    {
                        var d = o as Dictionary<string, object>;
                        sb.AppendLine("     " + PStr(d, "name") + (PBool(d, "current") ? " (" + T.Get("party.host") + ")" : "") + ":   " +
                                      PNum(d, "worst_ms", 0) + " ms  /  " + PNum(d, "avg_ms", 0) + " ms");
                    }
                }
            }
            partyAdvice.Text = sb.ToString();
        }

        void PartyInvite()
        {
            string text = string.Format("Join my GT5 Recomp party \"{0}\": code {1} (launcher > Online parties, or {2})", PStr(partyStatus, "party"), PStr(partyStatus, "code"), LobbyUrl);
            try { Clipboard.SetText(text); status.Text = T.Get("party.copied"); } catch { }
        }

        void PartyLeave()
        {
            if (partyLeaving) return;
            partyLeaving = true;
            try { File.WriteAllText(PartyFile("link.quit"), "quit"); } catch { }
            var pr = partyLink;
            ThreadPool.QueueUserWorkItem(delegate
            {
                bool ended = true;
                try { ended = pr == null || pr.WaitForExit(8000); } catch { }
                if (!ended) try { pr.Kill(); } catch { }   // only the link this launcher started or found, by its process
                try { File.Delete(PartyFile("link_session.json")); } catch { }
                try { File.Delete(PartyFile("link_status.json")); } catch { }
                try
                {
                    BeginInvoke((MethodInvoker)delegate
                    {
                        partyLeaving = false; partyLink = null; partyStatus = null; partyError = "";
                        partyListAt = DateTime.MinValue;
                        PartyShow();
                    });
                }
                catch { partyLeaving = false; partyLink = null; partyStatus = null; }
            });
        }

        // play.bat for this party: the same file with HERE set to the GT5 folder (it runs from .gt5\party) and the party's
        // LAN values after the settings.bat line. Null when play.bat doesn't have those lines.
        string PartyBat()
        {
            try
            {
                string addr = PStr(partyStatus, "address");
                int slot = PNum(partyStatus, "slot", 0), dot = addr.LastIndexOf('.');
                if (slot <= 0 || dot <= 0) return null;
                var peers = new List<string>();
                for (int i = 1; i <= 16; i++) peers.Add(addr.Substring(0, dot) + "." + i);
                var enc = Encoding.GetEncoding(CultureInfo.CurrentCulture.TextInfo.OEMCodePage);   // as cmd reads a .bat
                var lines = new List<string>(File.ReadAllLines(P.PlayBat, enc));
                int here = lines.FindIndex(l => l.TrimStart().StartsWith("set \"HERE=", StringComparison.OrdinalIgnoreCase));
                int call = lines.FindIndex(l => !l.TrimStart().StartsWith("REM", StringComparison.OrdinalIgnoreCase) &&
                                                l.IndexOf("call ", StringComparison.OrdinalIgnoreCase) >= 0 && l.IndexOf("settings.bat\"", StringComparison.OrdinalIgnoreCase) >= 0);
                if (here < 0 || call < 0) return null;
                lines[here] = "set \"HERE=" + (P.Gt5.TrimEnd('\\') + "\\").Replace("%", "%%") + "\"";
                lines.InsertRange(call + 1, new[] {
                    "REM Online party (the launcher's Online parties page): this PC is player " + slot + ", and GT5Link.exe carries the LAN play.",
                    "set \"GT5_LAN=1\"",
                    "set \"GT5_LAN_IP=" + addr + "\"",
                    "set \"GT5_LAN_PEERS=" + string.Join(",", peers.ToArray()) + "\"",
                    "set \"GT5_LAN_ID=" + LanId(PartyPlayer(), slot.ToString(CultureInfo.InvariantCulture)) + "\"",
                    "set \"GT5_LAN_PASSWORD=\"" });
                Directory.CreateDirectory(PartyDir);
                string path = PartyFile("play-party.bat");
                File.WriteAllLines(path, lines.ToArray(), enc);
                return path;
            }
            catch { return null; }
        }

        // ---- Mods: everything that changes the game, in one place ------------------------------------------------
        // Game mods: GT5\mods\<name>\mod.json, a tick each (GT5_MOD_<NAME>, 1 / 0, read at the next start). One that changes
        // the game's code is built into it, so adding or removing one asks to build the game again (update.ps1 -Mods: a
        // re-lift, then the build); one that only changes data is written into memory at start-up (src\gt5_moddata.cpp).
        // RPCS3's community patches become such mods through rpcs3_mods.py (Rpcs3Form), with their settings here. The GT5
        // Master Mod and other mods for the game's files: install_mod.ps1, as on the Help page. Texture packs: the folders
        // in textures\replace (the game reads them with DirectX 12), switched off by moving them to textures\off.
        string modsSig = "";

        Panel BuildModsPage()
        {
            var p = NewPage(); int y = 0;
            y = AddHeading(p, T.Get("nav.mods"), y);
            y = AddHelp(p, T.Get("mods.intro"), y - 6, 0);

            y = AddSubHeading(p, T.Get("mods.game"), y + 2);
            // In the game's order (GT5\mods\order.txt, top first): where two mods change the same thing the higher one wins.
            var mods = OrderMods(LoadMods());
            modsShown = mods;
            if (mods.Count == 0) y = AddHelp(p, T.Get("mods.none"), y - 6, 0);
            else NeedModStates();
            for (int i = 0; i < mods.Count; i++) y = AddModRow(p, mods[i], y, i);
            if (mods.Count > 1) y = AddHelp(p, T.Get("mods.order.help"), y - 4, 0);
            var rp = PageButton(p, T.Get("mods.rpcs3"), 0, y + 2, 260);
            rp.Click += delegate { OpenRpcs3(); };
            var rb = PageButton(p, T.Get("mods.rebuild"), 270, y + 2, 220);
            rb.Click += delegate { AskModRebuild(); };
            var cs = PageButton(p, T.Get("mods.carstats"), 500, y + 2, 200);
            cs.Click += delegate { OpenCarStats(); };
            y = AddHelp(p, T.Get("mods.rpcs3.help"), y + 44, 0);
            var am = PageButton(p, T.Get("mods.add"), 0, y, 260);
            am.Click += delegate { InstallModZip(); };
            var mf = PageButton(p, T.Get("mods.folder"), 270, y, 220);
            mf.Click += delegate { OpenFolder(P.Mods); };
            var evb = PageButton(p, T.Get("mods.events"), 500, y, 200);
            evb.Click += delegate { OpenEvents(); };
            y += 40;
            var fm = PageButton(p, T.Get("mods.find"), 0, y, 260);
            fm.Click += delegate { OpenModBrowser(); };
            y = AddHelp(p, T.Get("mods.add.help"), y + 42, 0);

            // Course Maker tracks high on the page, so both buttons show without scrolling.
            y = AddSubHeading(p, T.Get("mods.tracks"), y + 8);
            var tk = PageButton(p, T.Get("mods.tracks.open"), 0, y, 260);
            tk.Click += delegate { OpenTracks(); };
            var cmb = PageButton(p, T.Get("mods.coursemaker"), 270, y, 220);
            cmb.Click += delegate { OpenCourseMaker(); };
            y = AddHelp(p, T.Get("mods.tracks.help"), y + 42, 0);

            y = AddSubHeading(p, T.Get("help.mm"), y + 8);
            string inst = GameFileModName();
            y = AddHelp(p, inst != "" ? string.Format(T.Get("mods.mm.on"), inst) : T.Get("mods.mm.off"), y - 6, 0);
            var mm = PageButton(p, T.Get("mods.mm.open"), 0, y, 260);
            mm.Click += delegate { OpenMasterMod(); };
            var gz = PageButton(p, T.Get(inst != "" ? "mods.file.remove" : "mods.file.add"), 270, y, 300);
            gz.Click += delegate { OpenGameFileMod(); };
            y = AddHelp(p, T.Get("mods.file.help"), y + 42, 0);
            // The Master Mod's Debug Cam add-on: only when the Master Mod is installed and the add-on's files are here.
            string dcZip, dc = DebugCamState(out dcZip);
            if (dc != "")
            {
                var dcBox = new CheckBox { Text = T.Get("mods.dcam"), AutoSize = true, Location = new Point(0, y + 2), ForeColor = Look.Text, Checked = dc == "on" };
                dcBox.CheckedChanged += delegate { if (comboQuiet) return; SetDebugCam(dcBox.Checked, dcZip, dcBox); };
                p.Controls.Add(dcBox);
                y = AddHelp(p, T.Get("mods.dcam.help"), y + 26, 22);
            }

            // Save backups: the whole save as a zip (save_backup.py). install_mod.ps1 makes one by itself before a mod
            // for the game's files goes on or comes off, which is why this sits under those.
            y = AddSubHeading(p, T.Get("mods.saves"), y + 8);
            string newest = NewestSaveBackup();
            y = AddHelp(p, (newest != "" ? string.Format(T.Get("mods.saves.last"), newest) : T.Get("mods.saves.none")) + " " + T.Get("mods.saves.help"), y - 6, 0);
            var sb1 = PageButton(p, T.Get("mods.saves.now"), 0, y, 260);
            sb1.Click += delegate { BackupSave(); };
            var sb2 = PageButton(p, T.Get("mods.saves.restore"), 270, y, 220);
            sb2.Click += delegate { RestoreSave(); };
            var sb3 = PageButton(p, T.Get("mods.saves.folder"), 500, y, 200);
            sb3.Click += delegate { OpenFolder(SaveBackupDir()); };
            y += 40;
            var sb4 = PageButton(p, T.Get("mods.saves.edit"), 0, y, 260);
            sb4.Click += delegate { OpenSaveEdit(); };
            var sb5 = PageButton(p, T.Get("mods.saves.pics"), 270, y, 220);
            sb5.Click += delegate { OpenProfilePics(); };
            var sb6 = PageButton(p, T.Get("mods.saves.garage"), 500, y, 200);
            sb6.Click += delegate { OpenGarage(); };
            y += 42;
            var sb7 = PageButton(p, T.Get("mods.saves.lic"), 0, y, 260);
            sb7.Click += delegate { OpenLicences(); };
            var sb8 = PageButton(p, T.Get("mods.saves.drv"), 270, y, 220);
            sb8.Click += delegate { OpenDrivers(); };
            y += 46;

            // Ghost laps: off unless ticked (GT5_GHOSTS); ticked, the Ghosts window's button shows.
            y = AddSubHeading(p, T.Get("mods.ghosts"), y + 8);
            bool ghostsOn = S.Get("GT5_GHOSTS") == "1";
            var ghBox = new CheckBox { Text = T.Get("ghost.share"), AutoSize = true, Location = new Point(0, y), ForeColor = Look.Text, Checked = ghostsOn };
            ghBox.CheckedChanged += delegate
            {
                if (comboQuiet) return;
                S.Set("GT5_GHOSTS", ghBox.Checked ? "1" : ""); SaveQuiet();
                BeginInvoke((MethodInvoker)RebuildModsPage);
            };
            p.Controls.Add(ghBox);
            y = AddHelp(p, T.Get("ghost.share.help"), y + 26, 22);
            if (ghostsOn)
            {
                var gh = PageButton(p, T.Get("ghost.open"), 22, y, 220);
                gh.Click += delegate { OpenGhosts(); };
                y += 42;
            }

            y = AddSubHeading(p, T.Get("mods.tex"), y + 8);
            var packs = TexturePacks();
            if (packs.Count == 0) y = AddHelp(p, T.Get("mods.tex.none"), y - 6, 0);
            foreach (var pk in packs)
            {
                var c = new CheckBox { Text = pk[0], AutoSize = true, Location = new Point(0, y), ForeColor = Look.Text, Checked = pk[1] == "1" };
                string name = pk[0];
                c.CheckedChanged += delegate { if (comboQuiet) return; SetTexturePack(name, c.Checked, c); };
                p.Controls.Add(c);
                y += 30;
            }
            y = AddCheck(p, "texdump", null, "PS3_TEX_DUMP", "1", y + 2);
            var ti = PageButton(p, T.Get("mods.tex.add"), 0, y + 2, 260);
            ti.Click += delegate { AddTexturePack(); };
            var tf = PageButton(p, T.Get("mods.tex.folder"), 270, y + 2, 220);
            tf.Click += delegate { OpenTextureFolder(); };
            y = AddHelp(p, T.Get("mods.tex.help"), y + 44, 0);
            modsSig = ModsSignature();
            return p;
        }

        int AddSubHeading(Panel p, string text, int y)
        {
            p.Controls.Add(new Label { Text = text, Font = Look.F(11f, FontStyle.Bold), ForeColor = Look.Text, AutoSize = true, Location = new Point(0, y + 2) });
            return y + 34;
        }

        FlatButton PageButton(Panel p, string text, int x, int y, int w)
        {
            var b = new FlatButton(text, Look.Panel, Look.NavHot) { Location = new Point(x, y), Size = new Size(w, 34), Font = Look.F(9.5f, FontStyle.Regular) };
            p.Controls.Add(b);
            return b;
        }

        // One game mod: its tick, Remove, a line on what it is, and an RPCS3 patch's settings (each change made into the mod
        // again by rpcs3_mods.py, a moment after the last click).
        int AddModRow(Panel p, ModInfo m, int y, int index)
        {
            var mod = m;
            var c = new CheckBox { Text = m.Name, AutoSize = true, Location = new Point(0, y), ForeColor = Look.Text };
            c.Checked = ModIsOn(mod);
            // The notes on what two mods both change name only mods that are on: the page is made again.
            c.CheckedChanged += delegate
            {
                if (comboQuiet) return;
                S.Set(mod.Switch, c.Checked ? "1" : "0"); SaveQuiet();
                foreach (var s in modState.Values) if (s.Conflicts.Count > 0) { BeginInvoke((MethodInvoker)RebuildModsPage); break; }
            };
            p.Controls.Add(c);
            // The order: up and down (where two mods change the same thing the higher one wins).
            if (modsShown.Count > 1)
            {
                if (modTips == null) modTips = new ToolTip { AutoPopDelay = 8000, InitialDelay = 400, ReshowDelay = 100 };
                var up = new FlatButton("▲", Look.Bg, Look.NavHot) { Size = new Size(30, 28), Location = new Point(424, y - 2), Font = Look.F(8.5f, FontStyle.Regular),
                                                                     ForeColor = Look.Dim, Enabled = index > 0 };
                up.Click += delegate { MoveMod(index, index - 1); };
                var down = new FlatButton("▼", Look.Bg, Look.NavHot) { Size = new Size(30, 28), Location = new Point(458, y - 2), Font = Look.F(8.5f, FontStyle.Regular),
                                                                       ForeColor = Look.Dim, Enabled = index < modsShown.Count - 1 };
                down.Click += delegate { MoveMod(index, index + 1); };
                modTips.SetToolTip(up, T.Get("mods.up"));
                modTips.SetToolTip(down, T.Get("mods.down"));
                p.Controls.Add(up); p.Controls.Add(down);
            }
            var rm = new FlatButton(T.Get("mods.remove"), Look.Bg, Look.NavHot) { Size = new Size(100, 28), Location = new Point(600, y - 2),
                                                                                  Font = Look.F(9f, FontStyle.Regular), ForeColor = Look.Dim };
            rm.Click += delegate { RemoveMod(mod); };
            p.Controls.Add(rm);
            // Share: the mod as a zip another player installs with Install a mod. Not an RPCS3 patch (its authors' work,
            // and anyone can add the same patch here), and not a mod with a files folder (a zip doesn't carry it).
            if (mod.Source != "rpcs3" && !mod.Files)
            {
                var sh = new FlatButton(T.Get("mods.share"), Look.Bg, Look.NavHot) { Size = new Size(100, 28), Location = new Point(494, y - 2),
                                                                                    Font = Look.F(9f, FontStyle.Regular), ForeColor = Look.Dim };
                sh.Click += delegate { ShareMod(mod); };
                p.Controls.Add(sh);
            }
            y += 30;
            string what = mod.Source == "rpcs3" ? string.Format(T.Get("mods.by"), mod.Author != "" ? mod.Author : "RPCS3") + " " : "";
            // A mod someone else made says what it is in its own words (as its maker wrote them).
            if (mod.Source != "rpcs3")
            {
                if (mod.Description != "") what += mod.Description.Trim() + " ";
                if (mod.Author != "") what += string.Format(T.Get("mods.author"), mod.Author) + " ";
                if (mod.Version != "") what += string.Format(T.Get("mods.version"), mod.Version) + " ";
            }
            y = AddHelp(p, what + T.Get(mod.Files ? "mods.files" : mod.Cars ? "mods.cars" : mod.Events ? "mods.evpart" : mod.Code ? "mods.code" : "mods.data"), y - 6, 22);
            // What mod_tool.py found about it on this copy of the game, when there is something to say.
            ModState st;
            if (modState.TryGetValue(mod.Folder, out st))
            {
                string note = st.Mistake != "" ? string.Format(T.Get("mods.s.bad"), st.Mistake)
                            : st.Fits == false ? T.Get("mods.s.other")
                            : st.Built == false ? T.Get("mods.s.notbuilt")
                            : st.Conflicts.Count > 0 ? ConflictNote(mod, st)
                            : st.Clashes.Count > 0 ? string.Format(T.Get("mods.s.clash"), string.Join(", ", st.Clashes.ToArray())) : "";
                if (note != "")
                {
                    var nl = new Label { Text = note, ForeColor = Look.Text, Font = Look.F(8.75f, FontStyle.Regular), Location = new Point(22, y - 8),
                                         MaximumSize = new Size(678, 0), AutoSize = true };
                    p.Controls.Add(nl);
                    y += nl.PreferredHeight + 6;
                }
            }
            if (mod.Source != "rpcs3") return y;
            foreach (var v in mod.Values)
            {
                var vv = v;
                p.Controls.Add(new Label { Text = v.Name, AutoSize = true, ForeColor = Look.Text, Location = new Point(22, y + 4) });
                var wait = new System.Windows.Forms.Timer { Interval = 700 };
                string pending = null;
                wait.Tick += delegate { wait.Stop(); if (pending != null) SetModValue(mod, vv, pending); pending = null; };
                var ctl = v.Make(250, y, v.Value, delegate (string nv) { pending = nv; wait.Stop(); wait.Start(); });
                WheelScrollsPage(ctl);
                p.Controls.Add(ctl);
                y += 36;
            }
            return y + 4;
        }

        void SetModValue(ModInfo mod, ModValue v, string value)
        {
            if (value == v.Value) return;
            if (!File.Exists(ModTools.PatchFile(P))) { strip.Note("nav.mods", "mods.nolist"); return; }
            var vals = new Dictionary<string, string>();
            foreach (var o in mod.Values) vals[o.Name] = o == v ? value : o.Value;
            status.Text = T.Get("mods.val.wait");
            ModTools.Run(this, P, ModTools.AddArgs(P, mod.Title, vals), delegate (int code, string o, string e)
            {
                if (code != 0) { status.Text = string.Format(T.Get("mods.val.fail"), ModTools.LastLine(o, e)); return; }
                v.Value = value;
                modsSig = ModsSignature();
                status.Text = T.Get("mods.val.done");
                if (mod.Code) AskModRebuild();
            });
        }

        void RemoveMod(ModInfo mod)
        {
            if (GameRunning()) { strip.Note("nav.mods", "fail.game"); return; }
            strip.Ask("mods.rm.title", "mods.rm.text", "addon.remove", "ask.keep", delegate
            {
                try { Directory.Delete(mod.Dir, true); }
                catch (Exception e) { status.Text = string.Format(T.Get("mods.rm.fail"), e.Message); return; }
                S.V.Remove(mod.Switch); SaveQuiet();
                RebuildModsPage();
                status.Text = T.Get("mods.rm.done");
                if (mod.Code) AskModRebuild();
            }, null);
        }

        void AskModRebuild()
        {
            if (strip.Busy) { status.Text = T.Get("busy"); return; }
            strip.Ask("mods.rb.title", "mods.rb.text", "mods.rb.yes", "mods.rb.later", delegate { RunUpdate("-Mods"); }, null);
        }

        void OpenRpcs3()
        {
            if (strip.Busy) { status.Text = T.Get("busy"); return; }
            if (!File.Exists(ModTools.Script(P))) { strip.Note("nav.mods", "fail.update"); return; }
            int changed; bool code;
            using (var f = new Rpcs3Form(P)) { f.ShowDialog(this); changed = f.Changed; code = f.CodeChanged; }
            if (changed == 0) return;
            RebuildModsPage();
            status.Text = T.Get("mods.val.done");
            if (code) AskModRebuild();
        }

        void OpenCarStats()
        {
            if (strip.Busy) { status.Text = T.Get("busy"); return; }
            bool saved;
            using (var f = new CarStatsForm(P)) { f.ShowDialog(this); saved = f.Saved; }
            if (!saved) return;
            RebuildModsPage();
            status.Text = T.Get("mods.val.done");
        }

        void OpenEvents()
        {
            if (strip.Busy) { status.Text = T.Get("busy"); return; }
            bool saved;
            using (var f = new EventChangesForm(P)) { f.ShowDialog(this); saved = f.Saved; }
            if (!saved) return;
            RebuildModsPage();
            status.Text = T.Get("mods.val.done");
        }

        // ---- mods as zip files, and what each mod does on this copy of the game (scripts\mod_tool.py) ----

        // What mod_tool.py's "status" says about a mod: null = it can't tell. A conflict: another mod changes the same
        // thing (With: its folder, Name, Kind: code / data / cars / events / files, Wins: the folder of the one that wins).
        class ModConflict { public string With = "", Name = "", Kind = "", Wins = ""; }
        class ModState
        {
            public bool? Fits, Built;
            public string Mistake = "";
            public List<string> Clashes = new List<string>();
            public List<ModConflict> Conflicts = new List<ModConflict>();
        }
        readonly Dictionary<string, ModState> modState = new Dictionary<string, ModState>(StringComparer.OrdinalIgnoreCase);
        string modStateFor;      // the mod files (ModFilesSig) the states were asked for
        bool modStateHooked;
        string modEboot = "";    // this copy's EBOOT SHA-1 (mod_tool.py status), for Find mods
        List<ModInfo> modsShown = new List<ModInfo>();   // the Mods page's list, in the game's order
        ToolTip modTips;

        bool ModIsOn(ModInfo mod) { string cur = S.Get(mod.Switch); return cur == "" ? mod.Default : cur == "1"; }

        // "This mod and X both change car values, game files; X wins." per other mod that is on (and per winner),
        // and a line on game code's own rule when code is among them. "" when this mod is off.
        string ConflictNote(ModInfo mod, ModState st)
        {
            if (!ModIsOn(mod)) return "";
            var lines = new List<string>();
            bool code = false;
            var done = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
            foreach (var c in st.Conflicts)
            {
                var other = modsShown.Find(x => x.Folder.Equals(c.With, StringComparison.OrdinalIgnoreCase));
                if (other == null || !ModIsOn(other) || !done.Add(c.With + "|" + c.Wins)) continue;
                var kinds = new List<string>();
                foreach (var d in st.Conflicts)
                    if (d.With.Equals(c.With, StringComparison.OrdinalIgnoreCase) && d.Wins.Equals(c.Wins, StringComparison.OrdinalIgnoreCase))
                    {
                        string k = T.Get("mods.cf.k." + d.Kind);
                        if (!kinds.Contains(k)) kinds.Add(k);
                        if (d.Kind == "code") code = true;
                    }
                string win = c.Wins.Equals(mod.Folder, StringComparison.OrdinalIgnoreCase) ? T.Get("mods.cf.this") : other.Name;
                lines.Add(string.Format(T.Get("mods.cf.note"), other.Name, string.Join(", ", kinds.ToArray()), win));
            }
            if (lines.Count > 0 && code) lines.Add(T.Get("mods.cf.code"));
            return string.Join(" ", lines.ToArray());
        }

        // ---- the mods' order: GT5\mods\order.txt, one folder a line, top first (src/gt5_modjson.h and mod_tool.py
        // read it the same way: the folders it names, then the others in name order) ----

        string OrderFile() { return Path.Combine(P.Mods, "order.txt"); }

        List<ModInfo> OrderMods(List<ModInfo> mods)
        {
            mods.Sort(delegate (ModInfo a, ModInfo b) { return string.CompareOrdinal(a.Folder, b.Folder); });
            var list = new List<ModInfo>();
            try
            {
                if (File.Exists(OrderFile()))
                    foreach (string raw in File.ReadAllLines(OrderFile(), Encoding.UTF8))
                    {
                        string line = raw.Trim();
                        if (line == "" || line.StartsWith("#")) continue;
                        var m = mods.Find(x => !list.Contains(x) && x.Folder.Equals(line, StringComparison.OrdinalIgnoreCase));
                        if (m != null) list.Add(m);
                    }
            }
            catch { }
            foreach (var m in mods) if (!list.Contains(m)) list.Add(m);
            return list;
        }

        // The mod at i moved to `to`; order.txt written whole with the page's list (the mods the page doesn't show
        // follow in name order, as before).
        void MoveMod(int i, int to)
        {
            if (i < 0 || i >= modsShown.Count || to < 0 || to >= modsShown.Count) return;
            var list = new List<ModInfo>(modsShown);
            var m = list[i];
            list.RemoveAt(i);
            list.Insert(to, m);
            try
            {
                var sb = new StringBuilder("# The order of the mods, top first: where two mods change the same thing, the one higher up wins. The launcher's Mods page writes this file.\r\n");
                foreach (var x in list) sb.Append(x.Folder).Append("\r\n");
                File.WriteAllText(OrderFile(), sb.ToString(), new UTF8Encoding(false));
            }
            catch (Exception e) { status.Text = e.Message; return; }
            modStateFor = null;
            RebuildModsPage();
        }

        // The mods in GT5\mods and when each mod.json last changed, and when the order did (it decides who wins).
        string ModFilesSig()
        {
            var sb = new StringBuilder();
            try
            {
                if (Directory.Exists(P.Mods))
                    foreach (var d in Directory.GetDirectories(P.Mods))
                    {
                        string f = Path.Combine(d, "mod.json");
                        sb.Append('|').Append(Path.GetFileName(d)).Append(File.Exists(f) ? File.GetLastWriteTimeUtc(f).Ticks : 0);
                    }
                sb.Append("|order").Append(File.Exists(OrderFile()) ? File.GetLastWriteTimeUtc(OrderFile()).Ticks : 0);
            }
            catch { }
            return sb.ToString();
        }

        // Asks mod_tool.py once per set of mod files; when its answer has something to say, the page is made again
        // with it. It reads the game's EBOOT and looks into gt5.exe (about half a second), so never on the window's
        // thread, except for the screenshot run, which can't wait for a later answer.
        void NeedModStates()
        {
            if (!ModTools.Ready(P, ModTools.Tool(P))) return;
            var args = new List<string> { ModTools.Tool(P), "status", "--json" };
            if (Program.Screenshot)
            {
                if (modStateFor != null) return;
                modStateFor = ModFilesSig();
                int code; string o, e;
                ModTools.Exec(P, args, out code, out o, out e);
                TakeModStates(o);
                return;
            }
            if (!IsHandleCreated)
            {
                if (modStateHooked) return;
                modStateHooked = true;
                HandleCreated += delegate { BeginInvoke((MethodInvoker)NeedModStates); };
                return;
            }
            string sig = ModFilesSig();
            if (sig == modStateFor) return;
            modStateFor = sig;
            ModTools.Run(this, P, args, delegate (int code, string o, string e)
            {
                if (IsDisposed || sig != ModFilesSig()) return;
                if (TakeModStates(o)) RebuildModsPage();
            });
        }

        // True when a mod's row has something new to show.
        bool TakeModStates(string output)
        {
            var r = ModTools.Json(output);
            object o;
            if (r == null || !r.TryGetValue("mods", out o) || !(o is System.Collections.IEnumerable) || o is string) return false;
            bool had = false, any = false;
            foreach (var st in modState.Values) if (st.Mistake != "" || st.Fits == false || st.Built == false || st.Clashes.Count > 0) had = true;
            modState.Clear();
            foreach (object x in (System.Collections.IEnumerable)o)
            {
                var d = x as Dictionary<string, object>;
                if (d == null) continue;
                var st = new ModState { Mistake = ModTools.Str(d, "mistake") };
                object v;
                if (d.TryGetValue("fits", out v) && v is bool) st.Fits = (bool)v;
                if (d.TryGetValue("built", out v) && v is bool) st.Built = (bool)v;
                if (d.TryGetValue("clashes", out v) && v is System.Collections.IEnumerable && !(v is string))
                    foreach (object c in (System.Collections.IEnumerable)v) st.Clashes.Add(Convert.ToString(c, CultureInfo.InvariantCulture));
                if (d.TryGetValue("conflicts", out v) && v is System.Collections.IEnumerable && !(v is string))
                    foreach (object c in (System.Collections.IEnumerable)v)
                    {
                        var cd = c as Dictionary<string, object>;
                        if (cd == null) continue;
                        var cf = new ModConflict { With = ModTools.Str(cd, "with"), Name = ModTools.Str(cd, "name"), Kind = ModTools.Str(cd, "kind"), Wins = ModTools.Str(cd, "wins") };
                        if (cf.With != "" && cf.Kind != "") st.Conflicts.Add(cf);
                    }
                string folder = ModTools.Str(d, "folder");
                if (folder == "") continue;
                modState[folder] = st;
                if (st.Mistake != "" || st.Fits == false || st.Built == false || st.Clashes.Count > 0) any = true;
            }
            modEboot = ModTools.Str(r, "eboot");
            return any || had;
        }

        void OpenFolder(string dir)
        {
            try
            {
                Directory.CreateDirectory(dir);
                Process.Start("explorer.exe", "\"" + dir.TrimEnd('\\') + "\"");
            }
            catch (Exception e) { status.Text = e.Message; }
        }

        // Install a mod (.zip): mod_tool.py checks it against this copy of the game and puts it in GT5\mods.
        void InstallModZip()
        {
            if (strip.Busy) { status.Text = T.Get("busy"); return; }
            if (!ModTools.Ready(P, ModTools.Tool(P))) { strip.Note("nav.mods", "fail.update"); return; }
            var dlg = new OpenFileDialog { Filter = "Mod (*.zip)|*.zip", Title = T.Get("mods.add") };
            if (dlg.ShowDialog(this) != DialogResult.OK || string.IsNullOrEmpty(dlg.FileName)) return;
            InstallModZip(dlg.FileName, false);
        }

        // sha256: a zip from Find mods, which mod_tool.py checks is the file the list names before it reads it.
        void InstallModZip(string zip, bool replace, string sha256 = null)
        {
            var args = new List<string> { ModTools.Tool(P), "install", zip, "--json" };
            if (replace) args.Add("--replace");
            if (!string.IsNullOrEmpty(sha256)) { args.Add("--sha256"); args.Add(sha256); }
            status.Text = T.Get("mods.in.wait");
            ModTools.Run(this, P, args, delegate (int code, string o, string e)
            {
                var r = ModTools.Json(o);
                if (code != 0 || r == null || !ModTools.True(r, "ok"))
                {
                    if (!replace && ModTools.Str(r, "why") == "there")
                    {
                        status.Text = "";
                        strip.Ask("mods.in.rep.title", "mods.in.rep.text", "mods.in.rep.yes", "ask.keep", delegate { InstallModZip(zip, true, sha256); }, null);
                        return;
                    }
                    if (ModTools.Str(r, "why") == "hash") { status.Text = T.Get("mb.bad"); return; }
                    status.Text = ModTools.Why(r, "mods.in.f.", "mods.in.f.other", o, e);
                    return;
                }
                bool code2 = ModTools.True(r, "code");
                object fits;
                bool other = r.TryGetValue("fits", out fits) && fits is bool && !(bool)fits;
                modStateFor = null;
                RebuildModsPage();
                status.Text = T.Get(other ? "mods.in.other" : code2 ? "mods.in.code" : "mods.in.done");
                if (code2 && !other) AskModRebuild();
            });
        }

        // Share: the mod as <name>.zip. The Car stats window's mod is the port's own name (car-stats), so the zip's
        // name becomes the shared mod's.
        void ShareMod(ModInfo mod)
        {
            if (!ModTools.Ready(P, ModTools.Tool(P))) { strip.Note("nav.mods", "fail.update"); return; }
            bool own = mod.Folder.Equals("car-stats", StringComparison.OrdinalIgnoreCase) || mod.Folder.Equals("event-changes", StringComparison.OrdinalIgnoreCase);
            string ownName = "my-" + mod.Folder.ToLowerInvariant();   // the port's own names can't be a shared mod's
            var dlg = new SaveFileDialog { Filter = "Mod (*.zip)|*.zip", Title = T.Get("mods.share"), FileName = (own ? ownName : mod.Folder) + ".zip", OverwritePrompt = true };
            if (dlg.ShowDialog(this) != DialogResult.OK || string.IsNullOrEmpty(dlg.FileName)) return;
            var args = new List<string> { ModTools.Tool(P), "export", mod.Folder, dlg.FileName, "--json" };
            if (own)
            {
                var nm = new StringBuilder();
                foreach (char ch in Path.GetFileNameWithoutExtension(dlg.FileName).ToLowerInvariant())
                    nm.Append(ch >= 'a' && ch <= 'z' || ch >= '0' && ch <= '9' ? ch : '-');
                string name = nm.ToString().Trim('-');
                if (name.Length > 40) name = name.Substring(0, 40).Trim('-');
                if (name == "" || name == "car-stats" || name == "event-changes" || name == "half-rate" || name == "unlock-fps") name = ownName;
                args.Add("--as"); args.Add(name);
            }
            string file = dlg.FileName;
            ModTools.Run(this, P, args, delegate (int code, string o, string e)
            {
                var r = ModTools.Json(o);
                if (code != 0 || r == null || !ModTools.True(r, "ok")) { status.Text = ModTools.Why(r, "mods.share.f.", "mods.share.fail", o, e); return; }
                status.Text = string.Format(T.Get("mods.share.done"), Path.GetFileName(file));
                try { Process.Start("explorer.exe", "/select,\"" + file + "\""); } catch { }
            });
        }

        // ---- save backups (scripts\save_backup.py) ----

        string SaveBackupDir() { return Path.Combine(P.Gt5, "save_backups"); }

        // The newest backup's date and time as its name has them ("2026-12-04 07:43"), "" when there is none.
        string NewestSaveBackup()
        {
            try
            {
                if (!Directory.Exists(SaveBackupDir())) return "";
                string best = "";
                foreach (string f in Directory.GetFiles(SaveBackupDir(), "save-????????-??????*.zip"))
                {
                    string n = Path.GetFileName(f);
                    if (string.CompareOrdinal(n.Substring(0, 20), best == "" ? "" : best.Substring(0, 20)) > 0) best = n;
                }
                if (best == "") return "";
                string s = best.Substring(5, 15);
                return s.Substring(0, 4) + "-" + s.Substring(4, 2) + "-" + s.Substring(6, 2) + " " + s.Substring(9, 2) + ":" + s.Substring(11, 2);
            }
            catch { return ""; }
        }

        // Safe while the game runs: it only reads the save.
        void BackupSave()
        {
            if (!ModTools.Ready(P, ModTools.SaveTool(P))) { strip.Note("mods.saves", "fail.update"); return; }
            status.Text = T.Get("save.wait");
            ModTools.Run(this, P, new List<string> { ModTools.SaveTool(P), "backup", "--json" }, delegate (int code, string o, string e)
            {
                var r = ModTools.Json(o);
                if (code != 0 || r == null || !ModTools.True(r, "ok"))
                {
                    status.Text = ModTools.Str(r, "why") == "nosave" ? T.Get("save.nosave") : string.Format(T.Get("save.fail"), r != null ? ModTools.Str(r, "text") : ModTools.LastLine(o, e));
                    return;
                }
                RebuildModsPage();
                status.Text = string.Format(T.Get("save.done"), ModTools.Str(r, "name"));
            });
        }

        void RestoreSave()
        {
            if (strip.Busy) { status.Text = T.Get("busy"); return; }
            if (GameRunning() || running) { strip.Note("mods.saves", "fail.game"); return; }
            if (!ModTools.Ready(P, ModTools.SaveTool(P))) { strip.Note("mods.saves", "fail.update"); return; }
            var dlg = new OpenFileDialog { Filter = "Save backup (save-*.zip)|save-*.zip", Title = T.Get("mods.saves.restore") };
            try { if (Directory.Exists(SaveBackupDir())) dlg.InitialDirectory = SaveBackupDir(); } catch { }
            if (dlg.ShowDialog(this) != DialogResult.OK || string.IsNullOrEmpty(dlg.FileName)) return;
            string zip = dlg.FileName;
            strip.Ask("save.ask.title", "save.ask.text", "save.ask.yes", "ask.keep", delegate
            {
                if (GameRunning() || running) { strip.Note("mods.saves", "fail.game"); return; }
                status.Text = T.Get("save.r.wait");
                ModTools.Run(this, P, new List<string> { ModTools.SaveTool(P), "restore", zip, "--json" }, delegate (int code, string o, string e)
                {
                    var r = ModTools.Json(o);
                    if (code != 0 || r == null || !ModTools.True(r, "ok"))
                    {
                        string why = ModTools.Str(r, "why");
                        status.Text = why == "notbackup" ? T.Get("save.r.notbackup") : why == "othergame" ? T.Get("save.r.other") : why == "game" ? T.Get("fail.game")
                                    : string.Format(T.Get("save.r.fail"), r != null ? ModTools.Str(r, "text") : ModTools.LastLine(o, e));
                        return;
                    }
                    RebuildModsPage();
                    status.Text = string.Format(T.Get("save.r.done"), ModTools.Str(r, "kept"));
                });
            }, null);
        }

        // Credits and levels (scripts\save_edit.py). The window backs the save up before it changes it, so the
        // page is drawn again afterwards: its line names the newest backup.
        void OpenSaveEdit()
        {
            if (strip.Busy) { status.Text = T.Get("busy"); return; }
            if (GameRunning() || running) { strip.Note("mods.saves", "fail.game"); return; }
            if (!ModTools.Ready(P, ModTools.SaveEditTool(P))) { strip.Note("mods.saves", "fail.update"); return; }
            using (var f = new SaveEditForm(P, GameRunning)) f.ShowDialog(this);
            RebuildModsPage();
        }

        // Garage and gifts (scripts\save_edit.py): the same checks as Credits and levels.
        void OpenGarage()
        {
            if (strip.Busy) { status.Text = T.Get("busy"); return; }
            if (GameRunning() || running) { strip.Note("mods.saves", "fail.game"); return; }
            if (!ModTools.Ready(P, ModTools.SaveEditTool(P))) { strip.Note("mods.saves", "fail.update"); return; }
            using (var f = new GarageForm(P, GameRunning)) f.ShowDialog(this);
            RebuildModsPage();
        }

        // Licences (scripts\save_edit.py): the same checks as Credits and levels.
        void OpenLicences()
        {
            if (strip.Busy) { status.Text = T.Get("busy"); return; }
            if (GameRunning() || running) { strip.Note("mods.saves", "fail.game"); return; }
            if (!ModTools.Ready(P, ModTools.SaveEditTool(P))) { strip.Note("mods.saves", "fail.update"); return; }
            using (var f = new LicencesForm(P, GameRunning)) f.ShowDialog(this);
            RebuildModsPage();
        }

        // B-Spec drivers (scripts\save_edit.py): the same checks as Credits and levels.
        void OpenDrivers()
        {
            if (strip.Busy) { status.Text = T.Get("busy"); return; }
            if (GameRunning() || running) { strip.Note("mods.saves", "fail.game"); return; }
            if (!ModTools.Ready(P, ModTools.SaveEditTool(P))) { strip.Note("mods.saves", "fail.update"); return; }
            using (var f = new DriversForm(P, GameRunning)) f.ShowDialog(this);
            RebuildModsPage();
        }

        // Find mods: the shared mods' list, downloaded when the player asks; a mod picked there is downloaded and checked
        // by the window, then installed here as Install a mod (.zip) installs one (with its SHA-256, which mod_tool.py
        // checks again before it reads the zip).
        void OpenModBrowser()
        {
            if (strip.Busy) { status.Text = T.Get("busy"); return; }
            if (!ModTools.Ready(P, ModTools.Tool(P))) { strip.Note("nav.mods", "fail.update"); return; }
            string zip = null, sha = null;
            using (var f = new ModBrowserForm(P, modEboot)) { f.ShowDialog(this); zip = f.Zip; sha = f.Sha256; }
            if (!string.IsNullOrEmpty(zip) && File.Exists(zip)) InstallModZip(zip, false, sha);
        }

        // Profile pictures of the player's own (the game may be running: it reads them again in GT Mode).
        void OpenProfilePics()
        {
            using (var f = new ProfilePicsForm(P)) f.ShowDialog(this);
        }

        void OpenTracks()
        {
            using (var f = new TracksForm(P, GameRunning)) f.ShowDialog(this);
        }

        void OpenGhosts()
        {
            using (var f = new GhostsForm(P, GameRunning)) f.ShowDialog(this);
        }

        // GT5 Course Maker, with this install's GT5 folder (where the game's save and track helper are).
        void OpenCourseMaker()
        {
            string exe = Path.Combine(AppDomain.CurrentDomain.BaseDirectory, "GT5CourseMaker.exe");
            if (!File.Exists(exe)) { MessageBox.Show(this, T.Get("mods.coursemaker.none"), "GT5"); return; }
            try
            {
                var psi = new ProcessStartInfo(exe, "--game \"" + P.Gt5.TrimEnd('\\') + "\"") { UseShellExecute = false, WorkingDirectory = P.Root };
                Process.Start(psi);
            }
            catch (Exception e) { MessageBox.Show(this, e.Message, "GT5"); }
        }

        // The Master Mod's Debug Cam add-on (its zip has it beside the mod, as Debug_Cam_Addon; the mod's own guide puts it
        // on after the mod). install_mod.ps1 -Addon puts it on and keeps the mod's files it replaces; -Off puts them back.
        // "" when it isn't offered (no Master Mod, or its files aren't here), else "on" / "off". zip: the Master Mod's own
        // zip in downloads\mods (master_mod.ps1 keeps it there), for a mod installed before install_mod.ps1 kept add-ons.
        const string DebugCam = "Debug_Cam_Addon";
        string dcamZipChecked; bool dcamZipHas;
        string DebugCamState(out string zip)
        {
            zip = null;
            try
            {
                string games = Path.Combine(P.Gt5, "hdd0", "game");
                if (!Directory.Exists(games)) return "";
                foreach (string g in Directory.GetDirectories(games))
                {
                    string usr = Path.Combine(g, "USRDIR"), f = Path.Combine(usr, "mod_installed.txt");
                    if (!File.Exists(f)) continue;
                    string mod = "";
                    foreach (string l in File.ReadAllLines(f)) if (l.StartsWith("mod: ")) { mod = l.Substring(5).Trim(); break; }
                    if (mod.IndexOf("Master_Mod", StringComparison.OrdinalIgnoreCase) < 0) return "";
                    string on = Path.Combine(usr, "addon_installed.txt");
                    if (File.Exists(on) && Array.IndexOf(File.ReadAllLines(on), "addon: " + DebugCam) >= 0) return "on";
                    string kept = Path.Combine(usr, "mod_addons", DebugCam);
                    if (File.Exists(Path.Combine(kept, "from.txt")) && Directory.Exists(Path.Combine(kept, "PDIPFS")) &&
                        Directory.GetFiles(Path.Combine(kept, "PDIPFS"), "*", SearchOption.AllDirectories).Length > 0) return "off";
                    string z = Path.Combine(P.Root ?? P.Gt5, "downloads", "mods", mod + ".zip");
                    if (mod.IndexOfAny(Path.GetInvalidFileNameChars()) >= 0 || !File.Exists(z)) return "";
                    // The zip's list of files, read once per zip (it is about 400 MB; only its directory is read).
                    string sig = z + "|" + File.GetLastWriteTimeUtc(z).Ticks;
                    if (sig != dcamZipChecked)
                    {
                        dcamZipChecked = sig; dcamZipHas = false;
                        var names = MiniZip.Names(z);
                        if (names != null) foreach (string n in names) if (n.StartsWith(DebugCam + "/PDIPFS/") && !n.EndsWith("/")) { dcamZipHas = true; break; }
                    }
                    if (!dcamZipHas) return "";
                    zip = z;
                    return "off";
                }
            }
            catch { }
            return "";
        }

        void SetDebugCam(bool on, string zip, CheckBox c)
        {
            Action undo = delegate { comboQuiet = true; c.Checked = !on; comboQuiet = false; };
            if (strip.Busy) { status.Text = T.Get("busy"); undo(); return; }
            if (GameRunning() || running) { strip.Note("help.mm", "fail.game"); undo(); return; }
            if (!File.Exists(ModScript())) { strip.Note("help.mm", "fail.update"); undo(); return; }
            var j = new HelperJob { TitleKey = on ? "dcam.title" : "dcam.rtitle", StartKey = on ? "st.install" : "st.remove", Script = ModScript(),
                                    Log = "install_mod-addon", DoneKey = on ? "dcam.on" : "dcam.off" };
            j.Args.Add("-Addon"); j.Args.Add(DebugCam);
            if (!on) j.Args.Add("-Off");
            else if (zip != null) { j.Args.Add("-Zip"); j.Args.Add(zip); }
            j.Ended = delegate (bool ok)
            {
                status.Text = T.Get(ok ? (on ? "dcam.on" : "dcam.off") : "dcam.fail");
                RebuildModsPage();
            };
            StartJob(j);
        }

        // The Mods page made again in its place (after a mod came or went), the others left as they are.
        void RebuildModsPage()
        {
            Panel old;
            if (!pages.TryGetValue("nav.mods", out old)) return;
            int sy = old.AutoScrollPosition.Y;
            rows.Remove("PS3_TEX_DUMP");   // the page's one settings row: made again with the page
            var np = BuildModsPage();
            foreach (Control c in np.Controls) builtTop[c] = c.Top;
            np.Dock = DockStyle.Fill; np.Visible = old.Visible;
            np.HorizontalScroll.Maximum = 0; np.HorizontalScroll.Visible = false;
            np.AutoScroll = true;
            DarkScroll(np);
            int i = content.Controls.GetChildIndex(old);
            content.Controls.Add(np);
            content.Controls.SetChildIndex(np, i);
            pages["nav.mods"] = np;
            content.Controls.Remove(old);
            old.Dispose();
            ApplyRows();
            np.AutoScrollPosition = new Point(0, -sy);
        }

        // What the Mods page shows, in a few words: when it differs from the page's, the page is made again.
        string ModsSignature()
        {
            var sb = new StringBuilder(GameFileModName());
            string dcZip;
            sb.Append("|dcam ").Append(DebugCamState(out dcZip));
            try
            {
                if (Directory.Exists(P.Mods))
                    foreach (var d in Directory.GetDirectories(P.Mods))
                    {
                        string f = Path.Combine(d, "mod.json");
                        sb.Append('|').Append(Path.GetFileName(d)).Append(File.Exists(f) ? File.GetLastWriteTimeUtc(f).Ticks : 0);
                    }
                sb.Append("|order").Append(File.Exists(OrderFile()) ? File.GetLastWriteTimeUtc(OrderFile()).Ticks : 0);
            }
            catch { }
            foreach (var pk in TexturePacks()) sb.Append('|').Append(pk[0]).Append(pk[1]);
            sb.Append("|save ").Append(NewestSaveBackup());
            return sb.ToString();
        }

        // The mod for the game's files that is installed (install_mod.ps1's list in the update data), "" when none.
        string GameFileModName()
        {
            try
            {
                string games = Path.Combine(P.Gt5, "hdd0", "game");
                if (Directory.Exists(games))
                    foreach (string g in Directory.GetDirectories(games))
                    {
                        string f = Path.Combine(g, "USRDIR", "mod_installed.txt");
                        if (!File.Exists(f)) continue;
                        foreach (string l in File.ReadAllLines(f))
                            if (l.StartsWith("mod:")) return l.Substring(4).Trim().Replace('_', ' ');
                        return "?";
                    }
            }
            catch { }
            return "";
        }

        string TexDir(string sub) { return Path.Combine(P.Gt5, "textures", sub); }

        // [name, "1" used / "0" kept but not used]
        List<string[]> TexturePacks()
        {
            var l = new List<string[]>();
            foreach (var sub in new[] { "replace", "off" })
            {
                try
                {
                    if (Directory.Exists(TexDir(sub)))
                        foreach (var d in Directory.GetDirectories(TexDir(sub))) l.Add(new[] { Path.GetFileName(d), sub == "replace" ? "1" : "0" });
                }
                catch { }
            }
            l.Sort(delegate (string[] a, string[] b) { return string.Compare(a[0], b[0], StringComparison.OrdinalIgnoreCase); });
            return l;
        }

        void SetTexturePack(string name, bool on, CheckBox c)
        {
            string from = Path.Combine(TexDir(on ? "off" : "replace"), name), to = Path.Combine(TexDir(on ? "replace" : "off"), name);
            try
            {
                Directory.CreateDirectory(Path.GetDirectoryName(to));
                Directory.Move(from, to);
                status.Text = T.Get(on ? "tex.on" : "tex.off");
            }
            catch (Exception e)
            {
                status.Text = string.Format(T.Get("tex.fail"), e.Message);
                comboQuiet = true; c.Checked = !on; comboQuiet = false;
            }
            modsSig = ModsSignature();
        }

        void AddTexturePack()
        {
            if (strip.Busy) { status.Text = T.Get("busy"); return; }
            string script = Path.Combine(P.Gt5, "scripts", "add_texpack.ps1");
            if (!File.Exists(script)) { strip.Note("nav.mods", "fail.update"); return; }
            var dlg = new OpenFileDialog { Filter = "Texture pack (*.zip)|*.zip", Title = T.Get("mods.tex.add") };
            if (dlg.ShowDialog(this) != DialogResult.OK || string.IsNullOrEmpty(dlg.FileName)) return;
            var j = new HelperJob { TitleKey = "tex.title", Script = script, Log = "add_texpack", DoneKey = "tex.done", AutoHide = false };
            j.Args.Add(dlg.FileName);
            j.Explain = delegate (string l, bool worked)
            {
                if (worked) return null;
                if (l.StartsWith("This zip has no texture files")) return "tex.f.none";
                if (l.StartsWith("A pack named")) return "tex.f.there";
                return null;
            };
            j.Ended = delegate (bool ok) { RebuildModsPage(); status.Text = T.Get(ok ? "tex.done" : "tex.notdone"); };
            StartJob(j);
        }

        void OpenTextureFolder()
        {
            try
            {
                Directory.CreateDirectory(TexDir("replace"));
                Process.Start("explorer.exe", "\"" + TexDir("replace") + "\"");
            }
            catch (Exception e) { status.Text = e.Message; }
        }

        List<ModInfo> LoadMods()
        {
            var list = new List<ModInfo>();
            try
            {
                if (!Directory.Exists(P.Mods)) return list;
                var js = new JavaScriptSerializer();
                foreach (var dir in Directory.GetDirectories(P.Mods))
                {
                    string f = Path.Combine(dir, "mod.json");
                    if (!File.Exists(f)) continue;
                    try
                    {
                        var d = js.Deserialize<Dictionary<string, object>>(File.ReadAllText(f));
                        object o;
                        string name = d.TryGetValue("name", out o) && o != null ? o.ToString() : Path.GetFileName(dir);
                        if (name.Equals("unlock-fps", StringComparison.OrdinalIgnoreCase)) continue;
                        // half-rate is the Frame rate setting's 30 (Display page; the game switches it while it runs).
                        if (name.Equals("half-rate", StringComparison.OrdinalIgnoreCase)) continue;
                        // The ones the port ships have a few words of their own; another shows its name (its own
                        // description is for MODDING.md readers, not a row's caption).
                        string label = T.Get("mod." + name.ToLowerInvariant());
                        var m = new ModInfo { Name = label != "mod." + name.ToLowerInvariant() ? label : name, Description = "" };
                        m.Default = d.TryGetValue("default", out o) && o is bool && (bool)o;
                        m.Switch = "GT5_MOD_" + name.Replace("-", "_").ToUpperInvariant();
                        m.Dir = dir; m.Folder = Path.GetFileName(dir);
                        m.Source = ModTools.Str(d, "source"); m.Title = ModTools.Str(d, "title"); m.Author = ModTools.Str(d, "author");
                        m.Version = ModTools.Str(d, "version");
                        // Its maker's own words, for a mod that isn't the port's or an RPCS3 patch (those have theirs).
                        if (label == "mod." + name.ToLowerInvariant() && m.Source != "rpcs3")
                        {
                            m.Description = ModTools.Str(d, "description");
                            if (m.Description.Length > 300) m.Description = m.Description.Substring(0, 300).TrimEnd() + "...";
                            if (m.Author.Length > 60) m.Author = m.Author.Substring(0, 60);
                            if (m.Version.Length > 20) m.Version = m.Version.Substring(0, 20);
                        }
                        else if (m.Source != "rpcs3") { m.Author = ""; m.Version = ""; }
                        m.Code = ModTools.Has(d, "patches"); m.Data = ModTools.Has(d, "data"); m.Cars = d.ContainsKey("cars"); m.Events = d.ContainsKey("events");
                        try { m.Files = Directory.Exists(Path.Combine(dir, "files")) && Directory.GetFiles(Path.Combine(dir, "files"), "*", SearchOption.AllDirectories).Length > 0; }
                        catch { m.Files = false; }
                        if (m.Source == "rpcs3" && m.Title != "") m.Name = m.Title;
                        m.Values = ModValue.ListFrom(d);
                        list.Add(m);
                    }
                    catch { }
                }
            }
            catch { }
            return list;
        }

        Panel BuildUpdatesPage()
        {
            var p = NewPage(); int y = 0;
            y = AddHeading(p, T.Get("nav.updates"), y);
            y = AddUpdatedLine(p, y);   // [updated] after an update: "Updated to vX. What changed"
            installedLabel = new Label { AutoSize = true, Location = new Point(0, y), ForeColor = Look.Text, Font = Look.F(10.5f, FontStyle.Regular) };
            latestLabel = new Label { AutoSize = true, Location = new Point(0, y + 28), ForeColor = Look.Text, Font = Look.F(10.5f, FontStyle.Regular) };
            p.Controls.Add(installedLabel); p.Controls.Add(latestLabel);
            y += 66;
            var check = new FlatButton(T.Get("upd.check"), Look.Panel, Look.NavHot) { Location = new Point(0, y), Size = new Size(150, 38) };
            check.Click += delegate { CheckForUpdates(true); };
            updateButton = new FlatButton(T.Get("upd.now"), Look.Blue, Color.FromArgb(90, 160, 240)) { Location = new Point(162, y), Size = new Size(170, 38), Font = Look.F(10.5f, FontStyle.Bold) };
            updateButton.Click += delegate { RunUpdate(null); };
            p.Controls.Add(check); p.Controls.Add(updateButton);
            // The test build, right beside Update now: greyed while there is none newer than the release.
            testButton = new FlatButton(T.Get("upd.test.none"), Look.Panel, Look.NavHot) { Location = new Point(344, y), Size = new Size(240, 38), Font = Look.F(10.5f, FontStyle.Bold) };
            testButton.Click += delegate { AskTestBuild(); };
            p.Controls.Add(testButton);
            y += 46;
            testLabel = new Label { AutoSize = false, Location = new Point(0, y), Size = new Size(700, 40), ForeColor = Look.Dim, Font = Look.F(9.5f, FontStyle.Regular), Text = T.Get("upd.test.line.none") };
            p.Controls.Add(testLabel);
            y += 44;
            // The update channel: which release Update now gives (.gt5\channel.txt; none = Newest, every release).
            p.Controls.Add(new Label { Text = T.Get("upd.chan"), AutoSize = true, Location = new Point(0, y + 4), ForeColor = Look.Text, Font = Look.F(10.5f, FontStyle.Regular) });
            chanCombo = new ComboBox { DropDownStyle = ComboBoxStyle.DropDownList, FlatStyle = FlatStyle.Flat, BackColor = Look.Panel, ForeColor = Look.Text,
                                       Location = new Point(130, y), Width = 380, DrawMode = DrawMode.OwnerDrawFixed, ItemHeight = 22 };
            chanCombo.DrawItem += DrawDarkItem;
            WheelScrollsPage(chanCombo);
            chanCombo.Items.Add(new Choice("test", T.Get("upd.chan.test")));
            chanCombo.Items.Add(new Choice("weekly", T.Get("upd.chan.weekly")));
            chanCombo.Items.Add(new Choice("stable", T.Get("upd.chan.stable")));
            chanQuiet = true;
            string mine = P.Channel();
            for (int i = 0; i < chanCombo.Items.Count; i++) if (((Choice)chanCombo.Items[i]).Value == mine) chanCombo.SelectedIndex = i;
            chanQuiet = false;
            chanCombo.SelectedIndexChanged += delegate { if (!chanQuiet) ChannelChosen(((Choice)chanCombo.SelectedItem).Value); };
            p.Controls.Add(chanCombo);
            y += 34;
            chanLine = new Label { AutoSize = false, Location = new Point(0, y), Size = new Size(700, 40), ForeColor = Look.Dim, Font = Look.F(9.5f, FontStyle.Regular), Text = T.Get("upd.chan.help") };
            p.Controls.Add(chanLine);
            y += 44;
            // Back to the version this install had before (update.ps1 -Back): only while there is one to go back to.
            backButton = new FlatButton("", Look.Panel, Look.NavHot) { Location = new Point(0, y), Size = new Size(240, 34), Font = Look.F(10f, FontStyle.Regular), Visible = false };
            backButton.Click += delegate { AskGoBack(); };
            backLine = new Label { AutoSize = false, Location = new Point(252, y), Size = new Size(448, 34), ForeColor = Look.Dim, Font = Look.F(9.5f, FontStyle.Regular), TextAlign = ContentAlignment.MiddleLeft, Visible = false };
            p.Controls.Add(backButton); p.Controls.Add(backLine);
            y += 44;
            p.Controls.Add(new Label { Text = T.Get("upd.notes"), AutoSize = true, Location = new Point(0, y + 4), Font = Look.F(10.5f, FontStyle.Bold), ForeColor = Look.Text });
            // Which notes the box shows: the release's or the test build's (only while there is a test build to show).
            notesRelBtn = new FlatButton("", Look.NavHot, Look.NavHot) { Location = new Point(130, y), Size = new Size(170, 28), Font = Look.F(9f, FontStyle.Regular), Visible = false };
            notesTestBtn = new FlatButton("", Look.Panel, Look.NavHot) { Location = new Point(306, y), Size = new Size(170, 28), Font = Look.F(9f, FontStyle.Regular), Visible = false };
            notesRelBtn.Click += delegate { ShowNotes(false); };
            notesTestBtn.Click += delegate { ShowNotes(true); };
            p.Controls.Add(notesRelBtn); p.Controls.Add(notesTestBtn);
            notes = new TextBox { Multiline = true, ReadOnly = true, ScrollBars = ScrollBars.Vertical, BackColor = Look.Panel, ForeColor = Look.Text, BorderStyle = BorderStyle.None, Location = new Point(0, y + 32), Size = new Size(700, 170), Font = Look.F(9f, FontStyle.Regular) };
            p.Controls.Add(notes);
            SetUpdateButton(UpdateWanted());
            SetTestButton();
            SetChannelLine();
            SetBackButton();
            // The release notes take the room the window gives them (at least as before).
            var nb = notes;
            p.Resize += delegate
            {
                if (nb.IsDisposed) return;
                nb.Width = Math.Min(1100, Math.Max(700, p.ClientSize.Width - 4));   // wider than that is hard to read
                if (testLabel != null && !testLabel.IsDisposed) testLabel.Width = nb.Width;
                if (chanLine != null && !chanLine.IsDisposed) chanLine.Width = nb.Width;
                nb.Height = Math.Max(170, p.ClientSize.Height - (nb.Top - p.AutoScrollPosition.Y) - 8);
            };
            return p;
        }

        // [updated] After an update, one calm line at the top of the Updates page for three days: "Updated to vX.", What
        // changed (the notes of each release since the version before, in the notes box; GitHub's page of vX while the
        // update check has not read them) and, when those notes say something was not tried here (the words
        // feedback\needs_tester.py looks for: "Not tried", "To be confirmed by players", ...), What needs a tester: just
        // those sentences. No pop-up. The launcher keeps the version it last ran with (.gt5\launcher-seen.txt); a newer
        // one found there is an update from it (.gt5\updated.txt: to, from, when). The first launcher with this line takes
        // the kept build's version (.gt5\previous.txt) as the one before when version.txt was written in those three days.
        static readonly Regex Untried = new Regex(@"\b(not (?:yet )?tried|not raced|to be confirmed|untested|not checked|not seen in a race)\b", RegexOptions.IgnoreCase);
        static readonly Regex ItemTitle = new Regex(@"^(?!- )[^\x00-\x7f]\S*\s+\*\*(.+?)\*\*");
        bool updNoted;
        string updTo = "", updFrom = "", updNotes = "";
        List<string> updUntried = new List<string>();
        LinkLabel updLine;

        void NoteUpdate()
        {
            try
            {
                string inst = P.InstalledVersion();
                if (!Regex.IsMatch(inst, @"^v\d+\.\d+\.\d+$")) return;   // a release (not a test or development build)
                string dir = Path.GetDirectoryName(P.VersionFile);
                string seenFile = Path.Combine(dir, "launcher-seen.txt"), updFile = Path.Combine(dir, "updated.txt");
                string seen = File.Exists(seenFile) ? File.ReadAllText(seenFile).Trim() : "";
                if (seen == "")
                {
                    bool ready;
                    string kept = P.KeptVersion(out ready);
                    if (kept != "" && (DateTime.UtcNow - File.GetLastWriteTimeUtc(P.VersionFile)).TotalDays <= 3) seen = kept;
                }
                if (!Program.Screenshot && seen != inst)
                {
                    if (seen != "" && Newer(inst, seen))
                        File.WriteAllText(updFile, inst + "\t" + seen + "\t" + DateTime.UtcNow.ToString("o", CultureInfo.InvariantCulture) + "\r\n", Encoding.ASCII);
                    File.WriteAllText(seenFile, inst + "\r\n", Encoding.ASCII);
                }
                if (!File.Exists(updFile)) return;
                string[] f = File.ReadAllText(updFile).Trim().Split('\t');
                DateTime when;
                if (f.Length < 3 || f[0] != inst || !DateTime.TryParse(f[2], CultureInfo.InvariantCulture, DateTimeStyles.RoundtripKind, out when)) return;
                if ((DateTime.UtcNow - when.ToUniversalTime()).TotalDays > 3) return;
                updTo = inst; updFrom = f[1];
            }
            catch { }
        }

        int AddUpdatedLine(Panel p, int y)
        {
            if (!updNoted) { updNoted = true; NoteUpdate(); }
            updLine = null;
            if (updTo == "") return y;
            // Sized by hand, as the add-on notes: a LinkLabel's own AutoSize cuts Chinese short.
            updLine = new LinkLabel
            {
                AutoSize = false, Size = new Size(700, 24), Location = new Point(0, y), ForeColor = Look.Text, Font = Look.F(10.5f, FontStyle.Regular),
                LinkColor = Look.Blue, ActiveLinkColor = Color.FromArgb(120, 190, 255), VisitedLinkColor = Look.Blue, LinkBehavior = LinkBehavior.HoverUnderline
            };
            updLine.LinkClicked += delegate(object s, LinkLabelLinkClickedEventArgs e) { ShowUpdateNotes((e.Link.LinkData as string) == "tester"); };
            p.Controls.Add(updLine);
            SetUpdatedLine();
            return y + 32;
        }

        void SetUpdatedLine()
        {
            if (updLine == null || updLine.IsDisposed) return;
            string a = string.Format(T.Get("upd.updated"), updTo), b = T.Get("upd.whatchanged"), c = T.Get("upd.tester");
            string text = a + "   " + b + (updUntried.Count > 0 ? "   ·   " + c : "");
            updLine.Text = text;
            updLine.Links.Clear();
            updLine.Links.Add(a.Length + 3, b.Length, "changed");
            if (updUntried.Count > 0) updLine.Links.Add(text.Length - c.Length, c.Length, "tester");
        }

        // From the update check's list (tag, notes, date; newest first): the releases after the one before the update, up
        // to the one installed (only that one when the one before was no release).
        void NoteUpdateNotes(List<string[]> rels)
        {
            if (updTo == "") return;
            bool fromKnown = ParseVersion(updFrom) != null;
            var sb = new StringBuilder();
            var untried = new List<string>();
            foreach (var r in rels)
            {
                if (Newer(r[0], updTo) || !(fromKnown ? Newer(r[0], updFrom) : r[0] == updTo)) continue;
                DateTime d;
                string day = DateTime.TryParse(r[2], CultureInfo.InvariantCulture, DateTimeStyles.AdjustToUniversal, out d) ? "  (" + d.ToString("d MMM yyyy", CultureInfo.InvariantCulture) + ")" : "";
                if (sb.Length > 0) sb.Append("\r\n\r\n\r\n");
                sb.Append(r[0] + day + "\r\n\r\n" + PlainText(r[1]));
                foreach (string u in UntriedSentences(r[0], r[1])) if (!untried.Contains(u)) untried.Add(u);
            }
            updNotes = sb.ToString();
            updUntried = untried;
            SetUpdatedLine();
        }

        // A release's sentences that say something was not tried here, each with its item's title: "• Title: sentence (vX)".
        internal static List<string> UntriedSentences(string tag, string md)
        {
            var out1 = new List<string>();
            string title = "";
            foreach (string raw in (md ?? "").Replace("\r\n", "\n").Split('\n'))
            {
                string l = raw.Trim();
                Match m = ItemTitle.Match(l);
                if (m.Success) title = m.Groups[1].Value.Trim();
                else if (l != "" && !l.StartsWith("- ")) title = "";   // a paragraph of the day ("Checked here: ..."), not of an item
                if (!Untried.IsMatch(l)) continue;
                var parts = new List<string>();
                foreach (string sen in Regex.Split(l.StartsWith("- ") ? l.Substring(2) : l, @"(?<=[.!?])\s+"))
                    if (Untried.IsMatch(sen)) parts.Add(sen.Trim());
                string item = "• " + (title != "" ? PlainText(title) + ": " : "") + PlainText(string.Join(" ", parts.ToArray())) + "  (" + tag + ")";
                if (!out1.Contains(item)) out1.Add(item);
            }
            return out1;
        }

        void ShowUpdateNotes(bool tester)
        {
            if (!tester && updNotes == "")
            {
                try { Process.Start(new ProcessStartInfo("https://github.com/MormonFTP-hub/gt5-recomp/releases/tag/" + updTo) { UseShellExecute = true }); } catch { }
                return;
            }
            if (notes == null || notes.IsDisposed) return;
            notes.Text = tester ? T.Get("upd.tester.intro") + "\r\n\r\n" + string.Join("\r\n\r\n", updUntried.ToArray()) : updNotes;
            if (notesRelBtn != null && notesRelBtn.Visible)   // neither tab is what the box shows now
            {
                notesRelBtn.Normal = notesRelBtn.BackColor = notesTestBtn.Normal = notesTestBtn.BackColor = Look.Bg;
                notesRelBtn.ForeColor = notesTestBtn.ForeColor = Look.Dim;
            }
            var pg = notes.Parent as ScrollableControl;
            if (pg != null) pg.ScrollControlIntoView(notes);
        }

        // The game stopped at its start because it was built for a processor with more than this PC's has (the install
        // folder moved here from another PC; src/gt5_cpuguard.c, exit code 22): Update now builds it again for this one,
        // and stays on until it has (update.ps1 sees the same line in play.err). Asked once, right after that start.
        bool cpuBuild;
        void CpuNeedsBuild(int what, bool ask)
        {
            if (what == 2) { status.Text = T.Get("cpu.old"); return; }
            cpuBuild = true;
            status.Text = T.Get("cpu.status");
            SetUpdateButton(UpdateWanted());
            if (ask) strip.Ask("cpu.ask", "cpu.text", "upd.now", "ask.notnow", delegate { if (!GameRunning() && !running) RunUpdate(null); }, null);
        }

        // The last update was stopped while it converted or built the game (the window closed, the PC went off, a build
        // error): the folder already carries the new version's name, with the old game in it. update.ps1 leaves a note
        // (.gt5\build-pending.txt) from the start of that work until the build is done; while it is there, Update now
        // stays on and finishes the job.
        static bool BuildPending(Paths p) { try { return File.Exists(Path.Combine(p.Root, ".gt5", "build-pending.txt")); } catch { return false; } }
        void UpdateUnfinished()
        {
            cpuBuild = true;
            status.Text = T.Get("upd.unfinished");
            SetUpdateButton(UpdateWanted());
        }

        // Update now is the blue button to press only when a newer release is there (or the game has to be built for
        // this PC's processor, CpuNeedsBuild, or the last update didn't finish, UpdateUnfinished); otherwise it is greyed. On a test build it always takes the copy back to
        // the release: "Back to the release" while no newer release is out.
        void SetUpdateButton(bool newer)
        {
            if (updateButton == null || updateButton.IsDisposed) return;
            bool test = OnTestBuild();
            bool on = newer || test || cpuBuild;
            updateButton.Text = test && !newer ? T.Get("upd.back") : T.Get("upd.now");
            updateButton.Enabled = on;
            updateButton.Normal = on ? Look.Blue : Look.Panel;
            updateButton.BackColor = updateButton.Normal;
            updateButton.ForeColor = on ? Look.Text : Look.Dim;
        }

        // Update now has something to give: the channel's release is newer than the one installed, or the installed
        // one was taken back (channels.json "pulled") and the channel gives another. A channel behind the installed
        // release (Weekly chosen while on a newer one) gives nothing until it catches up, as update.ps1 does.
        bool UpdateWanted()
        {
            if (latestTag == "") return false;
            string inst = P.InstalledVersion();
            return Newer(latestTag, inst) || (chanPulled.Contains(inst) && !string.Equals(latestTag, inst, StringComparison.OrdinalIgnoreCase));
        }

        // The line under the channel row: the release each channel gives (once read), and a release taken back.
        void SetChannelLine()
        {
            if (chanLine == null || chanLine.IsDisposed) return;
            string inst = P.InstalledVersion();
            if (chanTags == null) { chanLine.Text = T.Get("upd.chan.help"); chanLine.ForeColor = Look.Dim; return; }
            string s = string.Format(T.Get("upd.chan.line"), chanTags["stable"], chanTags["weekly"], chanTags["test"]);
            bool pulled = chanPulled.Contains(inst) && latestTag != "" && latestTag != inst;
            if (pulled) s += "\n" + string.Format(T.Get("upd.pulled"), inst, latestTag);
            chanLine.Text = s;
            chanLine.ForeColor = pulled ? Look.Text : Look.Dim;
        }

        // A channel picked: kept in .gt5\channel.txt for Update now and update.ps1. When its release is older than the
        // one installed, one question: go there now (update.ps1 -Channel), or stay until the channel catches up.
        void ChannelChosen(string ch)
        {
            try { Directory.CreateDirectory(Path.GetDirectoryName(P.ChannelFile)); File.WriteAllText(P.ChannelFile, ch + "\r\n", Encoding.ASCII); }
            catch { status.Text = T.Get("upd.chan.notsaved"); return; }
            if (chanTags == null) { chanAskAfter = ch; CheckForUpdates(false); return; }   // asked when the check is back
            latestTag = chanTags[ch];
            SetUpdateButton(UpdateWanted());
            SetChannelLine();
            CheckForUpdates(false);   // the badge, the notes and the line follow
            AskChannelMove(ch);
        }
        string chanAskAfter;
        void AskChannelMove(string ch)
        {
            if (chanTags == null || ch != P.Channel()) return;
            string want = chanTags[ch], inst = P.InstalledVersion();
            if (want == "" || !Newer(inst, want) || OnTestBuild()) return;
            strip.Ask(string.Format(T.Get("upd.chan.ask"), want), string.Format(T.Get("upd.chan.ask.text"), want, inst), "upd.chan.ask.yes", "upd.chan.ask.no",
                      delegate { if (!GameRunning() && !running) RunUpdate("-Channel " + ch); }, null);
        }

        // "Back to <version>": the version this install had before. update.ps1 kept its build (.gt5\previous.txt), so
        // going back takes seconds; when that build no longer fits, it is built again, and the question says so.
        void SetBackButton()
        {
            if (backButton == null || backButton.IsDisposed) return;
            bool ready;
            string kept = P.KeptVersion(out ready), inst = P.InstalledVersion();
            bool show = kept != "" && inst != "" && !string.Equals(kept, inst, StringComparison.OrdinalIgnoreCase) && !Newer(kept, inst);
            backButton.Visible = backLine.Visible = show;
            if (!show) return;
            backButton.Text = string.Format(T.Get("upd.goback"), kept);
            backLine.Text = T.Get(ready ? "upd.goback.line" : "upd.goback.slow");
        }

        void AskGoBack()
        {
            if (strip.Busy) { status.Text = T.Get("busy"); return; }
            if (GameRunning() || running) { strip.Note("upd.now", "upd.running"); return; }
            bool ready;
            string kept = P.KeptVersion(out ready);
            if (kept == "") return;
            strip.Ask(string.Format(T.Get("upd.goback.ask"), kept), string.Format(T.Get(ready ? "upd.goback.ask.text" : "upd.goback.ask.slow"), kept),
                      "upd.goback.yes", "ask.notnow", delegate { if (!GameRunning() && !running) RunUpdate("-Back"); }, null);
        }

        // update.ps1 names a test build by its pre-release's tag (test-build-<n>, which ship-test.ps1 puts on it).
        bool OnTestBuild() { return P.InstalledVersion().StartsWith("test-build-", StringComparison.OrdinalIgnoreCase); }
        static string TestNumber(string tag) { return Regex.Replace(tag ?? "", "^test-build-", "", RegexOptions.IgnoreCase); }

        // The test build's button and line: amber while a test build newer than the release is there to try (or, on a
        // test build, a newer one); otherwise greyed, and the line says so.
        void SetTestButton()
        {
            if (testButton == null || testButton.IsDisposed) return;
            bool test = OnTestBuild();
            string inst = P.InstalledVersion(), n = TestNumber(testTag);
            bool offer = testNewer && !(test && string.Equals(inst, testTag, StringComparison.OrdinalIgnoreCase));
            testButton.Text = offer ? string.Format(T.Get(test ? "upd.test.update" : "upd.test.try"), n) : T.Get(test ? "upd.test.on" : "upd.test.none");
            testButton.Enabled = offer;
            testButton.Normal = offer ? Amber : Look.Panel;
            testButton.FlatAppearance.MouseOverBackColor = testButton.FlatAppearance.MouseDownBackColor = offer ? AmberHot : Look.NavHot;
            testButton.BackColor = testButton.Normal;
            testButton.ForeColor = offer ? Look.Text : Look.Dim;
            if (testLabel != null)
            {
                testLabel.Text = test ? string.Format(T.Get("upd.test.line.on"), TestNumber(inst))
                               : testNewer ? string.Format(T.Get("upd.test.line"), n, testDate) : T.Get("upd.test.line.none");
                testLabel.ForeColor = test || testNewer ? Look.Text : Look.Dim;
            }
            bool both = testBody != "" && (testNewer || test);
            if (notesRelBtn != null)
            {
                notesRelBtn.Visible = notesTestBtn.Visible = both;
                if (both)
                {
                    notesRelBtn.Text = string.Format(T.Get("upd.notes.release"), latestTag);
                    notesTestBtn.Text = string.Format(T.Get("upd.notes.test"), n);
                }
            }
        }

        // The notes box shows the release's notes, or the test build's.
        void ShowNotes(bool test)
        {
            if (notes == null || notes.IsDisposed) return;
            notes.Text = PlainText(test ? testBody : relBody);
            if (notesRelBtn != null)
            {
                // The notes shown: its tab lit, the other one dim.
                notesRelBtn.Normal = notesRelBtn.BackColor = test ? Look.Bg : Look.NavHot;
                notesTestBtn.Normal = notesTestBtn.BackColor = test ? Look.NavHot : Look.Bg;
                notesRelBtn.ForeColor = test ? Look.Dim : Look.Text;
                notesTestBtn.ForeColor = test ? Look.Text : Look.Dim;
            }
        }

        // Try the test build: one question first (it may be rougher than the release), then update.ps1 -Test.
        void AskTestBuild()
        {
            if (testTag == "" || !testNewer) return;
            if (strip.Busy) { status.Text = T.Get("busy"); return; }
            if (GameRunning() || running) { strip.Note("upd.now", "upd.running"); return; }
            string n = TestNumber(testTag);
            if (OnTestBuild()) { RunUpdate("-Test"); return; }   // already trying test builds: straight to the newer one
            strip.Ask(string.Format(T.Get("upd.test.ask"), n), "upd.test.ask.text", "upd.test.ask.yes", "ask.notnow",
                      delegate { if (!GameRunning() && !running) RunUpdate("-Test"); }, null);
        }

        Panel BuildHelpPage()
        {
            var p = NewPage(); int y = 0;
            y = AddHeading(p, T.Get("nav.help"), y);
            string[][] links = {
                new[] { "help.save", "save" }, new[] { "help.logs", "logs" }, new[] { "help.report", "https://github.com/MormonFTP-hub/gt5-recomp/issues/new/choose" },
                new[] { "help.readme", "https://github.com/MormonFTP-hub/gt5-recomp#faq" },
                new[] { "help.changes", "https://github.com/MormonFTP-hub/gt5-recomp/blob/main/CHANGELOG.md" },
                new[] { "help.discord", "https://discord.gg/xvhGcuD7Kk" },
                new[] { "help.shaders", "shaders" }, new[] { "help.version", "version" }, new[] { "help.pkg", "pkg" }, new[] { "help.mm", "mm" },
            };
            // Two columns (the list no longer fits in one without scrolling): the first half down the left.
            int rows = (links.Length + 1) / 2, y0 = y;
            for (int i = 0; i < links.Length; i++)
            {
                var l = links[i];
                var b = new FlatButton(T.Get(l[0]), Look.Panel, Look.NavHot) { Location = new Point(i < rows ? 0 : 316, y0 + (i % rows) * 48), Size = new Size(300, 40), TextAlign = ContentAlignment.MiddleLeft, Padding = new Padding(10, 0, 0, 0) };
                string target = l[1];
                b.Click += delegate { HelpAction(target); };
                p.Controls.Add(b);
            }
            y = y0 + rows * 48;
            y = AddHelp(p, T.Get("help.about"), y + 6, 0);
            return p;
        }

        void HelpAction(string what)
        {
            try
            {
                if (what == "logs") { Directory.CreateDirectory(P.Logs); Process.Start("explorer.exe", "\"" + P.Logs + "\""); return; }
                if (what == "shaders") { ClearShaderCache(); return; }
                if (what == "version")
                {
                    if (strip.Busy) { status.Text = T.Get("busy"); return; }
                    if (GameRunning() || running) { strip.Note("help.version", "fail.game"); return; }
                    if (!File.Exists(VersionScript())) { strip.Note("help.version", "fail.update"); return; }
                    string choice = null, ver = null;
                    Cursor = Cursors.WaitCursor;
                    using (var f = new VersionForm(VersionScript(), P.Gt5))
                    {
                        Cursor = Cursors.Default;
                        f.ShowDialog(this);
                        choice = f.Choice; ver = f.Version;
                    }
                    if (choice == "dlc") { HelpAction("pkg"); return; }
                    if (choice == "version" && ver != null)
                    {
                        if (GameRunning() || running) { strip.Note("help.version", "fail.game"); return; }
                        RunVersion(ver);
                    }
                    return;
                }
                if (what == "pkg")
                {
                    if (strip.Busy) { status.Text = T.Get("busy"); return; }
                    if (GameRunning() || running) { strip.Note("help.pkg", "fail.game"); return; }
                    if (!File.Exists(PkgScript())) { strip.Note("help.pkg", "fail.update"); return; }
                    var dlg = new OpenFileDialog();
                    dlg.Filter = "PS3 packages (*.pkg)|*.pkg"; dlg.Multiselect = true; dlg.Title = T.Get("help.pkg");
                    if (dlg.ShowDialog(this) != DialogResult.OK || dlg.FileNames.Length == 0) return;
                    InstallPkg(dlg.FileNames);
                    return;
                }
                if (what == "mm") { OpenMasterMod(); return; }
                if (what == "mod") { OpenGameFileMod(); return; }
                if (what == "save")
                {
                    string desk = Environment.GetFolderPath(Environment.SpecialFolder.DesktopDirectory);
                    var saved = new List<string>();
                    // The logs as one report file with this PC's names and folders taken out (ProblemReport), no longer
                    // as copies of the logs themselves (those named the Windows user in every path).
                    string lastErr = Path.Combine(P.Logs, "play.err");
                    if (File.Exists(lastErr) || File.Exists(Path.Combine(P.Logs, "play.out")) || File.Exists(Path.Combine(P.Logs, "update.log"))
                        || File.Exists(Path.Combine(P.Logs, "install.log")))
                    {
                        Cursor = Cursors.WaitCursor;
                        try { saved.Add(Path.GetFileName(ProblemReport.Save(P, ProblemReport.LastRun(P), desk, null))); }
                        finally { Cursor = Cursors.Default; }
                    }
                    // The list of what this PC's game has drawn (keys only, no game data): with it, the port's own list
                    // gets other players' tracks and cars. As text, one record a line, so a report form takes it.
                    try
                    {
                        string keys = Path.Combine(P.Gt5, "scratch", "shader_keys", "shader_keys.lst");
                        if (File.Exists(keys))
                        {
                            byte[] all = File.ReadAllBytes(keys);
                            const int rec = 496;
                            var sb = new StringBuilder();
                            for (int o = 0; o + rec <= all.Length; o += rec) sb.AppendLine(Convert.ToBase64String(all, o, rec));
                            string dst = Path.Combine(desk, "gt5-shader-keys.txt");
                            File.WriteAllText(dst, sb.ToString(), new UTF8Encoding(false));
                            saved.Add(Path.GetFileName(dst));
                        }
                    }
                    catch { }
                    MessageBox.Show(this, saved.Count == 0 ? T.Get("help.nologs") : string.Format(T.Get("help.saved"), string.Join(", ", saved.ToArray())), "GT5");
                    return;
                }
                Process.Start(what);
            }
            catch (Exception e) { MessageBox.Show(this, e.Message, "GT5"); }
        }

        // The compiled-shader cache (ClearShaders.bat does the same): GT5\scratch\rsx_shader_cache_v*, and the Linux
        // build's GT5\shadercache. It only saves compile time (a shader is reused only for the exact same source), so
        // clearing it is safe; the game compiles what it needs again.
        void ClearShaderCache()
        {
            if (GameRunning() || running) { MessageBox.Show(this, T.Get("shaders.running"), "GT5"); return; }
            var dirs = new List<string>();
            string scratch = Path.Combine(P.Gt5, "scratch");
            if (Directory.Exists(scratch)) dirs.AddRange(Directory.GetDirectories(scratch, "rsx_shader_cache_v*"));
            string vk = Path.Combine(P.Gt5, "shadercache");
            if (Directory.Exists(vk)) dirs.Add(vk);
            long bytes = 0; int files = 0;
            foreach (var d in dirs)
                foreach (var f in Directory.GetFiles(d, "*", SearchOption.AllDirectories))
                {
                    files++;
                    try { bytes += new FileInfo(f).Length; } catch { }
                }
            if (files == 0) { MessageBox.Show(this, T.Get("shaders.empty"), "GT5"); return; }
            if (MessageBox.Show(this, string.Format(T.Get("shaders.ask"), files, bytes / 1048576.0), "GT5",
                    MessageBoxButtons.YesNo, MessageBoxIcon.Question) != DialogResult.Yes) return;
            int left = 0;
            foreach (var d in dirs) { try { Directory.Delete(d, true); } catch { left++; } }
            MessageBox.Show(this, T.Get(left == 0 ? "shaders.done" : "shaders.partly"), "GT5");
        }

        // -- version and updates --
        void RefreshVersion()
        {
            string v = P.InstalledVersion();
            if (v.StartsWith("development build")) v = T.Get("devbuild") + " " + v.Substring("development build".Length).Trim();
            if (v.StartsWith("test-build-")) v = T.Get("devtest") + " " + TestNumber(v);
            // No version recorded (a copy not made by the installer): nothing, rather than a question mark.
            versionLabel.Text = v == "" ? "" : T.Get("version") + ": " + v;
            if (installedLabel != null) installedLabel.Text = v == "" ? "" : T.Get("upd.installed") + ":  " + v;
        }

        static int[] ParseVersion(string s)
        {
            var m = Regex.Match(s ?? "", "v?(\\d+)\\.(\\d+)\\.(\\d+)");
            if (!m.Success) return null;
            return new[] { int.Parse(m.Groups[1].Value), int.Parse(m.Groups[2].Value), int.Parse(m.Groups[3].Value) };
        }
        static bool Newer(string a, string b)   // a newer than b
        {
            var x = ParseVersion(a); var y = ParseVersion(b);
            if (x == null) return false; if (y == null) return true;
            for (int i = 0; i < 3; i++) if (x[i] != y[i]) return x[i] > y[i];
            return false;
        }

        // Release notes are Markdown: show them as plain text.
        static string PlainText(string md)
        {
            string s = (md ?? "").Replace("\r\n", "\n");
            // The release's footer (how to update by hand, from ship.ps1) is for the GitHub page: the launcher has its button.
            int foot = s.IndexOf("\n---\n**Updating:**", StringComparison.Ordinal);
            if (foot >= 0) s = s.Substring(0, foot);
            s = Regex.Replace(s, "\\[([^\\]]+)\\]\\([^)]+\\)", "$1");          // [text](link) -> text
            s = Regex.Replace(s, "(?m)^#{1,6}\\s*", "");                        // headings
            s = s.Replace("**", "").Replace("`", "");
            s = Regex.Replace(s, "(?m)^- ", "• ");
            s = Regex.Replace(s, "\n{3,}", "\n\n");
            return s.Trim().Replace("\n", "\r\n");
        }

        void CheckForUpdates(bool showPage)
        {
            if (latestLabel != null) latestLabel.Text = T.Get("upd.latest") + ":  " + T.Get("upd.checking");
            var th = new Thread(delegate ()
            {
                string tag = "", body = "", date = "", err = "";
                string ttag = "", tbody = "", tdate = "";   // the newest test build (a pre-release), if any
                var rels = new List<string[]>();             // every release in the list: tag, notes, date
                string cjson = null;                          // channels.json, when there is one
                string mine = P.Channel();
                try
                {
                    ServicePointManager.SecurityProtocol = (SecurityProtocolType)3072;   // TLS 1.2
                    using (var wc = new WebClient())
                    {
                        wc.Headers[HttpRequestHeader.UserAgent] = "GT5-Launcher";
                        wc.Encoding = Encoding.UTF8;
                        // Newest first: the first release that isn't a pre-release, and the first pre-release (a test build).
                        // GT5_LAUNCHER_RELEASES_FILE (tests): the list from a file instead of GitHub. A slower channel's
                        // release can be further down the list: more of it then.
                        string fake = Environment.GetEnvironmentVariable("GT5_LAUNCHER_RELEASES_FILE");
                        string json = !string.IsNullOrEmpty(fake) && File.Exists(fake) ? File.ReadAllText(fake, Encoding.UTF8)
                                    : wc.DownloadString("https://api.github.com/repos/MormonFTP-hub/gt5-recomp/releases?per_page=" + (mine == "test" ? "12" : "40"));
                        var list = new JavaScriptSerializer().Deserialize<List<Dictionary<string, object>>>(json);
                        foreach (var d in list)
                        {
                            object o;
                            if (d.TryGetValue("draft", out o) && o is bool && (bool)o) continue;
                            bool pre = d.TryGetValue("prerelease", out o) && o is bool && (bool)o;
                            string tg = d.TryGetValue("tag_name", out o) && o != null ? o.ToString() : "";
                            string bd = d.TryGetValue("body", out o) && o != null ? o.ToString() : "";
                            string dt = d.TryGetValue("published_at", out o) && o != null ? o.ToString() : "";
                            if (pre) { if (ttag == "" && tg.StartsWith("test-build-")) { ttag = tg; tbody = bd; tdate = dt; } }
                            else { rels.Add(new[] { tg, bd, dt }); if (tag == "") { tag = tg; body = bd; date = dt; } }
                        }
                        // The update channels: channels.json next to update.ps1 on GitHub's main branch (the file
                        // update.ps1 reads too). GT5_LAUNCHER_CHANNELS_FILE (tests): from a file; with only the
                        // releases from a file, none is read. None published yet, or unreadable: the newest release.
                        string cfake = Environment.GetEnvironmentVariable("GT5_LAUNCHER_CHANNELS_FILE");
                        try
                        {
                            if (!string.IsNullOrEmpty(cfake)) cjson = File.Exists(cfake) ? File.ReadAllText(cfake, Encoding.UTF8) : null;
                            else if (string.IsNullOrEmpty(fake)) cjson = wc.DownloadString("https://raw.githubusercontent.com/MormonFTP-hub/gt5-recomp/main/channels.json");
                        }
                        catch { cjson = null; }
                    }
                }
                catch (Exception e) { err = e.Message; }
                var cpulled = new List<string>();
                var ctags = err == "" ? ReadChannels(cjson, cpulled) : null;
                try
                {
                    BeginInvoke((MethodInvoker)delegate
                    {
                        chanTags = ctags; chanPulled = cpulled;
                        string ch = P.Channel();
                        // What Update now gives: the channel's release (Newest = every release); without channels.json,
                        // the newest release, as before. Its notes and date when it is in the list.
                        string want = ctags != null ? ctags[ch] : tag, wbody = body, wdate = date;
                        if (want != tag)
                        {
                            wbody = ""; wdate = "";
                            foreach (var r in rels) if (r[0] == want) { wbody = r[1]; wdate = r[2]; break; }
                        }
                        latestTag = want;
                        string inst = P.InstalledVersion();
                        string lab = T.Get(ctags != null && ch != "test" ? "upd.chanrel" : "upd.latest");
                        if (err != "")
                        {
                            // The reason (a .NET message, English) goes nowhere a player reads: a few plain words.
                            latestLabel.Text = lab + ":  " + T.Get("upd.failed");
                            return;
                        }
                        DateTime when, twhen, wwhen;
                        bool hasWhen = DateTime.TryParse(date, CultureInfo.InvariantCulture, DateTimeStyles.AdjustToUniversal, out when);
                        bool hasT = DateTime.TryParse(tdate, CultureInfo.InvariantCulture, DateTimeStyles.AdjustToUniversal, out twhen) && ttag != "";
                        bool hasW = DateTime.TryParse(wdate, CultureInfo.InvariantCulture, DateTimeStyles.AdjustToUniversal, out wwhen);
                        string d2 = hasW ? wwhen.ToString("d MMM yyyy", CultureInfo.InvariantCulture) : "";
                        // A test build counts while it came out after the newest release (each one is made from that release).
                        testTag = ttag; testBody = tbody; relBody = wbody;
                        testNewer = hasT && (!hasWhen || twhen > when);
                        testDate = hasT ? twhen.ToString("d MMM", CultureInfo.InvariantCulture) : "";
                        bool test = OnTestBuild();
                        // On a test build, a release is newer when it came out after the newest test build.
                        bool newer = test ? hasWhen && (!hasT || when > twhen) : UpdateWanted();
                        latestLabel.Text = lab + ":  " + want + (d2 != "" ? "  (" + d2 + ")" : "") + "   " + (newer || test ? "" : T.Get("upd.uptodate"));
                        updateBadge.Text = string.Format(T.Get("upd.available"), want);
                        updateBadge.Visible = newer;
                        SetUpdateButton(newer);
                        SetTestButton();
                        SetChannelLine();
                        SetBackButton();
                        NoteUpdateNotes(rels);   // [updated] the notes since the update, and what needs a tester
                        // The notes of what the next press of the lit button gets: a test build on offer (or the one
                        // installed) shows its notes first; the other notes are one click away.
                        ShowNotes(testBody != "" && !newer && (testNewer || test));
                        PlaceHeaderRight((Panel)updateBadge.Parent);
                        if (showPage) ShowPage("nav.updates");
                        if (chanAskAfter != null) { string c = chanAskAfter; chanAskAfter = null; AskChannelMove(c); }
                    });
                }
                catch { }
            });
            th.IsBackground = true; th.Start();
        }

        // channels.json: the release each channel gives (one with none of its own gives the next faster one's:
        // stable -> weekly -> test), or null when there is no file or it names no release yet; the releases taken
        // back go into `pulled`.
        static Dictionary<string, string> ReadChannels(string json, List<string> pulled)
        {
            if (string.IsNullOrEmpty(json)) return null;
            try
            {
                var cj = new JavaScriptSerializer().Deserialize<Dictionary<string, object>>(json);
                object o;
                var chs = cj.TryGetValue("channels", out o) ? o as Dictionary<string, object> : null;
                if (chs == null) return null;
                var r = new Dictionary<string, string>();
                foreach (var n in new[] { "test", "weekly", "stable" })
                {
                    string t = "";
                    object c, tv;
                    var cd = chs.TryGetValue(n, out c) ? c as Dictionary<string, object> : null;
                    if (cd != null && cd.TryGetValue("tag", out tv) && tv != null) t = tv.ToString().Trim();
                    if (t == "" && n != "test") t = r[n == "weekly" ? "test" : "weekly"];
                    r[n] = t;
                }
                if (r["test"] == "") return null;
                var pl = cj.TryGetValue("pulled", out o) ? o as System.Collections.IEnumerable : null;
                if (pl != null && !(pl is string)) foreach (var x in pl) if (x != null) pulled.Add(x.ToString());
                return r;
            }
            catch { return null; }
        }

        bool GameRunning()
        {
            try
            {
                foreach (var pr in Process.GetProcessesByName("gt5"))
                {
                    try { if (string.Equals(pr.MainModule.FileName, P.Exe, StringComparison.OrdinalIgnoreCase)) return true; } catch { }
                }
            }
            catch { }
            return false;
        }

        // build\SDL2.dll next to gt5.exe: the exe has the Vulkan renderer (GT5's CMakeLists copies it in when it
        // does and removes it when it doesn't).
        bool VulkanBuilt() { return File.Exists(Path.Combine(Path.GetDirectoryName(P.Exe), "SDL2.dll")); }

        // -- helpers: scripts run hidden, shown in the task strip --

        // One helper at a time; no Play while it runs (it may be rebuilding gt5.exe or putting files next to it).
        void StartJob(HelperJob j)
        {
            var inner = j.Ended;
            j.Ended = delegate (bool ok)
            {
                running = false;
                RefreshPlayButton();
                if (inner != null) inner(ok);
                if (playRefresh != null) playRefresh();   // joining the game's data may have made Play possible
                if (page == "nav.mods" && ModsSignature() != modsSig) RebuildModsPage();
            };
            running = true;
            playButton.Enabled = false;
            status.Text = T.Get(j.TitleKey) + "...";
            strip.Run(j);
            RefreshAddons();
        }

        // The window closes while a helper runs: ask in the strip first (it would go on with no window at all);
        // when Windows closes it, the helper is ended with it.
        protected override void OnFormClosing(FormClosingEventArgs e)
        {
            if (strip.Busy && !closeNow)
            {
                if (e.CloseReason == CloseReason.UserClosing)
                {
                    e.Cancel = true;
                    strip.AskClose(delegate { closeNow = true; BeginInvoke((MethodInvoker)delegate { Close(); }); });
                    return;
                }
                strip.Kill();
            }
            SavePlacement();
            base.OnFormClosing(e);
        }

        // The add-ons on the Display page. A new one (AMD FSR 3 frame generation with add_fsr.ps1; DLSS Frame
        // Generation: add_dlss.ps1 again plus its one more file) is one more entry here, a Choice's Needs if a list
        // has choices that need it, and its texts in T.
        List<Addon> Addons()
        {
            string scripts = Path.Combine(P.Gt5, "scripts"), build = Path.GetDirectoryName(P.Exe);
            var list = new List<Addon>();
            // NVIDIA DLSS: add_dlss.ps1 fetches NVIDIA's SDK at a fixed release and builds the small plug-in. The row's
            // own line says that adding it accepts NVIDIA's licence, with the link, so Add is the acceptance: the
            // script runs with -Accept and asks nothing. GT5_DLSS_SDK=<folder> passes -SdkDir: a copy of the same SDK
            // release already on this PC, used instead of fetching.
            string dlssScript = Path.Combine(scripts, "add_dlss.ps1");
            var dlssArgs = new List<string> { "-Accept", "-NoPause" };
            string sdk = Environment.GetEnvironmentVariable("GT5_DLSS_SDK");
            if (!string.IsNullOrEmpty(sdk) && Directory.Exists(sdk)) { dlssArgs.Add("-SdkDir"); dlssArgs.Add(sdk); }
            // Only on a PC with an NVIDIA RTX card: DLSS runs on no other, so elsewhere it isn't offered at all.
            if (Gpu.Rtx) list.Add(new Addon
            {
                Id = "dlss", ForKey = "LD_AA", NameKey = "dlss.name", NoteKey = "dlss.note", NoteAddedKey = "dlss.note.added", Link = DlssLicence(dlssScript),
                Script = dlssScript, AddArgs = dlssArgs.ToArray(), RemoveArgs = new[] { "-Remove", "-NoPause" },
                Files = new[] { Path.Combine(build, "gt5_upscale_dlss.dll"), Path.Combine(build, "nvngx_dlss.dll") },
                AddTitleKey = "dlss.title.add", RemoveTitleKey = "dlss.title.remove", RemoveAskKey = "dlss.ask.remove", RemoveTextKey = "dlss.ask.remove.text",
                AddedKey = "dlss.added", NotAddedKey = "dlss.notadded", RemovedKey = "dlss.removed", NotRemovedKey = "dlss.notremoved",
                FirstKey = "dlss.first", Log = "add_dlss",
                WatchPath = Path.Combine(P.Gt5, "deps", "dlss", "DLSS", ".git"), CleanOnStop = Path.Combine(P.Gt5, "deps", "dlss"),
            });
            // AMD FSR (frame generation, and anti-aliasing with DirectX 12): add_fsr.ps1 fetches AMD's FidelityFX SDK at
            // a fixed release, checks its DLLs and builds the small plug-in. No licence to accept.
            list.Add(new Addon
            {
                Id = "fsr", ForKey = "LD_FG_METHOD", NameKey = "fsr.name", NoteKey = "fsr.note", NoteAddedKey = "fsr.note.added", Link = null,
                Script = Path.Combine(scripts, "add_fsr.ps1"), AddArgs = new[] { "-NoPause" }, RemoveArgs = new[] { "-Remove", "-NoPause" },
                Files = new[] { Path.Combine(build, "gt5_upscale_fsr.dll"), Path.Combine(build, "amd_fidelityfx_loader_dx12.dll"), Path.Combine(build, "amd_fidelityfx_framegeneration_dx12.dll"),
                                 Path.Combine(build, "amd_fidelityfx_upscaler_dx12.dll") },
                AddTitleKey = "fsr.title.add", RemoveTitleKey = "fsr.title.remove", RemoveAskKey = "fsr.ask.remove", RemoveTextKey = "fsr.ask.remove.text",
                AddedKey = "fsr.added", NotAddedKey = "fsr.notadded", RemovedKey = "fsr.removed", NotRemovedKey = "fsr.notremoved",
                FirstKey = "fsr.first", Log = "add_fsr",
                WatchPath = Path.Combine(P.Gt5, "deps", "fsr", "FidelityFX-SDK", ".git"), CleanOnStop = Path.Combine(P.Gt5, "deps", "fsr"),
            });
            return list;
        }

        // NVIDIA's licence for the DLSS release add_dlss.ps1 fetches. The tag is read from the script's own pin
        // ($Pin = @{ ... Tag = 'v310.9.16' ... }), so the link always names the release the script fetches; this
        // constant, the same tag, is only for a script that can't be read.
        const string DlssTag = "v310.9.16";
        static string DlssLicence(string script)
        {
            string tag = DlssTag;
            try
            {
                var m = Regex.Match(File.ReadAllText(script), @"\$Pin\s*=\s*@\{[^}]*?\bTag\s*=\s*'([^']+)'");
                if (m.Success) tag = m.Groups[1].Value;
            }
            catch { }
            return "https://github.com/NVIDIA/DLSS/blob/" + tag + "/LICENSE.txt";
        }

        // One add-on row: the name, Add (or a tick, "Added" and Remove), and the small line under it with its link.
        class AddonRow
        {
            public Addon A;
            public Label Name, Tick, Added;
            public FlatButton Add, Remove;
            public LinkLabel Note;
        }

        int AddAddonRow(Panel p, Addon a, int y)
        {
            int c0 = p.Controls.Count, y0 = y;
            y = AddAddonRowControls(p, a, y);
            if (a.ForKey != null) RowControls(a.ForKey, p, c0, y0, y);
            return y;
        }
        int AddAddonRowControls(Panel p, Addon a, int y)
        {
            var r = new AddonRow { A = a };
            r.Name = new Label { Text = T.Get(a.NameKey), AutoSize = true, Location = new Point(0, y + 6), ForeColor = Look.Text };
            p.Controls.Add(r.Name);
            r.Add = new FlatButton(T.Get("addon.add"), Look.Blue, Color.FromArgb(90, 160, 240)) { Location = new Point(250, y), Size = new Size(120, 30), Font = Look.F(10f, FontStyle.Bold) };
            r.Add.Click += delegate { AddonAdd(a); };
            r.Tick = new Label { Text = "✓", AutoSize = true, Location = new Point(250, y + 4), ForeColor = Look.Blue, Font = Look.F(11f, FontStyle.Bold) };
            r.Added = new Label { Text = T.Get("addon.added"), AutoSize = true, Location = new Point(250 + 20, y + 6), ForeColor = Look.Text, Font = Look.F(10f, FontStyle.Regular) };
            r.Remove = new FlatButton(T.Get("addon.remove"), Look.Panel, Look.NavHot) { Size = new Size(110, 28), Font = Look.F(9.5f, FontStyle.Regular) };
            r.Remove.Location = new Point(r.Added.Left + r.Added.PreferredWidth + 18, y + 1);
            r.Remove.Click += delegate { AddonRemove(a); };
            // Sized by hand: a LinkLabel's own AutoSize cut the Chinese line short of its last characters.
            r.Note = new LinkLabel
            {
                AutoSize = false, Size = new Size(450, 20), Location = new Point(250, y + 38), ForeColor = Look.Dim, Font = Look.F(8.75f, FontStyle.Regular),
                LinkColor = Look.Blue, ActiveLinkColor = Color.FromArgb(120, 190, 255), VisitedLinkColor = Look.Blue, LinkBehavior = LinkBehavior.HoverUnderline
            };
            r.Note.LinkClicked += delegate { OpenLink(a.Link); };
            p.Controls.Add(r.Add); p.Controls.Add(r.Tick); p.Controls.Add(r.Added); p.Controls.Add(r.Remove); p.Controls.Add(r.Note);
            addonRows[a.Id] = r;
            ShowAddonRow(r);
            // The same height before and after adding, so nothing below moves.
            int h = Math.Max(NoteHeight(a.NoteKey, r.Note.Font), NoteHeight(a.NoteAddedKey, r.Note.Font));
            return y + 38 + h + 20;
        }

        static string NoLink(string s) { return s.Replace("[[", "").Replace("]]", ""); }
        static int NoteHeight(string key, Font f)
        {
            return TextRenderer.MeasureText(NoLink(T.Get(key)), f, new Size(450, 2000), TextFormatFlags.WordBreak | TextFormatFlags.TextBoxControl).Height;
        }

        void SetNote(AddonRow r, string key)
        {
            string s = T.Get(key);
            int a0 = s.IndexOf("[["), a1 = s.IndexOf("]]");
            if (a0 >= 0 && a1 > a0 && r.A.Link != null)
            {
                r.Note.Text = NoLink(s);
                r.Note.LinkArea = new LinkArea(a0, a1 - a0 - 2);
            }
            else { r.Note.Text = NoLink(s); r.Note.LinkArea = new LinkArea(0, 0); }
            r.Note.Height = NoteHeight(key, r.Note.Font) + 16;   // a line to spare: its wrapping can differ from the measure
        }

        void OpenLink(string url)
        {
            if (string.IsNullOrEmpty(url)) return;
            try { Process.Start(new ProcessStartInfo(url) { UseShellExecute = true }); } catch (Exception e) { status.Text = e.Message; }
        }

        // The row as the files are now: Add; Adding...; a tick, Added and Remove; Removing...
        void ShowAddonRow(AddonRow r)
        {
            // Inside a row that is hidden now (Generator while frame generation is off): nothing of it shows.
            Row row;
            if (r.A.ForKey != null && rows.TryGetValue(r.A.ForKey, out row) && RowIdle(row.Key))
            {
                r.Add.Visible = r.Tick.Visible = r.Added.Visible = r.Remove.Visible = false;
                return;
            }
            bool have = r.A.Present(), mine = busyAddon == r.A.Id && strip.Busy, any = strip.Busy;
            bool adding = mine && !busyRemove, removing = mine && busyRemove;
            bool showAdd = adding || (!have && !removing);
            // Placed from the name on the left, which is shown with its row: a hidden control isn't moved when the
            // page scrolls, and Remove came back far below its row.
            int top = r.Name.Top - 6;
            r.Add.Location = new Point(250, top);
            r.Tick.Location = new Point(250, top + 4);
            r.Added.Location = new Point(270, top + 6);
            r.Remove.Location = new Point(270 + r.Added.PreferredWidth + 18, top + 1);
            r.Note.Location = new Point(250, top + 38);
            bool off = RowOff(r.A.ForKey);   // the renderer chosen does nothing with it yet
            r.Add.Visible = showAdd;
            r.Add.Text = T.Get(adding ? "addon.adding" : "addon.add");
            r.Add.Enabled = !any && !off;
            r.Add.BackColor = off ? Look.NavHot : Look.Blue;   // greyed with its row: not the blue of a button to press
            r.Tick.Visible = r.Added.Visible = r.Remove.Visible = !showAdd;
            r.Remove.Text = T.Get(removing ? "addon.removing" : "addon.remove");
            r.Remove.Enabled = !any && !off;
            SetNote(r, have && !adding ? r.A.NoteAddedKey : r.A.NoteKey);
        }

        // Every time the Display page is shown and after every helper: the rows from the files as they are, and a
        // choice whose add-on is gone (a DLSS mode after Remove) back to the list's first choice.
        void RefreshAddons()
        {
            // Vulkan saved as the renderer but not in gt5.exe (an older launcher's choice, or a build that left it
            // out): DirectX 12, which is what play.bat starts then anyway.
            if (S.Get("GT5_RENDERER") == "vulkan" && !VulkanBuilt()) { S.Set("GT5_RENDERER", ""); SaveQuiet(); }
            foreach (var cb in new List<ComboBox>(combos.Values))
            {
                var ch = cb.SelectedItem as Choice;
                if (ch != null && ch.Off && cb.Items.Count > 0) cb.SelectedIndex = 0;
                cb.Invalidate();
            }
            // The rows again: which add-on is there decides what Auto generates (and so the Multiplier row).
            RefreshControls();
        }

        // A greyed choice was picked: the status line says what to do, and the add-on's button is pointed at.
        void PointAt(Addon a)
        {
            status.Text = T.Get(a.FirstKey);
            AddonRow r;
            if (!addonRows.TryGetValue(a.Id, out r)) return;
            var b = r.Add.Visible ? r.Add : r.Remove;
            BeginInvoke((MethodInvoker)delegate
            {
                if (b.IsDisposed) return;
                Panel pg;
                if (pages.TryGetValue("nav.display", out pg)) pg.ScrollControlIntoView(b);
                if (Form.ActiveForm == this) b.Focus();   // never takes the focus from another program
                b.FlatAppearance.BorderSize = 2; b.FlatAppearance.BorderColor = Color.White;
                var t = new System.Windows.Forms.Timer { Interval = 1500 };
                t.Tick += delegate { t.Stop(); t.Dispose(); if (!b.IsDisposed) b.FlatAppearance.BorderSize = 0; };
                t.Start();
            });
        }

        // Add: the click is the go-ahead (and for DLSS the acceptance of NVIDIA's licence, as the row's line says).
        void AddonAdd(Addon a)
        {
            if (strip.Busy) { status.Text = T.Get("busy"); return; }
            if (running || GameRunning()) { strip.Note(a.NameKey, "fail.game"); return; }
            if (!File.Exists(P.Exe)) { strip.Note(a.NameKey, "fail.notbuilt"); return; }
            if (!File.Exists(a.Script)) { strip.Note(a.NameKey, "fail.update"); return; }
            var j = new HelperJob { TitleKey = a.AddTitleKey, Script = a.Script, DoneFiles = a.Files, Log = a.Log, DoneKey = a.AddedKey,
                                    WatchPath = a.WatchPath, CleanOnStop = a.CleanOnStop };
            j.Args.AddRange(a.AddArgs);
            j.Ended = delegate (bool ok) { busyAddon = null; RefreshAddons(); status.Text = T.Get(ok ? a.AddedKey : a.NotAddedKey); };
            busyAddon = a.Id; busyRemove = false;
            StartJob(j);
        }

        // Remove: one question, then its script with RemoveArgs; it worked when its files are gone.
        void AddonRemove(Addon a)
        {
            if (strip.Busy) { status.Text = T.Get("busy"); return; }
            strip.Ask(a.RemoveAskKey, a.RemoveTextKey, "addon.remove", "ask.keep", delegate
            {
                if (running || GameRunning()) { strip.Note(a.NameKey, "fail.game"); return; }
                if (!File.Exists(a.Script)) { strip.Note(a.NameKey, "fail.update"); return; }
                var j = new HelperJob { TitleKey = a.RemoveTitleKey, StartKey = "st.remove", Script = a.Script, DoneFiles = a.Files, DoneWhenGone = true,
                                        Log = a.Log + "-remove", DoneKey = a.RemovedKey };
                j.Args.AddRange(a.RemoveArgs);
                j.Ended = delegate (bool ok) { busyAddon = null; RefreshAddons(); status.Text = T.Get(ok ? a.RemovedKey : a.NotRemovedKey); };
                busyAddon = a.Id; busyRemove = true;
                StartJob(j);
            }, null);
        }

        string PkgScript() { return Path.Combine(P.Gt5, "scripts", "install_pkg.ps1"); }

        // install_pkg.ps1 does the work (the port's own unpacker: no other program, no window) and
        // update_exe.ps1; before, it ran in a console window of its own and waited for Enter at the end.
        void InstallPkg(string[] files)
        {
            var j = new HelperJob { TitleKey = "pkg.title", Script = PkgScript(), Log = "install_pkg", DoneKey = "pkg.done", AutoHide = false };
            j.Args.AddRange(files);
            j.Env["GT5_PKG_NOPAUSE"] = "1";
            // A game update brings a new executable: the game has to be converted and built for it. That used to be
            // a line telling the player to run setup.bat; the launcher now does it itself, right after.
            bool needsBuild = false;
            j.Explain = delegate (string l, bool worked)
            {
                if (worked)
                {
                    if (l.StartsWith("Next: run setup"))
                    {
                        needsBuild = SetupScript() != null;
                        return needsBuild ? "pkg.next" : "pkg.next.manual";
                    }
                    if (l.StartsWith("DLC: the vouchers")) return "pkg.dlc";
                    return null;
                }
                if (l.Contains("This install is missing a part")) return "pkg.nounpack";
                if (l.StartsWith("Updates install only in order")) return "pkg.order";
                if (l.Contains("None of those is a PS3 package") || l.Contains("No .pkg files")) return "pkg.notpkg";
                if (l.StartsWith("Not installed:")) return "pkg.some";
                return null;
            };
            j.Ended = delegate (bool ok)
            {
                status.Text = T.Get(ok ? "pkg.done" : "pkg.notdone");
                if (ok && needsBuild) BuildForUpdate(0);
            };
            StartJob(j);
        }

        // game_version.ps1 -To <version>: downloads Sony's updates (checked against gt5_updates.txt), installs them
        // through install_pkg.ps1, or puts the disc's version back; the game is then built for it, as after an update.
        string VersionScript() { return Path.Combine(P.Gt5, "scripts", "game_version.ps1"); }
        void RunVersion(string ver) { RunVersion(ver, null); }
        // then: run after the change instead of the build, with (it worked, the game still needs building).
        void RunVersion(string ver, Action<bool, bool> then)
        {
            var j = new HelperJob { TitleKey = "ver.title", Script = VersionScript(), Log = "game_version", DoneKey = "ver.done", AutoHide = false };
            j.Args.Add("-To"); j.Args.Add(ver);
            j.Env["GT5_PKG_NOPAUSE"] = "1";
            bool needsBuild = false;
            j.Explain = delegate (string l, bool worked)
            {
                if (worked)
                {
                    if (l.StartsWith("Next: run setup"))
                    {
                        needsBuild = SetupScript() != null;
                        return needsBuild ? "pkg.next" : "pkg.next.manual";
                    }
                    return null;
                }
                if (l.StartsWith("A game mod is installed")) return "ver.modon";
                if (l.StartsWith("Not enough free space")) return "ver.space";
                if (l.StartsWith("Downloading update") || l.Contains("didn't come down as Sony lists it")) return "ver.net";
                if (l.Contains("This install is missing a part")) return "pkg.nounpack";
                if (l.StartsWith("The game isn't at") || l.StartsWith("The update's executable")) return "ver.notdone";
                return null;
            };
            j.Ended = delegate (bool ok)
            {
                status.Text = T.Get(ok ? "ver.done" : "ver.notdone");
                if (then != null) { then(ok, ok && needsBuild); return; }
                if (ok && needsBuild) BuildForUpdate(0);
            };
            StartJob(j);
        }

        // Runs a once the strip is free (it is still showing the last job's end for a moment).
        void WhenFree(int tries, Action a)
        {
            if (strip.Busy || running)
            {
                if (tries >= 40) return;
                var t = new System.Windows.Forms.Timer { Interval = 300 };
                t.Tick += delegate { t.Stop(); t.Dispose(); if (!IsDisposed) WhenFree(tries + 1, a); };
                t.Start();
                return;
            }
            a();
        }

        // The GT5 Master Mod in one go: the game to 2.11 when it isn't there (game_version.ps1), then master_mod.ps1 -Get
        // (the newest zip for the game's ID from the mod's own site, installed by install_mod.ps1), then the build for 2.11.
        // Help > GT5 Master Mod and the Mods page: the Master Mod's window, then what was picked in it.
        void OpenMasterMod()
        {
            if (strip.Busy) { status.Text = T.Get("busy"); return; }
            if (GameRunning() || running) { strip.Note("help.mm", "fail.game"); return; }
            if (!File.Exists(MasterScript()) || !File.Exists(ModScript())) { strip.Note("help.mm", "fail.update"); return; }
            string choice; bool toVer;
            Cursor = Cursors.WaitCursor;
            using (var f = new MasterModForm(MasterScript(), P.Gt5))
            {
                Cursor = Cursors.Default;
                f.ShowDialog(this);
                choice = f.Choice; toVer = f.NeedsVersion;
            }
            if (choice == null) return;
            if (GameRunning() || running) { strip.Note("help.mm", "fail.game"); return; }
            if (choice == "get") { RunMasterMod(toVer); return; }
            if (choice == "remove")
            {
                strip.Ask("mod.ask.remove", "mod.ask.remove.text", "addon.remove", "ask.keep", delegate
                {
                    if (GameRunning() || running) { strip.Note("help.mm", "fail.game"); return; }
                    RunMod(null);
                }, null);
                return;
            }
            var zd = new OpenFileDialog();
            zd.Filter = "Game mod (*.zip)|*.zip"; zd.Title = T.Get("help.mod");
            if (zd.ShowDialog(this) != DialogResult.OK || string.IsNullOrEmpty(zd.FileName)) return;
            RunMod(zd.FileName);
        }

        // Help > Install a game mod and the Mods page: a mod for the game's files from a zip, or the installed one removed.
        void OpenGameFileMod()
        {
            if (strip.Busy) { status.Text = T.Get("busy"); return; }
            if (GameRunning() || running) { strip.Note("help.mod", "fail.game"); return; }
            if (!File.Exists(ModScript())) { strip.Note("help.mod", "fail.update"); return; }
            if (ModInstalled())
            {
                strip.Ask("mod.ask.remove", "mod.ask.remove.text", "addon.remove", "ask.keep", delegate
                {
                    if (GameRunning() || running) { strip.Note("help.mod", "fail.game"); return; }
                    RunMod(null);
                }, null);
                return;
            }
            var dlg = new OpenFileDialog();
            dlg.Filter = "Game mod (*.zip)|*.zip"; dlg.Title = T.Get("help.mod");
            if (dlg.ShowDialog(this) != DialogResult.OK || string.IsNullOrEmpty(dlg.FileName)) return;
            RunMod(dlg.FileName);
        }

        string MasterScript() { return Path.Combine(P.Gt5, "scripts", "master_mod.ps1"); }
        void RunMasterMod(bool toVersion)
        {
            if (toVersion)
            {
                RunVersion("02.11", delegate (bool ok, bool build)
                {
                    if (ok) WhenFree(0, delegate { RunMasterGet(build); });
                    else if (build) BuildForUpdate(0);
                });
                return;
            }
            RunMasterGet(false);
        }
        void RunMasterGet(bool buildAfter)
        {
            var j = new HelperJob { TitleKey = "mm.title", Script = MasterScript(), Log = "master_mod", DoneKey = "mm.done", AutoHide = false };
            j.Args.Add("-Get");
            j.Explain = delegate (string l, bool worked)
            {
                if (worked) return null;
                if (l.StartsWith("The game isn't at update 2.11")) return "mm.not211";
                if (l.Contains("couldn't be reached") || l.StartsWith("Downloading the Master Mod didn't work") || l.StartsWith("The download isn't a zip")) return "mm.net";
                if (l.StartsWith("Not enough free space")) return "ver.space";
                if (l.StartsWith("This mod doesn't fit")) return "mod.nofit";
                return null;
            };
            j.Ended = delegate (bool ok)
            {
                status.Text = T.Get(ok ? "mm.done" : "mm.notdone");
                // The version changed for the mod: the game is built for it either way.
                if (buildAfter) WhenFree(0, delegate { BuildForUpdate(0); });
            };
            StartJob(j);
        }

        // setup.ps1 does whatever is still to do: for a new game executable, convert it and build the game.
        string SetupScript()
        {
            try
            {
                string s = P.Root == null ? null : Path.Combine(P.Root, "setup.ps1");
                return s != null && File.Exists(s) ? s : null;
            }
            catch { return null; }
        }
        void BuildForUpdate(int tries)
        {
            string s = SetupScript();
            if (s == null) return;
            if (strip.Busy || running)
            {
                // the strip is still showing the package job's end: try again shortly (a few seconds at most)
                if (tries >= 20) { status.Text = T.Get("pkg.build.notdone"); return; }
                var t = new System.Windows.Forms.Timer { Interval = 300 };
                t.Tick += delegate { t.Stop(); t.Dispose(); if (!IsDisposed) BuildForUpdate(tries + 1); };
                t.Start();
                return;
            }
            if (GameRunning()) { status.Text = T.Get("pkg.build.notdone"); return; }
            var j = new HelperJob { TitleKey = "pkg.build.title", Script = s, Log = "setup", DoneKey = "pkg.build.done", AutoHide = false };
            j.Ended = delegate (bool ok) { status.Text = T.Get(ok ? "pkg.build.done" : "pkg.build.notdone"); };
            StartJob(j);
        }

        // A game mod that is a zip of PDIPFS files (the GT5 Master Mod): install_mod.ps1 copies them over the game's
        // update data in GT5\hdd0 after checking that the zip fits the game, keeps what it replaces, and lists what
        // it did in USRDIR\mod_installed.txt; that list is how the launcher knows a mod is installed. Help > GT5 Master Mod
        // (MasterModForm) has the buttons: the Master Mod itself, a zip of one's own, and removing it.
        string ModScript() { return Path.Combine(P.Gt5, "scripts", "install_mod.ps1"); }
        bool ModInstalled()
        {
            try
            {
                string games = Path.Combine(P.Gt5, "hdd0", "game");
                if (!Directory.Exists(games)) return false;
                foreach (string g in Directory.GetDirectories(games))
                    if (File.Exists(Path.Combine(g, "USRDIR", "mod_installed.txt"))) return true;
            }
            catch { }
            return false;
        }
        // zip == null: remove the installed mod.
        void RunMod(string zip)
        {
            bool remove = zip == null;
            var j = new HelperJob { TitleKey = remove ? "mod.rtitle" : "mod.title", StartKey = remove ? "st.remove" : "st.start", Script = ModScript(),
                                    Log = remove ? "install_mod-remove" : "install_mod", DoneKey = remove ? "mod.removed" : "mod.done", AutoHide = false };
            if (remove) j.Args.Add("-Remove"); else j.Args.Add(zip);
            j.Explain = delegate (string l, bool worked)
            {
                if (worked) return null;
                if (l.StartsWith("This mod doesn't fit")) return "mod.nofit";
                if (l.StartsWith("This install has no game update data")) return "mod.noupdate";
                if (l.Contains("isn't a mod this can install") || l.Contains("isn't a zip that can be read")) return "mod.notmod";
                return null;
            };
            j.Ended = delegate (bool ok)
            {
                status.Text = T.Get(remove ? (ok ? "mod.removed" : "mod.notremoved") : (ok ? "mod.done" : "mod.notdone"));
            };
            StartJob(j);
        }

        void RunUpdate() { RunUpdate(null); }
        // extra: an update.ps1 option for the update window ("-Test" for the test build), or null for the release.
        void RunUpdate(string extra)
        {
            if (strip.Busy) { status.Text = T.Get("busy"); return; }
            if (GameRunning() || running) { strip.Note("upd.now", "upd.running"); return; }
            if (!File.Exists(P.Update) || !Directory.Exists(Path.Combine(P.Root, ".git"))) { strip.Note("upd.now", "upd.nogit"); return; }
            // The update window: a copy of this exe, since the launcher closes so the build can replace it. A copy
            // still open from an earlier update can't be written over: then a copy under another name (this used to
            // fall back to update.ps1 in a console window). The copy goes in the install's own .gt5\updater folder:
            // a program that copies itself into the Temp folder and starts the copy is what Microsoft Defender's
            // automatic checks take for a trojan (#103, the copy used to be %TEMP%\GT5Updater.exe).
            Exception err = null;
            string udir = Path.Combine(P.Root, ".gt5", "updater");
            try { Directory.CreateDirectory(udir); } catch (Exception e) { err = e; }
            for (int i = 0; i < 6 && Directory.Exists(udir); i++)
            {
                string copy = Path.Combine(udir, i == 0 ? "GT5Updater.exe" : "GT5Updater-" + i + ".exe");
                try
                {
                    File.Copy(Application.ExecutablePath, copy, true);
                    var w = new ProcessStartInfo(copy, string.Format("--update-window \"{0}\" \"{1}\"{2}", P.Root, Application.ExecutablePath,
                                                                     string.IsNullOrEmpty(extra) ? "" : " " + extra));
                    w.WorkingDirectory = P.Root; w.UseShellExecute = false;
                    Process.Start(w);
                    Close();
                    return;
                }
                catch (Exception e) { err = e; }
            }
            MessageBox.Show(this, err != null ? err.Message : "GT5Updater.exe", "GT5");
        }

        // -- play --
        public void PlayNow() { Play(); }
        // gt5.exe --prepare-shaders before the game (rsx_shader_prep.inc). DirectX 12 only: the Vulkan renderer has its
        // own made-ahead pipeline list. Only when its stamp says something changed (PrepareWanted); its words go to
        // GT5\logs\prepare.log.
        Process prep;
        bool prepDone;
        // PLAY NOW while it works: stopped (cmd and gt5.exe), which is safe: each shader is saved when it is made, and
        // the next run carries on.
        void StopPrepare()
        {
            var pr = prep;
            prep = null; prepDone = true;
            playButton.Text = T.Get("play");
            if (pr == null) return;
            try
            {
                if (!pr.HasExited)
                {
                    var k = new ProcessStartInfo("taskkill.exe", "/T /F /PID " + pr.Id) { CreateNoWindow = true, UseShellExecute = false };
                    Process.Start(k).WaitForExit(5000);
                    pr.WaitForExit(5000);
                }
            }
            catch { }
        }
        // Only when something changed since the step last ran: its stamp (GT5\scratch\rsx_shader_cache_v2\prepared.txt,
        // second line, written by gt5.exe --prepare-shaders) names gt5.exe, settings.bat and the shipped shader list by
        // size and time. The same now: nothing to start. No file (a cleared cache, or the game found a new graphics
        // driver and removed it): the step runs.
        bool PrepareWanted()
        {
            try
            {
                string stamp = Path.Combine(P.Gt5, "scratch", "rsx_shader_cache_v2", "prepared.txt");
                if (!File.Exists(stamp)) return true;
                string[] lines = File.ReadAllLines(stamp);
                if (lines.Length < 2) return true;
                var exe = new FileInfo(P.Exe);
                var set = new FileInfo(P.Settings);
                var ship = new FileInfo(Path.Combine(P.Gt5, "shaders", "known_d3d12.lst"));
                string now = string.Format(CultureInfo.InvariantCulture, "launcher {0} {1} {2} {3} {4}",
                    exe.Exists ? (uint)(exe.Length & 0xFFFFFFFF) : 0u, exe.Exists ? exe.LastWriteTimeUtc.ToFileTimeUtc() : 0L,
                    set.Exists ? set.LastWriteTimeUtc.ToFileTimeUtc() : 0L,
                    ship.Exists ? (uint)(ship.Length & 0xFFFFFFFF) : 0u, ship.Exists ? ship.LastWriteTimeUtc.ToFileTimeUtc() : 0L);
                return lines[1].Trim() != now;
            }
            catch { return true; }
        }
        bool PrepareFirst()
        {
            if (prepDone || VulkanChosen() || !File.Exists(P.Exe)) return false;
            if (S.Get("GT5_PREPARE_SHADERS") == "0") return false;   // [prepare] Display > Prepare shaders before playing: Off
            if (!PrepareWanted()) return false;
            Process me = Process.GetCurrentProcess();
            IntPtr wasAff = IntPtr.Zero;
            long good = GoodProcessors();
            if (good != 0) { try { wasAff = me.ProcessorAffinity; me.ProcessorAffinity = new IntPtr(good); } catch { wasAff = IntPtr.Zero; } }
            try
            {
                Directory.CreateDirectory(P.Logs);
                var psi = new ProcessStartInfo("cmd.exe", "/c \"\"" + P.Exe + "\" --prepare-shaders 2>\"" + Path.Combine(P.Logs, "prepare.log") + "\"\"");
                psi.WorkingDirectory = P.Gt5; psi.UseShellExecute = false; psi.CreateNoWindow = true;
                psi.WindowStyle = ProcessWindowStyle.Hidden;
                psi.RedirectStandardOutput = true; psi.StandardOutputEncoding = Encoding.UTF8;
                var pr = new Process { StartInfo = psi, EnableRaisingEvents = true };
                pr.OutputDataReceived += delegate (object s, DataReceivedEventArgs e)
                {
                    if (e.Data == null) return;
                    Match m = UpdateForm.ShaderLine.Match(e.Data.Trim());
                    if (!m.Success) return;
                    long n = long.Parse(m.Groups[1].Value, CultureInfo.InvariantCulture);
                    long of = long.Parse(m.Groups[2].Value, CultureInfo.InvariantCulture);
                    if (of <= 0) return;   // nothing to make: no words at all
                    try
                    {
                        BeginInvoke((MethodInvoker)delegate
                        {
                            if (prep != pr) return;
                            status.Text = string.Format(T.Get("prep.status"), n, of);
                            playButton.Text = T.Get("prep.now");
                        });
                    }
                    catch { }
                };
                pr.Exited += delegate
                {
                    try
                    {
                        BeginInvoke((MethodInvoker)delegate
                        {
                            if (prep != pr) return;   // stopped by PLAY NOW: the game is already on its way
                            prep = null; prepDone = true;
                            playButton.Text = T.Get("play");
                            status.Text = "";
                            Play();
                        });
                    }
                    catch { }
                };
                pr.Start();
                prep = pr;
                try { pr.PriorityClass = ProcessPriorityClass.BelowNormal; } catch { }
                pr.BeginOutputReadLine();
            }
            catch { prep = null; prepDone = true; return false; }   // it couldn't start: the game starts as before
            finally { if (wasAff != IntPtr.Zero) { try { me.ProcessorAffinity = wasAff; } catch { } } }
            return true;
        }

        void Play()
        {
            if (strip.Busy) { status.Text = T.Get("busy"); return; }
            if (prep != null) StopPrepare();   // PLAY NOW while the shaders are being prepared
            if (running || GameRunning()) { status.Text = T.Get("already"); return; }
            // Play is greyed while the game can't start, and the Play page says why (--play gets here anyway).
            if (!CanStart()) { status.Text = Warning(); ShowPage("nav.play"); return; }
            if (!File.Exists(P.Vol) && P.VolInPieces() && File.Exists(P.FixFiles))
            {
                // GT.VOL in pieces: asked in the strip, joined by fix_game_files.ps1 with no window (the bar follows the
                // joined file's size), then Play goes on by itself.
                long total = 0;
                try { foreach (var f in Directory.GetFiles(Path.GetDirectoryName(P.Vol), Path.GetFileName(P.Vol) + ".666*")) total += new FileInfo(f).Length; } catch { }
                strip.Ask("vol.ask", "vol.text", "vol.join", "ask.notnow", delegate
                {
                    var j = new HelperJob { TitleKey = "vol.title", StartKey = "st.join", Script = P.FixFiles, Log = "fix_game_files", DoneKey = "vol.done",
                                            DoneFiles = new[] { P.Vol }, WatchPath = P.Vol + ".joining", WatchTotal = total };
                    j.Ended = delegate (bool ok)
                    {
                        if (!ok) { status.Text = T.Get("vol.failed"); return; }
                        BeginInvoke((MethodInvoker)delegate { strip.HideIfDone(); Play(); });
                    };
                    StartJob(j);
                }, null);
                return;
            }
            // LAN play's address and id (PrepareLan), saved with the rest just below.
            PrepareLan();
            // Every change was written when it was made; this only catches one the file couldn't take then (it was open).
            SaveQuiet();
            // The shaders first (gt5.exe --prepare-shaders): after an update, everything this PC has drawn is made again
            // with the new version before the game starts. It ends at once when nothing changed; while it works, PLAY NOW
            // starts the game straight away (what isn't made yet is made when first drawn, as before).
            if (PrepareFirst()) return;
            // In an online party: the party's copy of play.bat (PartyBat), with this PC's party address.
            string bat = P.PlayBat;
            if (PartyIn())
            {
                if (PStr(partyStatus, "state") != "running") { status.Text = T.Get("party.starting"); return; }
                bat = PartyBat();
                if (bat == null) { status.Text = T.Get("party.nobat"); return; }
            }
            Process cmd;
            // Processors the install's check found calculating wrongly (pc-check.ps1, .gt5\pc-check.json) are left out
            // of the game as they were out of the build: the launcher's own processor set, inherited by play.bat and
            // gt5.exe, for the moment it starts them.
            Process me = Process.GetCurrentProcess();
            IntPtr wasAff = IntPtr.Zero;
            long good = GoodProcessors();
            if (good != 0) { try { wasAff = me.ProcessorAffinity; me.ProcessorAffinity = new IntPtr(good); } catch { wasAff = IntPtr.Zero; } }
            try
            {
                var psi = new ProcessStartInfo("cmd.exe", "/c \"\"" + bat + "\"\"");
                psi.WorkingDirectory = P.Gt5; psi.UseShellExecute = false; psi.CreateNoWindow = true;
                psi.WindowStyle = ProcessWindowStyle.Hidden;
                cmd = Process.Start(psi);
            }
            catch { status.Text = T.Get("nostart"); return; }
            finally { if (wasAff != IntPtr.Zero) { try { me.ProcessorAffinity = wasAff; } catch { } } }
            running = true;
            playButton.Text = T.Get("running"); playButton.Enabled = false;
            HideReportLine();   // a new run: the line was about the one before
            ProblemReport.Log(P, "play: the game is starting" + (VulkanChosen() ? " (Vulkan)" : ""));
            status.Text = T.Get("started");
            string mode = S.Get("GT5_LAUNCH_WINDOW");
            // The game places its own window (borderless at the desktop's size, a maximized window, or its last place)
            // when it makes it, on DirectX 12. The Vulkan window doesn't yet: there the launcher still sets the mode.
            bool place = VulkanChosen();
            // Ticked = "1"; unticked writes nothing (before, unticking did nothing: the test was for "0").
            bool hide = S.Get("GT5_LAUNCHER_HIDE") == "1";
            DateTime start = DateTime.Now;
            runStart = start;
            // The game's report files of this run are the ones written from here on (2 s spare for a FAT drive's clock).
            DateTime since = start.AddSeconds(-2);
            var th = new Thread(delegate ()
            {
                // Report files already there belong to runs before this one: marked as dealt with, so a later look at
                // the last run (CheckLastRun) never takes one of them for this run's.
                ProblemReport.MarkOldReports(P, since);
                Process game = null;
                for (int i = 0; i < 300 && game == null && !cmd.HasExited; i++)
                {
                    Thread.Sleep(200);
                    foreach (var pr in Process.GetProcessesByName("gt5"))
                    {
                        try { if (string.Equals(pr.MainModule.FileName, P.Exe, StringComparison.OrdinalIgnoreCase)) { game = pr; break; } } catch { }
                    }
                }
                if (game != null)
                {
                    IntPtr hwnd = IntPtr.Zero;
                    for (int i = 0; i < 300 && !game.HasExited; i++)
                    {
                        game.Refresh(); hwnd = game.MainWindowHandle;
                        if (hwnd != IntPtr.Zero) break;
                        Thread.Sleep(200);
                    }
                    if (hwnd != IntPtr.Zero)
                    {
                        if (hide) try { BeginInvoke((MethodInvoker)delegate { WindowState = FormWindowState.Minimized; }); } catch { }
                        if (place) { Thread.Sleep(600); ApplyWindowMode(hwnd, mode); }
                    }
                    // While it runs, its log every 3 s: a freeze report ([HANG]: no picture for 8 s) puts the report line up
                    // at once, the launcher staying where it is (nothing comes over the game); the game drawing again takes
                    // the line away unless the player used it.
                    var hang = new HangWatch(Path.Combine(P.Logs, "play.err"));
                    try
                    {
                        while (!game.WaitForExit(3000))
                        {
                            int change = hang.Poll();
                            if (change != 0) try { BeginInvoke((MethodInvoker)delegate { FreezeChanged(change > 0); }); } catch { }
                        }
                    }
                    catch { }
                }
                // gt5.exe is play.bat's last command, so cmd's exit code is the game's.
                int code = int.MinValue;
                try { cmd.WaitForExit(); code = cmd.ExitCode; } catch { }
                // The game's own ends: 0 (the player quit), 20 (its graphics couldn't start), 21 (its graphics stopped
                // while it ran: the card or its driver) and 22 (it was built for a processor this PC's doesn't match,
                // src/gt5_cpuguard.c): for 20, 21 and 22 the game has already said so in a message of its own, so nothing
                // more is said here.
                bool own = code == 0 || code == 20 || code == 21 || code == 22 || code == int.MinValue;
                // Any other end (a crash its own handler couldn't report, or a virus scanner stopping it) is usually in
                // Windows' own records: that goes where a report will carry it, not on the screen.
                string why = own ? null : WindowsSaysWhy(start);
                try
                {
                    var tail = "\r\n[launcher] the game ended with exit code " + (code == int.MinValue ? "?" : code.ToString(CultureInfo.InvariantCulture)) +
                               (why != null ? "; Windows says: " + why : "") + "\r\n";
                    // 21 too: a later look at this run (CheckLastRun, a report) reads it there.
                    if (!own || code == 21) File.AppendAllText(Path.Combine(P.Logs, "play.err"), tail);
                }
                catch { }
                // How the run ended, from its exit code, its log and the game's own report files of this run
                // (ProblemReport.Classify): a crash, a freeze, graphics that stopped or a start that never showed a
                // picture gets the report line.
                RunVerdict verdict = null;
                double secs = (DateTime.Now - start).TotalSeconds;
                try { verdict = ProblemReport.Classify(P, Path.Combine(P.Logs, "play.err"), code == int.MinValue ? (int?)null : code, secs, since); } catch { }
                ProblemReport.Log(P, "play: the game ended, exit code " + (code == int.MinValue ? "?" : ProblemReport.CodeText(code)) +
                                     string.Format(CultureInfo.InvariantCulture, " after {0:0} s", secs) +
                                     (verdict == null ? "" : ": " + ProblemReport.KindText(verdict) + (verdict.Picture ? "" : ", no picture shown")));
                if (verdict != null) ProblemReport.LogReports(P, verdict, "this run");
                try
                {
                    BeginInvoke((MethodInvoker)delegate
                    {
                        running = false;
                        prepDone = false;   /* the next Play looks at the shaders' stamp again (settings may change) */
                        playButton.Text = T.Get("play");
                        if (WindowState == FormWindowState.Minimized) WindowState = FormWindowState.Normal;
                        Activate();
                        status.Text = T.Get(own ? "stopped" : "crashed");
                        if (code == 22 && verdict != null && verdict.Cpu != 0) CpuNeedsBuild(verdict.Cpu, true);
                        if (verdict != null && verdict.Kind != RunEnd.Fine && !ProblemReport.Seen(P, verdict.Key)) ShowReportLine(verdict);
                        // The game's own menu (F1) may have changed settings: every list shows the file as it is now.
                        ReloadSettings();
                        RefreshPlayButton();
                    });
                }
                catch { }
            });
            th.IsBackground = true; th.Start();
        }

        // The processor set the install's check left (pc-check.ps1 writes .gt5\pc-check.json: this processor's name,
        // the count, the ones that failed and when), as an affinity mask; 0 = all of them (no record, a record for
        // another processor, nothing failed, more than 64, or too few left). pcBad and pcDate: for the Play page's line.
        List<int> pcBad = new List<int>();
        string pcDate = "";
        long GoodProcessors()
        {
            pcBad = new List<int>(); pcDate = "";
            try
            {
                string f = Path.Combine(P.Root ?? P.Gt5, ".gt5", "pc-check.json");
                if (!File.Exists(f)) return 0;
                var d = new JavaScriptSerializer().Deserialize<Dictionary<string, object>>(File.ReadAllText(f));
                object o;
                int n = Environment.ProcessorCount;
                if (n > 64 || !d.TryGetValue("logical", out o) || Convert.ToInt32(o, CultureInfo.InvariantCulture) != n) return 0;
                string cpu = "";
                try
                {
                    using (var k = Microsoft.Win32.Registry.LocalMachine.OpenSubKey(@"HARDWARE\DESCRIPTION\System\CentralProcessor\0"))
                        if (k != null) cpu = Convert.ToString(k.GetValue("ProcessorNameString")).Trim();
                }
                catch { }
                if (d.TryGetValue("processor", out o) && o != null && cpu != "" && !string.Equals(Convert.ToString(o).Trim(), cpu, StringComparison.OrdinalIgnoreCase)) return 0;
                if (!d.TryGetValue("bad", out o) || o == null) return 0;
                var bad = new List<int>();
                var arr = o as System.Collections.IEnumerable;
                if (arr != null && !(o is string)) foreach (var x in arr) bad.Add(Convert.ToInt32(x, CultureInfo.InvariantCulture));
                else bad.Add(Convert.ToInt32(o, CultureInfo.InvariantCulture));   // ConvertTo-Json writes a list of one as a number
                long mask = 0; int left = 0;
                for (int i = 0; i < n; i++) if (!bad.Contains(i)) { mask |= 1L << i; left++; }
                if (bad.Count == 0 || left < 2) return 0;
                // the day of the check that found them ("found"), else of the last check ("when")
                if ((d.TryGetValue("found", out o) && o != null && Convert.ToString(o) != "") || (d.TryGetValue("when", out o) && o != null))
                    pcDate = Convert.ToString(o, CultureInfo.InvariantCulture);
                if (pcDate.Length > 10) pcDate = pcDate.Substring(0, 10);
                bad.Sort(); pcBad = bad;
                return mask;
            }
            catch { return 0; }
        }

        // The launcher keeps off them itself, so everything it starts does too (the game, the helpers that build or
        // convert, the update window); after Check again it takes the new result: the set it had before, when none
        // failed. gt5.exe also reads the record itself (GT5\src\gt5_cpus.cpp), started from here or not.
        IntPtr pcWas = IntPtr.Zero;
        void KeepOffBadProcessors()
        {
            try
            {
                if (Environment.ProcessorCount > 64) return;
                Process me = Process.GetCurrentProcess();
                if (pcWas == IntPtr.Zero) pcWas = me.ProcessorAffinity;
                long was = pcWas.ToInt64(), good = GoodProcessors();
                long want = good == 0 ? was : ((was & good) != 0 ? (was & good) : good);
                if (me.ProcessorAffinity.ToInt64() != want) me.ProcessorAffinity = new IntPtr(want);
            }
            catch { }
        }

        // The Play page's line when the PC's check left processors out (nothing on a PC where none failed), with Check
        // again (pc-check.ps1 -Save: a fresh check; one that passes gives them back) and What to do (the README).
        Action AddPcCheckLine(Panel p, int y)
        {
            KeepOffBadProcessors();
            var line = new Label { ForeColor = Look.Dim, AutoSize = true, Location = new Point(0, y), MaximumSize = new Size(700, 0), Font = Look.F(10f, FontStyle.Regular), Visible = false };
            var again = new FlatButton(T.Get("cpu.again"), Look.Panel, Look.NavHot) { Location = new Point(0, y + 48), Size = new Size(170, 32), Visible = false };
            var more = new FlatButton(T.Get("cpu.more"), Look.Panel, Look.NavHot) { Location = new Point(180, y + 48), Size = new Size(170, 32), Visible = false };
            string script = P.Root == null ? null : Path.Combine(P.Root, "pc-check.ps1");
            more.Click += delegate { OpenLink("https://github.com/MormonFTP-hub/gt5-recomp/blob/main/docs/FAQ.md#processor-check"); };
            again.Click += delegate
            {
                if (strip.Busy || running || GameRunning()) { status.Text = T.Get("busy"); return; }
                var j = new HelperJob { TitleKey = "cpu.title", Script = script, Log = "pc-check", DoneKey = "cpu.done" };
                j.Args.Add("-Save");
                j.Ended = delegate (bool ok) { KeepOffBadProcessors(); };
                StartJob(j);
            };
            p.Controls.Add(line); p.Controls.Add(again); p.Controls.Add(more);
            return delegate
            {
                GoodProcessors();
                bool show = pcBad.Count > 0;
                if (show)
                {
                    string last = pcBad[pcBad.Count - 1].ToString(CultureInfo.InvariantCulture);
                    string ids = pcBad.Count == 1 ? last : string.Format(T.Get("cpu.and"), string.Join(", ", pcBad.GetRange(0, pcBad.Count - 1)), last);
                    line.Text = string.Format(T.Get(pcBad.Count == 1 ? "cpu.line1" : "cpu.line"), ids, pcDate);
                }
                line.Visible = more.Visible = show;
                again.Visible = show && script != null && File.Exists(script);
            };
        }

        // Why Windows ended the game, when it recorded it while the game ran: an Application Error for
        // gt5.exe (the exception and the module it was in) or Microsoft Defender acting on a GT5 file.
        // Null when there's nothing, or the logs can't be read.
        static string WindowsSaysWhy(DateTime since)
        {
            var found = new List<string>();
            long ms = (long)(DateTime.Now - since).TotalMilliseconds + 15000;
            try
            {
                var q = new EventLogQuery("Application", PathType.LogName,
                    "*[System[Provider[@Name='Application Error'] and EventID=1000 and TimeCreated[timediff(@SystemTime) <= " + ms + "]]]");
                using (var r = new EventLogReader(q))
                    for (EventRecord e = r.ReadEvent(); e != null; e = r.ReadEvent())
                        using (e)
                        {
                            var p = e.Properties;
                            if (p.Count < 8 || !string.Equals(Convert.ToString(p[0].Value), "gt5.exe", StringComparison.OrdinalIgnoreCase)) continue;
                            string s = string.Format("gt5.exe crashed with exception 0x{0} in {1} at offset {2}",
                                Convert.ToString(p[6].Value), Convert.ToString(p[3].Value), Convert.ToString(p[7].Value));
                            if (!found.Contains(s)) found.Add(s);
                        }
            }
            catch { }
            try
            {
                var q = new EventLogQuery("Microsoft-Windows-Windows Defender/Operational", PathType.LogName,
                    "*[System[(EventID=1116 or EventID=1117) and TimeCreated[timediff(@SystemTime) <= " + ms + "]]]");
                using (var r = new EventLogReader(q))
                    for (EventRecord e = r.ReadEvent(); e != null; e = r.ReadEvent())
                        using (e)
                        {
                            string d = null;
                            try { d = e.FormatDescription(); } catch { }
                            if (d == null || d.IndexOf("gt5", StringComparison.OrdinalIgnoreCase) < 0) continue;
                            string s = "Microsoft Defender " + (e.Id == 1117 ? "acted on" : "flagged") + " a GT5 file (Windows Security, Protection history)";
                            if (!found.Contains(s)) found.Add(s);
                        }
            }
            catch { }
            return found.Count == 0 ? null : string.Join("; ", found.ToArray());
        }

        // -- the report line: after a crash or a freeze, one sentence at the bottom with "Save a report", "Open the report
        // page" and a small x; nothing red, nothing over the game. A run's line goes for good once one of them is used.
        // A run the game left a note about (its own report file, logs\freeze_*.txt / crash_*.txt) or whose graphics
        // stopped has one button instead, "Make a report": the ZIP with the note in it, then the report page (MakeReport).
        void BuildReportLine(Panel bottom)
        {
            repSave = ReportButton(T.Get("rep.save")); repPage = ReportButton(T.Get("rep.page")); repHide = ReportButton("×");
            repMake = ReportButton(T.Get("rep.make"));
            repHide.Width = 30; repHide.AccessibleName = T.Get("rep.hide");
            repSave.Click += delegate { SaveReport(); };
            repPage.Click += delegate { OpenReportPage(); };
            repMake.Click += delegate { MakeReport(); };
            repHide.Click += delegate { DismissReport(); };
            foreach (var b in new[] { repSave, repPage, repMake, repHide }) { b.Visible = false; bottom.Controls.Add(b); b.BringToFront(); }
            // Another message in the line (busy, an add-on's result, the next run): the buttons go with the sentence.
            status.TextChanged += delegate { if (repRun != null && status.Text != repText) HideReportLine(); };
            bottom.Resize += delegate { PlaceReport(); };
            if (repRun != null) { var r = repRun; repRun = null; ShowReportLine(r); }   // built again (the language changed)
        }

        static FlatButton ReportButton(string text)
        {
            var b = new FlatButton(text, Look.NavHot, Look.Line) { Font = Look.F(9.5f, FontStyle.Regular), Height = 30 };
            b.Width = TextRenderer.MeasureText(text, b.Font).Width + 26;
            return b;
        }

        void ShowReportLine(RunVerdict v)
        {
            if (status == null || status.IsDisposed || repSave == null) return;
            if (repRun == null) repBefore = status.Text;
            repRun = v;
            repOne = v.Note || v.Kind == RunEnd.Graphics;
            // Built again after its report was made (the language changed): the line as it was left.
            repSaved = v.Zip != null;
            repText = !repSaved ? T.Get(LineKey(v)) : repOne ? MadeText(v) : T.Get("rep.saved");
            status.Text = repText;
            repMake.Visible = repOne && !repSaved;
            repSave.Visible = !repOne && !repSaved;
            repPage.Visible = !repOne;
            repHide.Visible = true;
            repSave.Enabled = repMake.Enabled = true;
            PlaceReport();
        }

        // The line's sentence: with "saved a note" when the game left a report file of its own.
        static string LineKey(RunVerdict v)
        {
            if (v.Kind == RunEnd.Graphics) return v.Note ? "rep.gpu.note" : "rep.gpu";
            if (v.Note) return v.Kind == RunEnd.Crash ? "rep.crash.note" : "rep.freeze.note";
            return v.Kind == RunEnd.Freeze ? "rep.freeze" : v.Kind == RunEnd.NoStart ? "rep.nostart" : "crashed";
        }

        // Where the report went (its file name only: the folder would name the Windows user).
        static string MadeText(RunVerdict v)
        {
            return string.Format(T.Get(v.ZipDesk ? "rep.made.desk" : "rep.made.logs"), v.Zip);
        }

        void HideReportLine()
        {
            repRun = null;
            foreach (var b in new[] { repSave, repPage, repMake, repHide }) if (b != null && !b.IsDisposed) b.Visible = false;
            if (status != null && !status.IsDisposed && playButton != null) status.Width = Math.Max(100, playButton.Left - 48);
        }

        // The buttons right after the sentence, the line's label no wider than its words (nothing under the buttons).
        // A sentence too long for the room before PLAY (a long translation) goes onto a second line instead.
        void PlaceReport()
        {
            if (repRun == null || status == null || status.IsDisposed) return;
            // (Not b.Visible: that says false for every control of a window not shown yet.)
            FlatButton[] shown = repOne ? (repSaved ? new[] { repHide } : new[] { repMake, repHide })
                                        : (repSaved ? new[] { repPage, repHide } : new[] { repSave, repPage, repHide });
            int buttons = 6;
            foreach (var b in shown) buttons += b.Width + 8;
            int want = TextRenderer.MeasureText(status.Text, status.Font).Width + 8;
            int room = playButton == null ? 0 : playButton.Left - 16 - status.Left - buttons;
            status.Width = room >= 160 ? Math.Min(want, room) : want;   // (PLAY not placed yet: as before)
            int x = status.Left + status.Width + 6;
            int y = status.Top + (status.Height - repSave.Height) / 2;
            foreach (var b in shown)
            {
                b.Location = new Point(x, y); x += b.Width + 8;
            }
        }

        void SetReportText(string key) { repText = T.Get(key); status.Text = repText; PlaceReport(); }

        // One ZIP on the desktop, shown in Explorer (made on a thread: a long log takes a moment).
        void SaveReport()
        {
            var v = repRun;
            if (v == null) return;
            repSave.Enabled = false;
            var th = new Thread(delegate ()
            {
                string zip = null;
                try { zip = ProblemReport.Save(P, v, null, null); } catch { }
                try
                {
                    BeginInvoke((MethodInvoker)delegate
                    {
                        if (repRun != v) return;
                        if (zip == null) { repSave.Enabled = true; SetReportText("rep.notsaved"); return; }
                        v.Used = true;
                        v.Zip = Path.GetFileName(zip);
                        ProblemReport.MarkSeen(P, v);
                        ProblemReport.Log(P, "report: saved as " + Path.GetFileName(zip));
                        repSaved = true;
                        repSave.Visible = false;
                        SetReportText("rep.saved");
                        try { Process.Start("explorer.exe", "/select,\"" + zip + "\""); } catch { }
                    });
                }
                catch { }
            });
            th.IsBackground = true; th.Start();
        }

        // GitHub's new-issue form in the browser, with a title, the version and the PC's parts (ProblemReport.IssueUrl):
        // nothing else is in the link and nothing is sent; the player attaches the ZIP there.
        void OpenReportPage()
        {
            var v = repRun;
            if (v == null) return;
            v.Used = true;
            ProblemReport.MarkSeen(P, v);
            ProblemReport.Log(P, "report: the report page was opened");
            try { Process.Start(new ProcessStartInfo(ProblemReport.IssueUrl(P, v, Gpu)) { UseShellExecute = true }); } catch { }
        }

        // The one button: the ZIP as Save a report makes it, with the game's own report files of that run in it, shown
        // in Explorer; then the report page (a short summary of the game's note in its text); then the line says where
        // the ZIP is. Nothing is sent. When the ZIP can't be made, the line says so and the button stays.
        void MakeReport()
        {
            var v = repRun;
            if (v == null) return;
            repMake.Enabled = false;
            var th = new Thread(delegate ()
            {
                string zip = null, url = null;
                int notes = 0;
                try { zip = ProblemReport.Save(P, v, null, null); } catch { }
                if (zip != null)
                {
                    try { notes = ProblemReport.RunReports(P, v).Count; } catch { }
                    try { url = ProblemReport.IssueUrl(P, v, Gpu); } catch { }
                }
                try
                {
                    BeginInvoke((MethodInvoker)delegate
                    {
                        if (repRun != v) return;
                        if (zip == null) { repMake.Enabled = true; SetReportText("rep.notsaved"); return; }
                        v.Used = true;
                        v.Zip = Path.GetFileName(zip);
                        v.ZipDesk = !string.Equals(Path.GetDirectoryName(zip), Path.Combine(P.Logs, "reports"), StringComparison.OrdinalIgnoreCase);
                        ProblemReport.MarkSeen(P, v);
                        ProblemReport.Log(P, "report: made " + v.Zip + (v.ZipDesk ? " on the desktop" : " in GT5\\logs\\reports") + " with " +
                                             notes + " report file(s) of the game in it; the report page was opened");
                        repSaved = true;
                        repMake.Visible = false;
                        repText = MadeText(v);
                        status.Text = repText;
                        PlaceReport();
                        // Explorer first, the page after it: the browser comes out on top, the ZIP ready to drag onto it.
                        try { Process.Start("explorer.exe", "/select,\"" + zip + "\""); } catch { }
                        if (url != null) try { Process.Start(new ProcessStartInfo(url) { UseShellExecute = true }); } catch { }
                    });
                }
                catch { }
            });
            th.IsBackground = true; th.Start();
        }

        void DismissReport()
        {
            var v = repRun;
            if (v == null) return;
            ProblemReport.MarkSeen(P, v);
            string before = repBefore;
            HideReportLine();
            status.Text = before ?? "";
        }

        // The game froze (a [HANG] report in its log) or draws again, while it runs. A report made from this line has
        // the game's report files written since the start of the run (Since).
        void FreezeChanged(bool frozen)
        {
            if (!running) return;
            if (frozen)
            {
                if (repRun != null) return;
                var v = new RunVerdict { Kind = RunEnd.Freeze, Key = ProblemReport.RunKey(Path.Combine(P.Logs, "play.err")), Since = runStart.AddSeconds(-2) };
                if (!ProblemReport.Seen(P, v.Key)) ShowReportLine(v);
            }
            else if (repRun != null && repRun.Kind == RunEnd.Freeze && !repRun.Used)
            {
                string before = repBefore;
                HideReportLine();
                status.Text = before ?? "";
            }
        }

        // At start: the last run, when it crashed, froze, lost its graphics or showed nothing in the last three days and
        // its line wasn't dismissed or used (the game's own report files of the last three days count, ProblemReport.LastRun).
        void CheckLastRun()
        {
            var th = new Thread(delegate ()
            {
                try
                {
                    string err = Path.Combine(P.Logs, "play.err");
                    // The last update didn't finish building the game: say so and keep Update now on (no report line
                    // for a run of the old game in between).
                    if (BuildPending(P))
                    {
                        if (!GameRunning()) BeginInvoke((MethodInvoker)delegate { if (!running) UpdateUnfinished(); });
                        return;
                    }
                    // The last start stopped because the game was built for another processor: no report line, the words
                    // and Update now instead (asked right after that start; here only said).
                    int cpu = ProblemReport.CpuRefused(P);
                    if (cpu != 0)
                    {
                        if (!GameRunning()) BeginInvoke((MethodInvoker)delegate { if (!running) CpuNeedsBuild(cpu, false); });
                        return;
                    }
                    if (!File.Exists(err) || (DateTime.Now - File.GetLastWriteTime(err)).TotalDays > 3 || GameRunning()) return;
                    var v = ProblemReport.LastRun(P);
                    if (v.Kind == RunEnd.Fine || ProblemReport.Seen(P, v.Key)) return;
                    ProblemReport.LogReports(P, v, "the last run, seen at start");
                    BeginInvoke((MethodInvoker)delegate { if (!running && repRun == null) ShowReportLine(v); });
                }
                catch { }
            });
            th.IsBackground = true; th.Start();
        }

        void ApplyWindowMode(IntPtr hwnd, string mode)
        {
            try
            {
                if (mode == "max") { ShowWindow(hwnd, 3); return; }   // SW_MAXIMIZE
                if (mode != "borderless") return;
                var scr = Screen.FromHandle(hwnd).Bounds;
                int style = GetWindowLong(hwnd, GWL_STYLE);
                SetWindowLong(hwnd, GWL_STYLE, (style & ~WS_OVERLAPPEDWINDOW) | WS_POPUP | WS_VISIBLE);
                SetWindowPos(hwnd, IntPtr.Zero, scr.X, scr.Y, scr.Width, scr.Height, 0x0020 | 0x0040);   // FRAMECHANGED | SHOWWINDOW
                SetForegroundWindow(hwnd);
            }
            catch { }
        }
    }

    // ---- Problem reports: after a crash or a freeze ----------------------------------------------------
    // How a run ended, from its exit code and GT5\logs\play.err (one file a run: play.bat keeps the one before as
    // play.prev.err): a crash ([CRASH] / [ABORT] lines, or an exit code that isn't one of the game's own after it had
    // shown pictures), a freeze (a [HANG] report the game didn't recover from) or a start that never showed a picture.
    // Graphics: the renderer stopped for good (a graphics driver reset, a card that hung or went away): exit code 21,
    // or the game's own report file says "graphics stopped".
    enum RunEnd { Fine, Crash, Freeze, NoStart, Graphics }

    class RunVerdict
    {
        public RunEnd Kind = RunEnd.Fine;
        public string Key = "";          // which run (ProblemReport.RunKey)
        public bool Picture;             // it showed at least one picture
        public int? Code;                // its exit code, when known
        public double Seconds = -1;      // how long it ran, when known
        public string Windows = "";      // what Windows recorded about its end (the launcher's own line in play.err)
        public string Disc = "";         // the game's title ID (BCES00569, BCUS98114, ...)
        public bool Used;                // the player saved a report or opened the report page
        public int Cpu;                  // the game's start-up check refused this processor: 1 build again here, 2 too old
        public readonly List<string> Lines = new List<string>();   // the log lines that say what happened
        // The game's own report files of this run (GameReport), newest first, at most 3: the ones that say the game
        // went on afterwards too (they go in the ZIP but say nothing about how the run ended).
        public readonly List<GameReport> Reports = new List<GameReport>();
        public bool Note;                // one of them says how the run ended: the line has the one button (MakeReport)
        public DateTime Since;           // a line shown while the game runs: when the run started (its report files are
                                         // looked up when the report is made); else DateTime.MinValue
        public string Zip;               // the report made for it (file name only), once made
        public bool ZipDesk;             // ... on the desktop (else in GT5\logs\reports)
    }

    // One report file the game wrote itself (the freeze job, 10 Dec 2026): logs\freeze_<yyyymmdd-hhmmss>.txt or
    // logs\crash_<...>.txt beside play.err. Its first line is "GT5 Recomp problem report 1", then "key: value" lines
    // (kind, summary, when, uptime, release, game, renderer, gpu, cpu, os, memory, screen, where), then sections that
    // each start "== ". A section "== after" means the game went on afterwards: a long stall, not how the run ended.
    class GameReport
    {
        public string FullPath;          // its full path (never logged, never in a link)
        public string Name;              // its file name
        public DateTime Made;            // from its name (else its time)
        public bool After;               // the game went on afterwards
        public readonly Dictionary<string, string> Head = new Dictionary<string, string>();
        public string Get(string key) { string s; return Head.TryGetValue(key, out s) ? s : ""; }
        // kind crash: a crash; graphics stopped: the graphics; any other (game stopped, stopped before the first
        // picture, picture stopped, test: <name>): a freeze. A file cut short before its kind: by its name.
        public RunEnd Verdict
        {
            get
            {
                string k = Get("kind").ToLowerInvariant();
                if (k == "") return Name.StartsWith("crash_", StringComparison.OrdinalIgnoreCase) ? RunEnd.Crash : RunEnd.Freeze;
                return k == "crash" ? RunEnd.Crash : k == "graphics stopped" ? RunEnd.Graphics : RunEnd.Freeze;
            }
        }
    }

    // play.err read as it grows while the game runs: +1 when a freeze report starts, -1 when the game draws again within
    // ProblemReport.LongFreeze s (a longer freeze keeps its line: it counts at the end too).
    class HangWatch
    {
        readonly string path;
        long at;
        string part = "";
        bool open;
        public HangWatch(string path) { this.path = path; }
        public int Poll()
        {
            bool was = open, longOne = false;
            try
            {
                using (var f = new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.ReadWrite | FileShare.Delete))
                {
                    long len = f.Length;
                    if (len < at) { at = 0; part = ""; }                               // a new run started the file again
                    if (len - at > (8L << 20)) { at = len - (8L << 20); part = ""; }   // only the newest 8 MB
                    if (len > at)
                    {
                        f.Seek(at, SeekOrigin.Begin);
                        var b = new byte[len - at];
                        int n = 0, r;
                        while (n < b.Length && (r = f.Read(b, n, b.Length - n)) > 0) n += r;
                        at += n;
                        string text = part + Encoding.UTF8.GetString(b, 0, n);
                        int last = text.LastIndexOf('\n');
                        part = last < 0 ? text : text.Substring(last + 1);
                        if (part.Length > 65536) part = "";
                        if (last >= 0)
                            foreach (var l in text.Substring(0, last).Split('\n'))
                            {
                                if (!l.StartsWith("[HANG]", StringComparison.Ordinal)) continue;
                                if (ProblemReport.HangLine.IsMatch(l)) open = true;
                                else if (open && l.StartsWith("[HANG] flips again", StringComparison.Ordinal))
                                {
                                    open = false;
                                    if (ProblemReport.AgainSeconds(l) >= ProblemReport.LongFreeze) longOne = true;
                                }
                            }
                    }
                }
            }
            catch { }
            if (longOne && !open) return was ? 0 : 1;   // a long one (begun and ended between two looks, maybe): its line stays
            if (open == was) return 0;
            return open ? 1 : -1;
        }
    }

    // The report the player saves (one ZIP of a few MB at most) and the page they open. Nothing is ever sent by the
    // launcher. Everything in the ZIP passes through Scrubber first: no Windows user name, no PC name and no folder
    // outside the game's own.
    static class ProblemReport
    {
        const string Repo = "https://github.com/MormonFTP-hub/gt5-recomp";
        static readonly Encoding Utf8Strict = new UTF8Encoding(false, true);
        // A picture reached the screen: the renderers' first-frame lines, their 5-second counts, or a freeze report
        // (one comes only after pictures).
        static readonly Regex PictureLine = new Regex(@"^\[(live-draw\] (frame|flip) \d|present\] [1-9]|pacing\] |frame-time\] |stutter\] 5 s to t=\d+ s: [1-9]|framegen\] version|menu\] (settings|in-game) menu ready|HANG\] the game has asked|RSX vulkan\] (engine: async shaders|engine: depth read|\[slow-frame\]))", RegexOptions.CultureInvariant);
        internal static readonly Regex HangLine = new Regex(@"^\[HANG\] .*\bno (flip|picture) for\b", RegexOptions.CultureInvariant);
        static readonly Regex AgainLine = new Regex(@"^\[HANG\] flips again .*\bafter (\d+) s\b", RegexOptions.CultureInvariant);
        // A freeze the game came back from still counts when the picture stood still this long (the game's report
        // comes after 8 s).
        internal const int LongFreeze = 10;
        // "[HANG] flips again (flip 1826) after 18 s without one": 18 (0 when the line doesn't say).
        internal static int AgainSeconds(string l)
        {
            var m = AgainLine.Match(l);
            int s;
            return m.Success && int.TryParse(m.Groups[1].Value, NumberStyles.Integer, CultureInfo.InvariantCulture, out s) ? s : 0;
        }
        static readonly Regex EndLine = new Regex(@"^\[launcher\] the game ended with exit code (-?\d+)(?:; Windows says: (.*))?", RegexOptions.CultureInvariant);
        static readonly Regex DiscId = new Regex(@"\b(BC[AEJKU]S\d{5}|BL[AEJKU]S\d{5})\b", RegexOptions.CultureInvariant);
        // Lines worth keeping from the middle of a long log: the PC's parts and the settings in use.
        static readonly Regex KeyLine = new Regex(@"^\[(gpu|settings|launcher|exit-chain|mods|spu-native|res-scale|upscale|fsr|shaders|cellVideoOut|threads\] every|win\] |menu\] settings menu|framegen\] (NVIDIA|AMD|version)|cellAudio\] sound|wheel\] (found|no)|RSX vulkan\] (using|device)|present\] vertical|freeze\] report written)", RegexOptions.CultureInvariant);
        static readonly Regex Secret = new Regex(@"^(\s*set\s+""?)([A-Z0-9_]*(TOKEN|PASSWORD|PASSWD|SECRET|API_?KEY|AUTH)[A-Z0-9_]*)=([^""\r\n]*)", RegexOptions.Multiline | RegexOptions.IgnoreCase | RegexOptions.CultureInvariant);
        // The game's own report files (GameReport): their names, and its line in play.err when it wrote one
        // ("[freeze] report written: logs\freeze_20261210-140533.txt (game stopped)").
        static readonly Regex ReportName = new Regex(@"^(?:freeze|crash)_(\d{8}-\d{6})(?:[-_]\d+)?\.txt$", RegexOptions.IgnoreCase | RegexOptions.CultureInvariant);
        static readonly Regex ReportLine = new Regex(@"^\[freeze\] report written: .*?\b((?:freeze|crash)_\d{8}-\d{6}(?:[-_]\d+)?\.txt)", RegexOptions.IgnoreCase | RegexOptions.CultureInvariant);
        // A path in a report's header value (what the scrubber left of one, too): left out of the report page's text.
        static readonly Regex PathWord = new Regex(@"\S*(?:\\|[A-Za-z]:/|%[A-Za-z][A-Za-z0-9()]*%|<folder>)\S*", RegexOptions.CultureInvariant);

        // Which run: play.err's first 4 KB (its thread ids and times differ every run), and its time when shorter.
        public static string RunKey(string err)
        {
            try
            {
                byte[] b;
                using (var f = new FileStream(err, FileMode.Open, FileAccess.Read, FileShare.ReadWrite | FileShare.Delete)) b = ReadBytes(f, 4096);
                string k;
                using (var sha = System.Security.Cryptography.SHA1.Create()) k = BitConverter.ToString(sha.ComputeHash(b), 0, 10).Replace("-", "");
                if (b.Length < 4096) k += "-" + File.GetLastWriteTimeUtc(err).Ticks.ToString(CultureInfo.InvariantCulture);
                return k;
            }
            catch { return ""; }
        }

        // How a run ended from its log and exit code alone (as before the game wrote report files of its own).
        public static RunVerdict Classify(string err, int? code, double seconds)
        {
            return Classify(null, err, code, seconds, DateTime.MaxValue);
        }

        // The last run (play.err), looked at later: at the launcher's start, or for a report saved from Help. Its report
        // files are the ones play.err names and the others of the last three days not dealt with yet (each new run marks
        // the ones before it as dealt with: MarkOldReports).
        public static RunVerdict LastRun(Paths p)
        {
            return Classify(p, Path.Combine(p.Logs, "play.err"), null, -1, DateTime.Now.AddDays(-3));
        }

        // p given: the game's own report files of the run count too (FindReports: the ones play.err names, and the
        // others written at or after since that weren't dealt with before). The newest that doesn't say the game went
        // on afterwards says how the run ended, unless its log is sure: [CRASH] / [ABORT] lines, or the graphics
        // stopped (exit code 21, or the renderer's "[win] the renderer stopped for good" line). A run with no report
        // file of its own is read from its log and exit code alone, as before.
        public static RunVerdict Classify(Paths p, string err, int? code, double seconds, DateTime since)
        {
            var v = new RunVerdict { Code = code, Seconds = seconds, Key = RunKey(err) };
            var lines = ReadLines(err);
            int crashAt = -1, hangAt = -1, longAt = -1, againAt = -1, gpuAt = -1, failAt = -1;
            bool hangOpen = false;
            int? logged = null;
            var named = new List<string>();
            for (int i = 0; i < lines.Count; i++)
            {
                string l = lines[i];
                if (l.Length == 0 || l[0] != '[') continue;
                if (!v.Picture && PictureLine.IsMatch(l)) v.Picture = true;
                if (crashAt < 0 && (l.StartsWith("[CRASH]", StringComparison.Ordinal) || l.StartsWith("[ABORT]", StringComparison.Ordinal))) crashAt = i;
                if (gpuAt < 0 && l.StartsWith("[win] the renderer stopped for good", StringComparison.Ordinal)) gpuAt = i;
                if (failAt < 0 && (l.StartsWith("[d3d-fail]", StringComparison.Ordinal) || l.StartsWith("[dred]", StringComparison.Ordinal))) failAt = i;
                if (l.StartsWith("[freeze] ", StringComparison.Ordinal) && named.Count < 16)
                {
                    var rm = ReportLine.Match(l);
                    if (rm.Success) named.Add(rm.Groups[1].Value.ToLowerInvariant());
                }
                if (l.StartsWith("[HANG]", StringComparison.Ordinal))
                {
                    if (HangLine.IsMatch(l)) { if (!hangOpen) hangAt = i; hangOpen = true; }
                    else if (hangOpen && l.StartsWith("[HANG] flips again", StringComparison.Ordinal))
                    {
                        // It drew again: a freeze all the same when the picture stood still for LongFreeze s or more.
                        hangOpen = false;
                        if (AgainSeconds(l) >= LongFreeze && longAt < 0) { longAt = hangAt; againAt = i; }
                    }
                }
                if (l.StartsWith("[launcher]", StringComparison.Ordinal))
                {
                    var m = EndLine.Match(l);
                    int c;
                    if (m.Success && int.TryParse(m.Groups[1].Value, NumberStyles.Integer, CultureInfo.InvariantCulture, out c)) { logged = c; v.Windows = m.Groups[2].Value; }
                }
                if (v.Disc == "" && i < 5000) { var d = DiscId.Match(l); if (d.Success) v.Disc = d.Groups[1].Value; }
                if (v.Cpu == 0 && i < 20) v.Cpu = CpuLine(l);
            }
            if (!v.Code.HasValue) v.Code = logged;
            if (crashAt >= 0)
            {
                v.Kind = RunEnd.Crash;
                for (int i = crashAt; i < lines.Count && v.Lines.Count < 40; i++)
                    if (lines[i].StartsWith("[CRASH]", StringComparison.Ordinal) || lines[i].StartsWith("[ABORT]", StringComparison.Ordinal)) v.Lines.Add(lines[i]);
            }
            else if (v.Code == 21 || gpuAt >= 0)
            {
                // The graphics stopped (rsx_null_backend_fatal(2): a driver reset, a card that hung or went away; the
                // game said so in a message and ended with 21). Before: read as "the window was closed", i.e. fine. It
                // comes before a [HANG] report: the picture stands still while that message waits for its OK.
                v.Kind = RunEnd.Graphics;
                int startAt = failAt >= 0 ? failAt : gpuAt >= 0 ? gpuAt : lines.Count;
                for (int i = startAt; i < lines.Count && v.Lines.Count < 24; i++)
                {
                    string l = lines[i];
                    if (l.StartsWith("[d3d-fail]", StringComparison.Ordinal) || l.StartsWith("[dred]", StringComparison.Ordinal) ||
                        l.StartsWith("[win] the renderer stopped", StringComparison.Ordinal)) v.Lines.Add(l);
                }
            }
            else if (hangOpen || longAt >= 0)
            {
                v.Kind = RunEnd.Freeze;
                // The report's first line, where the busiest threads were, and when it drew again.
                int at = hangOpen ? hangAt : longAt;
                for (int i = at; i < lines.Count && i < at + 400 && v.Lines.Count < 24; i++)
                {
                    string l = lines[i];
                    if (i == at || l.StartsWith("[HANG] host thread", StringComparison.Ordinal) || l.StartsWith("[HANG]     ", StringComparison.Ordinal)) v.Lines.Add(l);
                }
                if (!hangOpen) v.Lines.Add(lines[againAt]);
            }
            else if (v.Code.HasValue)
            {
                // The game's own ends: 0 (quit), 20 (its graphics couldn't start: it said so itself), 22 (built for
                // another processor: it said so itself, and Update is the fix, not a report); 21 is above. Any other
                // code is a crash once it had shown pictures, else a start that failed.
                int c = v.Code.Value;
                if (c == 20) v.Kind = RunEnd.NoStart;
                else if (c == 22) v.Kind = RunEnd.Fine;
                else if (c == 0) v.Kind = v.Picture ? RunEnd.Fine : RunEnd.NoStart;
                else v.Kind = v.Picture ? RunEnd.Crash : RunEnd.NoStart;
            }
            // The game's own report files of this run: the newest that doesn't say the game went on afterwards decides,
            // unless the log is sure (above). Those that say it went on go in the ZIP only.
            if (p != null)
            {
                v.Reports.AddRange(FindReports(p, since, named, true));
                foreach (var r in v.Reports)
                {
                    if (r.After) continue;
                    v.Note = true;
                    if (crashAt < 0 && v.Kind != RunEnd.Graphics) v.Kind = r.Verdict;
                    break;
                }
            }
            if (v.Kind != RunEnd.Fine && v.Lines.Count == 0)
                for (int i = Math.Max(0, lines.Count - 12); i < lines.Count; i++) if (lines[i].Trim() != "") v.Lines.Add(lines[i]);
            for (int i = 0; i < v.Lines.Count; i++) if (v.Lines[i].Length > 400) v.Lines[i] = v.Lines[i].Substring(0, 400) + " [...]";
            return v;
        }

        // src/gt5_cpuguard.c's line when it stopped the game at its start: "[cpu] built for avx2; this processor lacks
        // AVX2 ... (it has ...): the game has to be built again on this PC (Update in the launcher)" = 1, the same ending
        // "it is too old for the game" = 2; any other line 0.
        internal static int CpuLine(string l)
        {
            if (!l.StartsWith("[cpu] built for ", StringComparison.Ordinal) || l.IndexOf("; this processor lacks ", StringComparison.Ordinal) < 0) return 0;
            return l.IndexOf("too old for the game", StringComparison.Ordinal) >= 0 ? 2 : 1;
        }
        // That line in play.err's first lines, and gt5.exe not built since: what CpuLine says, else 0. (update.ps1's
        // Test-OtherCpuBuild asks the same, so Update now builds the game again even on the same version.)
        public static int CpuRefused(Paths p)
        {
            try
            {
                string err = Path.Combine(p.Logs, "play.err");
                if (!File.Exists(err) || !File.Exists(p.Exe) || File.GetLastWriteTimeUtc(err) <= File.GetLastWriteTimeUtc(p.Exe)) return 0;
                using (var r = new StreamReader(new FileStream(err, FileMode.Open, FileAccess.Read, FileShare.ReadWrite | FileShare.Delete)))
                    for (int i = 0; i < 20; i++)
                    {
                        string l = r.ReadLine();
                        if (l == null) break;
                        int c = CpuLine(l);
                        if (c != 0) return c;
                    }
            }
            catch { }
            return 0;
        }

        public static string KindText(RunVerdict v)
        {
            return v.Kind == RunEnd.Crash ? "crash" : v.Kind == RunEnd.Freeze ? "freeze" : v.Kind == RunEnd.NoStart ? "didn't start" :
                   v.Kind == RunEnd.Graphics ? "graphics stopped" : "fine";
        }

        // ---- the game's own report files (GameReport) ----
        static string ReportKey(string name) { return "report:" + name.ToLowerInvariant(); }

        // The report files in GT5\logs of one run: those named (by file name, from play.err's "[freeze] report written:"
        // lines) and those written at or after since; with skipSeen the ones already dealt with (MarkSeen) are left out,
        // a named one excepted. Newest first (by the time in the name), at most 3.
        public static List<GameReport> FindReports(Paths p, DateTime since, ICollection<string> named, bool skipSeen)
        {
            var found = new List<KeyValuePair<DateTime, FileInfo>>();
            try
            {
                var dir = new DirectoryInfo(p.Logs);
                if (dir.Exists)
                {
                    HashSet<string> seen = skipSeen ? SeenKeys(p) : null;
                    foreach (var f in dir.GetFiles("*.txt"))
                    {
                        var m = ReportName.Match(f.Name);
                        if (!m.Success) continue;
                        bool mine = named != null && named.Contains(f.Name.ToLowerInvariant());
                        if (!mine && (f.LastWriteTime < since || (seen != null && seen.Contains(ReportKey(f.Name))))) continue;
                        DateTime made;
                        if (!DateTime.TryParseExact(m.Groups[1].Value, "yyyyMMdd-HHmmss", CultureInfo.InvariantCulture, DateTimeStyles.None, out made)) made = f.LastWriteTime;
                        found.Add(new KeyValuePair<DateTime, FileInfo>(made, f));
                    }
                }
            }
            catch { }
            found.Sort(delegate (KeyValuePair<DateTime, FileInfo> a, KeyValuePair<DateTime, FileInfo> b)
            {
                int c = b.Key.CompareTo(a.Key);
                return c != 0 ? c : b.Value.LastWriteTimeUtc.CompareTo(a.Value.LastWriteTimeUtc);
            });
            var r = new List<GameReport>();
            for (int i = 0; i < found.Count && r.Count < 3; i++) r.Add(ReadReport(found[i].Value, found[i].Key));
            return r;
        }

        // Its header ("key: value" lines after the first, to the first "== " section) and whether it has an "== after"
        // section. One that can't be read (still being written, say) keeps only its name: it still goes in the ZIP.
        static GameReport ReadReport(FileInfo f, DateTime made)
        {
            var r = new GameReport { FullPath = f.FullName, Name = f.Name, Made = made };
            List<string> lines;
            try { lines = ReadLines(f.FullName); } catch { return r; }
            bool head = lines.Count > 0 && lines[0].StartsWith("GT5 Recomp problem report", StringComparison.Ordinal);
            for (int i = 1; i < lines.Count; i++)
            {
                string l = lines[i];
                if (l.StartsWith("== ", StringComparison.Ordinal))
                {
                    head = false;
                    if (l.StartsWith("== after", StringComparison.Ordinal)) r.After = true;
                    continue;
                }
                if (!head) continue;
                int c = l.IndexOf(':');
                if (c <= 0 || c > 24) continue;
                string k = l.Substring(0, c).Trim().ToLowerInvariant();
                if (k != "" && !r.Head.ContainsKey(k)) r.Head[k] = l.Substring(c + 1).Trim();
            }
            return r;
        }

        // A verdict's report files: the ones it was given (Classify), else for a line shown while the game ran, the ones
        // written since that run started.
        public static List<GameReport> RunReports(Paths p, RunVerdict v)
        {
            if (v.Reports.Count > 0 || v.Since == DateTime.MinValue) return v.Reports;
            return FindReports(p, v.Since, null, false);
        }

        // A new run starts: the report files already there belong to runs before it (dealt with: MarkSeen).
        public static void MarkOldReports(Paths p, DateTime before)
        {
            var keys = new List<string>();
            try
            {
                var dir = new DirectoryInfo(p.Logs);
                if (dir.Exists)
                    foreach (var f in dir.GetFiles("*.txt"))
                        if (ReportName.IsMatch(f.Name) && f.LastWriteTime < before) keys.Add(ReportKey(f.Name));
            }
            catch { }
            MarkSeen(p, keys);
        }

        // launcher.log: each report file of the game a verdict found (its name and kind: no folder).
        public static void LogReports(Paths p, RunVerdict v, string when)
        {
            foreach (var r in v.Reports)
                Log(p, "report: " + when + ": the game's report file " + r.Name + " (" + Clip(Regex.Replace(r.Get("kind"), @"[^A-Za-z0-9 :_-]", ""), 40) +
                       (r.After ? "; the game went on afterwards" : "") + ")");
        }
        public static string CodeText(int c)
        {
            return c >= 0 && c < 0x10000 ? c.ToString(CultureInfo.InvariantCulture) : "0x" + ((uint)c).ToString("X8", CultureInfo.InvariantCulture);
        }

        // ---- reading logs ----
        static byte[] ReadBytes(Stream s, int n)
        {
            var b = new byte[n];
            int got = 0, r;
            while (got < n && (r = s.Read(b, got, n - got)) > 0) got += r;
            if (got < n) Array.Resize(ref b, got);
            return b;
        }

        // A log's lines: each one UTF-8 when it is, else in Windows' own code page (the game writes paths through
        // both), without NULs. Of a huge log, the first 16 MB and the last 48 MB. Open while the game writes it.
        public static List<string> ReadLines(string path)
        {
            var lines = new List<string>();
            if (!File.Exists(path)) return lines;
            const long H = 16L << 20, Tl = 48L << 20;
            byte[] head, tail = null;
            long len;
            using (var f = new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.ReadWrite | FileShare.Delete))
            {
                len = f.Length;
                if (len <= H + Tl) head = ReadBytes(f, (int)len);
                else { head = ReadBytes(f, (int)H); f.Seek(len - Tl, SeekOrigin.Begin); tail = ReadBytes(f, (int)Tl); }
            }
            Split(head, lines, false);
            if (tail != null)
            {
                lines.Add("[... " + ((len - H - Tl) >> 20) + " MB of the log left out ...]");
                Split(tail, lines, true);
            }
            return lines;
        }

        static void Split(byte[] b, List<string> into, bool skipFirst)
        {
            int start = 0;
            if (skipFirst) { int nl = Array.IndexOf(b, (byte)'\n'); start = nl < 0 ? b.Length : nl + 1; }
            while (start < b.Length)
            {
                int nl = Array.IndexOf(b, (byte)'\n', start);
                int end = nl < 0 ? b.Length : nl, e = end;
                if (e > start && b[e - 1] == '\r') e--;
                into.Add(Decode(b, start, e - start));
                start = end + 1;
            }
        }

        static string Decode(byte[] b, int at, int n)
        {
            bool high = false, nul = false;
            for (int i = at; i < at + n; i++) { if (b[i] >= 0x80) high = true; else if (b[i] == 0) nul = true; }
            string s;
            if (!high) s = Encoding.ASCII.GetString(b, at, n);
            else
            {
                try { s = Utf8Strict.GetString(b, at, n); }
                catch (DecoderFallbackException) { s = Encoding.Default.GetString(b, at, n); }
            }
            return nul ? s.Replace("\0", "") : s;
        }

        static string ReadText(string path)
        {
            using (var f = new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.ReadWrite | FileShare.Delete))
            using (var r = new StreamReader(f, Encoding.UTF8, true)) return r.ReadToEnd().Replace("\0", "");
        }

        static string Tail(string path, int count)
        {
            var lines = ReadLines(path);
            var sb = new StringBuilder();
            int from = Math.Max(0, lines.Count - count);
            if (from > 0) sb.Append("[... ").Append(from).Append(" lines left out ...]\r\n");
            for (int i = from; i < lines.Count; i++) sb.Append(lines[i].Length > 2000 ? lines[i].Substring(0, 2000) + " [...]" : lines[i]).Append("\r\n");
            return sb.ToString();
        }

        // The parts of a log that matter, when the whole is too long: the start (version, graphics card, settings),
        // every crash and freeze report whole, the lines naming the PC's parts and settings wherever they are, and the
        // end. What is left out is counted where it was.
        public static string Excerpt(List<string> lines, long fullChars, int head, int tail)
        {
            long total = 0;
            foreach (var l in lines) total += l.Length + 2;
            var keep = new bool[lines.Count];
            if (total <= fullChars) for (int i = 0; i < keep.Length; i++) keep[i] = true;
            else
            {
                for (int i = 0; i < Math.Min(head, lines.Count); i++) keep[i] = true;
                for (int i = Math.Max(0, lines.Count - tail); i < lines.Count; i++) keep[i] = true;
                for (int i = 0; i < lines.Count; i++)
                {
                    string l = lines[i];
                    if (l.Length == 0 || l[0] != '[') continue;
                    if (l.StartsWith("[CRASH] code=", StringComparison.Ordinal) || l.StartsWith("[ABORT]", StringComparison.Ordinal))
                        for (int j = Math.Max(0, i - 30); j < Math.Min(lines.Count, i + 200); j++) keep[j] = true;
                    else if (HangLine.IsMatch(l))
                        for (int j = i; j < lines.Count && j < i + 8000; j++)
                        {
                            keep[j] = true;
                            if (lines[j].StartsWith("[HANG] end of report", StringComparison.Ordinal)) break;
                        }
                    else if (l.StartsWith("[CRASH]", StringComparison.Ordinal) || l.StartsWith("[HANG]", StringComparison.Ordinal) || KeyLine.IsMatch(l)) keep[i] = true;
                }
            }
            var sb = new StringBuilder();
            int gap = 0;
            for (int i = 0; i < lines.Count; i++)
            {
                if (!keep[i]) { gap++; continue; }
                if (gap > 0) { sb.Append("[... ").Append(gap).Append(" lines left out ...]\r\n"); gap = 0; }
                string l = lines[i];
                sb.Append(l.Length > 2000 ? l.Substring(0, 2000) + " [...]" : l).Append("\r\n");
            }
            if (gap > 0) sb.Append("[... ").Append(gap).Append(" lines left out ...]\r\n");
            return sb.ToString();
        }

        // ---- the report ----
        // The folder a report keeps as %INSTALL%: the install folder, or a bare GT5 folder by itself.
        public static string InstallDir(Paths p)
        {
            return p.Root != null && (File.Exists(Path.Combine(p.Root, "update.ps1")) || File.Exists(Path.Combine(p.Root, "setup.ps1"))) ? p.Root : p.Gt5;
        }

        // The report as one ZIP named GT5-report-<date>-<time>.zip in dir (null: the desktop, else GT5\logs\reports);
        // its path. sc null: this PC's names and folders are taken out.
        public static string Save(Paths p, RunVerdict v, string dir, Scrubber sc)
        {
            if (sc == null) sc = Scrubber.ThisPc(InstallDir(p));
            if (string.IsNullOrEmpty(dir))
            {
                try { dir = Environment.GetFolderPath(Environment.SpecialFolder.DesktopDirectory); } catch { dir = ""; }
                if (dir == "" || !Directory.Exists(dir)) dir = Path.Combine(p.Logs, "reports");
            }
            Directory.CreateDirectory(dir);
            string name = "GT5-report-" + DateTime.Now.ToString("yyyy-MM-dd-HHmm", CultureInfo.InvariantCulture);
            string zip = Path.Combine(dir, name + ".zip");
            for (int n = 2; File.Exists(zip); n++) zip = Path.Combine(dir, name + "-" + n + ".zip");
            // The details of the run from its log (a freeze seen while the game ran has only its kind), and the game's
            // own report files of the run (RunReports).
            var d = Classify(Path.Combine(p.Logs, "play.err"), v.Code, v.Seconds);
            if (v.Kind != RunEnd.Fine && d.Kind != v.Kind) { d.Kind = v.Kind; }
            d.Reports.AddRange(RunReports(p, v));
            d.Note = v.Note;
            string tmp = Path.Combine(Path.GetTempPath(), "GT5-report-" + Guid.NewGuid().ToString("N") + ".zip");
            try
            {
                // A few MB at most: smaller parts of the logs until it fits.
                long[][] budgets = { new long[] { 3000000, 1500, 5000 }, new long[] { 1000000, 800, 2500 }, new long[] { 300000, 300, 1000 } };
                foreach (var b in budgets)
                {
                    MiniZip.Write(tmp, Entries(p, d, sc, b[0], (int)b[1], (int)b[2]));
                    if (new FileInfo(tmp).Length <= (6L << 20)) break;
                }
                File.Copy(tmp, zip, false);
            }
            finally { try { File.Delete(tmp); } catch { } }
            return zip;
        }

        static List<KeyValuePair<string, byte[]>> Entries(Paths p, RunVerdict v, Scrubber sc, long full, int head, int tail)
        {
            var e = new List<KeyValuePair<string, byte[]>>();
            Action<string, string> add = delegate (string n, string text)
            {
                e.Add(new KeyValuePair<string, byte[]>(n, Encoding.UTF8.GetBytes(sc.Apply(text))));
            };
            add("README.txt", Readme);
            add("summary.txt", Summary(p, v));
            // The game's own report files of the run (logs\freeze_*.txt / crash_*.txt), each within a third of the
            // log's room.
            foreach (var r in v.Reports)
            {
                try { if (File.Exists(r.FullPath)) add(r.Name, Bounded(ReadLines(r.FullPath), full / 3)); } catch { }
            }
            foreach (var n in new[] { "play.err", "play.out", "play.prev.err" })
            {
                string f = Path.Combine(p.Logs, n);
                if (!File.Exists(f)) continue;
                bool main = n == "play.err";
                add(n + ".txt", Excerpt(ReadLines(f), main ? full : full / 3, main ? head : head / 2, main ? tail : tail / 3));
            }
            if (File.Exists(p.Settings)) add("settings.txt", Secret.Replace(ReadText(p.Settings), "$1$2=<removed>"));
            if (File.Exists(p.VersionFile)) add("version.txt", ReadText(p.VersionFile));
            // The game version, DLC, Master Mod and rebuild jobs too: a black screen or a stop after one of those is
            // explained by them, not by the game's own log (#69, 2 Dec 2026: an update whose rebuild missed its code).
            // install.log: GT5-Installer.bat's own log, copied here when an install stops or ends.
            foreach (var n in new[] { "launcher.log", "update.log", "prepare.log", "game_version.log", "install_pkg.log",
                                      "master_mod.log", "setup.log", "install.log" })
            {
                string f = Path.Combine(p.Logs, n);
                if (File.Exists(f)) add(n + ".txt", Tail(f, 1500));
            }
            string check = Path.Combine(p.Root ?? p.Gt5, ".gt5", "pc-check.json");
            if (File.Exists(check)) add("pc-check.txt", ReadText(check));
            // An online party's link (Online parties page): its log, with the internet addresses left out (127.x stays).
            string link = Path.Combine(p.Root ?? p.Gt5, ".gt5", "party", "link.log");
            if (File.Exists(link)) add("party_link.txt", Regex.Replace(Tail(link, 1500), @"\b(?!127\.)\d{1,3}\.\d{1,3}\.\d{1,3}\.\d{1,3}\b", "<ip>"));
            return e;
        }

        // A report file within chars characters: whole when it fits, else its start (the header and the first sections:
        // two thirds) and its end (a third), what is left out counted where it was.
        static string Bounded(List<string> lines, long chars)
        {
            var cut = new List<string>(lines.Count);
            foreach (var l in lines) cut.Add(l.Length > 2000 ? l.Substring(0, 2000) + " [...]" : l);
            long total = 0;
            foreach (var l in cut) total += l.Length + 2;
            int a = cut.Count, b = cut.Count;
            if (total > chars)
            {
                long n = 0;
                a = 0;
                while (a < cut.Count && n + cut[a].Length + 2 <= chars * 2 / 3) n += cut[a++].Length + 2;
                n = 0;
                while (b > a && n + cut[b - 1].Length + 2 <= chars / 3) n += cut[--b].Length + 2;
            }
            var sb = new StringBuilder();
            for (int i = 0; i < a; i++) sb.Append(cut[i]).Append("\r\n");
            if (b > a) sb.Append("[... ").Append(b - a).Append(" lines left out ...]\r\n");
            for (int i = b; i < cut.Count; i++) sb.Append(cut[i]).Append("\r\n");
            return sb.ToString();
        }

        const string Readme =
            "GT5 PC problem report\r\n" +
            "Made by the GT5 launcher from this PC's game logs. Before anything was written, the Windows user name was\r\n" +
            "replaced by <user>, the PC's name by <pc>, the user's folder by %USER%, the game's folder by %INSTALL% and\r\n" +
            "every other folder by <folder>. No save data, game files or shader cache are in it. Open the files to\r\n" +
            "check them before you share it. Nothing was sent anywhere: you attach this file to a report yourself.\r\n" +
            "\r\n" +
            "GT5 PC 问题报告\r\n" +
            "由 GT5 启动器根据这台电脑的游戏日志生成。写入前，Windows 用户名已替换为 <user>，电脑名替换为 <pc>，用户文件夹\r\n" +
            "替换为 %USER%，游戏文件夹替换为 %INSTALL%，其他文件夹替换为 <folder>。不含存档、游戏文件或着色器缓存。分享前\r\n" +
            "可以打开文件检查。没有发送任何内容：请你自己把这个文件附加到报告中。\r\n";

        static string Summary(Paths p, RunVerdict v)
        {
            var sb = new StringBuilder();
            sb.Append("GT5 PC problem report, made ").Append(DateTime.Now.ToString("yyyy-MM-dd HH:mm", CultureInfo.InvariantCulture)).Append("\r\n\r\n");
            sb.Append("What happened: ").Append(v.Kind == RunEnd.Crash ? "the game stopped unexpectedly (crash)" : v.Kind == RunEnd.Freeze ? "the game stopped responding (freeze)" :
                      v.Kind == RunEnd.NoStart ? "the game didn't start properly (no picture)" :
                      v.Kind == RunEnd.Graphics ? "the graphics stopped working (the graphics card or its driver stopped; the game closed)" :
                      "saved by hand (the last run's log shows no crash or freeze)").Append("\r\n");
            if (v.Code.HasValue) sb.Append("Exit code: ").Append(CodeText(v.Code.Value)).Append("\r\n");
            if (v.Seconds >= 0) sb.Append(string.Format(CultureInfo.InvariantCulture, "Run time: {0:0} s\r\n", v.Seconds));
            sb.Append("Pictures shown: ").Append(v.Picture ? "yes" : "no").Append("\r\n");
            if (v.Windows != "") sb.Append("Windows says: ").Append(v.Windows).Append("\r\n");
            sb.Append("\r\n");
            string ver = p.InstalledVersion();
            sb.Append("Port version: ").Append(ver == "" ? "?" : ver).Append("\r\n");
            if (v.Disc != "") sb.Append("Game: ").Append(v.Disc).Append("\r\n");
            sb.Append("Windows: ").Append(WindowsName(true)).Append("\r\n");
            sb.Append("Processor: ").Append(CpuName()).Append(", ").Append(Environment.ProcessorCount).Append(" logical processors\r\n");
            sb.Append("Memory: ").Append(MemoryText()).Append("\r\n");
            foreach (var g in Graphics()) sb.Append("Graphics: ").Append(g).Append("\r\n");
            if (v.Reports.Count > 0)
            {
                sb.Append("\r\nThe game's own report files of this run (in this ZIP), newest first:\r\n");
                foreach (var r in v.Reports)
                {
                    sb.Append("  ").Append(r.Name).Append(r.After ? " (the game went on afterwards: a long stall)" : "").Append("\r\n");
                    foreach (var k in new[] { "kind", "summary", "where" })
                        if (r.Get(k) != "") sb.Append("    ").Append(k).Append(": ").Append(Clip(r.Get(k), 400)).Append("\r\n");
                }
            }
            if (v.Lines.Count > 0)
            {
                sb.Append("\r\nFrom the log:\r\n");
                foreach (var l in v.Lines) sb.Append("  ").Append(l).Append("\r\n");
            }
            return sb.ToString();
        }

        // ---- the PC's parts (nothing that names the PC or its user) ----
        public static string WindowsName(bool build)
        {
            try
            {
                using (var k = Microsoft.Win32.Registry.LocalMachine.OpenSubKey(@"SOFTWARE\Microsoft\Windows NT\CurrentVersion"))
                {
                    string name = Convert.ToString(k.GetValue("ProductName")), ver = Convert.ToString(k.GetValue("DisplayVersion")), cb = Convert.ToString(k.GetValue("CurrentBuild"));
                    object ubr = k.GetValue("UBR");
                    int b;
                    if (int.TryParse(cb, out b) && b >= 22000) name = name.Replace("Windows 10", "Windows 11");   // Windows 11 still says 10 there
                    string s = (name + " " + ver).Trim();
                    if (build) s += " (build " + cb + (ubr != null ? "." + Convert.ToString(ubr, CultureInfo.InvariantCulture) : "") + ")";
                    return s;
                }
            }
            catch { return Environment.OSVersion.VersionString; }
        }

        public static string CpuName()
        {
            try
            {
                using (var k = Microsoft.Win32.Registry.LocalMachine.OpenSubKey(@"HARDWARE\DESCRIPTION\System\CentralProcessor\0"))
                    if (k != null) return Regex.Replace(Convert.ToString(k.GetValue("ProcessorNameString")), @"\s+", " ").Trim();
            }
            catch { }
            return "?";
        }

        [StructLayout(LayoutKind.Sequential)]
        class MemStatus { public uint Length = 64, Load; public ulong Total, Avail, TotalPage, AvailPage, TotalVirtual, AvailVirtual, AvailExtended; }
        [DllImport("kernel32.dll")] [return: MarshalAs(UnmanagedType.Bool)] static extern bool GlobalMemoryStatusEx([In, Out] MemStatus m);
        static string MemoryText()
        {
            try
            {
                var m = new MemStatus();
                if (GlobalMemoryStatusEx(m)) return string.Format(CultureInfo.InvariantCulture, "{0:0.0} GB, {1:0.0} GB free now", m.Total / 1073741824.0, m.Avail / 1073741824.0);
            }
            catch { }
            return "?";
        }

        // Each graphics card with its driver version (Windows' list of display drivers), else the names DXGI gives.
        static List<string> Graphics()
        {
            var r = new List<string>();
            try
            {
                using (var cls = Microsoft.Win32.Registry.LocalMachine.OpenSubKey(@"SYSTEM\CurrentControlSet\Control\Class\{4d36e968-e325-11ce-bfc1-08002be10318}"))
                    if (cls != null)
                        foreach (var sub in cls.GetSubKeyNames())
                        {
                            if (!Regex.IsMatch(sub, @"^\d{4}$")) continue;
                            try
                            {
                                using (var k = cls.OpenSubKey(sub))
                                {
                                    string desc = k == null ? "" : Convert.ToString(k.GetValue("DriverDesc")), ver = k == null ? "" : Convert.ToString(k.GetValue("DriverVersion"));
                                    if (desc == "") continue;
                                    string s = desc + (ver != "" ? " (driver " + ver + ")" : "");
                                    if (!r.Contains(s)) r.Add(s);
                                }
                            }
                            catch { }
                        }
            }
            catch { }
            if (r.Count == 0) try { r.AddRange(GpuInfo.Read().Names); } catch { }
            return r;
        }

        static string Clip(string s, int n) { s = (s ?? "").Trim(); return s.Length > n ? s.Substring(0, n) : s; }

        // GitHub's new-issue form for a problem, with a title and the version and the PC's parts filled in, and when the
        // game left a report file of its own, a few words from its header (NoteText). Nothing else goes in the link: no
        // log text, no path, no name.
        public static string IssueUrl(Paths p, RunVerdict v, GpuInfo g)
        {
            string title = v.Kind == RunEnd.Freeze ? "The game froze" : v.Kind == RunEnd.NoStart ? "The game didn't start" :
                           v.Kind == RunEnd.Graphics ? "The graphics stopped working" : "The game stopped unexpectedly";
            string bare = Repo + "/issues/new?template=2-problem.yml&title=" + Uri.EscapeDataString("[Problem] " + title);
            string gpu = "";
            if (g != null) foreach (var n in g.Names) if (n.IndexOf("Microsoft Basic", StringComparison.OrdinalIgnoreCase) < 0) { gpu = n; break; }
            string ver = Clip(p.InstalledVersion(), 60), hw = Clip(CpuName(), 80) + ", " + Clip(gpu, 80) + ", " + Clip(WindowsName(false), 60);
            // Anything the scrubber would change (a name of this PC in a version line, say): the title alone.
            var sc = Scrubber.ThisPc(InstallDir(p));
            string filled = ver + "\n" + hw;
            if (sc.Apply(filled) != filled) return bare;
            string url = bare + "&version=" + Uri.EscapeDataString(ver) + "&hardware=" + Uri.EscapeDataString(hw) + "&what=";
            // The note's words, shorter (or none) while the link is longer than 2000 characters (what every browser and
            // Windows' own hand-over of a link take whole).
            string note = NoteText(sc, RunReports(p, v));
            foreach (int keep in new[] { 600, 300, 0 })
            {
                string n = note.Length > keep ? note.Substring(0, keep) : note;
                string what = title + ".\n\n" + (n != "" ? "From the game's own report file:\n" + n.TrimEnd('\n') + "\n\n" : "") + "What I was doing:\n";
                string full = url + Uri.EscapeDataString(what);
                if (full.Length <= 2000 || keep == 0) return full;
            }
            return url;
        }

        // The newest report file that says how the run ended: its kind, summary, where, renderer and release, one a line,
        // through the scrubber, anything like a path left out; 600 characters at most. "" when there is none.
        static string NoteText(Scrubber sc, List<GameReport> reports)
        {
            foreach (var r in reports)
            {
                if (r.After) continue;
                var sb = new StringBuilder();
                foreach (var k in new[] { "kind", "summary", "where", "renderer", "release" })
                {
                    string val = Regex.Replace(sc.Apply(r.Get(k)), @"[\x00-\x1F\x7F]", " ");
                    val = Regex.Replace(PathWord.Replace(val, "<path>"), @"\s+", " ");
                    val = Clip(val, k == "summary" || k == "where" ? 200 : 60);
                    if (val != "") sb.Append(k).Append(": ").Append(val).Append('\n');
                }
                string s = sb.ToString();
                return s.Length > 600 ? s.Substring(0, 600) : s;
            }
            return "";
        }

        // ---- the seen list and the launcher's own log ----
        static string SeenFile(Paths p) { return Path.Combine(p.Root ?? p.Gt5, ".gt5", "report-seen.txt"); }
        public static bool Seen(Paths p, string key)
        {
            if (string.IsNullOrEmpty(key)) return false;
            try { foreach (var l in File.ReadAllLines(SeenFile(p))) if (l.Trim() == key) return true; } catch { }
            return false;
        }
        static HashSet<string> SeenKeys(Paths p)
        {
            var s = new HashSet<string>();
            try { foreach (var l in File.ReadAllLines(SeenFile(p))) if (l.Trim() != "") s.Add(l.Trim()); } catch { }
            return s;
        }
        public static void MarkSeen(Paths p, string key)
        {
            MarkSeen(p, new List<string> { key });
        }
        // A run's line used or dismissed: the run, and the game's report files of it.
        public static void MarkSeen(Paths p, RunVerdict v)
        {
            var keys = new List<string> { v.Key };
            foreach (var r in RunReports(p, v)) keys.Add(ReportKey(r.Name));
            MarkSeen(p, keys);
        }
        // (60 kept: a run and its up to 3 report files, and up to 10 report files at once marked at a new run's start.)
        public static void MarkSeen(Paths p, List<string> keys)
        {
            try
            {
                var all = new List<string>();
                try { all.AddRange(File.ReadAllLines(SeenFile(p))); } catch { }
                int was = all.Count;
                foreach (var key in keys) if (!string.IsNullOrEmpty(key) && !all.Contains(key)) all.Add(key);
                if (all.Count == was) return;
                if (all.Count > 60) all.RemoveRange(0, all.Count - 60);
                Directory.CreateDirectory(Path.GetDirectoryName(SeenFile(p)));
                File.WriteAllLines(SeenFile(p), all.ToArray());
            }
            catch { }
        }

        // GT5\logs\launcher.log: what the launcher saw of each run (start, end, exit code), a few lines a run; it goes
        // into the report.
        public static void Log(Paths p, string line)
        {
            try
            {
                Directory.CreateDirectory(p.Logs);
                string f = Path.Combine(p.Logs, "launcher.log");
                if (File.Exists(f) && new FileInfo(f).Length > 256 * 1024)
                {
                    var all = File.ReadAllLines(f);
                    var keep = new string[all.Length / 2];
                    Array.Copy(all, all.Length - keep.Length, keep, 0, keep.Length);
                    File.WriteAllLines(f, keep);
                }
                File.AppendAllText(f, DateTime.Now.ToString("yyyy-MM-dd HH:mm:ss", CultureInfo.InvariantCulture) + "  " + line + "\r\n");
            }
            catch { }
        }
    }

    // What a report may hold: the game's folder becomes %INSTALL%, the Windows user's folder %USER% (also any other
    // Users\<name> folder, as in a log from another PC), Windows' and the program folders their usual names, any other
    // folder <folder> (the file name stays: a crash names its DLL), and the Windows user name and this PC's name
    // anywhere else <user> and <pc>; e-mail addresses go, and a person's name in a device name ("Anna's AirPods").
    class Scrubber
    {
        [DllImport("kernel32.dll", CharSet = CharSet.Unicode)] static extern int GetShortPathName(string l, StringBuilder s, int n);
        [DllImport("kernel32.dll", CharSet = CharSet.Unicode)] static extern int GetLongPathName(string s, StringBuilder l, int n);
        const string Seg = @"[^\\/:*?""<>|\r\n\t]+";                // a folder's name (spaces allowed)
        // What follows the last separator, to a quote, a comma, the end of the line or the next path: a file name (and
        // the log's words after it), or a folder's last name, which goes whole, spaces and all.
        const string Last = @"((?:(?![A-Za-z]:[\\/])[^\\/:*?""'<>|\r\n\t,;)])*)";
        const string End = @"(?=[\\/""'<>|:;,)\]\s]|$)";              // where a folder's name ends
        const RegexOptions Opt = RegexOptions.IgnoreCase | RegexOptions.CultureInvariant;
        // User names that are also words of the logs: replaced in paths only.
        static readonly string[] Common = { "user", "users", "admin", "administrator", "owner", "pc", "game", "player", "guest", "default", "public", "test", "home", "windows", "gt5" };
        static readonly Regex FileName = new Regex(@"^[^.]*[^.\s]\.[A-Za-z0-9]{1,8}(?![A-Za-z0-9])");
        static readonly Regex Possessive = new Regex(@"(?<![A-Za-z0-9])\p{Lu}[\p{L}\p{N}_.-]*['’]s(?![A-Za-z0-9])");
        readonly List<KeyValuePair<Regex, MatchEvaluator>> rules = new List<KeyValuePair<Regex, MatchEvaluator>>();

        public static Scrubber ThisPc(string install)
        {
            var pcs = new List<string>();
            string user = "", profile = "";
            try { pcs.Add(Environment.MachineName); } catch { }
            try { pcs.Add(Dns.GetHostName()); } catch { }
            try
            {
                string d = Environment.UserDomainName;
                if (!string.IsNullOrEmpty(d) && !d.Equals("WORKGROUP", StringComparison.OrdinalIgnoreCase) && !d.Equals("AzureAD", StringComparison.OrdinalIgnoreCase)) pcs.Add(d);
            }
            catch { }
            try { user = Environment.UserName; } catch { }
            try { profile = Environment.GetFolderPath(Environment.SpecialFolder.UserProfile); } catch { }
            return new Scrubber(install, profile, user, pcs.ToArray());
        }

        public Scrubber(string install, string profile, string user, string[] pcs)
        {
            foreach (var f in Forms(install)) Folder(f, "%INSTALL%");
            foreach (var f in Forms(profile)) Folder(f, "%USER%");
            Add(@"(?:(?<![A-Za-z0-9])[A-Za-z]:)?[\\/]+Users[\\/]+" + Seg, "%USER%");   // also /c/Users/<name> (Git's shell)
            Add(@"%USER%[\\/]+AppData[\\/]+Local[\\/]+Temp" + End, "%TEMP%");
            Add(@"%USER%[\\/]+AppData[\\/]+Local" + End, "%LOCALAPPDATA%");
            Add(@"%USER%[\\/]+AppData[\\/]+Roaming" + End, "%APPDATA%");
            // Folders inside the user's own: <folder> (Desktop, Downloads and the like by name), the file name kept.
            Add(@"(%USER%|%TEMP%|%LOCALAPPDATA%|%APPDATA%)((?:[\\/]+" + Seg + @")*)[\\/]+" + Last, InUserFolder);
            Add(@"(?<![A-Za-z0-9])[A-Za-z]:[\\/]+Windows" + End, "%WINDIR%");
            Add(@"(?<![A-Za-z0-9])[A-Za-z]:[\\/]+Program Files \(x86\)" + End, "%ProgramFiles(x86)%");
            Add(@"(?<![A-Za-z0-9])[A-Za-z]:[\\/]+Program Files" + End, "%ProgramFiles%");
            Add(@"(?<![A-Za-z0-9])[A-Za-z]:[\\/]+ProgramData" + End, "%ProgramData%");
            // Any other folder, on a drive or a network share.
            Add(@"(?<![A-Za-z0-9])[A-Za-z]:[\\/]+(?:" + Seg + @"[\\/]+)*" + Last, KeepFile);
            Add(@"(?<![\\/A-Za-z0-9%:])[\\/]{2}(?![?.][\\/])[^\\/:*?""<>|\r\n\t ]+[\\/]+(?:" + Seg + @"[\\/]+)*" + Last, KeepFile);
            var leaf = Path.GetFileName((profile ?? "").TrimEnd('\\', '/'));
            Name(user, "<user>");
            if (!string.Equals(leaf, user, StringComparison.OrdinalIgnoreCase)) Name(leaf, "<user>");
            foreach (var pc in pcs) Name(pc, "<pc>");
            // (Only from the start of a word: tried at every letter of a long run it took seconds on some logs.)
            Add(@"(?<![A-Za-z0-9._%+-])[A-Za-z0-9._%+-]+@[A-Za-z0-9-]+(?:\.[A-Za-z0-9-]+)*\.[A-Za-z]{2,}", "<email>");
            // A sound device or a wheel named after its owner.
            Add(@"(sound device|audio|\[wheel\]|bluetooth)[^\r\n]*", delegate (Match m) { return Possessive.Replace(m.Value, "<name>'s"); });
        }

        public string Apply(string text)
        {
            foreach (var r in rules) text = r.Key.Replace(text, r.Value);
            return text;
        }

        void Add(string pattern, string to) { Add(pattern, delegate (Match m) { return to; }); }
        void Add(string pattern, MatchEvaluator ev) { rules.Add(new KeyValuePair<Regex, MatchEvaluator>(new Regex(pattern, Opt), ev)); }

        // A folder's path as a pattern: either slash, doubled ones too (as in JSON), any case.
        void Folder(string path, string to)
        {
            var parts = path.Split(new[] { '\\', '/' }, StringSplitOptions.RemoveEmptyEntries);
            if (parts.Length < 2) return;   // a drive alone is no folder of ours
            var sb = new StringBuilder(@"(?<![A-Za-z0-9])");
            for (int i = 0; i < parts.Length; i++) { if (i > 0) sb.Append(@"[\\/]+"); sb.Append(Regex.Escape(parts[i])); }
            Add(sb.Append(End).ToString(), to);
        }

        // The path as given, its short (8.3) and long forms: longest first.
        static List<string> Forms(string path)
        {
            var r = new List<string>();
            if (string.IsNullOrEmpty(path)) return r;
            string p = path.TrimEnd('\\', '/');
            if (p.Length < 3) return r;
            r.Add(p);
            try { var sb = new StringBuilder(1024); if (GetShortPathName(p, sb, sb.Capacity) > 0) { string s = sb.ToString().TrimEnd('\\'); if (!r.Contains(s)) r.Add(s); } } catch { }
            try { var sb = new StringBuilder(1024); if (GetLongPathName(p, sb, sb.Capacity) > 0) { string s = sb.ToString().TrimEnd('\\'); if (!r.Contains(s)) r.Add(s); } } catch { }
            r.Sort(delegate (string a, string b) { return b.Length - a.Length; });
            return r;
        }

        // A name anywhere, as a whole word (a name in another script: wherever it is).
        void Name(string n, string to)
        {
            n = (n ?? "").Trim();
            if (n.Length < 2 || Array.IndexOf(Common, n.ToLowerInvariant()) >= 0) return;
            bool ascii = true;
            foreach (char c in n) if (c >= 0x80) ascii = false;
            string pat = Regex.Escape(n);
            Add(ascii ? @"(?<![A-Za-z0-9])" + pat + @"(?![A-Za-z0-9])" : pat, to);
        }

        // A path in the user's own folders: the folder token, a well-known folder by name, <folder> for the rest, and
        // the file name.
        static readonly string[] UserFolders = { "desktop", "documents", "downloads", "onedrive", "pictures", "videos", "music", "saved games" };
        static string InUserFolder(Match m)
        {
            string last = m.Groups[3].Value;
            var dirs = m.Groups[2].Value.Split(new[] { '\\', '/' }, StringSplitOptions.RemoveEmptyEntries);
            var sb = new StringBuilder(m.Groups[1].Value);
            int i = 0;
            if (dirs.Length > 0 && Array.IndexOf(UserFolders, dirs[0].Trim().ToLowerInvariant()) >= 0) { sb.Append('\\').Append(dirs[0].Trim()); i = 1; }
            bool file = FileName.IsMatch(last);
            if (i < dirs.Length || (!file && last != "")) sb.Append("\\<folder>");
            if (file) sb.Append('\\').Append(last);
            return sb.ToString();
        }

        // <folder>, with the file name when the path ends in one.
        static string KeepFile(Match m)
        {
            string last = m.Groups[1].Value;
            if (FileName.IsMatch(last)) return "<folder>\\" + last;
            return last.Length == 0 ? "<folder>\\" : "<folder>";
        }
    }

    // A ZIP file (deflate) made with what .NET Framework's System.dll has: the launcher is built with no other library.
    // And Names lists a zip's entries from its central directory only (a big zip isn't read through); no ZIP64:
    // that reads as null.
    static class MiniZip
    {
        static void ReadAll(Stream s, byte[] b, int n)
        {
            int got = 0, k;
            while (got < n && (k = s.Read(b, got, n - got)) > 0) got += k;
            if (got != n) throw new EndOfStreamException();
        }

        // Each entry: [method, crc, packed size, size, local header offset, flags]; its name in names.
        static List<long[]> Central(FileStream fs, List<string> names)
        {
            long len = fs.Length;
            if (len < 22) return null;
            int tail = (int)Math.Min(len, 22 + 65535);
            var buf = new byte[tail];
            fs.Seek(len - tail, SeekOrigin.Begin);
            ReadAll(fs, buf, tail);
            int at = -1;
            for (int i = tail - 22; i >= 0; i--) if (BitConverter.ToUInt32(buf, i) == 0x06054b50u) { at = i; break; }
            if (at < 0) return null;
            int count = BitConverter.ToUInt16(buf, at + 10);
            uint size = BitConverter.ToUInt32(buf, at + 12), start = BitConverter.ToUInt32(buf, at + 16);
            if (count == 0xFFFF || start == 0xFFFFFFFFu || (long)start + size > len || size > 32 * 1024 * 1024) return null;
            var cd = new byte[size];
            fs.Seek(start, SeekOrigin.Begin);
            ReadAll(fs, cd, (int)size);
            var r = new List<long[]>();
            int p = 0;
            for (int k = 0; k < count; k++)
            {
                if (p + 46 > cd.Length || BitConverter.ToUInt32(cd, p) != 0x02014b50u) return null;
                int flags = BitConverter.ToUInt16(cd, p + 8), method = BitConverter.ToUInt16(cd, p + 10);
                int n = BitConverter.ToUInt16(cd, p + 28), e = BitConverter.ToUInt16(cd, p + 30), c = BitConverter.ToUInt16(cd, p + 32);
                if (p + 46 + n > cd.Length) return null;
                var enc = (flags & 0x800) != 0 ? Encoding.UTF8 : Encoding.GetEncoding(437);
                names.Add(enc.GetString(cd, p + 46, n).Replace('\\', '/'));
                r.Add(new long[] { method, BitConverter.ToUInt32(cd, p + 16), BitConverter.ToUInt32(cd, p + 20), BitConverter.ToUInt32(cd, p + 24),
                                   BitConverter.ToUInt32(cd, p + 42), flags });
                p += 46 + n + e + c;
            }
            return r;
        }

        public static List<string> Names(string path)
        {
            try
            {
                using (var fs = File.OpenRead(path))
                {
                    var names = new List<string>();
                    return Central(fs, names) == null ? null : names;
                }
            }
            catch { return null; }
        }

        static uint[] table;
        static uint Crc(byte[] d)
        {
            if (table == null)
            {
                var t = new uint[256];
                for (uint n = 0; n < 256; n++) { uint c = n; for (int k = 0; k < 8; k++) c = (c & 1) != 0 ? 0xEDB88320u ^ (c >> 1) : c >> 1; t[n] = c; }
                table = t;
            }
            uint crc = 0xFFFFFFFFu;
            foreach (byte b in d) crc = table[(crc ^ b) & 0xFF] ^ (crc >> 8);
            return crc ^ 0xFFFFFFFFu;
        }

        public static void Write(string path, List<KeyValuePair<string, byte[]>> files)
        {
            DateTime now = DateTime.Now;
            ushort time = (ushort)((now.Hour << 11) | (now.Minute << 5) | (now.Second / 2));
            ushort date = (ushort)(((now.Year - 1980) << 9) | (now.Month << 5) | now.Day);
            using (var fs = new FileStream(path, FileMode.Create, FileAccess.Write))
            using (var w = new BinaryWriter(fs))
            using (var cd = new MemoryStream())
            using (var c = new BinaryWriter(cd))
            {
                foreach (var f in files)
                {
                    byte[] name = Encoding.UTF8.GetBytes(f.Key), data = f.Value, packed;
                    using (var ms = new MemoryStream())
                    {
                        using (var ds = new System.IO.Compression.DeflateStream(ms, System.IO.Compression.CompressionMode.Compress, true)) ds.Write(data, 0, data.Length);
                        packed = ms.ToArray();
                    }
                    ushort method = 8;
                    if (packed.Length >= data.Length) { packed = data; method = 0; }
                    uint crc = Crc(data), at = (uint)fs.Position;
                    // local header, flag 0x800: the name is UTF-8
                    w.Write(0x04034b50u); w.Write((ushort)20); w.Write((ushort)0x800); w.Write(method); w.Write(time); w.Write(date);
                    w.Write(crc); w.Write((uint)packed.Length); w.Write((uint)data.Length); w.Write((ushort)name.Length); w.Write((ushort)0);
                    w.Write(name); w.Write(packed);
                    w.Flush();
                    c.Write(0x02014b50u); c.Write((ushort)20); c.Write((ushort)20); c.Write((ushort)0x800); c.Write(method); c.Write(time); c.Write(date);
                    c.Write(crc); c.Write((uint)packed.Length); c.Write((uint)data.Length); c.Write((ushort)name.Length); c.Write((ushort)0); c.Write((ushort)0);
                    c.Write((ushort)0); c.Write((ushort)0); c.Write(0u); c.Write(at); c.Write(name);
                }
                c.Flush();
                uint start = (uint)fs.Position;
                byte[] dir = cd.ToArray();
                w.Write(dir);
                w.Write(0x06054b50u); w.Write((ushort)0); w.Write((ushort)0); w.Write((ushort)files.Count); w.Write((ushort)files.Count);
                w.Write((uint)dir.Length); w.Write(start); w.Write((ushort)0);
            }
        }
    }

    // ---- [sofa] The launcher from the sofa: a controller or the keys alone, a big-screen layout, Basics, a search ----
    // All of it comes on top of the window as it was: the mouse works as before, and nothing looks different until the
    // arrow keys or a controller are used. Then a blue outline shows where the focus is, and a line of button hints
    // appears above the Play bar.
    //  - The controller: XInput, read here directly (xinput1_4.dll; xinput9_1_0.dll on Windows 7), only while the
    //    launcher is the window in front and the game isn't running. D-pad or left stick: move; A: change or open;
    //    B: back; LB / RB: the page before / after; Start: Play; Y: search; View: the big-screen layout.
    //    The keys do the same: arrows, Enter, Esc, Page Up / Down, Ctrl+Enter, Ctrl+F, F11.
    //  - GT5_LAUNCHER_BIG=1: the big-screen layout (the whole screen, everything larger, the same pages). Offered once
    //    (it is "0" from then on) on a small screen or at the first controller press; never switched on by itself.
    //  - Basics (nav.basics): the main settings again. Each list there is a copy of the one on its own page, and picking
    //    in it picks in that one, which saves as it always did. GT5_LAUNCHER_SIMPLE=1 (set at a new install's first
    //    start): only Basics and Advanced in the page list; Advanced, or "Show every page", brings the others back.
    //  - The search box in the header: every row of every page, by its name, help line, choices and switch name.
    partial class LauncherForm
    {
        [StructLayout(LayoutKind.Sequential)]
        struct SofaGamepad { public ushort Buttons; public byte LeftTrigger, RightTrigger; public short LX, LY, RX, RY; }
        [StructLayout(LayoutKind.Sequential)]
        struct SofaPadState { public uint Packet; public SofaGamepad Pad; }
        [DllImport("xinput1_4.dll", EntryPoint = "XInputGetState")] static extern int SofaXInput14(int user, out SofaPadState state);
        [DllImport("xinput9_1_0.dll", EntryPoint = "XInputGetState")] static extern int SofaXInput910(int user, out SofaPadState state);
        [DllImport("user32.dll", EntryPoint = "GetFocus")] static extern IntPtr SofaGetFocus();
        [DllImport("user32.dll", EntryPoint = "SendMessageW", CharSet = CharSet.Unicode)] static extern IntPtr SofaSendText(IntPtr h, int msg, IntPtr w, string l);

        // What a key or a controller button asks for.
        const int SofaCmdUp = 1, SofaCmdDown = 2, SofaCmdLeft = 3, SofaCmdRight = 4, SofaCmdOk = 5, SofaCmdBack = 6,
                  SofaCmdPrev = 7, SofaCmdNext = 8, SofaCmdPlay = 9, SofaCmdFind = 10, SofaCmdBig = 11;
        // XInput's buttons, and the left stick past about half way (it counts as the d-pad).
        const int SofaPadUp = 0x1, SofaPadDown = 0x2, SofaPadLeft = 0x4, SofaPadRight = 0x8, SofaPadStart = 0x10, SofaPadView = 0x20,
                  SofaPadLB = 0x100, SofaPadRB = 0x200, SofaPadA = 0x1000, SofaPadB = 0x2000, SofaPadY = 0x8000;
        const int SofaStick = 16000;

        System.Windows.Forms.Timer sofaTimer, sofaSearchTimer;
        SofaFilter sofaFilter;
        int sofaXi;                                  // XInput: 0 not tried yet, 1 xinput1_4, 2 xinput9_1_0, -1 none on this PC
        readonly bool[] sofaPadOn = new bool[4];     // the controllers there at the last look
        int sofaScanAt, sofaGameAt, sofaRepeatAt, sofaHeldDir, sofaPrevButtons, sofaLastY;
        bool sofaScanned, sofaGameKnown, sofaGameSeen, sofaPadFresh = true;
        bool sofaPadSeen, sofaKeysSeen, sofaLastPad, sofaNav, sofaAsked, sofaStripWas;
        Control sofaFocus, sofaClicked, sofaKbFocus;   // the outline's control; the one last clicked; the keyboard's at the last tick
        string sofaLastPage;
        readonly HashSet<Control> sofaPainted = new HashSet<Control>();
        ButtonBase sofaRingBtn; int sofaRingBtnSize; Color sofaRingBtnColor;
        NumericUpDown sofaEdit; decimal sofaEditOld;
        ListBox sofaPick; ComboBox sofaPickFor;
        Panel sofaHeader, sofaNavPanel, sofaBottom, sofaHints, sofaResults;
        Label sofaHintText, sofaTitle;
        FlatButton sofaBasicsBtn, sofaAdvBtn;
        List<FlatButton> sofaNavOrder = new List<FlatButton>();
        int sofaNavPitch = 46;
        TextBox sofaSearch;
        string sofaBefore, sofaQuery, sofaWantKey;
        List<SofaHit> sofaHits = new List<SofaHit>();
        readonly Dictionary<string, Control> sofaBasics = new Dictionary<string, Control>();
        Action sofaBasicsFill;
        bool sofaMirrorQuiet, sofaReady, sofaFontBusy, sofaPlacing, sofaPlaceQueued, sofaFull;
        float sofaK = 1f;                            // the big-screen layout's size (1: the usual window)
        Rectangle sofaNormalBounds;
        Size sofaMinSize;
        FormWindowState sofaNormalState = FormWindowState.Normal;
        readonly Dictionary<Control, float> sofaFontSize = new Dictionary<Control, float>();
        readonly HashSet<Control> sofaScaled = new HashSet<Control>();
        static readonly MethodInfo SofaGetState = typeof(Control).GetMethod("GetState", BindingFlags.NonPublic | BindingFlags.Instance, null, new[] { typeof(int) }, null);
        static readonly CompareInfo SofaCmp = CultureInfo.InvariantCulture.CompareInfo;
        static readonly Regex SofaSwitch = new Regex("^[A-Z][A-Z0-9_]+$");

        class SofaHit { public string Name, Where, PageKey; public Control Target; public bool InName; }

        // The keys before any control sees them (as KeyCatcher does for the key rows), and mouse clicks, which put the
        // outline away: the mouse works as it always did.
        class SofaFilter : IMessageFilter
        {
            readonly LauncherForm f;
            public SofaFilter(LauncherForm form) { f = form; }
            public bool PreFilterMessage(ref Message m)
            {
                if (m.Msg == 0x100) return f.SofaKeyDown((int)(m.WParam.ToInt64() & 0xFFFF));            // WM_KEYDOWN
                if (m.Msg == 0x201 || m.Msg == 0x204 || m.Msg == 0x207) f.SofaMouseDown(m.HWnd);          // a mouse button down
                return false;
            }
        }

        bool SofaBig() { return !shots && S.Get("GT5_LAUNCHER_BIG") == "1"; }
        bool SofaSimple() { return !shots && S.Get("GT5_LAUNCHER_SIMPLE") == "1"; }
        string SofaStart() { return SofaSimple() ? "nav.basics" : "nav.play"; }
        int SofaS(float v) { return (int)Math.Round(v * sofaK); }

        // In the constructor, before the first Build.
        void SofaInit()
        {
            // A new install: Basics first, the other pages behind Advanced (the player's choice stays after that).
            if (S.Fresh && !shots && !S.V.ContainsKey("GT5_LAUNCHER_SIMPLE")) S.Set("GT5_LAUNCHER_SIMPLE", "1");
            sofaSearchTimer = new System.Windows.Forms.Timer { Interval = 200 };
            sofaSearchTimer.Tick += delegate { sofaSearchTimer.Stop(); SofaRunSearch(); };
            // Build starts by taking everything out of the window: from then until SofaBuilt, a page added is Build's own.
            ControlRemoved += delegate(object s, ControlEventArgs e) { if (e.Control == content) sofaReady = false; };
            content.ControlAdded += SofaPageAdded;
            if (shots) return;
            // GT5_LAUNCHER_NAV=0 (a line in settings.bat): no controller is read and the arrow keys, Enter and Esc are
            // left to the window as before; Basics, the search box and the big-screen tick stay.
            if (S.Get("GT5_LAUNCHER_NAV") != "0")
            {
                sofaTimer = new System.Windows.Forms.Timer { Interval = 33 };
                sofaTimer.Tick += delegate { SofaTick(); };
                Activated += delegate { SofaPadReset(); sofaTimer.Start(); };
                Deactivate += delegate { sofaTimer.Stop(); SofaPadReset(); SofaPickClose(); };
                sofaFilter = new SofaFilter(this);
                Application.AddMessageFilter(sofaFilter);
            }
            FormClosed += delegate
            {
                if (sofaFilter != null) Application.RemoveMessageFilter(sofaFilter);
                if (sofaTimer != null) sofaTimer.Stop();
                SofaKeepPlacement();
            };
            // The simple view opens on Basics (the constructor shows the Play page after Build): before the first paint.
            Load += delegate { if (SofaSimple() && pages.ContainsKey("nav.basics")) ShowPage("nav.basics"); };
            Shown += delegate { SofaShown(); };
            if (SofaBig()) SofaWindow(true);
        }

        // At the end of every Build: Basics, the search box and its page, the hints line, the page list again, and the
        // big-screen layout's sizes.
        void SofaBuilt()
        {
            SofaPickClose();
            sofaEdit = null; sofaClicked = null; sofaRingBtn = null; sofaKbFocus = null;
            if (sofaFocus != null && sofaFocus.IsDisposed) sofaFocus = null;
            // (Build takes the header, page list and Play bar of the Build before out of the window without disposing them.)
            sofaPainted.RemoveWhere(delegate(Control c) { return c.IsDisposed || c.FindForm() != this; });
            sofaScaled.RemoveWhere(delegate(Control c) { return c.IsDisposed || c.FindForm() != this; });
            var dead = new List<Control>();
            foreach (var c in sofaFontSize.Keys) if (c.IsDisposed || c.FindForm() != this) dead.Add(c);
            foreach (var c in dead) sofaFontSize.Remove(c);
            if (sofaHints != null && !sofaHints.IsDisposed && sofaHints.Parent == null) sofaHints.Dispose();
            sofaHeader = sofaNavPanel = sofaBottom = sofaHints = null; sofaSearch = null; sofaTitle = null;
            foreach (Control c in Controls)
            {
                var pn = c as Panel;
                if (pn == null || pn == content) continue;
                if (pn.Dock == DockStyle.Top) sofaHeader = pn;
                else if (pn.Dock == DockStyle.Left) sofaNavPanel = pn;
                else if (pn.Dock == DockStyle.Bottom && playButton != null && playButton.Parent == pn) sofaBottom = pn;
            }
            if (sofaHeader == null || sofaNavPanel == null || sofaBottom == null) { sofaReady = true; return; }
            sofaK = sofaFull ? SofaFactor() : 1f;

            // The page list: Basics first, then the pages as Build placed them (Advanced instead in the simple view).
            sofaNavOrder = new List<FlatButton>(navButtons.Values);
            sofaNavOrder.Sort(delegate(FlatButton a, FlatButton b) { return a.Top.CompareTo(b.Top); });
            if (sofaNavOrder.Count > 0) sofaNavPitch = sofaNavOrder[0].Height + 2;
            sofaBasicsBtn = SofaNavButton("   " + T.Get("nav.basics"));
            sofaBasicsBtn.Click += delegate { ShowPage("nav.basics"); };
            navButtons["nav.basics"] = sofaBasicsBtn;
            sofaAdvBtn = SofaNavButton("   " + T.Get("sofa.advanced") + "  ›");
            sofaAdvBtn.ForeColor = Look.Dim;
            sofaAdvBtn.Click += delegate { SofaShowAll(); };

            // The search box, on the right of the header (left of the version).
            foreach (Control c in sofaHeader.Controls)
            {
                var l = c as Label;
                if (l != null && (sofaTitle == null || l.Font.Size > sofaTitle.Font.Size)) sofaTitle = l;
            }
            var box = new TextBox { BackColor = Look.Panel, ForeColor = Look.Text, BorderStyle = BorderStyle.FixedSingle, Width = 220, Font = Look.F(10f, FontStyle.Regular) };
            box.HandleCreated += delegate { try { SofaSendText(box.Handle, 0x1501, new IntPtr(1), T.Get("sofa.cue")); } catch { } };   // EM_SETCUEBANNER
            box.TextChanged += delegate { if (box == sofaSearch) { sofaSearchTimer.Stop(); sofaSearchTimer.Start(); } };
            sofaHeader.Controls.Add(box);
            sofaSearch = box;

            // The button hints, right above the Play bar (docked after it: the list is docked from its end).
            sofaHints = new Panel { Dock = DockStyle.Bottom, Height = 30, BackColor = Look.Nav, Visible = false };
            sofaHintText = new Label { Dock = DockStyle.Fill, AutoSize = false, TextAlign = ContentAlignment.MiddleLeft, ForeColor = Look.Dim, BackColor = Look.Nav,
                                       Padding = new Padding(24, 0, 8, 0), Font = Look.F(9.5f, FontStyle.Regular), AutoEllipsis = true };
            sofaHints.Controls.Add(sofaHintText);
            Controls.Add(sofaHints);
            Controls.SetChildIndex(sofaHints, Controls.GetChildIndex(sofaBottom));

            // Basics, and the search's own page (it has no entry in the list; none for the screenshots, where it would
            // be an empty page).
            var mine = new Dictionary<string, Panel>();
            mine["nav.basics"] = SofaBasicsPage();
            sofaResults = null;
            if (!shots) mine["nav.search"] = sofaResults = SofaResultsPage();
            foreach (var kv in mine)
            {
                var p = kv.Value;
                pages[kv.Key] = p;
                p.Dock = DockStyle.Fill; p.Visible = false;
                p.HorizontalScroll.Maximum = 0; p.HorizontalScroll.Visible = false;
                p.AutoScroll = true;
                DarkScroll(p); content.Controls.Add(p);
            }
            strip.SendToBack();   // still docked first (the last in the list), so the pages fill what is above it

            // The big-screen layout: everything Build made, larger by sofaK (the task strip stays as it is).
            if (sofaK != 1f)
            {
                SofaScale(sofaHeader); SofaScale(sofaNavPanel); SofaScale(sofaBottom); SofaScale(sofaHints);
                foreach (var p in pages.Values) SofaScalePage(p);
                content.Padding = new Padding(SofaS(28), SofaS(18), SofaS(28), SofaS(10));
                sofaHeader.Paint += SofaPaintLogo;
                ApplyRows();
            }
            sofaHeader.Resize += delegate { SofaPlaceHeader(); };
            sofaBottom.Resize += delegate { SofaPlaceBottom(); };
            sofaNavPanel.Resize += delegate { SofaLayoutNav(); };
            EventHandler place = delegate { if (!sofaPlacing && !sofaPlaceQueued) { sofaPlaceQueued = true; SofaLater(SofaPlaceHeader); } };
            versionLabel.SizeChanged += place; versionLabel.LocationChanged += place;
            updateBadge.SizeChanged += place; updateBadge.LocationChanged += place; updateBadge.VisibleChanged += place;
            // After every change of a setting (RefreshControls ends with the Play page's refresh): Basics and the
            // add-on rows follow.
            var inner = playRefresh;
            playRefresh = delegate { if (inner != null) inner(); SofaAfterRows(); };
            SofaLayoutNav();
            SofaPlaceHeader();
            SofaPlaceBottom();
            SofaAfterRows();
            SofaHints();
            sofaReady = true;
            // Made again while the search showed (a language, the big-screen layout): the box is empty now, so the page
            // before it again (the callers show their page right after Build).
            SofaLater(delegate
            {
                if (page == "nav.search" && (sofaSearch == null || sofaSearch.IsDisposed || sofaSearch.Text.Trim() == ""))
                    ShowPage(sofaBefore != null && sofaBefore != "nav.search" && pages.ContainsKey(sofaBefore) ? sofaBefore : SofaStart());
            });
            if (sofaNav) SofaLater(SofaRestore);
        }

        FlatButton SofaNavButton(string text)
        {
            var b = new FlatButton(text, Look.Nav, Look.NavHot) { TextAlign = ContentAlignment.MiddleLeft, Font = Look.F(11f, FontStyle.Regular), Size = new Size(180, sofaNavPitch - 2) };
            sofaNavPanel.Controls.Add(b);
            return b;
        }

        void SofaLater(Action a)
        {
            if (IsDisposed) return;
            if (IsHandleCreated) { try { BeginInvoke(a); } catch { } }
            else a();
        }

        // The page list from the top: as many entries as there are at the usual pitch, closer together when the window
        // is too low for them all.
        void SofaLayoutNav()
        {
            var nav = sofaNavPanel;
            if (nav == null || nav.IsDisposed) return;
            bool simple = SofaSimple();
            var list = new List<FlatButton>();
            if (sofaBasicsBtn != null && !sofaBasicsBtn.IsDisposed) list.Add(sofaBasicsBtn);
            foreach (var b in sofaNavOrder)
            {
                if (b.IsDisposed) continue;
                b.Visible = !simple;
                if (!simple) list.Add(b);
            }
            if (sofaAdvBtn != null && !sofaAdvBtn.IsDisposed) { sofaAdvBtn.Visible = simple; if (simple) list.Add(sofaAdvBtn); }
            int top = SofaS(10);
            int pitch = SofaS(sofaNavPitch);
            int room = nav.ClientSize.Height - top - SofaS(4);
            if (list.Count > 0 && room > 0) pitch = Math.Min(pitch, Math.Max(SofaS(30), room / list.Count));
            int y = top;
            foreach (var b in list)
            {
                b.Bounds = new Rectangle(0, y, nav.ClientSize.Width, pitch - SofaS(2));
                y += pitch;
            }
        }

        void SofaPlaceHeader()
        {
            sofaPlaceQueued = false;
            var hd = sofaHeader;
            if (hd == null || hd.IsDisposed || sofaPlacing) return;
            sofaPlacing = true;
            try
            {
                int m = SofaS(28);
                if (sofaK != 1f)
                {
                    versionLabel.Location = new Point(hd.Width - versionLabel.Width - m, SofaS(30));
                    updateBadge.Location = new Point(hd.Width - updateBadge.Width - m, SofaS(62));
                }
                var box = sofaSearch;
                if (box != null && !box.IsDisposed)
                {
                    int right = Math.Max(versionLabel.Width, SofaOwnVisible(updateBadge) ? updateBadge.Width : 0);
                    int w = SofaS(220), gap = SofaS(24);
                    int x = hd.Width - m - right - gap - w;
                    int min = sofaTitle != null && !sofaTitle.IsDisposed ? sofaTitle.Right + gap : m;
                    if (x < min) { w = Math.Max(SofaS(110), w - (min - x)); x = hd.Width - m - right - gap - w; }
                    box.Width = w;
                    box.Location = new Point(x, SofaS(28));
                }
            }
            finally { sofaPlacing = false; }
        }

        void SofaPlaceBottom()
        {
            if (sofaK == 1f || sofaBottom == null || sofaBottom.IsDisposed || playButton == null || playButton.IsDisposed) return;
            playButton.Location = new Point(sofaBottom.Width - playButton.Width - SofaS(24), SofaS(14));
            status.Width = Math.Max(100, playButton.Left - SofaS(48));
            PlaceReport();
        }

        // After every change: Basics shows what the pages show, the add-on rows sit at the big layout's places, and
        // the outline is drawn where its control is now.
        void SofaAfterRows()
        {
            if (sofaK != 1f) SofaPlaceAddons();
            SofaSyncBasics();
            if (sofaNav && SofaValid(sofaFocus)) SofaRingOn();
        }

        // ShowAddonRow places them in the usual window's pixels: here the same places, larger.
        void SofaPlaceAddons()
        {
            foreach (var r in addonRows.Values)
            {
                if (r.Name == null || r.Name.IsDisposed) continue;
                int top = r.Name.Top - SofaS(6);
                r.Add.Location = new Point(SofaS(250), top);
                r.Tick.Location = new Point(SofaS(250), top + SofaS(4));
                r.Added.Location = new Point(SofaS(270), top + SofaS(6));
                r.Remove.Location = new Point(SofaS(270) + r.Added.PreferredWidth + SofaS(18), top + SofaS(1));
                r.Note.Location = new Point(SofaS(250), top + SofaS(38));
                r.Note.Height = TextRenderer.MeasureText(r.Note.Text, r.Note.Font, new Size(Math.Max(50, r.Note.Width), 4000), TextFormatFlags.WordBreak | TextFormatFlags.TextBoxControl).Height + SofaS(16);
            }
        }

        // ---- the big-screen layout ----

        // The whole screen, without a border (or the window as it was again).
        void SofaWindow(bool full)
        {
            if (full == sofaFull) return;
            if (full)
            {
                sofaNormalState = WindowState == FormWindowState.Maximized ? FormWindowState.Maximized : FormWindowState.Normal;
                sofaNormalBounds = !IsHandleCreated || WindowState == FormWindowState.Normal ? Bounds : RestoreBounds;
                Screen scr = Screen.FromRectangle(sofaNormalBounds);
                if (!IsHandleCreated && StartPosition == FormStartPosition.CenterScreen)
                {
                    // Never placed yet: the usual window comes back in the middle of the screen.
                    Rectangle wa = scr.WorkingArea;
                    sofaNormalBounds = new Rectangle(wa.X + Math.Max(0, (wa.Width - Width) / 2), wa.Y + Math.Max(0, (wa.Height - Height) / 2), Width, Height);
                }
                sofaFull = true;
                StartPosition = FormStartPosition.Manual;
                WindowState = FormWindowState.Normal;
                FormBorderStyle = FormBorderStyle.None;
                // The usual window's smallest size can be larger than a small screen: the whole screen, not more.
                sofaMinSize = MinimumSize;
                MinimumSize = Size.Empty;
                Bounds = scr.Bounds;
            }
            else
            {
                sofaFull = false;
                FormBorderStyle = FormBorderStyle.Sizable;
                if (!sofaMinSize.IsEmpty) MinimumSize = sofaMinSize;
                Bounds = sofaNormalBounds;
                if (sofaNormalState == FormWindowState.Maximized) WindowState = FormWindowState.Maximized;
            }
        }

        // How much larger: the usual window's 960 x 600 filling the screen (1.2 on a 1280 x 720 screen, 1.33 on
        // 1280 x 800, 2 on 1920 x 1200), at most 2.5. A screen no larger than the usual window (a handheld with
        // Windows' scaling at 150 % shows this launcher 853 x 533) gets the whole screen at the usual size.
        float SofaFactor()
        {
            Size s = ClientSize;
            if (s.Width < 200 || s.Height < 200) s = Screen.FromRectangle(Bounds).Bounds.Size;
            float k = Math.Min(s.Width / 960f, s.Height / 600f);
            if (k < 1.1f) return 1f;
            return Math.Min(2.5f, k);
        }

        // On or off (Basics' tick, F11, the controller's View button): saved, then the window made again at its size.
        void SofaSetBig(bool on)
        {
            if (shots) return;
            // Not while the game or a helper's job runs (the window is made again): the tick goes back.
            if (running) { SofaLater(SofaSyncBasics); return; }
            S.Set("GT5_LAUNCHER_BIG", on ? "1" : "0"); SaveQuiet();
            if (on == sofaFull) { SofaSyncBasics(); return; }
            if (sofaFocus != null && !sofaFocus.IsDisposed) sofaWantKey = SofaKeyOf(sofaFocus);
            SofaLater(delegate
            {
                if (IsDisposed) return;
                SofaPickClose();
                SofaWindow(on);
                string pg = page; Build(); ShowPage(pg);
                if (sofaNav) SofaRestore(); else sofaWantKey = null;
            });
        }

        // OnFormClosing kept the full screen as the window's place: the usual window's place goes back in the file.
        void SofaKeepPlacement()
        {
            if (shots || !sofaFull) return;
            try
            {
                Rectangle r = sofaNormalBounds;
                if (r.Width < 100 || r.Height < 100) return;
                Directory.CreateDirectory(Path.GetDirectoryName(PlacementFile));
                File.WriteAllText(PlacementFile, string.Format(CultureInfo.InvariantCulture, "{0} {1} {2} {3}{4}", r.X, r.Y, r.Width, r.Height,
                                  sofaNormalState == FormWindowState.Maximized ? " max" : ""));
            }
            catch { }
        }

        void SofaShown()
        {
            // On a small screen (a handheld, a small laptop) the big-screen layout is offered once, when the window has
            // settled and the strip has nothing else to say.
            if (S.Get("GT5_LAUNCHER_BIG") != "" || !SofaSmallScreen()) return;
            int tries = 0;
            var t = new System.Windows.Forms.Timer { Interval = 1500 };
            t.Tick += delegate
            {
                tries++;
                if (IsDisposed || SofaPropose() || tries >= 40 || S.Get("GT5_LAUNCHER_BIG") != "") { t.Stop(); t.Dispose(); }
            };
            t.Start();
        }
        bool SofaSmallScreen()
        {
            Rectangle r = Screen.FromRectangle(Bounds).Bounds;
            return r.Width <= 1280 && r.Height <= 800;
        }
        // The question in the strip, once: GT5_LAUNCHER_BIG is "0" from then on, whatever the answer.
        bool SofaPropose()
        {
            if (shots || sofaAsked || S.Get("GT5_LAUNCHER_BIG") != "" || running || strip.Visible || strip.Busy || Form.ActiveForm != this) return false;
            if (!strip.Ask("sofa.big.ask", "sofa.big.text", "sofa.big.yes", "sofa.big.no", delegate { SofaSetBig(true); }, null)) return false;
            sofaAsked = true;
            S.Set("GT5_LAUNCHER_BIG", "0"); SaveQuiet();
            return true;
        }

        // Every control under root (root too), not the task strip, not into a number box's own parts.
        void SofaAll(Control c, List<Control> list)
        {
            if (c == null || c == strip || c == sofaPick) return;
            list.Add(c);
            if (c is UpDownBase) return;
            foreach (Control x in c.Controls) SofaAll(x, list);
        }

        // Places and sizes by sofaK (Control.Scale, which leaves the fonts), then each font by sofaK. A font set again
        // later at the usual size (ShowPage's page list) is made larger again in SofaFontChanged.
        void SofaScale(Control root)
        {
            if (root == null || root.IsDisposed || sofaK == 1f) return;
            var list = new List<Control>();
            SofaAll(root, list);
            var fonts = new Font[list.Count];
            for (int i = 0; i < list.Count; i++) fonts[i] = list[i].Font;
            root.Scale(new SizeF(sofaK, sofaK));
            sofaFontBusy = true;
            try
            {
                for (int i = 0; i < list.Count; i++)
                {
                    Control c = list[i]; Font f = fonts[i];
                    float size = f.SizeInPoints * sofaK;
                    c.Font = new Font(f.FontFamily, size, f.Style, GraphicsUnit.Point);
                    sofaFontSize[c] = size;
                    c.FontChanged -= SofaFontChanged; c.FontChanged += SofaFontChanged;
                    var cb = c as ComboBox;
                    if (cb != null && cb.DrawMode != DrawMode.Normal) cb.ItemHeight = Math.Min(255, SofaS(cb.ItemHeight));
                    var lb = c as ListBox;
                    if (lb != null && lb.DrawMode == DrawMode.OwnerDrawFixed) lb.ItemHeight = Math.Min(255, SofaS(lb.ItemHeight));
                }
            }
            finally { sofaFontBusy = false; }
        }

        // A page: its controls, and the places Relayout moves them by (builtTop, the rows' tops and bottoms).
        void SofaScalePage(Panel p)
        {
            if (p == null || p == strip || p.IsDisposed || sofaK == 1f || !sofaScaled.Add(p)) return;
            foreach (Control c in p.Controls) { int b; if (builtTop.TryGetValue(c, out b)) builtTop[c] = SofaS(b); }
            foreach (var r in rows.Values) if (r.Page == p) { r.Top = SofaS(r.Top); r.Bottom = SofaS(r.Bottom); }
            SofaScale(p);
        }

        // A page added after Build (the Mods page made again): larger too.
        void SofaPageAdded(object sender, ControlEventArgs e)
        {
            if (!sofaReady || sofaK == 1f || e.Control == strip) return;
            var p = e.Control as Panel;
            if (p == null) return;
            SofaScalePage(p);
            SofaLater(SofaAfterRows);
        }

        void SofaFontChanged(object sender, EventArgs e)
        {
            if (sofaFontBusy || sofaK == 1f) return;
            var c = sender as Control;
            float had;
            if (c == null || c.IsDisposed || !sofaFontSize.TryGetValue(c, out had)) return;
            Font f = c.Font;
            if (Math.Abs(f.SizeInPoints - had) < 0.05f) return;
            float size = f.SizeInPoints * sofaK;
            sofaFontBusy = true;
            try { c.Font = new Font(f.FontFamily, size, f.Style, GraphicsUnit.Point); sofaFontSize[c] = size; }
            finally { sofaFontBusy = false; }
        }

        // PaintHeader draws the logo at the usual size: here again, larger, over it (on the same gradient).
        void SofaPaintLogo(object sender, PaintEventArgs e)
        {
            if (logo == null || sofaK == 1f) return;
            var g = e.Graphics; Rectangle r = ((Control)sender).ClientRectangle;
            var cover = new Rectangle(0, 0, Math.Min(r.Width, SofaS(230) - 8), Math.Max(1, r.Height - 4));
            using (var br = new LinearGradientBrush(r, Color.FromArgb(30, 34, 48), Look.Bg, LinearGradientMode.Vertical)) g.FillRectangle(br, cover);
            int h = SofaS(96), w = (int)(logo.Width * (h / (float)logo.Height));
            g.InterpolationMode = InterpolationMode.HighQualityBicubic;
            g.DrawImage(logo, new Rectangle(SofaS(24), SofaS(11), w, h));
        }

        // ---- Basics, and the page list's simple view ----

        Panel SofaBasicsPage()
        {
            sofaBasics.Clear();
            var p = NewPage(); int y = 0;
            y = AddHeading(p, T.Get("nav.basics"), y);
            y = AddHelp(p, T.Get("sofa.intro"), y - 4, 0) + 6;
            // The presets, the renderer, the resolution, the languages and the controller: the lists of their pages.
            y = SofaMirror(p, "detail", "GT5_DETAIL", y);
            y = SofaMirror(p, "renderer", "GT5_RENDERER", y);
            y = SofaMirror(p, "res", "LD_RES_TARGET", y);
            y = SofaMirror(p, "lang", "PS3_LANG", y);
            y = SofaMirror(p, "ui", "GT5_LAUNCHER_LANG", y);
            y = SofaMirror(p, "triggers", "PAD_TRIGGERS", y);
            y = SofaMirror(p, "symbols", "GT5_BUTTON_SYMBOLS", y);
            y += 10;
            var big = new CheckBox { Text = T.Get("sofa.big"), AutoSize = true, Location = new Point(0, y), ForeColor = Look.Text, Checked = SofaBig() };
            big.CheckedChanged += delegate { if (!sofaMirrorQuiet) SofaSetBig(big.Checked); };
            p.Controls.Add(big);
            sofaBasics["GT5_LAUNCHER_BIG"] = big;
            y = AddHelp(p, T.Get("sofa.big.help"), y + 26, 20);
            var all = new CheckBox { Text = T.Get("sofa.allpages"), AutoSize = true, Location = new Point(0, y), ForeColor = Look.Text, Checked = !SofaSimple() };
            all.CheckedChanged += delegate { if (!sofaMirrorQuiet) SofaSetSimple(!all.Checked); };
            p.Controls.Add(all);
            sofaBasics["GT5_LAUNCHER_SIMPLE"] = all;
            y += 44;
            // As on the Play page: the game's own settings key, and what would stop the game.
            var menu = new Label { ForeColor = Look.Dim, AutoSize = true, Location = new Point(0, y), MaximumSize = new Size(700, 0), Font = Look.F(10f, FontStyle.Regular) };
            var warn = new Label { ForeColor = Look.Text, AutoSize = true, Location = new Point(0, y + 36), MaximumSize = new Size(700, 0), Font = Look.F(10f, FontStyle.Regular) };
            p.Controls.Add(menu); p.Controls.Add(warn);
            sofaBasicsFill = delegate
            {
                if (menu.IsDisposed) return;
                menu.Text = string.Format(T.Get("menukey"), MenuKeys());
                warn.Text = Warning();
            };
            sofaBasicsFill();
            p.VisibleChanged += delegate { if (p.Visible) SofaSyncBasics(); };
            return p;
        }

        // A copy of a page's list: picking in it picks in the page's own list, which saves and does the rest.
        int SofaMirror(Panel p, string labelKey, string key, int y)
        {
            ComboBox src;
            if (!combos.TryGetValue(key, out src) || src.IsDisposed) return y;
            p.Controls.Add(new Label { Text = T.Get(labelKey), AutoSize = true, Location = new Point(0, y + 4), ForeColor = Look.Text });
            var cb = new ComboBox { DropDownStyle = ComboBoxStyle.DropDownList, FlatStyle = FlatStyle.Flat, BackColor = Look.Panel, ForeColor = Look.Text, Location = new Point(250, y), Width = 300,
                                    DrawMode = DrawMode.OwnerDrawFixed, ItemHeight = 22, Tag = src };
            cb.DrawItem += DrawDarkItem;
            WheelScrollsPage(cb);
            p.Controls.Add(cb);
            sofaBasics[key] = cb;
            SofaMirrorFill(cb, src);
            cb.SelectedIndexChanged += delegate
            {
                if (sofaMirrorQuiet || src.IsDisposed) return;
                int i = cb.SelectedIndex;
                if (i >= 0 && i < src.Items.Count && src.SelectedIndex != i) src.SelectedIndex = i;
                if (!cb.IsDisposed && !src.IsDisposed) SofaMirrorFill(cb, src);   // as the page's list took it (a greyed choice goes back)
            };
            src.SelectedIndexChanged += delegate { if (!cb.IsDisposed) SofaMirrorFill(cb, src); };
            return y + 40;
        }

        void SofaMirrorFill(ComboBox cb, ComboBox src)
        {
            bool was = sofaMirrorQuiet;
            sofaMirrorQuiet = true;
            try
            {
                bool same = cb.Items.Count == src.Items.Count;
                for (int i = 0; same && i < src.Items.Count; i++) if (!ReferenceEquals(cb.Items[i], src.Items[i])) same = false;
                if (!same)
                {
                    cb.BeginUpdate();
                    cb.Items.Clear();
                    foreach (object o in src.Items) cb.Items.Add(o);
                    cb.EndUpdate();
                }
                if (cb.SelectedIndex != src.SelectedIndex) cb.SelectedIndex = src.SelectedIndex;
                cb.Enabled = src.Enabled;
            }
            finally { sofaMirrorQuiet = was; }
        }

        void SofaSyncBasics()
        {
            bool was = sofaMirrorQuiet;
            sofaMirrorQuiet = true;
            try
            {
                foreach (var kv in sofaBasics)
                {
                    var cb = kv.Value as ComboBox;
                    if (cb == null || cb.IsDisposed) continue;
                    var src = cb.Tag as ComboBox;
                    if (src != null && !src.IsDisposed) SofaMirrorFill(cb, src);
                }
                Control c;
                if (sofaBasics.TryGetValue("GT5_LAUNCHER_BIG", out c) && !c.IsDisposed) ((CheckBox)c).Checked = SofaBig();
                if (sofaBasics.TryGetValue("GT5_LAUNCHER_SIMPLE", out c) && !c.IsDisposed) ((CheckBox)c).Checked = !SofaSimple();
            }
            finally { sofaMirrorQuiet = was; }
            if (sofaBasicsFill != null) sofaBasicsFill();
        }

        void SofaSetSimple(bool on)
        {
            S.Set("GT5_LAUNCHER_SIMPLE", on ? "1" : ""); SaveQuiet();
            SofaLayoutNav();
            SofaSyncBasics();
        }

        // Advanced: every page in the list again.
        void SofaShowAll()
        {
            SofaSetSimple(false);
            if (sofaNav) { foreach (var b in sofaNavOrder) if (!b.IsDisposed) { SofaNavTo(b); break; } }
        }

        // ---- the search ----

        Panel SofaResultsPage()
        {
            var p = NewPage();
            AddHeading(p, T.Get("sofa.search"), 0);
            sofaQuery = null;
            return p;
        }

        // The rows found, one button each (its name, and its page and switch beside it): the box's text again after a
        // pause in typing. An empty box goes back to the page before.
        void SofaRunSearch()
        {
            var box = sofaSearch; var p = sofaResults;
            if (box == null || box.IsDisposed || p == null || p.IsDisposed) return;
            string q = box.Text.Trim();
            if (q == "")
            {
                sofaQuery = null;
                if (page == "nav.search") ShowPage(sofaBefore != null && sofaBefore != "nav.search" && pages.ContainsKey(sofaBefore) ? sofaBefore : SofaStart());
                return;
            }
            if (q != sofaQuery)
            {
                sofaQuery = q;
                sofaHits = SofaFind(q);
                p.SuspendLayout();
                var old = new List<Control>();
                for (int i = 1; i < p.Controls.Count; i++) old.Add(p.Controls[i]);
                foreach (var c in old) { p.Controls.Remove(c); c.Dispose(); }
                p.AutoScrollPosition = new Point(0, 0);
                int y = SofaS(40);
                if (sofaHits.Count == 0)
                    p.Controls.Add(new Label { Text = T.Get("sofa.none"), ForeColor = Look.Dim, AutoSize = true, Location = new Point(0, y), Font = Look.F(10f * sofaK, FontStyle.Regular) });
                foreach (var h in sofaHits)
                {
                    SofaHit hit = h;
                    var b = new FlatButton("  " + h.Name, Look.Panel, Look.NavHot) { TextAlign = ContentAlignment.MiddleLeft, AutoEllipsis = true, Location = new Point(0, y),
                                                                                      Size = new Size(SofaS(420), SofaS(32)), Font = Look.F(10f * sofaK, FontStyle.Regular) };
                    b.Click += delegate { SofaGoTo(hit); };
                    p.Controls.Add(b);
                    p.Controls.Add(new Label { Text = h.Where, ForeColor = Look.Dim, AutoSize = true, Location = new Point(SofaS(434), y + SofaS(7)),
                                               MaximumSize = new Size(SofaS(280), 0), Font = Look.F(9f * sofaK, FontStyle.Regular) });
                    y += SofaS(38);
                }
                p.ResumeLayout();
            }
            if (page != "nav.search") { sofaBefore = page; ShowPage("nav.search"); }
        }

        // Every word of the search in the row's name, help line, choices or switch name (any case, accents or not), in
        // the launcher's language; rows hidden now are left out. Names that hold every word come first.
        List<SofaHit> SofaFind(string q)
        {
            string[] words = q.Split((char[])null, StringSplitOptions.RemoveEmptyEntries);
            var hits = new List<SofaHit>();
            foreach (var kv in pages)
            {
                if (kv.Key == "nav.search") continue;
                Panel pg = kv.Value;
                if (pg == null || pg.IsDisposed) continue;
                string where = T.Get(kv.Key);
                var taken = new HashSet<Control>();
                var list = new List<Row>();
                foreach (var r in rows.Values) if (r.Page == pg) list.Add(r);
                list.Sort(delegate(Row a, Row b) { return a.Top.CompareTo(b.Top); });
                foreach (var r in list)
                {
                    foreach (var c in r.Ctl) taken.Add(c);
                    if (r.Ctl.Count == 0 || RowIdle(r.Key)) continue;
                    Control main = null;
                    var hay = new StringBuilder();
                    string name = r.Ctl[0].IsDisposed ? "" : r.Ctl[0].Text.Replace('\n', ' ').Trim();
                    foreach (var c in r.Ctl)
                    {
                        if (c.IsDisposed) continue;
                        if (main == null && SofaKind(c) && SofaShownIn(c, pg)) main = c;
                        var cb = c as ComboBox;
                        if (cb != null) { foreach (object o in cb.Items) hay.Append('\n').Append(o); }
                        else if (c is Label || c is ButtonBase) hay.Append('\n').Append(c.Text);
                    }
                    if (main == null || name == "") continue;
                    bool sw = SofaSwitch.IsMatch(r.Key);
                    if (sw) hay.Append('\n').Append(r.Key);
                    SofaAddHit(hits, words, name, hay.ToString(), sw ? where + "  ·  " + r.Key : where, kv.Key, main);
                }
                // Buttons and tick boxes that are no setting's row (Help's buttons, the mods on the Mods page, Basics' ticks).
                var all = new List<Control>();
                SofaAll(pg, all);
                foreach (var c in all)
                {
                    if (taken.Contains(c) || !(c is ButtonBase) || c.IsDisposed || !SofaShownIn(c, pg)) continue;
                    string name = c.Text.Replace('\n', ' ').Trim();
                    if (name.Length < 2) continue;
                    SofaAddHit(hits, words, name, name, where, kv.Key, c);
                }
            }
            var first = new List<SofaHit>();
            var rest = new List<SofaHit>();
            foreach (var h in hits) (h.InName ? first : rest).Add(h);
            first.AddRange(rest);
            if (first.Count > 60) first.RemoveRange(60, first.Count - 60);
            return first;
        }

        static void SofaAddHit(List<SofaHit> hits, string[] words, string name, string hay, string where, string pageKey, Control target)
        {
            bool inName = true;
            foreach (string w in words)
            {
                bool n = SofaHas(name, w);
                if (!n && !SofaHas(hay, w)) return;
                inName &= n;
            }
            hits.Add(new SofaHit { Name = name, Where = where, PageKey = pageKey, Target = target, InName = inName });
        }

        static bool SofaHas(string hay, string w)
        {
            return hay != null && SofaCmp.IndexOf(hay, w, CompareOptions.IgnoreCase | CompareOptions.IgnoreNonSpace | CompareOptions.IgnoreWidth | CompareOptions.IgnoreKanaType) >= 0;
        }

        // A result: its page, scrolled to the row, with the outline on it.
        void SofaGoTo(SofaHit h)
        {
            if (h == null || h.Target == null || h.Target.IsDisposed) { sofaQuery = null; SofaRunSearch(); return; }
            ShowPage(h.PageKey);
            sofaNav = true;
            SofaSetFocus(h.Target);
        }

        // Enter or A in the box: the first result.
        void SofaSearchGo()
        {
            sofaSearchTimer.Stop();
            SofaRunSearch();
            if (sofaHits.Count > 0 && page == "nav.search") SofaGoTo(sofaHits[0]);
        }

        void SofaSearchClear()
        {
            if (sofaSearch != null && !sofaSearch.IsDisposed && sofaSearch.Text != "") sofaSearch.Text = "";
            sofaSearchTimer.Stop();
            SofaRunSearch();
            if (sofaNav) SofaSetFocus(SofaNavFor(page));
        }

        // ---- moving with the keys or a controller ----

        static bool SofaKind(Control c)
        {
            if (c is ButtonBase || c is ComboBox || c is UpDownBase || c is ListBox) return true;
            var t = c as TextBox;
            return t != null && !t.ReadOnly && !t.Multiline;
        }
        // A number box's own parts count as the number box.
        static Control SofaItemOf(Control c)
        {
            for (Control x = c; x != null; x = x.Parent) if (x is UpDownBase) return x;
            return c;
        }
        static bool SofaInside(Control c, Control root)
        {
            for (Control x = c; x != null; x = x.Parent) if (x == root) return true;
            return false;
        }
        static Point SofaPos(Control c, Control root)
        {
            int x = 0, y = 0;
            for (Control p = c; p != null && p != root; p = p.Parent) { x += p.Left; y += p.Top; }
            return new Point(x, y);
        }
        // Shown as far as the control itself goes (Visible says false for everything on a page that isn't showing).
        static bool SofaOwnVisible(Control c)
        {
            if (c == null || c.IsDisposed) return false;
            try { if (SofaGetState != null) return (bool)SofaGetState.Invoke(c, new object[] { 2 }); } catch { }   // STATE_VISIBLE
            return c.Visible;
        }
        static bool SofaShownIn(Control c, Control root)
        {
            for (Control x = c; x != null && x != root; x = x.Parent) if (!SofaOwnVisible(x)) return false;
            return true;
        }
        // 1: the page list; 2: the header (the search box); 3: the page, the strip and the Play bar; 0: none of this window.
        int SofaZone(Control c)
        {
            for (Control x = c; x != null; x = x.Parent)
            {
                if (x == sofaNavPanel) return 1;
                if (x == sofaHeader) return 2;
                if (x == content || x == sofaBottom) return 3;
            }
            return 0;
        }
        bool SofaValid(Control c) { return c != null && !c.IsDisposed && c.Visible && SofaZone(c) != 0; }

        // The rows to move over, top to bottom and each left to right: the page's, then the strip's buttons, then the
        // Play bar's. Greyed controls are passed over.
        List<List<Control>> SofaLines()
        {
            var lines = new List<List<Control>>();
            Panel pg;
            if (pages.TryGetValue(page, out pg) && !pg.IsDisposed) SofaAddLines(lines, pg);
            if (strip.Visible) SofaAddLines(lines, strip);
            if (sofaBottom != null && !sofaBottom.IsDisposed) SofaAddLines(lines, sofaBottom);
            return lines;
        }
        void SofaAddLines(List<List<Control>> lines, Control root)
        {
            var items = new List<Control>();
            SofaCollect(root, items);
            var at = new Dictionary<Control, Rectangle>();
            foreach (var c in items) at[c] = new Rectangle(SofaPos(c, root), c.Size);
            items.Sort(delegate(Control a, Control b) { Rectangle ra = at[a], rb = at[b]; return ra.Y != rb.Y ? ra.Y.CompareTo(rb.Y) : ra.X.CompareTo(rb.X); });
            int start = lines.Count, bottom = 0;
            List<Control> line = null;
            foreach (var c in items)
            {
                Rectangle r = at[c];
                if (line == null || r.Y >= bottom - SofaS(4)) { line = new List<Control>(); lines.Add(line); bottom = r.Bottom; }
                else bottom = Math.Max(bottom, r.Bottom);
                line.Add(c);
            }
            for (int i = start; i < lines.Count; i++) lines[i].Sort(delegate(Control a, Control b) { return at[a].X.CompareTo(at[b].X); });
        }
        void SofaCollect(Control root, List<Control> items)
        {
            foreach (Control c in root.Controls)
            {
                if (!c.Visible || c == sofaPick) continue;
                if (SofaKind(c)) { if (c.Enabled) items.Add(c); continue; }
                if (c.HasChildren && !(c is UpDownBase)) SofaCollect(c, items);
            }
        }

        List<FlatButton> SofaNavList()
        {
            var l = new List<FlatButton>();
            if (sofaBasicsBtn != null && !sofaBasicsBtn.IsDisposed) l.Add(sofaBasicsBtn);
            if (SofaSimple()) { if (sofaAdvBtn != null && !sofaAdvBtn.IsDisposed) l.Add(sofaAdvBtn); }
            else foreach (var b in sofaNavOrder) if (!b.IsDisposed) l.Add(b);
            return l;
        }
        string SofaNavKey(Control b)
        {
            if (b == null) return null;
            foreach (var kv in navButtons) if (kv.Value == b) return kv.Key;
            return null;
        }
        // The page list's entry for a page (Advanced for a page hidden behind it).
        Control SofaNavFor(string key)
        {
            if (key == "nav.search") key = sofaBefore;
            FlatButton b;
            if (key != null && navButtons.TryGetValue(key, out b) && !b.IsDisposed && SofaOwnVisible(b)) return b;
            if (SofaSimple() && key != "nav.basics" && sofaAdvBtn != null && !sofaAdvBtn.IsDisposed) return sofaAdvBtn;
            return sofaBasicsBtn;
        }
        // Up and Down in the page list show each page at once, as in the game's own menu.
        void SofaNavTo(Control b)
        {
            SofaSetFocus(b);
            string k = SofaNavKey(b);
            if (k != null && k != page) ShowPage(k);
        }
        bool SofaEnterPage()
        {
            var lines = SofaLines();
            if (lines.Count == 0) return false;
            SofaSetFocus(lines[0][0]);
            return true;
        }
        Control SofaNearest(List<Control> line, Control from)
        {
            int x = SofaCenterX(from), bd = int.MaxValue;
            Control best = line[0];
            foreach (var c in line) { int d = Math.Abs(SofaCenterX(c) - x); if (d < bd) { bd = d; best = c; } }
            return best;
        }
        static int SofaCenterX(Control c)
        {
            try { return c.Parent.PointToScreen(new Point(c.Left + c.Width / 2, 0)).X; }
            catch { return c.Left + c.Width / 2; }
        }

        // The outline on c (and the keyboard's focus, while the launcher is the window in front).
        void SofaSetFocus(Control c)
        {
            if (c == null || c.IsDisposed) return;
            Control old = sofaFocus;
            sofaFocus = c;
            SofaRingOff(old);
            Panel pg;
            if (pages.TryGetValue(page, out pg) && SofaInside(c, pg))
            {
                int y = SofaPos(c, pg).Y - pg.AutoScrollPosition.Y;
                sofaLastPage = page; sofaLastY = y;
                // Near the top the page shows from its top (its heading too); further down, the row is brought into sight.
                if (y < SofaS(120)) pg.AutoScrollPosition = new Point(0, 0);
                else pg.ScrollControlIntoView(c);
            }
            if (Form.ActiveForm == this && c.CanFocus) c.Focus();
            sofaKbFocus = SofaItemOf(Control.FromChildHandle(SofaGetFocus()));
            SofaRingOn();
        }

        // Buttons get a border of their own; any other control a rectangle drawn around it on its parent.
        void SofaRingOn()
        {
            Control c = sofaFocus;
            if (!sofaNav || c == null || c.IsDisposed) return;
            var bb = c as ButtonBase;
            if (bb != null && bb.FlatStyle == FlatStyle.Flat && !(c is CheckBox) && !(c is RadioButton))
            {
                if (sofaRingBtn != bb)
                {
                    SofaRingBtnOff();
                    sofaRingBtn = bb; sofaRingBtnSize = bb.FlatAppearance.BorderSize; sofaRingBtnColor = bb.FlatAppearance.BorderColor;
                }
                bb.FlatAppearance.BorderColor = bb.BackColor.GetBrightness() > 0.3f ? Color.White : Look.Blue;
                bb.FlatAppearance.BorderSize = Math.Max(2, SofaS(2));
                return;
            }
            SofaRingBtnOff();
            Control p = c.Parent;
            if (p == null) return;
            if (sofaPainted.Add(p)) p.Paint += SofaPaintRing;
            p.Invalidate(SofaRingArea(c));
        }
        void SofaRingBtnOff()
        {
            var b = sofaRingBtn;
            sofaRingBtn = null;
            if (b == null || b.IsDisposed) return;
            b.FlatAppearance.BorderSize = sofaRingBtnSize;
            b.FlatAppearance.BorderColor = sofaRingBtnColor;
        }
        void SofaRingOff(Control old)
        {
            if (sofaRingBtn != null && sofaRingBtn != sofaFocus) SofaRingBtnOff();
            if (old != null && !old.IsDisposed && old.Parent != null) old.Parent.Invalidate(SofaRingArea(old));
        }
        Rectangle SofaRingArea(Control c)
        {
            Rectangle r = c.Bounds;
            int g = SofaS(3) + SofaS(2) + 2;
            r.Inflate(g, g);
            return r;
        }
        void SofaPaintRing(object sender, PaintEventArgs e)
        {
            Control c = sofaFocus;
            if (!sofaNav || c == null || c.IsDisposed || c.Parent != sender || !c.Visible || c == sofaRingBtn) return;
            Rectangle r = c.Bounds;
            int g = SofaS(3);
            r.Inflate(g, g);
            using (var pen = new Pen(c == sofaEdit ? Color.White : Look.Blue, Math.Max(2f, 2f * sofaK)))
                e.Graphics.DrawRectangle(pen, r.X, r.Y, r.Width - 1, r.Height - 1);
        }

        // The keys or the controller start to move: the outline shows on the control that has the focus (else on the
        // page list's entry for this page).
        void SofaWake()
        {
            sofaNav = true;
            SofaHints();
            Control f = SofaItemOf(Control.FromChildHandle(SofaGetFocus()));
            if (f != null && f != sofaPick && SofaKind(f) && SofaValid(f)) { SofaSetFocus(f); return; }
            if (SofaValid(sofaFocus)) { SofaSetFocus(sofaFocus); return; }
            SofaSetFocus(SofaNavFor(page));
        }

        // The outline's control went (its row hidden, the page made again, the strip closed): the nearest one left.
        void SofaFallback()
        {
            Control best = null;
            Panel pg;
            if (sofaLastPage == page && pages.TryGetValue(page, out pg))
            {
                int bd = int.MaxValue;
                foreach (var line in SofaLines())
                    foreach (var c in line)
                    {
                        if (!SofaInside(c, pg)) continue;
                        int d = Math.Abs(SofaPos(c, pg).Y - pg.AutoScrollPosition.Y - sofaLastY);
                        if (d < bd) { bd = d; best = c; }
                    }
            }
            if (best == null) best = SofaNavFor(page);
            if (best != null) SofaSetFocus(best);
        }

        // After a change that made the window again (a language, the big-screen layout): the outline back on its row.
        void SofaRestore()
        {
            string k = sofaWantKey;
            sofaWantKey = null;
            if (!sofaNav || SofaValid(sofaFocus)) return;
            Control c = null;
            if (k != null && page == "nav.basics") sofaBasics.TryGetValue(k, out c);
            if (c == null && k != null) { ComboBox cb; if (combos.TryGetValue(k, out cb)) c = cb; }
            if (c != null && SofaValid(c)) SofaSetFocus(c); else SofaFallback();
        }

        string SofaKeyOf(Control c)
        {
            foreach (var kv in sofaBasics) if (kv.Value == c) return kv.Key;
            foreach (var kv in combos) if (kv.Value == c) return kv.Key;
            return null;
        }

        void SofaMove(int cmd)
        {
            Control f = SofaValid(sofaFocus) ? sofaFocus : null;
            if (f == null) { SofaWake(); return; }
            int zone = SofaZone(f);
            if (zone == 1)
            {
                var nav = SofaNavList();
                int i = nav.IndexOf(f as FlatButton);
                if (cmd == SofaCmdUp) { if (i > 0) SofaNavTo(nav[i - 1]); else if (sofaSearch != null && !sofaSearch.IsDisposed) SofaSetFocus(sofaSearch); }
                else if (cmd == SofaCmdDown) { if (i >= 0 && i + 1 < nav.Count) SofaNavTo(nav[i + 1]); }
                else if (cmd == SofaCmdRight) SofaEnterPage();
                return;
            }
            if (zone == 2)
            {
                var hs = new List<Control>();
                if (sofaSearch != null && !sofaSearch.IsDisposed) hs.Add(sofaSearch);
                if (SofaValid(updateBadge)) hs.Add(updateBadge);
                int i = hs.IndexOf(f);
                if (cmd == SofaCmdLeft && i > 0) SofaSetFocus(hs[i - 1]);
                else if (cmd == SofaCmdRight && i >= 0 && i + 1 < hs.Count) SofaSetFocus(hs[i + 1]);
                else if (cmd == SofaCmdDown && !SofaEnterPage()) SofaSetFocus(SofaNavFor(page));
                return;
            }
            // A list on the page (Online parties): Up and Down go through its entries first.
            var lb = f as ListBox;
            if (lb != null && lb.Items.Count > 0)
            {
                if (cmd == SofaCmdUp && lb.SelectedIndex > 0) { lb.SelectedIndex = lb.SelectedIndex - 1; return; }
                if (cmd == SofaCmdDown && lb.SelectedIndex < lb.Items.Count - 1) { lb.SelectedIndex = lb.SelectedIndex + 1; return; }
            }
            var lines = SofaLines();
            int li = -1, ii = -1;
            for (int a = 0; a < lines.Count && li < 0; a++) { int b = lines[a].IndexOf(f); if (b >= 0) { li = a; ii = b; } }
            if (li < 0) { SofaFallback(); return; }   // greyed: from the nearest row
            if (cmd == SofaCmdUp)
            {
                if (li > 0) SofaSetFocus(SofaNearest(lines[li - 1], f));
                else if (sofaSearch != null && !sofaSearch.IsDisposed) SofaSetFocus(sofaSearch);
            }
            else if (cmd == SofaCmdDown) { if (li + 1 < lines.Count) SofaSetFocus(SofaNearest(lines[li + 1], f)); }
            else if (cmd == SofaCmdLeft) { if (ii > 0) SofaSetFocus(lines[li][ii - 1]); else SofaSetFocus(SofaNavFor(page)); }
            else if (cmd == SofaCmdRight) { if (ii + 1 < lines[li].Count) SofaSetFocus(lines[li][ii + 1]); }
        }

        // A: the control's own action. A list opens its picker; a number goes into changing (Up / Down step it, A keeps
        // it, B puts it back); a tick box flips; a button is pressed; a key row waits for a key, as after a click.
        void SofaAccept()
        {
            Control c = SofaValid(sofaFocus) ? sofaFocus : null;
            if (c == null) { SofaWake(); return; }
            if (SofaZone(c) == 1 && SofaNavKey(c) != null) { SofaEnterPage(); return; }
            var cb = c as ComboBox;
            if (cb != null) { SofaPickOpen(cb); return; }
            var n = c as NumericUpDown;
            if (n != null) { sofaEdit = n; sofaEditOld = n.Value; if (n.CanFocus) n.Focus(); SofaRingOn(); return; }
            var chk = c as CheckBox;
            if (chk != null) { chk.Checked = !chk.Checked; return; }
            var rb = c as RadioButton;
            if (rb != null) { rb.Checked = true; return; }
            var tb = c as TextBox;
            if (tb != null) { if (tb == sofaSearch) SofaSearchGo(); else if (tb.CanFocus) tb.Focus(); return; }
            if (c == updateBadge) { ShowPage("nav.updates"); SofaSetFocus(SofaNavFor("nav.updates")); return; }
            foreach (var kv in keyButtons)
                if (kv.Value == c) { keyWait = kv.Key; keyAdd = false; ShowKeys(); return; }
            var btn = c as Button;
            if (btn != null) btn.PerformClick();
        }

        void SofaEditEnd(bool keep)
        {
            var n = sofaEdit;
            sofaEdit = null;
            if (n == null || n.IsDisposed) return;
            if (!keep) n.Value = sofaEditOld;
            else GC.KeepAlive(n.Value);   // reading Value takes what was typed
            SofaRingOn();
        }

        // B: out of the page to its entry in the page list; out of the search to the page before. In the page list
        // of the big-screen layout (no title bar to close it by) it asks whether to close the launcher.
        void SofaBackCmd()
        {
            Control c = SofaValid(sofaFocus) ? sofaFocus : null;
            int zone = c == null ? 0 : SofaZone(c);
            if (page == "nav.search" && zone != 1) { SofaSearchClear(); return; }
            if (zone == 2)
            {
                if (sofaSearch != null && !sofaSearch.IsDisposed && sofaSearch.Text != "") SofaSearchClear();
                else SofaSetFocus(SofaNavFor(page));
                return;
            }
            if (zone != 1) { SofaSetFocus(SofaNavFor(page)); return; }
            if (sofaFull) strip.Ask("launcher", "sofa.close", "uw.close", "sofa.keep", delegate { Close(); }, null);
        }

        // LB / RB, Page Up / Page Down: the page before or after in the list (round at the ends).
        void SofaCycle(int d)
        {
            var list = new List<FlatButton>();
            foreach (var b in SofaNavList()) if (SofaNavKey(b) != null) list.Add(b);
            if (list.Count < 2) return;
            string cur = page == "nav.search" ? sofaBefore : page;
            int i = -1;
            for (int j = 0; j < list.Count; j++) if (SofaNavKey(list[j]) == cur) i = j;
            int n = i < 0 ? 0 : (i + d + list.Count) % list.Count;
            bool inList = SofaValid(sofaFocus) && SofaZone(sofaFocus) == 1;
            ShowPage(SofaNavKey(list[n]));
            if (inList || !SofaEnterPage()) SofaSetFocus(list[n]);
        }

        void SofaCommand(int cmd)
        {
            SofaHints();
            if (sofaPick != null)
            {
                int count = sofaPick.Items.Count, i = sofaPick.SelectedIndex;
                if (cmd == SofaCmdUp && i > 0) sofaPick.SelectedIndex = i - 1;
                else if (cmd == SofaCmdDown && i + 1 < count) sofaPick.SelectedIndex = i + 1;
                else if (cmd == SofaCmdPrev) sofaPick.SelectedIndex = Math.Max(0, i - 8);
                else if (cmd == SofaCmdNext) sofaPick.SelectedIndex = Math.Min(count - 1, i + 8);
                else if (cmd == SofaCmdOk) SofaPickCommit();
                else if (cmd == SofaCmdBack) SofaPickClose();
                return;
            }
            if (sofaEdit != null)
            {
                if (sofaEdit.IsDisposed || sofaEdit != sofaFocus) sofaEdit = null;
                else
                {
                    if (cmd == SofaCmdUp || cmd == SofaCmdRight) sofaEdit.UpButton();
                    else if (cmd == SofaCmdDown || cmd == SofaCmdLeft) sofaEdit.DownButton();
                    else if (cmd == SofaCmdOk) SofaEditEnd(true);
                    else if (cmd == SofaCmdBack) SofaEditEnd(false);
                    return;
                }
            }
            if (keyWait != null) { if (cmd == SofaCmdBack) KeyTaken(null); return; }   // a key row waits for a key
            switch (cmd)
            {
                case SofaCmdUp: case SofaCmdDown: case SofaCmdLeft: case SofaCmdRight: SofaMove(cmd); break;
                case SofaCmdOk: SofaAccept(); break;
                case SofaCmdBack: SofaBackCmd(); break;
                case SofaCmdPrev: SofaCycle(-1); break;
                case SofaCmdNext: SofaCycle(1); break;
                case SofaCmdPlay: if (playButton != null && !playButton.IsDisposed && playButton.Enabled) playButton.PerformClick(); break;
                case SofaCmdFind: if (sofaSearch != null && !sofaSearch.IsDisposed) SofaSetFocus(sofaSearch); break;
                case SofaCmdBig: SofaSetBig(!SofaBig()); break;
            }
        }

        // ---- the picker: a list's choices in a list of their own, nothing saved until A or Enter ----

        void SofaPickOpen(ComboBox cb)
        {
            SofaPickClose();
            if (cb.Items.Count == 0 || cb.Parent == null) return;
            var lb = new ListBox { DrawMode = DrawMode.OwnerDrawFixed, ItemHeight = Math.Max(16, Math.Min(255, cb.ItemHeight)), Font = cb.Font, BackColor = Look.Panel,
                                   ForeColor = Look.Text, BorderStyle = BorderStyle.FixedSingle, IntegralHeight = false };
            foreach (object o in cb.Items) lb.Items.Add(o);
            lb.SelectedIndex = Math.Max(0, cb.SelectedIndex);
            lb.DrawItem += SofaDrawPick;
            lb.MouseClick += delegate { if (sofaPick == lb) SofaPickCommit(); };
            Rectangle r = RectangleToClient(cb.Parent.RectangleToScreen(cb.Bounds));
            int h = Math.Min(cb.Items.Count, 12) * lb.ItemHeight + 2;
            int y = r.Bottom + 2;
            if (y + h > ClientSize.Height - 4) y = Math.Max(4, r.Top - 2 - h);
            h = Math.Min(h, ClientSize.Height - 4 - y);
            lb.Bounds = new Rectangle(r.X, y, Math.Max(r.Width, SofaS(200)), Math.Max(lb.ItemHeight + 2, h));
            sofaPick = lb; sofaPickFor = cb;
            Controls.Add(lb);
            lb.BringToFront();
            if (lb.CanFocus) lb.Focus();
        }

        void SofaPickCommit()
        {
            var lb = sofaPick; var cb = sofaPickFor;
            if (lb == null) return;
            int i = lb.SelectedIndex;
            SofaPickClose();
            if (cb == null || cb.IsDisposed || i < 0 || i >= cb.Items.Count) return;
            sofaWantKey = SofaKeyOf(cb);
            if (cb.SelectedIndex != i) cb.SelectedIndex = i;   // the list's own handler saves (and asks, or puts back)
            SofaLater(SofaRestore);
        }

        void SofaPickClose()
        {
            var lb = sofaPick; var cb = sofaPickFor;
            sofaPick = null; sofaPickFor = null;
            if (lb == null) return;
            Controls.Remove(lb);
            lb.Dispose();
            if (cb != null && !cb.IsDisposed && Form.ActiveForm == this && cb.CanFocus) cb.Focus();
        }

        void SofaDrawPick(object sender, DrawItemEventArgs e)
        {
            var lb = (ListBox)sender;
            if (e.Index < 0) return;
            bool hot = (e.State & DrawItemState.Selected) != 0;
            var ch = lb.Items[e.Index] as Choice;
            bool off = ch != null && ch.Off;
            using (var b = new SolidBrush(hot ? (off ? Look.NavHot : Look.Blue) : Look.Panel)) e.Graphics.FillRectangle(b, e.Bounds);
            TextRenderer.DrawText(e.Graphics, lb.Items[e.Index].ToString(), lb.Font, new Rectangle(e.Bounds.X + 6, e.Bounds.Y, e.Bounds.Width - 6, e.Bounds.Height),
                                  off ? Color.FromArgb(98, 103, 118) : Look.Text, TextFormatFlags.VerticalCenter | TextFormatFlags.Left | TextFormatFlags.EndEllipsis);
        }

        // ---- the keys ----

        // A key down anywhere in the launcher: true when it was taken here. Until the arrow keys are used to move, Enter
        // and Esc do what they did; a list, number or text box just clicked keeps its own arrow keys, as before.
        bool SofaKeyDown(int vk)
        {
            if (shots || IsDisposed || Form.ActiveForm != this || keyWait != null) return false;
            if (keySwallowUp != 0 && vk == keySwallowUp) return false;   // the key just bound, repeating: KeyCatcher's
            const int RETURN = 0x0D, ESC = 0x1B, PGUP = 0x21, PGDN = 0x22, LEFT = 0x25, UP = 0x26, RIGHT = 0x27, DOWN = 0x28, F11 = 0x7A;
            Keys mods = Control.ModifierKeys;
            Control f = SofaItemOf(Control.FromChildHandle(SofaGetFocus()));
            if (sofaPick != null)
            {
                if (mods != Keys.None) return false;
                if (vk == RETURN) { SofaPickCommit(); return true; }
                if (vk == ESC) { SofaPickClose(); return true; }
                return false;   // the list's own keys: Up, Down, Page Up / Down, Home, End
            }
            var open = f as ComboBox;
            if (open != null && open.DroppedDown) return false;   // Windows' own open list
            if (vk == F11 && mods == Keys.None) { sofaLastPad = false; SofaSetBig(!SofaBig()); return true; }
            if (vk == 'F' && mods == Keys.Control) { SofaKeyCmd(SofaCmdFind); return true; }
            if (vk == RETURN && mods == Keys.Control) { SofaKeyCmd(SofaCmdPlay); return true; }
            if (mods != Keys.None) return false;
            bool arrow = vk >= LEFT && vk <= DOWN;
            if (!arrow && vk != RETURN && vk != ESC && vk != PGUP && vk != PGDN) return false;
            var tb = f as TextBox;
            if (tb != null && tb.Multiline) return false;   // the release notes scroll as before
            if (sofaEdit != null && f == sofaEdit)
            {
                if (vk == RETURN) { SofaEditEnd(true); return true; }
                if (vk == ESC) { SofaEditEnd(false); return true; }
                return false;   // the number box's own arrows
            }
            // A list, number, text box or list box just clicked: its own keys, as before.
            if (!sofaNav && f != null && f == sofaClicked && f != sofaSearch && (f is ComboBox || f is UpDownBase || f is TextBox || f is ListBox)) return false;
            if (vk == PGUP || vk == PGDN) { SofaKeyCmd(vk == PGUP ? SofaCmdPrev : SofaCmdNext); return true; }
            if (f != null && f == sofaSearch)
            {
                if (vk == LEFT || vk == RIGHT) return false;   // the caret
                SofaKeyCmd(vk == RETURN ? SofaCmdOk : vk == ESC ? SofaCmdBack : vk == UP ? SofaCmdUp : SofaCmdDown);
                return true;
            }
            if (!sofaNav)
            {
                if (!arrow) return false;
                sofaLastPad = false; sofaKeysSeen = true;
                SofaWake();   // the first arrow shows where the focus is
                return true;
            }
            if (tb != null && (vk == LEFT || vk == RIGHT)) return false;
            SofaKeyCmd(vk == UP ? SofaCmdUp : vk == DOWN ? SofaCmdDown : vk == LEFT ? SofaCmdLeft : vk == RIGHT ? SofaCmdRight : vk == RETURN ? SofaCmdOk : SofaCmdBack);
            return true;
        }

        void SofaKeyCmd(int cmd)
        {
            sofaLastPad = false; sofaKeysSeen = true;
            if (!sofaNav) SofaWake();
            SofaCommand(cmd);
        }

        // A click in the launcher: the outline goes, the mouse goes on as before.
        void SofaMouseDown(IntPtr hwnd)
        {
            Control c = Control.FromChildHandle(hwnd);
            if (c == null || c.IsDisposed || c.FindForm() != this) return;
            if (sofaPick != null && SofaInside(c, sofaPick)) return;
            SofaPickClose();
            if (sofaEdit != null) SofaEditEnd(true);
            sofaClicked = SofaItemOf(c);
            if (!sofaNav) return;
            sofaNav = false;
            SofaRingBtnOff();
            if (sofaFocus != null && !sofaFocus.IsDisposed && sofaFocus.Parent != null) sofaFocus.Parent.Invalidate(SofaRingArea(sofaFocus));
        }

        // ---- the hints line ----

        void SofaHints()
        {
            var h = sofaHints;
            if (h == null || h.IsDisposed || sofaHintText == null) return;
            bool show = sofaFull || sofaPadSeen || sofaKeysSeen;
            string t = SofaHintLine();
            if (sofaHintText.Text != t) sofaHintText.Text = t;
            if (SofaOwnVisible(h) != show) h.Visible = show;
        }

        string SofaHintLine()
        {
            const string gap = "        ";
            string big = T.Get(sofaFull ? "sofa.normal" : "sofa.bigscreen");
            if (sofaLastPad)
                return "A  " + T.Get("sofa.ok") + gap + "B  " + T.Get("sofa.back") + gap + "LB / RB  " + T.Get("sofa.page") + gap +
                       "Start  " + T.Get("nav.play") + gap + "Y  " + T.Get("sofa.search") + gap + "View  " + big;
            return "Enter  " + T.Get("sofa.ok") + gap + "Esc  " + T.Get("sofa.back") + gap + "Page Up / Down  " + T.Get("sofa.page") + gap +
                   "Ctrl+Enter  " + T.Get("nav.play") + gap + "Ctrl+F  " + T.Get("sofa.search") + gap + "F11  " + big;
        }

        // ---- the controller ----

        void SofaPadReset() { sofaPadFresh = true; sofaHeldDir = 0; }

        void SofaTick()
        {
            if (IsDisposed || Form.ActiveForm != this || WindowState == FormWindowState.Minimized) { SofaPadReset(); return; }
            SofaSync();
            SofaPoll();
        }

        // The keyboard's focus moved by itself (Tab): the outline follows. Its control gone: the nearest one. A
        // question just shown in the strip: its first button.
        void SofaSync()
        {
            if (!sofaNav || sofaPick != null) return;
            Control f = SofaItemOf(Control.FromChildHandle(SofaGetFocus()));
            if (f != sofaKbFocus)
            {
                sofaKbFocus = f;
                if (f != null && f != sofaFocus && SofaKind(f) && SofaValid(f)) { Control old = sofaFocus; sofaFocus = f; SofaRingOff(old); SofaRingOn(); }
            }
            if (!SofaValid(sofaFocus) && sofaWantKey == null) SofaFallback();
            bool up = strip.Visible;
            if (up && !sofaStripWas)
            {
                FlatButton first = null;
                foreach (Control c in strip.Controls)
                {
                    var b = c as FlatButton;
                    if (b != null && b.Visible && b.Enabled && (first == null || b.Left < first.Left)) first = b;
                }
                if (first != null) SofaSetFocus(first);
            }
            sofaStripWas = up;
        }

        int SofaXGet(int i, out SofaPadState s)
        {
            s = new SofaPadState();
            try
            {
                if (sofaXi == 0)
                {
                    try { int r = SofaXInput14(i, out s); sofaXi = 1; return r; }
                    catch (DllNotFoundException) { sofaXi = 2; }
                    catch (EntryPointNotFoundException) { sofaXi = 2; }
                }
                if (sofaXi == 1) return SofaXInput14(i, out s);
                if (sofaXi == 2) return SofaXInput910(i, out s);
            }
            catch (Exception) { sofaXi = -1; }
            return 1167;   // ERROR_DEVICE_NOT_CONNECTED
        }

        // Read only while the launcher is in front and neither the game nor its start is running (a helper's job is
        // fine: its Cancel can be pressed). Slots with no controller are looked at every 2 s (that call is slow), and
        // whether the game runs (a look through the processes) only while a controller is there.
        void SofaPoll()
        {
            if (sofaXi < 0) return;
            int now = Environment.TickCount;
            if (running && !strip.Busy) { SofaPadReset(); return; }
            bool scan = !sofaScanned || unchecked(now - sofaScanAt) > 2000;
            if (scan) { sofaScanAt = now; sofaScanned = true; }
            int buttons = 0, lx = 0, ly = 0;
            bool any = false;
            for (int i = 0; i < 4; i++)
            {
                if (!scan && !sofaPadOn[i]) continue;
                SofaPadState st;
                int r = SofaXGet(i, out st);
                if (sofaXi < 0) return;
                sofaPadOn[i] = r == 0;
                if (r != 0) continue;
                any = true;
                buttons |= st.Pad.Buttons;
                if (Math.Abs((int)st.Pad.LX) > Math.Abs(lx)) lx = st.Pad.LX;
                if (Math.Abs((int)st.Pad.LY) > Math.Abs(ly)) ly = st.Pad.LY;
            }
            if (!any) { SofaPadReset(); return; }
            if (!sofaGameKnown || unchecked(now - sofaGameAt) > 2000) { sofaGameAt = now; sofaGameKnown = true; sofaGameSeen = GameRunning(); }
            if (sofaGameSeen) { SofaPadReset(); return; }
            int dir = 0;
            if ((buttons & SofaPadUp) != 0 || ly > SofaStick) dir = SofaCmdUp;
            else if ((buttons & SofaPadDown) != 0 || ly < -SofaStick) dir = SofaCmdDown;
            else if ((buttons & SofaPadLeft) != 0 || lx < -SofaStick) dir = SofaCmdLeft;
            else if ((buttons & SofaPadRight) != 0 || lx > SofaStick) dir = SofaCmdRight;
            int pressed = buttons & ~sofaPrevButtons;
            sofaPrevButtons = buttons;
            // Held when the launcher came to the front (the button that switched to it): not a press.
            if (sofaPadFresh) { sofaPadFresh = false; sofaHeldDir = dir; sofaRepeatAt = now + 400; return; }
            // One thing per tick (a button may open a window of its own).
            if (dir != 0 && dir != sofaHeldDir) { sofaHeldDir = dir; sofaRepeatAt = now + 400; SofaPad(dir); }
            else if (dir != 0 && unchecked(now - sofaRepeatAt) >= 0) { sofaRepeatAt = now + 110; SofaPad(dir); }
            else
            {
                if (dir == 0) sofaHeldDir = 0;
                if ((pressed & SofaPadA) != 0) SofaPad(SofaCmdOk);
                else if ((pressed & SofaPadB) != 0) SofaPad(SofaCmdBack);
                else if ((pressed & SofaPadLB) != 0) SofaPad(SofaCmdPrev);
                else if ((pressed & SofaPadRB) != 0) SofaPad(SofaCmdNext);
                else if ((pressed & SofaPadStart) != 0) SofaPad(SofaCmdPlay);
                else if ((pressed & SofaPadY) != 0) SofaPad(SofaCmdFind);
                else if ((pressed & SofaPadView) != 0) SofaPad(SofaCmdBig);
            }
        }

        void SofaPad(int cmd)
        {
            bool first = !sofaPadSeen;
            sofaPadSeen = true; sofaLastPad = true;
            // The first press offers the big-screen layout, once (and does nothing else).
            if (first && SofaPropose()) { sofaNav = true; SofaHints(); return; }
            if (!sofaNav)
            {
                SofaWake();   // the first press shows where the focus is
                if (cmd == SofaCmdUp || cmd == SofaCmdDown || cmd == SofaCmdLeft || cmd == SofaCmdRight || cmd == SofaCmdOk || cmd == SofaCmdBack) return;
            }
            SofaCommand(cmd);
        }
    }
}
